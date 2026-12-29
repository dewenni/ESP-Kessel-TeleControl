#pragma once

#include <kesselProtocol.h>
#include <ctime>
#include <memory>

constexpr size_t KESSEL_RECORD_LIMIT = 100;
enum KesselDelivery : uint8_t { KESSEL_MQTT = 1, KESSEL_PUSHOVER = 2 };

struct KesselRecord {
  uint32_t sequence;
  uint32_t receivedAt; // UTC epoch seconds, or 0 before the clock is set
  uint8_t pending;
  std::unique_ptr<char[]> text;
  uint64_t acknowledged; // One local acknowledgement bit per event in the SMS
};

void kesselSetup();
void kesselCyclic();
const KesselModem &kesselModem();
const KesselOperatingData &kesselOperatingData();
bool kesselUartActive();
bool kesselStorageAvailable();
bool kesselStorageFull();
bool kesselStorageWriteError();
size_t kesselHistorySize();
const KesselRecord *kesselHistoryAt(size_t index);
bool kesselClearHistory(uint32_t expectedLastEvent);
uint32_t kesselRxBytes();
uint32_t kesselTxBytes();
uint32_t kesselLostDeliveries();
const KesselRecord *kesselRecord(uint32_t sequence);
const KesselRecord *kesselNextRecord(uint32_t sequence);
const KesselRecord *kesselNextPending(KesselDelivery destination);
uint32_t kesselLatestSequence();
uint32_t kesselAckRevision();
bool kesselMarkDelivered(uint32_t sequence, KesselDelivery destination);
bool kesselAcknowledge(uint32_t sequence, uint8_t eventIndex);
bool kesselRequestComfortAck(uint32_t sequence);
