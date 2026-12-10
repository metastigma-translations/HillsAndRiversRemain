# Native texture and 2D draw path — disassembly audit

Date: 2026-12-10  
Scope: the original universal Mach-O's PVR loader, ipl::Texture PVR/UIImage upload wrappers, texture sampler helper and textured-quad draw method. This is a bounded native-code audit, not a complete renderer reconstruction.

## 1. Exact input artifacts and reproducibility

The materialized source ZIP was inspected directly:

- ZIP: Hills and Rivers Remain.zip
- ZIP SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62
- ZIP members excluding directory records: 337
- Uncompressed bytes: 8,741,356
- Relevant inventory: 171 PNG, 87 YAS, 61 STRINGS, 5 DAT, 5 PLIST, 1 NIB, 1 CRC, 6 extensionless files
- PVR/PVRTC file members: zero

The executable extracted from Payload/国破れて山河.app/国破れて山河 is 4,047,536 bytes, SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de. The universal Mach-O header reports two slices: ARMv6 (file offset 4096, size 2,024,144) and ARMv7 (file offset 2,031,616, size 2,015,920).

The disassembly pass used LLVM's Mach-O disassembler separately for both slices:

    llvm-objdump --macho --arch=armv7 --disassemble --symbolize-operands GAME_MACHO
    llvm-objdump --macho --arch=armv6 --disassemble --symbolize-operands GAME_MACHO

The function addresses below are virtual addresses as shown in the corresponding slice's disassembly, not file offsets. The ARMv6 and ARMv7 instruction paths were compared at each listed method.

## 2. Methods actually disassembled

| Native method | ARMv7 | ARMv6 | What was read |
|---|---:|---:|---|
| PVRLoader::LoadFromMemory(void const*) | 0xDBCD0 | 0xDDA68 | Header checks, accepted format codes, dimensions, alpha flag, payload length, mip-size loop and success/failure returns |
| PVRLoader::Submit() | 0xDBE34 | 0xDDBD4 | Per-level glCompressedTexImage2D arguments and mip dimension progression |
| Texture::loadPvr(NSString*) | 0x58CEC | 0x5A278 | Texture disposal/create/bind, file-load/submit calls, wrap parameters and stored dimensions |
| Texture::getCoord() const | 0x58858 | 0x59DCC | Default coordinate copy and alternate coordinate-array path |
| Texture::filter(int) const | 0x58964 | 0x59ED8 | The two sampler filter writes |
| Texture::draw(float,float,float,float) const | 0x589A0 | 0x59F1C | Draw gate, UV generation/flip swaps, vertex and UV pointers, indexed quad submission |
| createTextureFromImage(UIImage*,int,unsigned long&,unsigned long&) | 0x0B528 | 0x0BE38 | CoreGraphics bitmap creation/draw, RGBA byte buffer, uncompressed GL upload and wrap parameters |

These are instruction-level findings from the executable, not conclusions inferred from symbol names alone.

## 3. PVR v2 loader: exact fields and accepted formats

PVRLoader::LoadFromMemory is the legacy PVR v2 path. It reads the 32-bit word at file offset +0x2C and checks its four bytes for PVR! (little-endian word 0x21525650). It then reads only the first byte at +0x10 as the pixel-format selector.

| File offset | Read performed by the native routine | Confirmed use |
|---:|---|---|
| +0x04 | little-endian u32 | Height |
| +0x08 | little-endian u32 | Width |
| +0x0C | Not read in this path | Header mip-count field is ignored |
| +0x10 | One byte | Only 24 and 25 are accepted |
| +0x14 | little-endian u32 | Declared compressed payload byte count |
| +0x28 | little-endian u32 | Stored by the wrapper as a boolean nonzero alpha-mask flag |
| +0x2C | little-endian u32 | PVR! magic |
| +0x34 | Fixed pointer increment of 52 bytes | First compressed payload byte |

Accepted format mapping:

- Byte 24 → GL internal format 0x8C03, GL_COMPRESSED_RGBA_PVRTC_2BPPV1_IMG.
- Byte 25 → GL internal format 0x8C02, GL_COMPRESSED_RGBA_PVRTC_4BPPV1_IMG.
- Every other format byte follows the native failure branch.

This proves the accepted subset of this PVRLoader path. It does not prove that no other resource loader or format exists elsewhere in the game.

## 4. Native mip-size arithmetic

Each compressed PVRTC block contributes 8 bytes. The native code enforces a minimum of two blocks in both dimensions.

For format 24 (2bpp):

    blocksX = max(width >> 3, 2)
    blocksY = max(height >> 2, 2)
    levelBytes = blocksX * blocksY * 8

For format 25 (4bpp):

    blocksX = max(width >> 2, 2)
    blocksY = max(height >> 2, 2)
    levelBytes = blocksX * blocksY * 8

After each level, width and height are both shifted right by one and clamped to at least 1. The native code appends a level entry containing its byte count and a pointer into the payload. It increments the level count and continues while the accumulated level bytes are below the header's declared byte count, with a 16-entry table limit.

Important distinction: the native method receives only a data pointer, not a buffer length, and performs no physical-input-bounds check. When the 16-entry table is exhausted, control still reaches the routine's success return; it does not report a separate “declared payload not fully covered” error. The portable parser intentionally uses stricter bounds and reports that case as mip_level_limit_exceeded.

## 5. Compressed upload and PVR texture object

PVRLoader::Submit iterates the inferred level count in ascending order. For each level it calls:

    glCompressedTexImage2D(
        GL_TEXTURE_2D, level, mappedInternalFormat,
        levelWidth, levelHeight, 0, levelByteCount, levelPayloadPointer)

The native code halves both dimensions after each upload, clamping each to 1.

Texture::loadPvr performs this sequence:

1. Disposes any previous texture object.
2. Calls glGenTextures(1,...).
3. Binds the generated name to GL_TEXTURE_2D.
4. Loads the PVR file through PVRLoader::LoadFromFile.
5. Calls PVRLoader::Submit.
6. Sets GL_TEXTURE_WRAP_S (0x2802) and GL_TEXTURE_WRAP_T (0x2803) to GL_CLAMP_TO_EDGE (0x812F).
7. Stores the loaded width and height in the Texture object's dimension fields at +0x2C and +0x30.

Filtering is a separate call. Texture::filter(int) writes the supplied value to both GL_TEXTURE_MAG_FILTER (0x2800) and GL_TEXTURE_MIN_FILTER (0x2801). The helper does not choose a filter itself.

## 6. UIImage/CoreGraphics upload path also inspected

The original binary has a separate uncompressed UIImage path. createTextureFromImage was disassembled in both slices at the addresses in section 2.

The observed sequence is:

1. Obtain CGImage width and height through CGImageGetWidth and CGImageGetHeight.
2. Allocate a byte vector of width * height * 4 bytes and initialize the storage.
3. Create a device-RGB color space.
4. Create a bitmap context with 8 bits per component and width * 4 bytes per row. The final CGBitmapContextCreate bitmap-info argument is the literal integer 8; its precise symbolic CoreGraphics interpretation/channel-order implications are not assigned here.
5. Draw the CGImage into that bitmap context and release the context/color space.
6. Generate and bind a GL_TEXTURE_2D name.
7. Upload level 0 using glTexImage2D, internal format GL_RGBA, source format GL_RGBA, type GL_UNSIGNED_BYTE.
8. Set wrap S/T to GL_CLAMP_TO_EDGE.

This is a confirmed UIImage/CoreGraphics-to-RGBA upload path. It is not a portable PNG decoder: UIKit and CoreGraphics are part of the original path and must be replaced by a platform-neutral image decoder/backend in the port.

The separate IntroductionText investigation already records per-line text-raster upload, line layout, texture lifetime, gradation-board loading and a whole-Mach-O glTexParameteri audit. See STORY_INTRO_EVENT_ORDER_NOTES.md, especially section 8 and the later confirmed texture/raster subsections. Those results are linked rather than re-labelled as new work in this note.

## 7. Textured quad submission inspected

Texture::draw(x,y,w,h) was read through its return path in both slices.

- It returns without drawing when the object's byte at +0x3D is zero.
- It obtains the eight-float UV array through Texture::getCoord().
- The byte at +0x44 conditionally swaps UV entries 0↔6 and 2↔4.
- The byte at +0x45 conditionally swaps UV entries 1↔3 and 5↔7.
- It submits two-component float UVs through glTexCoordPointer(2, GL_FLOAT, 0, uvPointer).
- It submits two-component float vertices through glVertexPointer(2, GL_FLOAT, 0, vertexPointer).
- It calls glDrawElements(GL_TRIANGLE_FAN, 4, GL_UNSIGNED_SHORT, indexPointer).

This establishes the Texture wrapper's four-vertex textured-quad primitive and two UV permutation flags. The flag bytes are retained as offsets here rather than assigned source-level member names. getCoord() has a default coordinate-copy branch and a separate transformed-coordinate branch selected by byte +0x3C; the latter's complete semantic meaning is not claimed in this audit.

## 8. Portable implementation and verification boundary

The repository's core/resources/pvr_texture.hpp is a bounded, non-owning parser for the confirmed header/mip subset. It does not decode PVRTC pixels and does not issue GL calls. The source buffer must outlive the returned view.

Its seven synthetic test groups cover both accepted formats, GL mapping, minimum block footprint, mip dimensions/size/offset sequence, alpha-mask handling, ignored header mip count, trailing bytes and malformed/truncated inputs. These tests do not use a production PVR file because the inspected ZIP has no PVR payload.

CI #1481 passed the parser test suite as part of 286 native groups, with 52 Python tests and the SDL3 platform build/CTest job also passing. Tested code SHA: 43f2769e30db9c193a81ed99c72dd51cb28c5dae; the current documentation head is a docs-only descendant.

## 9. Explicitly still open

The following were not established by this disassembly pass:

- Byte-for-byte validation against an actual PVR asset or a GPU upload of a real PVR file.
- Pixel decode on platforms without the IMG PVRTC compressed-texture extension, or a software PVRTC decoder.
- Symbolic meaning of the CoreGraphics bitmap-info integer 8 and full channel/alpha ordering.
- Complete GL client-array enable/disable setup, projection/viewport, blending, scissor, culling, render-target use, frame clear, scene composition and global draw ordering.
- Complete texture lifetime/sharing behavior across every scene/resource family.
- Whether formats outside 24/25 appear through another loader.

Do not turn this partial but concrete Texture/PVR path into a claim that the renderer is complete. The next renderer research task is the global GL state and scene-level draw order, not another speculative backend choice.
