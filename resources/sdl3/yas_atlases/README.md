# Original YAS texture atlases

These are the original, unmodified Apple CgBI PNG resources extracted from the
companion repository:

- `cannon_001.png` — 256×128, 28,094 bytes
- `effect_001.png` — 512×256, 187,889 bytes
- `effect_003.png` — 512×256, 104,153 bytes

Source archive:
`metastigma-translations/HillsAndRiversRemainFiles`
`Payload/国破れて山河.app/png.zip`
Git blob SHA: `32581eab5b526cce1eecb74fd90f6beaa45815f0`

The SDL3 build decodes the original CgBI premultiplied-BGRA stream to
premultiplied RGBA and embeds it at build time. The Windows executable has no
Python or SDL_image runtime dependency. Textured YAS frames use the native
premultiplied blend mode, source atlas rectangles, signed U/V flips, and the
per-record RGBA modulation byte. If an atlas cannot be uploaded by the
renderer, the existing YAS geometry fallback remains available.
