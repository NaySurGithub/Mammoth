"""Ports an offsets file to another game build.

Usage:
    uv run --with pefile --with capstone Mammoth.Tools/offsets/port.py \\
        Mammoth.Loader/offsets/26.63.json old/Minecraft.Windows.exe new/Minecraft.Windows.exe 26.70

Every function and site gets a signature cut from the old executable: whole instructions from the address on, with
the bytes that move between builds (rip-relative displacements, call and jump targets) as wildcards, grown until it
is unique in the old executable. Found once in the new executable, its address carries over. Signatures that match
nothing or several places are tried again looser, with every 32-bit displacement wildcarded, and flagged.

Fields, vtable slots and values can't be found that way: they are copied and listed for checking by hand.
Writes Mammoth.Loader/offsets/<version>.json next to the source, never over an existing file, and prints a report.
"""

import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

import pefile
from capstone import CS_ARCH_X86, CS_MODE_64, Cs
from capstone import x86_const

CODE = ("function", "site")
MIN_SIGNATURE = 16
MAX_SIGNATURE = 192
FINGERPRINT_SIZE = 16


class Image:
    def __init__(self, path: str):
        self.pe = pefile.PE(path, fast_load=True)
        self.pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_RESOURCE"]])
        text = next(s for s in self.pe.sections if s.Characteristics & 0x20000000)
        self.text = text.get_data()
        self.text_rva = text.VirtualAddress
        self.disassembler = Cs(CS_ARCH_X86, CS_MODE_64)
        self.disassembler.detail = True

    def build(self) -> str:
        for info in getattr(self.pe, "VS_FIXEDFILEINFO", []):
            high, low = info.FileVersionMS, info.FileVersionLS
            return f"{high >> 16}.{high & 0xFFFF}.{low >> 16}.{low & 0xFFFF}"
        sys.exit("the executable has no version resource")

    def bytes_at(self, rva: int, size: int) -> bytes:
        offset = rva - self.text_rva
        return self.text[offset:offset + size]

    def instructions(self, rva: int, size: int):
        return self.disassembler.disasm(self.bytes_at(rva, size), rva)


@dataclass
class Signature:
    pattern: bytes
    mask: bytes  # 1 keeps the byte, 0 is a wildcard

    def regex(self) -> re.Pattern:
        parts = [re.escape(bytes([byte])) if keep else b"." for byte, keep in zip(self.pattern, self.mask)]
        return re.compile(b"".join(parts), re.DOTALL)


def signature(image: Image, rva: int, loose: bool) -> list[Signature]:
    """Growing signatures from rva, one per instruction boundary past MIN_SIGNATURE."""
    pattern = bytearray()
    mask = bytearray()
    grown = []
    for instruction in image.instructions(rva, MAX_SIGNATURE + 16):
        keep = [1] * instruction.size
        moving = []
        if instruction.disp_size and (loose or any(
                operand.type == x86_const.X86_OP_MEM and operand.mem.base == x86_const.X86_REG_RIP
                for operand in instruction.operands)):
            moving.append((instruction.disp_offset, instruction.disp_size))
        if instruction.imm_size and instruction.group(x86_const.X86_GRP_BRANCH_RELATIVE):
            moving.append((instruction.imm_offset, instruction.imm_size))
        for offset, size in moving:
            for index in range(offset, offset + size):
                keep[index] = 0
        pattern += instruction.bytes
        mask += bytes(keep)
        if len(pattern) >= MIN_SIGNATURE:
            grown.append(Signature(bytes(pattern), bytes(mask)))
        if len(pattern) >= MAX_SIGNATURE:
            break
    return grown


def find(image: Image, candidate: Signature) -> list[int]:
    return [image.text_rva + match.start() for match in candidate.regex().finditer(image.text)]


def port(old: Image, new: Image, rva: int, loose: bool) -> tuple[list[int], int]:
    """Matches in the new image for the shortest signature unique in the old one, and its length."""
    for candidate in signature(old, rva, loose):
        if len(find(old, candidate)) == 1:
            return find(new, candidate), len(candidate.pattern)
    return [], 0


def main() -> None:
    if len(sys.argv) != 5:
        sys.exit("usage: port.py <offsets.json> <old exe> <new exe> <version>")
    source = Path(sys.argv[1])
    old = Image(sys.argv[2])
    new = Image(sys.argv[3])
    target = source.with_name(f"{sys.argv[4]}.json")
    if target.exists():
        sys.exit(f"{target} exists already")

    offsets = json.loads(source.read_text(encoding="utf-8"))
    if offsets["build"] != old.build():
        sys.exit(f"{source} is for {offsets['build']}, the old executable is {old.build()}")
    offsets["build"] = new.build()

    found, loose, missing, by_hand = [], [], [], []
    for group, entries in offsets.items():
        if group == "build":
            continue
        for name, entry in entries.items():
            label = f"{group}::{name}"
            kind = next((kind for kind in CODE if kind in entry), None)
            if kind is None:
                by_hand.append(label)
                continue
            rva = int(entry[kind], 0)
            report = found
            matches, size = port(old, new, rva, loose=False)
            if len(matches) != 1:
                report = loose
                matches, size = port(old, new, rva, loose=True)
            if len(matches) != 1:
                missing.append(f"{label} {rva:#x}: {len(matches)} matches")
                entry[kind] = "0x0"
                entry["fingerprint"] = "00"
                continue
            report.append(f"{label} {rva:#x} -> {matches[0]:#x} ({size} bytes)")
            entry[kind] = f"{matches[0]:#X}".replace("0X", "0x")
            entry["fingerprint"] = " ".join(f"{byte:02X}" for byte in new.bytes_at(matches[0], FINGERPRINT_SIZE))

    target.write_text(json.dumps(offsets, indent=4) + "\n", encoding="utf-8")
    print(f"{target}: {old.build()} -> {new.build()}\n")
    for title, lines in (("found", found), ("found loosely, check them", loose), ("not found, left at 0", missing),
                         ("fields, vtable slots and values copied as is, check them by hand", by_hand)):
        if lines:
            print(f"{title}:")
            for line in lines:
                print(f"  {line}")
            print()


if __name__ == "__main__":
    main()
