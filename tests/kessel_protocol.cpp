#include <kesselProtocol.h>

#include <cassert>
#include <string>
#include <vector>

namespace {
std::vector<std::string> transcript;
bool storageOK = true;
bool writeOK = true;
uint32_t tick = 0;

bool writeReply(const char *text) {
  transcript.emplace_back(text);
  return writeOK;
}

bool changeBaud(uint32_t baud) {
  transcript.emplace_back(std::to_string(baud));
  return true;
}

bool storeSms(const char *text) {
  transcript.emplace_back(text);
  return storageOK;
}

void feed(KesselModem &modem, const std::string &bytes) {
  for (const unsigned char byte : bytes) {
    modem.receive(byte, ++tick);
    if (byte == '\r') modem.cyclic(tick += 40);
  }
}

void expect(std::initializer_list<std::string> expected) {
  assert(transcript == std::vector<std::string>(expected));
  transcript.clear();
}
}

static void testModemStatus() {
  KesselModem modem(writeReply, changeBaud, storeSms);
  const uint32_t start = UINT32_MAX - 90000;
  modem.begin(start);
  assert(!modem.hasTraffic() && !modem.trafficActive(start));
  assert(!modem.trafficTimedOut(start + 179999));
  assert(modem.trafficTimedOut(start + 180000));

  // Poll just before millis() wraps. An invalid frame must not extend the timeout.
  uint32_t now = start;
  for (const char c : std::string("AT\r")) modem.receive(c, ++now);
  modem.cyclic(now += 40);
  expect({"\r\nOK\r\n"});
  const auto contact = now;
  now += 120000;
  for (const char c : std::string("bad\r")) modem.receive(c, ++now);
  modem.cyclic(now += 40);
  assert(modem.lastTraffic() == contact);
  assert(modem.trafficActive(contact + 179999));
  assert(!modem.trafficActive(contact + 180000) && modem.trafficTimedOut(contact + 180000));
  now = contact + 180000;
  for (const char c : std::string("AT\r")) modem.receive(c, ++now);
  modem.cyclic(now += 40);
  expect({"\r\nOK\r\n"});
  assert(modem.trafficActive(now) && !modem.trafficTimedOut(now));
}

static void testComfortTiming() {
  KesselModem modem(writeReply, changeBaud, storeSms);
  modem.begin(tick);
  const auto receive = [&](const std::string &bytes) {
    for (const unsigned char byte : bytes) modem.receive(byte, ++tick);
  };
  receive("AT+IPR=0\rATE0\r");
  expect({"\r\nOK\r\n", "115200", "\r\nOK\r\n"});
  receive("AT+CPIN?\r\n");
  modem.cyclic(tick += 39);
  expect({});
  modem.cyclic(++tick);
  expect({"\r\n+CPIN: READY\r\nOK\r\n"});
  modem.cyclic(tick += 61000);
  assert(modem.baudrate() == 115200 && modem.trafficActive(tick));
  receive("ATE0\rAT+CMGF=1\r");
  expect({"\r\nOK\r\n"});
  modem.cyclic(tick += 40);
  expect({"\r\nOK\r\n"});
  receive("AT+CMGS=\"0\"\r");
  modem.discardFrame();
  modem.cyclic(tick += 40);
  expect({});
}

static void testModemTrace() {
  static std::vector<std::string> log;
  KesselModem modem(writeReply, changeBaud, storeSms);
  modem.begin(tick, [](uint32_t baud, const char *input, size_t, const char *result) {
    log.emplace_back(std::to_string(baud) + " " + input + " | " + result);
  });
  feed(modem, "AT+IPR=0\rAT+CMGF=1\rAT+CPIN=\"5678\"\rAT+CMGS=\"+4912345\"\r");
  feed(modem, "von: Secret E:072(Private)\032");
  assert(modem.requestAck(tick));
  feed(modem, "AT^SPIC\rAT+CMGL=4\rAT+CMGL=4\r");
  feed(modem, "AT&F0E0\rAT^SYS?\rAT +CSQ\rATD+4912345;\r");
  feed(modem, "invalid\rAT+CMGS=\"+4912345\"\runfinished");
  tick += 10000;
  modem.cyclic(tick);
  writeOK = false;
  feed(modem, "AT\r");
  writeOK = true;
  const std::vector<std::string> expected = {
      "9600 AT+IPR=0 | TX OK -> 115200",
      "115200 AT+CMGF=1 | TX OK",
      "115200 AT+CPIN | TX ERROR (unsupported)",
      "115200 AT+CMGS=[hidden] | TX >",
      "115200 SMS stored | TX +CMGS: 1, OK",
      "115200 AT^SPIC | TX ^SPIC: 3, OK",
      "115200 AT+CMGL=4 | TX +CMGL: [hidden], OK",
      "115200 AT+CMGL=4 | TX OK",
      "115200 AT&F0E0 | TX ERROR (unsupported)",
      "115200 AT^SYS? | TX ERROR (unsupported)",
      "115200 AT +CSQ | TX ERROR (unsupported)",
      "115200 ATD | TX ERROR (unsupported)",
      "115200 frame | missing AT",
      "115200 AT+CMGS=[hidden] | TX >",
      "115200 SMS timeout | TX +CMS ERROR: 500",
      "115200 AT | TX failed",
  };
  assert(log == expected);
  transcript.clear();
}

static void testComfortAck() {
  KesselModem modem(writeReply, changeBaud, storeSms);
  modem.begin(tick);
  const auto sms = [&](const char *message, const char *number = "+49123") {
    feed(modem, std::string("AT+CMGS=\"") + number + "\"\r" + message + "\032");
    expect({"\r\n> ", message, "\r\n+CMGS: 1\r\n\r\nOK\r\n"});
  };
  assert(!modem.requestAck(tick));
  sms("von: A E:072(Motor)", "invalid");
  assert(!modem.requestAck(tick));
  sms("E:072(Motor)");
  assert(!modem.requestAck(tick));
  sms("von: A E:072(Motor)");
  assert(modem.ackState() == ComfortAck::Ready);
  sms("von: A E:004(Ton)", "123");
  assert(modem.requestAck(tick) && !modem.requestAck(tick));
  feed(modem, "AT+CMGL=\"REC UNREAD\"\r");
  assert(transcript.size() == 1);
  assert(transcript[0].find("\r\n+CMGL: 1,\"REC UNREAD\",\"+49123\",,") == 0);
  assert(transcript[0].find("\r\n1\r\n\r\nOK\r\n") != std::string::npos);
  transcript.clear();
  assert(modem.ackState() == ComfortAck::Sent && !modem.requestAck(tick));
  feed(modem, "AT+CMGL=0\rAT+CMGL=4\rAT+CMGD=1\r");
  expect({"\r\nOK\r\n", "\r\nOK\r\n", "\r\nOK\r\n"});
  sms("von: B E:202(Andere Station)");
  sms("von: A E:004(Ton)E:005(Fehler)E:042(Netz)");
  assert(modem.ackState() == ComfortAck::Sent);
  sms("von: A E:201(Ton)");
  assert(modem.ackState() == ComfortAck::ToneConfirmed);
  storageOK = false;
  feed(modem, "AT+CMGS=\"0\"\rvon: A E:202(Fehler)\032");
  expect({"\r\n> ", "von: A E:202(Fehler)", "\r\n+CMS ERROR: 500\r\n"});
  storageOK = true;
  assert(modem.ackState() == ComfortAck::ToneConfirmed);
  sms("von: A E:202(Fehler)");
  assert(modem.ackState() == ComfortAck::Confirmed && !modem.requestAck(tick));

  // The Comfort polled in text mode, deleted the SMS and sent 201 without 202.
  sms("von: A E:072(Motorfehler)");
  assert(modem.requestAck(tick));
  feed(modem, "AT+CMGL=\"ALL\"\r");
  assert(modem.ackState() == ComfortAck::Sent);
  const uint32_t sentAt = tick;
  transcript.clear();
  feed(modem, "AT+CMGD=1\r");
  expect({"\r\nOK\r\n"});
  tick += 60000;
  sms("von: A E:201(Alarm per SMS quittiert)");
  tick = sentAt + 119999;
  modem.cyclic(tick);
  assert(modem.ackState() == ComfortAck::ToneConfirmed && !modem.canRequestAck());
  modem.cyclic(++tick);
  assert(modem.ackState() == ComfortAck::ToneOnly && modem.canRequestAck());
  transcript.clear(); // Ignore the idle baud probe.
  feed(modem, "AT+CMGL=\"ALL\"\r");
  expect({"\r\nOK\r\n"});
  sms("von: A E:202(Spaet)");
  assert(modem.ackState() == ComfortAck::ToneOnly);
  assert(modem.requestAck(tick) && !modem.requestAck(tick));

  sms("von: A E:072(Motor)");
  assert(modem.requestAck(tick));
  sms("von: B E:004(Andere Station)");
  assert(modem.ackState() == ComfortAck::Unavailable);
  sms("von: A E:072(Motor)");
  assert(modem.requestAck(tick));
  sms("von: B E:019(Netz)");
  feed(modem, "AT+CMGL\r");
  expect({"\r\nOK\r\n"});
  assert(modem.ackState() == ComfortAck::Ready && std::string(modem.ackStation()) == "B");
  assert(modem.requestAck(tick));
  tick += 120000;
  feed(modem, "AT+CMGL=0\r");
  expect({"\r\nOK\r\n"});
  assert(modem.ackState() == ComfortAck::Expired);
  assert(modem.requestAck(tick));
  feed(modem, "AT+CMGF=0\rAT+CMGL=4\r");
  assert(transcript.size() == 2 && transcript[0] == "\r\nOK\r\n");
  const std::string prefix = "\r\n+CMGL: 1,0,,17\r\n000405919421F30000";
  assert(transcript[1].find(prefix) == 0);
  assert(transcript[1].substr(prefix.size() + 14) == "0131\r\n\r\nOK\r\n");
  transcript.clear();
  tick += 120000;
  feed(modem, "AT+CMGF=1\r");
  expect({"\r\nOK\r\n"});
  modem.cyclic(tick);
  assert(modem.ackState() == ComfortAck::Unconfirmed);
  sms("von: B E:202(Spaet)");
  assert(modem.ackState() == ComfortAck::Unconfirmed);
  assert(modem.requestAck(tick));
  writeOK = false;
  feed(modem, "AT+CMGL=0\r");
  writeOK = true;
  assert(modem.ackState() == ComfortAck::Failed);
  transcript.clear();
  feed(modem, "AT+CMGL=0\r");
  expect({"\r\nOK\r\n"});
  assert(modem.requestAck(tick));
  feed(modem, "AT+IPR=0\rAT+CMGF=1\rAT+CMGL=0\r");
  expect({"\r\nOK\r\n","115200","\r\nOK\r\n","\r\nOK\r\n"});
  assert(modem.ackState() == ComfortAck::Unavailable);
}

static void testTeleControlAlarms() {
  // Include range edges and normal events from each device family.
  for (const char *id : {"019", "021", "022", "025", "027", "028", "031", "039", "041", "043",
                         "051", "062", "067", "071", "072", "074", "075", "077", "091", "094", "097",
                         "113", "118", "120", "131", "132", "133", "152", "251", "252", "301", "311", "312", "322"}) {
    assert(kesselIsAlarm(id));
  }
  for (const char *id : {"", "51", "05A", "0510", "000", "004", "005", "018", "023", "024", "026", "029",
                         "030", "032", "038", "042", "044", "050", "068", "069", "073", "076", "078",
                         "080", "083", "090", "098", "112", "121", "130", "134", "151", "153", "201", "202",
                         "250", "253", "300", "323", "351", "999"}) {
    assert(!kesselIsAlarm(id));
  }
  const char mixed[] = "von: Pumpstation E:069(Start)E:055(Overcurrent)E:312(E2)";
  assert(kesselHasAlarm(mixed));
  assert(!kesselAlarmBit(mixed, 0) && kesselAlarmBit(mixed, 1) == 2);
  KesselRecentAlarms alarms;
  alarms.add(mixed, 1, 2);
  assert(alarms.total == 1 && std::string(alarms.entries[0].event.id) == "312");
  assert(alarms.entries[0].state == KesselAlarmState::Unknown);
}

static void testSmsEvents() {
  const char raw[] = "von: RUECKSTAU E:010(Logbuch gelesen)E:010(Logbuch gelesen)";
  const KesselSms log(raw);
  assert(log.count == 1 && !log.incomplete && log.station == "RUECKSTAU");
  constexpr auto notification = KesselSms::Format::Notification;
  assert(log.summary(true, notification) == "E:010  Logbuch gelesen");
  assert(log.events[0].index == 0 && log.events[0].lastIndex == 1);
  assert(std::string(raw) == "von: RUECKSTAU E:010(Logbuch gelesen)E:010(Logbuch gelesen)");

  const KesselSms flap("von:  RUECKSTAU  E:000(Klappe Handbetrieb)E:073(Klappe geschlossen)E:080(Klappe ge|ffnet)");
  assert(flap.count == 3 && !flap.incomplete && flap.station == "RUECKSTAU");
  assert(flap.summary(true) == "000  Klappe Handbetrieb\n073  Klappe geschlossen\n080  Klappe geöffnet");
  assert(flap.summary(true, notification) ==
         "E:000  Klappe Handbetrieb\nE:073  Klappe geschlossen\nE:080  Klappe geöffnet");
  assert(kesselUtf8("[\\^{|~\x1e geöffnet") == "ÄÖÜäöüß geöffnet");
  assert(kesselKnownCode("000") && kesselKnownCode("010") && kesselKnownCode("351"));
  assert(!kesselKnownCode("999") && !kesselKnownCode("12") && !kesselKnownCode("4xy"));
  const KesselSms mixed("von: A E:010(X)E:010(Y)E:999(X)E:010(X)");
  assert(mixed.count == 3 && mixed.events[1].value() == "Y" && mixed.events[2].index == 2);
  const KesselSms partial("von: A E:019(Broken E:072(Motor)E:00");
  assert(partial.incomplete && partial.count == 1 && partial.events[0].value() == "Motor");
  assert(KesselSms("von: A E:01").incomplete);
  assert(KesselSms("Freitext").summary(true) == "Freitext");

  const KesselSms stats("von: RUECKSTAU Netz 00010.4h Netzausf. 00186.8h R.stau 0000.0h R.Stau 0000x Klappe 0008x");
  assert(stats.station == "RUECKSTAU" && stats.count == 0 && stats.statistics() && !stats.incomplete);
  assert(stats.counters[0] == "10.4" && stats.counters[1] == "186.8" && stats.counters[2] == "0.0");
  assert(stats.counters[3] == "0" && stats.counters[4] == "8");
  assert(stats.summary(true).find("Netz 10,4 h") == 0 && stats.summary(false).find("Mains 10.4 h") == 0);
  assert(stats.summary(true, notification) ==
         "Netzbetrieb: 10,4 h\nNetzausfall: 186,8 h\nRückstau: 0,0 h\nRückstauereignisse: 0\nKlappenzyklen: 8");
  assert(stats.summary(false, notification).find("Mains operation: 10.4 h\nPower outage: 186.8 h") == 0);
  const KesselSms truncated("von: Station 1 Netz 00010.4h Netzausf. 00186.8h");
  assert(!truncated.statistics() && truncated.incomplete && truncated.station == "Station 1");

  // Acknowledgements refer to raw positions in flash, even after grouping.
  const char repeats[] = "von: A E:010(L)E:010(L)E:072(M)E:072(M)E:072(N)";
  KesselRecentAlarms open, done;
  open.add(repeats, 1, 8);
  done.add(repeats, 1, 8, true);
  assert(done.total == 1 && done.entries[0].eventIndex == 2);
  assert(open.total == 1 && open.entries[0].eventIndex == 4);
  assert(kesselAlarmBit(repeats, done.entries[0].eventIndex) == 4);
  open.add(repeats, 2);
  assert(open.total == 3 && open.entries[1].sequence == 2);

  KesselRecentAlarms history;
  history.add("von: A E:019(X)E:042(Y)E:019(X)", 1);
  assert(history.total == 1 && history.entries[0].state == KesselAlarmState::AwaitingClear);
  history.add("von: A E:042(Y)E:019(X)E:042(Y)", 2);
  assert(history.total == 2 && history.entries[0].clearedSequence == 2 && history.entries[1].clearedSequence == 2);
}

static void testOperatingData() {
  constexpr char report[] = "von: RUECKSTAU Netz 00010.4h Netzausf. 00186.8h R.stau 0000.0h R.Stau 0000x Klappe 0008x";
  KesselOperatingData data;
  assert(!data.sequence && !data.extraTenths(1000));
  data.add(report, 13, 1000, 100);
  data.add("von: RUECKSTAU E:010(Logbuch gelesen)E:010(Logbuch gelesen)", 14, 1051, 151);
  data.add("von: RUECKSTAU Netz 00012.0h Netzausf. 00186.8h", 15, 1100, 200);
  assert(data.sequence == 13 && data.receivedAt == 1000 && std::string(data.station) == "RUECKSTAU");
  assert(data.mainsHours == 10.4 && data.outageHours == 186.8 && data.backwaterHours == 0);
  assert(data.backwaterCount == 0 && data.flapCount == 8);
  assert(data.extraTenths(459) == 0 && data.extraTenths(460) == 1);

  data.add("von: RUECKSTAU E:019(A)E:042(B)E:019(A)", 16, 1600, 700);
  assert(data.extraTenths(4300) == 1);
  data.add("von: RUECKSTAU E:042(B)E:042(B)", 17, 5200, 4300);
  assert(data.extraTenths(4419) == 1 && data.extraTenths(4420) == 2);
  assert(data.mainsHours == 10.4 && data.outageHours == 186.8);

  data.add(report, 18, 5400, 4500);
  assert(data.sequence == 18 && data.extraTenths(4500) == 0 && data.extraTenths(8100) == 10);
  data.stopEstimate();
  assert(data.sequence == 18 && !data.extraTenths(8200));
  data.add(report, 19, 0, 8300);
  assert(data.sequence == 19 && !data.receivedAt && !data.extraTenths(9000));
  data.add(report, 20, 9800); // Restored after restarting the ESP.
  assert(data.sequence == 20 && !data.extraTenths(9900));
  data.add("von: RUECKSTAU E:019(A)", 21, 10000, 100);
  data.add(report, 22, 10100, 200);
  assert(!data.extraTenths(1000));
  data.add("von: RUECKSTAU E:042(B)", 23, 10900, 1000);
  assert(data.extraTenths(1360) == 1);
  data.add("von: Other E:010(X)", 24, 11400, 1500);
  assert(!data.sequence && !data.extraTenths(3000));
  data.add(report, 25, 11500, 1600);
  data.add("von: RUECKSTAU E:042(B)", 26, 12000, 2100);
  assert(!data.extraTenths(4000)); // Unknown outage duration.
  data.add("von: RUECKSTAU Netz 00012.7h Netzausf. 00190.0h R.stau 0000.1h R.Stau 0001x Klappe 0010x", 27, 14000, 4100);
  assert(data.sequence == 27 && data.mainsHours == 12.7 && data.backwaterCount == 1 && data.flapCount == 10);
  assert(data.extraTenths(4460) == 1);
}

int main() {
  testOperatingData();
  testSmsEvents();
  testModemStatus();
  testComfortTiming();
  testModemTrace();
  testComfortAck();
  testTeleControlAlarms();
  KesselModem modem(writeReply, changeBaud, storeSms);
  modem.begin(tick);
  feed(modem, "AT\rATE0\rAT+IPR=0\r");
  expect({"\r\nOK\r\n", "\r\nOK\r\n", "\r\nOK\r\n", "115200"});
  assert(modem.baudrate() == 115200);
  feed(modem, "ATE0\rAT+CPIN?\rAT^SPIC\rAT+CMGF=1\rAT+CMGL=0\r");
  expect({"\r\nOK\r\n", "\r\n+CPIN: READY\r\nOK\r\n", "\r\n^SPIC: 3\r\n\r\nOK\r\n", "\r\nOK\r\n", "\r\nOK\r\n"});
  assert(modem.errors() == 0 && modem.baudrate() == 115200);

  const char sms[] = "von: Musterstation E:000(Klappe Handbetrieb)E:004(Ak. Alarm quittiert)\r\n";
  feed(modem, "AT+CMGS=\"0\"\r\n");
  feed(modem, sms);
  feed(modem, "\032");
  expect({"\r\n> ", sms, "\r\n+CMGS: 1\r\n\r\nOK\r\n"});

  storageOK = false;
  feed(modem, "AT+CMGS=\"0\"\rvon: Musterstation E:019(Netzausfall)\032");
  expect({"\r\n> ", "von: Musterstation E:019(Netzausfall)", "\r\n+CMS ERROR: 500\r\n"});
  storageOK = true;
  feed(modem, "AT+CMGS=\"0\"\rverworfen\033AT\r");
  expect({"\r\n> ", "\r\nOK\r\n", "\r\nOK\r\n"});
  feed(modem, "AT+CMGS=\"0\"\r" + std::string(KESSEL_SMS_SIZE, 'x') + "\032AT\r");
  expect({"\r\n> ", "\r\n+CMS ERROR: 500\r\n", "\r\nOK\r\n"});
  feed(modem, "AT+CMGS=\"0\"\runvollständig");
  tick += 10000;
  modem.cyclic(tick);
  expect({"\r\n> ", "\r\n+CMS ERROR: 500\r\n"});
  feed(modem, "AT+CMGF=0\rAT+CMGS=42\r");
  expect({"\r\nOK\r\n", "\r\nERROR\r\n"});

  tick += 75000;
  modem.cyclic(tick);
  assert(modem.trafficActive(tick)); // Baud probing is independent of the displayed timeout.
  expect({"9600"});
  feed(modem, "AT\rAT+IPR=0\r");
  expect({"\r\nOK\r\n", "\r\nOK\r\n", "115200"});

  char station[64];
  kesselStation(sms, station, sizeof(station));
  assert(std::string(station) == "Musterstation");
  const char *cursor = sms;
  KesselEvent field{};
  assert(nextKesselEvent(cursor, field));
  assert(std::string(field.id) == "000");
  assert(std::string(field.text, field.length) == "Klappe Handbetrieb");
  assert(nextKesselEvent(cursor, field));
  assert(std::string(field.id) == "004");
  assert(!nextKesselEvent(cursor, field));
  cursor = "E:07E:999(beschädigt E:072(Motorfehler)E:0";
  assert(nextKesselEvent(cursor, field));
  assert(std::string(field.id) == "072");
  assert(kesselIsAlarm(field.id));
  assert(!nextKesselEvent(cursor, field));

  assert(!kesselHasAlarm(sms));
  assert(!kesselHasAlarm("von: Wokwi E:999(Unbekannt)"));
  assert(!kesselHasAlarm("von: Wokwi Testnachricht"));
  assert(kesselHasAlarm("von: Wokwi E:004(Ak. Alarm quittiert)E:072(Motorfehler)"));

  KesselRecentAlarms history;
  history.add("von: Station A E:019(Netzausfall)E:072(Motorfehler)", 1);
  history.add("von: Station A E:004(Ton quittiert)E:005(Fehler quittiert)", 2);
  history.add("von: Station B E:042(Netzspannung wieder da)", 3);
  history.add("E:042(Netzspannung wieder da)", 4);
  assert(history.count == 2);
  assert(history.entries[0].state == KesselAlarmState::AwaitingClear);
  assert(history.entries[1].state == KesselAlarmState::Unknown);

  history.add("von: Station A E:042(Netzspannung wieder da)E:074(Rueckstau)", 5);
  assert(history.entries[0].state == KesselAlarmState::Cleared);
  assert(history.entries[0].clearedSequence == 5);
  assert(history.entries[2].state == KesselAlarmState::AwaitingClear);
  history.add("von: Station A E:042(Netzspannung wieder da)E:083(Rueckstau beendet)E:074(Rueckstau)E:019(Netzausfall)", 6);
  assert(history.entries[2].state == KesselAlarmState::Cleared);
  assert(history.entries[2].clearedSequence == 6);
  assert(history.entries[0].clearedSequence == 5);
  assert(history.entries[3].state == KesselAlarmState::AwaitingClear);
  assert(history.entries[4].state == KesselAlarmState::AwaitingClear);
  assert(history.entries[4].clearedSequence == 0);
  history.add("von: Station A E:133(Modemfehler)", 7);
  assert(history.count == KesselRecentAlarms::limit);
  assert(std::string(history.entries[0].event.id) == "072");
  assert(history.entries[4].state == KesselAlarmState::Unknown);
  assert(history.total == 6);

  // Local acknowledgements are per event, even with repeated codes in a single SMS.
  const char mixed[] = "von: A E:004(Ton)E:019(A)E:019(B)E:072(C)E:042(Netz)";
  assert(!kesselAlarmBit(mixed, 0));
  assert(!kesselAlarmBit(mixed, 4));
  assert(!kesselAlarmBit(mixed, 255));
  const uint64_t acknowledged = kesselAlarmBit(mixed, 2);
  assert(acknowledged == 4);
  KesselRecentAlarms open, seen;
  open.add(mixed, 8, acknowledged);
  seen.add(mixed, 8, acknowledged, true);
  assert(open.total == 2 && seen.total == 1);
  assert(open.entries[0].eventIndex == 1 && seen.entries[0].eventIndex == 2);
  assert(open.entries[0].state == KesselAlarmState::Cleared);
  assert(seen.entries[0].state == KesselAlarmState::Cleared);
  assert(open.entries[1].eventIndex == 3 && open.entries[1].state == KesselAlarmState::Unknown);
  for (uint32_t i = 9; i < 16; ++i) {
    open.add("von: A E:072(Neu)", i);
    seen.add("von: A E:072(Neu)", i, 0, true);
  }
  assert(open.total == 9 && open.count == 5 && open.entries[0].sequence == 11);
  assert(seen.total == 1 && seen.entries[0].sequence == 8);
  std::string packed;
  for (size_t i = 0; i < 45; ++i) packed += "E:072()";
  assert(kesselAlarmBit(packed.c_str(), 44) == (uint64_t{1} << 44));
}
