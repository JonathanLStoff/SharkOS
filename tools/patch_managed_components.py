#!/usr/bin/env python3
"""Re-apply SharkOS tweaks to IDF-managed components.

`managed_components/` is gitignored and regenerated from `dependencies.lock`, so manual
edits there do not survive a clean (re)install. Run this after `idf.py reconfigure` or a
component (re)install, before `idf.py build`. Idempotent and cross-platform.

Tweak: add `wear_levelling` to arduino-esp32's PRIV_REQUIRES. The public arduino-esp32
header `FFat.h` includes `wear_levelling.h`, so arduino-esp32's own compilation needs
`wear_levelling`. `main/CMakeLists.txt` REQUIRES it too, but a component's REQUIRES does
not propagate inward to arduino-esp32's own build, so the dependency must be declared on
the arduino-esp32 component itself.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ARDUINO_CMAKE = ROOT / "managed_components" / "espressif__arduino-esp32" / "CMakeLists.txt"
MARKER = "set(priv_requires "


def patch_arduino_wear_levelling() -> int:
    if not ARDUINO_CMAKE.is_file():
        print(f"skip: {ARDUINO_CMAKE} not present (components not installed yet)")
        return 0
    text = ARDUINO_CMAKE.read_text(encoding="utf-8")
    if MARKER not in text:
        print("warn: 'set(priv_requires' not found; arduino-esp32 layout changed, patch by hand")
        return 1

    def repl(m: "re.Match[str]") -> str:
        line = m.group(0)
        if "wear_levelling" in line:
            return line
        return line.replace(MARKER, MARKER + "wear_levelling ", 1)

    new = re.sub(r"set\(priv_requires [^\n]*", repl, text, count=1)
    if new == text:
        print("ok: wear_levelling already in arduino-esp32 priv_requires")
        return 0
    ARDUINO_CMAKE.write_text(new, encoding="utf-8")
    print("patched: added wear_levelling to arduino-esp32 priv_requires")
    return 0


if __name__ == "__main__":
    sys.exit(patch_arduino_wear_levelling())
