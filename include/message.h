#pragma once
#include <Arduino.h>

/* D E C L A R A T I O N S ****************************************************/
enum e_logTyp {
  SYSLOG,
  KESSELLOG,
};

#define MAX_LOG_LINES 150 // max log lines
#define MAX_LOG_ENTRY 100 // max length of one entry

struct s_logdata {
  int lastLine;
  uint16_t count;
  uint32_t revision;
  char buffer[MAX_LOG_LINES][MAX_LOG_ENTRY];
};


/* P R O T O T Y P E S ********************************************************/
void messageSetup();
void messageCyclic();
void addLogBuffer(e_logTyp typ, const char *message);
void clearLogBuffer(e_logTyp typ);
s_logdata *getLogBuffer(e_logTyp typ);
// Small, chronological copies; never send WebSocket data from the log callback.
constexpr uint8_t LOG_BATCH_LINES = 8;
struct LogBatch {
  char entries[LOG_BATCH_LINES][MAX_LOG_ENTRY];
  uint32_t cursor;
  uint8_t count;
  bool reset;
  bool more;
};
uint32_t logRevision(e_logTyp typ);
void readLogBatch(e_logTyp typ, bool full, uint32_t cursor, LogBatch &batch);
void setLogLevel(uint8_t level);