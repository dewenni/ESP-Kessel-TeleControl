#include <basics.h>
#include <config.h>
#include <message.h>
#include <new>
#include <driver/gpio.h>

/* D E C L A R A T I O N S ****************************************************/

const int CFG_VERSION = 2;

char filename[24] = {"/config.json"};
bool setupMode;
bool configInitDone = false;
unsigned long hashOld;
s_config config;
muTimer checkTimer = muTimer(); // timer to refresh other values
static const char *TAG = "CFG"; // LOG TAG
char encrypted[256] = {0};
char decrypted[128] = {0};
const unsigned char key[16] = {0x6d, 0x79, 0x5f, 0x73, 0x65, 0x63, 0x75, 0x72, 0x65, 0x5f, 0x6b, 0x65, 0x79, 0x31, 0x32, 0x33};

/* P R O T O T Y P E S ********************************************************/
void configGPIO();
void configInitValue();
void checkGPIO();
void configHashInit();
void configFinalCheck();

// Fixed recovery credentials, used exclusively in SetupMode.
static const char *DEFAULT_PASSWORD = "kessel-setup!";
static const char *DEFAULT_USERNAME = "admin";

const char *devicePassword() { return setupMode ? DEFAULT_PASSWORD : config.auth.password; }
const char *deviceUsername() { return setupMode ? DEFAULT_USERNAME : config.auth.user; }
const char *servicePassword() { return setupMode ? DEFAULT_PASSWORD : config.service.password; }
bool serviceAccessEnabled() { return servicePassword()[0] != '\0'; }

/**
 * *******************************************************************
 * @brief   Load a scalar config field from JSON, leaving the existing
 *          value (in-class default, or whatever was already loaded)
 *          untouched if the key is absent - a missing key must never
 *          silently zero a field that was never meant to change.
 * @param   target  reference to the config struct field to update
 * @param   value   the corresponding doc["section"]["field"] lookup
 * @return  none
 * *******************************************************************/
template <typename T> void loadCfg(T &target, JsonVariantConst value) {
  if (!value.isNull()) {
    target = value.as<T>();
  }
}

/**
 * *******************************************************************
 * @brief   Setup for intitial configuration
 * @param   none
 * @return  none
 * *******************************************************************/
void configSetup() {

  // start Filesystem
  if (LittleFS.begin(true)) {
    ESP_LOGI(TAG, "LittleFS successfully started");
  } else {
    ESP_LOGE(TAG, "LittleFS error");
  }

  // load config from file
  configLoadFromFile();

  checkGPIO();
  if (!config.wifi.ssid[0] && !config.eth.enable) setupMode = true;
  configHashInit();

  // gpio settings
  configGPIO();

  configFinalCheck();
}

void configFinalCheck() {

  // Clamp every field that is later used as an array index. The web UI
  // callbacks validate these, but a hand-edited or uploaded config.json does
  // not go through them - and config.lang indexes arrays of exactly MAX_LANG
  // value read from the file would otherwise be dereferenced as a wild
  // pointer on the next web UI page load or log write.
  config.lang = constrain(config.lang, 0, MAX_LANG - 1);

  // set log level
  setLogLevel(config.log.level);
  setLogRecording(config.log.enable);
}

/**
 * *******************************************************************
 * @brief   check configured gpio
 * @param   none
 * @return  none
 * *******************************************************************/
// Validate the startup pin assignments before configuring any peripheral.
void checkGPIO() {
  int used[11];
  size_t count = 0;
  auto claim = [&](int pin, bool output) {
    if (output ? !GPIO_IS_VALID_OUTPUT_GPIO(pin) : !GPIO_IS_VALID_GPIO(pin)) return false;
#if CONFIG_IDF_TARGET_ESP32C3
    // Keep strapping pins (including the SuperMini LED on GPIO8), flash, USB and UART0 free.
    if (pin == 2 || pin == 8 || pin == 9 || pin > 10) return false;
#elif CONFIG_IDF_TARGET_ESP32S3
    if (pin == 0 || pin == LED_BUILTIN || pin == 19 || pin == 20 || pin == 43 || pin == 44) return false;
#else
    if (pin == 0 || pin == LED_BUILTIN || pin == 1 || pin == 3 || (pin >= 6 && pin <= 11)) return false;
#endif
    for (size_t i = 0; i < count; ++i) {
      if (used[i] == pin) return false;
    }
    used[count++] = pin;
    return true;
  };

  if (config.eth.enable) {
    const auto &eth = config.eth;
    if (!claim(eth.gpio_sck, true) || !claim(eth.gpio_mosi, true) ||
        !claim(eth.gpio_miso, false) || !claim(eth.gpio_cs, true) ||
        !claim(eth.gpio_irq, false) || !claim(eth.gpio_rst, true) ||
        (eth.lvl_shift_en && !claim(eth.gpio_lvl_shift, true))) {
      ESP_LOGE(TAG, "Invalid or conflicting W5500 GPIOs");
      config.eth.enable = false;
      count = 0;
    }
  }

  if (config.kessel.rx != -1 || config.kessel.tx != -1) {
    const size_t previous = count;
    if (!claim(config.kessel.rx, false) || !claim(config.kessel.tx, true)) {
      ESP_LOGE(TAG, "Invalid or conflicting KESSEL UART GPIOs");
      config.kessel.rx = config.kessel.tx = -1;
      count = previous;
    }
  }

  if (config.gpio.led_wifi != -1 && !claim(config.gpio.led_wifi, true)) config.gpio.led_wifi = -1;
  if (config.gpio.led_heartbeat != -1 && !claim(config.gpio.led_heartbeat, true)) config.gpio.led_heartbeat = -1;
}

/**
 * *******************************************************************
 * @brief   init hash value
 * @param   none
 * @return  none
 * *******************************************************************/
void configHashInit() {
  hashOld = EspStrUtil::hash(&config, sizeof(s_config));
  configInitDone = true;
}

/**
 * *******************************************************************
 * @brief   cyclic function for configuration
 * @param   none
 * @return  none
 * *******************************************************************/
void configCyclic() {

  if (checkTimer.cycleTrigger(1000) && configInitDone) {
    unsigned long hashNew = EspStrUtil::hash(&config, sizeof(s_config));
    if (hashNew != hashOld) {
      if (configSaveToFile()) hashOld = hashNew;
    }
  }
}

/**
 * *******************************************************************
 * @brief   Setup for GPIO
 * @param   none
 * @return  none
 * *******************************************************************/
void configGPIO() {
  if (setupMode) {
    pinMode(LED_BUILTIN, OUTPUT);
  }
  if (config.gpio.led_wifi >= 0) pinMode(config.gpio.led_wifi, OUTPUT);
  if (config.gpio.led_heartbeat >= 0) pinMode(config.gpio.led_heartbeat, OUTPUT);
}

void configInitValue() {

  // Reconstruct in place: assignment would create a full s_config on the stack.
  config.~s_config();
  new (&config) s_config{};
}

/**
 * *******************************************************************
 * @brief   save configuration to file
 * @param   none
 * @return  none
 * *******************************************************************/
bool configSaveToFile() {

  JsonDocument doc;

  doc["version"] = CFG_VERSION;
  doc["kessel"]["name"] = config.kessel.name;
  doc["kessel"]["rx"] = config.kessel.rx;
  doc["kessel"]["tx"] = config.kessel.tx;
  doc["pushover"]["enable"] = config.pushover.enable;
  doc["pushover"]["filter"] = config.pushover.filter;
  if (!config.pushover.user_key[0]) {
    doc["pushover"]["user_key"] = "";
  } else if (EspStrUtil::encryptPassword(config.pushover.user_key, key, encrypted, sizeof(encrypted))) {
    doc["pushover"]["user_key"] = encrypted;
  } else {
    ESP_LOGE(TAG, "Cannot encrypt Pushover user key; keeping previous config file");
    return false;
  }
  if (config.pushover.token[0] == '\0') {
    doc["pushover"]["token"] = "";
  } else if (EspStrUtil::encryptPassword(config.pushover.token, key, encrypted, sizeof(encrypted))) {
    doc["pushover"]["token"] = encrypted;
  } else {
    ESP_LOGE(TAG, "Cannot encrypt Pushover token; keeping previous config file");
    return false;
  }

  doc["lang"] = config.lang;

  doc["wifi"]["ssid"] = config.wifi.ssid;

  if (EspStrUtil::encryptPassword(config.wifi.password, key, encrypted, sizeof(encrypted))) {
    doc["wifi"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "error encrypting WiFi Password");
    return false;
  }

  doc["wifi"]["hostname"] = config.wifi.hostname;
  doc["wifi"]["power_save"] = config.wifi.power_save;
  doc["wifi"]["static_ip"] = config.wifi.static_ip;
  doc["wifi"]["ipaddress"] = config.wifi.ipaddress;
  doc["wifi"]["subnet"] = config.wifi.subnet;
  doc["wifi"]["gateway"] = config.wifi.gateway;
  doc["wifi"]["dns"] = config.wifi.dns;
  doc["wifi"]["bssid"] = config.wifi.bssid;

  doc["eth"]["enable"] = config.eth.enable;
  doc["eth"]["hostname"] = config.eth.hostname;
  doc["eth"]["static_ip"] = config.eth.static_ip;
  doc["eth"]["ipaddress"] = config.eth.ipaddress;
  doc["eth"]["subnet"] = config.eth.subnet;
  doc["eth"]["gateway"] = config.eth.gateway;
  doc["eth"]["dns"] = config.eth.dns;
  doc["eth"]["gpio_sck"] = config.eth.gpio_sck;
  doc["eth"]["gpio_mosi"] = config.eth.gpio_mosi;
  doc["eth"]["gpio_miso"] = config.eth.gpio_miso;
  doc["eth"]["gpio_cs"] = config.eth.gpio_cs;
  doc["eth"]["gpio_irq"] = config.eth.gpio_irq;
  doc["eth"]["gpio_rst"] = config.eth.gpio_rst;
  doc["eth"]["lvl_shift_en"] = config.eth.lvl_shift_en;
  doc["eth"]["gpio_lvl_shift"] = config.eth.gpio_lvl_shift;

  doc["mqtt"]["enable"] = config.mqtt.enable;
  doc["mqtt"]["server"] = config.mqtt.server;
  doc["mqtt"]["user"] = config.mqtt.user;

  if (EspStrUtil::encryptPassword(config.mqtt.password, key, encrypted, sizeof(encrypted))) {
    doc["mqtt"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "error encrypting mqtt Password");
    return false;
  }

  doc["mqtt"]["topic"] = config.mqtt.topic;
  doc["mqtt"]["port"] = config.mqtt.port;
  doc["mqtt"]["ha_enable"] = config.mqtt.ha_enable;
  doc["mqtt"]["ha_topic"] = config.mqtt.ha_topic;
  doc["mqtt"]["ha_device"] = config.mqtt.ha_device;

  doc["ntp"]["enable"] = config.ntp.enable;
  doc["ntp"]["server"] = config.ntp.server;
  doc["ntp"]["tz"] = config.ntp.tz;

  doc["gpio"]["led_wifi"] = config.gpio.led_wifi;
  doc["gpio"]["led_heartbeat"] = config.gpio.led_heartbeat;

  if (config.service.password[0] == '\0') {
    doc["service"]["password"] = "";
  } else if (EspStrUtil::encryptPassword(config.service.password, key, encrypted, sizeof(encrypted))) {
    doc["service"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "Cannot encrypt service password; keeping previous config file");
    return false;
  }

  doc["auth"]["enable"] = config.auth.enable;
  doc["auth"]["user"] = config.auth.user;

  if (EspStrUtil::encryptPassword(config.auth.password, key, encrypted, sizeof(encrypted))) {
    doc["auth"]["password"] = encrypted;
  } else {
    ESP_LOGE(TAG, "error encrypting auth Password");
    return false;
  }

  doc["logger"]["enable"] = config.log.enable;
  doc["logger"]["order"] = config.log.order;
  doc["logger"]["level"] = config.log.level;

  // Write to a temporary file first, then rename over the real one. The
  // previous code removed config.json and then re-created it, which left a
  // window where the file was absent or truncated. A power cut in that window
  // (and configCyclic() saves on any change, so it is not a rare moment) meant
  // the next boot failed to parse the config, fell back to defaults, and came
  // up as an access point with no WiFi credentials - unrecoverable without
  // physical access to the device.
  const size_t expected = measureJson(doc);
  if (!expected || doc.overflowed()) return false;
  const char *tmpFilename = "/config.json.tmp";

  LittleFS.remove(tmpFilename); // leftover from an interrupted earlier attempt

  File file = LittleFS.open(tmpFilename, FILE_WRITE);
  if (!file) {
    ESP_LOGE(TAG, "Failed to create temporary config file");
    return false;
  }

  size_t written = serializeJson(doc, file);
  file.close();

  if (written != expected) {
    ESP_LOGE(TAG, "Failed to write config - keeping the previous file");
    LittleFS.remove(tmpFilename);
    return false;
  }

  // LittleFS atomically replaces the previous config.
  if (!LittleFS.rename(tmpFilename, filename)) {
    ESP_LOGE(TAG, "Failed to rename %s to %s", tmpFilename, filename);
    return false;
  }

  ESP_LOGI(TAG, "config successfully saved to file: %s - Version: %i", filename, CFG_VERSION);
  return true;
}

/**
 * *******************************************************************
 * @brief   load configuration from file
 * @param   none
 * @return  none
 * *******************************************************************/
void configLoadFromFile() {
  const char *tmpFilename = "/config.json.tmp";
  // Old configuration files have no service section: keep these access paths off.
  config.service = s_cfg_service{};

  // Open file for reading
  File file = LittleFS.open(filename);

  // Allocate a temporary JsonDocument
  JsonDocument doc;

  // Deserialize the JSON document
  DeserializationError error = deserializeJson(doc, file);

  // If the main file is missing or unparseable, try the temporary file left
  // behind by configSaveToFile(). A crash between the remove() and the
  // rename() there leaves a complete, valid config there - recovering from it
  // is the difference between carrying on normally and coming up as an access
  // point with no WiFi credentials.
  if (error && LittleFS.exists(tmpFilename)) {
    ESP_LOGW(TAG, "%s missing or corrupt - recovering from %s", filename, tmpFilename);
    file.close();
    file = LittleFS.open(tmpFilename);
    error = deserializeJson(doc, file);
    if (!error) {
      file.close();
      LittleFS.remove(filename);
      LittleFS.rename(tmpFilename, filename);
      file = LittleFS.open(filename);
    }
  }

  if (error) {
    ESP_LOGE(TAG, "Failed to read file, using default configuration and start wifi-AP");
    configInitValue();
    setupMode = true;

  } else {
    // Copy values from the JsonDocument to the Config structure

    config.version = doc["version"];
    EspStrUtil::readJSONstring(config.kessel.name, sizeof(config.kessel.name), doc["kessel"]["name"] | "");
    loadCfg(config.kessel.rx, doc["kessel"]["rx"]);
    loadCfg(config.kessel.tx, doc["kessel"]["tx"]);
    loadCfg(config.pushover.enable, doc["pushover"]["enable"]);
    loadCfg(config.pushover.filter, doc["pushover"]["filter"]);
    const char *userCipher = doc["pushover"]["user_key"] | "";
    if (*userCipher && !EspStrUtil::decryptPassword(userCipher, key, config.pushover.user_key, sizeof(config.pushover.user_key))) {
      config.pushover.user_key[0] = 0;
      ESP_LOGE(TAG, "Cannot decrypt Pushover user key");
    }
    const char *pushoverCipher = doc["pushover"]["token"] | "";
    if (*pushoverCipher && !EspStrUtil::decryptPassword(pushoverCipher, key, config.pushover.token, sizeof(config.pushover.token))) {
      config.pushover.token[0] = '\0';
      ESP_LOGE(TAG, "Cannot decrypt Pushover token");
    }

    loadCfg(config.lang, doc["lang"]);

    EspStrUtil::readJSONstring(config.wifi.ssid, sizeof(config.wifi.ssid), doc["wifi"]["ssid"]);

    if (config.version == 0) {
      EspStrUtil::readJSONstring(config.wifi.password, sizeof(config.wifi.password), doc["wifi"]["password"]);
    } else {
      memset(encrypted, 0, sizeof(encrypted));
      EspStrUtil::readJSONstring(encrypted, sizeof(encrypted), doc["wifi"]["password"]);
      if (EspStrUtil::decryptPassword(encrypted, key, config.wifi.password, sizeof(config.wifi.password))) {
        // ESP_LOGD(TAG, "decrypted WiFi password: %s", config.wifi.password);
      } else {
        ESP_LOGE(TAG, "error decrypting WiFi password");
      }
    }

    EspStrUtil::readJSONstring(config.wifi.hostname, sizeof(config.wifi.hostname), doc["wifi"]["hostname"]);
    loadCfg(config.wifi.power_save, doc["wifi"]["power_save"]);
    loadCfg(config.wifi.static_ip, doc["wifi"]["static_ip"]);
    EspStrUtil::readJSONstring(config.wifi.ipaddress, sizeof(config.wifi.ipaddress), doc["wifi"]["ipaddress"]);
    EspStrUtil::readJSONstring(config.wifi.subnet, sizeof(config.wifi.subnet), doc["wifi"]["subnet"]);
    EspStrUtil::readJSONstring(config.wifi.gateway, sizeof(config.wifi.gateway), doc["wifi"]["gateway"]);
    EspStrUtil::readJSONstring(config.wifi.dns, sizeof(config.wifi.dns), doc["wifi"]["dns"]);
    EspStrUtil::readJSONstring(config.wifi.bssid, sizeof(config.wifi.bssid), doc["wifi"]["bssid"]);

    loadCfg(config.eth.enable, doc["eth"]["enable"]);
    EspStrUtil::readJSONstring(config.eth.hostname, sizeof(config.eth.hostname), doc["eth"]["hostname"]);
    loadCfg(config.eth.static_ip, doc["eth"]["static_ip"]);
    EspStrUtil::readJSONstring(config.eth.ipaddress, sizeof(config.eth.ipaddress), doc["eth"]["ipaddress"]);
    EspStrUtil::readJSONstring(config.eth.subnet, sizeof(config.eth.subnet), doc["eth"]["subnet"]);
    EspStrUtil::readJSONstring(config.eth.gateway, sizeof(config.eth.gateway), doc["eth"]["gateway"]);
    EspStrUtil::readJSONstring(config.eth.dns, sizeof(config.eth.dns), doc["eth"]["dns"]);
    loadCfg(config.eth.gpio_sck, doc["eth"]["gpio_sck"]);
    loadCfg(config.eth.gpio_mosi, doc["eth"]["gpio_mosi"]);
    loadCfg(config.eth.gpio_miso, doc["eth"]["gpio_miso"]);
    loadCfg(config.eth.gpio_cs, doc["eth"]["gpio_cs"]);
    loadCfg(config.eth.gpio_irq, doc["eth"]["gpio_irq"]);
    loadCfg(config.eth.gpio_rst, doc["eth"]["gpio_rst"]);
    loadCfg(config.eth.lvl_shift_en, doc["eth"]["lvl_shift_en"]);
    loadCfg(config.eth.gpio_lvl_shift, doc["eth"]["gpio_lvl_shift"]);

    loadCfg(config.mqtt.enable, doc["mqtt"]["enable"]);
    EspStrUtil::readJSONstring(config.mqtt.server, sizeof(config.mqtt.server), doc["mqtt"]["server"]);
    EspStrUtil::readJSONstring(config.mqtt.user, sizeof(config.mqtt.user), doc["mqtt"]["user"]);

    if (config.version == 0) {
      EspStrUtil::readJSONstring(config.mqtt.password, sizeof(config.mqtt.password), doc["mqtt"]["password"]);
    } else {
      memset(encrypted, 0, sizeof(encrypted));
      EspStrUtil::readJSONstring(encrypted, sizeof(encrypted), doc["mqtt"]["password"]);
      if (EspStrUtil::decryptPassword(encrypted, key, config.mqtt.password, sizeof(config.mqtt.password))) {
        // ESP_LOGD(TAG, "decrypted mqtt password: %s", config.mqtt.password);
      } else {
        ESP_LOGE(TAG, "error decrypting mqtt password");
      }
    }

    EspStrUtil::readJSONstring(config.mqtt.topic, sizeof(config.mqtt.topic), doc["mqtt"]["topic"]);
    loadCfg(config.mqtt.port, doc["mqtt"]["port"]);
    config.mqtt.ha_enable = doc["mqtt"]["ha_enable"] | false;
    const char *prefix = doc["mqtt"]["ha_topic"] | "";
    const char *device = doc["mqtt"]["ha_device"] | "";
    if (*prefix && strlen(prefix) < sizeof(config.mqtt.ha_topic) && !strpbrk(prefix, "+#")) {
      strcpy(config.mqtt.ha_topic, prefix);
    }
    if (*device && strlen(device) < sizeof(config.mqtt.ha_device)) strcpy(config.mqtt.ha_device, device);

    loadCfg(config.ntp.enable, doc["ntp"]["enable"]);
    EspStrUtil::readJSONstring(config.ntp.server, sizeof(config.ntp.server), doc["ntp"]["server"]);
    EspStrUtil::readJSONstring(config.ntp.tz, sizeof(config.ntp.tz), doc["ntp"]["tz"]);

    loadCfg(config.gpio.led_wifi, doc["gpio"]["led_wifi"]);
    loadCfg(config.gpio.led_heartbeat, doc["gpio"]["led_heartbeat"]);

    const char *serviceCipher = doc["service"]["password"] | "";
    if (serviceCipher[0] != '\0' && !EspStrUtil::decryptPassword(serviceCipher, key, config.service.password, sizeof(config.service.password))) {
      config.service.password[0] = '\0';
      ESP_LOGE(TAG, "Cannot decrypt service password; service access disabled");
    }

    loadCfg(config.auth.enable, doc["auth"]["enable"]);
    config.auth.user[0] = '\0';
    config.auth.password[0] = '\0';
    EspStrUtil::readJSONstring(config.auth.user, sizeof(config.auth.user), doc["auth"]["user"]);

    if (config.version == 0) {
      EspStrUtil::readJSONstring(config.auth.password, sizeof(config.auth.password), doc["auth"]["password"]);
    } else {
      memset(encrypted, 0, sizeof(encrypted));
      EspStrUtil::readJSONstring(encrypted, sizeof(encrypted), doc["auth"]["password"]);
      if (EspStrUtil::decryptPassword(encrypted, key, config.auth.password, sizeof(config.auth.password))) {
        // ESP_LOGD(TAG, "decrypted auth password: %s", config.auth.password);
      } else {
        ESP_LOGE(TAG, "error decrypting auth password");
      }
    }

    loadCfg(config.log.enable, doc["logger"]["enable"]);
    loadCfg(config.log.order, doc["logger"]["order"]);
    loadCfg(config.log.level, doc["logger"]["level"]);
  }

  if (config.auth.enable && (!config.auth.user[0] || !config.auth.password[0])) {
    ESP_LOGW(TAG, "Incomplete WebUI credentials: entering SetupMode for recovery");
    setupMode = true;
  }

  if (!config.wifi.ssid[0] && !config.eth.enable) {
    // no valid wifi setting => start AP-Mode
    ESP_LOGW(TAG, "no valid wifi SSID set => enter SetupMode and start AP-Mode");
    setupMode = true;
  }

  // Older config files predate the optional dashboard name. Migrate only
  // the original defaults, so manually chosen network settings survive.
  const bool legacy = !error && doc["kessel"]["name"].isNull();
  for (char *host : {config.wifi.hostname, config.eth.hostname}) {
    if (!host[0] || (legacy && !strcasecmp(host, "ESP-Kessel-FKA"))) {
      strcpy(host, KESSEL_HOSTNAME);
    } else if (legacy && !strcasecmp(host, "ESP-Kessel-FKA-Wokwi")) {
      strcpy(host, KESSEL_HOSTNAME "-Wokwi");
    }
  }
  if (!config.mqtt.topic[0] || strpbrk(config.mqtt.topic, "+#") || (legacy && !strcmp(config.mqtt.topic, "esp-kessel-fka"))) {
    strcpy(config.mqtt.topic, KESSEL_MQTT_TOPIC);
  } else if (legacy && !strcmp(config.mqtt.topic, "esp-kessel-fka/simulation")) {
    strcpy(config.mqtt.topic, KESSEL_MQTT_TOPIC "/simulation");
  }
  config.log.order = config.log.order == 1 ? 1 : 0;
  if (config.log.level < 1 || config.log.level > 4) config.log.level = 3;
  config.pushover.filter = config.pushover.filter == 1 ? 1 : 0;

  file.close();     // Close the file (Curiously, File's destructor doesn't close the file)
  configHashInit(); // init hash value

  if (legacy || config.version != CFG_VERSION) {
    if (!configSaveToFile()) ESP_LOGE(TAG, "Failed to persist configuration migration");
  } else {
    ESP_LOGI(TAG, "config file version %i was successfully loaded", config.version);
  }
}
