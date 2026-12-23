#pragma once

#include <kesselProtocol.h>
#include <ctime>

constexpr size_t KESSEL_RECORD_LIMIT = 24;
enum KesselDelivery : uint8_t { KESSEL_MQTT = 1, KESSEL_PUSHOVER = 2 };

struct KesselRecord {
  uint32_t sequence;
  uint32_t receivedAt; // UTC epoch seconds, or 0 before the clock is set
  uint8_t pending;
  char text[KESSEL_SMS_SIZE];
};

void kesselSetup();
void kesselCyclic();
const KesselModem &kesselModem();
bool kesselUartActive();
bool kesselStorageAvailable();
uint32_t kesselRxBytes();
uint32_t kesselTxBytes();
uint32_t kesselLostDeliveries();
const KesselRecord *kesselRecord(uint32_t sequence);
const KesselRecord *kesselNextPending(KesselDelivery destination);
uint32_t kesselLatestSequence();
bool kesselMarkDelivered(uint32_t sequence, KesselDelivery destination);
