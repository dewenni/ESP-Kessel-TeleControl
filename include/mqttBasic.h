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
bool mqttPublish(const char *topic, const char *payload, boolean retained);
void mqttSubscribe(const char *topic);
void mqttUnsubscribe(const char *topic);

uint16_t mqttPublishQoS1(const char *topic, const char *payload);
