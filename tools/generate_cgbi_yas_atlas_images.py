#!/usr/bin/env python3
"""Decode optional YAS atlas PNGs and embed premultiplied RGBA resources.

The original YAS records reference three fixed atlas names. This generator
keeps the Windows build usable when an atlas is unavailable: missing images
produce an empty view and the SDL host retains its frame-geometry fallback.
When an original CgBI or standard RGBA8 PNG is supplied, its pixels are embedded
at build time; the executable has no Python or SDL_image runtime dependency.
"""

from __future__ import annotations

import argparse
import pathlib
import re

try:
    from generate_cgbi_event_text_buttons import decode_cgbi_rgba
except ModuleNotFoundError:
    from tools.generate_cgbi_event_text_buttons import decode_cgbi_rgba


ATLAS_NAMES = (
    ("cannon_001.png", "kCannon001Rgba"),
    ("effect_001.png", "kEffect001Rgba"),
    ("effect_003.png", "kEffect003Rgba"),
    ("base_flash.png", "kBaseFlashRgba"),
    ("effect_002.png", "kEffect002Rgba"),
    ("effect_004.png", "kEffect004Rgba"),
    ("sound_seekbar.png", "kSoundSeekbarRgba"),
)
MAX_ATLAS_PIXELS = 16_777_216


def _format_array(name: str, pixels: bytes) -> str:
    lines = []
    for offset in range(0, len(pixels), 16):
        values = ", ".join(
            f"0x{value:02X}" for value in pixels[offset : offset + 16]
        )
        lines.append("    " + values)
    return (
        f"inline constexpr std::array<std::uint8_t, {len(pixels)}> {name}{{{{\n"
        + ",\n".join(lines)
        + "\n}};\n"
    )


def generate_header(source_dir: pathlib.Path, output: pathlib.Path) -> None:
    arrays: list[str] = []
    entries: list[str] = []

    for filename, symbol in ATLAS_NAMES:
        source = source_dir / filename
        if not source.is_file():
            entries.append(
                f'    {{"{filename}", 0, 0, nullptr, 0u}},'
            )
            continue

        width, height, rgba = decode_cgbi_rgba(
            source,
            allow_standard_png=True,
            expected_dimensions=None,
            premultiplied_output=True,
        )
        if width <= 0 or height <= 0 or width * height > MAX_ATLAS_PIXELS:
            raise ValueError(
                f"{source}: atlas dimensions {width}x{height} exceed "
                f"the supported pixel limit {MAX_ATLAS_PIXELS}"
            )
        expected_bytes = width * height * 4
        if len(rgba) != expected_bytes:
            raise ValueError(
                f"{source}: decoded byte count {len(rgba)} does not match "
                f"{expected_bytes}"
            )

        arrays.append(_format_array(symbol, rgba))
        entries.append(
            f'    {{"{filename}", {width}, {height}, {symbol}.data(), '
            f"{symbol}.size()}},"
        )

    header = (
        "#pragma once\n\n"
        "#include <array>\n"
        "#include <cstddef>\n"
        "#include <cstdint>\n\n"
        "namespace hills_and_rivers::platform::sdl3::assets {\n\n"
        "struct YasAtlasImageView {\n"
        "    const char* name;\n"
        "    int width;\n"
        "    int height;\n"
        "    const std::uint8_t* rgba; // premultiplied RGBA8\n"
        "    std::size_t byteCount;\n"
        "};\n\n"
        + "\n".join(arrays)
        + ("\n" if arrays else "")
        + "inline constexpr std::array<YasAtlasImageView, 7> "
        "kYasAtlasImages{{\n"
        + "\n".join(entries)
        + "\n}};\n\n"
        "} // namespace hills_and_rivers::platform::sdl3::assets\n"
    )
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header, encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source_directory", type=pathlib.Path)
    parser.add_argument("output_header", type=pathlib.Path)
    args = parser.parse_args()
    try:
        generate_header(args.source_directory, args.output_header)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
