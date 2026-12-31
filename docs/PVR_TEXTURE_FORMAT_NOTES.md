# Native PVR texture format and loader

## Archive inventory

The retained universal Mach-O contains the PVR loader and concrete resource-name templates. The full companion source repository metastigma-translations/HillsAndRiversRemainFiles stores the original iOS app resources under Payload/国破れて山河.app/. Its GitHub tree contains the split PVR archive pvr.zip.001 through pvr.zip.004 beside dat.zip, yas.zip and png.zip.

The user's file_catalog.csv is an inventory of the fully extracted local tree, not the physical GitHub tree. It records **683 .pvr files (119,456,700 bytes)** directly under Payload/国破れて山河.app/ after extraction. Therefore the full original resource corpus does contain PVR payloads. Earlier statements that the materialized ZIP had no PVR files refer only to a separate, deliberately reduced Library archive used during the initial parser investigation; they must not be generalized to the companion source repository.

The PVR file inventory is confirmed by the user's extracted catalogue. A production PVR byte fixture has not yet been fetched and parsed in this code branch, so do not claim byte-for-byte validation of the 683 original payloads until that test is performed.

Retained resource-name templates include:
- map_st%d_special_bases.pvr
- map_st%d_special_bases02.pvr
- map_fr%d_special_bases.pvr
- map_fr%d_special_bases01.pvr
- map_fr%d_special_bases02.pvr
- map_st%02d_%d_%d.pvr
- map_fr%02d_%d_%d.pvr
- map_end_%d_%d.pvr
- map_st00_%d_%d.pvr
- map_st%02d_%d_%d_02.pvr
- map_st06_2_1_02.pvr
- map_st08_%d_%d_02.pvr

The native code has separate UIImage-backed and PVR-backed texture paths. Texture::load(NSString*) delegates to createTexture; Texture::loadPvr(NSString*) binds a GL texture and uses PVRLoader.

## ARMv7 and ARMv6 call sites

| Native routine | ARMv7 | ARMv6 |
|---|---:|---:|
| PVRLoader::LoadFromMemory(void const*) | 0xDBCD0 | 0xDDA68 |
| PVRLoader::Submit() | 0xDBE34 | 0xDDBD4 |
| Texture::loadPvr(NSString*) | 0x58CEC | 0x5A278 |
| Texture::draw(float,float,float,float) const | 0x589A0 | 0x59F1C |

Both slices implement the same header offsets, accepted format codes, mip arithmetic and compressed upload order.

## Exact PVR v2 subset

The loader consumes a 52-byte legacy PVR header followed immediately by compressed data. It is not the newer PVR v3 header.

| File offset | Native read | Meaning used by loader |
|---:|---|---|
| 0x04 | little-endian u32 | height |
| 0x08 | little-endian u32 | width |
| 0x0C | not read | mip-count field ignored |
| 0x10 | first byte | pixel-format code; only 24 and 25 accepted |
| 0x14 | little-endian u32 | declared compressed payload byte count |
| 0x28 | little-endian u32 | raw alpha-mask word; native stores only nonzero/not-zero |
| 0x2C | little-endian u32 | magic 0x21525650, bytes PVR! |
| 0x34 | fixed payload start | first compressed mip byte |

The loader reads width and height from +0x08/+0x04. It reads only the first byte at +0x10 for the format. The nominal header-size word at +0x00, bit count at +0x18, RGB masks at +0x1C..+0x24 and surface count at +0x30 are not used in the observed path.

### Accepted format mapping

- Format byte 24 maps to GL internal format 0x8C03, GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG.
- Format byte 25 maps to GL internal format 0x8C02, GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG.
- Other format bytes are rejected.

### Mip layout

The loader ignores the header mip-count field. It derives the number and size of mip levels from the declared compressed payload size. Both formats use 8 bytes per PVRTC block and minimum block counts of 2 in each dimension.

Format 24 (2bpp):
\`\`\`text
blocksX = max(width >> 3, 2)
blocksY = max(height >> 2, 2)
levelBytes = blocksX * blocksY * 8
\`\`\`

Format 25 (4bpp):
\`\`\`text
blocksX = max(width >> 2, 2)
blocksY = max(height >> 2, 2)
levelBytes = blocksX * blocksY * 8
\`\`\`

Levels are sequential. After each level, width and height are both shifted right by one and clamped to at least 1. The loader accumulates bytes until the sum is >= the header's declared payload size, or until its 16-entry level table fills. Each entry stores the level's byte count and pointer into the payload.

PVRLoader::Submit calls glCompressedTexImage2D once per inferred mip level in ascending order. Arguments include GL_TEXTURE_2D, level index, mapped internal format, level dimensions, border zero, that level's byte count and payload address. Texture::loadPvr sets wrap S/T to GL_CLAMP_TO_EDGE. The separate Texture::filter(int) path sets both minification and magnification filters.

## 2D texture draw contract visible in the binary

Texture::draw(x,y,w,h) obtains four texture coordinates, applies native horizontal/vertical flip swaps when the corresponding object flags are set, then submits:
- two-component float texture coordinates with glTexCoordPointer;
- two-component float vertices with glVertexPointer;
- glDrawElements(GL_TRIANGLE_FAN, 4, GL_UNSIGNED_SHORT, four quad indices).

This is a textured four-vertex quad. It establishes a minimum renderer contract: compressed texture upload (or an explicit decode path), sampler filter/wrap, UV rectangle/flips, and 2D textured quad. It does not establish the whole game's blend, projection, clipping, render-target or ordering contract; those must be recovered from actual draw callers and GL state setup before fixing a renderer API.

## Portable parser

core/resources/pvr_texture.hpp implements a bounded non-owning parser for this observed subset. It returns dimensions, format/GL internal format, raw alpha-mask word, mip dimensions/byte lengths/payload offsets and trailing-byte count. It does not copy, decode or upload compressed pixels; input storage must outlive the view.

Seven synthetic native groups cover both accepted formats, GL mapping, minimum PVRTC blocks, inferred mip sequence/offsets, alpha mask, ignored mip-count field, trailing bytes and malformed/truncated headers.

The parser deliberately adds memory-safety checks not shown in the original pointer-based loader: null/truncated input, zero dimensions, zero payload, physical payload truncation and a declared payload requiring more than 16 levels are rejected. These are portable safety boundaries, not claims that the original loader made the same checks. A PVR fixture from the full asset set is still needed for byte-for-byte production validation.


## Instruction-level cross-check and adjacent Texture methods

The dedicated disassembly audit is now recorded in [RENDERER_NATIVE_PATH_AUDIT.md](RENDERER_NATIVE_PATH_AUDIT.md). The key paired addresses are:

| Method | ARMv7 | ARMv6 |
|---|---:|---:|
| PVRLoader::LoadFromMemory | 0xDBCD0 | 0xDDA68 |
| PVRLoader::Submit | 0xDBE34 | 0xDDBD4 |
| Texture::loadPvr | 0x58CEC | 0x5A278 |
| Texture::getCoord | 0x58858 | 0x59DCC |
| Texture::filter | 0x58964 | 0x59ED8 |
| Texture::draw(float,float,float,float) | 0x589A0 | 0x59F1C |
| createTextureFromImage | 0x0B528 | 0x0BE38 |

Both slices were disassembled, not just symbol-listed. The PVR loader's mip table has 16 entries of (level byte count, payload pointer); Submit iterates this table and uploads each entry. The same Texture wrapper also has a separately proven UIImage/CoreGraphics RGBA upload path. The exact operations and what remains unknown are in the linked audit.
