// Isolated Comfort bench only. No WiFi, storage, forwarding or alarm acknowledgement.
#include <Arduino.h>
#include <driver/uart.h>
#include <cstring>

namespace {
constexpr uart_port_t port = UART_NUM_1;
constexpr int tx = 6, rx = 7;
constexpr uint32_t normal = 115200;
constexpr char ready[] = "\r\n+CPIN: READY\r\nOK\r\n";
constexpr char ok[] = "\r\nOK\r\n";

struct Trial {
  uint32_t baud, delayMs, gapUs;
};
#if defined(SILENCE_CONTROL)
// Baseline, one deliberately unanswered query, then the same baseline again.
constexpr Trial trials[] = {{normal, 40, 0}, {normal, 0, 0}, {normal, 40, 0}};
#else
constexpr Trial trials[] = {
    {normal, 40, 0},
    {normal, 40, 100}, {normal, 40, 250}, {normal, 40, 500}, {normal, 40, 1000},
    {normal, 0, 0}, {normal, 10, 0}, {normal, 20, 0}, {normal, 80, 0},
    {113000, 40, 0}, {114000, 40, 0}, {116000, 40, 0}, {117000, 40, 0},
    {normal, 40, 0}
};
#endif
constexpr int count = sizeof(trials) / sizeof(trials[0]);
int nextTrial = 0, active = -1, repeat = -1;
uint32_t started, sent, previousByte;
bool waiting, finished;
char line[96];
size_t used;
bool discard;

bool sendBytes(const char *text, uint32_t gap = 0) {
  while (*text) {
    const size_t n = gap ? 1 : strlen(text);
    if (uart_write_bytes(port, text, n) != int(n) || uart_wait_tx_done(port, pdMS_TO_TICKS(40)) != ESP_OK)
      return false;
    text += n;
    if (gap && *text) delayMicroseconds(gap);
  }
  return true;
}

void finish(const char *outcome, bool progress = false) {
  if (!waiting) return;
  waiting = false;
  Serial.printf("SWEEP RESULT id=%d next=%s after_us=%lu\n", active, outcome,
                (unsigned long)(micros() - sent));
  // Repeat a positive observation once before moving on. The last trial is a control.
#if defined(SILENCE_CONTROL)
  (void)progress;
#else
  if (repeat >= 0) repeat = -1;
  else if (progress && active != 0 && active != count - 1) repeat = active;
#endif
  if (nextTrial == count && repeat < 0) {
    finished = true;
    Serial.println("SWEEP DONE");
  }
}

void probe() {
  if (finished) {
    delay(40);
    sendBytes(ready);
    return;
  }
  active = repeat >= 0 ? repeat : nextTrial++;
#if defined(SILENCE_CONTROL)
  if (active == 1) {
    sent = micros();
    waiting = true;
    Serial.println("SWEEP SILENT id=1 CPIN reply omitted");
    return;
  }
#endif
  const Trial t = trials[active];
  started = micros();
  if (t.delayMs) delay(t.delayMs);
  // Only the CPIN reply changes. Return to nominal baud before the next command.
  const bool changed = t.baud != normal;
  bool good = !changed || uart_set_baudrate(port, t.baud) == ESP_OK;
  uint32_t actual = 0;
  good = good && uart_get_baudrate(port, &actual) == ESP_OK;
  const uint32_t begin = micros();
  good = good && sendBytes(ready, t.gapUs);
  sent = micros();
  if (changed) ESP_ERROR_CHECK(uart_set_baudrate(port, normal));
  waiting = true;
  Serial.printf("SWEEP CPIN id=%d repeat=%u baud=%lu actual=%lu delay_ms=%lu gap_us=%lu start_us=%lu tx_us=%lu ok=%u\n",
                active, unsigned(repeat >= 0), (unsigned long)t.baud, (unsigned long)actual,
                (unsigned long)t.delayMs, (unsigned long)t.gapUs, (unsigned long)(begin - started),
                (unsigned long)(sent - begin), unsigned(good));
  if (!good) finish("TX_ERROR");
}

void command() {
  if (!strcmp(line, "AT+CPIN?")) {
    finish("CPIN_RETRY");
    probe();
    return;
  }
  const char *name = "OTHER";
  const char *response = "\r\nERROR\r\n";
  bool immediate = false, progress = false;
  if (!strcmp(line, "ATE0") || !strcmp(line, "AT") || !strcmp(line, "AT+IPR=0")) {
    name = line;
    immediate = strcmp(line, "AT") != 0;
    response = ok;
  } else if (!strcmp(line, "AT^SPIC")) {
    name = "SPIC";
    response = "\r\n^SPIC: 3\r\n\r\nOK\r\n";
  } else if (!strcmp(line, "AT+CMGF=1") || !strcmp(line, "AT+CMGF=0")) {
    name = "CMGF";
    response = ok;
    progress = true;
  } else if (!strncmp(line, "AT+CMGL", 7)) {
    name = "CMGL";
    response = ok;  // Empty inbox.
    progress = true;
  } else if (!strncmp(line, "AT+CMGS=", 8)) {
    // No persistent SMS store in this test. Never report a delivery or send a prompt.
    name = "CMGS";
    response = "\r\n+CMS ERROR: 500\r\n";
    progress = true;
  }
  finish(name, progress);
  if (!immediate) delay(40);
  const bool good = sendBytes(response);
  Serial.printf("SWEEP RX %s reply_ok=%u\n", name, unsigned(good));
}
}

void setup() {
  Serial.begin(115200);
  uart_config_t cfg{};
  cfg.baud_rate = normal;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_DEFAULT;
  ESP_ERROR_CHECK(uart_param_config(port, &cfg));
  ESP_ERROR_CHECK(uart_set_pin(port, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
  ESP_ERROR_CHECK(uart_driver_install(port, 1024, 0, 0, nullptr, 0));
  Serial.printf("SWEEP START trials=%d TX=6 RX=7 115200 8N1\n", count);
}

void loop() {
  if (waiting && micros() - sent > 2000000u) finish("TIMEOUT");
  if ((used || discard) && millis() - previousByte > 500) {
    used = 0;
    discard = false;
    Serial.println("SWEEP PARTIAL");
  }
  uint8_t c;
  if (uart_read_bytes(port, &c, 1, pdMS_TO_TICKS(1)) != 1) return;
  previousByte = millis();
  if (c == '\r') {
    line[used] = 0;
    if (discard) Serial.println("SWEEP INVALID");
    else if (used) command();
    used = 0;
    discard = false;
  } else if (c != '\n') {
    if (c < 32 || c > 126 || used >= sizeof(line)-1) discard = true;
    else if (!discard) line[used++] = char(c);
  }
}
