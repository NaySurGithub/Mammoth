"""Turns Mammoth.Loader/offsets/<version>.json into the C++ header the loader compiles against.

Usage: generate.py <offsets.json> <output.hpp>

Every group in the json becomes a namespace and every entry a constant:

    "function"  an RVA in the game image, checked against its "fingerprint" before anything is hooked
    "site"      an RVA inside a function, for a mid hook; checked the same way
    "field"     a byte offset inside an object
    "vtable"    a byte offset inside a vtable
    "value"     a plain integer the game expects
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


def render(offsets: dict, source: str) -> str:
    build = offsets.get("build")
    if not isinstance(build, str):
        sys.exit(f"{source}: missing \"build\"")

    lines = [
        f"// generated from {source} by Mammoth.Tools/offsets/generate.py, edit the json instead",
        "",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace mammoth::offsets {",
        "",
        f'inline constexpr std::string_view kBuild = "{build}";',
    ]
    functions = []

    for group, entries in offsets.items():
        if group == "build":
            continue
        lines += ["", f"namespace {group} {{"]
        for name, entry in entries.items():
            where = f"{source}: {group}.{name}"
            kinds = [kind for kind in KINDS if kind in entry]
            if len(kinds) != 1:
                sys.exit(f"{where}: needs exactly one of {', '.join(KINDS)}")
            kind = kinds[0]
            value = parse_number(entry[kind], where)
            if "about" in entry:
                lines.append(f"// {entry['about']}")
            if kind in CODE:
                if not entry.get("fingerprint"):
                    sys.exit(f"{where}: code needs a fingerprint")
                fingerprint = check_fingerprint(entry["fingerprint"], where)
                lines.append(f'inline constexpr Function {name}{{"{group}::{name}", {value:#x}, "{fingerprint}"}};')
                functions.append(f"{group}::{name}")
            elif kind == "value":
                lines.append(f"inline constexpr int {name} = {value};")
            else:
                lines.append(f"inline constexpr std::uintptr_t {name} = {value:#x};")
        lines.append("}")

    lines += ["", "// every function and site above, so the loader can check them all before hooking anything"]
    lines.append("inline constexpr Function kCode[] = {")
    lines += [f"    {function}," for function in functions]
    lines += ["};", "", "}", ""]
    return "\n".join(lines)


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit("usage: generate.py <offsets.json> <output.hpp>")
    source = Path(sys.argv[1])
    output = Path(sys.argv[2])
    offsets = json.loads(source.read_text(encoding="utf-8"))
    header = render(offsets, f"Mammoth.Loader/offsets/{source.name}")
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != header:
        output.write_text(header, encoding="utf-8")


if __name__ == "__main__":
    main()
