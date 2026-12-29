# Builds and publishing

PlatformIO builds the firmware and its WebUI from source. The build uses the
EspWebUI version pinned in `platformio.ini`. Git ignores `web/output/`,
`release/` and the generated headers. Both workflows use Python 3.13 and the
PlatformIO version in [requirements-build.txt](requirements-build.txt).

## Local verification

From the repository root, with a C++17 compiler and Python available, run

```sh
python3 -m pip install -r .github/requirements-build.txt
pio run -e esp32 -e esp32s3 -e esp32c3 -e esp32c3-supermini
python3 -B tests/run_tests.py
python3 -B scripts/prepare_pages.py
python3 -m http.server 8000 --bind 127.0.0.1 --directory web/output/pages
```

Open [the local demo](http://127.0.0.1:8000/). The [host checks](../tests/README.md)
use the ArduinoJson headers from the esp32 build. A plain `pio run` builds
the three default profiles. Select `esp32c3-supermini` explicitly for the SuperMini.
The [Wokwi environments](../simulation/README.md) have separate outputs.

## Demo WebUI

[Deploy to GitHub Pages](workflows/publish_pages.yml) runs on pushes to
`main` and accepts a manual run on that branch. Select **Settings → Pages →
Source → GitHub Actions**. The workflow builds `esp32`, runs the host checks
and uploads only `web/output/pages/`.

[prepare_pages.py](../scripts/prepare_pages.py) stages the compiled WebUI and logo
with [demo.js](pages/demo.js), [config.json](pages/config.json) and
[sim.json](../web/sim.json). Use invented data only. The script inserts
the firmware version into the staged copy. The demo reads the same sample
messages for the dashboard and history. No device or broker is needed.

## Release assets

Each hardware profile writes three files to `release/`. In the following
patterns, `<profile>` is the PlatformIO environment and `<version>` is the
firmware version from `include/config.h`.

| File | Purpose |
| --- | --- |
| `<profile>_kessel_telecontrol_flash_<version>.bin` | Combined image for a USB flasher at offset `0x0` |
| `<profile>_kessel_telecontrol_ota_<version>.bin` | Application image for the WebUI update |
| `<profile>_kessel_telecontrol_debug_<version>.zip` | Matching ELF and build metadata for decoding crash reports |

[Create Release](workflows/create_release_assets.yml) builds the tagged source
on a `vX.Y.Z` tag push or a manual run with an existing tag. Before tagging,
complete the German and English sections of `changeNew.md` and update the
release history. The tag must match the first heading of `changeNew.md` and
`VERSION` in `include/config.h`. Local builds warn on a mismatch.

The job checks all twelve files, the host tests and the OTA slot sizes before
creating the release. It warns below 128 KiB free per slot. The notes include
the sponsorship section automatically. The job leaves existing releases
untouched and removes local build output on the runner after upload.
