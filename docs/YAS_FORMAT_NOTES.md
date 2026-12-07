# YAS format — recovered container and texture-record layout

Status: the container sections, fixed-width texture records, draw rectangle, source rectangle, and flip/modulation behavior are recovered from the original ARMv6/ARMv7 code. Several fields are deliberately left unknown because the relevant draw path does not read them.

## Native code evidence

| Method | ARMv7 address | ARMv6 address | Use |
|---|---:|---:|---|
| yas::Animation::open(char const*) | 0x78804 | 0x7a05c | Loads the named resource buffer |
| yas::Animation::loadTexture(ipl::Texture*) | 0x78eb8 | 0x7a710 | Parses YAS tables and frame records |
| yas::Animation::update() | 0x786e8 | 0x79f4c | Advances the current frame using its duration |
| yas::Animation::draw() const | 0x7932c | 0x7ab80 | Resolves frame texture indices and builds draw/UV state |
| ipl::Texture::coord(float,float,float,float) const | 0x5876c | 0x59ce0 | Stores UV rectangle corners |
| ipl::Texture::draw(float,float,float,float) const | 0x589a0 | 0x59f1c | Draws the textured quad and applies UV flips |

The ARMv6 and ARMv7 Animation::draw implementations read the same texture-record offsets and use the same structure.

## 32-byte header

All fields are little-endian uint32 values.

| Offset | Field | Observed / meaning |
|---|---|---|
| 0x00 | signature | ASCII YAS followed by NUL |
| 0x04 | version_field | 1 in all 87 supplied files |
| 0x08 | unknown_header_word | 0 in all 87 files; meaning unknown |
| 0x0C | frame_count | Number of variable-length frame records |
| 0x10 | sections_offset | First table offset; 0x20 in all supplied files |
| 0x14 | name_table_bytes | Size of the 32-byte texture-name slot table |
| 0x18 | texture_table_bytes | Size of the 32-byte texture-record table |
| 0x1C | frame_data_bytes | Size of the variable-length frame-record area |

Boundary invariant:
sections_offset + name_table_bytes + texture_table_bytes + frame_data_bytes == file_size

It holds exactly for all 87 supplied files. No trailing data or unexplained gap exists.

## Section 1 — texture-name slots

Starts at sections_offset. Every slot is exactly 32 bytes and contains a NUL-terminated ASCII resource name, zero-padded to the end of the slot.

- name_table_bytes is a multiple of 32.
- Slot index 0 is empty in all 87 files. Do not remove it.
- Other slots contain names such as heisi_s_attack.png, stage01_01.png, and title-screen PNG names.
- Total in the supplied archive: 214 slots.

## Section 2 — 32-byte texture records

Begins immediately after the name-slot table. The first uint32 is an index into Section 1. The native loader uses it to obtain the PNG name for the texture-loading path.

Animation::draw accesses the following fields:

| Offset | Type | Field / meaning | Evidence |
|---|---|---|---|
| 0x00 | u32 LE | name_slot | Used as index into the name table |
| 0x04 | s16 LE | draw_x | Local destination rectangle |
| 0x06 | s16 LE | draw_y | Local destination rectangle |
| 0x08 | u16 LE | Unknown | 70 values in sample; not read by Animation::draw |
| 0x0A | u16 LE | Unknown | Zero in all 11,878 records |
| 0x0C | s16 LE | draw_width | Local destination rectangle |
| 0x0E | s16 LE | draw_height | Local destination rectangle |
| 0x10 | s16 LE | source_x | Source coordinate in texture pixels |
| 0x12 | s16 LE | source_y | Source coordinate in texture pixels |
| 0x14 | s16 LE | source_width_signed | Absolute value is source width; sign controls horizontal flip |
| 0x16 | s16 LE | source_height_signed | Absolute value is source height; sign controls vertical flip |
| 0x18 | u16 LE | Unknown | Zero in all 11,878 records |
| 0x1A | u16 LE | Unknown | Zero in all 11,878 records |
| 0x1C–0x1E | 3 bytes | Opaque triplet | Not read by Animation::draw |
| 0x1F | u8 | draw_modulation_byte | Copied into all 16 RGBA vertex components |

### Destination and source rectangles

The destination rectangle is local to the animation:
(draw_x, draw_y, draw_width, draw_height)

The animation position and optional clipping/range-check path are applied around it before the native Texture::draw call.

The source rectangle is measured in texture pixels:
- left = source_x
- top = source_y
- width = abs(source_width_signed)
- height = abs(source_height_signed)

Animation::draw normalizes these coordinates against the loaded texture dimensions and passes the four UV corners to Texture::coord:
- u0 = source_x / texture_width
- v0 = source_y / texture_height
- u1 = (source_x + abs(source_width_signed)) / texture_width
- v1 = (source_y + abs(source_height_signed)) / texture_height

The sign is significant:
- Negative source_width_signed forces horizontal UV flipping. For nonnegative width, the animation-level horizontal flip flag is used.
- The high bit of the source-height word is copied into the texture vertical-flip flag.
- Texture::draw swaps the corresponding U/V corner pairs when those flags are set.

The parser therefore retains signed source width and height instead of storing only absolute dimensions.

### RGBA modulation

At ARMv7 Animation::draw address 0x793f4, the byte at record offset 0x1F is loaded, duplicated into all 16 bytes of a four-vertex/four-component color array, and passed to glColorPointer(4, GL_UNSIGNED_BYTE, 0, ...).

This is a uniform RGBA modulation value for the quad, not an alpha-only field. The three preceding bytes at 0x1C–0x1E are not consumed by this draw path and remain opaque.

### Unknown fields and sample distribution

Across all 11,878 records:
- unknown_u16_08 has 70 distinct values. The observed draw path does not read it; do not guess that it is a layer or blend mode.
- unknown_u16_0a, unknown_u16_18, and unknown_u16_1a are zero in every record.
- Bytes 0x1C–0x1E are equal within each record: (0xF8,0xF8,0xF8) in 10,897 records, (0xFF,0xFF,0xFF) in 894, and (0,0,0) in 87.
- 619 records have negative source width; 219 have negative source height.

All unknown bytes remain preserved in tools/inspect_yas.py.

## Section 3 — variable-length frame records

Begins immediately after the texture table. The loader consumes exactly frame_count records:

| Relative offset | Width | Interpretation |
|---|---:|---|
| +0x00 | signed int8 | duration_ticks |
| +0x01..+0x03 | 3 bytes | Unknown; preserved |
| +0x04 | signed int8 | Number of texture-record indices |
| +0x05..+0x07 | 3 bytes | Unknown; preserved |
| +0x08 | count × uint32 LE | Indices into Section 2 |

Record size = 8 + 4 * texture_ref_count.

The native loader allocates an internal 12-byte descriptor per frame containing duration, reference count, and a pointer to the copied uint32 index array. Animation::update increments elapsed time, compares it with the duration, and advances when the duration has elapsed. The draw path uses the uint32 values as indices into the texture table.

All 5,269 frame records in the supplied archive have duration 1. This is an observation about this archive, not a parser assumption.

## Validation across the supplied archive

| Measurement | Result |
|---|---:|
| YAS files parsed | 87 / 87 |
| Total frames | 5,269 |
| Texture-name slots | 214 |
| Texture records | 11,878 |
| Frame-to-texture-record references | 72,100 |
| Distinct frame durations | 1 (all are 1) |
| Maximum frames in one file | 938 |
| Maximum texture references in one frame | 83 |
| Section-boundary failures | 0 |
| Invalid texture-name references | 0 |
| Invalid frame texture-record references | 0 |
| Unconsumed frame-data bytes | 0 |

## Cross-check against available PNG dimensions

The trimmed archive includes 13 PNG files referenced by YAS records. Across 9,084 texture records referencing those included images, every source rectangle lies within the PNG dimensions.

Another 57 distinct referenced PNG names are not present in the trimmed archive (2,794 texture records). This prevents visual cross-checking for those entries but does not affect binary-structure validation. It is an input-archive limitation, not a parser failure.

## Read-only inspector

tools/inspect_yas.py parses the recovered container and exposes the decoded texture-record fields while preserving unknown bytes. It validates section boundaries, name slots, texture-record name-slot references, frame record sizes, and frame texture-record references.

Run:

    python tools/inspect_yas.py path/to/resource.yas
    python tools/inspect_yas.py path/to/resource.yas --json
    python -m unittest discover -s tests -v

Six automated tests cover valid geometry, signed flip cases, malformed boundaries, invalid references, and partial frame data. All 87 supplied YAS files have also been parsed locally.

## Next bounded task

Audit whether unknown_u16_08 or the remaining opaque texture-record bytes are consumed outside the known Animation::draw path. If no native read exists, retain them as opaque. Then begin a separate read-only analysis of map.dat and trial_map.dat.
