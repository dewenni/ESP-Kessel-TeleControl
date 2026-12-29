# Hardware and wiring

[🇩🇪 Deutsche Anleitung](hardware_DE.md) · [Back to the README](../README.md#hardware-and-wiring)

The **Staufix FKA Comfort (230 V)** needs an ESP32 board, an RS232 transceiver and three wires to the **MODEM** port. The ESP32 supplies 3.3 V to the transceiver. It does not power the controller. Leave the separate RS485 port free.

> [!WARNING]
> Only a qualified electrician should work inside the controller. Disconnect mains and battery power as directed in the [Comfort manual](https://assets.kessel.de/man/orig/016-003_1379.pdf#page=32). Disconnect the ESP32 from USB and all other power sources before wiring. RS232 voltage levels can damage ESP32 GPIOs. Always use a suitable transceiver.

## 1. Choose a board and pins

These are **example** UART assignments. RX and TX both default to `-1`. Enter the GPIO numbers you actually wired in the WebUI. GPIO numbers refer to the chip signals, not physical header positions.

| Board | Flash | PlatformIO | ESP RX | ESP TX |
| --- | --- | --- | --- | --- |
| [ESP32-WROOM](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) | 4 MB | `esp32` | GPIO16 | GPIO17 |
| [ESP32-S3-DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) | 8 MB | `esp32s3` | GPIO18 | GPIO17 |
| [ESP32-C3-DevKitM-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html) | 4 MB | `esp32c3` | GPIO3 | GPIO10 |

- The firmware uses UART1 for the modem. Avoid pins used by the console, USB, flash, PSRAM or other peripherals. ESP32-WROVER modules use GPIO16 and GPIO17 internally.
- The C3 firmware allows GPIO0, 1, 3, 4, 5, 6, 7 and 10. This leaves [strapping pins, flash, USB](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html), the RGB LED and UART0 free.
- You can power the development board via USB. Choose a **MAX3232** module rated for 3.3 V and at least 115200 baud. A 5 V MAX232 or a USB-to-UART adapter alone is unsuitable.

## 2. Orient the HW-027

Place the board **capacitor side up**, with **RS232 ↔ TTL** readable along the bottom edge. The Comfort controller connects on the left and the ESP32 on the right. The illustration shows this particular module layout.

![Capacitor side of the HW-027 with Comfort and ESP32 wiring](max3232-hw-027.png)

> [!IMPORTANT]
> The two faces of this [HW-027 variant](https://deskthority.net/viewtopic.php?t=7020) use **separate data channels**. Solder all four signal wires to the flat pads on the side shown. The plated through holes carry power and ground. Verify the pinout before connecting a different board revision.

### Solder pads from top to bottom

| Row in the picture | Left side · RS232 | Right side · 3.3 V logic |
| --- | --- | --- |
| 1 | `←` Output to Comfort **RxD** | `−` to ESP32 **GND** |
| 2 | `→` Input from Comfort **TxD** | `+` to ESP32 **3V3** |
| 3 | `+` **Leave open** (NC) | `←` Input from ESP32 **TX** |
| 4 | `−` to Comfort **GND** | `→` Output to ESP32 **RX** |

**NC** means to leave the pad unwired. The left positive pad connects internally to the supply and can carry 3.3 V in operation. Insulate it. Leave the Comfort **RS** terminal open as well. Never connect it to the positive pad.

The colours in the illustration identify signal paths. Follow the **terminal labels** on the controller. The [KESSEL installation sheet](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=6) lists several wire colour schemes depending on the cable.

## 3. Schematic and checks

![Circuit diagram with signal direction, MAX3232 pin numbers, supply and common ground](max3232-schematic.svg)

The numbers in the schematic refer to the **MAX3232 IC pins**. The module already includes the charge pump capacitors. The schematic follows signal flow. Use the picture above to locate the solder pads.

If necessary, check continuity between the pads and the chip with the module disconnected and unpowered. Refer to the [MAX3232 data sheet, page 12](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX3222-MAX3241.pdf#page=12). The following connections use channel 1.

| Signal path | IC input | IC output |
| --- | --- | --- |
| ESP32 TX → Comfort RxD | T1IN · pin 11 | T1OUT · pin 14 |
| Comfort TxD → ESP32 RX | R1IN · pin 13 | R1OUT · pin 12 |

Both grounds connect to pin 15 and the positive pads to pin 16. The transceiver shares a common signal ground between the controller and ESP32. It provides no galvanic isolation. Resolve any pinout discrepancies before connecting the module.

## 4. Optional W5500 Ethernet

Skip the Ethernet module when using Wi-Fi alone. For Ethernet, select a W5500 module with 3.3 V logic and follow its supply specifications. In addition to common ground, connect **SCK, MISO, MOSI, CS, INT and RST** to six free GPIOs. Enter the pin numbers under **Settings → Network**. The ESP32 uses an 8 MHz SPI clock for the W5500.

The C3 UART example leaves exactly six available GPIOs. One possible assignment is SCK 4, MISO 5, MOSI 6, CS 7, INT 1 and RST 0. This uses all eight available pins, leaving none for extra status LEDs or a separate level shifter enable pin.

## 5. Bring the system online

1. Check the orientation, both ground connections and the supply. Look for solder bridges between adjacent pads.
2. Have the controller put back into service according to its manual. Follow the [ESP32 setup instructions](../README.md#getting-started).
3. Under **Settings → Device → GPIO-Settings**, enter the RX and TX pins. Save and restart the ESP32.
4. Configure the [GSM modem and SMS destination](../README.md#configure-the-comfort-controller) on the controller. The dashboard shows **Modem active** when commands arrive. Check **System** for the switch from 9600 to 115200 baud and for serial errors.

**Modem active** means the ESP32 received AT commands within the last three minutes. To verify the return path, check for a completed exchange and successful message submission by the controller. The example pin assignments have yet to be verified on physical hardware.
