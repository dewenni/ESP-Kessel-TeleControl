# Host tests

Run from the repository root with Python 3, PlatformIO and a C++17 compiler
available as `c++`. The first command installs the ArduinoJson headers used by
the MQTT test. Skip it if the ESP32 dependencies are already installed.

```sh
pio run -e esp32
python3 -B tests/run_tests.py
```

The [test runner](run_tests.py) builds and runs each test in a temporary
directory. The release and Pages workflows use the same command.

| Test | What it checks |
| --- | --- |
| [Comfort protocol](kessel_protocol.cpp) | AT replies and timeouts, SMS parsing, alarm history, acknowledgements, operating counters, Pushover text and redaction of sensitive log data |
| [Message storage](kessel_storage.cpp) | NVS migration, recovery after failed writes, history limits, pending deliveries and clearing history while keeping the latest operating report |
| [MQTT and Home Assistant](mqtt_discovery.cpp) | Discovery, reconnects, event payloads, alarm and modem states, and removal of retained data |
| [GitHub OTA](github_ota.cpp) | Matching the release tag and OTA file to ESP32, S3 or C3 and rejecting missing or mismatched images |
| [Web OTA](web_ota.cpp) | Browser upload timeouts, concurrent flash progress, timer wraparound, repeated error callbacks, watchdog restoration, boot partition selection and retry. Uses the real WebUI callbacks with simulated time, flash and watchdog. |

The tests use [stand-ins](host/) for device services. Verify RS232 communication,
flash writes, OTA restart and delivery to external services on real hardware.
