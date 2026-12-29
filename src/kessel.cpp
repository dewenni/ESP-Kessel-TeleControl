#include <Arduino.h>
#include <config.h>
#include <driver/uart.h>
#include <esp_timer.h>
#include <kessel.h>
#include <kesselStorage.h>

namespace {
constexpr char tag[] = "KESSEL";
constexpr uart_port_t port = UART_NUM_1;
constexpr time_t clockMinimum = 1704067200; // 2024-01-01 UTC
KesselStorage storage;
bool uartActive = false;
QueueHandle_t uartEvents;
KesselOperatingData operatingData;
uint32_t ackRevision = 0;
uint32_t rxBytes = 0, txBytes = 0;

bool storeSms(const char *text) {
  const time_t now = time(nullptr);
  const uint32_t timestamp = now >= clockMinimum && static_cast<uint64_t>(now) <= UINT32_MAX ? now : 0;
  uint8_t pending = config.mqtt.enable ? KESSEL_MQTT : 0;
  if (config.pushover.enable && (config.pushover.filter != 0 || kesselHasAlarm(text))) pending |= KESSEL_PUSHOVER;
  if (!storage.store(text, timestamp, pending)) {
    ESP_LOGE(tag, "SMS storage failed: %s", storage.blocked() && !storage.writeError() ? "no replaceable SMS slots" : "LittleFS");
    return false;
  }
  operatingData.add(text, storage.latest(), timestamp, esp_timer_get_time() / 1000000);
  return true;
}

void traceModem(uint32_t baud, const char *input, size_t length, const char *result) {
  ESP_LOGD(tag, "%lu RX %s (%u B) | %s", static_cast<unsigned long>(baud), input, static_cast<unsigned>(length), result);
}

bool reply(const char *text) {
  const size_t length = strlen(text);
  const int written = uart_write_bytes(port, text, length);
  if (written > 0) txBytes += written;
  if (written == static_cast<int>(length)) return true;
  ESP_LOGD(tag, "UART TX failed (%d/%u B)", written, static_cast<unsigned>(length));
  return false;
}

bool changeBaud(uint32_t baud) {
  esp_err_t err = uart_wait_tx_done(port, pdMS_TO_TICKS(40));
  if (err == ESP_OK) err = uart_set_baudrate(port, baud);
  if (err != ESP_OK) ESP_LOGD(tag, "UART switch to %lu failed: %s", static_cast<unsigned long>(baud), esp_err_to_name(err));
  return err == ESP_OK;
}

KesselModem modem(reply, changeBaud, storeSms);
}

void kesselSetup() {
  if (storage.begin()) {
    // Restore the last report in sequence with any retained power transitions.
    for (auto *r = storage.after(0); r; r = storage.after(r->sequence)) {
      operatingData.add(r->text.get(), r->sequence, r->receivedAt);
    }
    ESP_LOGI(tag, "LittleFS: %u stored SMS", unsigned(storage.size()));
  } else {
    ESP_LOGE(tag, "Cannot load KESSEL messages from LittleFS or migrate NVS");
  }

  if (config.kessel.rx < 0 || config.kessel.tx < 0) {
    ESP_LOGD(tag, "UART disabled (RX=%d TX=%d)", config.kessel.rx, config.kessel.tx);
    return;
  }
  uart_config_t cfg{};
  cfg.baud_rate = 9600;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_DEFAULT;

  if (uart_param_config(port, &cfg) != ESP_OK ||
      uart_set_pin(port, config.kessel.tx, config.kessel.rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK ||
      uart_driver_install(port, 1024, 0, 12, &uartEvents, 0) != ESP_OK) {
    ESP_LOGE(tag, "Cannot start KESSEL UART");
    return;
  }
  uartActive = true;
  modem.begin(millis(), traceModem);
  ESP_LOGD(tag, "UART1 RX=%d TX=%d at %d baud", config.kessel.rx, config.kessel.tx, cfg.baud_rate);
}

void kesselCyclic() {
  if (!uartActive) return;
  uart_event_t event;
  while (xQueueReceive(uartEvents, &event, 0) == pdTRUE) {
    const char *reason;
    switch (event.type) {
    case UART_FIFO_OVF: reason = "FIFO overflow"; break;
    case UART_BUFFER_FULL: reason = "buffer full"; break;
    case UART_FRAME_ERR: reason = "framing error"; break;
    case UART_PARITY_ERR: reason = "parity error"; break;
    default: continue;
    }
    uart_flush_input(port);
    modem.discardFrame();
    ESP_LOGD(tag, "%lu RX %s, input flushed (#%lu)", static_cast<unsigned long>(modem.baudrate()), reason,
             static_cast<unsigned long>(modem.errors()));
  }

  uint8_t bytes[128];
  const int count = uart_read_bytes(port, bytes, sizeof(bytes), 0);
  static bool probing = false;
  if (count > 0) {
    rxBytes += count;
    probing = false;
  }
  for (int i = 0; i < count; ++i) modem.receive(bytes[i], millis());
  const uint32_t previousBaud = modem.baudrate();
  const uint32_t now = millis();
  modem.cyclic(now);
  if (modem.trafficTimedOut(now)) operatingData.stopEstimate();
  if (!probing && previousBaud != modem.baudrate()) {
    probing = true;
    ESP_LOGD(tag, "Idle probe: alternating %lu / %lu baud", static_cast<unsigned long>(previousBaud),
             static_cast<unsigned long>(modem.baudrate()));
  }
}

const KesselModem &kesselModem() { return modem; }
const KesselOperatingData &kesselOperatingData() { return operatingData; }
bool kesselUartActive() { return uartActive; }
bool kesselStorageAvailable() { return storage.available(); }
bool kesselStorageFull() { return storage.blocked(); }
bool kesselStorageWriteError() { return storage.writeError(); }
uint32_t kesselRxBytes() { return rxBytes; }
uint32_t kesselTxBytes() { return txBytes; }
uint32_t kesselLostDeliveries() { return storage.lost(); }
uint32_t kesselLatestSequence() { return storage.latest(); }
uint32_t kesselAckRevision() { return ackRevision; }
size_t kesselHistorySize() { return storage.size(); }
const KesselRecord *kesselHistoryAt(size_t index) { return storage.at(index); }
const KesselRecord *kesselRecord(uint32_t sequence) { return storage.find(sequence); }
const KesselRecord *kesselNextRecord(uint32_t sequence) { return storage.after(sequence); }
const KesselRecord *kesselNextPending(KesselDelivery destination) { return storage.nextPending(destination); }

bool kesselMarkDelivered(uint32_t sequence, KesselDelivery destination) {
  return storage.delivered(sequence, destination);
}

bool kesselAcknowledge(uint32_t sequence, uint8_t eventIndex) {
  if (!storage.acknowledge(sequence, eventIndex)) return false;
  ++ackRevision;
  return true;
}

bool kesselClearHistory(uint32_t expectedLastEvent) {
  if (modem.ackState() == ComfortAck::Queued || !storage.clear(expectedLastEvent)) return false;
  modem.resetAck();
  ++ackRevision;
  return true;
}

bool kesselRequestComfortAck(uint32_t sequence) {
  return uartActive && storage.available() && sequence && sequence == storage.latest() && modem.requestAck(millis());
}
