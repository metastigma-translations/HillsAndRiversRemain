#!/usr/bin/env python3
"""Validate the game's original button artwork and embed its RGBA pixels.

The original files were Apple CgBI PNGs. They are checked in as canonical,
pixel-identical straight-RGBA PNGs after exact offline decoding. This build-time
converter uses only Python's standard library; the Windows executable has no
Python or SDL_image runtime dependency.
"""

from __future__ import annotations

import argparse
import hashlib
import pathlib
import struct
import zlib


PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def _paeth(left: int, above: int, upper_left: int) -> int:
    prediction = left + above - upper_left
    distances = (
        abs(prediction - left),
        abs(prediction - above),
        abs(prediction - upper_left),
    )
    if distances[0] <= distances[1] and distances[0] <= distances[2]:
        return left
    if distances[1] <= distances[2]:
        return above
    return upper_left


def decode_cgbi_rgba(
    path: pathlib.Path,
    *,
    allow_standard_png: bool = False,
    expected_dimensions: tuple[int, int] | None = (128, 64),
    premultiplied_output: bool = False,
) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"{path}: invalid PNG signature")

    offset = len(PNG_SIGNATURE)
    saw_cgbi = False
    width = height = bit_depth = colour_type = None
    interlace = None
    compressed = bytearray()

    while offset < len(data):
        if offset + 12 > len(data):
            raise ValueError(f"{path}: truncated PNG chunk header")
        length = struct.unpack_from(">I", data, offset)[0]
        chunk_type = data[offset + 4 : offset + 8]
        chunk_start = offset + 8
        chunk_end = chunk_start + length
        crc_end = chunk_end + 4
        if crc_end > len(data):
            raise ValueError(f"{path}: truncated {chunk_type!r} chunk")
        payload = data[chunk_start:chunk_end]
        if chunk_type == b"CgBI":
            saw_cgbi = True
        elif chunk_type == b"IHDR":
            if length != 13:
                raise ValueError(f"{path}: malformed IHDR")
            width, height, bit_depth, colour_type, compression, filtering, interlace = (
                struct.unpack(">IIBBBBB", payload)
            )
            if compression != 0 or filtering != 0:
                raise ValueError(f"{path}: unsupported PNG compression/filter method")
        elif chunk_type == b"IDAT":
            compressed.extend(payload)
        elif chunk_type == b"IEND":
            break
        offset = crc_end

    if not saw_cgbi and not allow_standard_png:
        raise ValueError(f"{path}: expected original Apple CgBI encoding")
    if expected_dimensions is None:
        valid_dimensions = (
            width is not None and height is not None and width > 0 and height > 0
        )
        expected_label = "positive"
    else:
        expected_width, expected_height = expected_dimensions
        valid_dimensions = (width, height) == (expected_width, expected_height)
        expected_label = f"{expected_width}x{expected_height}"
    if not valid_dimensions or bit_depth != 8 or colour_type != 6 or interlace != 0:
        raise ValueError(
            f"{path}: expected non-interlaced {expected_label} RGBA8, got "
            f"{width}x{height}, depth={bit_depth}, colour={colour_type}, "
            f"interlace={interlace}"
        )
    if not compressed:
        raise ValueError(f"{path}: no IDAT image data")

    try:
        if saw_cgbi:
            decoder = zlib.decompressobj(-15)
            filtered = decoder.decompress(bytes(compressed)) + decoder.flush()
        else:
            filtered = zlib.decompress(bytes(compressed))
    except zlib.error as exc:
        format_name = "CgBI raw-DEFLATE" if saw_cgbi else "PNG zlib"
        raise ValueError(f"{path}: invalid {format_name} image stream: {exc}") from exc

    stride = width * 4
    expected = height * (stride + 1)
    if len(filtered) != expected:
        raise ValueError(
            f"{path}: decoded data length {len(filtered)} does not match {expected}"
        )

    rows: list[bytearray] = []
    cursor = 0
    previous = bytearray(stride)
    for _ in range(height):
        filter_type = filtered[cursor]
        cursor += 1
        scanline = bytearray(filtered[cursor : cursor + stride])
        cursor += stride

        if filter_type == 1:  # Sub
            for index in range(stride):
                left = scanline[index - 4] if index >= 4 else 0
                scanline[index] = (scanline[index] + left) & 0xFF
        elif filter_type == 2:  # Up
            for index in range(stride):
                scanline[index] = (scanline[index] + previous[index]) & 0xFF
        elif filter_type == 3:  # Average
            for index in range(stride):
                left = scanline[index - 4] if index >= 4 else 0
                above = previous[index]
                scanline[index] = (scanline[index] + ((left + above) // 2)) & 0xFF
        elif filter_type == 4:  # Paeth
            for index in range(stride):
                left = scanline[index - 4] if index >= 4 else 0
                above = previous[index]
                upper_left = previous[index - 4] if index >= 4 else 0
                scanline[index] = (
                    scanline[index] + _paeth(left, above, upper_left)
                ) & 0xFF
        elif filter_type != 0:
            raise ValueError(f"{path}: unsupported PNG filter {filter_type}")

        rows.append(scanline)
        previous = scanline

    rgba = bytearray(width * height * 4)
    output = 0
    for row in rows:
        for index in range(0, len(row), 4):
            if saw_cgbi:
                blue, green, red, alpha = row[index : index + 4]
                if premultiplied_output:
                    # CgBI's native byte stream is already premultiplied BGRA.
                    pass
                elif alpha == 0:
                    red = green = blue = 0
                elif alpha != 255:
                    red = min(255, (red * 255 + alpha // 2) // alpha)
                    green = min(255, (green * 255 + alpha // 2) // alpha)
                    blue = min(255, (blue * 255 + alpha // 2) // alpha)
            else:
                red, green, blue, alpha = row[index : index + 4]
                if premultiplied_output and alpha != 255:
                    red = (red * alpha + 127) // 255
                    green = (green * alpha + 127) // 255
                    blue = (blue * alpha + 127) // 255
            rgba[output : output + 4] = bytes((red, green, blue, alpha))
            output += 4

    return width, height, bytes(rgba)


def _format_array(name: str, pixels: bytes) -> str:
    lines = []
    for offset in range(0, len(pixels), 16):
        lines.append("    " + ", ".join(f"0x{value:02X}" for value in pixels[offset : offset + 16]))
    body = ",\n".join(lines)
    return (
        f"inline constexpr std::array<std::uint8_t, {len(pixels)}> {name}{{{{\n"
        f"{body}\n"
        "}};\n"
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("skip_png", type=pathlib.Path)
    parser.add_argument("log_png", type=pathlib.Path)
    parser.add_argument("output_header", type=pathlib.Path)
    args = parser.parse_args()

    try:
        expected_hashes = {
            args.skip_png: "fa641ad015cab3afe84e533c3b92c6a9a7bbad890bc9e028ff2d8918998cf802",
            args.log_png: "8236afc0c7f6fde0753332eb188ff5a56cf298726cfe858ea033273cf993d8a9",
        }
        for asset_path, expected_hash in expected_hashes.items():
            actual_hash = hashlib.sha256(asset_path.read_bytes()).hexdigest()
            if actual_hash != expected_hash:
                raise ValueError(
                    f"{asset_path}: SHA-256 mismatch; expected {expected_hash}, "
                    f"got {actual_hash}"
                )

        skip_width, skip_height, skip_rgba = decode_cgbi_rgba(
            args.skip_png, allow_standard_png=True)
        log_width, log_height, log_rgba = decode_cgbi_rgba(
            args.log_png, allow_standard_png=True)
        if (skip_width, skip_height) != (log_width, log_height):
            raise ValueError("Skip and Log resources have different dimensions")

        header = (
            "#pragma once\n\n"
            "#include <array>\n"
            "#include <cstdint>\n\n"
            "namespace hills_and_rivers::platform::sdl3::assets {\n\n"
            f"inline constexpr int kEventTextButtonWidth = {skip_width};\n"
            f"inline constexpr int kEventTextButtonHeight = {skip_height};\n"
            "inline constexpr int kEventTextButtonVisibleHeight = 48;\n\n"
            + _format_array("kEventTextSkipButtonRgba", skip_rgba)
            + "\n"
            + _format_array("kEventTextLogButtonRgba", log_rgba)
            + "\n} // namespace hills_and_rivers::platform::sdl3::assets\n"
        )
        args.output_header.parent.mkdir(parents=True, exist_ok=True)
        args.output_header.write_text(header, encoding="utf-8", newline="\n")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
