#!/usr/bin/env python3
"""Extract and embed the seven original Free Map EventText portrait textures.

The source ZIP retains its original ZIP-LZMA/Store entries. Python's standard
library extracts those entries; the shared CgBI decoder restores straight RGBA
for SDL at build time. The executable has no ZIP, Python, or SDL_image runtime
dependency.
"""

from __future__ import annotations

import argparse
import pathlib
import tempfile
import zipfile
import zlib

from generate_cgbi_event_text_buttons import decode_cgbi_rgba


# Entry CRCs are copied from the original png.zip central directory and checked
# again after extraction. Order is the native low-name-ID order used by
# EventText's face texture table.
FACE_ASSETS = (
    (0, "freemap_face_alan.png", 0xF18A172A),
    (1, "freemap_face_dean.png", 0xAFE17A78),
    (2, "freemap_face_claude.png", 0xF4C6F6DD),
    (3, "freemap_face_viola.png", 0x5B8FFC12),
    (4, "freemap_face_damon.png", 0x43DB5D04),
    (5, "freemap_face_saki.png", 0xCEB2B834),
    (6, "freemap_face_zelgius.png", 0xD2DA790D),
)


def _format_array(name: str, pixels: bytes) -> str:
    lines = []
    for offset in range(0, len(pixels), 16):
        lines.append(
            "    " + ", ".join(f"0x{value:02X}" for value in pixels[offset : offset + 16])
        )
    return (
        f"inline constexpr std::array<std::uint8_t, {len(pixels)}> {name}{{{{\n"
        + ",\n".join(lines)
        + "\n}};\n"
    )


def generate_header(source_zip: pathlib.Path, output: pathlib.Path) -> None:
    extracted: list[tuple[int, str, int, int, bytes]] = []
    with zipfile.ZipFile(source_zip, "r") as archive:
        available = set(archive.namelist())
        for face_id, filename, expected_crc in FACE_ASSETS:
            if filename not in available:
                raise ValueError(f"{source_zip}: missing original resource {filename}")
            info = archive.getinfo(filename)
            if info.CRC != expected_crc:
                raise ValueError(
                    f"{filename}: central-directory CRC mismatch; "
                    f"expected {expected_crc:08x}, got {info.CRC:08x}"
                )
            png_bytes = archive.read(filename)
            actual_crc = zlib.crc32(png_bytes) & 0xFFFFFFFF
            if actual_crc != expected_crc:
                raise ValueError(
                    f"{filename}: extracted PNG CRC mismatch; "
                    f"expected {expected_crc:08x}, got {actual_crc:08x}"
                )

            with tempfile.TemporaryDirectory() as temporary:
                png_path = pathlib.Path(temporary) / filename
                png_path.write_bytes(png_bytes)
                width, height, rgba = decode_cgbi_rgba(
                    png_path, allow_standard_png=True, expected_dimensions=None
                )
            if len(rgba) != width * height * 4:
                raise ValueError(f"{filename}: decoded RGBA byte count is inconsistent")
            extracted.append((face_id, filename, width, height, rgba))

    header_parts = [
        "#pragma once\n\n",
        "#include <array>\n",
        "#include <cstddef>\n",
        "#include <cstdint>\n\n",
        "namespace hills_and_rivers::platform::sdl3::assets {\n\n",
        "struct EventTextFaceImageView {\n",
        "    int width;\n",
        "    int height;\n",
        "    const std::uint8_t* pixels;\n",
        "    std::size_t byteCount;\n",
        "};\n\n",
        f"inline constexpr std::size_t kEventTextFaceCount = {len(extracted)}u;\n\n",
    ]
    for face_id, filename, _width, _height, rgba in extracted:
        header_parts.append(f"// Native name ID {face_id}: {filename}")
        header_parts.append(chr(10))
        header_parts.append(_format_array(f"kEventTextFace{face_id}Rgba", rgba))
        header_parts.append("\n")
    header_parts.append(
        "inline constexpr std::array<EventTextFaceImageView, kEventTextFaceCount> "
        "kEventTextFaces{{\n"
    )
    for face_id, _filename, width, height, rgba in extracted:
        header_parts.append(
            f"    {{{width}, {height}, kEventTextFace{face_id}Rgba.data(), "
            f"kEventTextFace{face_id}Rgba.size()}},\n"
        )
    header_parts.append("}};\n\n")
    header_parts.append("} // namespace hills_and_rivers::platform::sdl3::assets\n")

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text("".join(header_parts), encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source_zip", type=pathlib.Path)
    parser.add_argument("output_header", type=pathlib.Path)
    args = parser.parse_args()
    try:
        generate_header(args.source_zip, args.output_header)
    except (OSError, ValueError, zipfile.BadZipFile, NotImplementedError) as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
