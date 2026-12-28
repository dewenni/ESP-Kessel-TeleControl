#pragma once
#include <ArduinoJson.h>
#include <mqtt.h>

struct HostEthernet {
  bool connected = false;
  char ipAddress[20]{};
};
inline HostEthernet eth;
