#!/usr/bin/env python3
"""Decode and embed the original EventText CommonWindow CgBI atlas."""

from __future__ import annotations

import argparse
import hashlib
import pathlib

from generate_cgbi_event_text_buttons import decode_cgbi_rgba


EXPECTED_SHA256 = "1d6a264913c1e21c56bd9b7aff026a0b5a566955e5618feee9dab14869a0dad2"


def format_array(name: str, pixels: bytes) -> str:
    lines = []
    for offset in range(0, len(pixels), 16):
        values = ", ".join(f"0x{value:02X}" for value in pixels[offset : offset + 16])
        lines.append("    " + values)
    return (
        f"inline constexpr std::array<std::uint8_t, {len(pixels)}> {name}{{{{\n"
        + ",\n".join(lines)
        + "\n}};\n"
    )


def generate_header(source: pathlib.Path, output: pathlib.Path) -> None:
    actual_sha256 = hashlib.sha256(source.read_bytes()).hexdigest()
    if actual_sha256 != EXPECTED_SHA256:
        raise ValueError(
            f"{source}: SHA-256 mismatch; expected {EXPECTED_SHA256}, got {actual_sha256}"
        )

    width, height, rgba = decode_cgbi_rgba(
        source, expected_dimensions=(128, 128)
    )
    header = (
        "#pragma once\n\n"
        "#include <array>\n"
        "#include <cstdint>\n\n"
        "namespace hills_and_rivers::platform::sdl3::assets {\n\n"
        f"inline constexpr int kEventTextWindowWidth = {width};\n"
        f"inline constexpr int kEventTextWindowHeight = {height};\n"
        + format_array("kEventTextWindowRgba", rgba)
        + "\n} // namespace hills_and_rivers::platform::sdl3::assets\n"
    )
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header, encoding="utf-8", newline="\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source_png", type=pathlib.Path)
    parser.add_argument("output_header", type=pathlib.Path)
    args = parser.parse_args()
    try:
        generate_header(args.source_png, args.output_header)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
