// Exercise production discovery, protocol and SMS publishing with an in-memory broker.
#include <basics.h>
#include <WiFiMgn.h>
#include <kessel.h>
#include <cassert>
#include <cmath>
#include <map>
#include <vector>

s_config config{};
s_wifi wifi{true, -34, 85, "192.0.2.1"};

namespace {
KesselRecord records[KESSEL_RECORD_LIMIT]{};
KesselModem modem([](const char *) { return true; }, [](uint32_t) { return true; }, [](const char *) { return true; });
uint32_t latest = 0, revision = 0, sent = 0;
bool storage = true;
uint32_t pending = 0;
const std::string smsTopic = KESSEL_MQTT_TOPIC "/sms";
std::string subscription;
std::map<std::string, std::string> messages;
std::vector<std::string> events;
const std::string state = KESSEL_MQTT_TOPIC "/ha/state";
const std::string discovery = "homeassistant/device/kessel_112233445566/config";

void cycle() {
  tick += 1100;
  modem.cyclic(tick);
  mqttCustomCyclic();
}

void sms(const char *text) {
  auto &record = records[latest++ % KESSEL_RECORD_LIMIT];
  record = {};
  record.sequence = latest;
  record.receivedAt = 1798271531;
  record.text.reset(new char[strlen(text) + 1]);
  strcpy(record.text.get(), text);
  cycle();
}

JsonDocument parse(const std::string &value) {
  JsonDocument doc;
  assert(!deserializeJson(doc, value));
  return doc;
}
} // namespace

const KesselModem &kesselModem() { return modem; }
uint32_t kesselLatestSequence() { return latest; }
uint32_t kesselAckRevision() { return revision; }
uint32_t kesselLostDeliveries() { return 0; }
bool kesselUartActive() { return true; }
bool kesselStorageAvailable() { return storage; }
const KesselRecord *kesselRecord(uint32_t s) {
  return s && s <= latest && latest - s < KESSEL_RECORD_LIMIT ? &records[(s - 1) % KESSEL_RECORD_LIMIT] : nullptr;
}
size_t kesselHistorySize() { return latest < KESSEL_RECORD_LIMIT ? latest : KESSEL_RECORD_LIMIT; }
const KesselRecord *kesselHistoryAt(size_t i) { return kesselRecord(latest - kesselHistorySize() + i + 1); }
const KesselRecord *kesselNextRecord(uint32_t s) {
  for (size_t i = 0; i < kesselHistorySize(); ++i) if (kesselHistoryAt(i)->sequence > s) return kesselHistoryAt(i);
  return nullptr;
}
const KesselRecord *kesselNextPending(KesselDelivery) { return kesselRecord(pending); }
bool kesselMarkDelivered(uint32_t sequence, KesselDelivery delivery) {
  assert(delivery == KESSEL_MQTT && pending == sequence);
  pending = 0;
  return true;
}

bool mqttIsConnected() { return true; }
uint16_t mqttPublishQoS1(const char *topic, const char *payload) {
  assert(topic == smsTopic);
  messages[topic] = payload;
  return 1;
}
const char *addTopic(const char *suffix) {
  static std::string topic;
  topic = std::string(config.mqtt.topic) + suffix;
  return topic.c_str();
}
void mqttSubscribe(const char *topic) { subscription = topic; }
void mqttUnsubscribe(const char *topic) {
  assert(subscription == topic);
  subscription.clear();
}
bool mqttPublish(const char *topic, const char *payload, boolean retained) {
  ++sent;
  if (std::string(topic) == KESSEL_MQTT_TOPIC "/ha/event") {
    assert(!retained);
    events.emplace_back(payload);
  }
  if (topic == state) assert(retained);
  messages[topic] = payload;
  return true;
}

int main() {
  config.mqtt.enable = true;
  mqttCustomConnected();
  cycle();
  assert(sent == 1 && subscription.empty()); // Just the existing online status.
  config.mqtt.ha_enable = true;
  cycle();
  assert(subscription == "homeassistant/status");
  const auto initial = parse(messages.at(discovery));
  assert(initial["components"].size() == 17);
  assert(initial["components"]["message"]["state_topic"] == KESSEL_MQTT_TOPIC "/ha/event");
  assert(initial["state_topic"] == state);
  assert(parse(messages.at(state))["backwater"].isNull());
  assert(parse(messages.at(state))["received_at"].isNull());

  modem.begin(tick);
  for (const auto byte : std::string("AT\r")) modem.receive(byte, ++tick);
  cycle();
  assert(parse(messages.at(state))["rs232"] == "ON");
  // cycle() advances by 1.1 s. Minute polls must never cause a spurious OFF.
  const auto firstContact = tick;
  const auto afterConnect = sent;
  for (int i = 0; i < 3; ++i) {
    tick += 58000;
    cycle();
    for (const auto byte : std::string("AT\r")) modem.receive(byte, ++tick);
    cycle();
  }
  assert(tick - firstContact > 180000 && sent == afterConnect);
  tick += 177000;
  cycle();
  assert(parse(messages.at(state))["rs232"] == "ON");
  tick += 1000;
  cycle();
  assert(parse(messages.at(state))["rs232"] == "OFF");
  for (const auto byte : std::string("AT\r")) modem.receive(byte, ++tick);
  cycle();
  assert(parse(messages.at(state))["rs232"] == "ON");

  const auto before = sent;
  mqttCustomMessage("other/status", "online", 6);
  cycle();
  mqttCustomMessage("homeassistant/status", "offline", 7);
  cycle();
  assert(sent == before);
  mqttCustomMessage("homeassistant/status", "online", 6);
  cycle();
  assert(sent == before + 2);

  sms("von: A E:074(Backwater)E:019(Power failure)E:072(Motor)");
  assert(events.size() == 3 && parse(events[0])["event_type"] == "alarm");
  assert(parse(events[2])["index"] == 2);
  assert(parse(messages.at(state))["unacknowledged"] == 3);
  assert(parse(messages.at(state))["last_id"] == "072");
  assert(parse(messages.at(state))["received_at"] == "2026-12-26T07:52:11Z");
  records[0].acknowledged = 7;
  ++revision;
  cycle();
  assert(parse(messages.at(state))["alarm"] == "OFF");
  assert(parse(messages.at(state))["backwater"] == "ON");
  sms("von: A E:201(Tone)");
  assert(parse(messages.at(state))["power_failure"] == "ON");
  assert(parse(events.back())["event_type"] == "info");
  sms("von: B E:083(Clear)");
  assert(parse(messages.at(state))["power_failure"].isNull());
  sms("von: A E:004(Tone)");
  assert(parse(messages.at(state))["backwater"] == "ON");
  sms("von: A E:042(Restored)E:083(Clear)");
  assert(parse(events.back())["event_type"] == "clear");
  assert(parse(messages.at(state))["power_failure"] == "OFF");
  assert(parse(messages.at(state))["backwater"] == "OFF");
  sms("E:074(No station)");
  assert(parse(messages.at(state))["backwater"].isNull());

  const auto count = events.size();
  mqttCustomConnected();
  cycle();
  assert(events.size() == count);

  const auto publishSms = [](const char *text) {
    pending = latest + 1;
    sms(text);
    const auto doc = parse(messages.at(smsTopic));
    assert(doc["sequence"] == latest);
    mqttCustomPublished(1);
    cycle();
    assert(!pending);
    return doc;
  };
  const char log[] = "von: RUECKSTAU E:010(Logbuch gelesen)E:010(Logbuch gelesen)";
  const auto first = publishSms(log);
  assert(first["events"].size() == 1 && first["events"][0]["event_id"] == "010");
  assert(first["text"] == log); // Raw MQTT field remains compatible.
  const auto second = publishSms(log);
  assert(first["received_at"] == second["received_at"] && first["sequence"] != second["sequence"]);
  assert(events.size() == count + 2 && parse(events.back())["sequence"] == latest);
  const auto mixed = publishSms("von: RUECKSTAU E:072(Motor)E:072(Motor)E:080(Klappe ge|ffnet)");
  assert(mixed["station"] == "RUECKSTAU" && mixed["events"].size() == 2);
  assert(mixed["events"][0]["alarm"] == true && mixed["events"][1]["alarm"] == false);
  assert(mixed["events"][1]["index"] == 2 && mixed["events"][1]["event_text"] == "Klappe geöffnet");
  assert(events.size() == count + 4 && parse(events.back())["index"] == 2);
  assert(parse(messages.at(state))["last_message"] == "Klappe geöffnet");
  assert(parse(messages.at(state))["unacknowledged"] == 2);
  const auto transitions = publishSms("von: A E:019(Off)E:042(On)E:019(Off)");
  assert(transitions["events"].size() == 2 && parse(messages.at(state))["last_id"] == "019");
  assert(parse(messages.at(state))["power_failure"] == "ON");
  const auto invalid = publishSms("von: A E:999(Unknown)E:07");
  assert(invalid["incomplete"] == true && invalid["events"][0]["unknown"] == true);
  assert(parse(events.back())["unknown"] == true && parse(events.back())["event_type"] == "info");
  const auto stats = publishSms("von: RUECKSTAU Netz 00010.4h Netzausf. 00186.8h R.stau 0000.0h R.Stau 0000x Klappe 0008x");
  assert(stats["events"].size() == 0 && stats["statistics"]["backwater_hours"] == 0);
  assert(std::abs(stats["statistics"]["mains_hours"].as<double>() - 10.4) < 0.001);
  assert(std::abs(stats["statistics"]["outage_hours"].as<double>() - 186.8) < 0.001);
  assert(stats["statistics"]["backwater_count"] == 0 && stats["statistics"]["flap_count"] == 8);
  assert(parse(events.back())["event_id"].isNull() && parse(messages.at(state))["station"] == "RUECKSTAU");
  const auto feed = [](const std::string &bytes) {
    for (const auto byte : bytes) modem.receive(byte, ++tick);
    cycle();
  };
  feed("AT+CMGS=\"+49123\"\rvon: A E:072(Motor)\032");
  assert(modem.requestAck(tick));
  feed("AT+CMGL=4\r");
  feed("AT+CMGS=\"+49123\"\rvon: A E:201(Ton)\032");
  assert(parse(messages.at(state))["ack_code"] == "tone");
  feed("AT+CMGS=\"+49123\"\rvon: A E:202(Fehler)\032");
  assert(parse(messages.at(state))["ack_code"] == "confirmed");
  assert(parse(messages.at(state))["alarm"] == "ON");
  strcpy(config.mqtt.ha_device, "New name");
  config.lang = 1;
  cycle();
  const auto renamed = parse(messages.at(discovery));
  assert(renamed["device"]["name"] == "New name");
  assert(renamed["components"]["alarm"]["uniq_id"] == initial["components"]["alarm"]["uniq_id"]);
  assert(renamed["components"]["last_id"]["name"] == "Last message ID");
  strcpy(config.mqtt.ha_topic, "test");
  cycle();
  assert(messages.at(discovery).empty() && subscription == "test/status");

  for (size_t i = 0; i < KESSEL_RECORD_LIMIT; ++i) sms("von: A E:072(Motor)");
  assert(parse(messages.at(state))["unacknowledged"] == KESSEL_RECORD_LIMIT);
  assert(parse(messages.at(state))["backwater"].isNull());
  storage = false;
  ++revision;
  cycle();
  assert(parse(messages.at(state))["alarm"].isNull());
  config.mqtt.ha_enable = false;
  cycle();
  assert(subscription.empty() && messages.at(state).empty());
  assert(messages.at("test/device/kessel_112233445566/config").empty());
}
