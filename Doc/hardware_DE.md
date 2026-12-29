# Hardware und Verdrahtung

[🇬🇧 English version](hardware.md) · [Zurück zur README](../README_DE.md#hardware-und-anschluss)

Für die **Staufix FKA Comfort (230 V)** brauchst du ein ESP32-Board, einen RS232-Wandler und drei Leitungen zum Anschluss **MODEM**. Der ESP32 versorgt den Wandler mit 3,3 V. Die Comfort erhält keine Versorgung vom ESP32. Die separate RS485-Schnittstelle bleibt frei.

> [!WARNING]
> Nur eine Elektrofachkraft darf im Schaltgerät arbeiten. Vor dem Anschluss Netz- und Batterieversorgung nach der [Anleitung der Comfort](https://assets.kessel.de/man/orig/016-003_1379.pdf#page=2) trennen. Auch den ESP32 von USB und jeder anderen Versorgung trennen. RS232-Pegel können ESP32-GPIOs beschädigen. Immer einen passenden Wandler verwenden.

## 1. Board und Pins auswählen

Die Tabelle zeigt **Beispiele** für freie UART-Pins. Die Firmware startet mit RX und TX auf `-1`. Wähle die tatsächlich verdrahteten GPIO-Nummern in der WebUI. Die Nummern bezeichnen GPIOs, keine Positionen auf der Stiftleiste.

| Board | Flash | PlatformIO | RX am ESP | TX am ESP |
| --- | --- | --- | --- | --- |
| [ESP32-WROOM](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) | 4 MB | `esp32` | GPIO16 | GPIO17 |
| [ESP32-S3-DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) | 8 MB | `esp32s3` | GPIO18 | GPIO17 |
| [ESP32-C3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html) | 4 MB | `esp32c3` | GPIO3 | GPIO10 |

- Die Firmware nutzt UART1 für das Modem. Halte die Konsole, USB, Flash, PSRAM und bereits belegte GPIOs frei. Beim ESP32-WROVER sind GPIO16 und GPIO17 intern belegt.
- Auf dem C3 lässt die Firmware GPIO0, 1, 3, 4, 5, 6, 7 und 10 zu. Damit bleiben [Boot-Pins, Flash, USB](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html), die RGB-LED und UART0 frei.
- Versorge das Entwicklungsboard beispielsweise über USB. Wähle einen **MAX3232** für 3,3 V und mindestens 115200 Baud. Ein 5-V-MAX232 oder ein reiner USB-UART-Adapter ist dafür ungeeignet.

## 2. HW-027 ausrichten

Lege die Platine mit den **Kondensatoren nach oben** und dem lesbaren Aufdruck **RS232 ↔ TTL** an der Unterkante vor dich. Links liegt die Comfort, rechts der ESP32. Das Bild zeigt eine beschriftete Darstellung dieser Modulvariante.

![HW-027 von der Kondensatorseite mit Anschlussleitungen zu Comfort und ESP32](max3232-hw-027.png)

> [!IMPORTANT]
> Die beiden Seiten dieser [HW-027-Ausführung](https://deskthority.net/viewtopic.php?t=7020) nutzen **getrennte Datenkanäle**. Löte alle vier Datenleitungen an die flachen Pads auf der abgebildeten Seite. Die durchkontaktierten Anschlüsse sind für Versorgung und Masse. Prüfe bei abweichenden Modulen die Belegung vor dem Anschluss.

### Lötpads von oben nach unten

| Reihe im Bild | Links am HW-027 · RS232 | Rechts am HW-027 · 3,3-V-Logik |
| --- | --- | --- |
| 1 | `←` Ausgang an **RxD** der Comfort | `−` an **GND** des ESP32 |
| 2 | `→` Eingang von **TxD** der Comfort | `+` an **3V3** des ESP32 |
| 3 | `+` **frei lassen** (NC) | `←` Eingang von **TX** des ESP32 |
| 4 | `−` an **GND** der Comfort | `→` Ausgang an **RX** des ESP32 |

**NC** bedeutet hier „keine Leitung anschließen“. Das linke Plus-Pad ist intern mit der Versorgung verbunden. Es kann im Betrieb 3,3 V führen. Isoliere es. Die Klemme **RS** an der Comfort bleibt ebenfalls frei. Verbinde sie keinesfalls mit dem Plus-Pad.

Die Farben in der Abbildung kennzeichnen Signalwege. Für die Anschlussleitung sind die **Klemmenbezeichnungen** maßgeblich. Das [KESSEL-Installationsblatt](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=2) zeigt mehrere Aderfarben je nach Kabelvariante.

## 3. Schaltplan und Kontrolle

![Schaltplan mit Signalrichtung, MAX3232-Pinnummern, Versorgung und gemeinsamer Masse](max3232-schematic.svg)

Die Zahlen im Schaltplan sind die **IC-Pins des MAX3232**. Das Modul enthält bereits die Kondensatoren der Ladungspumpe. Die Anordnung im Schaltplan folgt dem Signalfluss, die Lage der Lötpads zeigt das Bild darüber.

Prüfe am spannungsfreien, abgetrennten Modul bei Bedarf den Durchgang von den Pads zum IC. Orientiere dich am [MAX3232-Datenblatt, Seite 12](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX3222-MAX3241.pdf#page=12). Diese Zuordnung gilt für Kanal 1.

| Signalweg | Eingang am IC | Ausgang am IC |
| --- | --- | --- |
| ESP32 TX → Comfort RxD | T1IN · Pin 11 | T1OUT · Pin 14 |
| Comfort TxD → ESP32 RX | R1IN · Pin 13 | R1OUT · Pin 12 |

Beide Masseanschlüsse führen zu Pin 15, die Plus-Pads zu Pin 16. Der Wandler teilt die Signalmasse von Comfort und ESP32 und bietet keine galvanische Trennung. Bei abweichender Belegung die Platine erst nach Klärung anschließen.

## 4. Optionales Ethernet über W5500

Für WLAN entfällt das Ethernet-Modul. Für Ethernet wähle ein W5500-Modul mit 3,3-V-Logik und beachte dessen Angaben zur Versorgung. Verbinde zusätzlich zur gemeinsamen Masse **SCK, MISO, MOSI, CS, INT und RST** mit sechs freien GPIOs. Trage die Nummern unter **Einstellungen → Netzwerk** ein. Der ESP32 verwendet für den W5500 8 MHz SPI-Takt.

Beim C3 bleiben neben dem UART-Beispiel genau sechs freigegebene Pins. Eine mögliche Belegung ist SCK 4, MISO 5, MOSI 6, CS 7, INT 1 und RST 0. Damit sind alle acht freigegebenen GPIOs belegt. Für zusätzliche Status-LEDs oder eine separate Pegelwandlerfreigabe bleibt kein Pin übrig.

## 5. In Betrieb nehmen

1. Prüfe die Orientierung, beide Masseanschlüsse und die Versorgung. Stelle sicher, dass keine Lötbrücken zwischen benachbarten Pads bestehen.
2. Lass das Schaltgerät gemäß seiner Anleitung wieder in Betrieb nehmen. Richte den ESP32 nach der [Erstinstallation](../README_DE.md#inbetriebnahme) ein.
3. Trage unter **Einstellungen → Gerät → GPIO-Zuweisung** die Pins für RX und TX ein. Speichere und starte den ESP32 neu.
4. Wähle an der Comfort [GSM-Modem und SMS-Ziel](../README_DE.md#comfort-einrichten). Bei eingehenden Befehlen zeigt das Dashboard **Modem aktiv**. Unter **System** kannst du den Wechsel von 9600 auf 115200 Baud und die seriellen Fehler prüfen.

**Modem aktiv** bedeutet, dass der ESP32 in den letzten drei Minuten AT-Befehle empfangen hat. Ob auch die Rückrichtung funktioniert, lässt sich an einem vollständigen Dialog und einer von der Comfort erfolgreich übergebenen Meldung prüfen. Die Pinbeispiele sind noch nicht am realen Aufbau erprobt.
