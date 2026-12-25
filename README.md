# ESP-Kessel-FKA

ESP32-Erweiterung für die MODEM-Schnittstelle der **KESSEL Staufix FKA Comfort**. Sie nimmt dort erzeugte SMS-Texte als Modem entgegen, speichert sie lokal und leitet sie bei Bedarf per MQTT und Pushover weiter. Über das Dashboard kann der ESP der Comfort auf ausdrückliche Anforderung eine Antwort-SMS zur Fehlerquittierung bereitstellen.

## Oberfläche

- **Dashboard** zählt die in der WebUI unquittierten Alarme in den letzten 24 gespeicherten SMS. Oben erscheinen die fünf neuesten unquittierten Alarme. Ältere rücken nach, sobald ein Eintrag quittiert wird. Darunter stehen die bis zu fünf neuesten quittierten Alarme, jeweils nach Empfang sortiert. Danach folgen Modemkontakt und letzte SMS.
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

Beim ersten Start stellt der ESP den WLAN-AP **ESP-Kessel-FKA** bereit. Die WebUI ist unter **192.168.4.1** erreichbar. Der Setup-Zugang lautet **admin** / **kessel-setup!**. Netzwerk und gewünschten WebUI-Zugang einrichten und danach neu starten. Für W5500 werden die angeschlossenen SPI-, IRQ- und Reset-Pins in den GPIO-Einstellungen eingetragen. Der Betrieb ist auch mit W5500 als einzigem Netzwerkanschluss vorgesehen.

Für die Comfort wird ein RS232-Transceiver mit 3,3-V-Logikseite benötigt. Unter **Einstellungen → Gerät → GPIO** die tatsächlich angeschlossenen UART-Pins des gewählten Boards eintragen und neu starten. Die Firmware startet den KESSEL-UART nur mit gültigem Pinpaar. Boot- und Logausgaben laufen auf der separaten Konsole. Die Comfort muss für den getesteten Dialog auf **GSM-Modem** stehen und ein SMS-Ziel mit den gewünschten Meldungstypen haben. [KESSEL-Anschlussunterlagen](https://assets.kessel.de/man/orig/016-003_1379.pdf) · [KESSEL TeleControl](https://assets.kessel.de/man/orig/434-033e_2145.pdf)

## Meldungen und Weiterleitung

Die Firmware startet den Dialog mit 9600 Baud und wechselt erst nach vollständig gesendetem OK auf 115200 Baud. Die Erfolgsantwort auf eine SMS folgt auf das erfolgreiche Speichern im NVS. Sie bestätigt die lokale Annahme der Meldung.

Der Speicher hält die letzten 24 vollständigen SMS. Überfällige Zustellungen werden nach Netzrückkehr erneut versucht, solange die jeweilige Integration aktiviert und die Meldung noch im Speicher ist. Beim Überschreiben des ältesten Eintrags zählt die Systemseite seit dem Start überschriebene Einträge mit ausstehendem Versand. Nach Verbindungsabbruch oder Neustart können Empfänger eine bereits angenommene Meldung nochmals erhalten.

MQTT publiziert pro SMS eine JSON-Nachricht auf dem eingestellten Basistopic mit dem Suffix **/sms**, per QoS 1. Das MQTT-Feld **sequence** identifiziert die lokale Meldung. **received_at** enthält UTC-Epochensekunden oder **null**, falls die Uhr beim Empfang noch nicht eingestellt war. **station**, der **text** der Originalmeldung und **events** mit **event_id**, **event_text** und **alarm** sind Teil der Nachricht. Der Code **000** bleibt wie empfangen erhalten. Eine Meldung kann mehrere Ereignisse enthalten.

Pushover verwendet wie Buderus App-Token, User Key, einen Filter und eine Testnachricht. Der Versand läuft per HTTPS und benötigt eine gültige ESP-Uhr, üblicherweise über NTP. Die Auswahl **Alarm + Info** leitet auch Meldungen mit unbekanntem Code oder ohne Ereignisfeld weiter. [Pushover Message API](https://pushover.net/api)

## Fehler an der Comfort quittieren

Die [KESSEL-Anleitung, Abschnitt 6 und Message-IDs](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=3) beschreibt die Fehlerquittierung durch eine Antwort-SMS. Im Dashboard die Station prüfen und **An der Comfort quittieren** bestätigen. Die SMS enthält keine Auswahl eines einzelnen Fehlers. Welche Fehler die jeweilige Comfort damit quittiert, muss am Gerät geprüft werden. Der Zugang zur WebUI erlaubt auch diesen Bedienvorgang. Für den Betrieb die WebUI-Anmeldung aktivieren.

1. Der ESP übernimmt die Zielnummer der letzten erfolgreich gespeicherten Alarm-SMS als Absender der virtuellen Antwort. Er hält die Nummer und den Auftrag nur im RAM. Nach einem Neustart oder einer neuen Modemsitzung ist dafür wieder eine Alarm-SMS mit Stationsname und gültigem Ziel erforderlich.
2. **Quittierung angefordert** bedeutet, dass eine Antwort bereitliegt. Beim nächsten passenden `AT+CMGL` gibt der ESP sie einmalig als ungelesene SMS mit Inhalt `1` aus. Die Aufzeichnungen zeigen Abfragen im Abstand von etwa einer Minute, die Parameter waren ausgeblendet. Unterstützt sind Text- und PDU-Modus nach [TS 27.005](https://www.etsi.org/deliver/etsi_ts/127000_127099/127005/17.00.00_60/ts_127005v170000p.pdf#page=47). Das [SMS-DELIVER-Format](https://www.etsi.org/deliver/etsi_ts/123000_123099/123040/15.03.00_60/ts_123040v150300p.pdf#page=51) im PDU-Modus erfordert eine gültige ESP-Uhr.
3. **Antwort-SMS übertragen** bestätigt die Ausgabe auf der seriellen Schnittstelle. Der ESP wartet auf eine neue Meldung derselben Station. **201** bestätigt nur den akustischen Alarm. **202** meldet eine Fehlerquittierung per SMS. Die Ursache kann weiter bestehen. Der ESP ordnet die Rückmeldung keinem einzelnen Alarm zu.
4. Abholung und Rückmeldung haben jeweils zwei Minuten Zeit. Es gibt keine automatische Wiederholung. Eine neue Alarm-SMS ersetzt den bisherigen Vorgang. Ein Stationswechsel vor der Abholung verwirft die ausstehende Antwort. Bei ausbleibender Bestätigung zuerst den Zustand an der Comfort prüfen. Empfangene Rückmeldungen stehen wie andere SMS unter **Meldungen**.

## Prüfstand

Der Host-Test prüft die Bytefolgen des AT-Dialogs, das Auseinandernehmen von Sammelmeldungen sowie Speicherfehler, Abbruch, Überlänge und Timeout. Er prüft auch die Zuordnung von Entwarnungen, einzelne Quittierungen in Sammelmeldungen und die Zählung über die fünf sichtbaren Alarme hinaus. Für die Antwort-SMS prüft er Text- und PDU-Ausgabe, Doppelklick, Zeitablauf, Stationswechsel, Übertragungsfehler und die getrennten Rückmeldungen 201 und 202. Er verwendet keine Hardware.

    c++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/kesselProtocol.cpp tests/kessel_protocol.cpp -o /tmp/kessel_protocol_test
    /tmp/kessel_protocol_test

Am Prüfstand mit der echten Comfort prüfen, welche Abfrage und welches Antwortformat sie verwendet, ob sie den Absender akzeptiert und welche Rückmeldungen bei einem oder mehreren Fehlern tatsächlich eintreffen. Am Gerät sind Baudratenwechsel, Wiederanlauf nach getrenntem Neustart beider Seiten, NVS-Speicherung der Meldungen und Quittierungen über einen Neustart, Pushover sowie der Dauerlauf mit der Comfort zu prüfen. Für die Diagnose von **Modem Err2** bzw. **RS232-Fehler** den Zeitversatz zwischen den Geräten vor dem Lauf feststellen. Auch WLAN, W5500 und MQTT sind mit der tatsächlichen Platine zu prüfen.

## Wokwi in VS Code

Den Projektordner in VS Code als Workspace öffnen. Benötigt werden PlatformIO und Wokwi für VS Code ab Version 5.0 mit aktivierter Lizenz.

    pio run -e wokwi-esp32s3 -e wokwi-comfort

Der Build erstellt das vollständige ESP32-S3-Flash-Image mit einer LittleFS-Testkonfiguration sowie die Firmware für die virtuelle Comfort auf einem ESP32-H2. Danach in der Befehlspalette **Wokwi: Start Simulator** wählen und den Simulator-Tab in VS Code sichtbar lassen. Die WebUI in einem separaten Browserfenster unter <http://kessel-fka.localhost:8180/> öffnen. Die Subdomain lässt EspWebUI den WebSocket zum simulierten Gerät aufbauen.

Die virtuelle Comfort startet bei 9600 Baud, schaltet nach der Modemantwort auf 115200 Baud um und sendet fünf Testmeldungen. Im Terminal **Wokwi Terminal: comfort** erscheint nach bestätigtem Empfang **Comfort: all 5 SMS accepted**. Bei leerem Speicher zeigt das Dashboard zunächst drei unquittierte Alarme. Rückstau (074) hat bereits eine Entwarnung (083). Nach **Lokal bestätigen** beim Motorfehler (072) sinkt der Zähler auf zwei und der Motorfehler erscheint unter **Lokal quittierte Alarme**. Unter **Meldungen** erscheint außerdem die Sammelmeldung mit 000 und 004. Mit **Nur Alarme** bleiben die SMS zu 019, 072 und 074 sichtbar.

Nach der fünften Testmeldung **An der Comfort quittieren** auswählen und bestätigen. Die virtuelle Comfort prüft das Postfach alle acht Sekunden, löscht die abgeholte SMS mit `AT+CMGD=1` und simuliert nacheinander 201 und 202. Im Terminal erscheint **Comfort: simulated SMS acknowledgement 201 + 202**. Diese Abfolge ist ein Testszenario. Die Rückmeldungen der realen Comfort sind bisher nicht aufgezeichnet.

MQTT und Pushover sind in der Testkonfiguration zunächst deaktiviert. Für einen lokalen MQTT-Test ist **host.wokwi.internal** als Broker-Host voreingetragen. Der Testaufbau verwendet digitale UART-Signale. W5500 und der elektrische RS232-Anschluss bleiben Prüfungen am Gerät. [Wokwi-Konfiguration für mehrere Boards](https://docs.wokwi.com/vscode/project-config#multiple-boards)
