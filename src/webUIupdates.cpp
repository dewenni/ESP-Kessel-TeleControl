#include <basics.h>
#include <esp_timer.h>
#include <atomic>
#include <github.h>
#include <WiFiMgn.h>
#include <kessel.h>
#include <pushover.h>
#include <webUI.h>
#include <webUIhelper.h>
#include <webUIupdates.h>

namespace {
constexpr uint32_t historyBatchSize = 4;
enum class GitCheck { Idle, Checking, Success, Error };
std::atomic<GitCheck> gitCheck{GitCheck::Idle};
GithubReleaseInfo ghReleaseInfo;
bool gitReleaseReady = false;
bool gitUpdateDone = false;

void checkGitHubTask(void *) {
  // Keep the modem loop and watchdog running during the HTTPS lookup.
  gitCheck.store(ghGetLatestRelease(ghReleaseInfo) ? GitCheck::Success : GitCheck::Error);
  vTaskDelete(nullptr);
}

void processGitHubVersion() {
  const auto status = gitCheck.load();
  if (status == GitCheck::Idle || status == GitCheck::Checking) return;
  gitCheck.store(GitCheck::Idle);
  if (status == GitCheck::Error) {
    webUI.wsUpdateWebText("p00_dialog_git_version", "—", false);
    webUI.wsUpdateWebText("p11_git_state", "error", false);
    return;
  }
  webUI.wsUpdateWebText("p00_dialog_git_version", ghReleaseInfo.tag, false);
  webUI.wsUpdateWebHref("p00_dialog_git_version", ghReleaseInfo.url);
  const bool different = strcmp(ghReleaseInfo.tag, VERSION) != 0;
  gitReleaseReady = different && ghReleaseInfo.assetId > 0;
  webUI.wsUpdateWebText("p11_git_state", !different ? "current" : gitReleaseReady ? "ready" : "noasset", false);
}

void otaProgressCallback(int progress) {
  static muTimer progressTimer;
  kesselCyclic();
  if (progressTimer.cycleTrigger(1000)) {
    webUI.wsSendHeartbeat();
    webUI.wsUpdateWebText("p11_git_progress", static_cast<long>(progress), false);
  }
}

const char *gitUpdateError(int code) {
  switch (code) {
    case OTA_NULL_URL: return "Missing firmware";
    case OTA_CONNECT_ERROR: return "Connection error";
    case OTA_BEGIN_ERROR: return "Begin error";
    case OTA_WRITE_ERROR: return "Write error";
    case OTA_END_ERROR: return "End error";
    default: return "Unknown error";
  }
}

muTimer systemTimer;
JsonDocument jsonDoc;
char tmpMessage[64];

void receivedTime(JsonObject entry, time_t time, const char *field = "time") {
  if (!time) return;
  tm local{};
  if (!localtime_r(&time, &local)) return;
  char value[24];
  if (strftime(value, sizeof(value), "%Y-%m-%d %H:%M:%S", &local)) entry[field] = value;
}

uint32_t latestHistoryId() {
  const size_t count = kesselHistorySize();
  return count ? kesselHistoryAt(count - 1)->sequence : 0;
}

void updateKesselMessages() {
  const uint32_t latest = kesselLatestSequence();
  JsonDocument doc;
  doc["type"] = "kesselMessages";
  if (setupMode) doc["setup"] = true;
  doc["historyId"] = latestHistoryId();
  doc["canClear"] = !setupMode && kesselStorageAvailable() && kesselModem().ackState() != ComfortAck::Queued;
  if (const auto *record = kesselRecord(latest)) {
    JsonObject last = doc["last"].to<JsonObject>();
    last["sequence"] = record->sequence;
    const KesselSms sms(record->text.get());
    last["text"] = sms.summary(config.lang == 0);
    last["station"] = kesselUtf8(sms.station);
    receivedTime(last, record->receivedAt);
  }

  const auto &data = kesselOperatingData();
  if (data.sequence) {
    JsonObject stats = doc["statistics"].to<JsonObject>();
    stats["sequence"] = data.sequence;
    receivedTime(stats, data.receivedAt);
    stats["station"] = kesselUtf8(data.station);
    stats["mains_hours"] = data.mainsHours;
    stats["outage_hours"] = data.outageHours;
    stats["backwater_hours"] = data.backwaterHours;
    stats["backwater_count"] = data.backwaterCount;
    stats["flap_count"] = data.flapCount;
  }

  doc["available"] = kesselStorageAvailable();
  const auto &modem = kesselModem();
  doc["comfortAck"] = comfortAckName(modem.ackState());
  doc["comfortStation"] = kesselUtf8(modem.ackStation());
  doc["canRequestAck"] = modem.canRequestAck() && !setupMode;
  JsonArray alarms = doc["alarms"].to<JsonArray>();
  for (bool acknowledged : {false, true}) {
    KesselRecentAlarms recent;
    for (size_t i = 0; i < kesselHistorySize(); ++i) {
      const auto *record = kesselHistoryAt(i);
      recent.add(record->text.get(), record->sequence, record->acknowledged, acknowledged);
    }
    doc[acknowledged ? "acknowledged" : "unacknowledged"] = recent.total;
    for (size_t i = recent.count; i > 0; --i) {
      const auto &alarm = recent.entries[i - 1];
      JsonObject entry = alarms.add<JsonObject>();
      entry["sequence"] = alarm.sequence;
      entry["index"] = alarm.eventIndex;
      entry["acknowledged"] = acknowledged;
      // The next group reuses recent's stack storage. Keep an owned copy of the ID.
      entry["id"] = String(alarm.event.id);
      entry["text"] = kesselUtf8(alarm.event.value());
      entry["state"] = alarm.state == KesselAlarmState::AwaitingClear ? "pending"
                       : alarm.state == KesselAlarmState::Cleared ? "cleared" : "unknown";
      if (const auto *record = kesselRecord(alarm.sequence)) receivedTime(entry, record->receivedAt);
      if (const auto *record = kesselRecord(alarm.clearedSequence)) receivedTime(entry, record->receivedAt, "clearedAt");
    }
  }
  if (!doc.overflowed()) webUI.wsUpdateWebJSON(doc);
}

void updateSystemInfoElements(bool initial = false) {
  if (EspSysUtil::OTA::getInstance().isActive()) return;

  webUI.initJsonBuffer(jsonDoc);

  // Network information
  updateWiFiSignal();
  const bool wifiConnected = wifiIsConnected();
  webUI.addJson(jsonDoc, "p09_wifi_ip", wifi.ipAddress);
  webUI.addJson(jsonDoc, "p09_wifi_status", wifiConnected ? WEB_TXT::CONNECTED[config.lang] : WEB_TXT::NOT_CONNECTED[config.lang]);
  if (wifiConnected) {
    snprintf(tmpMessage, sizeof(tmpMessage), "%i %%", wifi.signal);
    webUI.addJson(jsonDoc, "p09_wifi_signal", tmpMessage);
    snprintf(tmpMessage, sizeof(tmpMessage), "%ld dbm", wifi.rssi);
    webUI.addJson(jsonDoc, "p09_wifi_rssi", tmpMessage);
  } else {
    webUI.addJson(jsonDoc, "p09_wifi_signal", "—");
    webUI.addJson(jsonDoc, "p09_wifi_rssi", "—");
  }

  if (!wifiConnected) {
    webUI.addJson(jsonDoc, "p00_wifi_icon", "i_wifi_nok");
  } else if (wifi.rssi < -80) {
    webUI.addJson(jsonDoc, "p00_wifi_icon", "i_wifi_1");
  } else if (wifi.rssi < -70) {
    webUI.addJson(jsonDoc, "p00_wifi_icon", "i_wifi_2");
  } else if (wifi.rssi < -60) {
    webUI.addJson(jsonDoc, "p00_wifi_icon", "i_wifi_3");
  } else {
    webUI.addJson(jsonDoc, "p00_wifi_icon", "i_wifi_4");
  }

  webUI.addJson(jsonDoc, "p09_eth_ip", strlen(eth.ipAddress) ? eth.ipAddress : "-.-.-.-");
  webUI.addJson(jsonDoc, "p09_eth_status", eth.connected ? WEB_TXT::CONNECTED[config.lang] : WEB_TXT::NOT_CONNECTED[config.lang]);

  if (config.eth.enable) {
    if (eth.connected) {
      webUI.addJson(jsonDoc, "p00_eth_icon", "i_eth_ok");
      snprintf(tmpMessage, sizeof(tmpMessage), "%d Mbps", eth.linkSpeed);
      webUI.addJson(jsonDoc, "p09_eth_link_speed", tmpMessage);
      webUI.addJson(jsonDoc, "p09_eth_full_duplex", eth.fullDuplex ? WEB_TXT::FULL_DUPLEX[config.lang] : "---");

    } else {
      webUI.addJson(jsonDoc, "p00_eth_icon", "i_eth_nok");
      webUI.addJson(jsonDoc, "p09_eth_link_speed", "---");
      webUI.addJson(jsonDoc, "p09_eth_full_duplex", "---");
    }
  } else {
    webUI.addJson(jsonDoc, "p00_eth_icon", "");
    webUI.addJson(jsonDoc, "p09_eth_link_speed", "---");
    webUI.addJson(jsonDoc, "p09_eth_full_duplex", "---");
  }

  // MQTT Status
  webUI.addJson(jsonDoc, "p09_mqtt_status", config.mqtt.enable ? WEB_TXT::ACTIVE[config.lang] : WEB_TXT::INACTIVE[config.lang]);
  const char *mqttConnection = mqttIsConnecting() ? WEB_TXT::CONNECTING[config.lang]
                              : mqttIsConnected() ? WEB_TXT::CONNECTED[config.lang] : WEB_TXT::NOT_CONNECTED[config.lang];
  webUI.addJson(jsonDoc, "p09_mqtt_connection", mqttConnection);
  webUI.addJson(jsonDoc, "p12_mqtt_connection", mqttConnection);
  const char *mqttConnectionState = !config.mqtt.enable || setupMode ? "inactive"
                                    : mqttIsConnecting() ? "connecting"
                                    : mqttIsConnected() ? "connected" : "disconnected";
  webUI.addJson(jsonDoc, "p12_mqtt_connection_state", mqttConnectionState);
  webUI.wsUpdateWebDisabled("p12_mqtt_test_btn", !config.mqtt.enable || setupMode || mqttIsReconnecting());

  if (mqttGetLastError() != nullptr) {
    webUI.addJson(jsonDoc, "p09_mqtt_last_err", mqttGetLastError());
  } else {
    webUI.addJson(jsonDoc, "p09_mqtt_last_err", "---");
  }

  // ESP informations
  const auto &firmware = getFirmwareInfo();
  const uint32_t firmwareSize = firmware.size;
  const uint32_t firmwareCapacity = firmware.capacity;
  const uint32_t heapSize = ESP.getHeapSize();
  const uint32_t freeHeap = ESP.getFreeHeap();
  if (firmwareCapacity) {
    webUI.addJson(jsonDoc, "p09_esp_flash_usage", firmware.usagePercent);
  } else {
    webUI.addJson(jsonDoc, "p09_esp_flash_usage", "--");
  }
  webUI.addJson(jsonDoc, "p09_firmware_size", firmwareSize / 1000.0f);
  webUI.addJson(jsonDoc, "p09_firmware_capacity", firmwareCapacity / 1000.0f);
  webUI.addJson(jsonDoc, "p09_heap_free", freeHeap / 1000.0f);
  if (heapSize) {
    webUI.addJson(jsonDoc, "p09_esp_heap_usage", (heapSize - freeHeap) * 100.0f / heapSize);
  } else {
    webUI.addJson(jsonDoc, "p09_esp_heap_usage", "--");
  }
  webUI.addJson(jsonDoc, "p09_esp_maxallocheap", ESP.getMaxAllocHeap() / 1000.0f);
  webUI.addJson(jsonDoc, "p09_esp_minfreeheap", ESP.getMinFreeHeap() / 1000.0f);

  // Uptime and restart reason
  char uptimeStr[64];
  getUptime(uptimeStr, sizeof(uptimeStr));
  webUI.addJson(jsonDoc, "p09_uptime", uptimeStr);

  // actual date and time
  webUI.addJson(jsonDoc, "p12_ntp_date", EspStrUtil::getDateStringWeb());
  webUI.addJson(jsonDoc, "p12_ntp_time", EspStrUtil::getTimeString());

  const auto &modem = kesselModem();
  const bool active = kesselUartActive();
  const bool german = config.lang == 0;
  const uint32_t now = millis();
  const char *status;
  if (!active) status = german ? "Nicht eingerichtet" : "Not configured";
  else if (modem.trafficTimedOut(now)) status = german ? "Modem-Timeout" : "Modem timeout";
  else if (modem.hasTraffic()) status = german ? "Modem aktiv" : "Modem active";
  else status = german ? "Warte auf AT-Dialog" : "Waiting for AT traffic";

  char age[24] = "—";
  if (active && modem.hasTraffic()) {
    const auto seconds = (now - modem.lastTraffic()) / 1000;
    snprintf(age, sizeof(age), "%lu s", static_cast<unsigned long>(seconds));
  }
  // Use the existing system tick. Send only changes and the initial value.
  const auto &data = kesselOperatingData();
  const uint32_t extra = data.extraTenths(esp_timer_get_time() / 1000000);
  static uint32_t previousExtra = 0;
  if (initial || extra != previousExtra) {
    char estimate[24]{};
    if (extra) {
      snprintf(estimate, sizeof(estimate), "%.1f h", data.mainsHours + extra / 10.0);
      if (german) {
        if (char *point = strchr(estimate, '.')) *point = ',';
      }
    }
    webUI.addJson(jsonDoc, "p01_mains_estimate", estimate);
    previousExtra = extra;
  }
  webUI.addJson(jsonDoc, "p01_rs232_status", status);
  webUI.addJson(jsonDoc, "p09_rs232_status", status);
  webUI.addJson(jsonDoc, "p01_rs232_age", age);
  webUI.addJson(jsonDoc, "p09_rs232_baud", active ? modem.baudrate() : 0);
  webUI.addJson(jsonDoc, "p09_rs232_rx", kesselRxBytes());
  webUI.addJson(jsonDoc, "p09_rs232_tx", kesselTxBytes());
  webUI.addJson(jsonDoc, "p09_rs232_errors", modem.errors());
  webUI.addJson(jsonDoc, "p09_lost_deliveries", kesselLostDeliveries());
  const char *statusText = !kesselStorageAvailable() || kesselStorageWriteError() ? WEB_TXT::ERROR[config.lang] :
                           kesselStorageFull() ? (config.lang == 0 ? "Voll" : "Full") : WEB_TXT::OK[config.lang];
  snprintf(tmpMessage, sizeof(tmpMessage), "%s · %u / %u SMS", statusText, unsigned(kesselHistorySize()), unsigned(KESSEL_RECORD_LIMIT));
  webUI.addJson(jsonDoc, "p09_kessel_storage", tmpMessage);
  webUI.addJson(jsonDoc, "p12_pushover_status", pushoverStatus());

  webUI.wsUpdateWebJSON(jsonDoc);
}

/**
 * *******************************************************************
 * @brief   update System informations
 * @param   none
 * @return  none
 * *******************************************************************/
void updateSystemInfoElementsStatic() {

  webUI.initJsonBuffer(jsonDoc);

  // Version informations
  webUI.addJson(jsonDoc, "p00_version", VERSION);
  webUI.addJson(jsonDoc, "p09_sw_version", VERSION);
  webUI.addJson(jsonDoc, "p00_dialog_version", VERSION);

  webUI.addJson(jsonDoc, "p09_sw_date", EspStrUtil::getBuildDateTime());

  // restart reason
  webUI.addJson(jsonDoc, "p09_restart_reason", EspSysUtil::RestartReason::get());

  webUI.wsUpdateWebJSON(jsonDoc);
}

} // namespace

void requestGitHubVersion() {
  if (gitUpdateDone || gitCheck.load() != GitCheck::Idle) return;
  gitReleaseReady = false;
  if (EspSysUtil::OTA::getInstance().isActive()) {
    webUI.wsUpdateWebText("p11_git_state", "failed", false);
    return;
  }
  webUI.wsUpdateWebText("p11_git_state", "checking", false);
  gitCheck.store(GitCheck::Checking);
  if (xTaskCreate(checkGitHubTask, "github-check", 8192, nullptr, 1, nullptr) != pdPASS) {
    gitCheck.store(GitCheck::Error);
  }
}

void requestGitHubUpdate(const char *version) {
  auto &ota = EspSysUtil::OTA::getInstance();
  auto &wdt = EspSysUtil::Wdt::getInstance();
  if (gitUpdateDone || gitCheck.load() != GitCheck::Idle) return;
  // Another browser may have started a local upload or checked a different release.
  if (ota.isActive() || !gitReleaseReady || strcmp(version, ghReleaseInfo.tag)) {
    webUI.wsUpdateWebText("p11_git_state", "failed", false);
    return;
  }
  gitReleaseReady = false;
  webUI.wsUpdateWebText("p11_git_progress", 0L, false);
  webUI.wsUpdateWebText("p11_git_state", "updating", false);
  ota.setActive(true);
  const bool watchdogActive = wdt.isActive();
  if (watchdogActive) wdt.disable();
  const int result = ghStartOtaUpdate(ghReleaseInfo, otaProgressCallback);
  ota.setActive(false);
  if (watchdogActive) wdt.enable();
  gitUpdateDone = result == OTA_SUCCESS;
  if (gitUpdateDone) {
    webUI.wsUpdateWebText("p11_git_progress", 100L, false);
    webUI.wsUpdateWebText("p11_git_state", "done", false);
    webUI.wsUpdateWebDialog("ota_update_done_dialog", "open");
    ESP_LOGI("WEB", "GitHub OTA update successful");
  } else {
    const char *error = gitUpdateError(result);
    webUI.wsUpdateWebText("p00_ota_upd_err", error, false);
    webUI.wsUpdateWebText("p11_git_state", "failed", false);
    webUI.wsUpdateWebDialog("ota_update_failed_dialog", "open");
    ESP_LOGE("WEB", "GitHub OTA update failed: %s", error);
  }
}

void webRequestComfortAck(uint32_t clientId, const char *value) {
  JsonDocument request;
  if (setupMode || EspSysUtil::OTA::getInstance().isActive() || deserializeJson(request, value) ||
      !request["sequence"].is<uint32_t>() || !kesselRequestComfortAck(request["sequence"].as<uint32_t>())) {
    JsonDocument reply;
    reply["type"] = "comfortAckRejected";
    webUI.wsSendClient(clientId, reply);
  }
  // The queued state is broadcast by webUIupdates, like subsequent transitions.
}

void webAcknowledgeAlarm(uint32_t clientId, const char *value) {
  JsonDocument request;
  if (deserializeJson(request, value) || !request["sequence"].is<uint32_t>() || !request["index"].is<uint8_t>() ||
      !kesselAcknowledge(request["sequence"].as<uint32_t>(), request["index"].as<uint8_t>())) {
    JsonDocument reply;
    reply["type"] = "kesselAckFailed";
    webUI.wsSendClient(clientId, reply);
    return;
  }
  updateKesselMessages();
}

void webClearKesselHistory(uint32_t clientId, const char *value) {
  JsonDocument request;
  const bool cleared = !setupMode && !EspSysUtil::OTA::getInstance().isActive() &&
      !deserializeJson(request, value) && request["confirm"].is<bool>() && request["confirm"].as<bool>() &&
      request["historyId"].is<uint32_t>() && kesselClearHistory(request["historyId"].as<uint32_t>());
  JsonDocument reply;
  reply["type"] = "kesselHistoryCleared";
  reply["success"] = cleared;
  webUI.wsSendClient(clientId, reply);
  if (cleared) updateKesselMessages();
}

void webReadKesselHistory(uint32_t clientId, const char *value) {
  JsonDocument request;
  if (deserializeJson(request, value) || !request["request"].is<uint32_t>() || !request["before"].is<uint32_t>()) return;

  const uint32_t latest = latestHistoryId();
  const uint32_t before = request["before"];
  size_t remaining = kesselHistorySize();
  while (remaining && before && kesselHistoryAt(remaining - 1)->sequence >= before) --remaining;
  uint32_t cursor = 0;

  JsonDocument reply;
  reply["type"] = "kesselHistory";
  reply["request"] = request["request"].as<uint32_t>();
  reply["latest"] = latest;
  reply["available"] = kesselStorageAvailable();
  JsonArray entries = reply["entries"].to<JsonArray>();
  size_t rows = 0;
  // Page by whole SMS, even when one message contains many events.
  for (uint32_t count = 0; count < historyBatchSize && remaining; ++count) {
    const auto *record = kesselHistoryAt(remaining - 1);
    const KesselSms sms(record->text.get());
    const size_t messageRows = sms.count ? sms.count : 1;
    if (rows && rows + messageRows > 16) break;
    --remaining;
    cursor = record->sequence;
    rows += messageRows;
    JsonObject entry = entries.add<JsonObject>();
    entry["sequence"] = record->sequence;
    entry["station"] = kesselUtf8(sms.station);
    receivedTime(entry, record->receivedAt);
    if (sms.incomplete) entry["incomplete"] = true;
    if (!sms.count) {
      entry["text"] = sms.summary(config.lang == 0);
      continue;
    }
    JsonArray events = entry["events"].to<JsonArray>();
    for (const auto &event : sms) {
      JsonObject item = events.add<JsonObject>();
      item["id"] = std::string(event.id);
      item["text"] = kesselUtf8(event.value());
      if (kesselIsAlarm(event.id)) item["alarm"] = true;
      if (!kesselKnownCode(event.id)) item["unknown"] = true;
    }
  }
  reply["next"] = remaining ? cursor : 0;
  webUI.wsSendClient(clientId, reply);
}

void updateAllElements() {
  webUI.wsUpdateWebLanguage(LANG::CODE[config.lang]);
  webUI.wsShowElementClass("setupModeBar", setupMode);
  webUI.wsShowElementClass("OPT_AUTH", setupMode || config.auth.enable);
  updateSystemInfoElementsStatic();
  if (gitUpdateDone) {
    webUI.wsUpdateWebText("p11_git_progress", 100L, false);
    webUI.wsUpdateWebText("p11_git_state", "done", false);
    webUI.wsUpdateWebDialog("ota_update_done_dialog", "open");
  } else if (gitCheck.load() == GitCheck::Checking) {
    webUI.wsUpdateWebText("p11_git_state", "checking", false);
  }
  updateSystemInfoElements(true);
  updateKesselMessages();
}

void webUIupdates() {
  if (EspSysUtil::OTA::getInstance().isActive()) return;
  processGitHubVersion();
  webUpdateLog();
  if (systemTimer.cycleTrigger(1000)) updateSystemInfoElements();

  static uint32_t lastSent = 0;
  const uint32_t latest = kesselLatestSequence();
  static ComfortAck lastAck = ComfortAck::Unavailable;
  const auto ack = kesselModem().ackState();
  if (latest != lastSent || ack != lastAck) {
    lastAck = ack;
    updateKesselMessages();
    lastSent = latest;
  }
}
