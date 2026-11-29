"""Refreshes an offsets file from a game executable: its build and the fingerprint of every function and site.

Usage: uv run --with pefile Mammoth.Tools/offsets/fingerprint.py Mammoth.Loader/offsets/<version>.json path/to/Minecraft.Windows.exe

Run it after moving RVAs by hand; port.py already fingerprints what it finds. A fingerprint is the first bytes of the function as they are in that
executable; the loader compares them before hooking, so a function that moved is never patched blindly.
"""

import json
import sys
from pathlib import Path

import pefile

FINGERPRINT_SIZE = 16


def read_build(image: pefile.PE) -> str:
    image.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_RESOURCE"]])
    for info in getattr(image, "VS_FIXEDFILEINFO", []):
        high, low = info.FileVersionMS, info.FileVersionLS
        return f"{high >> 16}.{high & 0xFFFF}.{low >> 16}.{low & 0xFFFF}"
    sys.exit("the executable has no version resource")


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit("usage: fingerprint.py <offsets.json> <Minecraft.Windows.exe>")
    source = Path(sys.argv[1])
    image = pefile.PE(sys.argv[2], fast_load=True)
    offsets = json.loads(source.read_text(encoding="utf-8"))

    offsets["build"] = read_build(image)
    for group, entries in offsets.items():
        if group == "build":
            continue
        for name, entry in entries.items():
            kind = "function" if "function" in entry else "site" if "site" in entry else None
            if kind is None:
                continue
            rva = int(entry[kind], 0)
            code = image.get_data(rva, FINGERPRINT_SIZE)
            entry["fingerprint"] = " ".join(f"{byte:02X}" for byte in code)
            print(f"{group}::{name} {rva:#x} {entry['fingerprint']}")

    source.write_text(json.dumps(offsets, indent=4) + "\n", encoding="utf-8")
    print(f"{source}: build {offsets['build']}")


if __name__ == "__main__":
    main()
