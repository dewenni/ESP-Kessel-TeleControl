#pragma once

#include <cstddef>
#include <cstdint>

constexpr size_t KESSEL_SMS_SIZE = 320;

class KesselModem {
public:
  KesselModem(bool (*writeReply)(const char *), bool (*changeBaud)(uint32_t), bool (*saveSms)(const char *));
  void begin(uint32_t now);
  void receive(uint8_t byte, uint32_t now);
  void cyclic(uint32_t now);
  void discardFrame();
  bool hasTraffic() const { return heardCommand; }
  uint32_t lastTraffic() const { return lastCommand; }
  uint32_t baudrate() const { return baud; }
  uint32_t errors() const { return errorCount; }

private:
  bool (*reply)(const char *);
  bool (*setBaud)(uint32_t);
  bool (*store)(const char *);
  char buffer[KESSEL_SMS_SIZE]{};
  size_t used = 0;
  bool sms = false;
  bool overflow = false;
  bool skipLf = false;
  bool textMode = true;
  bool heardCommand = false;
  uint32_t lastByte = 0;
  uint32_t lastCommand = 0;
  uint32_t lastSwitch = 0;
  uint32_t baud = 9600;
  uint32_t errorCount = 0;

  void command(uint32_t now);
  void clearFrame();
};

struct KesselEvent {
  char id[4];
  const char *text;
  size_t length;
};

bool nextKesselEvent(const char *&cursor, KesselEvent &event);
void kesselStation(const char *sms, char *station, size_t capacity);
bool kesselIsAlarm(const char *id);
