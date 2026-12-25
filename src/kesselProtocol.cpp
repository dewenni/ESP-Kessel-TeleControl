#include <kesselProtocol.h>

#include <algorithm>
#include <cstring>

namespace {
constexpr char ok[] = "\r\nOK\r\n";
constexpr char error[] = "\r\nERROR\r\n";
constexpr char smsError[] = "\r\n+CMS ERROR: 500\r\n";
constexpr uint32_t idleBeforeProbe = 15000;
constexpr uint32_t probeInterval = 2000;
constexpr uint32_t commandTimeout = 1000;
constexpr uint32_t smsTimeout = 10000;

bool digit(char byte) { return byte >= '0' && byte <= '9'; }
}

KesselModem::KesselModem(bool (*writeReply)(const char *), bool (*changeBaud)(uint32_t), bool (*saveSms)(const char *))
    : reply(writeReply), setBaud(changeBaud), store(saveSms) {}

void KesselModem::begin(uint32_t now) {
  lastCommand = lastSwitch = now;
}

void KesselModem::clearFrame() {
  used = 0;
  sms = false;
  overflow = false;
  skipLf = false;
}

void KesselModem::discardFrame() {
  clearFrame();
  ++errorCount;
}

void KesselModem::command(uint32_t now) {
  if (overflow || strncmp(buffer, "AT", 2) != 0) {
    ++errorCount;
    return;
  }
  heardCommand = true;
  lastCommand = now;

  if (strcmp(buffer, "AT") == 0 || strcmp(buffer, "ATE0") == 0) {
    reply(ok);
  } else if (strcmp(buffer, "AT+IPR=0") == 0) {
    // The transport drains TX before it changes the speed.
    if (reply(ok) && setBaud(115200)) {
      baud = 115200;
      lastSwitch = now;
      textMode = false;
    } else {
      ++errorCount;
    }
  } else if (strcmp(buffer, "AT+CPIN?") == 0) {
    reply("\r\n+CPIN: READY\r\nOK\r\n");
  } else if (strcmp(buffer, "AT+CMGF=1") == 0 || strcmp(buffer, "AT+CMGF=0") == 0) {
    textMode = buffer[8] == '1';
    reply(ok);
  } else if (strcmp(buffer, "AT+CMGL=0") == 0 || strcmp(buffer, "AT+CMGL=4") == 0 || strcmp(buffer, "AT+CMGL=\"REC UNREAD\"") == 0 ||
             strcmp(buffer, "AT+CMGL=\"ALL\"") == 0 || strcmp(buffer, "AT+CMGL") == 0) {
    reply(ok);
  } else if (textMode && strncmp(buffer, "AT+CMGS=\"", 9) == 0 && used > 10 && buffer[used - 1] == '"') {
    sms = reply("\r\n> ");
  } else {
    ++errorCount;
    reply(error);
  }
}

void KesselModem::receive(uint8_t byte, uint32_t now) {
  lastByte = now;
  const bool ignoredLf = skipLf && byte == '\n';
  skipLf = false;
  if (ignoredLf) return;

  if (sms) {
    if (byte == 0x1b) {
      clearFrame();
      reply(ok);
      return;
    }
    if (byte == 0x1a) {
      buffer[used] = '\0';
      if (!overflow && used && store(buffer)) {
        reply("\r\n+CMGS: 1\r\n\r\nOK\r\n");
      } else {
        ++errorCount;
        reply(smsError);
      }
      lastCommand = now;
      clearFrame();
      return;
    }
  } else {
    if (byte == '\n') return;
    if (byte == '\r') {
      if (used || overflow) {
        buffer[used] = '\0';
        command(now);
      }
      used = 0;
      overflow = false;
      skipLf = true;
      return;
    }
  }

  if (used == sizeof(buffer) - 1 || byte == 0 || (!sms && (used == 95 || byte < 32 || byte > 126))) {
    overflow = true;
  } else if (!overflow) {
    buffer[used++] = static_cast<char>(byte);
  }
}

void KesselModem::cyclic(uint32_t now) {
  if ((sms || used || overflow) && now - lastByte >= (sms ? smsTimeout : commandTimeout)) {
    if (sms) reply(smsError);
    discardFrame();
  }
  if (!sms && now - lastCommand >= idleBeforeProbe && now - lastSwitch >= probeInterval) {
    const uint32_t nextBaud = baud == 9600 ? 115200 : 9600;
    lastSwitch = now;
    clearFrame();
    if (setBaud(nextBaud)) {
      baud = nextBaud;
      // Preserve the last text-mode choice while probing an existing session.
    } else {
      ++errorCount;
    }
  }
}

bool nextKesselEvent(const char *&cursor, KesselEvent &event) {
  while (const char *field = strstr(cursor, "E:")) {
    const char *id = field + 2;
    cursor = id;
    if (!digit(id[0]) || !digit(id[1]) || !digit(id[2]) || id[3] != '(') continue;
    const char *text = id + 4;
    const char *end = strchr(text, ')');
    const char *next = strstr(text, "E:");
    if (!end || (next && next < end)) continue;
    memcpy(event.id, id, 3);
    event.id[3] = '\0';
    event.text = text;
    event.length = end - text;
    cursor = end + 1;
    return true;
  }
  return false;
}

namespace {
std::string_view stationName(const char *sms) {
  if (strncmp(sms, "von:", 4) != 0) return {};
  const char *start = sms + 4;
  while (*start == ' ' || *start == '\t') ++start;
  const char *end = start;
  KesselEvent event;
  if (!nextKesselEvent(end, event)) return {};
  end = event.text - 6;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
  return {start, static_cast<size_t>(end - start)};
}
}

void kesselStation(const char *sms, char *station, size_t capacity) {
  if (!capacity) return;
  const auto name = stationName(sms).substr(0, capacity - 1);
  if (!name.empty()) name.copy(station, name.size());
  station[name.size()] = '\0';
}

bool kesselIsAlarm(const char *id) {
  // FKA-related faults and warnings from the TeleControl event list.
  constexpr const char *alarms[] = {
    "019", "020", "025", "031", "039", "040",
    "071", "072", "074", "075", "077", "094", "133"
  };
  for (const char *alarm : alarms) {
    if (strcmp(id, alarm) == 0) return true;
  }
  return false;
}

bool kesselHasAlarm(const char *sms) {
  KesselEvent event;
  while (nextKesselEvent(sms, event)) {
    if (kesselIsAlarm(event.id)) return true;
  }
  return false;
}

uint64_t kesselAlarmBit(const char *sms, uint8_t eventIndex) {
  KesselEvent event;
  for (uint8_t index = 0; nextKesselEvent(sms, event); ++index) {
    if (index == eventIndex && kesselIsAlarm(event.id)) return uint64_t{1} << index;
  }
  return 0;
}

void KesselRecentAlarms::add(const char *sms, uint32_t sequence, uint64_t acknowledged, bool showAcknowledged) {
  const auto station = stationName(sms);
  KesselEvent event;
  for (uint8_t index = 0; nextKesselEvent(sms, event); ++index) {
    const std::string_view id(event.id);
    // TeleControl events for power restoration and end of backwater.
    const std::string_view clears = id == "042" ? "019" : id == "083" ? "074" : "";
    if (!station.empty() && !clears.empty()) {
      for (size_t i = 0; i < count; ++i) {
        auto &alarm = entries[i];
        if (alarm.state == KesselAlarmState::AwaitingClear && alarm.station == station && alarm.event.id == clears) {
          alarm.state = KesselAlarmState::Cleared;
          alarm.clearedSequence = sequence;
        }
      }
    }
    if (!kesselIsAlarm(event.id) || bool(acknowledged & (uint64_t{1} << index)) != showAcknowledged) continue;
    ++total;
    if (count == limit) {
      std::move(entries + 1, entries + count, entries);
      --count;
    }
    const bool hasClearEvent = id == "019" || id == "074";
    const auto state = hasClearEvent && !station.empty() ? KesselAlarmState::AwaitingClear : KesselAlarmState::Unknown;
    entries[count++] = {event, station, sequence, 0, state, index};
  }
}
