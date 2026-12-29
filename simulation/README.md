# Wokwi in VS Code

[Deutsch](#deutsch) · [WebUI guide](../README.md#webui) · [WebUI-Anleitung](../README_DE.md#webui)

## English

Open the project folder in VS Code with PlatformIO and an activated Wokwi extension (version 5.0 or later). Build both boards from the project root.

```sh
pio run -e wokwi-esp32s3 -e wokwi-comfort
```

Run **Wokwi: Start Simulator** and keep the simulator tab visible. Open [the simulated WebUI](http://kessel-telecontrol.localhost:8180/) in a separate browser window. Use the full hostname so the browser opens the WebSocket connection to the simulated ESP32-S3.

The virtual Comfort controller on the ESP32-H2 sends five SMS messages. The **comfort** terminal reports `Comfort: all 5 SMS accepted`. With empty storage, the dashboard shows three unacknowledged alarms. Backwater (`074`) already has a clearance (`083`). Choose **Confirm locally** on the motor fault (`072`) to move it to **Acknowledged**. Two alarms remain unacknowledged.

Before requesting a reply, check **Messages**. With an empty history, the five SMS messages produce six rows because `000` and `004` share one SMS ID. **Alarms only** shows `019`, `072` and `074`. The simulator sends no operating report, so the dashboard counters for operating data stay empty on a fresh start.

After the fifth message, choose **Acknowledge on Comfort** and confirm. The simulator polls every eight seconds and returns both `201` and `202`. These are simulated responses. The simulation uses UART logic levels and does not cover electrical RS232 signalling or the W5500.

MQTT and Pushover are disabled in the [simulation configuration](data/config.json). The preset host for a local MQTT broker is `host.wokwi.internal`. See [Wokwi multi-board configuration](https://docs.wokwi.com/vscode/project-config#multiple-boards).

## Deutsch

Den Projektordner in VS Code als Workspace öffnen. Benötigt werden PlatformIO und Wokwi für VS Code ab Version 5.0 mit aktivierter Lizenz.

```sh
pio run -e wokwi-esp32s3 -e wokwi-comfort
```

Der Build erstellt das vollständige ESP32-S3-Flash-Image mit einer LittleFS-Testkonfiguration sowie die Firmware für die virtuelle Comfort auf einem ESP32-H2. Danach in der Befehlspalette **Wokwi: Start Simulator** wählen und den Simulator-Tab in VS Code sichtbar lassen. Die WebUI in einem separaten Browserfenster unter <http://kessel-telecontrol.localhost:8180/> öffnen. Die Subdomain lässt EspWebUI den WebSocket zum simulierten Gerät aufbauen.

Die virtuelle Comfort startet bei 9600 Baud, schaltet nach der Modemantwort auf 115200 Baud um und sendet fünf Testmeldungen. Im Terminal **Wokwi Terminal: comfort** erscheint nach bestätigtem Empfang **Comfort: all 5 SMS accepted**. Bei leerem Speicher zeigt das Dashboard zunächst drei unquittierte Alarme. Rückstau (074) hat bereits eine Entwarnung (083). Nach **Lokal bestätigen** beim Motorfehler (072) sinkt der Zähler auf zwei und der Motorfehler erscheint im Filter **Quittiert**.

Prüfe vor der Antwort-SMS die Seite **Meldungen**. Bei anfangs leerem Verlauf ergeben die fünf SMS sechs Zeilen, weil `000` und `004` dieselbe SMS-ID haben. Mit **Nur Alarme** bleiben `019`, `072` und `074` sichtbar. Die Simulation sendet keinen Betriebsbericht. Daher bleiben die Betriebswerte bei einem frischen Start leer.

Nach der fünften Testmeldung **An der Comfort quittieren** auswählen und bestätigen. Die virtuelle Comfort prüft das Postfach alle acht Sekunden, löscht die abgeholte SMS mit `AT+CMGD=1` und simuliert nacheinander 201 und 202. Im Terminal erscheint **Comfort: simulated SMS acknowledgement 201 + 202**. Die Kombination aus 201 und 202 ist simuliert.

MQTT und Pushover sind in der Testkonfiguration zunächst deaktiviert. Für einen lokalen MQTT-Test ist **host.wokwi.internal** als Broker-Host voreingetragen. Der Testaufbau verwendet digitale UART-Signale. Die Simulation bildet weder den W5500 noch die elektrischen RS232-Pegel ab. [Wokwi-Konfiguration für mehrere Boards](https://docs.wokwi.com/vscode/project-config#multiple-boards)
