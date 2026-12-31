
#include <basics.h>
#include <WiFiMgn.h>
#include <language.h>
#include <message.h>
#include <pushover.h>
#include <webUI.h>
#include <webUIhelper.h>
#include <webUIupdates.h>
#include <cerrno>

void webCallback(const char *elementId, const char *value) {

  ESP_LOGD("WEB", "Received - Element ID: %s", elementId);

  if (webUI.handleConfigFileCommand(elementId, value)) return;
  // EspWebUI keeps stored credentials masked. Tabbing out keeps their values.
  if (!strcmp(value, "XxXxXxXxXxX") &&
      (strstr(elementId, "_password") || !strcmp(elementId, "cfg_pushover_token") ||
       !strcmp(elementId, "cfg_pushover_user_key"))) return;
  if (!strcmp(elementId, "check_git_version") || !strcmp(elementId, "p11_check_git_btn")) {
    requestGitHubVersion();
    return;
  }
  if (!strcmp(elementId, "p00_update_btn")) {
    requestGitHubUpdate(value);
    return;
  }
  // OTA-Confirm
  if (strcmp(elementId, "p00_ota_confirm_btn") == 0) {
    webUI.wsUpdateWebDialog("ota_update_done_dialog", "close");
    EspSysUtil::RestartReason::saveLocal("ota update");
    yield();
    delay(1000);
    yield();
    ESP.restart();
  }

  // WiFi
  if (strcmp(elementId, "p12_wifi_ssid_scan_cmd") == 0) {
    requestWiFiSsidScan();
  }
  if (strcmp(elementId, "p12_wifi_ap_scan_cmd") == 0) {
    requestWiFiApScan(value);
  }
  if (strcmp(elementId, "cfg_wifi_bssid") == 0) {
    if (!setWiFiBssid(value)) {
      webUI.wsUpdateWebText("cfg_wifi_bssid", config.wifi.bssid, true);
    }
  }
  if (strcmp(elementId, "cfg_wifi_hostname") == 0) {
    snprintf(config.wifi.hostname, sizeof(config.wifi.hostname), "%s", *value ? value : KESSEL_HOSTNAME);
  }
  if (strcmp(elementId, "cfg_wifi_ssid") == 0) {
    if (strcmp(config.wifi.ssid, value) != 0) {
      setWiFiBssid("");
      webUI.wsUpdateWebText("cfg_wifi_bssid", "", true);
    }
    snprintf(config.wifi.ssid, sizeof(config.wifi.ssid), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_password") == 0) {
    snprintf(config.wifi.password, sizeof(config.wifi.password), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_power_save") == 0) {
    config.wifi.power_save = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_wifi_static_ip") == 0) {
    config.wifi.static_ip = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_wifi_ipaddress") == 0) {
    snprintf(config.wifi.ipaddress, sizeof(config.wifi.ipaddress), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_subnet") == 0) {
    snprintf(config.wifi.subnet, sizeof(config.wifi.subnet), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_gateway") == 0) {
    snprintf(config.wifi.gateway, sizeof(config.wifi.gateway), "%s", value);
  }
  if (strcmp(elementId, "cfg_wifi_dns") == 0) {
    snprintf(config.wifi.dns, sizeof(config.wifi.dns), "%s", value);
  }

  // Ethernet
  if (strcmp(elementId, "cfg_eth_enable") == 0) {
    config.eth.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_eth_hostname") == 0) {
    snprintf(config.eth.hostname, sizeof(config.eth.hostname), "%s", *value ? value : KESSEL_HOSTNAME);
  }
  if (strcmp(elementId, "cfg_eth_gpio_sck") == 0) {
    config.eth.gpio_sck = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_mosi") == 0) {
    config.eth.gpio_mosi = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_miso") == 0) {
    config.eth.gpio_miso = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_cs") == 0) {
    config.eth.gpio_cs = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_irq") == 0) {
    config.eth.gpio_irq = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_gpio_rst") == 0) {
    config.eth.gpio_rst = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_lvl_shift_en") == 0) {
    config.eth.lvl_shift_en = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_eth_gpio_lvl_shift") == 0) {
    config.eth.gpio_lvl_shift = strtoul(value, NULL, 10);
  }
  if (strcmp(elementId, "cfg_eth_static_ip") == 0) {
    config.eth.static_ip = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_eth_ipaddress") == 0) {
    snprintf(config.eth.ipaddress, sizeof(config.eth.ipaddress), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_subnet") == 0) {
    snprintf(config.eth.subnet, sizeof(config.eth.subnet), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_gateway") == 0) {
    snprintf(config.eth.gateway, sizeof(config.eth.gateway), "%s", value);
  }
  if (strcmp(elementId, "cfg_eth_dns") == 0) {
    snprintf(config.eth.dns, sizeof(config.eth.dns), "%s", value);
  }

  // Authentication
  if (strcmp(elementId, "cfg_auth_enable") == 0) {
    bool enable = EspStrUtil::stringToBool(value);
    if (enable && (!config.auth.user[0] || !config.auth.password[0])) {
      webUI.wsShowInfoMsg(config.lang == 0 ? "Zuerst WebUI-Benutzername und Passwort eingeben." : "Enter the WebUI username and password first.");
      webUI.wsUpdateWebState("cfg_auth_enable", false);
      return;
    }
    config.auth.enable = enable;
    applyWebAccessSettings();
  }
  if (strcmp(elementId, "cfg_auth_user") == 0) {
    if ((config.auth.enable && value[0] == '\0') || strlen(value) >= 64) return;
    snprintf(config.auth.user, sizeof(config.auth.user), "%s", value);
    applyWebAccessSettings();
  }
  if (strcmp(elementId, "cfg_auth_password") == 0) {
    if ((config.auth.enable && value[0] == '\0') || strlen(value) >= 64) return;
    snprintf(config.auth.password, sizeof(config.auth.password), "%s", value);
    applyWebAccessSettings();
  }

  if (strcmp(elementId, "cfg_service_password") == 0) {
    if (strlen(value) >= sizeof(config.service.password)) return;
    snprintf(config.service.password, sizeof(config.service.password), "%s", value);
  }
  // NTP-Server
  if (strcmp(elementId, "cfg_ntp_enable") == 0) {
    config.ntp.enable = EspStrUtil::stringToBool(value);
    ntpSetup();
  }
  if (strcmp(elementId, "cfg_ntp_server") == 0) {
    snprintf(config.ntp.server, sizeof(config.ntp.server), "%s", value);
    ntpSetup();
  }
  if (strcmp(elementId, "cfg_ntp_tz") == 0) {
    snprintf(config.ntp.tz, sizeof(config.ntp.tz), "%s", value);
    ntpSetup();
  }

  // MQTT
  if (strcmp(elementId, "p12_mqtt_test_btn") == 0) {
    mqttReconnect();
    if (mqttIsReconnecting()) {
      webUI.wsUpdateWebText("p12_mqtt_connection", WEB_TXT::CONNECTING[config.lang], true);
      webUI.wsUpdateWebText("p12_mqtt_connection_state", "connecting", false);
      webUI.wsUpdateWebText("p09_mqtt_connection", WEB_TXT::CONNECTING[config.lang], false);
    }
  }
  if (strcmp(elementId, "cfg_mqtt_enable") == 0) {
    config.mqtt.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_mqtt_server") == 0) {
    snprintf(config.mqtt.server, sizeof(config.mqtt.server), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_port") == 0) {
    char *end = nullptr;
    const unsigned long port = strtoul(value, &end, 10);
    if (end != value && !*end && port && port <= UINT16_MAX) config.mqtt.port = port;
  }
  if (strcmp(elementId, "cfg_mqtt_topic") == 0) {
    if (strpbrk(value, "+#")) return;
    snprintf(config.mqtt.topic, sizeof(config.mqtt.topic), "%s", *value ? value : KESSEL_MQTT_TOPIC);
  }
  if (strcmp(elementId, "cfg_mqtt_user") == 0) {
    snprintf(config.mqtt.user, sizeof(config.mqtt.user), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_password") == 0) {
    snprintf(config.mqtt.password, sizeof(config.mqtt.password), "%s", value);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_enable") == 0) {
    config.mqtt.ha_enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_topic") == 0) {
    if (strlen(value) < sizeof(config.mqtt.ha_topic) && !strpbrk(value, "+#")) {
      strcpy(config.mqtt.ha_topic, *value ? value : "homeassistant");
    }
    webUI.wsUpdateWebText(elementId, config.mqtt.ha_topic, true);
  }
  if (strcmp(elementId, "cfg_mqtt_ha_device") == 0) {
    if (strlen(value) < sizeof(config.mqtt.ha_device)) {
      strcpy(config.mqtt.ha_device, *value ? value : KESSEL_HOSTNAME);
    }
    webUI.wsUpdateWebText(elementId, config.mqtt.ha_device, true);
  }
  // Pushover
  if (strcmp(elementId, "cfg_pushover_enable") == 0) {
    config.pushover.enable = EspStrUtil::stringToBool(value);
  }
  if (strcmp(elementId, "cfg_pushover_token") == 0) {
    snprintf(config.pushover.token, sizeof(config.pushover.token), "%s", value);
  }
  if (strcmp(elementId, "cfg_pushover_user_key") == 0) {
    snprintf(config.pushover.user_key, sizeof(config.pushover.user_key), "%s", value);
  }
  if (strcmp(elementId, "cfg_pushover_filter") == 0) {
    config.pushover.filter = strcmp(value, "1") == 0 ? 1 : 0;
  }
  if (strcmp(elementId, "p12_pushover_test_msg_cmd") == 0) {
    if (config.pushover.enable && *value) pushoverTest(value);
  }

  if (strcmp(elementId, "cfg_kessel_name") == 0) {
    if (strlen(value) < sizeof(config.kessel.name)) strcpy(config.kessel.name, value);
  }
  if (strcmp(elementId, "cfg_kessel_rx") == 0 || strcmp(elementId, "cfg_kessel_tx") == 0 ||
      strcmp(elementId, "cfg_gpio_led_wifi") == 0 || strcmp(elementId, "cfg_gpio_led_heartbeat") == 0) {
    char *end = nullptr;
    const long pin = strtol(value, &end, 10);
    if (value != end && !*end && pin >= -1 && pin <= 48) {
      if (!strcmp(elementId, "cfg_kessel_rx")) config.kessel.rx = pin;
      else if (!strcmp(elementId, "cfg_kessel_tx")) config.kessel.tx = pin;
      else if (!strcmp(elementId, "cfg_gpio_led_wifi")) config.gpio.led_wifi = pin;
      else config.gpio.led_heartbeat = pin;
    }
  }

  // Language
  if (strcmp(elementId, "cfg_lang") == 0) {
    config.lang = constrain((int)strtoul(value, NULL, 10), 0, MAX_LANG - 1);
    updateAllElements();
  }

  // Restart (and save)
  if (strcmp(elementId, "restartAction") == 0) {
    if (EspSysUtil::OTA::getInstance().isActive() || !configSaveToFile()) {
      webUI.wsUpdateWebDisabled("p11_btn_restart", false);
      webUI.wsUpdateWebDisabled("p12_btn_restart", false);
      return;
    }
    EspSysUtil::RestartReason::saveLocal("webUI command");
    delay(300);
    ESP.restart();
  }

  // Logger
  if (strcmp(elementId, "cfg_logger_enable") == 0) {
    config.log.enable = EspStrUtil::stringToBool(value);
    setLogRecording(config.log.enable);
  }
  if (!strcmp(elementId, "cfg_logger_level")) {
    // Zero stops the RAM log. Keep the saved severity for serial output and backups.
    if (value[0] >= '0' && value[0] <= '4' && !value[1]) {
      const int level = value[0] - '0';
      config.log.enable = level != 0;
      setLogRecording(config.log.enable);
      if (level && level != config.log.level) {
        config.log.level = level;
        setLogLevel(level);
      }
    }
    webUI.wsUpdateWebText("cfg_logger_level", config.log.enable ? long(config.log.level) : 0L, true);
    return;
  }
  if (strcmp(elementId, "cfg_logger_order") == 0) {
    config.log.order = !strcmp(value, "1") ? 1 : 0;
    webUI.wsUpdateWebText("cfg_logger_order", long(config.log.order), true);
  }
  if (strcmp(elementId, "p10_log_clr_btn") == 0) {
    clearLogBuffer();
  }
}
