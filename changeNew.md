# v0.2.0

## Deutsch

Unter **Diagnose → Modemdiagnose** siehst du jetzt, ob die Comfort mit dem ESP32 kommuniziert. Zum Testen wählst du **Debug** und löst an der Comfort eine Testnachricht aus.

- **Modemdiagnose.** Die [neue Ansicht](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/modem-de.png) zeigt Modemstatus, Baudrate, empfangene und gesendete Bytes sowie serielle Fehler. Sie filtert die KESSEL-Zeilen aus dem Systemlog. Bei Debug siehst du neue AT-Befehle und die Antworten des ESP32.
- **Systemlog und Absturzberichte.** Das [Systemlog](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/logger-de.png) und die Modemdiagnose teilen sich ein Loglevel. Mit **Aus** pausierst du die Aufzeichnung. Vorhandene Einträge bleiben bei einem Stufenwechsel erhalten. Absturzberichte findest du im dritten Reiter. Gespeicherte SMS bleiben unter **Meldungen**.
- **Wartung.** Firmware-Updates, Sicherung, Wiederherstellung und der bestätigte ESP-Neustart stehen auf [einer Seite](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/tools-de.png). Nach Netzwerk- oder GPIO-Änderungen kannst du den ESP auch direkt in den Einstellungen neu starten.
- **Zuverlässigere Web-Updates.** Auch bei unverändertem Prozentwert erkennt der ESP den Schreibfortschritt. Bei einem Abbruch bleibt die erste Fehlermeldung erhalten. War der Watchdog vor dem Upload aktiv, schaltet der ESP ihn genau einmal wieder ein. So bleibt das Log frei von wiederholten Watchdog-Warnungen.

### Update von v0.1.0

Öffne in der bisherigen WebUI **Tools**. Wähle **Von GitHub** oder lade unter **Lokale Datei** die passende Datei `*_ota_v0.2.0.bin` für deinen Chip hoch. Bestätige anschließend den Neustart. Die Korrektur für Web-Updates greift ab dem Start von v0.2.0.

[Updates und Sicherung](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/README_DE.md#updates-und-sicherung) · [Erstinstallation per USB](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/README_DE.md#inbetriebnahme)

## English

Open **Diagnostics → Modem diagnostics** to check communication between the Comfort controller and the ESP32. Select **Debug** and trigger a test message on the controller.

- **Modem diagnostics.** The [new view](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/modem-en.png) shows modem status, baud rate, received and transmitted bytes, and serial errors. It filters the system log for KESSEL entries. Debug adds new AT commands and ESP32 replies.
- **System log and crash reports.** The [system log](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/logger-en.png) and modem diagnostics share a log level. Choose **Off** to pause recording. Changing the level preserves existing entries. Crash reports have their own tab. Stored SMS messages remain under **Messages**.
- **Maintenance.** Firmware updates, configuration backups, restores and a confirmed ESP restart are on [one page](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/Doc/tools-en.png). After changing network settings or pin assignments, you can also restart the ESP directly from Settings.
- **More reliable web updates.** The ESP tracks flash writes even when the displayed percentage stays the same. If an upload fails, the first error remains visible. If the watchdog was active before the upload, the ESP reactivates it once, keeping duplicate warnings out of the log.

### Updating from v0.1.0

Open **Tools** in the existing WebUI. Choose **From GitHub** or use **Local file** to upload the `*_ota_v0.2.0.bin` file for your chip. Confirm the restart. The web update fix takes effect once v0.2.0 is running.

[Updates and backups](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/README.md#updates-and-backups) · [Initial USB installation](https://github.com/dewenni/ESP-Kessel-TeleControl/blob/v0.2.0/README.md#getting-started)
