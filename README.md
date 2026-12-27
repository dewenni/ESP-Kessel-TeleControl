# ESP-Kessel-TeleControl

<table>
  <tr>
    <td align="center"><strong>🩷 Projekt unterstützen</strong></td>
  </tr>
  <tr>
    <td align="center">
      <p>Ich entwickle dieses Projekt in meiner Freizeit. Ich teste neue Funktionen an echter Hardware, behebe Fehler und beantworte eure Fragen.</p>
      <p>Mit <strong>1 US-Dollar im Monat</strong> hilfst du mir, Testhardware zu kaufen. Das kostet dich weniger als eine Tasse Kaffee.</p>
    </td>
  </tr>
  <tr>
    <td align="center">
      <a href="https://github.com/sponsors/dewenni"><strong>♡ Sponsor auf GitHub werden</strong></a><br>
      <sub>Einmalig oder monatlich – vielen Dank für deine Unterstützung!</sub>
    </td>
  </tr>
</table>

Der ESP32 emuliert das TeleControl-Modem an der MODEM-Schnittstelle von KESSEL Comfort-Schaltgeräten. Er speichert die empfangenen SMS lokal und leitet sie bei Bedarf per MQTT und Pushover weiter. Über das Dashboard kann der ESP auf ausdrückliche Anforderung eine Antwort-SMS zur Fehlerquittierung bereitstellen.

## Kompatibilität

KESSEL bietet das [TeleControl-Modem 28792](https://www.kessel.de/produkte/artikeldetails/28792) für Comfort-Schaltgeräte mit 230 V und 400 V an. Für die ESP-Emulation sind der MODEM-Anschluss und ein kompatibler AT-Dialog entscheidend. Eine Modellauswahl ist nicht erforderlich.

| Schaltgerät oder Schnittstelle | Stand der ESP-Emulation |
| --- | --- |
| Staufix FKA Comfort, 230 V | Referenzgerät. AT-Dialog und ausgehende SMS am Prüfstand aufgezeichnet. Tonquittierung per SMS (201) mit dem Protokollcode auf dem Mac bestätigt. Fehlerquittierung (202) und ESP-Dauerbetrieb noch offen. |
| Weitere Comfort-Geräte mit TeleControl, 230 V oder 400 V | Mögliche Kandidaten, etwa bei [Hebeanlagen und Pumpstationen](https://www.kessel.de/fileadmin/Dokumente/Prospekte/EN/RZ_010-566_PumpTechnology_121421_Web.pdf#page=73). Geräte und Firmwarestände bisher ungetestet. |
| [Connect Pro mit LTE-Modul 72300](https://www.kessel.de/produkte/artikeldetails/72300) | Andere Schnittstelle. Dafür ist keine Unterstützung implementiert. |

## Oberfläche

Ein Klick auf die Versionsnummer öffnet die Versionshinweise. Beim Öffnen der WebUI fragt der Browser das neueste öffentliche Release direkt bei GitHub ab und speichert das Ergebnis sechs Stunden lokal. **Erneut prüfen** aktualisiert es sofort. Der bernsteinfarbene Punkt erscheint nur bei einer neueren Version. **Zu den Update-Tools** öffnet die Tools-Seite. Die Installation startest du dort selbst.

- **Anlagenname** unter **Einstellungen → Gerät** bestimmt die Beschriftung im Dashboard. Ohne eigenen Namen erscheint **KESSEL Comfort**. Der Stationsname in den empfangenen SMS und die Zuordnung von Entwarnungen bleiben unverändert.
- **Dashboard** zeigt oben die lokalen Alarmzahlen, den Quittierungsstatus der Comfort und den RS232-Kontakt. Die letzte empfangene SMS steht unter dem Alarmverlauf.
- **Alarmverlauf** startet mit **Unquittiert**. Über **Quittiert** und **Alle** lässt sich die Auswahl ändern. Die Zähler umfassen alle Alarmereignisse der letzten 24 gespeicherten SMS. Pro Status erscheinen die fünf neuesten Alarme, nach Empfang sortiert und nach dem lokalen Datum des ESP gruppiert. Nach einer lokalen Bestätigung rücken ältere Alarme nach. Ein Klick auf den Alarm zeigt die zugehörige Original-SMS. Filtern und Aufklappen erfolgen im Browser.
- **Lokal bestätigen** bestätigt ein einzelnes Ereignis auf dem ESP für alle Browser. Die Bestätigung bleibt beim Neustart erhalten, bis die zugehörige SMS überschrieben wird. Sie ändert weder die Comfort noch die Weiterleitung per MQTT oder Pushover. Bereits vorhandene SMS ohne lokale Quittierung gelten im Dashboard als unquittiert.
- **An der Comfort quittieren** stellt nach einer Rückfrage eine virtuelle Antwort-SMS für die Station bereit. Der Zähler für lokal zu bestätigende Meldungen bleibt davon unabhängig.
- **Entwarnung** ist unabhängig von der Quittierung. Bei Netzausfall (019) und Rückstau (074) zeigt das Dashboard die erste passende Entwarnung (042 bzw. 083) derselben Station. Eine akustische Quittierung (004) oder eine allgemeine Quittiermeldung bestätigt hier keinen einzelnen Alarm. [KESSEL TeleControl, S. 3–4](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3)
- **Meldungen** zeigt die letzten 24 gespeicherten KESSEL-SMS im Wortlaut, auch nach einem Neustart. **Nur Alarme** zeigt alle SMS mit mindestens einem als Störung eingestuften Ereignis.
- **Logger** zeigt den laufenden Systemlog. Die Aufzeichnung und das Leeren betreffen den Systemlog im RAM.
- **System**, **Tools** und **Einstellungen** übernehmen das Design und die Bedienmuster aus Buderus und Jarolift. Die Tools enthalten lokale Firmware-Updates und Import, Export sowie Gerätesicherung der JSON-Konfiguration.
- **Hilfe** enthält den Anschluss an die Comfort, die Einstellungen mit Funktionstest und die durchsuchbaren Message-IDs aus dem [TeleControl-Installationsblatt 434-033, Stand 08/2024](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=2). Suche und Kategorien funktionieren lokal. Die Suche akzeptiert etwa **72**, **072**, **E:072** und **Motorfehler**. Einen Hinweis zum beobachteten Code **000** gibt es bei **080**. Beide Bedeutungen von **351** bleiben wie in der Vorlage sichtbar.
- **WLAN**, **W5500**, **MQTT**, **Pushover** und **NTP** lassen sich in der WebUI konfigurieren.

## Build und Einrichtung

    pio run -e esp32 -e esp32s3

Die ESP32-Variante verwendet das PlatformIO-Boardprofil upesy_wroom. Die ESP32-S3-Variante verwendet esp32-s3-devkitc-1 mit 8 MB Flash und USB-CDC. EspWebUI erzeugt beim Build die WebUI aus dem Verzeichnis web. Die komprimierten Header und web/output sind lokale Build-Ausgaben.

Beim ersten Start stellt der ESP den WLAN-AP **ESP-Kessel-TeleControl** bereit. Die WebUI ist unter **192.168.4.1** erreichbar. Der Setup-Zugang lautet **admin** / **kessel-setup!**. Netzwerk und gewünschten WebUI-Zugang einrichten und danach neu starten. Für W5500 werden die angeschlossenen SPI-, IRQ- und Reset-Pins in den GPIO-Einstellungen eingetragen. Der Betrieb ist auch mit W5500 als einzigem Netzwerkanschluss vorgesehen.

Der Standardhostname für WLAN und Ethernet lautet `ESP-Kessel-TeleControl`, das MQTT-Basistopic `esp-kessel-telecontrol`. Beim ersten Laden einer älteren Konfiguration ohne `kessel.name` ersetzt der ESP die bisherigen Standardwerte `ESP-Kessel-FKA` und `esp-kessel-fka` sowie deren Wokwi-Varianten. Eigene Hostnamen und Topics bleiben erhalten. Die gespeicherten SMS und lokalen Quittierungen bleiben im bisherigen Speicherformat.

Für das Referenzgerät Staufix FKA Comfort wird ein RS232-Transceiver mit 3,3-V-Logikseite benötigt. Unter **Einstellungen → Gerät → GPIO** die tatsächlich angeschlossenen UART-Pins des gewählten Boards eintragen und neu starten. Die Firmware startet den KESSEL-UART nur mit gültigem Pinpaar. Boot- und Logausgaben laufen auf der separaten Konsole. Die Comfort muss für den getesteten Dialog auf **GSM-Modem** stehen und ein SMS-Ziel mit den gewünschten Meldungstypen haben. [KESSEL-Anschlussunterlagen](https://assets.kessel.de/man/orig/016-003_1379.pdf) · [KESSEL TeleControl](https://assets.kessel.de/man/orig/434-033e_2145.pdf)

## Alarme und Hinweise

Das Projekt stuft 77 der 127 unterschiedlichen [TeleControl-IDs](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3) als Fehler oder Warnung ein. Das ist die Filterregel der Firmware. KESSEL beschreibt in der Tabelle Ereignisse für mehrere Gerätefamilien. ID 351 kommt dort zweimal vor.

| Bereich | Als Alarm gewertete IDs |
| --- | --- |
| Versorgung, Temperatur, Watchdog, SDS, Phasen, Niveau und Logbuch | 019–022, 025, 027–028, 031, 039–041, 043 |
| Pumpen und Motoren | 051–067 |
| Rückstau und Klappe | 071–072, 074–075, 077 |
| Sensorik | 091–097 |
| SonicControl einschließlich Vorwarnungen | 113–120 |
| Kommunikation und LoRa | 131–133, 152 |
| Stellmotoren und Erweiterungen E1/E2 | 251–252, 301–322 |

Alle weiteren und unbekannten IDs bleiben als Informationen sichtbar. Das gilt auch für Wartungstermine, manuelle Abbrüche, Pumpenstarts, Entwarnungen und Quittierungen. Die Regel gilt für Dashboard, Meldungsfilter, Pushover und das Feld `alarm` in MQTT. Sie wird auch auf gespeicherte Meldungen angewandt, ohne einen erneuten Versand auszulösen. Eine Alarm-ID allein sagt nichts über den aktuellen Zustand der Anlage aus.

## Meldungen und Weiterleitung

Die Firmware startet den Dialog mit 9600 Baud und wechselt erst nach vollständig gesendetem OK auf 115200 Baud. Die Erfolgsantwort auf eine SMS folgt auf das erfolgreiche Speichern im NVS. Sie bestätigt die lokale Annahme der Meldung.

Der Speicher hält die letzten 24 vollständigen SMS. Überfällige Zustellungen werden nach Netzrückkehr erneut versucht, solange die jeweilige Integration aktiviert und die Meldung noch im Speicher ist. Beim Überschreiben des ältesten Eintrags zählt die Systemseite seit dem Start überschriebene Einträge mit ausstehendem Versand. Nach Verbindungsabbruch oder Neustart können Empfänger eine bereits angenommene Meldung nochmals erhalten.

MQTT publiziert pro SMS eine JSON-Nachricht auf dem eingestellten Basistopic mit dem Suffix **/sms**, per QoS 1. Das MQTT-Feld **sequence** identifiziert die lokale Meldung. **received_at** enthält UTC-Epochensekunden oder **null**, falls die Uhr beim Empfang noch nicht eingestellt war. **station**, der **text** der Originalmeldung und **events** mit **event_id**, **event_text** und **alarm** sind Teil der Nachricht. Der Code **000** bleibt wie empfangen erhalten. Eine Meldung kann mehrere Ereignisse enthalten.

Pushover verwendet wie Buderus App-Token, User Key, einen Filter und eine Testnachricht. Der Versand läuft per HTTPS und benötigt eine gültige ESP-Uhr, üblicherweise über NTP. Die Auswahl **Alarm + Info** leitet auch Meldungen mit unbekanntem Code oder ohne Ereignisfeld weiter. [Pushover Message API](https://pushover.net/api)

## Fehler an der Comfort quittieren

Die [KESSEL-Anleitung, Abschnitt 6 und Message-IDs](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3) beschreibt die Fehlerquittierung durch eine Antwort-SMS. Im Dashboard die Station prüfen und **An der Comfort quittieren** bestätigen. Die SMS enthält keine Auswahl eines einzelnen Fehlers. Welche Fehler die jeweilige Comfort damit quittiert, muss am Gerät geprüft werden. Der Zugang zur WebUI erlaubt auch diesen Bedienvorgang. Für den Betrieb die WebUI-Anmeldung aktivieren.

1. Der ESP übernimmt die Zielnummer der letzten erfolgreich gespeicherten Alarm-SMS als Absender der virtuellen Antwort. Er hält die Nummer und den Auftrag nur im RAM. Nach einem Neustart oder einer neuen Modemsitzung ist dafür wieder eine Alarm-SMS mit Stationsname und gültigem Ziel erforderlich.
2. **Quittierung angefordert** bedeutet, dass eine Antwort bereitliegt. Beim nächsten passenden `AT+CMGL` gibt der ESP sie einmalig als ungelesene SMS mit Inhalt `1` aus. Am Prüfstand fragte die Comfort das Postfach im Textmodus etwa einmal pro Minute mit `AT+CMGL="ALL"` ab. Unterstützt sind Text- und PDU-Modus nach [TS 27.005](https://www.etsi.org/deliver/etsi_ts/127000_127099/127005/17.00.00_60/ts_127005v170000p.pdf#page=47). Das [SMS-DELIVER-Format](https://www.etsi.org/deliver/etsi_ts/123000_123099/123040/15.03.00_60/ts_123040v150300p.pdf#page=51) im PDU-Modus erfordert eine gültige ESP-Uhr.
3. **Antwort-SMS übertragen** bestätigt die Ausgabe auf der seriellen Schnittstelle. Der ESP wartet auf eine neue Meldung derselben Station. **201** bestätigt nur den akustischen Alarm. **202** meldet eine Fehlerquittierung per SMS. Die Ursache kann weiter bestehen. Der ESP ordnet die Rückmeldung keinem einzelnen Alarm zu.
4. Für die Abholung und die anschließende Rückmeldung gelten jeweils zwei Minuten. Geht nur **201** ein, bleibt **Ton quittiert (201)** nach Ablauf der Frist sichtbar. Das Dashboard weist dann zusätzlich auf die fehlende Fehlerquittierung (202) hin. Eine spätere 202 wird im Logbuch der KESSEL-Meldungen erfasst, dem abgelaufenen Vorgang aber nicht mehr zugeordnet. Es gibt keine automatische Wiederholung. Eine neue Alarm-SMS ersetzt den bisherigen Vorgang. Ein Stationswechsel vor der Abholung verwirft die ausstehende Antwort. Bei ausbleibender Bestätigung zuerst den Zustand an der Comfort prüfen. Empfangene Rückmeldungen stehen wie andere SMS unter **Meldungen**.

## Prüfstand

Der Host-Test prüft die Alarmklassifizierung über die Gerätefamilien hinweg, die Bytefolgen des AT-Dialogs, das Auseinandernehmen von Sammelmeldungen sowie Speicherfehler, Abbruch, Überlänge und Timeout. Er prüft auch die Zuordnung von Entwarnungen, einzelne Quittierungen in Sammelmeldungen und die Zählung über die fünf sichtbaren Alarme hinaus. Für die Antwort-SMS prüft er Text- und PDU-Ausgabe, Doppelklick, Zeitablauf, Stationswechsel, Übertragungsfehler und die getrennten Rückmeldungen 201 und 202. Er verwendet keine Hardware.

    c++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/kesselProtocol.cpp tests/kessel_protocol.cpp -o /tmp/kessel_protocol_test
    /tmp/kessel_protocol_test

Am Prüfstand mit der Staufix FKA Comfort lief der Modemcode auf dem Mac über USB-RS232. Nach einem Motorfehler (072) holte die Comfort die Antwort-SMS ab und forderte mit `AT+CMGD=1` deren Löschung an. Der Alarmton verstummte. Rund eine Minute später meldete die Comfort **201**. Motor und Sonde waren nicht angeschlossen. Die Fehler blieben sichtbar und innerhalb der Frist ging keine **202** ein. Die Fehlerquittierung ist mit angeschlossenem Motor und angeschlossener Sonde bei einer behebbaren Störung zu prüfen.

Am Gerät sind Baudratenwechsel, Wiederanlauf nach getrenntem Neustart beider Seiten, NVS-Speicherung der Meldungen und Quittierungen über einen Neustart, Pushover sowie der Dauerlauf mit der Comfort zu prüfen. Für die Diagnose von **Modem Err2** bzw. **RS232-Fehler** den Zeitversatz zwischen den Geräten vor dem Lauf feststellen. Auch WLAN, W5500 und MQTT sind mit der tatsächlichen Platine zu prüfen.

## Wokwi in VS Code

Den Projektordner in VS Code als Workspace öffnen. Benötigt werden PlatformIO und Wokwi für VS Code ab Version 5.0 mit aktivierter Lizenz.

    pio run -e wokwi-esp32s3 -e wokwi-comfort

Der Build erstellt das vollständige ESP32-S3-Flash-Image mit einer LittleFS-Testkonfiguration sowie die Firmware für die virtuelle Comfort auf einem ESP32-H2. Danach in der Befehlspalette **Wokwi: Start Simulator** wählen und den Simulator-Tab in VS Code sichtbar lassen. Die WebUI in einem separaten Browserfenster unter <http://kessel-telecontrol.localhost:8180/> öffnen. Die Subdomain lässt EspWebUI den WebSocket zum simulierten Gerät aufbauen.

Die virtuelle Comfort startet bei 9600 Baud, schaltet nach der Modemantwort auf 115200 Baud um und sendet fünf Testmeldungen. Im Terminal **Wokwi Terminal: comfort** erscheint nach bestätigtem Empfang **Comfort: all 5 SMS accepted**. Bei leerem Speicher zeigt das Dashboard zunächst drei unquittierte Alarme. Rückstau (074) hat bereits eine Entwarnung (083). Nach **Lokal bestätigen** beim Motorfehler (072) sinkt der Zähler auf zwei und der Motorfehler erscheint im Filter **Quittiert**. Unter **Meldungen** erscheint außerdem die Sammelmeldung mit 000 und 004. Mit **Nur Alarme** bleiben die SMS zu 019, 072 und 074 sichtbar.

Nach der fünften Testmeldung **An der Comfort quittieren** auswählen und bestätigen. Die virtuelle Comfort prüft das Postfach alle acht Sekunden, löscht die abgeholte SMS mit `AT+CMGD=1` und simuliert nacheinander 201 und 202. Im Terminal erscheint **Comfort: simulated SMS acknowledgement 201 + 202**. Die Kombination aus 201 und 202 ist simuliert. Am realen Prüfstand wurde bisher nur 201 als Antwort auf die SMS beobachtet.

MQTT und Pushover sind in der Testkonfiguration zunächst deaktiviert. Für einen lokalen MQTT-Test ist **host.wokwi.internal** als Broker-Host voreingetragen. Der Testaufbau verwendet digitale UART-Signale. W5500 und der elektrische RS232-Anschluss bleiben Prüfungen am Gerät. [Wokwi-Konfiguration für mehrere Boards](https://docs.wokwi.com/vscode/project-config#multiple-boards)
