<div align="center">
<img src="Doc/ESP-Kessel-TeleControl-Logo.svg" width="100" height="100" alt="ESP-Kessel-TeleControl">

# ESP-Kessel-TeleControl

**KESSEL-Meldungen auf dem ESP32 empfangen und im Browser anzeigen**

[🇬🇧 English version](README.md) · [Inbetriebnahme](#inbetriebnahme) · [MQTT](#mqtt) · [Home Assistant](#home-assistant) · [Pushover](#pushover)

</div>

-----

<div align="center">

[![Current Release](https://img.shields.io/github/release/dewenni/ESP-Kessel-TeleControl.svg)](https://github.com/dewenni/ESP-Kessel-TeleControl/releases/latest)
![GitHub Release Date](https://img.shields.io/github/release-date/dewenni/ESP-Kessel-TeleControl)
![GitHub last commit](https://img.shields.io/github/last-commit/dewenni/ESP-Kessel-TeleControl)
![GitHub Downloads (all assets, all releases)](https://img.shields.io/github/downloads/dewenni/ESP-Kessel-TeleControl/total?label=downloads%20total&color=%23f0cc59)
![GitHub Downloads (all assets, latest release)](https://img.shields.io/github/downloads/dewenni/ESP-Kessel-TeleControl/latest/total?label=downloads%20latest%20Release&color=%23f0cc59)

![GitHub watchers](https://img.shields.io/github/watchers/dewenni/ESP-Kessel-TeleControl?style=social)
[![GitHub stars](https://img.shields.io/github/stars/dewenni/ESP-Kessel-TeleControl.svg?style=social&label=Star)](https://github.com/dewenni/ESP-Kessel-TeleControl/stargazers/)

</div>

<div align="center">

[![Dieses Projekt auf GitHub Sponsors unterstützen](Doc/github-sponsors.png)](https://github.com/sponsors/dewenni)

Ich entwickle und pflege dieses Projekt in meiner Freizeit. Wenn es dir gefällt, freue ich mich über deine Unterstützung auf [GitHub Sponsors](https://github.com/sponsors/dewenni). Jeder Beitrag hilft!

</div>

-----


Der ESP32 emuliert das TeleControl-Modem am **MODEM-Anschluss** eines KESSEL Comfort-Schaltgeräts. Die Comfort sendet ihre Meldungen wie gewohnt als SMS an das Modem. Der ESP32 speichert sie vor Ort und zeigt sie in der WebUI an. Dafür brauchst du weder eine SIM-Karte noch einen Mobilfunkvertrag oder eine Hausautomation.

Wenn du auch unterwegs informiert werden möchtest, kannst du Meldungen per **Pushover** aufs Smartphone schicken. Über **MQTT** kannst du sie in deiner Hausautomation weiterverarbeiten oder länger archivieren.

![Dashboard mit zwei unquittierten Alarmen und einem quittierten Rückstau mit Entwarnung](Doc/dashboard-de.png)

*Beispiel mit dem Filter „Alle“. Netzausfall und Motorfehler sind noch unquittiert. Für den Rückstau von gestern liegt eine Entwarnung vor.*

<details>
<summary>Mobile Ansicht mit denselben Beispieldaten</summary>

<img src="Doc/mobile-de.png" width="320" alt="Mobiles Dashboard mit Alarmverlauf und letzter SMS">

</details>

## Inhaltsverzeichnis

- [Kompatibilität](#kompatibilität)
- [Hardware und Anschluss](#hardware-und-anschluss)
- [Inbetriebnahme](#inbetriebnahme)
- [WebUI](#webui)
- [Alarme quittieren](#alarme-quittieren)
- [MQTT](#mqtt), [Home Assistant](#home-assistant) und [Pushover](#pushover)
- [Updates und Sicherung](#updates-und-sicherung)
- [Fehlersuche](#fehlersuche)

## Kompatibilität

KESSEL bietet das [TeleControl-Modem 28792](https://www.kessel.de/produkte/artikeldetails/28792) für Comfort-Schaltgeräte mit 230 V und 400 V an. Für die Emulation müssen der MODEM-Anschluss und die AT-Befehle des Schaltgeräts passen. Eine Modellauswahl in der Firmware ist nicht erforderlich.

| Schaltgerät | Stand |
| --- | --- |
| Staufix FKA Comfort, 230 V | AT-Dialog, SMS-Empfang und Tonquittierung (`201`) mit der Modemsoftware über USB-RS232 bestätigt. Fehlerquittierung (`202`) und Dauerbetrieb mit dem ESP32 sind noch offen. |
| Weitere Comfort-Geräte mit TeleControl | Je nach Modell und Firmware möglich, bisher nicht bestätigt. |
| Connect Pro mit LTE-Modul 72300 | Andere Schnittstelle, wird nicht unterstützt. |

> [!IMPORTANT]
> Die Anzeige beruht auf empfangenen Meldungen. Bei einer Störung prüfe die Anlage direkt an der Comfort. Ein leerer Alarmverlauf ist kein Nachweis für einen störungsfreien Betrieb.

## Hardware und Anschluss

- **ESP32** (4 MB Flash), **ESP32-S3** (8 MB) oder **ESP32-C3** (4 MB) mit USB-Versorgung
- **MAX3232-Modul** für 3,3 V und 115200 Baud, z. B. das abgebildete **HW-027**
- Drei Leitungen zur Comfort (**TxD, RxD, GND**) und vier zum ESP32 (**TX, RX, 3V3, GND**)
- WLAN oder optional ein **W5500** für Ethernet

<img src="Doc/max3232-hw-027.png" alt="HW-027 an KESSEL MODEM und ESP32, Ansicht von der Kondensatorseite" width="500">

**[Verdrahtungsanleitung, GPIO-Beispiele und Schaltplan](Doc/hardware_DE.md)**

Nur die abgebildete Kondensatorseite verwenden. Das linke Plus-Pad (**NC**) und die Klemme **RS** an der Comfort bleiben frei. RS232 niemals direkt an ESP32-GPIOs anschließen. Arbeiten im Schaltgerät nur durch eine Elektrofachkraft.

## Inbetriebnahme

### Firmware mit PlatformIO installieren

Öffne den Projektordner in VS Code mit PlatformIO. Wähle die zu deinem Board passende Umgebung aus der [platformio.ini](platformio.ini) und führe **einen** der Befehle im Projektordner aus.

| Boardprofil | Befehl für den Upload über USB |
| --- | --- |
| ESP32 · `upesy_wroom` | `pio run -e esp32 -t upload` |
| ESP32-S3 · `esp32-s3-devkitc-1` | `pio run -e esp32s3 -t upload` |
| ESP32-C3 SuperMini · `nologo_esp32c3_super_mini` | `pio run -e esp32c3 -t upload` |

Die WebUI ist in der Firmware enthalten. Du brauchst dafür keinen separaten Dateisystem-Upload. Mit `pio run -e esp32 -e esp32s3 -e esp32c3` baust du alle drei Profile ohne Upload. Die [Build-Dokumentation](.github/BUILDING.md) beschreibt die erzeugten Dateien und die Prüfungen auf GitHub.

### Erster Start

1. Verbinde dich mit dem WLAN **ESP-Kessel-TeleControl** und öffne [192.168.4.1](http://192.168.4.1/).
2. Melde dich im Setup-Modus mit `admin` und `kessel-setup!` an.
3. Richte unter **Einstellungen** dein WLAN ein oder aktiviere Ethernet. Beim W5500 trägst du die angeschlossenen SPI-Pins, IRQ und Reset ein. Du kannst Ethernet auch ohne WLAN-Zugangsdaten einrichten.
4. Wähle unter **Einstellungen → Gerät → GPIO-Zuweisung** die Pins für RX und TX entsprechend der Verdrahtung. Erst mit einem gültigen Pinpaar startet der Modemdialog.
5. Richte die Uhrzeit über NTP ein und aktiviere die WebUI-Anmeldung mit eigenen Zugangsdaten. Wer die WebUI bedienen kann, kann auch eine Quittierung an die Comfort senden.
6. Speichere die Einstellungen und starte den ESP32 neu. Öffne anschließend die im Router angezeigte IP-Adresse. Der voreingestellte Hostname lautet `ESP-Kessel-TeleControl`.

### Comfort einrichten

Öffne am Schaltgerät **Einstellungen → Kommunikation** mit dem Zugangscode `1000`. Vergib einen eindeutigen Stationsnamen und trage unter **Eigene Nummer** eine Rufnummer mit Landesvorwahl ein. Wähle **GSM-Modem**, hinterlege unter **SMS-Ziel 1** eine Zielnummer und aktiviere die gewünschten Meldungsarten.

Die Nummern gehören zum [Modemdialog der Comfort](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=2). Der ESP32 versendet keine Mobilfunk-SMS. Sobald die Comfort AT-Befehle sendet, zeigt das Dashboard **Modem aktiv**. Die Verbindung startet mit 9600 Baud und wechselt automatisch auf 115200 Baud.

## WebUI

[WebUI-Demo öffnen](https://dewenni.github.io/ESP-Kessel-TeleControl/). Mit den Beispieldaten kannst du Betriebswerte ansehen, Alarme filtern und Meldungen durchsuchen. Die Demo hat keine Verbindung zu einer Steuerung. Beim Neuladen werden deine Änderungen zurückgesetzt.

Die WebUI ist auf Deutsch und Englisch verfügbar. Die Sprache wählst du unter **Einstellungen → Allgemein**.

### Dashboard

Oben im Dashboard stehen der Modemstatus und die Betriebswerte. Unter **Alarme** ist zunächst **Unquittiert** ausgewählt. Über **Quittiert** und **Alle** kannst du die Ansicht wechseln.

Die Zähler berücksichtigen alle Alarme aus bis zu **100 gespeicherten SMS**. Eine SMS kann mehrere Ereignisse enthalten. Pro Status siehst du die fünf neuesten Alarme, gruppiert nach dem lokalen Datum des ESP32. Sobald du einen Alarm lokal bestätigst, rückt der nächste ältere nach.

Den **Anlagennamen** im Dashboard kannst du unter **Einstellungen → Gerät** ändern. Der Stationsname in den SMS bleibt erhalten. Der ESP32 verwendet ihn zur Zuordnung von Entwarnungen.

Die **Betriebswerte** zeigen die letzte vollständige Statistik der Station mit Empfangszeit und SMS-ID. Das Intervall für Status-SMS wählst du bei der FKA Comfort unter **Einstellungen → Kommunikation → [3.9.10](https://assets.kessel.de/man/orig/016-004_1382.pdf#page=13)**. Mit der Testnachricht kannst du die Werte auch manuell anfordern.

Beim **Netzbetrieb** erscheint nach sechs Minuten ein Schätzwert in Schritten von 0,1 h. Der ESP32 zählt ab Empfang der Statistik und pausiert zwischen Netzausfall (`019`) und Netzwiederkehr (`042`). Die Empfangszeiten können von den Ereigniszeiten abweichen. Eine neue Statistik ersetzt die Schätzung. Nach einem Neustart, einem Modem-Timeout oder bei fehlender Empfangszeit bleibt nur der gemeldete Stand sichtbar. Der ESP32 speichert die letzte vollständige Betriebsstatistik separat. Auch stündliche Berichte belegen damit keinen Platz im Meldungsverlauf.

### Meldungen, System und Logbuch

| Seite | Was du dort findest |
| --- | --- |
| **Meldungen** | Eine Zeile pro Ereignis mit Empfangszeit, SMS-ID, Station, Code und Text. **Nur Alarme** blendet einzelne Infomeldungen aus. |
| **System** | Netzwerkstatus, Baudrate, serielle Fehler, Meldungsspeicher und die Anzahl überschriebener SMS mit ausstehendem Versand seit dem Start. |
| **Logbuch** | Laufende Systemmeldungen im RAM. Beim Leeren bleiben die gespeicherten KESSEL-SMS erhalten. |
| **Hilfe** | Anschluss, Einstellungen und durchsuchbare Meldungstabelle. Suche zum Beispiel nach `72`, `072`, `E:072` oder `Motorfehler`. |

Alle Ereignisse einer SMS tragen dieselbe **SMS-ID** und Empfangszeit. Die Reihenfolge innerhalb der SMS bleibt erhalten. Bei identischem Code und Text erscheint nur der erste Eintrag. So steht `E:010(Logbuch gelesen)` auch bei doppelter Übermittlung innerhalb einer SMS nur einmal in der Liste. Nachrichten mit verschiedenen SMS-IDs bleiben getrennt, selbst wenn ihre Empfangszeit übereinstimmt.

Die Liste kennzeichnet unbekannte Codes und unvollständige SMS. Vollständige Betriebsberichte siehst du unter **Dashboard → Betriebswerte**. Deshalb kann es Lücken bei den SMS-IDs geben.

- **CSV herunterladen** exportiert die fünf Spalten der gefilterten Liste als UTF-8-Datei. Für ein vollständiges Archiv wählst du vorher **Alle Meldungen**.
- **Meldungen löschen** leert nach Bestätigung den gesamten lokalen Verlauf, einschließlich ausgeblendeter Einträge, unquittierter Alarme und ihrer noch ausstehenden Zustellungen. Betriebswerte und Einstellungen bleiben erhalten. Die Comfort erhält keine Quittierung. Trifft vor dem Löschen eine neue Meldung ein, musst du den aktualisierten Verlauf erneut bestätigen.

Der ESP32 speichert den Verlauf in LittleFS. Beim ersten Start nach dem Update übernimmt er die bisherigen SMS aus dem NVS und entfernt die alten SMS-Einträge erst nach erfolgreichem Speichern und Prüfen. Ältere Firmware kann den neuen Verlauf nicht lesen.

**AT-Diagnose** – Wähle im **Logbuch** die Stufe **Debug** und aktiviere die Aufzeichnung. Zeilen mit `KESSEL` erscheinen auch im seriellen Monitor bei 115200 Baud. `RX` kommt von der Comfort, `TX` ist die Antwort des ESP. Die vorangestellte Baudrate gilt für die Modemschnittstelle. `Idle probe` zeigt die automatische Baudratensuche an. Erst `SMS stored` bestätigt das Speichern einer Meldung. Die AT-Diagnose blendet Rufnummern, PINs und SMS-Inhalte aus. Stelle nach der Prüfung den vorherigen Log-Level wieder ein.

<details>
<summary>Welche Meldungen zählt die Firmware als Alarm?</summary>

Die Firmware wertet 77 der 127 unterschiedlichen [TeleControl-IDs](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3) als Störung oder Warnung. Diese [Filterregel](src/kesselProtocol.cpp) gilt für Dashboard, Meldungsfilter, Pushover und das Feld `alarm` in MQTT.

| Bereich | Alarm-IDs |
| --- | --- |
| Versorgung, Temperatur, Überwachung, Niveau und Logbuch | 019–022, 025, 027–028, 031, 039–041, 043 |
| Pumpen und Motoren | 051–067 |
| Rückstau und Klappe | 071–072, 074–075, 077 |
| Sensoren | 091–097 |
| SonicControl einschließlich Vorwarnungen | 113–120 |
| Kommunikation und LoRa | 131–133, 152 |
| Stellmotoren und Erweiterungen E1/E2 | 251–252, 301–322 |

Andere und unbekannte IDs bleiben als Informationen sichtbar. `000` bleibt im Original erhalten. Die Hilfe führt beide Bedeutungen von `351` aus der KESSEL-Tabelle auf.

</details>

## Alarme quittieren

| Aktion oder Meldung | Bedeutung |
| --- | --- |
| **Lokal bestätigen** | Markiert genau ein Ereignis für alle Browser als quittiert. Der ESP32 speichert die Bestätigung bis zum Überschreiben der SMS. An der Comfort und am Versand ändert sich nichts. |
| **An der Comfort quittieren** | Stellt nach einer Rückfrage eine virtuelle Antwort-SMS für die angezeigte Station bereit. Sie kann mehrere Fehler betreffen. Der lokale Zähler bleibt unverändert. |
| **Entwarnung** | Die Comfort hat für dieselbe Station das Ende eines Zustands gemeldet. Der ESP32 ordnet `042` einem Netzausfall (`019`) und `083` einem Rückstau (`074`) zu. |

Bei einem Rückstau meldet die Comfort `074`. Bestätigst du ihn lokal, erscheint er unter **Quittiert**. Erst wenn die Comfort `083` sendet, ergänzt das Dashboard die Entwarnung. Umgekehrt kann eine Entwarnung bereits vorliegen, während der Alarm noch auf deine lokale Bestätigung wartet.

### Rückmeldung der Comfort

Prüfe vor dem Absenden den Stationsnamen. Die [Quittierung per Antwort-SMS](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3) bezieht sich auf die Station. Einzelne Fehler lassen sich damit nicht auswählen.

1. **Quittierung angefordert** bedeutet, dass die Antwort auf die Abholung durch die Comfort wartet.
2. **Antwort-SMS übertragen** bestätigt die serielle Übertragung. Die Rückmeldung der Comfort steht noch aus.
3. **Ton quittiert (`201`)** bestätigt nur das Verstummen des Alarmtons. **Fehler quittiert (`202`)** bestätigt eine Fehlerquittierung. Die Ursache kann weiterhin bestehen.

Für die Abholung und die anschließende Rückmeldung gelten jeweils zwei Minuten. Geht nur `201` ein, bleibt dieser Status mit einem Hinweis auf die fehlende `202` sichtbar. Spätere Antworten findest du unter **Meldungen**. Der ESP32 wiederholt den Auftrag nicht automatisch.

Nach einem Neustart oder einer neuen Modemsitzung muss zuerst wieder eine Alarm-SMS mit Stationsname und gültigem Ziel eintreffen. Eine neue Alarm-SMS ersetzt den bisherigen Vorgang. Ein Stationswechsel vor der Abholung verwirft die ausstehende Antwort.

## MQTT

Aktiviere MQTT unter **Einstellungen → Integrationen** und trage Broker, Port und gegebenenfalls Zugangsdaten ein. Mit dem voreingestellten Basistopic empfängst du auf `esp-kessel-telecontrol/sms` für jede SMS eine JSON-Nachricht mit **QoS 1**.

```json
{
  "sequence": 4,
  "received_at": 1798271531,
  "text": "von: Keller E:072(Motorfehler)",
  "station": "Keller",
  "events": [
    { "index": 0, "event_id": "072", "event_text": "Motorfehler", "alarm": true }
  ]
}
```

`sequence` ist die lokale Nummer der SMS. `received_at` enthält Unix-Zeit in Sekunden (UTC) oder `null`, falls die Uhr beim Empfang noch nicht gestellt war. `text` enthält die unveränderte SMS. `events` enthält jede Kombination aus Code und Text einmal, mit aufgelösten deutschen GSM-Umlauten. `index` zählt die erkannten Ereignisse der Original-SMS ab null. Durch zusammengefasste Wiederholungen können Lücken entstehen. Verarbeite `event_id` als Zeichenkette, damit führende Nullen erhalten bleiben.

Bei unbekannten Codes steht `unknown` am Ereignis, bei unvollständigen Daten `incomplete` an der SMS. Eine vollständige Betriebsstatistik liefert im Objekt `statistics` die Werte `mains_hours`, `outage_hours`, `backwater_hours`, `backwater_count` und `flap_count`.

## Home Assistant

1. Verbinde die [MQTT-Integration von Home Assistant](https://www.home-assistant.io/integrations/mqtt/) und den ESP32 mit demselben Broker. Verwende für jeden ESP32 ein eigenes MQTT-Basistopic und einen eigenen Hostnamen.
2. Aktiviere unter **Einstellungen → Integrationen → Home Assistant** die automatische Erkennung. Übernimm das Discovery-Präfix aus Home Assistant (Standard `homeassistant`) und wähle einen Gerätenamen.
3. Öffne in Home Assistant **Einstellungen → Geräte & Dienste → MQTT**. Der ESP32 erscheint als ein Gerät mit 17 Entitäten. Die Gerätekennung bleibt beim Umbenennen erhalten.

![Home Assistant zeigt einen Netzausfall, einen beendeten Rückstau und sechs unquittierte Alarme](Doc/home-assistant.png)

*Im Wokwi-Beispiel hat die Station den Rückstau bereits als beendet gemeldet (`083`). Deshalb steht „Rückstau gemeldet“ auf „OK“. Sechs gespeicherte Alarmereignisse warten noch auf eine lokale Bestätigung.*

<details>
<summary>Ereignisse und Diagnose in Home Assistant anzeigen</summary>

<img src="Doc/home-assistant-diagnostics.png" width="400" alt="Home Assistant zeigt ein Alarmereignis, einen aktiven AT-Dialog und einen erreichbaren ESP">

„ESP erreichbar“ zeigt die Verbindung zum MQTT-Broker. „AT-Dialog aktiv“ zeigt, ob die Comfort kürzlich über RS232 mit dem ESP kommuniziert hat.

</details>

| Entitäten | Bedeutung |
| --- | --- |
| Unquittierte Alarme, Alarm unquittiert | Anzahl der lokal unquittierten Alarme im Meldungsverlauf und ein Signal, sobald mindestens einer vorliegt. |
| Rückstau gemeldet, Netzausfall gemeldet | Für die Station der letzten SMS gilt jeweils die jüngste gespeicherte Meldung. `074` und `019` setzen den Zustand, `083` und `042` heben ihn auf. Ohne Stationsnamen oder passenden Eintrag bleibt er unbekannt. |
| Station, letzte Meldung, Meldungs-ID, Empfangszeit | Bei mehreren Codes zeigt der Sensor den letzten Code mit seinem Text. Ohne gültige Uhrzeit bleibt die Empfangszeit unbekannt. |
| Quittierungsstatus der Comfort | Status der Antwort-SMS. `201` bestätigt nur den Alarmton. Zum Quittieren die WebUI öffnen. |
| Neue Meldung | Ein Ereignis je unterschiedlichem Paar aus Code und Text pro SMS mit Typ `alarm`, `info` oder `clear`. Eine SMS ohne erkannten Code erzeugt ein Info-Ereignis. |
| Diagnose | Erreichbarkeit des ESP, AT-Dialog, serielle Fehler, verlorene Zustellungen, Firmwareversion, Netzwerk und IP-Adresse. |

**Beispiel für eine Automation**

Bei einem Wechsel von „Rückstau gemeldet“ auf „Ein“ kannst du eine Warnung senden. Eine lokale Quittierung ändert diesen Sensor nicht. Ist der ESP erreichbar, aber der AT-Dialog längere Zeit inaktiv, lohnt sich eine separate Warnung zur seriellen Verbindung. Der Sensor „AT-Dialog aktiv“ schaltet nach drei Minuten ohne AT-Kontakt auf „Aus“ und beim nächsten Kontakt wieder auf „Ein“.

Der Broker speichert den Zustand unter `<Basistopic>/ha/state` und die Erreichbarkeit unter `<Basistopic>/status`. Die Ereignisse unter `<Basistopic>/ha/event` sind nur live verfügbar. Über `sequence` und `index` lässt sich ein Code seiner SMS zuordnen. Nachgelieferte SMS auf `<Basistopic>/sms` lösen keine neuen Live-Ereignisse aus. Für eine Warnung nach einem Ausfall deshalb auch den Alarmzähler prüfen.

Der ESP sendet die Gerätebeschreibung beim Verbinden und bei `online` auf `<Discovery-Präfix>/status`. Zum Entfernen Home Assistant in der WebUI deaktivieren, solange der ESP und Home Assistant mit dem Broker verbunden sind. Die Integration liest ausschließlich Meldungen und Zustände.

## Pushover

Hinterlege unter **Einstellungen → Integrationen → Pushover** den [App-Token und User Key](https://pushover.net/api). Wähle **Alarme** für Störungen und Warnungen oder **Alarme + Info** für alle SMS, einschließlich unbekannter Codes. Für den HTTPS-Versand muss die Uhrzeit des ESP32 stimmen.

Jede ausgewählte SMS erzeugt eine Benachrichtigung. Im Titel stehen der Stationsname und die Kategorie **🔴 Alarm**, **ℹ️ Info** oder **ℹ️ Betriebsstatistik**. Sobald eine SMS einen Alarm enthält, trägt sie den Titel „Alarm“. Die übrigen Ereignisse derselben SMS bleiben sichtbar.

```text
🔴 KESSEL · RUECKSTAU · Alarm
E:072  Motorfehler
E:074  Rückstau erkannt

29.12.2026 18:16:06 · SMS #0015
```

Jede unterschiedliche Meldung und jeder Zähler der Betriebsstatistik erhält eine eigene Zeile. Die Fußzeile zeigt die lokale Empfangszeit des ESP32 und dieselbe SMS-ID wie die WebUI. War die Uhr beim Empfang noch nicht gestellt, erscheint nur die SMS-ID. Die manuelle Testnachricht aus der WebUI verwendet weiterhin den Hostnamen und deinen Testtext.

### Bei einem Netzwerkausfall

Der ESP32 bestätigt der Comfort eine SMS erst nach dem lokalen Speichern. Für die beim Empfang aktivierten Dienste versucht er die ausstehende Zustellung nach der Wiederverbindung erneut, solange der Dienst aktiv und die SMS gespeichert ist. Nach einem Verbindungsabbruch oder Neustart sind doppelte Zustellungen möglich. Ein neuer Betriebsbericht ersetzt den vorherigen auch bei ausstehendem Versand.

Bei **100 SMS** ersetzt die nächste Meldung zuerst den ältesten ersetzbaren Eintrag ohne ausstehenden Versand, sonst den ältesten ersetzbaren mit ausstehendem Versand. Der ESP schützt unquittierte Alarme und zugehörige Entwarnungen. Sind alle Plätze geschützt, zeigt **System** den Speicher als **Voll** an. Die Comfort erhält für neue Ereignis-SMS `+CMS ERROR: 500`. Prüfe dann die offenen Alarme und quittiere sie bei Bedarf lokal.

## Updates und Sicherung

Ein Klick auf die Versionsnummer öffnet die Versionshinweise. Beim Öffnen der WebUI fragt der Browser das neueste öffentliche Release direkt bei GitHub ab und speichert das Ergebnis sechs Stunden lokal. **Erneut prüfen** aktualisiert es sofort. Der bernsteinfarbene Punkt erscheint nur bei einer neueren Version. **Zu den Update-Tools** öffnet die Tools-Seite. Die Installation startest du dort selbst.

Unter **Tools** kannst du `config.json` exportieren und importieren oder eine Sicherung direkt auf dem Gerät anlegen und wiederherstellen. Bewahre die Datei vertraulich auf. Die gespeicherten KESSEL-Meldungen liegen getrennt von der Konfiguration.

**Von GitHub** · Wähle **Tools → Von GitHub → GitHub-Version prüfen**. Der ESP braucht dafür selbst Internetzugang. Er bietet die Installation nur an, wenn das neueste öffentliche Release eine andere Version und die passende OTA-Datei für seinen Chip enthält. Eine ältere Version ist als solche gekennzeichnet. Bestätige zuerst die Installation und nach dem erfolgreichen Download und Schreiben den Neustart. Lass den ESP während des Updates am Strom.

**Lokale Datei** · Wähle unter **Tools** die zu deinem Boardprofil passende Datei `*_ota_*.bin` aus den [Releases](https://github.com/dewenni/ESP-Kessel-TeleControl/releases) oder dem lokalen Ordner `release/`. Alternativ kannst du `.pio/build/<Profil>/firmware.bin` verwenden. Die Datei `*_flash_*.bin` ist für die Erstinstallation per USB vorgesehen.

Bei älteren Konfigurationen ohne `kessel.name` übernimmt die Firmware die neuen Standardwerte für Hostname und MQTT-Basistopic, wenn noch die Vorgaben von ESP-Kessel-FKA eingetragen sind. Eigene Namen, individuelle Topics und lokale Quittierungen bleiben erhalten.

## Fehlersuche

| Beobachtung | Was du prüfen kannst |
| --- | --- |
| **Nicht eingerichtet** | Sind RX und TX gültig, unterschiedlich und frei? Starte den ESP32 nach einer Änderung der Pins neu. |
| **Warte auf AT-Dialog** | Der ESP32 wartet nach dem Start auf den ersten AT-Befehl der Comfort. |
| **Modem-Timeout** | Seit drei Minuten gab es keinen AT-Kontakt. Prüfe Modemtyp, Anschluss und Signalrichtung. Beim nächsten Kontakt wechselt die Anzeige wieder auf **Modem aktiv**. |
| **Modem aktiv**, aber keine SMS | Prüfe SMS-Ziel und Meldungsarten an der Comfort. Unter **System** siehst du, ob der Meldungsspeicher verfügbar ist. |
| **An der Comfort quittieren** fehlt | Prüfe, ob in der aktuellen Modemsitzung eine Alarm-SMS mit Stationsname und gültigem Ziel eingegangen ist. |
| Meldungen erscheinen lokal, aber nicht auf dem Smartphone | Prüfe Netzwerk, Uhrzeit, Pushover-Zugangsdaten und Filter. |

-----

[MIT-Lizenz](LICENSE) · [Zum Inhaltsverzeichnis](#inhaltsverzeichnis)
