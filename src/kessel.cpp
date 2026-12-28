#include <Arduino.h>
#include <config.h>
#include <driver/uart.h>
#include <kessel.h>
#include <nvs.h>

namespace {
constexpr char tag[] = "KESSEL";
constexpr uart_port_t port = UART_NUM_1;
constexpr time_t clockMinimum = 1704067200; // 2024-01-01 UTC
nvs_handle_t storage;
bool storageOpen = false;
bool uartActive = false;
QueueHandle_t uartEvents;
KesselRecord records[KESSEL_RECORD_LIMIT]{};
uint32_t lastSequence = 0;
uint32_t ackRevision = 0;
uint32_t rxBytes = 0, txBytes = 0, lostDeliveries = 0;

size_t slot(uint32_t sequence) { return (sequence - 1) % KESSEL_RECORD_LIMIT; }

bool writeRecord(size_t index, const KesselRecord &record) {
  if (!storageOpen) return false;
  char key[12];
  snprintf(key, sizeof(key), "sms%02u", static_cast<unsigned>(index));
  esp_err_t result = nvs_set_blob(storage, key, &record, sizeof(record));
  if (result == ESP_OK) result = nvs_commit(storage);
  if (result == ESP_OK) return true;
  ESP_LOGE(tag, "SMS storage failed: %s", esp_err_to_name(result));
  return false;
}

bool storeSms(const char *text) {
  KesselRecord record{};
  record.sequence = lastSequence + 1;
  if (!record.sequence) return false;
  const time_t now = time(nullptr);
  if (now >= clockMinimum && static_cast<uint64_t>(now) <= UINT32_MAX) record.receivedAt = now;
  snprintf(record.text, sizeof(record.text), "%s", text);
  if (config.mqtt.enable) record.pending |= KESSEL_MQTT;

  if (config.pushover.enable && (config.pushover.filter != 0 || kesselHasAlarm(text))) {
    record.pending |= KESSEL_PUSHOVER;
  }

  const size_t index = slot(record.sequence);
  if (!writeRecord(index, record)) return false;
  if (records[index].pending) {
    ++lostDeliveries;
    ESP_LOGW(tag, "Undelivered SMS #%lu replaced in the event log", static_cast<unsigned long>(records[index].sequence));
  }
  records[index] = record;
  lastSequence = record.sequence;
  return true;
}

bool reply(const char *text) {
  const size_t length = strlen(text);
  const int written = uart_write_bytes(port, text, length);
  if (written > 0) txBytes += written;
  return written == static_cast<int>(length);
}

bool changeBaud(uint32_t baud) {
  return uart_wait_tx_done(port, pdMS_TO_TICKS(40)) == ESP_OK && uart_set_baudrate(port, baud) == ESP_OK;
}

KesselModem modem(reply, changeBaud, storeSms);
}

void kesselSetup() {
  storageOpen = nvs_open("kessel", NVS_READWRITE, &storage) == ESP_OK;
  if (storageOpen) {
    for (size_t i = 0; i < KESSEL_RECORD_LIMIT; ++i) {
      char key[12];
      snprintf(key, sizeof(key), "sms%02u", static_cast<unsigned>(i));
      KesselRecord record{};
      size_t length = sizeof(record);
      const esp_err_t result = nvs_get_blob(storage, key, &record, &length);
      if (result == ESP_ERR_NVS_NOT_FOUND) continue;
      // Original NVS records ended after text and three padding bytes.
      constexpr size_t originalSize = 332;
      static_assert(offsetof(KesselRecord, acknowledged) >= originalSize);
      if (result != ESP_OK || (length != sizeof(record) && length != originalSize) ||
          !record.sequence || slot(record.sequence) != i ||
          !memchr(record.text, 0, sizeof(record.text))) {
        ESP_LOGW(tag, "Unreadable SMS record in slot %u", static_cast<unsigned>(i));
        continue;
      }
      records[i] = record;
      if (record.sequence > lastSequence) lastSequence = record.sequence;
    }
  } else {
    ESP_LOGE(tag, "Cannot open persistent SMS storage");
  }

  if (config.kessel.rx < 0 || config.kessel.tx < 0) return;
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
  modem.begin(millis());
}

void kesselCyclic() {
  if (!uartActive) return;
  uart_event_t event;
  while (xQueueReceive(uartEvents, &event, 0) == pdTRUE) {
    if (event.type == UART_FIFO_OVF || event.type == UART_BUFFER_FULL) {
      uart_flush_input(port);
      modem.discardFrame();
    } else if (event.type == UART_FRAME_ERR || event.type == UART_PARITY_ERR) {
      uart_flush_input(port);
      modem.discardFrame();
    }
  }

  uint8_t bytes[128];
  const int count = uart_read_bytes(port, bytes, sizeof(bytes), 0);
  if (count > 0) rxBytes += count;
  for (int i = 0; i < count; ++i) modem.receive(bytes[i], millis());
  modem.cyclic(millis());
}

const KesselModem &kesselModem() { return modem; }
bool kesselUartActive() { return uartActive; }
bool kesselStorageAvailable() { return storageOpen; }
uint32_t kesselRxBytes() { return rxBytes; }
uint32_t kesselTxBytes() { return txBytes; }
uint32_t kesselLostDeliveries() { return lostDeliveries; }
uint32_t kesselLatestSequence() { return lastSequence; }
uint32_t kesselAckRevision() { return ackRevision; }

const KesselRecord *kesselRecord(uint32_t sequence) {
  if (!sequence) return nullptr;
  const auto &record = records[slot(sequence)];
  return record.sequence == sequence ? &record : nullptr;
}

const KesselRecord *kesselNextPending(KesselDelivery destination) {
  const KesselRecord *oldest = nullptr;
  for (const auto &record : records) {
    if (record.sequence && (record.pending & destination) && (!oldest || record.sequence < oldest->sequence)) {
      oldest = &record;
    }
  }
  return oldest;
}

bool kesselMarkDelivered(uint32_t sequence, KesselDelivery destination) {
  const auto *record = kesselRecord(sequence);
  if (!record || !(record->pending & destination)) return true;
  KesselRecord delivered = *record;
  delivered.pending &= ~destination;
  const size_t index = slot(sequence);
  if (!writeRecord(index, delivered)) return false;
  records[index] = delivered;
  return true;
}

bool kesselAcknowledge(uint32_t sequence, uint8_t eventIndex) {
  const auto *record = kesselRecord(sequence);
  if (!record) return false;
  const uint64_t bit = kesselAlarmBit(record->text, eventIndex);
  if (!bit) return false;
  if (record->acknowledged & bit) return true;
  KesselRecord updated = *record;
  updated.acknowledged |= bit;
  const size_t index = slot(sequence);
  if (!writeRecord(index, updated)) return false;
  records[index] = updated;
  ++ackRevision;
  return true;
}

bool kesselRequestComfortAck(uint32_t sequence) {
  return uartActive && storageOpen && sequence && sequence == lastSequence && modem.requestAck(millis());
}
