#!/usr/bin/env python3
"""Read-only inspector for Hills and Rivers Remain YAS resources.

The parser follows the original iOS ARMv6/ARMv7 loader. Unknown bytes are
preserved in the returned structures rather than assigned speculative meaning.
"""
from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

HEADER = struct.Struct("<8I")
HEADER_SIZE = HEADER.size
MAGIC = b"YAS\0"
SLOT_SIZE = 32
FRAME_PREFIX_SIZE = 8


class YasFormatError(ValueError):
    """Raised when a YAS resource violates bounds or structural invariants."""


@dataclass(frozen=True)
class YasTextureRecord:
    index: int
    name_slot: int
    name: str
    raw_hex: str


@dataclass(frozen=True)
class YasFrame:
    index: int
    duration_ticks: int
    texture_ref_count: int
    texture_record_indices: tuple[int, ...]
    unknown_header_bytes_hex: str


@dataclass(frozen=True)
class YasFile:
    version_field: int
    unknown_header_word: int
    frame_count: int
    sections_offset: int
    name_table_bytes: int
    texture_table_bytes: int
    frame_data_bytes: int
    names: tuple[str, ...]
    texture_records: tuple[YasTextureRecord, ...]
    frames: tuple[YasFrame, ...]
    file_size: int

    def to_dict(self) -> dict[str, Any]:
        return asdict(self)


def _decode_name(slot: bytes) -> str:
    nul = slot.find(b"\0")
    if nul < 0:
        raise YasFormatError("texture-name slot is not NUL-terminated")
    return slot[:nul].decode("ascii", errors="replace")


def parse_yas(data: bytes) -> YasFile:
    """Parse one YAS resource, checking every section and reference boundary."""
    if len(data) < HEADER_SIZE:
        raise YasFormatError(f"file is shorter than the {HEADER_SIZE}-byte header")

    magic, version, unknown, frame_count, sections_offset, name_bytes, texture_bytes, frame_bytes = HEADER.unpack_from(data)
    if data[:4] != MAGIC or magic != int.from_bytes(MAGIC, "little"):
        raise YasFormatError("invalid YAS signature")
    if sections_offset < HEADER_SIZE:
        raise YasFormatError("section offset overlaps the header")
    if sections_offset > len(data):
        raise YasFormatError("section offset is beyond end of file")
    if name_bytes % SLOT_SIZE:
        raise YasFormatError("texture-name table length is not a multiple of 32")
    if texture_bytes % SLOT_SIZE:
        raise YasFormatError("texture table length is not a multiple of 32")

    names_start = sections_offset
    names_end = names_start + name_bytes
    textures_end = names_end + texture_bytes
    frames_end = textures_end + frame_bytes
    if names_end > len(data) or textures_end > len(data) or frames_end != len(data):
        raise YasFormatError(
            "section lengths do not match file bounds "
            f"(calculated end 0x{frames_end:x}, file size 0x{len(data):x})"
        )

    names = tuple(
        _decode_name(data[pos:pos + SLOT_SIZE])
        for pos in range(names_start, names_end, SLOT_SIZE)
    )

    texture_records = []
    for index, pos in enumerate(range(names_end, textures_end, SLOT_SIZE)):
        raw = data[pos:pos + SLOT_SIZE]
        name_slot = struct.unpack_from("<I", raw, 0)[0]
        if name_slot >= len(names):
            raise YasFormatError(
                f"texture record {index} references name slot {name_slot}, "
                f"but table has {len(names)} slots"
            )
        texture_records.append(
            YasTextureRecord(index, name_slot, names[name_slot], raw.hex())
        )

    frames = []
    cursor = textures_end
    for frame_index in range(frame_count):
        if cursor + FRAME_PREFIX_SIZE > frames_end:
            raise YasFormatError(f"frame {frame_index} header exceeds frame-data section")

        duration_ticks = struct.unpack_from("<b", data, cursor)[0]
        texture_ref_count = struct.unpack_from("<b", data, cursor + 4)[0]
        if texture_ref_count < 0:
            raise YasFormatError(
                f"frame {frame_index} has negative texture reference count {texture_ref_count}"
            )

        refs_start = cursor + FRAME_PREFIX_SIZE
        refs_end = refs_start + texture_ref_count * 4
        if refs_end > frames_end:
            raise YasFormatError(
                f"frame {frame_index} texture index list exceeds frame-data section"
            )

        indices = tuple(
            struct.unpack_from("<I", data, refs_start + i * 4)[0]
            for i in range(texture_ref_count)
        )
        for texture_index in indices:
            if texture_index >= len(texture_records):
                raise YasFormatError(
                    f"frame {frame_index} references texture record {texture_index}, "
                    f"but table has {len(texture_records)} records"
                )

        unknown = data[cursor + 1:cursor + 4] + data[cursor + 5:cursor + 8]
        frames.append(
            YasFrame(
                frame_index,
                duration_ticks,
                texture_ref_count,
                indices,
                unknown.hex(),
            )
        )
        cursor = refs_end

    if cursor != frames_end:
        raise YasFormatError(
            f"parsed {frame_count} frames but {frames_end - cursor} trailing "
            "frame-data bytes remain"
        )

    return YasFile(
        version, unknown, frame_count, sections_offset, name_bytes, texture_bytes,
        frame_bytes, names, tuple(texture_records), tuple(frames), len(data)
    )


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Inspect a Hills and Rivers Remain .yas file")
    parser.add_argument("file", type=Path, help="input YAS file")
    parser.add_argument("--json", action="store_true", help="print full parsed structure as JSON")
    args = parser.parse_args(argv)

    try:
        result = parse_yas(args.file.read_bytes())
    except (OSError, YasFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json:
        print(json.dumps(result.to_dict(), ensure_ascii=False, indent=2))
    else:
        print(f"File: {args.file}")
        print(f"Size: {result.file_size} bytes")
        print(f"Version field: {result.version_field}")
        print(f"Unknown header word: 0x{result.unknown_header_word:08x}")
        print(f"Frames: {result.frame_count}")
        print(f"Name slots: {len(result.names)} ({result.name_table_bytes} bytes)")
        for index, name in enumerate(result.names):
            print(f"  name[{index}]: {name!r}")
        print(f"Texture records: {len(result.texture_records)} ({result.texture_table_bytes} bytes)")
        print(f"Frame data: {result.frame_data_bytes} bytes")
        print(f"Frame texture references: {sum(f.texture_ref_count for f in result.frames)}")
        print(f"Distinct frame durations: {sorted({f.duration_ticks for f in result.frames})}")
        print("Validation: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
