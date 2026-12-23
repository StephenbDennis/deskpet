"""Copies the built firmware into the web page, for its Install button.

Run:  cd firmware && pio run && python3 publish.py 0.2
"""

import json
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).parent
BUILD = HERE / ".pio" / "build" / "pet"
OUT = HERE.parent / "docs" / "firmware"
BOOT_APP = Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
LIBRARIES = HERE / ".pio" / "libdeps" / "pet"
NOTICES = [   # what the firmware is made with, and where each keeps its licence
    ("BearSSL", "https://www.bearssl.org", "bearssl/LICENSE.txt"),
    ("ArduinoJson", "https://arduinojson.org", "ArduinoJson/LICENSE.txt"),
    ("LovyanGFX", "https://github.com/lovyan03/LovyanGFX", "LovyanGFX/license.txt"),
    ("NimBLE-Arduino", "https://github.com/h2zero/NimBLE-Arduino", "NimBLE-Arduino/LICENSE"),
]
PARTS = [(0x1000, BUILD / "bootloader.bin"), (0x8000, BUILD / "partitions.bin"), (0xE000, BOOT_APP), (0x10000, BUILD / "firmware.bin")]

if len(sys.argv) != 2:
    raise SystemExit(__doc__)
for _, file in PARTS:   # this folder is public
    if str(Path.home()).encode() in file.read_bytes():
        raise SystemExit(f"{file.name} contains your home folder's name, so it was not published")
OUT.mkdir(parents=True, exist_ok=True)
for _, file in PARTS:
    shutil.copyfile(file, OUT / file.name)
notices = ["The pet's firmware is made with the libraries below, and with the Arduino core for the ESP32\n"
           "(LGPL 2.1, https://github.com/espressif/arduino-esp32) and ESP-IDF (Apache 2.0, https://github.com/espressif/esp-idf).\n"]
for name, home, file in NOTICES:
    notices.append(f"{'=' * 80}\n{name}, {home}\n{'=' * 80}\n\n{(LIBRARIES / file).read_text(errors='replace').strip()}\n")
(OUT / "licences.txt").write_text("\n".join(notices).replace("\r", ""))
manifest = {
    "name": "Deskpet",
    "version": sys.argv[1],
    "new_install_prompt_erase": True,
    "builds": [{"chipFamily": "ESP32", "parts": [{"path": f.name, "offset": at} for at, f in PARTS]}],
}
(OUT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(f"Deskpet {sys.argv[1]}: {sum((OUT / f.name).stat().st_size for _, f in PARTS) / 1024:.0f} KB in {OUT}")
