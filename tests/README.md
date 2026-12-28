# Host tests

From the repository root, use a C++17 compiler. The MQTT test uses the ArduinoJson headers installed by the PlatformIO `esp32` build.

```sh
c++ -std=c++17 -Iinclude tests/kessel_protocol.cpp src/kesselProtocol.cpp -o /tmp/kessel-protocol && /tmp/kessel-protocol
c++ -std=c++17 -Itests/host -Iinclude -I.pio/libdeps/esp32/ArduinoJson/src \
  tests/mqtt_discovery.cpp src/mqttDiscovery.cpp src/mqttCustom.cpp src/kesselProtocol.cpp \
  -o /tmp/kessel-mqtt && /tmp/kessel-mqtt
```

The first test exercises the modem protocol and alarm history. The second runs the MQTT publishing code with an in-memory message capture, a simulated clock and a 24-slot SMS store. It checks discovery, identity, birth and reconnect, per-code events, local acknowledgements, station-specific reports, unknown states and removal. Neither test connects to a controller, a broker or Home Assistant.
