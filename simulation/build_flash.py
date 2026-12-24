"""Build the Wokwi flash image with the simulation-only LittleFS contents."""
import subprocess

Import("env")

data = env.Dir("$PROJECT_DIR/simulation/data")
filesystem = env.DataToBin("$BUILD_DIR/littlefs", data)
env.Depends(filesystem, [data.File("config.json"), "$PARTITIONS_TABLE_CSV"])


def merge_image(target, source, env):
    firmware, filesystem = (node.get_abspath() for node in source[:2])
    board = env.BoardConfig()
    command = [
        env.subst("$OBJCOPY"),
        "--chip", board.get("build.mcu"),
        "merge-bin",
        "--flash-size", board.get("upload.flash_size"),
        "-o", target[0].get_abspath(),
    ]
    for offset, path in env["FLASH_EXTRA_IMAGES"]:
        command.extend((str(offset), env.subst(path)))
    command.extend((env.subst("$ESP32_APP_OFFSET"), firmware, hex(env["FS_START"]), filesystem))
    subprocess.run(command, check=True)


extra_images = [env.subst(path) for _, path in env["FLASH_EXTRA_IMAGES"]]
image = env.Command(
    "$BUILD_DIR/firmware.wokwi.bin",
    ["$BUILD_DIR/${PROGNAME}.bin", filesystem] + extra_images,
    env.Action(merge_image, "Merging flash and LittleFS into $TARGET"),
)
env.Depends("buildprog", image)
