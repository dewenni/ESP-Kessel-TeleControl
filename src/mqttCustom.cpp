#include <ArduinoJson.h>
#include <atomic>
#include <kessel.h>
#include <mqtt.h>
#include <mqttDiscovery.h>

namespace {
std::atomic<uint16_t> acknowledgement{0};
uint16_t packet = 0;
uint32_t sequence = 0;
bool delivered = false;
uint32_t retryAt = 0;
}

void mqttCustomMessage(const char *topic, const char *payload, size_t length) {
  // The only subscription is the HA birth topic. Never accept device commands.
  if (length == 6 && !memcmp(payload, "online", 6)) mqttDiscoveryBirth(topic);
}

void mqttCustomPublished(uint16_t packetId) {
  acknowledgement.store(packetId);
}

void mqttCustomConnected() {
  packet = 0;
  acknowledgement.store(0);
  mqttPublish(addTopic("/status"), "online", true);
  mqttDiscoveryConnected();
}

void mqttCustomCyclic() {
  if (!mqttIsConnected()) return;
  mqttDiscoveryCyclic();

  if (packet && acknowledgement.exchange(0) == packet) {
    packet = 0;
    delivered = true;
  }
  if (delivered) {
    if (millis() - retryAt < 1000) return;
    if (!kesselMarkDelivered(sequence, KESSEL_MQTT)) {
      retryAt = millis();
      return;
    }
    delivered = false;
  }
  if (packet) return;

  const auto *record = kesselNextPending(KESSEL_MQTT);
  if (!record) return;
  JsonDocument doc;
  doc["sequence"] = record->sequence;
  if (record->receivedAt) doc["received_at"] = record->receivedAt;
  else doc["received_at"] = nullptr;
  doc["text"] = record->text;
  char station[KESSEL_SMS_SIZE];
  kesselStation(record->text, station, sizeof(station));
  doc["station"] = station;

  JsonArray events = doc["events"].to<JsonArray>();
  const char *cursor = record->text;
  KesselEvent event;
  while (nextKesselEvent(cursor, event)) {
    JsonObject item = events.add<JsonObject>();
    item["event_id"] = event.id;
    item["event_text"] = String(event.text, event.length);
    item["alarm"] = kesselIsAlarm(event.id);
  }

  String payload;
  if (!doc.overflowed() && serializeJson(doc, payload) != 0) {
    sequence = record->sequence;
    packet = mqttPublishQoS1(addTopic("/sms"), payload.c_str());
  }
}
