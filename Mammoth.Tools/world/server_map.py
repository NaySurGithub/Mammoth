"""Build a .mcworld from MapCapture's client-side chunk files."""

import argparse
import json
import os
from pathlib import Path
import struct
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile


def crc_table():
    table = []
    for value in range(256):
        for _ in range(8):
            value = (value >> 1) ^ (0x82F63B78 if value & 1 else 0)
        table.append(value)
    return table


CRC = crc_table()


def masked_crc(record_type, fragment):
    value = CRC[(0xFFFFFFFF ^ record_type) & 255] ^ (0xFFFFFFFF >> 8)
    for byte in fragment:
        value = CRC[(value ^ byte) & 255] ^ (value >> 8)
    value ^= 0xFFFFFFFF
    return (((value >> 15) | (value << 17)) + 0xA282EAD8) & 0xFFFFFFFF


def physical_log(file, record):
    at = 0
    while at < len(record):
        left = 32768 - file.tell() % 32768
        if left < 7:
            file.write(bytes(left))
            left = 32768
        fragment = record[at:at + left - 7]
        end = at + len(fragment) == len(record)
        record_type = (1 if end else 2) if at == 0 else (4 if end else 3)
        file.write(struct.pack("<IHB", masked_crc(record_type, fragment), len(fragment), record_type))
        file.write(fragment)
        at += len(fragment)


def varint(number):
    result = bytearray()
    while number >= 128:
        result.append((number & 127) | 128)
        number >>= 7
    result.append(number)
    return bytes(result)


def length_prefixed(data):
    return varint(len(data)) + data


def write_batch(log, sequence, records):
    record = bytearray(struct.pack("<QI", sequence, len(records)))
    for key, value in records:
        record += b"\x01" + length_prefixed(key) + length_prefixed(value)
    physical_log(log, record)


def read_exact(file, length):
    data = file.read(length)
    if len(data) != length:
        raise ValueError(f"{file.name}: truncated chunk")
    return data


def chunk_records(path):
    with path.open("rb") as file:
        magic, x, z, dimension, count, biome_tag, state, biome_length = struct.unpack(
            "<4siiiIBII", read_exact(file, 29))
        if (magic != b"MCH1" or dimension not in (0, 1, 2) or count > 64 or biome_tag not in (43, 45)
                or not 512 <= biome_length <= 1048576 or (biome_tag == 45 and biome_length != 1024)):
            raise ValueError(f"{path}: invalid chunk header")
        prefix = struct.pack("<ii", x, z)
        if dimension:
            prefix += struct.pack("<i", dimension)
        records = [(prefix + b"\x2c", b"\x2a"),
                   (prefix + bytes([biome_tag]), read_exact(file, biome_length)),
                   (prefix + b"\x36", struct.pack("<I", state))]
        heights = set()
        for _ in range(count):
            y, length = struct.unpack("<bI", read_exact(file, 5))
            if y in heights or not 3 <= length <= 1048576:
                raise ValueError(f"{path}: invalid chunk section length or index")
            heights.add(y)
            data = read_exact(file, length)
            if data[0] != 9 or data[1] not in (1, 2) or data[2] != (y & 255):
                raise ValueError(f"{path}: invalid chunk section header")
            records.append((prefix + struct.pack("<Bb", 47, y), data))
        if file.read(1):
            raise ValueError(f"{path}: trailing chunk bytes")
    return (x, z, dimension), records


def write_database(source, database):
    database.mkdir()
    (database / "CURRENT").write_bytes(b"MANIFEST-000001\n")
    with (database / "MANIFEST-000001").open("wb") as file:
        # comparator, current log number, next file number and last checkpointed sequence
        physical_log(file, b"\x01" + length_prefixed(b"leveldb.BytewiseComparator") + b"\x02\x03\x03\x04\x04\x00")
    chunks = set()
    sequence = 1
    with (database / "000003.log").open("wb") as log:
        for path in sorted(source.glob("*.mch")):
            coordinate, records = chunk_records(path)
            if coordinate in chunks:
                raise ValueError(f"duplicate chunk: {coordinate}")
            chunks.add(coordinate)
            write_batch(log, sequence, records)
            sequence += len(records)
    if not chunks:
        raise ValueError("the recording contains no chunks")
    return chunks


def patch_spawn(metadata, chunks, spawn):
    if len(metadata) < 11 or struct.unpack_from("<I", metadata, 4)[0] != len(metadata) - 8:
        raise ValueError("the template is not a Bedrock level.dat")
    overworld = sorted((x, z) for x, z, dim in chunks if dim == 0)
    if not overworld:
        return metadata
    data = bytearray(metadata)
    slots = []
    use_spawn = spawn is not None and (spawn[0] >> 4, spawn[2] >> 4) in overworld
    for key in ((b"SpawnX", b"SpawnY", b"SpawnZ") if use_spawn else (b"SpawnX", b"SpawnZ")):
        marker = struct.pack("<BH", 3, len(key)) + key
        if data.count(marker) != 1:
            raise ValueError(f"the template must have a single {key.decode()}")
        slots.append(data.index(marker) + len(marker))
    if use_spawn:
        for slot, coordinate in zip(slots, spawn):
            struct.pack_into("<i", data, slot, coordinate)
        return data
    x, z = [struct.unpack_from("<i", data, slot)[0] for slot in slots]
    if (x >> 4, z >> 4) not in overworld:
        cx, cz = min(overworld, key=lambda point: abs(point[0] - (x >> 4)) + abs(point[1] - (z >> 4)))
        struct.pack_into("<i", data, slots[0], cx * 16 + 8)
        struct.pack_into("<i", data, slots[1], cz * 16 + 8)
    return data


def world_metadata(metadata, chunks, title, spawn):
    data = bytearray(patch_spawn(metadata, chunks, spawn))
    key = b"LevelName"
    marker = struct.pack("<BH", 8, len(key)) + key
    if data.count(marker) != 1:
        raise ValueError("the template must have a single LevelName")
    offset = data.index(marker) + len(marker)
    length = struct.unpack_from("<H", data, offset)[0]
    end = offset + 2 + length
    if end >= len(data):
        raise ValueError("the template's LevelName is truncated")
    name = title.encode("utf-8")
    data[offset:end] = struct.pack("<H", len(name)) + name
    struct.pack_into("<I", data, 4, len(data) - 8)
    return data


def export(source, template, output):
    if not source.is_dir() or output.suffix.lower() != ".mcworld":
        raise ValueError("pass a recording folder and a new .mcworld path")
    metadata = template.read_bytes()
    spawn_file = source / "spawn.json"
    spawn = json.loads(spawn_file.read_bytes()) if spawn_file.is_file() else None
    if spawn is not None and (not isinstance(spawn, list) or len(spawn) != 3
                              or any(type(value) is not int or not -(2**31) <= value < 2**31 for value in spawn)):
        raise ValueError("invalid recording spawn coordinates")
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        temp = Path(temp)
        chunks = write_database(source, temp / "db")
        archive_path = temp / "recording.mcworld"
        with ZipFile(archive_path, "w", compression=ZIP_DEFLATED) as archive:
            archive.writestr("level.dat", world_metadata(metadata, chunks, output.stem, spawn))
            archive.writestr("levelname.txt", output.stem)
            for path in sorted((temp / "db").iterdir()):
                archive.write(path, "db/" + path.name)
        os.link(archive_path, output)
    return len(chunks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recording", type=Path, help="directory produced by MapCapture")
    parser.add_argument("template", type=Path, help="level.dat from a fresh vanilla Bedrock world")
    parser.add_argument("output", type=Path, help="new .mcworld file")
    args = parser.parse_args()
    try:
        count = export(args.recording, args.template, args.output)
        print(f"Exported {count} chunks to {args.output}")
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"map export failed: {error}\n")


if __name__ == "__main__":
    main()
