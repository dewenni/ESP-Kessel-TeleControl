#pragma once

#include <kessel.h>

// Ten SMS per file keep an update below one LittleFS erase block.
// The separate report also commits migration and the last clear operation.
class KesselStorage {
public:
  bool begin();
  bool store(const char *text, uint32_t receivedAt, uint8_t pending);
  bool clear(uint32_t expectedLastEvent);
  bool acknowledge(uint32_t sequence, uint8_t eventIndex);
  bool delivered(uint32_t sequence, KesselDelivery destination);
  const KesselRecord *after(uint32_t sequence) const;
  const KesselRecord *nextPending(KesselDelivery destination) const;
  const KesselRecord *find(uint32_t sequence) const;
  const KesselRecord *at(size_t index) const { return index < count ? ordered[index] : nullptr; }
  const KesselRecord *report() const { return slots[KESSEL_RECORD_LIMIT].sequence ? &slots[KESSEL_RECORD_LIMIT] : nullptr; }
  size_t size() const { return count; }
  uint32_t latest() const { return last; }
  uint32_t lost() const { return lostDeliveries; }
  bool available() const { return ready; }
  bool blocked() const { return full; }
  bool writeError() const { return failed; }

private:
  static constexpr size_t perPage = 10;
  static constexpr size_t reportPage = KESSEL_RECORD_LIMIT / perPage;
  static_assert(KESSEL_RECORD_LIMIT % perPage == 0);

  KesselRecord slots[KESSEL_RECORD_LIMIT + 1]{};
  KesselRecord *ordered[KESSEL_RECORD_LIMIT]{};
  size_t count = 0;
  uint32_t last = 0, cleared = 0, lostDeliveries = 0;
  bool ready = false, full = false, failed = false;

  bool migrate();
  bool readPage(size_t page);
  bool savePage(size_t page);
  void indexRecords();
  KesselRecord *replacement() const;
  KesselRecord *lookup(uint32_t sequence);
};
