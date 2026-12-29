#include <basics.h>
#include <WiFiMgn.h>
#include <kessel.h>
#include <mqttDiscovery.h>
#include <atomic>
#include <string>
#include <tuple>

namespace {
char deviceId[24];
char activePrefix[sizeof(config.mqtt.ha_topic)]{};
char activeName[sizeof(config.mqtt.ha_device)]{};
int activeLanguage = -1;
bool discoveryPending = false;
char birthTopic[sizeof(config.mqtt.ha_topic) + 7];
std::atomic<bool> birthPending{false};
uint32_t lastEventSequence = 0;
bool newConnection = false;

bool publishJson(const char *topic, const JsonDocument &doc, bool retained) {
  if (doc.overflowed()) return false;
  std::string payload;
  const size_t size = measureJson(doc);
  payload.reserve(size);
  return serializeJson(doc, payload) == size && mqttPublish(topic, payload.c_str(), retained);
}

void discoveryTopic(char (&topic)[112], const char *prefix) {
  snprintf(topic, sizeof(topic), "%s/device/%s/config", prefix, deviceId);
}

// A single discovery message registers all entities, including the event stream.
// Keep the identifier independent of the user-editable display name and topics.
bool publishDiscovery() {
  const auto &settings = config.mqtt;
  JsonDocument doc;
  JsonObject device = doc["device"].to<JsonObject>();
  device["identifiers"] = deviceId;
  device["name"] = settings.ha_device;
  device["model"] = "TeleControl";
  device["sw_version"] = VERSION;
  doc["origin"]["name"] = KESSEL_HOSTNAME;
  doc["origin"]["sw_version"] = VERSION;
  doc["state_topic"] = addTopic("/ha/state");
  const std::string availability = addTopic("/status");
  JsonObject components = doc["components"].to<JsonObject>();
  auto entity = [&](const char *key, const char *de, const char *en, const char *platform,
                    const char *deviceClass = nullptr, bool diagnostic = false) {
    JsonObject item = components[key].to<JsonObject>();
    // Home Assistant abbreviations keep the repeated keys small on the ESP.
    item["p"] = platform;
    item["name"] = config.lang == 0 ? de : en;
    char id[64];
    snprintf(id, sizeof(id), "%s_%s", deviceId, key);
    item["uniq_id"] = id;
    if (deviceClass) item["device_class"] = deviceClass;
    if (diagnostic) item["entity_category"] = "diagnostic";
    if (strcmp(key, "online")) item["avty_t"] = availability;
    if (strcmp(key, "online") && strcmp(platform, "event")) {
      char value[80];
      snprintf(value, sizeof(value), "{{ value_json.%s }}", key);
      item["val_tpl"] = value;
    }
    return item;
  };
  entity("unacknowledged", "Unquittierte Alarme", "Unacknowledged alarms", "sensor")["state_class"] = "measurement";
  entity("alarm", "Alarm unquittiert", "Unacknowledged alarm", "binary_sensor", "problem");
  entity("backwater", "Rückstau gemeldet", "Backwater reported", "binary_sensor", "problem");
  entity("power_failure", "Netzausfall gemeldet", "Power failure reported", "binary_sensor", "problem");
  entity("last_message", "Letzte Meldung", "Last message", "sensor");
  entity("last_id", "Letzte Meldungs-ID", "Last message ID", "sensor");
  entity("received_at", "Letzte Empfangszeit", "Last received", "sensor", "timestamp");
  entity("station", "Station", "Station", "sensor");
  entity("ack", "Quittierungsstatus der Comfort", "Comfort acknowledgement", "sensor");
  auto event = entity("message", "Neue Meldung", "New message", "event");
  event["state_topic"] = addTopic("/ha/event");
  auto types = event["event_types"].to<JsonArray>();
  for (auto type : {"alarm", "info", "clear"}) types.add(type);

  auto online = entity("online", "ESP erreichbar", "ESP online", "binary_sensor", "connectivity", true);
  online["state_topic"] = availability;
  online["payload_on"] = "online";
  online["payload_off"] = "offline";
  entity("rs232", "AT-Dialog aktiv", "AT traffic active", "binary_sensor", "connectivity", true);
  entity("serial_errors", "Serielle Fehler", "Serial errors", "sensor", nullptr, true)["state_class"] = "total_increasing";
  entity("lost", "Verlorene Zustellungen", "Lost deliveries", "sensor", nullptr, true)["state_class"] = "total_increasing";
  entity("firmware", "Firmwareversion", "Firmware version", "sensor", nullptr, true);
  entity("network", "Netzwerk", "Network", "sensor", nullptr, true);
  entity("ip", "IP-Adresse", "IP address", "sensor", nullptr, true);

  char topic[112];
  discoveryTopic(topic, settings.ha_topic);
  return publishJson(topic, doc, false);
}

// States have a 255-character limit in Home Assistant. Never split a UTF-8 character.
std::string sensorText(std::string text) {
  if (text.size() > 255) {
    size_t length = 255;
    while ((text[length] & 0xc0) == 0x80) --length;
    text.resize(length);
  }
  return text;
}

void addHistory(JsonDocument &doc, uint32_t latest) {
  KesselRecentAlarms alarms;
  const char *power = nullptr, *backwater = nullptr;
  const auto *last = kesselRecord(latest);
  const auto station = last ? kesselStationName(last->text) : std::string_view{};
  KesselEvent lastEvent{};
  const uint32_t count = latest < KESSEL_RECORD_LIMIT ? latest : KESSEL_RECORD_LIMIT;
  for (uint32_t left = count; left; --left) {
    const auto *record = kesselRecord(latest - left + 1);
    if (!record) continue;
    alarms.add(record->text, record->sequence, record->acknowledged);
    const bool sameStation = !station.empty() && kesselStationName(record->text) == station;
    // Replay the original transitions for state, including alarm → clear → alarm.
    const char *cursor = record->text;
    KesselEvent event;
    while (nextKesselEvent(cursor, event)) {
      if (record == last) lastEvent = event;
      if (!sameStation) continue;
      const std::string_view id(event.id);
      if (id == "019") power = "ON";
      if (id == "074") backwater = "ON";
      const auto clear = kesselClearedAlarm(id);
      if (clear == "019") power = "OFF";
      if (clear == "074") backwater = "OFF";
    }
  }

  if (kesselStorageAvailable()) {
    doc["unacknowledged"] = alarms.total;
    doc["alarm"] = alarms.total ? "ON" : "OFF";
  } else {
    doc["unacknowledged"] = nullptr;
    doc["alarm"] = nullptr;
  }
  doc["power_failure"] = power;
  doc["backwater"] = backwater;
  doc["station"] = nullptr;
  doc["last_id"] = nullptr;
  doc["last_message"] = nullptr;
  doc["received_at"] = nullptr;
  if (!last) return;
  if (!station.empty()) doc["station"] = sensorText(kesselUtf8(station));
  if (lastEvent.text) {
    doc["last_id"] = std::string(lastEvent.id);
    doc["last_message"] = sensorText(kesselUtf8(lastEvent.value()));
  } else {
    doc["last_message"] = sensorText(KesselSms(last->text).summary(config.lang == 0));
  }
  if (last->receivedAt) {
    const time_t received = last->receivedAt;
    tm utc{};
    char timestamp[24];
    if (gmtime_r(&received, &utc) && strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc)) {
      doc["received_at"] = timestamp;
    }
  }
}

struct State {
  uint32_t sequence, revision, errors, lost;
  ComfortAck ack;
  bool traffic, ethernet, wlan;
  char ip[20];

  bool operator==(const State &other) const {
    return std::tie(sequence, revision, errors, lost, ack, traffic, ethernet, wlan) ==
           std::tie(other.sequence, other.revision, other.errors, other.lost, other.ack,
                    other.traffic, other.ethernet, other.wlan) && !strcmp(ip, other.ip);
  }
};

const char *ackLabel(ComfortAck ack) {
  const bool de = config.lang == 0;
  switch (ack) {
  case ComfortAck::Ready: return de ? "Quittierung möglich" : "Ready to acknowledge";
  case ComfortAck::Queued: return de ? "Quittierung angefordert" : "Acknowledgement requested";
  case ComfortAck::Sent: return de ? "Antwort-SMS übertragen" : "Reply SMS sent";
  case ComfortAck::ToneConfirmed: return de ? "Ton quittiert (201)" : "Buzzer silenced (201)";
  case ComfortAck::ToneOnly: return de ? "Nur Ton quittiert (201)" : "Buzzer only (201)";
  case ComfortAck::Confirmed: return de ? "Fehler quittiert (202)" : "Fault acknowledged (202)";
  case ComfortAck::Expired: return de ? "Anfrage verfallen" : "Request expired";
  case ComfortAck::Unconfirmed: return de ? "Keine Rückmeldung" : "No reply";
  case ComfortAck::Failed: return de ? "Übertragung fehlgeschlagen" : "Transmission failed";
  default: return de ? "Keine Quittierung möglich" : "Acknowledgement unavailable";
  }
}

bool publishState(const State &state) {
  JsonDocument doc;
  addHistory(doc, state.sequence);
  doc["ack"] = ackLabel(state.ack);
  doc["ack_code"] = comfortAckName(state.ack);
  doc["rs232"] = state.traffic ? "ON" : "OFF";
  if (!kesselUartActive()) doc["rs232"] = nullptr;
  doc["serial_errors"] = state.errors;
  doc["lost"] = state.lost;
  doc["firmware"] = VERSION;
  doc["network"] = state.ethernet ? (state.wlan ? "Ethernet + WiFi" : "Ethernet") : "WiFi";
  doc["ip"] = state.ip;
  return publishJson(addTopic("/ha/state"), doc, true);
}

// One live event per distinct code and text in each SMS.
// Replaying the persistent QoS 1 /sms queue must never re-trigger automations.
void publishEvents(const KesselRecord &record) {
  JsonDocument doc;
  doc["sequence"] = record.sequence;
  if (record.receivedAt) doc["received_at"] = record.receivedAt;
  else doc["received_at"] = nullptr;
  const KesselSms sms(record.text);
  doc["station"] = kesselUtf8(sms.station);
  if (sms.incomplete) doc["incomplete"] = true;
  for (const auto &event : sms) {
    doc["index"] = event.index;
    doc["event_id"] = event.id;
    doc["event_text"] = kesselUtf8(event.value());
    doc["unknown"] = !kesselKnownCode(event.id);
    doc["event_type"] = kesselIsAlarm(event.id) ? "alarm"
                        : kesselClearedAlarm(event.id).empty() ? "info" : "clear";
    if (!publishJson(addTopic("/ha/event"), doc, false)) return;
  }
  if (!sms.count) {
    doc["event_type"] = "info";
    doc["event_id"] = nullptr;
    doc["event_text"] = sms.summary(config.lang == 0);
    doc["index"] = 0;
    publishJson(addTopic("/ha/event"), doc, false);
  }
}
} // namespace

void mqttDiscoveryConnected() {
  newConnection = true;
  lastEventSequence = kesselLatestSequence();
  discoveryPending = true;
}

void mqttDiscoveryBirth(const char *topic) {
  // Single producer (AsyncTCP), single consumer (loop). Don't read mutable
  // settings here, or overwrite the topic until the loop has consumed it.
  if (birthPending.load() || strlen(topic) >= sizeof(birthTopic)) return;
  strcpy(birthTopic, topic);
  birthPending.store(true);
}

void mqttDiscoveryCyclic() {
  const auto &settings = config.mqtt;
  if (!settings.ha_enable && !*activePrefix) {
    if (birthPending.load()) birthPending.store(false);
    return;
  }
  static State previous{};
  static bool statePending = false;
  static uint32_t checked = 0;
  const uint32_t now = millis();
  const auto latest = kesselLatestSequence();
  // Check changing diagnostics at most once per second, but do not delay new SMS.
  if (!newConnection && now - checked < 1000 && (latest == lastEventSequence || discoveryPending) &&
      settings.ha_enable == bool(*activePrefix)) return;
  checked = now;
  const bool prefixChanged = strcmp(activePrefix, settings.ha_topic);
  char status[80];
  if (*activePrefix && (!settings.ha_enable || prefixChanged)) {
    char old[112];
    discoveryTopic(old, activePrefix);
    if (!mqttPublish(old, "", true)) return;
    if (!newConnection) {
      snprintf(status, sizeof(status), "%s/status", activePrefix);
      mqttUnsubscribe(status);
    }
    *activePrefix = 0;
    if (!settings.ha_enable) {
      mqttPublish(addTopic("/ha/state"), "", true);
      return;
    }
  }

  if (newConnection || !*activePrefix) {
    snprintf(deviceId, sizeof(deviceId), "kessel_%012llx", static_cast<unsigned long long>(ESP.getEfuseMac()));
    snprintf(status, sizeof(status), "%s/status", settings.ha_topic);
    mqttSubscribe(status);
    if (!*activePrefix) lastEventSequence = latest;
    strcpy(activePrefix, settings.ha_topic);
    newConnection = false;
    discoveryPending = true;
  }
  if (birthPending.load()) {
    snprintf(status, sizeof(status), "%s/status", activePrefix);
    if (!strcmp(birthTopic, status)) discoveryPending = true;
    birthPending.store(false);
  }
  if (discoveryPending || activeLanguage != config.lang || strcmp(activeName, settings.ha_device)) {
    discoveryPending = !publishDiscovery();
    if (discoveryPending) return;
    activeLanguage = config.lang;
    strcpy(activeName, settings.ha_device);
    statePending = true;
  }

  if (latest - lastEventSequence > KESSEL_RECORD_LIMIT) lastEventSequence = latest - KESSEL_RECORD_LIMIT;
  while (lastEventSequence < latest) {
    if (const auto *record = kesselRecord(++lastEventSequence)) publishEvents(*record);
  }
  const auto &modem = kesselModem();
  State current{latest, kesselAckRevision(), modem.errors(), kesselLostDeliveries(), modem.ackState(),
                modem.trafficActive(now), eth.connected, wifi.connected, {}};
  snprintf(current.ip, sizeof(current.ip), "%s", eth.connected ? eth.ipAddress : wifi.ipAddress);
  if (statePending || !(current == previous)) {
    statePending = !publishState(current);
    if (!statePending) previous = current;
  }
}
