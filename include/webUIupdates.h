#pragma once
#include <stdint.h>

void updateAllElements();
void webUIupdates();
void webClearKesselHistory(uint32_t clientId, const char *value);
void webReadKesselHistory(uint32_t clientId, const char *value);
void webAcknowledgeAlarm(uint32_t clientId, const char *value);
void webRequestComfortAck(uint32_t clientId, const char *value);
