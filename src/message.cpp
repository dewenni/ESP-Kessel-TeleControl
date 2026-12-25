#include "esp_log.h"
#include <basics.h>
#include <WiFiMgn.h>
#include <message.h>
#include <ctype.h>

/* D E C L A R A T I O N S ****************************************************/

#define HEAP_CHECK_INTERVAL 10000 // check every x seconds
#define HEAP_LOW_PERCENTAGE 10    // min value for free heap in Percentage
#define HEAP_SAMPLE_COUNT 3       // sample count for heap leak

// Heap check variables
static uint32_t totalHeap = 0;
static uint32_t heapSamples[HEAP_SAMPLE_COUNT];
static int sampleIndex = 0;
static const char *TAG = "MSG";           // LOG TAG
esp_log_level_t logLevel = ESP_LOG_INFO;
static struct {
  int lastLine;
  uint16_t count;
  uint32_t revision;
  char buffer[MAX_LOG_LINES][MAX_LOG_ENTRY];
} sysLog;
static portMUX_TYPE logMux = portMUX_INITIALIZER_UNLOCKED;
static bool logRecording = true;
// IDF may deliver prefix, body and newline in separate calls. Keep concurrent
// tasks separate without allocations; excess unfinished lines are flushed.
struct PendingLogLine {
  TaskHandle_t task = nullptr;
  char text[MAX_LOG_ENTRY] = {};
  size_t length = 0;
  bool escape = false;
};
static PendingLogLine pendingLogLines[4];
static unsigned nextPendingLogLine = 0;
static muTimer checkHeapTimer = muTimer();
static muTimer mainTimer = muTimer();           // timer for cyclic info



/**
 * *******************************************************************
 * @brief   Function to initialize heap monitoring
 * @param   none
 * @return  none
 * *******************************************************************/
void initHeapMonitoring() {
  totalHeap = esp_get_free_heap_size(); // Get total available heap memory

  // Initialize the ring buffer with the current heap values
  for (int i = 0; i < HEAP_SAMPLE_COUNT; i++) {
    heapSamples[i] = totalHeap;
  }
}

/**
 * *******************************************************************
 * @brief   Function to calculate the moving average of the heap
 * @param   none
 * @return  none
 * *******************************************************************/
size_t getAverageHeap() {
  size_t sum = 0;
  for (int i = 0; i < HEAP_SAMPLE_COUNT; i++) {
    sum += heapSamples[i];
  }
  return sum / HEAP_SAMPLE_COUNT;
}

/**
 * *******************************************************************
 * @brief   Function to monitor the heap status
 * @param   none
 * @return  none
 * *******************************************************************/
void checkHeapStatus() {
  static int filledSamples = 0; // Tracks how many samples have been collected

  // Check if totalHeap has been initialized properly to avoid division by zero
  if (totalHeap == 0) {
    ESP_LOGW(TAG, "Error: totalHeap is 0, make sure initHeapMonitoring() was called.");
    return;
  }

  // Get the current free heap
  uint32_t currentHeap = esp_get_free_heap_size();

  // Add the current value to the ring buffer
  heapSamples[sampleIndex] = currentHeap;
  sampleIndex = (sampleIndex + 1) % HEAP_SAMPLE_COUNT;

  // Track the number of samples until the buffer is fully filled at least once
  if (filledSamples < HEAP_SAMPLE_COUNT) {
    filledSamples++;
    return; // Do not perform checks until we have enough samples
  }

  // Calculate the average of the last values
  size_t averageHeap = getAverageHeap();

  // Check if the free heap is below 10% of the total heap
  if ((averageHeap * 100 / totalHeap) < HEAP_LOW_PERCENTAGE) {
    ESP_LOGW(TAG, "Warning: Heap memory below %i %%!", HEAP_LOW_PERCENTAGE);
  }
}

/**
 * *******************************************************************
 * @brief   set Log Level for ESP_LOG messages
 * @param   level
 * @return  none
 * *******************************************************************/
void setLogLevel(uint8_t level) {

  if (level == 1) {
    logLevel = ESP_LOG_ERROR;
    ESP_LOGI(TAG, "LogLevel: ESP_LOG_ERROR");
  } else if (level == 2) {
    logLevel = ESP_LOG_WARN;
    ESP_LOGI(TAG, "LogLevel: ESP_LOG_WARN");
  } else if (level == 3) {
    logLevel = ESP_LOG_INFO;
    ESP_LOGI(TAG, "LogLevel: ESP_LOG_INFO");
  } else {
    logLevel = ESP_LOG_DEBUG;
    ESP_LOGI(TAG, "LogLevel: ESP_LOG_DEBUG");
  }
  esp_log_level_set("*", logLevel);
  esp_log_level_set("ARDUINO", ESP_LOG_WARN);
}

/**
 * *******************************************************************
 * @brief   custom callback function for ESP_LOG messages
 * @param   format, args
 * @return  vprintf(format, args)
 * *******************************************************************/
// Called with logMux held. Only remove the numeric IDF timestamp immediately
// after the severity, never parentheses in the tag or message body.
static void storeLogLine(const char *message, const char *timestamp) {
  while (isspace(static_cast<unsigned char>(*message))) ++message;
  if (!*message) return;
  char cleaned[MAX_LOG_ENTRY];
  const char *suffix = nullptr;
  if (strchr("EWIDV", message[0]) && message[1] == ' ' && message[2] == '(') {
    const char *end = message + 3;
    while (isdigit(static_cast<unsigned char>(*end))) ++end;
    if (end > message + 3 && *end == ')' && end[1] == ' ') suffix = end + 1;
  }
  if (suffix) {
    snprintf(cleaned, sizeof(cleaned), "%c %s", message[0], suffix);
    message = cleaned;
  }
  char entry[MAX_LOG_ENTRY] = {};
  const int prefixLength = snprintf(entry, sizeof(entry), "[%s]  ", timestamp);
  if (prefixLength < 0) return;
  size_t length = static_cast<size_t>(prefixLength);
  if (length >= sizeof(entry)) length = sizeof(entry) - 1;
  // Truncate the message deliberately at the existing entry limit.
  while (*message && length < sizeof(entry) - 1) entry[length++] = *message++;
  entry[length] = '\0';
  memcpy(sysLog.buffer[sysLog.lastLine], entry, sizeof(entry));
  sysLog.lastLine = (sysLog.lastLine + 1) % MAX_LOG_LINES;
  if (sysLog.count < MAX_LOG_LINES) ++sysLog.count;
  ++sysLog.revision;
}

static void captureLogFragment(const char *fragment, TaskHandle_t task, const char *timestamp) {
  portENTER_CRITICAL(&logMux);
  if (!logRecording) {
    portEXIT_CRITICAL(&logMux);
    return;
  }
  PendingLogLine *line = nullptr;
  for (auto &pending : pendingLogLines) {
    if (pending.task == task) { line = &pending; break; }
  }
  if (!line) {
    for (auto &pending : pendingLogLines) {
      if (!pending.task) { line = &pending; break; }
    }
  }
  if (!line) {
    line = &pendingLogLines[nextPendingLogLine++ % 4];
    storeLogLine(line->text, timestamp);
    *line = PendingLogLine{};
  }
  line->task = task;
  for (const char *p = fragment; *p; ++p) {
    if (*p == '\n') {
      storeLogLine(line->text, timestamp);
      line->length = 0;
      line->text[0] = '\0';
      line->escape = false;
    } else if (*p == '\033') {
      line->escape = true;
    } else if (line->escape) {
      if (*p == 'm') line->escape = false;
    } else if (*p != '\r' && line->length < sizeof(line->text) - 1) {
      line->text[line->length++] = *p;
      line->text[line->length] = '\0';
    }
    // Discard overflow until newline rather than creating spurious log rows.
  }
  if (line->length == 0 && !line->escape) line->task = nullptr;
  portEXIT_CRITICAL(&logMux);
}

int custom_vprintf(const char *format, va_list args) {
  // create a copy of va_list
  va_list args_copy;
  va_copy(args_copy, args);

  char raw_message[MAX_LOG_ENTRY];

  // copy message to raw_message
  const int length = vsnprintf(raw_message, sizeof(raw_message), format, args_copy);

  if (length >= 0) {
    const TaskHandle_t task = xTaskGetCurrentTaskHandle();
    const char *timestamp = EspStrUtil::getDateTimeString();
    captureLogFragment(raw_message, task, timestamp);
    // The terminating newline may have been truncated as well.
    if (length >= static_cast<int>(sizeof(raw_message))) captureLogFragment("\n", task, timestamp);
  }


  // release copy of va_list
  va_end(args_copy);

  return vprintf(format, args);
}


/**
 * *******************************************************************
 * @brief   clear Logbuffer
 * @param   none
 * @return  none
 * *******************************************************************/
void clearLogBuffer() {
  portENTER_CRITICAL(&logMux);
  for (auto &pending : pendingLogLines) pending = PendingLogLine{};
  sysLog.lastLine = 0;
  sysLog.count = 0;
  ++sysLog.revision;
  portEXIT_CRITICAL(&logMux);
}

void setLogRecording(bool enabled) {
  portENTER_CRITICAL(&logMux);
  logRecording = enabled;
  if (!enabled) {
    for (auto &pending : pendingLogLines) pending = PendingLogLine{};
  }
  portEXIT_CRITICAL(&logMux);
}

uint32_t logRevision() {
  portENTER_CRITICAL(&logMux);
  const uint32_t revision = sysLog.revision;
  portEXIT_CRITICAL(&logMux);
  return revision;
}

void readLogBatch(bool full, uint32_t cursor, LogBatch &batch) {
  portENTER_CRITICAL(&logMux);
  uint32_t remaining = sysLog.revision - cursor;
  batch.reset = full || remaining > sysLog.count;
  if (batch.reset) remaining = sysLog.count;
  batch.count = remaining < LOG_BATCH_LINES ? remaining : LOG_BATCH_LINES;
  int index = (sysLog.lastLine + MAX_LOG_LINES - remaining) % MAX_LOG_LINES;
  for (uint8_t i = 0; i < batch.count; ++i) {
    memcpy(batch.entries[i], sysLog.buffer[index], MAX_LOG_ENTRY);
    index = (index + 1) % MAX_LOG_LINES;
  }
  batch.cursor = sysLog.revision - remaining + batch.count;
  batch.more = remaining > batch.count;
  portEXIT_CRITICAL(&logMux);
}

/**
 * *******************************************************************
 * @brief   Setup for system logging
 * @param   none
 * @return  none
 * *******************************************************************/
void messageSetup() {

  setLogLevel(ESP_LOG_INFO);            // inital log level - will be changed after config setup
  esp_log_set_vprintf(&custom_vprintf); // set custom vprintf callback function

  // Enable serial port
  Serial.begin(115200);

  initHeapMonitoring();
}

void messageCyclic() {
  if (checkHeapTimer.cycleTrigger(10000)) checkHeapStatus();
  if (mainTimer.cycleTrigger(10000) && !setupMode && mqttIsConnected()) {
    sendWiFiInfo();
    sendETHInfo();
    sendSysInfo();
  }
}
