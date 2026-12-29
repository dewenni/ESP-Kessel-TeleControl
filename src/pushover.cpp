#include <ArduinoJson.h>
#include <WiFiMgn.h>
#include <basics.h>
#include <config.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <kessel.h>
#include <pushover.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>

namespace {
constexpr char tag[] = "PUSHOVER";
struct PushMessage {
  char token[sizeof(config.pushover.token)];
  char user[sizeof(config.pushover.user_key)];
  std::string title;
  std::string text;
  uint32_t sequence;
};

PushMessage job{};
char testText[KESSEL_SMS_SIZE];
std::atomic<int> result{0};
bool busy = false;
int lastResult = 0;
uint32_t lastRequest = 0;
uint32_t retryDelay = 0;
uint32_t delivered = 0;

void formatNotification(const KesselRecord &record, bool german) {
  const KesselSms sms(record.text.get());
  const bool alarm = std::any_of(sms.begin(), sms.end(), [](const KesselEvent &event) {
    return kesselIsAlarm(event.id);
  });
  job.title = alarm ? "🔴 KESSEL" : "ℹ️ KESSEL";
  // Leave room for the category in Pushover's 250-character title even for malformed input.
  if (!sms.station.empty() && sms.station.size() <= 200) {
    job.title += " · ";
    job.title += kesselUtf8(sms.station);
  }
  job.title += " · ";
  if (sms.statistics()) job.title += german ? "Betriebsstatistik" : "Operating statistics";
  else job.title += alarm ? "Alarm" : "Info";

  job.text = sms.summary(german, KesselSms::Format::Notification);
  if (!job.text.empty()) job.text += "\n\n";
  // Queued deliveries keep the reception time. An unset clock leaves just the SMS ID.
  const time_t received = record.receivedAt;
  tm local{};
  char stamp[24];
  if (received && localtime_r(&received, &local) &&
      strftime(stamp, sizeof(stamp), german ? "%d.%m.%Y %H:%M:%S" : "%Y-%m-%d %H:%M:%S", &local)) {
    job.text += stamp;
    job.text += " · ";
  }
  char id[16];
  snprintf(id, sizeof(id), "SMS #%04lu", static_cast<unsigned long>(record.sequence));
  job.text += id;
}

struct PushResponse {
  char data[256] = {};
  size_t used = 0;
};

esp_err_t readResponse(esp_http_client_event_t *event) {
  if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) return ESP_OK;
  auto &response = *static_cast<PushResponse *>(event->user_data);
  const size_t count = event->data_len;
  if (count >= sizeof(response.data) - response.used) return ESP_FAIL;
  memcpy(response.data + response.used, event->data, count);
  response.used += count;
  return ESP_OK;
}

int sendMessage() {
  JsonDocument body;
  body["token"] = job.token;
  body["user"] = job.user;
  body["title"] = job.title;
  body["message"] = job.text;
  String json;
  serializeJson(body, json);

  esp_http_client_config_t options{};
  options.url = "https://api.pushover.net/1/messages.json";
  options.method = HTTP_METHOD_POST;
  options.timeout_ms = 6000;
  options.disable_auto_redirect = true;
  options.crt_bundle_attach = esp_crt_bundle_attach;
  PushResponse response;
  options.user_data = &response;
  options.event_handler = readResponse;
  auto client = esp_http_client_init(&options);
  int code = -1;
  if (client) {
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, json.c_str(), json.length());
    if (esp_http_client_perform(client) == ESP_OK) code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (code == 200) {
      JsonDocument reply;
      if (deserializeJson(reply, response.data, response.used) || reply["status"].as<int>() != 1) code = -1;
    }
  }
  return code ? code : -1;
}

void pushTask(void *) {
  result.store(sendMessage());
  vTaskDelete(nullptr);
}
}

void pushoverTest(const char *text) {
  snprintf(testText, sizeof(testText), "%s", text);
}

const char *pushoverStatus() {
  if (!config.pushover.enable) return config.lang == 0 ? "inaktiv" : "inactive";
  if (!config.pushover.token[0] || !config.pushover.user_key[0]) {
    return config.lang == 0 ? "Zugangsdaten fehlen" : "Credentials missing";
  }
  if (busy) return config.lang == 0 ? "Versand läuft" : "Sending";
  if (lastResult == 200) return config.lang == 0 ? "Von Pushover angenommen" : "Accepted by Pushover";
  if (lastResult) return config.lang == 0 ? "Versand fehlgeschlagen" : "Delivery failed";
  return config.lang == 0 ? "Bereit" : "Ready";
}

void pushoverCyclic() {
  if (busy) {
    const int completed = result.exchange(0);
    if (!completed) return;
    busy = false;
    lastResult = completed;
    lastRequest = millis();
    if (completed == 200) {
      delivered = job.sequence;
      retryDelay = 1000;
    } else {
      ESP_LOGW(tag, "Notification failed (HTTP %d)", completed);
      retryDelay = completed >= 400 && completed < 500 ? 300000 : 30000;
    }
  }

  if (millis() - lastRequest < retryDelay) return;
  if (delivered) {
    if (!kesselMarkDelivered(delivered, KESSEL_PUSHOVER)) {
      lastRequest = millis();
      retryDelay = 30000;
      return;
    }
    delivered = 0;
  }

  if (setupMode || !config.pushover.enable || !config.pushover.token[0] || !config.pushover.user_key[0] ||
      !(wifi.connected || eth.connected) || time(nullptr) < 1704067200 || EspSysUtil::OTA::getInstance().isActive()) return;

  const bool test = testText[0];
  const auto *record = test ? nullptr : kesselNextPending(KESSEL_PUSHOVER);
  if (!test && !record) return;
  job.sequence = test ? 0 : record->sequence;
  if (test) {
    job.title = config.wifi.hostname;
    job.text = testText;
  } else {
    formatNotification(*record, config.lang == 0);
  }
  snprintf(job.token, sizeof(job.token), "%s", config.pushover.token);
  snprintf(job.user, sizeof(job.user), "%s", config.pushover.user_key);
  if (xTaskCreate(pushTask, "pushover", 8192, nullptr, 1, nullptr) == pdPASS) {
    busy = true;
    if (test) testText[0] = '\0';
  } else {
    lastRequest = millis();
    retryDelay = 30000;
    ESP_LOGW(tag, "Cannot start notification task");
  }
}
