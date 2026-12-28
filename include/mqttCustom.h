#pragma once
#include <mqttBasic.h>

void mqttCustomConnected();
void mqttCustomCyclic();
void mqttCustomPublished(uint16_t packetId);
void mqttCustomMessage(const char *topic, const char *payload, size_t length);
