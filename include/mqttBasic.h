#pragma once

#include <Arduino.h>

const char *addTopic(const char *suffix);
void mqttSetup();
void mqttCyclic();
void mqttReconnect();
bool mqttIsReconnecting();
bool mqttIsConnecting();
bool mqttIsConnected();
const char *mqttGetLastError();
void mqttPublish(const char *topic, const char *payload, boolean retained);

uint16_t mqttPublishQoS1(const char *topic, const char *payload);
