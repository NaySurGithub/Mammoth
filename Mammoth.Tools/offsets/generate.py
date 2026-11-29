"""Turns every Mammoth.Loader/offsets/<version>.json into the C++ header the loader compiles against.

Usage: generate.py <offsets folder> <output.hpp>

Each json becomes one Table; the loader picks the one whose build is running. Every group becomes a struct and every
entry a member:

    "function"  an RVA in the game image, checked against its "fingerprint" before anything is hooked
    "site"      an RVA inside a function, for a mid hook; checked the same way
    "field"     a byte offset inside an object
    "vtable"    a byte offset inside a vtable
    "value"     a plain integer the game expects

A version without an entry gets it at 0, which the loader treats as changed code.
"""

import json
import sys
from pathlib import Path

KINDS = ("function", "site", "field", "vtable", "value")
CODE = ("function", "site")


def parse_number(text: str, where: str) -> int:
    try:
        return int(text, 0)
    except ValueError:
        sys.exit(f"{where}: '{text}' is not a number")


def check_fingerprint(text: str, where: str) -> str:
    for byte in text.split():
        if byte != "??" and (len(byte) != 2 or any(c not in "0123456789abcdefABCDEF" for c in byte)):
            sys.exit(f"{where}: '{byte}' is not a byte or ?? in the fingerprint")
    return " ".join(text.split()).upper()


def kind_of(entry: dict, where: str) -> str:
    kinds = [kind for kind in KINDS if kind in entry]
    if len(kinds) != 1:
        sys.exit(f"{where}: needs exactly one of {', '.join(KINDS)}")
    return kinds[0]


def load(folder: Path) -> list[tuple[str, dict]]:
    versions = []
    for path in sorted(folder.glob("*.json"), key=lambda path: [int(part) for part in path.stem.split(".")]):
        offsets = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(offsets.get("build"), str):
            sys.exit(f"{path.name}: missing \"build\"")
        versions.append((path.name, offsets))
    if not versions:
        sys.exit(f"no offsets in {folder}")
    return versions


def schema(versions: list[tuple[str, dict]]) -> dict[str, dict[str, tuple[str, str]]]:
    """Every group and entry across the versions, with its kind and the newest description."""
    groups: dict[str, dict[str, tuple[str, str]]] = {}
    for source, offsets in versions:
        for group, entries in offsets.items():
            if group == "build":
                continue
            for name, entry in entries.items():
                kind = kind_of(entry, f"{source}: {group}.{name}")
                known = groups.setdefault(group, {}).get(name)
                if known is not None and known[0] != kind:
                    sys.exit(f"{source}: {group}.{name} is a {kind} here and a {known[0]} elsewhere")
                groups[group][name] = (kind, entry.get("about", known[1] if known else ""))
    return groups


def render(versions: list[tuple[str, dict]]) -> str:
    groups = schema(versions)
    code = [(group, name) for group, entries in groups.items() for name, (kind, _) in entries.items() if kind in CODE]
    lines = [
        "// generated from Mammoth.Loader/offsets/*.json by Mammoth.Tools/offsets/generate.py, edit the json instead",
        "",
        "#pragma once",
        "",
        "#include <array>",
        "#include <cstdint>",
        "#include <string_view>",
        "",
        "namespace mammoth::offsets {",
        "",
    ]
    for group, entries in groups.items():
        lines.append(f"struct {group}Offsets {{")
        for name, (kind, about) in entries.items():
            if about:
                lines.append(f"    // {about}")
            member = {"value": "int"}.get(kind, "Function" if kind in CODE else "std::uintptr_t")
            lines.append(f"    {member} {name};")
        lines += ["};", ""]

    lines.append("struct Table {")
    lines.append("    std::string_view build;")
    lines += [f"    {group}Offsets {group};" for group in groups]
    lines += ["", "    // every function and site, so the loader can check them all before hooking anything"]
    lines.append(f"    [[nodiscard]] std::array<const Function*, {len(code)}> code() const {{")
    lines.append("        return {" + ", ".join(f"&{group}.{name}" for group, name in code) + "};")
    lines += ["    }", "};", ""]

    lines.append("// oldest first")
    lines.append("inline constexpr Table kTables[] = {")
    for source, offsets in versions:
        lines.append("    {")
        lines.append(f'        .build = "{offsets["build"]}",')
        for group, entries in groups.items():
            values = []
            for name, (kind, _) in entries.items():
                entry = offsets.get(group, {}).get(name)
                where = f"{source}: {group}.{name}"
                value = parse_number(entry[kind], where) if entry else 0
                if kind in CODE:
                    fingerprint = check_fingerprint(entry.get("fingerprint", ""), where) if entry else ""
                    if entry and not fingerprint:
                        sys.exit(f"{where}: code needs a fingerprint")
                    values.append(f'.{name} = {{"{group}::{name}", {value:#x}, "{fingerprint}"}}')
                elif kind == "value":
                    values.append(f".{name} = {value}")
                else:
                    values.append(f".{name} = {value:#x}")
            lines.append(f"        .{group} = {{{', '.join(values)}}},")
        lines.append("    },")
    lines += ["};", "", "}", ""]
    return "\n".join(lines)


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit("usage: generate.py <offsets folder> <output.hpp>")
    header = render(load(Path(sys.argv[1])))
    output = Path(sys.argv[2])
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != header:
        output.write_text(header, encoding="utf-8")


if __name__ == "__main__":
    main()
