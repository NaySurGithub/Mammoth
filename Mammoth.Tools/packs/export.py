"""List and save resource packs from a Bedrock client cache."""

import argparse
import json
import os
from pathlib import Path
import socket
import tempfile
from uuid import UUID
from zipfile import ZIP_DEFLATED, ZipFile


def packs(cache):
    for manifest in sorted(cache.glob("**/manifest.json")):
        path = manifest.parent
        if manifest.is_symlink() or any(parent.is_symlink() for parent in path.parents if parent != cache):
            continue
        try:
            header = json.loads(manifest.read_text(encoding="utf-8-sig"))["header"]
            pack_id = UUID(header["uuid"])
            version = header["version"]
            if isinstance(version, list) and len(version) == 3 and all(type(value) is int and value >= 0 for value in version):
                version = ".".join(str(value) for value in version)
            elif not isinstance(version, str) or not version or not all(c in "0123456789." for c in version):
                continue
            yield path, pack_id, version, str(header.get("name", pack_id))
        except (OSError, UnicodeError, ValueError, KeyError, TypeError, AttributeError):
            continue


def export_pack(path, output):
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        archive_path = Path(temp) / "pack.mcpack"
        with ZipFile(archive_path, "w", compression=ZIP_DEFLATED) as archive:
            for folder, directories, files in os.walk(path, onerror=raise_error):
                base = Path(folder)
                for name in sorted(directories + files):
                    source = base / name
                    if source.is_symlink():
                        raise ValueError(f"symlink in pack: {source}")
                    if source.is_dir():
                        continue
                    if not source.is_file():
                        raise ValueError(f"invalid pack file: {source}")
                    archive.write(source, source.relative_to(path).as_posix())
        os.link(archive_path, output)


def raise_error(error):
    raise error


def current_stack():
    with socket.create_connection(("127.0.0.1", 47200), timeout=5) as connection:
        connection.sendall(b'{"id":1,"command":"packs.stack"}\n')
        with connection.makefile("rb") as stream:
            reply = json.loads(stream.readline(512 * 1024))
    if not isinstance(reply, dict) or reply.get("id") != 1:
        raise ValueError("the game returned an invalid resource pack response")
    if reply.get("ok") is not True:
        raise ValueError(str(reply.get("error", "the game did not report a pack stack")))
    try:
        return {(UUID(entry["uuid"]), entry["version"]) for entry in reply["packs"]}
    except (ValueError, KeyError, TypeError, AttributeError) as error:
        raise ValueError("the game returned an invalid pack stack") from error


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cache", type=Path, help="resource_pack_download_cache or packcache/resource")
    subcommands = parser.add_subparsers(dest="command", required=True)
    subcommands.add_parser("list")
    save = subcommands.add_parser("save")
    save.add_argument("output", type=Path, help="directory for the exported .mcpack files")
    selection = save.add_mutually_exclusive_group(required=True)
    selection.add_argument("--uuid", action="append", type=UUID, help="pack UUID; repeat to save several")
    selection.add_argument("--all", action="store_true")
    selection.add_argument("--current-server", action="store_true", help="match the active server's UUIDs and versions")
    args = parser.parse_args()
    try:
        cache = args.cache.resolve(strict=True)
        if not cache.is_dir():
            raise ValueError("the cache must be a directory")
        available = list(packs(cache))
        if args.command == "list":
            for path, pack_id, version, name in available:
                print(f"{pack_id}  {version}  {name!r}  {path.relative_to(cache)}")
            return

        if args.current_server:
            wanted_stack = current_stack()
            selected = [pack for pack in available if (pack[1], pack[2]) in wanted_stack]
            missing_stack = wanted_stack - {(pack[1], pack[2]) for pack in selected}
            if missing_stack:
                missing = ", ".join(sorted(f"{pack_id} {version}" for pack_id, version in missing_stack))
                raise ValueError("server packs missing from this cache: " + missing)
            if not selected:
                print("The current server has no resource packs.")
                return
        else:
            wanted = set(args.uuid or [])
            selected = [pack for pack in available if args.all or pack[1] in wanted]
            missing_ids = wanted - {pack[1] for pack in selected}
            if missing_ids:
                raise ValueError("missing pack UUIDs: " + ", ".join(sorted(map(str, missing_ids))))
        output = args.output.resolve()
        if output.is_relative_to(cache):
            raise ValueError("choose a destination outside the cache")
        targets = {}
        for path, pack_id, version, _ in selected:
            target = output / f"{pack_id}-{version}.mcpack"
            if target in targets or target.exists():
                raise ValueError(f"duplicate archive destination: {target}")
            targets[target] = path

        output.mkdir(parents=True, exist_ok=True)
        for target, path in targets.items():
            export_pack(path, target)
            print(target)
    except (OSError, ValueError) as error:
        parser.exit(1, f"pack export failed: {error}\n")


if __name__ == "__main__":
    main()
