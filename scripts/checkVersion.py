"""Check the TeleControl firmware version in PlatformIO or from the command line."""
import re
import sys
from pathlib import Path


def read_version(path, pattern):
    try:
        text = path.read_text(encoding="utf-8-sig")
    except OSError as error:
        raise SystemExit(f"Cannot read {path}: {error.strerror}") from error
    match = re.search(pattern, text, re.MULTILINE)
    if not match:
        raise SystemExit(f"No valid vX.Y.Z version found in {path}")
    return match.group(1)


def check_versions(project):
    firmware = read_version(
        project / "include/config.h", r'^[ \t]*#define[ \t]+VERSION[ \t]+"(v\d+\.\d+\.\d+)"'
    )
    notes = read_version(project / "changeNew.md", r"^#[ \t]*(v\d+\.\d+\.\d+)(?=[ \t]|$)")
    if notes != firmware:
        print(
            f"Warning: changeNew.md specifies {notes}, include/config.h specifies {firmware}. "
            f"Using {firmware} for firmware exports.",
            file=sys.stderr,
        )
    return firmware


if "Import" in globals():
    Import("env")
    env["TELECONTROL_VERSION"] = check_versions(Path(env.subst("$PROJECT_DIR")))
elif __name__ == "__main__":
    check_versions(Path(__file__).resolve().parents[1])
