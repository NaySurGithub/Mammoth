"""Export a closed Bedrock world folder as an importable .mcworld archive."""

import argparse
import os
from pathlib import Path
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile


def world_files(world):
    files = {}
    for folder, directories, names in os.walk(world):
        base = Path(folder)
        for directory in directories:
            if (base / directory).is_symlink():
                raise ValueError(f"symlink in world folder: {base / directory}")
        for name in names:
            path = base / name
            relative = path.relative_to(world)
            if path.is_symlink() or not path.is_file():
                raise ValueError(f"invalid world file: {path}")
            if relative.as_posix() in ("db/LOCK", ".DS_Store"):
                continue
            stat = path.stat()
            files[relative] = (stat.st_size, stat.st_mtime_ns, stat.st_ino)
    return files


def export_world(world, output):
    world = world.resolve(strict=True)
    output = output.resolve()
    if not (world / "level.dat").is_file() or not (world / "db" / "CURRENT").is_file():
        raise ValueError("the world folder must contain level.dat and db/CURRENT")
    if output.suffix.lower() != ".mcworld":
        raise ValueError("the output must have a .mcworld extension")
    if output.is_relative_to(world):
        raise ValueError("choose an output outside the world folder")

    before = world_files(world)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        archive_path = Path(temp) / "world.mcworld"
        with ZipFile(archive_path, "w", compression=ZIP_DEFLATED) as archive:
            for relative in sorted(before):
                archive.write(world / relative, relative.as_posix())
        if before != world_files(world):
            raise ValueError("the world changed during export; leave the world and try again")
        os.link(archive_path, output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("world", type=Path, help="world folder containing level.dat and db/")
    parser.add_argument("output", type=Path, help="new .mcworld path")
    args = parser.parse_args()
    try:
        export_world(args.world, args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"export failed: {error}\n")


if __name__ == "__main__":
    main()
