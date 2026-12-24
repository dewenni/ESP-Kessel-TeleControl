# ESP-Kessel-FKA

ESP32-Erweiterung für die MODEM-Schnittstelle der **KESSEL Staufix FKA Comfort**. Sie nimmt dort erzeugte SMS-Texte als Modem entgegen, speichert sie lokal und leitet sie bei Bedarf per MQTT und Pushover weiter. Die Funktionen und der lokale Alarm der Comfort arbeiten unabhängig davon weiter.

## Oberfläche

- **Dashboard** zeigt den letzten erkannten AT-Kontakt und die zuletzt gespeicherte Meldung mit Station und Empfangszeit.
- **Alarm** zeigt die letzten zwölf als Störung eingestuften Einträge aus dem Meldungsspeicher. Ein Eintrag beschreibt ein empfangenes Ereignis. Der aktuelle Zustand der Klappe lässt sich daraus allein nicht bestimmen.
- **Logger** zeigt den laufenden Systemlog oder empfangene KESSEL-Meldungen. Das Leeren des Loggers betrifft den angezeigten RAM-Puffer.
- **System**, **Tools** und **Einstellungen** übernehmen das Design und die Bedienmuster aus Buderus und Jarolift. Die Tools enthalten lokale Firmware-Updates und Import, Export sowie Gerätesicherung der JSON-Konfiguration.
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

## Prüfstand

Der Host-Test prüft die Bytefolgen des AT-Dialogs, das Auseinandernehmen von Sammelmeldungen sowie Speicherfehler, Abbruch, Überlänge und Timeout. Er verwendet keine Hardware.

    c++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/kesselProtocol.cpp tests/kessel_protocol.cpp -o /tmp/kessel_protocol_test
    /tmp/kessel_protocol_test

Am Gerät sind Baudratenwechsel, Wiederanlauf nach getrenntem Neustart beider Seiten, NVS-Speicherung, Pushover sowie der Dauerlauf mit der Comfort zu prüfen. Für die Diagnose von **Modem Err2** bzw. **RS232-Fehler** den Zeitversatz zwischen den Geräten vor dem Lauf feststellen. Auch WLAN, W5500 und MQTT sind mit der tatsächlichen Platine zu prüfen.

## Wokwi in VS Code

Den Projektordner in VS Code als Workspace öffnen. Benötigt werden PlatformIO und Wokwi für VS Code ab Version 5.0 mit aktivierter Lizenz.

    pio run -e wokwi-esp32s3 -e wokwi-comfort

Der Build erstellt das vollständige ESP32-S3-Flash-Image mit einer LittleFS-Testkonfiguration sowie die Firmware für die virtuelle Comfort auf einem ESP32-H2. Danach in der Befehlspalette **Wokwi: Start Simulator** wählen und den Simulator-Tab in VS Code sichtbar lassen. Die WebUI in einem separaten Browserfenster unter <http://kessel-fka.localhost:8180/> öffnen. Die Subdomain lässt EspWebUI den WebSocket zum simulierten Gerät aufbauen.

Die virtuelle Comfort startet bei 9600 Baud, schaltet nach der Modemantwort auf 115200 Baud um und sendet drei Testmeldungen. Im Terminal **Wokwi Terminal: comfort** erscheint nach bestätigtem Empfang **Comfort: all 3 SMS accepted**. Im Dashboard erscheint zuletzt **E:019(Netzausfall)**. Unter **Alarm** erscheinen die Meldungen 019 und 072 und im Logger unter **KESSEL-Meldungen** auch die Sammelmeldung mit 000 und 004.

MQTT und Pushover sind in der Testkonfiguration zunächst deaktiviert. Für einen lokalen MQTT-Test ist **host.wokwi.internal** als Broker-Host voreingetragen. Der Testaufbau verwendet digitale UART-Signale. W5500 und der elektrische RS232-Anschluss bleiben Prüfungen am Gerät. [Wokwi-Konfiguration für mehrere Boards](https://docs.wokwi.com/vscode/project-config#multiple-boards)
