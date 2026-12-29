#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

constexpr size_t KESSEL_SMS_SIZE = 320;

enum class ComfortAck { Unavailable, Ready, Queued, Sent, ToneConfirmed, ToneOnly, Confirmed, Expired, Unconfirmed, Failed };

const char *comfortAckName(ComfortAck state);

class KesselModem {
public:
  KesselModem(bool (*writeReply)(const char *), bool (*changeBaud)(uint32_t), bool (*saveSms)(const char *));
  using Trace = void (*)(uint32_t baud, const char *input, size_t length, const char *result);
  void begin(uint32_t now, Trace trace = nullptr);
  void receive(uint8_t byte, uint32_t now);
  void cyclic(uint32_t now);
  void discardFrame();
  void resetAck();
  bool requestAck(uint32_t now);
  ComfortAck ackState() const { return ack; }
  const char *ackStation() const { return station; }
  bool canRequestAck() const;
  bool hasTraffic() const { return heardCommand; }
  bool trafficActive(uint32_t now) const;
  bool trafficTimedOut(uint32_t now) const;
  uint32_t lastTraffic() const { return lastCommand; }
  uint32_t baudrate() const { return baud; }
  uint32_t errors() const { return errorCount; }

private:
  Trace trace = nullptr;
  bool (*reply)(const char *);
  bool (*setBaud)(uint32_t);
  bool (*store)(const char *);
  char buffer[KESSEL_SMS_SIZE]{};
  size_t used = 0;
  bool sms = false;
  bool overflow = false;
  bool skipLf = false;
  bool commandPending = false;
  bool textMode = true;
  bool heardCommand = false;
  uint32_t lastByte = 0;
  uint32_t lastCommand = 0;
  uint32_t lastSwitch = 0;
  uint32_t baud = 9600;
  uint32_t errorCount = 0;

  // Only RAM holds the reply address and one outstanding virtual SMS.
  char destination[22]{};
  char sender[22]{};
  char station[65]{};
  ComfortAck ack = ComfortAck::Unavailable;
  uint32_t ackSince = 0;
  bool inboxRead = false;
  void observeSms(const char *text, uint32_t now);
  void expireAck(uint32_t now);
  const char *listSms(uint32_t now);
  void finishCommand(uint32_t now);
  void command(uint32_t now);
  void clearFrame();
};

struct KesselEvent {
  char id[4];
  const char *text;
  uint16_t length;
  uint8_t index; // Original zero-based position, including earlier duplicates.
  uint8_t lastIndex;

  std::string_view value() const { return {text, length}; }
};

bool nextKesselEvent(const char *&cursor, KesselEvent &event);
std::string_view kesselStationName(const char *sms);
void kesselStation(const char *sms, char *station, size_t capacity);
bool kesselIsAlarm(const char *id);
bool kesselKnownCode(const char *id);
std::string kesselUtf8(std::string_view text);

// Non-owning view of one stored SMS. The backing record must outlive the view.
struct KesselSms {
  explicit KesselSms(const char *raw, uint64_t acknowledged = 0);
  const KesselEvent *begin() const { return events; }
  const KesselEvent *end() const { return events + count; }
  enum class Format { Compact, Notification };
  std::string summary(bool german, Format format = Format::Compact) const;

  const char *raw;
  std::string_view station;
  KesselEvent events[(KESSEL_SMS_SIZE - 1) / 7];
  size_t count = 0;
  bool incomplete = false;
  uint64_t acknowledged;
  // Mains hours, outage hours, backwater hours, backwater count, flap count.
  std::string_view counters[5]{};
  bool statistics() const { return !counters[4].empty(); }
};

// Keep the reported counters separate from elapsed mains time on this boot.
struct KesselOperatingData {
  uint32_t sequence = 0, receivedAt = 0;
  char station[65]{};
  double mainsHours = 0, outageHours = 0, backwaterHours = 0;
  uint32_t backwaterCount = 0, flapCount = 0;

  void add(const char *text, uint32_t id, uint32_t timestamp, uint32_t uptime = 0);
  void stopEstimate() { since = 0; }
  uint32_t extraTenths(uint32_t uptime) const;

private:
  enum class Power { Unknown, Outage, Restored };
  Power power = Power::Unknown;
  uint32_t since = 0, elapsed = 0;
};

std::string_view kesselClearedAlarm(std::string_view id);
bool kesselHasAlarm(const char *sms);

// Even an empty event E:019() occupies seven bytes.
static_assert(KESSEL_SMS_SIZE / 7 <= 64);
uint64_t kesselAlarmBit(const char *sms, uint8_t eventIndex);

enum class KesselAlarmState { Unknown, AwaitingClear, Cleared };

struct KesselRecentAlarm {
  KesselEvent event;
  std::string_view station;
  uint32_t sequence;
  uint32_t clearedSequence;
  KesselAlarmState state;
  uint8_t eventIndex;
};

struct KesselRecentAlarms {
  static constexpr size_t limit = 5;
  KesselRecentAlarm entries[limit]{};
  size_t total = 0;
  size_t count = 0;

  // Feed stored messages in reception order. Their text must outlive the view.
  void add(const char *sms, uint32_t sequence, uint64_t acknowledged = 0, bool showAcknowledged = false);
};
