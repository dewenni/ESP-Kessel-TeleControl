# v0.1.0

Initial release of ESP-Kessel-TeleControl.

- [FEATURE] Emulate a TeleControl modem on the KESSEL Comfort RS232 port. Detect 9600 and 115200 baud and report a modem timeout after three minutes without AT traffic.
- [FEATURE] Parse multiple events per SMS, preserve their shared SMS ID and collapse duplicate code and text pairs within each message.
- [FEATURE] Store up to 100 SMS messages in LittleFS. Import existing NVS messages, protect unacknowledged alarms and retain the latest operating report separately.
- [FEATURE] Show operating counters, estimated mains runtime, modem status and alarm history on the dashboard. Match backwater and power outage alarms with their clearance messages.
- [FEATURE] Support local acknowledgements per event and station-wide acknowledgements by reply SMS. Distinguish buzzer acknowledgement (`201`) from fault acknowledgement (`202`).
- [FEATURE] Filter events, export the visible history as CSV and clear stored messages after confirmation while preserving operating data and settings.
- [FEATURE] Publish SMS data over MQTT, provide Home Assistant discovery and send Pushover notifications with selectable message filters.
- [FEATURE] Provide a German and English WebUI over Wi-Fi or W5500 Ethernet with configurable GPIOs, system diagnostics, a live log and searchable KESSEL message codes.
- [FEATURE] Support configuration import, export and on-device backups, local and GitHub OTA updates, and crash diagnostics.
- [BUILD] Generate USB flash images, OTA images and matching debug archives for ESP32, ESP32-S3 and ESP32-C3 SuperMini.
- [DOCS] Add bilingual setup and wiring guides, a [WebUI demo](https://dewenni.github.io/ESP-Kessel-TeleControl/) and a [Wokwi simulation](simulation/README.md).
