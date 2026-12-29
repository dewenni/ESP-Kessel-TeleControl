#include <kesselProtocol.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ctime>

namespace {
constexpr char ok[] = "\r\nOK\r\n";
constexpr char error[] = "\r\nERROR\r\n";
constexpr char smsError[] = "\r\n+CMS ERROR: 500\r\n";
// Allow missed one-minute polls without changing the UART's baud probing.
constexpr uint32_t modemTimeout = 180000;
constexpr uint32_t initialProbeDelay = 15000;
constexpr uint32_t sessionProbeDelay = 75000;
constexpr uint32_t commandDelay = 40;
constexpr uint32_t probeInterval = 2000;
constexpr uint32_t commandTimeout = 1000;
constexpr uint32_t smsTimeout = 10000;

constexpr uint32_t ackTimeout = 120000;

bool digit(char byte) { return byte >= '0' && byte <= '9'; }
}

KesselModem::KesselModem(bool (*writeReply)(const char *), bool (*changeBaud)(uint32_t), bool (*saveSms)(const char *))
    : reply(writeReply), setBaud(changeBaud), store(saveSms) {}

const char *comfortAckName(ComfortAck state) {
  switch (state) {
  case ComfortAck::Ready: return "ready";
  case ComfortAck::Queued: return "queued";
  case ComfortAck::Sent: return "sent";
  case ComfortAck::ToneConfirmed: return "tone";
  case ComfortAck::ToneOnly: return "toneOnly";
  case ComfortAck::Confirmed: return "confirmed";
  case ComfortAck::Expired: return "expired";
  case ComfortAck::Unconfirmed: return "unconfirmed";
  case ComfortAck::Failed: return "failed";
  default: return "unavailable";
  }
}

bool KesselModem::trafficActive(uint32_t now) const {
  return heardCommand && !trafficTimedOut(now);
}

bool KesselModem::trafficTimedOut(uint32_t now) const {
  return now - lastCommand >= modemTimeout;
}

void KesselModem::begin(uint32_t now, Trace callback) {
  trace = callback;
  heardCommand = false;
  lastCommand = lastSwitch = now;
  resetAck();
}

void KesselModem::resetAck() {
  ack = ComfortAck::Unavailable;
  station[0] = sender[0] = '\0';
  inboxRead = false;
}

void KesselModem::clearFrame() {
  used = 0;
  sms = false;
  commandPending = false;
  overflow = false;
  skipLf = false;
}

void KesselModem::discardFrame() {
  if (sms && (ack == ComfortAck::Queued || canRequestAck())) resetAck();
  clearFrame();
  ++errorCount;
}

bool KesselModem::canRequestAck() const {
  return ack == ComfortAck::Ready || ack == ComfortAck::Expired ||
         ack == ComfortAck::ToneOnly || ack == ComfortAck::Unconfirmed || ack == ComfortAck::Failed;
}

bool KesselModem::requestAck(uint32_t now) {
  if (!canRequestAck()) return false;
  ack = ComfortAck::Queued;
  ackSince = now;
  return true;
}

void KesselModem::expireAck(uint32_t now) {
  if (now - ackSince < ackTimeout) return;
  if (ack == ComfortAck::Queued) ack = ComfortAck::Expired;
  if (ack == ComfortAck::Sent) ack = ComfortAck::Unconfirmed;
  // A missing 202 does not invalidate the 201 already received.
  if (ack == ComfortAck::ToneConfirmed) ack = ComfortAck::ToneOnly;
}

void KesselModem::observeSms(const char *text, uint32_t now) {
  expireAck(now);
  const auto name = kesselStationName(text);
  if (kesselHasAlarm(text)) {
    // A reply cannot select an individual fault. A new alarm needs a fresh decision.
    resetAck();
    if (!destination[0] || name.empty() || name.size() >= sizeof(station)) return;
    name.copy(station, name.size());
    station[name.size()] = '\0';
    strcpy(sender, destination);
    ack = ComfortAck::Ready;
    return;
  }
  if (name != station || name.empty()) {
    // Do not hand a pending response to another station on this UART.
    if (ack == ComfortAck::Queued || canRequestAck()) resetAck();
    return;
  }
  KesselEvent event;
  while (nextKesselEvent(text, event)) {
    const std::string_view id(event.id);
    if (ack == ComfortAck::Queued && (id == "005" || id == "202" || id == "042" || id == "083")) {
      ack = ComfortAck::Expired;
    }
    if (ack != ComfortAck::Sent && ack != ComfortAck::ToneConfirmed) continue;
    if (id == "201") ack = ComfortAck::ToneConfirmed;
    if (id == "202") ack = ComfortAck::Confirmed;
  }
}

const char *KesselModem::listSms(uint32_t now) {
  expireAck(now);
  if (ack != ComfortAck::Queued) return reply(ok) ? "TX OK" : "TX failed";

  // TS 27.005 +CMGL, slot 1. Reply to the destination of the last alarm.
  char response[128];
  const time_t stamp = time(nullptr);
  tm utc{};
  const bool timed = stamp >= 1704067200 && gmtime_r(&stamp, &utc);
  if (textMode) {
    char date[24]{};
    if (timed) strftime(date, sizeof(date), "\"%y/%m/%d,%H:%M:%S+00\"", &utc);
    snprintf(response, sizeof(response), "\r\n+CMGL: 1,\"REC UNREAD\",\"%s\",,%s\r\n1\r\n\r\nOK\r\n", sender, date);
  } else {
    if (!timed) {
      ack = ComfortAck::Failed;
      return reply(ok) ? "TX OK (no clock)" : "TX failed";
    }
    // SMS-DELIVER with no SMSC, swapped address/time digits and one GSM-7 digit '1'.
    const bool international = sender[0] == '+';
    const char *digits = sender + (international ? 1 : 0);
    const unsigned length = strlen(digits);
    char address[21]{}, date[16]{};
    for (unsigned i = 0; i < length; i += 2) {
      address[i] = i + 1 < length ? digits[i + 1] : 'F';
      address[i + 1] = digits[i];
    }
    strftime(date, sizeof(date), "%y%m%d%H%M%S00", &utc);
    for (int i = 0; i < 14; i += 2) std::swap(date[i], date[i + 1]);
    snprintf(response, sizeof(response), "\r\n+CMGL: 1,0,,%u\r\n0004%02X%02X%s0000%s0131\r\n\r\nOK\r\n",
             14 + (length + 1) / 2, length, international ? 0x91u : 0x81u, address, date);
  }
  // No automatic retransmission, including after a partial UART write.
  inboxRead = reply(response);
  ack = inboxRead ? ComfortAck::Sent : ComfortAck::Failed;
  ackSince = now;
  return inboxRead ? "TX +CMGL: [hidden], OK" : "TX failed";
}

void KesselModem::finishCommand(uint32_t now) {
  commandPending = false;
  command(now);
  used = 0;
  overflow = false;
}

void KesselModem::command(uint32_t now) {
  if (overflow || strncmp(buffer, "AT", 2) != 0) {
    if (trace) trace(baud, "frame", used, overflow ? "invalid byte/length" : "missing AT");
    ++errorCount;
    return;
  }
  heardCommand = true;
  lastCommand = now;

  const uint32_t rxBaud = baud;
  const char *result;
  if (strcmp(buffer, "AT") == 0 || strcmp(buffer, "ATE0") == 0) {
    result = reply(ok) ? "TX OK" : "TX failed";
  } else if (strcmp(buffer, "AT+IPR=0") == 0) {
    // The transport drains TX before it changes the speed.
    if (reply(ok) && setBaud(115200)) {
      baud = 115200;
      result = "TX OK -> 115200";
      lastSwitch = now;
      textMode = false;
      // A new modem session must never deliver a previous session's reply.
      resetAck();
    } else {
      result = "TX/baud change failed";
      ++errorCount;
    }
  } else if (strcmp(buffer, "AT+CPIN?") == 0) {
    result = reply("\r\n+CPIN: READY\r\nOK\r\n") ? "TX +CPIN: READY, OK" : "TX failed";
  } else if (strcmp(buffer, "AT^SPIC") == 0) {
    // The Comfort queries the retry counter even after CPIN: READY. No physical SIM.
    result = reply("\r\n^SPIC: 3\r\n\r\nOK\r\n") ? "TX ^SPIC: 3, OK" : "TX failed";
  } else if (strcmp(buffer, "AT+CMGF=1") == 0 || strcmp(buffer, "AT+CMGF=0") == 0) {
    textMode = buffer[8] == '1';
    result = reply(ok) ? "TX OK" : "TX failed";
  } else if (strcmp(buffer, "AT+CMGL=0") == 0 || strcmp(buffer, "AT+CMGL=4") == 0 || strcmp(buffer, "AT+CMGL=\"REC UNREAD\"") == 0 ||
             strcmp(buffer, "AT+CMGL=\"ALL\"") == 0 || strcmp(buffer, "AT+CMGL") == 0) {
    result = listSms(now);
  } else if (inboxRead && (!strcmp(buffer, "AT+CMGD=1") || !strcmp(buffer, "AT+CMGD=1,0"))) {
    inboxRead = false;
    result = reply(ok) ? "TX OK" : "TX failed";
  } else if (textMode && strncmp(buffer, "AT+CMGS=\"", 9) == 0 && used > 10 && buffer[used - 1] == '"') {
    // Keep accepting outbound messages even if the address cannot be used for a reply.
    destination[0] = '\0';
    const std::string_view number(buffer + 9, used - 10);
    const auto digits = number.substr(number.front() == '+' ? 1 : 0);
    if (!digits.empty() && digits.size() <= 20 && std::all_of(digits.begin(), digits.end(), digit)) {
      number.copy(destination, number.size());
      destination[number.size()] = '\0';
    }
    sms = reply("\r\n> ");
    if (trace) trace(rxBaud, "AT+CMGS=[hidden]", used, sms ? "TX >" : "TX failed");
    return;
  } else {
    ++errorCount;
    const bool sent = reply(error);
    if (trace) {
      // Preserve basic, compound and vendor commands. Stop before arguments,
      // dial strings or runs of digits, even for an unrecognized command.
      char name[28] = "AT";
      size_t i = 2;
      for (; i < used && i < sizeof(name) - 1; ++i) {
        const char c = buffer[i];
        if (strchr("=\",;:", c) || (digit(c) && digit(buffer[i + 1]))) break;
        if ((c == 'D' || c == 'd') && (i == 2 || buffer[i - 1] == ' ')) {
          name[i++] = c;
          break;
        }
        name[i] = c;
      }
      trace(rxBaud, name, used, sent ? "TX ERROR (unsupported)" : "TX failed (unsupported)");
    }
    return;
  }
  // Only fixed, recognized commands reach here. Log after the timing-sensitive IPR switch.
  if (trace) trace(rxBaud, buffer, used, result);
}

void KesselModem::receive(uint8_t byte, uint32_t now) {
  lastByte = now;
  const bool ignoredLf = skipLf && byte == '\n';
  skipLf = false;
  if (ignoredLf) return;
  // A pipelined frame must not overwrite the command waiting in the same buffer.
  if (commandPending) finishCommand(now);

  if (sms) {
    if (byte == 0x1b) {
      const size_t length = used;
      clearFrame();
      const bool sent = reply(ok);
      if (trace) trace(baud, "SMS cancelled", length, sent ? "TX OK" : "TX failed");
      return;
    }
    if (byte == 0x1a) {
      buffer[used] = '\0';
      if (!overflow && used && store(buffer)) {
        observeSms(buffer, now);
        const bool sent = reply("\r\n+CMGS: 1\r\n\r\nOK\r\n");
        if (trace) trace(baud, "SMS stored", used, sent ? "TX +CMGS: 1, OK" : "TX failed");
      } else {
        // A dropped SMS might contain a new fault or a change of station.
        if (ack == ComfortAck::Queued || canRequestAck()) resetAck();
        ++errorCount;
        const bool sent = reply(smsError);
        const char *reason = overflow ? "SMS invalid" : (used ? "SMS store failed" : "SMS empty");
        if (trace) trace(baud, reason, used, sent ? "TX +CMS ERROR: 500" : "TX failed");
      }
      lastCommand = now;
      clearFrame();
      return;
    }
  } else {
    if (byte == '\n') return;
    if (byte == '\r') {
      skipLf = true;
      if (used || overflow) {
        buffer[used] = '\0';
        // Match the USB-RS232 capture: IPR and high-speed ATE0 were immediate.
        // Leave the other commands in the parser buffer until their reply is due.
        if (overflow || !strcmp(buffer, "AT+IPR=0") || (baud == 115200 && !strcmp(buffer, "ATE0"))) {
          finishCommand(now);
        } else {
          commandPending = true;
        }
      }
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
  expireAck(now);
  if (commandPending) {
    if (now - lastByte >= commandDelay) finishCommand(now);
    return;
  }
  if ((sms || used || overflow) && now - lastByte >= (sms ? smsTimeout : commandTimeout)) {
    const char *result = "discarded";
    if (sms) result = reply(smsError) ? "TX +CMS ERROR: 500" : "TX failed";
    if (trace) trace(baud, sms ? "SMS timeout" : "AT timeout", used, result);
    discardFrame();
  }
  const uint32_t idleBeforeProbe = heardCommand && baud == 115200 ? sessionProbeDelay : initialProbeDelay;
  if (!sms && now - lastCommand >= idleBeforeProbe && now - lastSwitch >= probeInterval) {
    const uint32_t nextBaud = baud == 9600 ? 115200 : 9600;
    lastSwitch = now;
    if (trace && (used || overflow)) trace(baud, "partial frame", used, "discarded on probe");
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
    event.length = static_cast<uint16_t>(end - text);
    event.index = event.lastIndex = 0;
    cursor = end + 1;
    return true;
  }
  return false;
}

namespace {
std::string_view trim(std::string_view text) {
  constexpr char space[] = " \t\r\n";
  const auto first = text.find_first_not_of(space);
  if (first == text.npos) return {};
  return text.substr(first, text.find_last_not_of(space) - first + 1);
}

// Parse the five counters only if the entire statistics payload matches.
bool readCounters(std::string_view rest, std::string_view (&values)[5]) {
  constexpr std::string_view labels[] = {"Netz ", "Netzausf. ", "R.stau ", "R.Stau ", "Klappe "};
  for (size_t i = 0; i < 5; ++i) {
    if (rest.substr(0, labels[i].size()) != labels[i]) return false;
    rest.remove_prefix(labels[i].size());
    const size_t digits = rest.find_first_not_of("0123456789");
    if (!digits || digits == rest.npos || digits > 9) return false;
    const bool hours = i < 3;
    const size_t length = digits + (hours ? 2 : 0);
    if (rest.size() <= length || rest[length] != (hours ? 'h' : 'x')) return false;
    if (hours && (rest[digits] != '.' || !digit(rest[digits + 1]))) return false;
    auto value = rest.substr(0, length);
    while (value.size() > 1 && value[0] == '0' && digit(value[1])) value.remove_prefix(1);
    values[i] = value;
    rest = trim(rest.substr(length + 1));
  }
  if (rest.empty()) return true;
  values[4] = {};
  return false;
}
} // namespace

void KesselOperatingData::add(const char *text, uint32_t id, uint32_t timestamp, uint32_t uptime) {
  const auto name = kesselStationName(text);
  if (name.empty() || name.size() >= sizeof(station)) {
    stopEstimate();
    return;
  }
  if (name != station) {
    *this = {};
    name.copy(station, name.size());
  }

  const auto body = trim(name.data() + name.size());
  if (body.substr(0, 5) == "Netz ") {
    std::string_view counters[5];
    if (!readCounters(body, counters)) return;
    sequence = id;
    receivedAt = timestamp;
    mainsHours = atof(counters[0].data());
    outageHours = atof(counters[1].data());
    backwaterHours = atof(counters[2].data());
    backwaterCount = strtoul(counters[3].data(), nullptr, 10);
    flapCount = strtoul(counters[4].data(), nullptr, 10);
    elapsed = 0;
    // Records restored from flash have no continuous uptime reference.
    since = timestamp ? uptime : 0;
    return;
  }

  // Read in wire order, including repeated transitions in the same SMS.
  const char *cursor = name.data() + name.size();
  KesselEvent event;
  while (nextKesselEvent(cursor, event)) {
    const std::string_view code(event.id);
    if (code == "019" && power != Power::Outage) {
      if (since) elapsed += uptime - since;
      power = Power::Outage;
    } else if (code == "042" && power != Power::Restored) {
      // Without a matching loss the duration of the gap is unknown.
      since = power == Power::Outage && since ? uptime : 0;
      power = Power::Restored;
    }
  }
}

uint32_t KesselOperatingData::extraTenths(uint32_t uptime) const {
  if (!since || uptime < since) return 0;
  return (elapsed + (power == Power::Outage ? 0 : uptime - since)) / 360;
}

std::string_view kesselStationName(const char *sms) {
  if (strncmp(sms, "von:", 4) != 0) return {};
  const std::string_view body(sms + 4);
  auto end = body.find("E:");
  if (end == body.npos) end = body.rfind(" Netz ");
  return end == body.npos ? std::string_view{} : trim(body.substr(0, end));
}

KesselSms::KesselSms(const char *text, uint64_t ack)
    : raw(text), station(kesselStationName(text)), acknowledged(ack) {
  const char *cursor = station.empty() ? text : station.data() + station.size();
  const auto body = trim(cursor);
  if (body.substr(0, 5) == "Netz " && readCounters(body, counters)) return;

  const char *previous = cursor;
  KesselEvent event;
  uint8_t index = 0;
  while (nextKesselEvent(cursor, event)) {
    if (index >= sizeof(events) / sizeof(events[0])) {
      incomplete = true;
      return;
    }
    const char *start = event.text - 6;
    if (!trim({previous, static_cast<size_t>(start - previous)}).empty()) incomplete = true;
    previous = cursor;
    event.index = event.lastIndex = index++;
    // Use exact bytes, not just the code. Some codes have several meanings.
    size_t i = 0;
    while (i < count && (memcmp(events[i].id, event.id, 3) || events[i].value() != event.value())) ++i;
    if (i == count) {
      events[count++] = event;
    } else {
      events[i].lastIndex = event.index;
      // Preserve acknowledgements made with firmware that showed every copy.
      if (ack & (uint64_t{1} << event.index)) acknowledged |= uint64_t{1} << events[i].index;
    }
  }
  if (count) incomplete |= !trim(previous).empty();
  else incomplete = body.find("E:") != body.npos || body.substr(0, 5) == "Netz ";
}

// German characters in the Comfort's GSM alphabet. Keep existing UTF-8 intact.
std::string kesselUtf8(std::string_view text) {
  std::string result;
  result.reserve(text.size());
  for (const char c : text) {
    switch (c) {
    case '[': result += "Ä"; break;
    case '\\': result += "Ö"; break;
    case '^': result += "Ü"; break;
    case '{': result += "ä"; break;
    case '|': result += "ö"; break;
    case '~': result += "ü"; break;
    case '\x1e': result += "ß"; break;
    default: result += c;
    }
  }
  return result;
}

bool kesselKnownCode(const char *id) {
  // IDs from the TeleControl help table plus 000 as sent by the Comfort.
  if (!id || strlen(id) != 3 || !digit(id[0]) || !digit(id[1]) || !digit(id[2])) return false;
  const int code = (id[0] - '0') * 100 + (id[1] - '0') * 10 + id[2] - '0';
  return code <= 43 || (code >= 51 && code <= 69) || (code >= 71 && code <= 83) ||
         (code >= 91 && code <= 97) || (code >= 111 && code <= 120) ||
         (code >= 131 && code <= 135) || (code >= 151 && code <= 153) ||
         code == 201 || code == 202 || code == 251 || code == 252 ||
         (code >= 301 && code <= 322) || code == 351;
}

std::string KesselSms::summary(bool german, Format format) const {
  const bool notification = format == Format::Notification;
  std::string result;
  if (statistics()) {
    static constexpr const char *labels[][5] = {
      {"Mains", "Power outage", "Backwater", "Backwater events", "Flap cycles"},
      {"Netz", "Netzausfall", "Rückstau", "Rückstauereignisse", "Klappenzyklen"}
    };
    for (size_t i = 0; i < 5; ++i) {
      if (i) result += notification ? "\n" : " · ";
      if (notification && i == 0) result += german ? "Netzbetrieb" : "Mains operation";
      else result += labels[german][i];
      result += notification ? ": " : " ";
      for (char c : counters[i]) result += german && c == '.' ? ',' : c;
      if (i < 3) result += " h";
    }
    return result;
  }
  if (!count) return kesselUtf8(trim(raw));
  for (const auto &event : *this) {
    if (event.index) result += '\n';
    if (notification) result += "E:";
    result += event.id;
    result += "  ";
    result += kesselUtf8(event.value());
  }
  if (incomplete) result += german ? "\nUnvollständige Meldung" : "\nIncomplete message";
  return result;
}

void kesselStation(const char *sms, char *station, size_t capacity) {
  if (!capacity) return;
  const auto name = kesselStationName(sms).substr(0, capacity - 1);
  if (!name.empty()) name.copy(station, name.size());
  station[name.size()] = '\0';
}

bool kesselIsAlarm(const char *id) {
  // Local fault and warning policy for TeleControl 434-033 (08/2024).
  // Normal operations, acknowledgements and unknown IDs remain informational.
  if (!id || !digit(id[0]) || !digit(id[1]) || !digit(id[2]) || id[3]) return false;
  const int code = (id[0] - '0') * 100 + (id[1] - '0') * 10 + (id[2] - '0');
  return (code >= 19 && code <= 22) || code == 25 || code == 27 || code == 28 ||
         code == 31 || (code >= 39 && code <= 41) || code == 43 ||
         (code >= 51 && code <= 67) ||                         // Pumps and motors
         code == 71 || code == 72 || code == 74 || code == 75 || code == 77 ||
         (code >= 91 && code <= 97) ||                         // Sensors
         (code >= 113 && code <= 120) ||                       // SonicControl
         (code >= 131 && code <= 133) || code == 152 ||         // Communications
         code == 251 || code == 252 ||                         // Actuators
         (code >= 301 && code <= 322);                         // Expansion units E1/E2
}

std::string_view kesselClearedAlarm(std::string_view id) {
  return id == "042" ? "019" : id == "083" ? "074" : "";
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
  const KesselSms message(sms, acknowledged);
  const auto station = message.station;
  for (const auto &event : message) {
    const auto index = event.index;
    const std::string_view id(event.id);
    if (!kesselIsAlarm(event.id) || bool(message.acknowledged & (uint64_t{1} << index)) != showAcknowledged) continue;
    ++total;
    if (count == limit) {
      std::move(entries + 1, entries + count, entries);
      --count;
    }
    const bool hasClearEvent = id == "019" || id == "074";
    const auto state = hasClearEvent && !station.empty() ? KesselAlarmState::AwaitingClear : KesselAlarmState::Unknown;
    entries[count++] = {event, station, sequence, 0, state, index};
  }
  if (station.empty()) return;
  // A repeated alarm or clearance may straddle its opposite within one SMS.
  // Use the last position of each pair while displaying its first occurrence.
  for (const auto &event : message) {
    const auto clears = kesselClearedAlarm(event.id);
    if (clears.empty()) continue;
    for (size_t i = 0; i < count; ++i) {
      auto &alarm = entries[i];
      if (alarm.sequence == sequence && alarm.event.lastIndex > event.lastIndex) continue;
      if (alarm.state == KesselAlarmState::AwaitingClear && alarm.station == station && alarm.event.id == clears) {
        alarm.state = KesselAlarmState::Cleared;
        alarm.clearedSequence = sequence;
      }
    }
  }
}
