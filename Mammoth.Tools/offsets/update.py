"""Takes Mammoth to a new game build in one go.

Usage:
    uv run --with pefile --with capstone Mammoth.Tools/offsets/update.py [new/Minecraft.Windows.exe]

Without a path it takes the game Blockintosh installed last. The executable is copied to Binaries/<version>/windows
next to the others, the newest build that has both its offsets and its executable there is the one ported from, and
port.py writes Mammoth.Loader/offsets/<version>.json. What port.py can't find by signature is listed: those entries,
and the fields it copies, are what the loader checks in game on the first world, see the log's self check.
"""

import glob
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from port import Image  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OFFSETS = ROOT / "Mammoth.Loader" / "offsets"
BINARIES = ROOT / "Binaries"
BLOCKINTOSH = Path.home() / "Library/Application Support/BedrockOnMacOS/games/release"


def short(build: str) -> str:
    """1.26.65.1 -> 26.65, the name the offsets and the binaries go by"""
    parts = build.split(".")
    return f"{parts[1]}.{parts[2]}"


def installed_game() -> Path:
    found = glob.glob(str(BLOCKINTOSH / "*" / "Minecraft.Windows.exe"))
    if not found:
        sys.exit(f"no game under {BLOCKINTOSH}, pass the executable's path")
    return Path(max(found, key=os.path.getmtime))


def version_key(name: str) -> list[int]:
    return [int(part) for part in name.split(".")]


def main() -> None:
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else installed_game()
    build = Image(str(source)).build()
    version = short(build)
    target = OFFSETS / f"{version}.json"
    if target.exists():
        sys.exit(f"{build} already has its offsets in {target.relative_to(ROOT)}")

    kept = BINARIES / version / "windows" / "Minecraft.Windows.exe"
    if not kept.exists():
        kept.parent.mkdir(parents=True, exist_ok=True)
        # a clone on APFS, a copy anywhere else
        shutil.copy2(source, kept)
    print(f"{build}: {kept.relative_to(ROOT)}")

    known = sorted((path.stem for path in OFFSETS.glob("*.json")), key=version_key)
    older = [name for name in known if version_key(name) < version_key(version)
             and (BINARIES / name / "windows" / "Minecraft.Windows.exe").exists()]
    if not older:
        sys.exit("no older build has both its offsets and its executable in Binaries to port from")
    base = older[-1]
    print(f"porting from {base}\n")

    port = Path(__file__).resolve().parent / "port.py"
    result = subprocess.run([sys.executable, str(port), str(OFFSETS / f"{base}.json"),
                             str(BINARIES / base / "windows" / "Minecraft.Windows.exe"), str(kept), version])
    if result.returncode != 0:
        sys.exit(result.returncode)
    print(f"\nnext: build, inject, join a world and read the self check in logs/mammoth.log; fix what it flags in "
          f"{target.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
