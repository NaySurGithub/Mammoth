"""Writes a dlltool .def for php8ts.dll where every __vectorcall export also answers to its plain name.

Usage: imports.py <php8ts.dll> <output.def>

msvc builds php with ZEND_FASTCALL as __vectorcall, exported as name@@bytes, and gcc has no __vectorcall.
For the integer, pointer and scalar float arguments php passes, __vectorcall and the x64 convention agree,
so the plain name can import the decorated function as is.
"""

import struct
import sys
from pathlib import Path

IMAGE_SCN_MEM_EXECUTE = 0x20000000


def read_exports(image: bytes) -> tuple[str, list[tuple[str, bool]]]:
    pe = struct.unpack_from("<I", image, 0x3C)[0]
    sections_count = struct.unpack_from("<H", image, pe + 6)[0]
    optional_size = struct.unpack_from("<H", image, pe + 20)[0]
    optional = pe + 24
    export_rva = struct.unpack_from("<I", image, optional + 112)[0]

    sections = []
    for index in range(sections_count):
        header = pe + 24 + optional_size + index * 40
        virtual_size, virtual_address, _, raw_pointer = struct.unpack_from("<IIII", image, header + 8)
        characteristics = struct.unpack_from("<I", image, header + 36)[0]
        sections.append((virtual_address, max(virtual_size, 1), raw_pointer, characteristics))

    def section_of(rva: int):
        for section in sections:
            if section[0] <= rva < section[0] + section[1]:
                return section
        raise ValueError(f"rva {rva:#x} is in no section")

    def offset(rva: int) -> int:
        address, _, raw, _ = section_of(rva)
        return rva - address + raw

    def string(rva: int) -> str:
        start = offset(rva)
        return image[start:image.index(b"\0", start)].decode("ascii")

    directory = offset(export_rva)
    name_rva = struct.unpack_from("<I", image, directory + 12)[0]
    names_count = struct.unpack_from("<I", image, directory + 24)[0]
    functions_rva, names_rva, ordinals_rva = struct.unpack_from("<III", image, directory + 28)

    exports = []
    for index in range(names_count):
        name = string(struct.unpack_from("<I", image, offset(names_rva) + index * 4)[0])
        ordinal = struct.unpack_from("<H", image, offset(ordinals_rva) + index * 2)[0]
        function = struct.unpack_from("<I", image, offset(functions_rva) + ordinal * 4)[0]
        is_code = (section_of(function)[3] & IMAGE_SCN_MEM_EXECUTE) != 0
        exports.append((name, is_code))
    return string(name_rva), exports


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit("usage: imports.py <php8ts.dll> <output.def>")
    library, exports = read_exports(Path(sys.argv[1]).read_bytes())
    lines = [f"LIBRARY {library}", "EXPORTS"]
    for name, is_code in exports:
        kind = "" if is_code else " DATA"
        if "@@" in name:
            lines.append(f"    {name.split('@@')[0]} == {name}{kind}")
        else:
            lines.append(f"    {name}{kind}")
    Path(sys.argv[2]).write_text("\n".join(lines) + "\n", encoding="ascii")


if __name__ == "__main__":
    main()
