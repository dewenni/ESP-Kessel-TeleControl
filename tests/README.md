# Host tests

The release and Pages workflows run the C++17 host tests with `python3 -B tests/run_tests.py` after `pio run -e esp32` has installed the ArduinoJson headers. You can also run the protocol and MQTT tests individually from the repository root.

```sh
c++ -std=c++17 -Iinclude tests/kessel_protocol.cpp src/kesselProtocol.cpp -o /tmp/kessel-protocol && /tmp/kessel-protocol
c++ -std=c++17 -Itests/host -Iinclude -I.pio/libdeps/esp32/ArduinoJson/src \
  tests/mqtt_discovery.cpp src/mqttDiscovery.cpp src/mqttCustom.cpp src/kesselProtocol.cpp \
  -o /tmp/kessel-mqtt && /tmp/kessel-mqtt
```

The first test exercises the modem protocol (including reply timing, baud rate recovery and the Comfort’s `AT^SPIC` query after `AT+CPIN?`), alarm history and debug trace. It checks that failed writes are reported and that the trace omits PINs, phone numbers and SMS content, including the acknowledgment reply. The MQTT test runs the publishing code with an in-memory message capture, a simulated clock and a mock SMS store. It checks discovery, identity, birth and reconnect, per-code events, local acknowledgements, station-specific reports, unknown states and removal. The SMS cases cover repeated logbook entries, flap events, German GSM characters, partial input and the five Comfort counters. They also check that grouping preserves acknowledgement positions and the order of alarm and clearance transitions. The MQTT capture verifies the raw SMS, grouped events, identical reception times across separate SMS messages and numeric statistics.

The runner builds `kessel_storage.cpp` with `KESSEL_STORAGE_DIR` set to the current directory and runs it in a temporary directory. It exercises the production storage code with mock NVS keys and host file operations. It covers both legacy record layouts, failed writes, restart during cleanup, stale delete requests, independent report replacement, delivery order, alarm and clearance retention, and full storage. Real LittleFS flash behavior, capacity and power loss on an ESP require a hardware test.

The modem and MQTT tests check that one-minute polls keep the RS232 sensor on, three minutes of silence trigger a timeout and the next AT command restores the connection. The protocol test also covers clock wraparound and invalid input.

The protocol test replays the dashboard counters with simulated uptime. It covers the six-minute steps, power loss and restoration, reports during an outage, a missing clock, an interrupted session, restart and station changes. It does not check the controller's transmission schedule.

The protocol test also checks Pushover event lines, deduplication and the German and English statistics formats. It does not exercise the HTTP client, title or timestamp. None of the tests connect to a controller, a broker, Home Assistant or Pushover.

The GitHub OTA test compiles the production release selector for ESP32, S3 and C3. A stand-in for ESP_Git_OTA supplies mixed release assets and records the selected firmware ID and progress callback. The test rejects mismatched chips, file types, versions and malformed tags. It checks that a missing asset clears the previous selection. HTTPS, flash writes and restart require a device test.

## Comfort bench comparison

The Staufix FKA Comfort 230 V was tested with two modem emulators. The UART trace records what the ESP queued for transmission. It cannot confirm what arrived at the controller.

| Setup | Observed exchange |
| --- | --- |
| USB-RS232 on macOS, 2026-12-23 | In `KESSEL_Modembetrieb_Neueinrichtung.log`, the Comfort switched from 9600 to 115200 baud after `AT+IPR=0`. All five `AT+CPIN?` queries were followed by `AT+CMGF`. Three SMS messages were captured. The separate acknowledgement test confirmed buzzer silence (`201`), with faults still displayed. |
| ESP32-C3 SuperMini, MAX3232, RX 7 / TX 6, 2026-12-28 | After reselecting GSM modem, the ESP saw `AT`, `ATE0`, `AT+IPR=0` and `ATE0` at 115200 baud. The Comfort sent `AT^SPIC` after `AT+CPIN?` and repeated this sequence a minute later. The ESP replied `^SPIC: 3` and `OK`. No `AT+CMGF` or `AT+CMGS` was observed in this run. |

To compare runs, enable Debug logging, note the Comfort communication status and trigger a test message with Events enabled for SMS destination 1. Compare both directions at 115200 8N1. The Mac script replied to `AT+CPIN?` with `\r\n+CPIN: READY\r\nOK\r\n` after about 40 ms. An extra blank line before `OK` did not restore SMS transfer on the ESP. Check for the SMS prompt, a completed message ending in Ctrl-Z, `SMS stored` and the matching entry in Messages. The host tests exercise the parser independently of the physical link.

### Passive RS232 capture on 2026-12-28

The UGREEN adapter monitored the Comfort RXD line at 115200 8N1 with pin 2 on RXD, pin 5 on GND and pin 3 disconnected. At 18:22 and 18:23 CET, the ESP TX counter increased by 88 bytes over two cycles (464 to 552). The adapter decoded 108 bytes. Each cycle contained the expected 44 reply bytes and 10 additional bytes.

| Comfort command from ESP log | Additional bytes before reply (hex), first two cycles | Reply decoded by UGREEN |
| --- | --- | --- |
| `ATE0` | `28 00` | `\r\nOK\r\n` |
| `AT+CPIN?` | `28 00 00 80 40` | `\r\n+CPIN: READY\r\nOK\r\n` |
| `AT^SPIC` | `28 00 00` | `\r\n^SPIC: 3\r\n\r\nOK\r\n` |

At 18:24, the adapter decoded 53 bytes. The extra bytes were `38 00`, `28 00 00 80 40` and `28 00`, respectively. The CPIN and SPIC replies arrived about 41 ms after their respective extra bytes, consistent with the firmware's 40 ms reply delay. These are host receive times. The capture cannot establish the source of the extra bytes or what the Comfort decoded. The parallel receiver also changes the load on the line.

### Direct UGREEN to MAX3232 test on 2026-12-28

With the Comfort disconnected, the Mac sent the three commands above, each terminated by CR, at 115200 8N1 through different, shorter test leads. Two initial `ATE0` probes went unanswered while the ESP was scanning at 9600 baud. The ESP logged one timeout during that search.

Once synchronized at 115200, the first three cycles returned exactly 132 bytes. Another 20 cycles at roughly 105 ms between commands returned exactly 880 bytes. The ESP counters for the latter run increased by 440 RX and 880 TX bytes with no further UART errors. All 69 replies matched the expected bytes. No extra bytes were seen. No SMS or acknowledgement was requested.

The direct test changed both the peer and the wiring and removed the parallel receiver. It does not isolate a single cause. The original cable was not tested separately.

### Comfort with shorter leads on 2026-12-28

The Comfort was reconnected to the MAX3232 with shorter leads and no parallel receiver. A test message was requested at the controller, which displayed `RS232-Fehler / Modem Err2`. From 18:36:36 to 18:39:25 CET the ESP recorded five cycles at 115200 baud. Each consisted of `ATE0`, `AT+CPIN?` and `AT^SPIC`. There was no `AT+CMGF`, `AT+CMGS` or stored SMS.

After the initial baud search the ESP counted 110 bytes received (842 to 952) and 220 bytes queued for transmission (1652 to 1872), exactly 22 and 44 bytes per cycle on average. The UART error count stayed at 3. Shortening the leads did not restore SMS transfer. No capture was made on the controller's RXD line in this run, so the earlier extra bytes cannot be confirmed or ruled out.

### Comfort factory reset on 2026-12-28

The operator reported no RS232 error on the display immediately after the reset and confirmed a configured SMS destination 1 with Events enabled. The ESP remained running (RX 7, TX 6). At 18:40:48–49 CET it logged `AT`, `ATE0`, `AT+IPR=0` and `ATE0` at 115200 baud. Four subsequent cycles started at 18:41:08, 18:42:08, 18:42:11 and 18:43:08, including two close together around the manual test request. Each ended at `AT^SPIC` following `AT+CPIN?`. No `AT+CMGF` or `AT+CMGS` was seen. The UART error count stayed at 3 and the message store was available with zero messages.

### Direct Comfort to Mac comparison on 2026-12-28

The Comfort was connected directly to the UGREEN USB-RS232 adapter, with the ESP and MAX3232 disconnected. Both runs joined an existing session at 115200 baud, 8N1. The operator triggered one test message per run and reported `RS232-Fehler / Modem Err2` both times.

| Modem on the Mac | Local capture (CET) | Message received |
| --- | --- | --- |
| Original Python `KESSEL_AT.py` modem | `KESSEL_Mac_Vergleich_20261228_184747.log` | 18:48:16, 88 bytes |
| Project `src/kesselProtocol.cpp` compiled unchanged for macOS | `KESSEL_Mac_CPP_20261228_185057.log` | 18:51:36, 88 bytes |

For the C++ run a temporary host adapter fed a synthetic `AT+IPR=0` to `KesselModem` offline to select 115200 baud. It discarded that reply, then passed actual serial bytes to `receive`, called `cyclic` using monotonic milliseconds and wrote replies to the UGREEN. The storage callback synced the SMS to a local file before returning success. Neither run queued an alarm acknowledgement.

Both modems returned `\r\n+CPIN: READY\r\nOK\r\n`. The Comfort continued with `AT+CMGF` and either `AT+CMGL` for polling or `AT+CMGS` for sending. It never queried `AT^SPIC`. Both captures contained identical operating statistics without an event code. The modems replied with `+CMGS: 1` and `OK`. The display alone did not establish whether the local transfer succeeded.

This verifies the C++ protocol handler with the real controller through the UGREEN. The ESP UART driver, task scheduling, MAX3232, original wiring and initial baud negotiation were outside this test. The cause of the different behaviour on the ESP remains open.

### Static MAX3232 output levels on 2026-12-28

The operator measured −6.08 V at the idle MAX3232 output without the Comfort and −5.45 V with the Comfort connected. A standalone SuperMini test image held TX (GPIO 6) high and low for five seconds each. At 3.3 V supply the Fluke readings on the RS232 output to Comfort RXD were **+5.25 V and −5.44 V**. The operator did not correlate the readings with the LED, so the test establishes both voltage levels only. It does not verify polarity relative to GPIO 6, edge timing or interference at 115200 baud. The previous application was restored and verified against its original image.

### Automatic CPIN timing test

[comfort_timing](comfort_timing/) is a standalone PlatformIO project for an isolated ESP32-C3 SuperMini bench. Use the existing 3.3 V MAX3232 on GPIO 6 (TX) and GPIO 7 (RX) with the Comfort already polling at 115200 baud, 8N1. See the [wiring and safety notes](../Doc/hardware.md). Keep a verified copy of the running application for restoration. The diagnostic image has no network or SMS store. It supplies an empty inbox, never acknowledges an alarm and rejects any send request with `+CMS ERROR: 500` before the message body. Do not use it to monitor a live installation.

Build from the repository root with `pio run -d tests/comfort_timing -e supermini-timing`. On this bench, use only the application image in `tests/comfort_timing/.pio/build/supermini-timing/firmware.bin` with the existing partition layout and active app slot. Capture USB serial at 115200. The test starts at boot, responds to incoming AT commands and runs one trial per `AT+CPIN?` query. No manual alarm or SMS is needed.

The test holds the 20 reply bytes constant. IDs 0 and 13 are controls (115200 baud, 40 ms delay, continuous transmission). IDs 1–4 insert a pause after each transmitted byte except the last. IDs 5–8 vary the response delay. IDs 9–12 temporarily change the UART rate only for the reply, then return to 115200. `start_us` and `tx_us` are software timings from command processing to the write and from the write to UART completion. `actual` is the UART driver readback. None of these measure electrical edges.

`SWEEP RESULT` gives the next command or a two-second timeout. `SPIC` is the observed failure path. `CMGF` indicates progress toward SMS handling and `CMGL` indicates an inbox poll. A `CMGS` request alone does not establish delivery. A non-control variant that progresses is automatically repeated once. After `SWEEP DONE` the responder uses the control timing until the original application is restored.

The optional second build, `pio run -d tests/comfort_timing -e supermini-control`, uses the same wiring. Load the app image from the `supermini-control` build directory for this test only. On each boot it replies normally to the first and third `AT+CPIN?` queries and deliberately skips the second one. A `SWEEP SILENT` line marks the omitted reply. This can cause a communication fault. During that trial `after_us` starts at the omitted reply.

#### Results with the Staufix FKA Comfort on 2026-12-28

The stand-alone build ran from 19:19 to 19:32 CET with no WiFi, web server or persistent storage. The next command was `AT^SPIC` in all 14 trials, including both controls. It arrived 110.5–112.6 ms after UART completion. No `AT+CMGF` or `AT+CMGS` was seen. Each non-control setting was tested once.

| IDs | Variable | Settings | Observation |
| --- | --- | --- | --- |
| 0, 13 | Reference | 115200 baud, 40 ms, no gaps | 1.77–1.78 ms to send the reply |
| 1–4 | Extra inter-byte delay | 100, 250, 500, 1000 µs | 4.12, 6.98, 11.70, 21.20 ms to send the reply |
| 5–8 | Reply delay | 0, 10, 20, 80 ms | USB log interval from ATE0 to SPIC shifted from 3126 to 3206 ms |
| 9–12 | Reply rate | 113000, 114000, 116000, 117000 baud | Four completed writes, all followed by SPIC |

In the reply / silence / reply control at 19:33–19:35 CET, the next `AT^SPIC` arrived 112.493 ms and 111.876 ms after the two normal writes. During silence the firmware reported `TIMEOUT` at 2 s. **Keep reading the subsequent RX lines.** The Comfort still sent `AT^SPIC` later. The host timestamps for `SWEEP SILENT` and `SWEEP RX SPIC` were 19:34:11.379 and 19:34:21.557. The 10.178 s log interval includes the approximately 40 ms delay for replying to SPIC before logging it.

This comparison shows that the Comfort responds to activity on the ESP transmit path. It does not show which CPIN bytes the Comfort decoded. A simple TX/RX swap is inconsistent with the observed command stream and timing response. The original application was restored and its flash contents verified.

### ESP32-WROOM and D-Sub MAX3232 on 2026-12-28

The WebUI initially showed RX 17 / TX 16, increasing RX and error counters, zero TX bytes and no valid AT command. The operator changed only the GPIO assignment on this setup. With **RX 16 / TX 17** and the same D-Sub cable, the first message was stored at 20:14:59 CET. The WebUI returned an exact match for all 88 bytes of the operating statistics message, with 115200 baud, zero UART errors and no alarm codes. Debug tracing was off during this initial transfer.

The operator reported a 5 V module supply. This observation does not validate the TTL voltage at the ESP input. Use a 3.3 V supply on this 3.3 V-compatible adapter for direct GPIO connections. This run establishes reception on the WROOM setup only. The SuperMini with the HW-027 had a different failure mode after valid AT commands.

#### Motor alarms and SMS acknowledgement on the WROOM

The WebUI history contained eight SMS through 20:25:11 CET, including three separate motor faults (`072`). The first two were acknowledged locally. For the first Comfort acknowledgement, `004` arrived at 20:21:11, before the reply was sent at 20:21:14. It cannot confirm that reply. The next motor fault started a new acknowledgement cycle.

| Time (CET) | Observation |
| --- | --- |
| 20:22:18 | Debug trace recorded a 33-byte SMS. The WebUI showed motor fault `072` for Station 1. |
| 20:22:22 | The WebUI reported a queued reply. |
| 20:23:11 | The Comfort polled with `AT+CMGL="ALL"`, received a nonempty reply and requested deletion with `AT+CMGD=1`. The ESP replied `OK`. |
| 20:24:11 | SMS 8 contained `201` (buzzer acknowledged by SMS) and `010` (logbook read). WebUI status changed to `tone`. |
| 20:25:11 | No `202` had arrived. WebUI status changed to `toneOnly`. The third fault was still locally unacknowledged. The UART error count was zero. |

The operator confirmed the buzzer stopped and reported entry 219 on the Comfort display. The corresponding SMS used code 201. In this run the controller took 49 seconds to collect the reply and another 60 seconds to report the result. These are observed polling delays, not fixed deadlines. A delete request alone does not establish that the buzzer stopped or a fault cleared.

A host replay with the protocol and MQTT code reproduced the eight-message sequence and ten Home Assistant events, including separate events for `201` and `010`. MQTT was disabled on the WROOM. The replay used an in-memory capture without a broker. The statistics message had no event ID and its separate station field was empty despite the station name in the raw text.

#### D-Sub MAX3232 at 3.3 V

The operator confirmed the adapter was already on 3.3 V when the WROOM received SMS 9 at 20:36:09 CET. The WebUI history showed a complete 88-byte statistics message with all five counters. The same firmware was running on RX 16 / TX 17 at 115200 baud. Across the next two polls, the UART counters (RX/TX) advanced from 1601/1252 to 1639/1290 and then 1677/1328 at 20:38:11. Each poll added 38 bytes in each direction and the error count stayed at zero. These were WebUI counter readings with Info logging, so individual commands were not captured.

At 20:38:24 the WROOM received a motor fault (`072`, SMS 10). The acknowledgement was queued at 20:38:26. SMS 11 contained two manual-mode entries (`000`) at 20:39:11. The reply status changed to `sent` at 20:39:14. At 20:40:11 SMS 12 confirmed the buzzer acknowledgement (`201`), 105 seconds after the request. The status changed to `toneOnly` at 20:41:14 without a `202` confirmation. The UART error count remained zero.

This confirms statistics reception, motor fault reporting and the SMS buzzer acknowledgement with this adapter at 3.3 V. The WROOM stayed up, so cold start and baud negotiation were outside the comparison. This result does not isolate the earlier SuperMini / HW-027 failure.
