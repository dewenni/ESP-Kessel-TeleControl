# v0.1.0

## Deutsch

Mit **ESP-Kessel-TeleControl** empfängst du Meldungen deiner KESSEL Comfort im eigenen Netzwerk. Der ESP32 emuliert das TeleControl-Modem über RS232. Für die Anzeige im Browser brauchst du weder eine SIM-Karte noch einen Mobilfunkvertrag.

- **Rückstau und Netzausfall im Blick.** Das [Dashboard](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/dashboard-de.png) zeigt die Anzahl unquittierter Alarme. Meldet die Comfort das Ende eines Rückstaus oder die Rückkehr der Netzspannung, erscheint die Entwarnung beim zugehörigen Alarm.
- **Alarme quittieren.** Mit **Lokal bestätigen** quittierst du einen einzelnen Eintrag auf dem ESP32. **An der Comfort quittieren** stellt eine Antwort-SMS für die gesamte Station bereit. Die Rückmeldung `201` bestätigt das Stummschalten des Alarmtons. Der Fehler kann weiterhin anstehen.
- **Betriebswerte.** Das Dashboard zeigt Netzbetrieb, Netzausfall, Rückstaudauer, Rückstauereignisse und Klappenzyklen aus dem letzten Betriebsbericht. Beim Netzbetrieb siehst du den gemeldeten Wert und die aktuelle Schätzung getrennt.
- **Meldungen und CSV-Export.** Der ESP32 speichert bis zu 100 SMS. Die [Meldungsliste](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/messages-de.png) zeigt jedes Ereignis in einer eigenen Zeile. Ereignisse derselben SMS teilen sich eine SMS-ID. Du kannst die gefilterte Liste als CSV herunterladen oder den gesamten Verlauf nach Bestätigung löschen.
- **Benachrichtigungen und Hausautomation.** Pushover schickt dir Alarme oder alle Meldungen aufs Smartphone. MQTT liefert die Ereignisse als JSON. Home Assistant erkennt das Gerät über MQTT Discovery.
- **WebUI auf Deutsch und Englisch.** Über WLAN oder W5500-Ethernet erreichst du das Systemlog, die durchsuchbare Tabelle der Meldungscodes und die Einstellungen. Unter **Tools** sicherst du die Konfiguration und installierst Firmware aus einer lokalen Datei oder direkt von GitHub.

### Installation und Updates

Wähle die Datei für **ESP32**, **ESP32-S3** oder **ESP32-C3 SuperMini**. Für die Erstinstallation per USB verwendest du `*_flash_*.bin` ab Adresse `0x0`. Für ein Update über die WebUI verwendest du `*_ota_*.bin`. Das passende `*_debug_*.zip` enthält die Symbole für die Absturzdiagnose.

[Inbetriebnahme](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/README_DE.md#inbetriebnahme) · [Verdrahtung](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/hardware_DE.md) · [Updates und Sicherung](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/README_DE.md#updates-und-sicherung)

## English

**ESP-Kessel-TeleControl** brings messages from your KESSEL Comfort controller to your local network. The ESP32 emulates the TeleControl modem over RS232. You can read messages in your browser without a SIM card or mobile plan.

- **Backwater and power outages.** The [dashboard](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/dashboard-en.png) shows how many alarms still need acknowledgement. When the controller reports that backwater has subsided or power has returned, the dashboard shows the clearance alongside the original alarm.
- **Alarm acknowledgements.** **Confirm locally** acknowledges a single event on the ESP32. **Acknowledge on Comfort** prepares a reply SMS for the entire station. Code `201` confirms that the buzzer was silenced. The fault may still be present.
- **Operating data.** The dashboard shows time on mains power, outage duration, backwater duration, backwater events and flap cycles from the latest report. The estimated time on mains power appears alongside the reported value.
- **Message history and CSV export.** The ESP32 stores up to 100 SMS messages. The [message list](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/messages-en.png) shows one row per event. Events from the same SMS share an ID. Download the filtered list as CSV or clear the entire history after confirmation.
- **Notifications and home automation.** Pushover sends alarms or all messages to your phone. MQTT delivers events as JSON. Home Assistant detects the device through MQTT discovery.
- **WebUI in English and German.** Access the system log, searchable message codes and settings over Wi-Fi or W5500 Ethernet. Use **Tools** to back up your configuration and install firmware from a local file or directly from GitHub.

### Installation and updates

Choose the file for **ESP32**, **ESP32-S3** or **ESP32-C3 SuperMini**. For the initial USB installation, flash `*_flash_*.bin` at offset `0x0`. For updates through the WebUI, select `*_ota_*.bin`. The matching `*_debug_*.zip` contains symbols for decoding crash reports.

[Getting started](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/README.md#getting-started) · [Wiring](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/Doc/hardware.md) · [Updates and backups](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.1.0/README.md#updates-and-backups)
