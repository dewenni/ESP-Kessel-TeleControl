"""Stage only the public demo files after an esp32 build."""
import json
from pathlib import Path
import shutil

from checkVersion import check_versions


project = Path(__file__).resolve().parents[1]
output = project / "web/output"
pages = output / "pages"
demo = project / ".github/pages"
version = check_versions(project)
pages.mkdir(exist_ok=True)

for name in ("lib.css", "lib.js", "user.css", "user.js"):
    shutil.copyfile(output / name, pages / name)

# Keep the demo script and example data out of the firmware.
html = (output / "index.html").read_text(encoding="utf-8")
if "</head>" not in html:
    raise SystemExit("Missing WebUI header")
html = html.replace('href="/favicon.svg"', 'href="favicon.svg"')
html = html.replace("</head>", '  <script defer src="demo.js"></script>\n  </head>', 1)
(pages / "index.html").write_text(html, encoding="utf-8")
shutil.copyfile(project / "Doc/ESP-Kessel-TeleControl-Logo.svg", pages / "favicon.svg")
shutil.copyfile(demo / "demo.js", pages / "demo.js")
shutil.copyfile(demo / "config.json", pages / "config.json")

data = json.loads((project / "web/sim.json").read_text(encoding="utf-8"))
data["status"].update(p00_version=version, p00_dialog_version=version, p09_sw_version=version)
(pages / "sim.json").write_text(json.dumps(data, ensure_ascii=False), encoding="utf-8")

expected = {"index.html", "lib.css", "lib.js", "user.css", "user.js", "demo.js",
            "config.json", "sim.json", "favicon.svg"}
if {item.name for item in pages.iterdir()} != expected or any(
    not (pages / name).stat().st_size for name in expected
):
    raise SystemExit("Unexpected or empty file in the Pages directory")
print(f"TeleControl {version} demo ready in {pages}")
