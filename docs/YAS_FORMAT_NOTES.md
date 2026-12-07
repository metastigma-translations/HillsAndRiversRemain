# YAS format — recovered layout

Status: the container layout and frame-record boundaries are recovered from the original ARMv6/ARMv7 loader and validated against all 87 supplied YAS files. Texture-record subfields beyond the first word and frame-header bytes not consumed by the observed routines remain opaque.

## Native code evidence

The original binary retains these symbols:

| Method | ARMv7 address | ARMv6 address | Use |
|---|---:|---:|---|
| yas::Animation::open(char const*) | 0x78804 | 0x7a05c | Loads the named resource buffer |
| yas::Animation::loadTexture(ipl::Texture*) | 0x78eb8 | 0x7a710 | Parses the YAS tables and per-frame records |
| yas::Animation::update() | 0x786e8 | 0x79f4c | Advances the current frame using its duration field |

The two architecture slices perform the same structural reads: copy the 32-byte header, allocate/copy the fixed-width tables, then walk exactly the header-declared number of variable-length frame records.

## 32-byte header

All fields are little-endian 32-bit unsigned integers.

| Offset | Field | Observed / meaning |
|---|---|---|
| 0x00 | signature | ASCII `YAS\0` |
| 0x04 | version_field | 1 in all 87 supplied files |
| 0x08 | unknown_header_word | 0 in all 87 supplied files; meaning not established |
| 0x0C | frame_count | Number of variable-length frame records |
| 0x10 | sections_offset | Offset of the first table; 0x20 in all supplied files |
| 0x14 | name_table_bytes | Byte length of the 32-byte texture-name slot table |
| 0x18 | texture_table_bytes | Byte length of the 32-byte texture-record table |
| 0x1C | frame_data_bytes | Exact byte length of the variable-length frame-record area |

The file boundary invariant is:

`sections_offset + name_table_bytes + texture_table_bytes + frame_data_bytes == file_size`

This equation holds exactly for all 87 files. No trailing data or unexplained gap exists in the supplied sample.

## Section 1 — texture-name slots

Starts at `sections_offset`. Each slot is exactly 32 bytes and contains a NUL-terminated ASCII resource name, zero-padded to the end of the slot.

- `name_table_bytes` is a multiple of 32.
- Slot index 0 is empty in all 87 supplied files.
- Other slots contain names such as `heisi_s_attack.png`, `stage01_01.png`, and the title-screen PNG names.
- The total sample contains 214 slots across all files.

Do not remove the empty slot 0: native texture-record references are slot indices, so the slot position is significant.

## Section 2 — texture records

Begins immediately after the name-slot table. Every record is 32 bytes.

The first little-endian uint32 in each record is a texture-name slot index. The native loader uses this index to obtain the corresponding name from Section 1 and passes the name through the texture-loading path.

The remaining 28 bytes are not fully decoded yet. Preserve them as opaque data. The `draw()` routine also reads fields within these records, including a byte at record offset 0x1F; their complete meaning is a later bounded task.

- `texture_table_bytes` is a multiple of 32.
- Record count is `texture_table_bytes / 32`.
- All first-word name-slot references are in range across all 87 supplied files.

## Section 3 — variable-length frame records

Begins immediately after the texture-record table. The loader consumes exactly `frame_count` records. Each record has this layout:

| Relative offset | Width | Interpretation |
|---|---:|---|
| +0x00 | signed int8 | `duration_ticks` |
| +0x01..+0x03 | 3 bytes | Unknown; preserved |
| +0x04 | signed int8 | Number of texture-record indices |
| +0x05..+0x07 | 3 bytes | Unknown; preserved |
| +0x08 | count × uint32 LE | Indices into Section 2 |

Record size is therefore:

`8 + 4 * texture_ref_count`

The native loader allocates an internal 12-byte descriptor per frame containing the duration, reference count, and a pointer to the copied uint32 index array. The native `Animation::update()` increments the elapsed counter, compares it with the descriptor's first field, and advances when the duration has elapsed. The draw path uses the frame's uint32 values as indices into the texture-record table.

All 5,269 frame records in the supplied archive have duration 1. This is an observation about this archive, not a hard-coded parser assumption.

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

## Read-only inspector

`tools/inspect_yas.py` implements the recovered layout. It validates section boundaries, NUL-terminated name slots, texture-record name-slot references, frame record sizes, and frame texture-record references. It does not extract images or rewrite files.

Run:

```bash
python tools/inspect_yas.py path/to/resource.yas
python tools/inspect_yas.py path/to/resource.yas --json
python -m unittest discover -s tests -v
```

The unit tests use synthetic YAS data and include negative cases for bad boundaries and invalid references. The parser was also run locally against all 87 original YAS files; every file passed.

## Next bounded task

Decode the remaining 28 bytes of a texture record using the native draw path and the corresponding asset dimensions. Keep that task separate from DAT-map format recovery. Do not assign coordinate/UV/size meanings until code reads and multiple resource examples agree.

