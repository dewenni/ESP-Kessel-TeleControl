<div align="center">
<img src="Doc/ESP-Kessel-TeleControl-Logo.svg" width="100" height="100" alt="ESP-Kessel-TeleControl">

# ESP-Kessel-TeleControl

**Receive KESSEL messages on an ESP32 and view them in your browser**

[🇩🇪 Deutsche Anleitung](README_DE.md) · [WebUI demo](https://dewenni.github.io/ESP-Kessel-TeleControl/) · [Getting started](#getting-started) · [MQTT](#mqtt) · [ioBroker](#iobroker) · [Home Assistant](#home-assistant) · [Pushover](#pushover)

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

[![Support this project on GitHub Sponsors](Doc/github-sponsors.png)](https://github.com/sponsors/dewenni)

I develop and maintain this project in my spare time. If you find it useful, consider supporting my work through [GitHub Sponsors](https://github.com/sponsors/dewenni). Every contribution is greatly appreciated!

</div>

-----

The ESP32 emulates the TeleControl modem on the **MODEM port** of a KESSEL Comfort control unit. The controller sends SMS messages to the modem as usual. The ESP32 stores them locally and displays them in its web interface. You can use it without a SIM card, cellular service or home automation system.

Enable **Pushover** to receive notifications on your phone while you are away. Use **MQTT** to integrate the messages into your home automation system or keep a longer history.

![Dashboard showing operating data, modem status and three alarms with the All filter selected](Doc/dashboard-en.png)

*WebUI demo with the All filter selected. The controller has yet to report the end of the latest backwater event. Both the power outage and the earlier backwater event have a local acknowledgement and a clearance from the controller.*

<details>
<summary>Mobile view with the same sample data</summary>

<img src="Doc/mobile-en.png" width="320" alt="Mobile dashboard with operating data, alarms and the latest SMS">

</details>

## Table of contents

- [Compatibility](#compatibility)
- [Hardware and wiring](#hardware-and-wiring)
- [Getting started](#getting-started)
- [WebUI](#webui)
  - [Dashboard](#dashboard) · [Messages](#messages) · [System](#system) · [Diagnostics](#diagnostics)
  - [Maintenance](#maintenance) · [Settings](#settings) · [Help](#help)
- [Acknowledging alarms](#acknowledging-alarms)
- [MQTT](#mqtt), [ioBroker](#iobroker), [Home Assistant](#home-assistant) and [Pushover](#pushover)
- [Updates and backups](#updates-and-backups)
- [Troubleshooting](#troubleshooting)

## Compatibility

KESSEL offers the [TeleControl modem 28792](https://www.kessel.de/produkte/artikeldetails/28792) for 230 V and 400 V Comfort controllers. The ESP32 requires a compatible MODEM port and AT command sequence. There is no model selection in the firmware.

| Controller | Status |
| --- | --- |
| Staufix FKA Comfort, 230 V | Bench tests confirmed AT communication and SMS reception on the ESP32-WROOM and ESP32-C3. A reply SMS silenced the buzzer (`201`) on the WROOM setup. Fault acknowledgement (`202`) and continuous operation remain unverified. |
| Other Comfort controllers with TeleControl | Compatibility may vary by model and firmware version. No other models have been verified. |
| Connect Pro with LTE module 72300 | Uses a different interface and is unsupported. |

> [!IMPORTANT]
> The dashboard reflects messages received from the controller. Check the Comfort unit directly if a fault occurs. An empty alarm timeline does not establish that the system is operating normally.

## Hardware and wiring

- **ESP32** (4 MB flash), **ESP32-S3** (8 MB) or **ESP32-C3** (4 MB) with USB power
- **MAX3232 module** rated for 3.3 V and 115200 baud, such as the **HW-027**
- Three wires to the controller (**TxD, RxD, GND**) and four to the ESP32 (**TX, RX, 3V3, GND**)
- Wi-Fi or an optional **W5500** Ethernet module

**[Wiring instructions, GPIO examples and schematic](Doc/hardware.md)**

> [!WARNING]
> Only a qualified electrician should work inside the controller. Never connect RS232 directly to ESP32 GPIOs.

<img src="Doc/fka_comfort.jpeg" width="800" alt="Open Staufix FKA Comfort controller with display, orange MODEM terminal and connected module inside the cover">

*Staufix FKA Comfort running firmware 1.7.01. Three wires run from the orange MODEM terminal at the bottom right of the circuit board to the module inside the cover.*

<details>
<summary>Show the wiring example for the HW-027 MAX3232 module</summary>

<img src="Doc/max3232-hw-027.png" alt="HW-027 between KESSEL MODEM and ESP32, capacitor side up" width="500">

Use the capacitor side of the HW-027 shown here. Leave the left positive pad (**NC**) and the Comfort **RS** terminal open.

</details>

## Getting started

### Install the firmware with PlatformIO

Open the project folder in VS Code with PlatformIO. Pick the environment for your board from [platformio.ini](platformio.ini) and run **one** of the commands below in the project folder.

| Board profile | USB upload command |
| --- | --- |
| ESP32 · `upesy_wroom` | `pio run -e esp32 -t upload` |
| ESP32-S3 · `esp32-s3-devkitc-1` | `pio run -e esp32s3 -t upload` |
| ESP32-C3 SuperMini · `nologo_esp32c3_super_mini` | `pio run -e esp32c3 -t upload` |

The firmware includes the WebUI. No separate filesystem upload is required. To build all three profiles without uploading, run `pio run -e esp32 -e esp32s3 -e esp32c3`. See [Builds and publishing](.github/BUILDING.md) for the output files and workflow checks.

### First boot

1. Join the **ESP-Kessel-TeleControl** Wi-Fi network and open [192.168.4.1](http://192.168.4.1/).
2. Sign in to setup mode with `admin` and `kessel-setup!`.
3. Configure Wi-Fi or enable Ethernet under **Settings → Network**. A W5500 allows you to use Ethernet without Wi-Fi credentials.
4. Under **Settings → Device → GPIO-Settings**, assign RX and TX to match your [wiring](Doc/hardware.md). For the W5500, also enter the SPI, interrupt and reset pins here.
5. Configure NTP under **General → Date & time**. Under **Access & security**, enter your own credentials and enable WebUI login. Anyone with access to the WebUI can request an acknowledgement on the controller.
6. Select **Restart ESP** and confirm the restart. The ESP32 saves the settings and applies the pin assignments at startup. Open the IP address shown by your router. The default hostname is `ESP-Kessel-TeleControl`.

**Return to setup mode** – With the ESP32 running, briefly press the reset button five times. Let it start up between presses, keeping each interval under five seconds. The configuration is preserved. Reconnect to the setup Wi-Fi network as in step 1.

### Configure the Comfort controller

On the controller, open **Settings → Communication** and enter access code `1000`. Choose a unique station name. Enter a phone number including the country code under **Own number**. Select **GSM modem**, enter a number for **SMS destination 1** and enable the message types you want to receive.

The numbers are part of the [Comfort modem configuration](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=6). The ESP32 does not send SMS messages over a cellular network. When the Comfort unit sends AT commands, the dashboard shows **Modem active**. The ESP32 detects the baud rate automatically (9600 or 115200 baud).

**Function test** – Enable **Events** for **SMS destination 1**. On the controller, select **Maintenance → Manual operation → Communication → Test message**. Check **Dashboard → Operating data** for the station name, updated reception time and counters.

## WebUI

[Open the WebUI demo](https://dewenni.github.io/ESP-Kessel-TeleControl/) · [Wokwi simulation](simulation/README.md#english)

The WebUI screenshots show the demo with sample data. Try filtering alarms, downloading messages as CSV or looking up a code. Device actions such as acknowledgements, deletion and firmware updates are disabled. Use the Wokwi simulation to try the modem dialogue and acknowledgements without hardware.

To switch to English, open **Einstellungen → Allgemein → Sprache** and select **Englisch**. Incoming messages keep the controller’s original language, which is German in the demo.

### Dashboard

The dashboard shows the modem status and operating data at the top. The **Alarms** section opens with **Unacknowledged** selected. Switch to **Acknowledged** or **All** to change the view.

The counters cover all alarms in up to **100 stored SMS messages**. One SMS can contain multiple events. The timeline shows the five most recent alarms per status, grouped by the ESP32’s local date. When you confirm an alarm locally, the next older entry takes its place.

Change the **Installation name** under **Settings → Device** to customise the dashboard title. The station name in the SMS stays the same. The ESP32 uses it to match alarms with clearance messages.

**Operating data** shows the station’s latest complete report with its reception time and SMS ID. On the FKA Comfort, set the status SMS interval under **Settings → Communication → [3.9.10](https://assets.kessel.de/man/orig/016-004_1382.pdf#page=13)**. You can also request the counters manually by sending a test message.

After six minutes, **Mains operation** includes an estimate in steps of 0.1 h. The ESP32 counts from receipt of the report and pauses between power loss (`019`) and restoration (`042`). Messages can arrive after the actual events. Each new report replaces the estimate. After a restart, a modem timeout or a missing report timestamp, only the reported value is shown. The ESP32 stores the latest complete operating report separately across restarts. Even hourly reports take up no space in the event history.

### Messages

Each row shows one event with its reception time, SMS ID, station, code and text. Events from the same SMS share the same timestamp and ID and appear in their original order.

In the demo, SMS `#0043` contains two events. **All messages** shows both `E:074` (backwater detected) and `E:073` (flap closed). Select **Alarms only** to keep just `E:074` from that SMS. The preceding SMS, `#0042`, contains the operating report and appears on the dashboard.

<details>
<summary>Show messages, filters, CSV download and deletion</summary>

![Message history with two events from SMS #0043 and six other entries](Doc/messages-en.png)

</details>

If the same code and text occur twice in one SMS, for example `E:010(Logbuch gelesen)`, the list shows them once. Events from separate messages stay separate even if their timestamps match. The list flags unknown codes and incomplete messages.

- **Download CSV** exports the visible rows as a UTF-8 file. Select **All messages** first to save the entire history. The English interface uses commas as column separators and the German interface uses semicolons.
- **Delete messages** asks for confirmation before clearing **the entire local history**, even with a filter active. This also removes unacknowledged alarms and pending deliveries for these messages. Operating data and settings are preserved. The ESP32 sends no acknowledgement to the controller. If another message arrives before deletion, review the updated history and confirm again.

The ESP32 stores the history in LittleFS. When upgrading from older firmware, it imports existing SMS messages from NVS and removes the old entries only after writing and verifying the new files. Older firmware cannot read the new history.

<details>
<summary>Which messages count as alarms?</summary>

The firmware classifies 77 of the 127 distinct [TeleControl IDs](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=7) as faults or warnings. The dashboard, message filter, Pushover and the MQTT `alarm` field all use the same [classification](src/kesselProtocol.cpp).

| Category | Alarm IDs |
| --- | --- |
| Power, temperature, monitoring, level and logbook | 019–022, 025, 027–028, 031, 039–041, 043 |
| Pumps and motors | 051–067 |
| Backwater and flap | 071–072, 074–075, 077 |
| Sensors | 091–097 |
| SonicControl including early warnings | 113–120 |
| Communication and LoRa | 131–133, 152 |
| Actuators and E1/E2 expansion units | 251–252, 301–322 |

Other IDs, including unknown ones, remain visible as information. The original code `000` is preserved. Help lists both meanings of `351` from the KESSEL table.

</details>

### System

**KESSEL modem (RS232)** shows the baud rate, bytes sent and received, serial errors and message storage usage. In the demo, six stored SMS messages produce eight rows on the **Messages** page. A separate counter tracks messages overwritten since startup while awaiting delivery.

Check the current Wi-Fi, Ethernet and MQTT connection states when troubleshooting. The last MQTT error remains visible after a successful reconnection. This page also lists the firmware version, uptime, restart reason and free memory.

<details>
<summary>Show connection status and memory usage</summary>

![System page with Wi-Fi, Ethernet, MQTT, RS232 counters and six of 100 SMS slots in use](Doc/system-en.png)

</details>

### Diagnostics

The **System log** and **Modem diagnostics** tabs show two views of the same RAM log, which holds up to 150 entries. The modem view filters for lines tagged `KESSEL` and shows modem status, baud rate, RX and TX traffic, and serial errors. Both tabs use the same **Log level** setting, including **Off**. Pausing the log or changing its level keeps existing entries. A restart or **Clear** does. Clear is available in **System log** only. Stored KESSEL messages remain available separately under **Messages**.

<details>
<summary>Show the System log tab</summary>

![System log tab showing Wi-Fi and MQTT connections and the three most recent SMS IDs](Doc/logger-en.png)

</details>

For new AT details, select **Debug** under **Log level**. Changing tabs does not change the level. `RX` is traffic from the controller and `TX` is the ESP32’s reply. The baud rate refers to the modem port. `Idle probe` indicates automatic baud detection, and `SMS stored` confirms that the ESP32 saved a message. The AT trace omits phone numbers, PINs and SMS content. Lines tagged `KESSEL` also appear in the serial monitor at 115200 baud.

<details>
<summary>Show modem diagnostics with AT traffic</summary>

![Modem status, baud rate, traffic counters and filtered KESSEL log](Doc/modem-en.png)

</details>

The **Crash diagnostics** tab provides saved crash details, download and delete actions. Access to these actions requires the service password.

### Maintenance

Install firmware from a local file or directly from GitHub. Under **Configuration**, you can export settings to a file or keep a backup on the ESP32. The page also has a separately confirmed ESP restart. After you change network or GPIO settings, **Restart ESP** also appears under **Settings**. See [Updates and backups](#updates-and-backups) for the steps and file names.

<details>
<summary>Show firmware updates, configuration and restart</summary>

![Maintenance page with local and GitHub firmware updates, configuration import and export, and on-device backups](Doc/tools-en.png)

</details>

### Settings

| Section | What you can configure |
| --- | --- |
| General | Language, NTP server and time zone |
| Network | Wi-Fi, hostname, IP settings and Ethernet (W5500) |
| Integrations | MQTT, Home Assistant and Pushover |
| Device | Installation name and pin assignments for the modem, LEDs and W5500 |
| Access & security | WebUI login and a separate service password for Arduino OTA and crash diagnostics |

The example uses GPIO 16 for RX and GPIO 17 for TX. Follow the [pin assignments for your board](Doc/hardware.md). Use `-1` to leave a pin unassigned. The ESP32 saves changes automatically. New pin assignments take effect after a restart.

<details>
<summary>Show device settings and pin assignments</summary>

![GPIO settings for the KESSEL modem, status LEDs and optional W5500](Doc/settings-en.png)

</details>

### Help

Help covers wiring, the function test and Home Assistant, and links to the original manuals. Under **Message IDs**, filter by category or search by code or message text. Try `74`, `074`, `E:074` or `backwater` to find “Backwater detected”. The table covers multiple KESSEL controllers.

<details>
<summary>Show the search for E:074 in Help</summary>

![Search result for E:074 in the Backwater and flap category](Doc/help-en.png)

</details>

## Acknowledging alarms

| Action or message | Effect |
| --- | --- |
| **Confirm locally** | Marks a single event as acknowledged for all browsers. The ESP32 remembers this until the SMS is overwritten. It leaves the Comfort unit and message delivery unchanged. |
| **Acknowledge on Comfort** | After confirmation, the ESP32 prepares a virtual reply SMS for the displayed station. The reply may acknowledge several faults. The local counter stays the same. |
| **Cleared** | The same station reported the end of a condition. The ESP32 pairs power failure (`019`) with `042` and backwater (`074`) with `083`. |

When the controller detects backwater, it sends `074`. Confirming it locally moves the event to **Acknowledged**. The dashboard adds the clearance time only when the controller sends `083`. A clearance can also arrive before you acknowledge the event locally.

### Reading the Comfort response

Check the station name before sending a reply. The [SMS acknowledgement](https://assets.kessel.de/man/orig/434-033e_2145.pdf#page=7) applies to the whole station. You cannot select an individual fault.

1. **Acknowledgement requested** means the reply is waiting for the controller to collect it.
2. **Reply SMS sent** confirms transmission over the serial port. The controller has yet to confirm the result.
3. **Buzzer silenced (`201`)** confirms only that the audible alarm stopped. **Fault acknowledged (`202`)** confirms a fault acknowledgement. The underlying fault may still be present.

The controller has two minutes to collect the reply and another two minutes to respond. If only `201` arrives, the status remains visible with a note that `202` was missing. Late responses appear under **Messages**. The ESP32 does not retry the request automatically.

After a restart or a new modem session, the ESP32 needs a new alarm SMS with a station name and valid destination. A new alarm SMS replaces the current request. A station change before collection cancels a pending reply.

## MQTT

Enable MQTT under **Settings → Integrations**. Enter the broker, port and credentials if required. With the default base topic, subscribe to `esp-kessel-telecontrol/sms` to receive one JSON message per SMS at **QoS 1**.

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

`sequence` is the local SMS number. `received_at` contains Unix time in seconds (UTC) or `null` if the ESP32 clock was unset at reception. `text` preserves the original SMS. The `events` array contains each distinct code and text pair once and decodes German GSM characters. `index` is the zero-based position among the recognised events in the original SMS. Skipped duplicates can leave gaps. Treat `event_id` as a string to preserve leading zeros.

Unknown codes carry an `unknown` flag on the event. Incomplete messages carry an `incomplete` flag on the SMS. A complete operating report adds a `statistics` object with `mains_hours`, `outage_hours`, `backwater_hours`, `backwater_count` and `flap_count`.

## ioBroker

In the ESP WebUI, go to **Settings → Integrations** and enable **MQTT**, then **Home Assistant**. The ESP32 only publishes the status summary on `esp-kessel-telecontrol/ha/state` when the second option is enabled. You can use this feature without installing Home Assistant.

**Split JSON into states**

Connect the [mqtt-client adapter](https://github.com/iobroker-community-adapters/ioBroker.mqtt-client#split-json-into-states-for-topics) version **4.1.0** or later to the same broker as the ESP32. If you use a custom base topic, replace `esp-kessel-telecontrol` in both fields.

| Setting | Value |
| --- | --- |
| subscriptions | `esp-kessel-telecontrol/#` |
| split JSON into states for topics | `esp-kessel-telecontrol/sms, esp-kessel-telecontrol/ha/state` |

After the next operating report, each value in `statistics`, such as `flap_count` (flap cycles), is available as a separate state without a script. The `events` array remains JSON text.

**Trigger notifications**

The broker retains the latest message on `ha/state`. Trigger a notification when `backwater` or `power_failure` changes to `ON`. `OFF` means the controller reported that the condition cleared. A value of `null` means the state is unknown. The `alarm` field stays `ON` while at least one alarm awaits local acknowledgement. Messages on `sms` may arrive late or more than once after a connection loss.

**Filter out discovery topics**

If you use the [mqtt adapter](https://github.com/ioBroker/ioBroker.mqtt) as your broker and want to avoid creating states for discovery messages, enter `homeassistant/#` under **Ignored Topics**. This filter applies to all devices using that discovery prefix. Leave it out if Home Assistant needs to discover devices on the same broker.

## Home Assistant

1. Connect the ESP32 and the [Home Assistant MQTT integration](https://www.home-assistant.io/integrations/mqtt/) to the same broker. Use a distinct MQTT base topic and hostname for each ESP32.
2. Enable discovery under **Settings → Integrations → Home Assistant**. Match the discovery prefix configured in Home Assistant (default `homeassistant`) and choose a device name.
3. Open **Settings → Devices & services → MQTT** in Home Assistant. The ESP32 appears as one device with 17 entities. Renaming it preserves its device identifier.

![Home Assistant showing a power failure, cleared backwater and six unacknowledged alarms](Doc/home-assistant.png)

*In this Wokwi example, the station has already reported that the backwater ended (`083`), so “Rückstau gemeldet” shows “OK”. The count of six includes all stored alarm events still awaiting local acknowledgement. Both screenshots show Home Assistant in German.*

<details>
<summary>Show events and diagnostics in Home Assistant</summary>

<img src="Doc/home-assistant-diagnostics.png" width="400" alt="Home Assistant showing an alarm event, recent AT traffic and an online ESP">

“ESP erreichbar” shows whether the ESP is connected to the MQTT broker. “AT-Dialog aktiv” indicates recent RS232 communication from the Comfort controller.

</details>

| Entities | Meaning |
| --- | --- |
| Unacknowledged alarms, unacknowledged alarm | Count of locally unacknowledged alarms in the message history and a binary sensor indicating whether any remain. |
| Backwater reported, power failure reported | Each follows the most recent matching report from the station in the latest SMS. Codes `074` and `019` set the respective states, while `083` and `042` clear them. Without a station name or matching report, the state is unknown. |
| Station, last message, last message ID, last received | For multiple codes, the sensors show the final code and its text. The timestamp is unknown if the clock was unset at reception. |
| Comfort acknowledgement | Tracks the reply SMS. Code `201` confirms only that the buzzer was silenced. Use the WebUI to acknowledge alarms. |
| New message | One event for each distinct code and text pair in an SMS with type `alarm`, `info` or `clear`. An SMS without a recognised code produces one informational event. |
| Diagnostics | ESP connectivity, AT traffic, serial errors, lost deliveries, firmware version, network and IP address. |

**Automation example**

Send a notification when “Backwater reported” turns on. A local acknowledgement leaves that sensor unchanged. A separate alert can report prolonged loss of AT traffic while the ESP remains online. The AT sensor turns off after three minutes without AT traffic and back on at the next contact.

The broker retains the current state on `<base>/ha/state` and availability on `<base>/status`. Events on `<base>/ha/event` are live only. Use `sequence` and `index` to identify a code within its SMS. Replaying queued messages on `<base>/sms` does not generate fresh live events. Check the alarm count as well when recovering from an outage.

The ESP announces the device on connection and when it receives `online` on `<discovery prefix>/status`. To remove the device, disable Home Assistant in the WebUI while both the ESP and Home Assistant are connected to the broker. The integration is read-only.

## Pushover

Enter your [app token and user key](https://pushover.net/api) under **Settings → Integrations → Pushover**. Choose **Alarms** for faults and warnings or **Alarms + Info** for every SMS, including unknown codes. HTTPS delivery requires the ESP32 clock to be set correctly.

Each selected SMS produces one notification. The title shows the station name and the category **🔴 Alarm**, **ℹ️ Info** or **ℹ️ Operating statistics**. If any event is an alarm, the title says “Alarm” and the message still includes the other events from that SMS.

```text
🔴 KESSEL · RUECKSTAU · Alarm
E:072  Motorfehler
E:074  Rückstau erkannt

2026-12-29 18:16:06 · SMS #0015
```

Each distinct event or operating counter gets its own line. The footer shows the ESP32’s local reception time and the same SMS ID as the WebUI. If the clock was unset at reception, only the SMS ID appears. Manual tests from the WebUI still use the hostname and your test text.

### During a network outage

The ESP32 confirms receipt to the Comfort unit only after saving the SMS locally. It retries pending deliveries when connectivity returns, provided the service was enabled at reception, remains enabled and the SMS is still in storage. A restart or lost connection can result in duplicate deliveries. Each new operating report replaces the previous one even if its delivery is pending.

At **100 SMS messages**, the ESP protects unacknowledged alarms and their matching clearances. It replaces the oldest eligible message with no pending deliveries first, then the oldest eligible message still awaiting delivery. If all slots are protected, **System** shows **Full** and the ESP returns `+CMS ERROR: 500` for new event messages. Review the outstanding alarms and acknowledge them locally as appropriate.

## Updates and backups

Select the version number to read the release notes. When you open the WebUI, your browser checks GitHub directly for the latest public release and caches the result locally for six hours. **Check again** refreshes it immediately. An amber dot appears only when a newer version is available. **Go to maintenance** opens the Maintenance page, where you can start the installation yourself.

Use **Maintenance → Configuration** to export or import the current settings as `config.json`. **Create backup** saves a separate copy on the ESP32 as `config_backup.json`. **Restore backup** replaces the current settings and restarts the ESP32. Keep both files private. Save the message history separately under [Messages → Download CSV](#messages).

**From GitHub** – Select **Maintenance → From GitHub → Check GitHub version**. The ESP32 itself needs internet access for this check. It offers installation if the latest public release has a different version and includes the matching OTA image for its chip. Older versions carry a downgrade warning. Confirm installation, then confirm the restart once the firmware has been written.

**Local file** – Under **Maintenance → Local file**, select the `*_ota_*.bin` file for your board profile from [Releases](https://github.com/dewenni/ESP-Kessel-TeleControl/releases) or the local `release/` folder. An example for the ESP32-C3 is `esp32c3_kessel_telecontrol_ota_v0.2.0.bin`. You can also use `.pio/build/<profile>/firmware.bin`. Select **Install file**. Reserve `*_flash_*.bin` for initial installation over USB.

Keep the ESP32 powered throughout the update. After the restart, verify the installed version under **System** and check **Dashboard** for the next AT contact.

When an older configuration lacks `kessel.name`, the firmware updates the original ESP-Kessel-FKA default hostname and MQTT base topic. Custom values and local acknowledgements are preserved.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| **Not configured** | Are RX and TX valid, different and unused by other peripherals? Restart the ESP32 after changing the pins. |
| **Waiting for AT traffic** | After startup, the ESP32 is waiting for the first AT command from the Comfort unit. |
| **Modem timeout** | No AT traffic for three minutes. Check the modem type, port and signal direction. The next contact restores **Modem active**. |
| **Modem active**, but no SMS | Check the SMS destination and enabled message types on the controller. Check storage availability under **System**. |
| `+CMS ERROR: 500` | Open [Diagnostics → Modem diagnostics](#diagnostics), set **Log level** to **Debug** and check the reason on the `RX` line. For `SMS store failed`, check storage under **System → KESSEL modem**. If it shows **Full**, review outstanding alarms. Other causes include `SMS empty`, `SMS invalid` and `SMS timeout`. |
| Crash details are unavailable | Check **Diagnostics → Crash diagnostics** for a saved report. Set the service password under **Settings → Access & security → Service access**. |
| **Acknowledge on Comfort** is missing | Check whether the ESP32 has received an alarm SMS with a station name and valid destination in the current modem session. |
| Messages appear locally but not on your phone | Check network connectivity, the ESP32 clock, Pushover credentials and the selected filter. |

-----

[MIT licence](LICENSE) · [Back to contents](#table-of-contents)
