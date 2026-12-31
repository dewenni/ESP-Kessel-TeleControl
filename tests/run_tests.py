"""Run the host tests after PlatformIO has installed the esp32 dependencies."""
from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    for name, sources in (
        ("kessel_protocol", []),
        ("kessel_storage", ["src/kesselStorage.cpp"]),
        ("mqtt_discovery", ["src/mqttDiscovery.cpp", "src/mqttCustom.cpp"]),
    ):
        binary = Path(directory) / name
        command = ["c++", "-std=c++17"]
        if name == "kessel_storage":
            command.extend(["-Itests/host", '-DKESSEL_STORAGE_DIR="."'])
        if name == "mqtt_discovery":
            command.extend(["-Itests/host", "-I.pio/libdeps/esp32/ArduinoJson/src"])
        command.extend(["-Iinclude", f"tests/{name}.cpp", "src/kesselProtocol.cpp", *sources, "-o", str(binary)])
        subprocess.run(command, cwd=root, check=True)
        subprocess.run([str(binary)], cwd=directory, check=True)
        print(f"{name} passed", flush=True)

    for profile in ("esp32", "esp32s3", "esp32c3"):
        binary = Path(directory) / f"github_ota_{profile}"
        subprocess.run(
            ["c++", "-std=c++17", "-Itests/host", "-Iinclude", f'-DCONFIG_IDF_TARGET="{profile}"',
             "tests/github_ota.cpp", "src/github.cpp", "-o", str(binary)],
            cwd=root, check=True,
        )
        subprocess.run([str(binary)], cwd=directory, check=True)
        print(f"github_ota ({profile}) passed", flush=True)

    # Test the actual WebUI callbacks. web_ota.cpp supplies the device interfaces.
    for header in ("LittleFS", "crashDiagnostics", "Update", "esp_ota_ops", "basics",
                   "favicon", "language", "message", "webUI", "webUIhelper", "webUIupdates"):
        (Path(directory) / (header + ".h")).touch()
    binary = Path(directory) / "web_ota"
    subprocess.run(
        ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I" + directory, "-Isrc",
         "tests/web_ota.cpp", "-o", str(binary)],
        cwd=root, check=True,
    )
    subprocess.run([str(binary)], cwd=directory, check=True)
    print("web_ota passed", flush=True)
