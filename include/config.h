#pragma once
#include <message.h>
#include <stdint.h>
/*-------------------------------------------------------------------------------
General Configuration
--------------------------------------------------------------------------------*/
#define VERSION "v0.2.0" // internal program version

#define KESSEL_HOSTNAME "ESP-Kessel-TeleControl"
#define KESSEL_MQTT_TOPIC "esp-kessel-telecontrol"

#define WIFI_RECONNECT 30000 // Delay between wifi reconnection tries
#define MQTT_RECONNECT 10000 // Delay between mqtt reconnection tries

// Network outages must not turn into reboot loops - see checkWiFi() and
// mqttCyclic(). Retries continue indefinitely; these only bound the backoff
// and the last-resort WiFi restart.
#define MQTT_RETRY_MAX 6         // caps the mqtt backoff at MQTT_RECONNECT * 6 = 60 s
#define WIFI_RETRY_HARD_RESET 10 // every ~5 min of failure, tear the WiFi stack down before retrying
#define WIFI_RETRY_REBOOT 60     // after ~30 min of continuous failure, reboot as a last resort

struct s_cfg_wifi {
  char ssid[128];
  char password[128];
  char hostname[128] = KESSEL_HOSTNAME;
  bool power_save = true;
  bool static_ip = false;
  char ipaddress[17];
  char subnet[17];
  char gateway[17];
  char dns[17];
  char bssid[18];
};

struct s_cfg_eth {
  bool enable = false;
  char hostname[128] = KESSEL_HOSTNAME;
  bool static_ip = false;
  char ipaddress[17];
  char subnet[17];
  char gateway[17];
  char dns[17];
  int gpio_sck = -1;
  int gpio_mosi = -1;
  int gpio_miso = -1;
  int gpio_cs = -1;
  int gpio_irq = -1;
  int gpio_rst = -1;
  bool lvl_shift_en = false; // drive the enable pin of a level shifter (e.g. PCA9306) in front of W5500 RST
  int gpio_lvl_shift = -1;
};

struct s_cfg_mqtt {
  bool enable;
  char server[128];
  char user[128];
  char password[128];
  char topic[128] = KESSEL_MQTT_TOPIC;
  uint16_t port = 1883;
  bool ha_enable = false;
  char ha_topic[64] = "homeassistant";
  char ha_device[64] = KESSEL_HOSTNAME;
};

struct s_cfg_ntp {
  bool enable = true;
  char server[128] = {"de.pool.ntp.org"};
  char tz[128] = {"CET-1CEST,M3.5.0,M10.5.0/3"};
};

struct s_cfg_gpio {
  int led_wifi = -1;
  int led_heartbeat = -1;
};

struct s_cfg_auth {
  bool enable = false;
  char user[64];
  char password[64];
};

struct s_cfg_service {
  char password[64] = {};
};

struct s_cfg_log {
  bool enable = true;
  int order;
  int level = 3;
};

struct s_cfg_kessel {
  char name[128] = {};
  int rx = -1;
  int tx = -1;
};

struct s_cfg_pushover {
  bool enable = false;
  char token[64];
  char user_key[64];
  int filter = 0;
};

struct s_config {
  int version;
  int lang;
  s_cfg_kessel kessel;
  s_cfg_pushover pushover;
  s_cfg_wifi wifi;
  s_cfg_eth eth;
  s_cfg_mqtt mqtt;
  s_cfg_ntp ntp;
  s_cfg_gpio gpio;
  s_cfg_auth auth;
  s_cfg_service service;
  s_cfg_log log;
};

extern s_config config;
extern bool setupMode;

// Setup credentials are independent of config.json; normal WebUI credentials
// and the separately stored service password have no shared fallback.
const char *devicePassword();
const char *deviceUsername();
const char *servicePassword();
bool serviceAccessEnabled();

void configSetup();
void configCyclic();
bool configSaveToFile();
void configLoadFromFile();
void configInitValue();
void configGPIO();
