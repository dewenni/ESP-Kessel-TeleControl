#include <Arduino.h>

namespace {
constexpr int comfortRx = 4;
constexpr int comfortTx = 5;
constexpr uint32_t handshakeTimeout = 1000;
constexpr uint32_t messageTimeout = 3000;
constexpr char ok[] = "\r\nOK\r\n";

bool expect(const char *reply, uint32_t timeout) {
  const uint32_t start = millis();
  while (*reply && millis() - start < timeout) {
    const int byte = Serial1.read();
    if (byte < 0) {
      delay(1);
    } else if (byte == *reply) {
      ++reply;
    } else {
      return false;
    }
  }
  return !*reply;
}

bool command(const char *request, const char *reply = ok) {
  Serial1.print(request);
  return expect(reply, handshakeTimeout);
}

bool startSession() {
  Serial1.updateBaudRate(9600);
  while (Serial1.available()) Serial1.read();
  if (!command("AT\r") || !command("ATE0\r") || !command("AT+IPR=0\r")) return false;

  // The receiving firmware must finish sending OK at 9600 before both ends switch.
  Serial1.updateBaudRate(115200);
  return command("ATE0\r") &&
         command("AT+CPIN?\r", "\r\n+CPIN: READY\r\nOK\r\n") &&
         command("AT^SPIC\r", "\r\n^SPIC: 3\r\n\r\nOK\r\n") &&
         command("AT+CMGF=1\r") &&
         command("AT+CMGL=0\r");
}

bool sendSms(const char *text) {
  if (!command("AT+CMGS=\"0\"\r", "\r\n> ")) return false;
  Serial1.print(text);
  Serial1.write(0x1a);
  return expect("\r\n+CMGS: 1\r\n\r\nOK\r\n", messageTimeout);
}

bool pollReply() {
  Serial1.print("AT+CMGL=\"REC UNREAD\"\r");
  if (!expect("\r\n", handshakeTimeout)) return false;
  const String header = Serial1.readStringUntil('\n');
  if (header == "OK\r") return true;
  if (!header.startsWith("+CMGL: 1,\"REC UNREAD\",\"0\",,") ||
      !expect("1\r\n\r\nOK\r\n", handshakeTimeout) || !command("AT+CMGD=1\r")) return false;
  Serial0.println("Comfort: received reply SMS");
  delay(1500);
  if (!sendSms("von: Wokwi E:201(Ak. Alarm per SMS quittiert)")) return false;
  delay(2500);
  if (!sendSms("von: Wokwi E:202(Fehler per SMS quittiert)")) return false;
  Serial0.println("Comfort: simulated SMS acknowledgement 201 + 202");
  return true;
}
}

void setup() {
  Serial0.begin(115200);
  Serial1.begin(9600, SERIAL_8N1, comfortRx, comfortTx);
  delay(1500);
}

void loop() {
  if (!startSession()) {
    Serial0.println("Comfort: waiting for modem");
    delay(1000);
    return;
  }
  Serial0.println("Comfort: modem initialized at 115200 baud");

  static constexpr const char *messages[] = {
    "von: Wokwi E:074(Rückstau erkannt)",
    "von: Wokwi E:083(Rückstau beendet)",
    "von: Wokwi E:072(Motorfehler)",
    "von: Wokwi E:000(Klappe Handbetrieb)E:004(Ak. Alarm quittiert)",
    "von: Wokwi E:019(Netzausfall)",
  };
  for (const char *message : messages) {
    delay(2000);
    if (!sendSms(message)) {
      Serial0.println("Comfort: SMS acknowledgement missing");
      delay(1000);
      return;
    }
    Serial0.print("Comfort: SMS accepted: ");
    Serial0.println(message);
  }
  Serial0.printf("Comfort: all %u SMS accepted\n", static_cast<unsigned>(sizeof(messages) / sizeof(messages[0])));
  while (true) {
    delay(8000);
    if (!pollReply()) break;
    if (!command("AT+CPIN?\r", "\r\n+CPIN: READY\r\nOK\r\n")) break;
  }
}
