# YAS format — initial survey

Status: header signature/version fields confirmed across all supplied YAS files; complete record and payload layout unresolved.

## Sample coverage

The supplied archive contains 87 YAS files. All 87:

- are at least 64 bytes long;
- begin with ASCII bytes YAS followed by 00;
- contain little-endian uint32 value 1 at offset 0x04;
- contain little-endian uint32 value 0 at offset 0x08;
- contain little-endian uint32 value 0x20 at offset 0x10;
- have zero bytes from offset 0x20 through 0x3F.

The little-endian uint32 at offset 0x0C varies between 7 and 938 in this sample. Its exact meaning is not yet confirmed; treat it as a count-like field, not a proven frame count.

The uint32 values at offsets 0x14, 0x18 and 0x1C vary. Do not assign semantics to them until the loader code and file boundaries are correlated.

## Embedded names and record observations

Many files contain NUL-terminated PNG filenames beginning at offset 0x40. Some files show a sequence of 32-byte filename slots; others show one atlas filename followed by binary 32-byte-looking records. This suggests that the region after the 64-byte header contains typed or mixed records, but a universal record layout has not yet been proven.

Examples:
- title_mov.yas has multiple adjacent PNG filename strings near the beginning.
- stage01.yas begins with stage01_01.png followed by binary records.
- splash.yas begins with splash.png followed by binary records.
- heisi_s_attack.yas begins with heisi_s_attack.png followed by binary records.

Some sampled record fields appear to be little-endian 16-bit values, but their meanings (coordinates, dimensions, indices, flags, timing, or offsets) are not assigned yet.

## Current confirmed header map

| Offset | Width | Observed value | Status |
|---|---:|---|---|
| 0x00 | 4 bytes | YAS\0 | Confirmed signature |
| 0x04 | u32 LE | 1 | Confirmed version-like field |
| 0x08 | u32 LE | 0 | Confirmed constant in all 87 supplied files |
| 0x0C | u32 LE | 7–938 | Count-like field; meaning unknown |
| 0x10 | u32 LE | 0x20 | Confirmed constant in all 87 supplied files |
| 0x14 | u32 LE | varies | Unknown |
| 0x18 | u32 LE | varies | Unknown |
| 0x1C | u32 LE | varies | Unknown |
| 0x20–0x3F | 32 bytes | all zero | Confirmed reserved/unused in supplied sample |

## Next proof step

Inspect the ARMv6/ARMv7 code around the YAS loading path and correlate it with three small files and one large atlas file. In particular:

1. Identify the caller that opens a YAS resource.
2. Follow the file-buffer parsing and bounds calculations.
3. Match every read offset/width against actual bytes.
4. Establish which records refer to image names, animation frames, or payload data.
5. Write a parser only after those checks agree across multiple files.

Do not extract or rewrite YAS resources yet. Do not infer the meaning of fields from their apparent dimensions alone.
