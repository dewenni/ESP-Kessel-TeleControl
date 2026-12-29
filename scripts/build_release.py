"""Export flash and OTA images and matching debug symbols for each hardware profile."""
import hashlib
import json
import shutil
import subprocess
import zipfile
from pathlib import Path

Import("env")

version = env["TELECONTROL_VERSION"]
profile = env["PIOENV"]
release = Path(env.subst("$PROJECT_DIR")) / "release"
prefix = f"{profile}_kessel_telecontrol"


def export_images(source, target, env):
    firmware = source[0].get_abspath()
    flash, ota = (node.get_abspath() for node in target)
    release.mkdir(exist_ok=True)
    board = env.BoardConfig()
    # pioarduino provides an esptool executable, including quotes for paths with spaces.
    command = [
        env.subst("$OBJCOPY").strip('"'),
        "--chip", board.get("build.mcu"),
        "merge-bin",
        "--flash-size", board.get("upload.flash_size"),
        "-o", flash,
    ]
    for offset, path in env["FLASH_EXTRA_IMAGES"]:
        command.extend((str(offset), env.subst(path)))
    command.extend((env.subst("$ESP32_APP_OFFSET"), firmware))
    subprocess.run(command, check=True)
    shutil.copyfile(firmware, ota)


def archive_debug(source, target, env):
    # Keep the ELF from this link step. Rebuilding the same tag may change it.
    elf = Path(source[0].get_abspath())
    metadata = {
        "version": version,
        "environment": profile,
        "elf_sha256": hashlib.sha256(elf.read_bytes()).hexdigest(),
        "platform": env.GetProjectOption("platform"),
    }
    release.mkdir(exist_ok=True)
    with zipfile.ZipFile(target[0].get_abspath(), "w", zipfile.ZIP_DEFLATED) as bundle:
        bundle.write(elf, "firmware.elf")
        bundle.writestr("build-info.json", json.dumps(metadata, indent=2) + "\n")


# Track exports as build targets so missing files are recreated on incremental builds.
inputs = ["$PROJECT_DIR/scripts/build_release.py", "$PROJECT_DIR/platformio.ini"]
extra_images = [env.subst(path) for _, path in env["FLASH_EXTRA_IMAGES"]]
images = env.Command(
    [str(release / f"{prefix}_flash_{version}.bin"), str(release / f"{prefix}_ota_{version}.bin")],
    ["$BUILD_DIR/${PROGNAME}.bin"] + extra_images + inputs,
    env.Action(export_images, "Exporting TeleControl flash and OTA images for $PIOENV"),
)
debug = env.Command(
    str(release / f"{prefix}_debug_{version}.zip"),
    ["$BUILD_DIR/${PROGNAME}.elf"] + inputs,
    env.Action(archive_debug, "Archiving TeleControl debug symbols for $PIOENV"),
)
env.Depends("buildprog", [images, debug])
