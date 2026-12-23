#include <kesselProtocol.h>

#include <cassert>
#include <string>
#include <vector>

namespace {
std::vector<std::string> transcript;
bool storageOK = true;
uint32_t tick = 0;

bool writeReply(const char *text) {
  transcript.emplace_back(text);
  return true;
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
  for (const unsigned char byte : bytes) modem.receive(byte, ++tick);
}

void expect(std::initializer_list<std::string> expected) {
  assert(transcript == std::vector<std::string>(expected));
  transcript.clear();
}
}

int main() {
  KesselModem modem(writeReply, changeBaud, storeSms);
  modem.begin(tick);
  feed(modem, "AT\rATE0\rAT+IPR=0\r");
  expect({"\r\nOK\r\n", "\r\nOK\r\n", "\r\nOK\r\n", "115200"});
  assert(modem.baudrate() == 115200);
  feed(modem, "ATE0\rAT+CPIN?\rAT+CMGF=1\rAT+CMGL=0\r");
  expect({"\r\nOK\r\n", "\r\n+CPIN: READY\r\nOK\r\n", "\r\nOK\r\n", "\r\nOK\r\n"});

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

  tick += 15000;
  modem.cyclic(tick);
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
}
