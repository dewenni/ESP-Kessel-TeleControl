#pragma once
#include <config.h>

#define MAX_LANG 2 // increase if you add more languages

#ifndef MYLOG_LEVEL
#define MYLOG_LEVEL = ESP_LOG_INFO
#endif

namespace LANG {
inline constexpr const char *CODE[] = {"de", "en"};
};

// ======================================================================================
// Common WebUI texts
// ======================================================================================
namespace WEB_TXT {
inline constexpr const char *AUTOMATIC[] = {"Automatik", "Automatic"};
inline constexpr const char *MANUAL[] = {"Handbetrieb", "Manual"};
inline constexpr const char *DAY[] = {"Tag", "Day"};
inline constexpr const char *NIGHT[] = {"Nacht", "Night"};
inline constexpr const char *SUMMER[] = {"Sommer", "Summer"};
inline constexpr const char *WINTER[] = {"Winter", "Winter"};
inline constexpr const char *ON[] = {"EIN", "ON"};
inline constexpr const char *OFF[] = {"AUS", "OFF"};
inline constexpr const char *OK[] = {"OK", "OK"};
inline constexpr const char *ERROR[] = {"FEHLER", "ERROR"};
inline constexpr const char *MAN_DAY[] = {"Handbetrieb: Tag", "Manual: Day"};
inline constexpr const char *MAN_NIGHT[] = {"Handbetrieb: Nacht", "Manual: Night"};
inline constexpr const char *ACTIVE[] = {"aktiv", "active"};
inline constexpr const char *INACTIVE[] = {"inaktiv", "inactive"};
inline constexpr const char *FULL_DUPLEX[] = {"Vollduplex", "Full-Duplex"};
inline constexpr const char *CONNECTED[] = {"verbunden", "connected"};
inline constexpr const char *CONNECTING[] = {"Verbinde...", "Connecting..."};
inline constexpr const char *NOT_CONNECTED[] = {"nicht verbunden", "not connected"};
}; // namespace WEB_TXT

