#include <basics.h>
#include <WiFiMgn.h>
#include <kessel.h>
#include <pushover.h>
#include <webUI.h>
#include <webUIhelper.h>
#include <webUIupdates.h>

namespace {
muTimer systemTimer;
JsonDocument jsonDoc;
char tmpMessage[64];

void receivedTime(JsonObject entry, const KesselRecord &record) {
  if (!record.receivedAt) return;
  const time_t time = record.receivedAt;
  tm local{};
  if (!localtime_r(&time, &local)) return;
  char value[24];
  if (strftime(value, sizeof(value), "%Y-%m-%d %H:%M:%S", &local)) entry["time"] = value;
}

void updateKesselMessages() {
  const uint32_t latest = kesselLatestSequence();
  JsonDocument doc;
  doc["type"] = "kesselMessages";
  if (const auto *record = kesselRecord(latest)) {
    JsonObject last = doc["last"].to<JsonObject>();
    last["sequence"] = record->sequence;
    last["text"] = record->text;
    char station[KESSEL_SMS_SIZE];
    kesselStation(record->text, station, sizeof(station));
    last["station"] = station;
    receivedTime(last, *record);
  }

  JsonArray alarms = doc["alarms"].to<JsonArray>();
  for (uint32_t offset = 0; offset < KESSEL_RECORD_LIMIT && offset < latest && alarms.size() < 12; ++offset) {
    const auto *record = kesselRecord(latest - offset);
    if (!record) continue;
    const char *cursor = record->text;
    KesselEvent event;
    while (alarms.size() < 12 && nextKesselEvent(cursor, event)) {
      if (!kesselIsAlarm(event.id)) continue;
      JsonObject entry = alarms.add<JsonObject>();
      entry["id"] = event.id;
      entry["text"] = String(event.text, event.length);
      receivedTime(entry, *record);
    }
  }
  if (!doc.overflowed()) webUI.wsUpdateWebJSON(doc);
}

void updateSystemInfoElements() {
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
  const char *status = active ? (german ? "Warte auf AT-Dialog" : "Waiting for AT traffic") : (german ? "Nicht eingerichtet" : "Not configured");
  char age[24] = "—";
  if (active && modem.hasTraffic()) {
    const auto seconds = (millis() - modem.lastTraffic()) / 1000;
    snprintf(age, sizeof(age), "%lu s", static_cast<unsigned long>(seconds));
    status = seconds < 15 ? (german ? "AT-Dialog aktiv" : "AT traffic active")
                          : (german ? "Warte auf AT-Dialog" : "Waiting for AT traffic");
  }
  webUI.addJson(jsonDoc, "p01_rs232_status", status);
  webUI.addJson(jsonDoc, "p09_rs232_status", status);
  webUI.addJson(jsonDoc, "p01_rs232_age", age);
  webUI.addJson(jsonDoc, "p09_rs232_baud", active ? modem.baudrate() : 0);
  webUI.addJson(jsonDoc, "p09_rs232_rx", kesselRxBytes());
  webUI.addJson(jsonDoc, "p09_rs232_tx", kesselTxBytes());
  webUI.addJson(jsonDoc, "p09_rs232_errors", modem.errors());
  webUI.addJson(jsonDoc, "p09_lost_deliveries", kesselLostDeliveries());
  webUI.addJson(jsonDoc, "p09_kessel_storage", kesselStorageAvailable() ? WEB_TXT::OK[config.lang] : WEB_TXT::ERROR[config.lang]);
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

void updateAllElements() {
  webUI.wsUpdateWebLanguage(LANG::CODE[config.lang]);
  webUI.wsShowElementClass("setupModeBar", setupMode);
  webUI.wsShowElementClass("OPT_AUTH", setupMode || config.auth.enable);
  updateSystemInfoElementsStatic();
  updateSystemInfoElements();
  updateKesselMessages();
}

void webUIupdates() {
  if (EspSysUtil::OTA::getInstance().isActive()) return;
  webUpdateLog();
  if (systemTimer.cycleTrigger(1000)) updateSystemInfoElements();

  static uint32_t lastSent = 0;
  const uint32_t latest = kesselLatestSequence();
  if (latest != lastSent) {
    updateKesselMessages();
    lastSent = latest;
  }
}
