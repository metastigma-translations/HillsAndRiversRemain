# First map DAT record — native read-path findings

Status: the outer indexed-container format is known, and the first section's native read path is partially recovered. This is not yet a full map-grid decoder.

## Binary read path

The ARMv7 executable contains these routines:

| Method | Address | Confirmed behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads two big-endian bytes |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads four big-endian bytes |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Selects a byte range from the indexed data buffer |
| MapData::readPackData(int) const | 0x6beec | Chooses the map-data resource and calls ReadBuffPackData |
| MapData::SetRegulation(std::string const&) | 0x6b994 | Parses the regulation/header-related part of a map record |
| MapData::LoadMapData(bool) | 0x6c1e4 | Consumes the selected map record |

The ARMv7 instructions in GetBuffTo2Byte and GetBuffTo4Byte explicitly combine the first byte as the most significant byte. The format is big-endian.

For the mode-0 path used by MapData::readPackData, ReadBuffPackData:
1. Reads a u16 value from source offset 0.
2. Computes a source byte offset as 2 * (selector + 1).
3. Reads a u32 start offset at that byte offset.
4. Reads a u32 end offset four bytes later.
5. Copies exactly end - start bytes from the source buffer into the output string.

For selector 1, this yields the first payload section in both map.dat and trial_map.dat:
- map.dat: [0x3C, 0x1699)
- trial_map.dat: [0x38, 0x16DC)

This confirms the first section's byte range against the offsets in the outer header. The selector is taken from a MapData member at offset +4; its full relationship to stage identifiers has not yet been named.

## Outer indexed-container header clarification

The indexed DAT prefix is:

| Offset | Width | Field |
|---|---:|---|
| 0x00 | u16 BE | version |
| 0x02 | u16 BE | section_count |
| 0x04 | u32 BE | first section start (also the header size) |
| 0x08 onward | section_count × u32 BE | exclusive end offset of each section |

Thus the first section begins at the u32 stored at offset 4; the first exclusive end is the u32 at offset 8. The end-offset table has one entry per section, and the final one equals the file length. The complete header size is 8 + 4 * section_count.

## First section — bytes read by MapData::LoadMapData

The selected first section begins with byte 0x31, ASCII '1'. MapData::LoadMapData reads the first character and logs an error if it is not '1'. It then passes the full section string to MapData::SetRegulation.

The native code also directly reads these section-relative offsets:

| Section offset | Native destination | Read signedness |
|---|---|---|
| 0 | format check for ASCII '1' | signed byte load |
| 1 and 2 | consumed by SetRegulation | signed byte loads |
| 15 | MapData + 0x30 | unsigned byte load |
| 25 | STATE_DATA[0] + 0x04 | signed byte load |
| 26 | STATE_DATA[1] + 0x04 | signed byte load |
| 27 | STATE_DATA[2] + 0x04 | signed byte load |
| 28 | STATE_DATA[3] + 0x04 | signed byte load |
| 29 | MapData + 0x28 | signed byte load |
| 30 | MapData + 0x2C | signed byte load |

These are address-level facts from MapData::LoadMapData at 0x6c1e4. The semantic names of those fields have not yet been established. Keep their signedness and raw byte values; do not relabel them as army counts, dimensions, or map flags without further evidence.

SetRegulation reads the signed byte at section offset 1 and, when it is not -1, derives a count-like value from it. It then builds internal regulation-index data and reads further bytes from the same section. That routine needs its own focused analysis before assigning names to the values.

## Optional scan area beginning at section offset 31

MapData::LoadMapData checks the object's byte at +0x10. When it is zero, this scan path is skipped. When nonzero, native code begins a structured scan at section-relative offset 31.

The scan:
- checks a signed byte at index +1 against the -1 sentinel;
- examines another byte at index +15 and treats 0xFF and 0x03 specially;
- conditionally appends the current index to internal integer arrays at MapData offsets +0x440 and +0x5D0;
- advances one cursor by 2 and a secondary cursor by 28;
- repeats until the primary cursor reaches 0x589.

This proves that bytes 31 through the 0x588 region are consumed by a structured, strided scan under a mode flag. It does not yet prove the cells' game meanings or the complete grid dimensions. The inspector reports the available byte span but does not decode it.

## Comparison of supplied first sections

| File | First section bounds | Size | Byte 0 | Byte 15 | Bytes 25–30 |
|---|---|---:|---:|---:|---|
| map.dat | 0x3C–0x1699 | 5,725 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| trial_map.dat | 0x38–0x16DC | 5,796 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| tgs2009_map.dat | 0x3C–0x1646 | 5,642 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| freemap.dat | 0xA8–0x158F | 5,351 | 0x31 | 0x01 | FF FF FF FF 05 05 |

map.dat and trial_map.dat have identical first 31 bytes. They differ in 34 byte positions within the first 0x589 bytes, and the complete first section is 71 bytes longer in trial_map.dat. Their sections 2–8 are byte-identical; that observation is useful for later work but does not establish those sections' meanings.

## Read-only inspector

tools/inspect_map_record.py reports only the native-confirmed first-section fields and a short raw prefix. It makes no semantic guesses.

Run:

    python tools/inspect_map_record.py path/to/map.dat
    python tools/inspect_map_record.py path/to/trial_map.dat --section 1 --json
    python -m unittest discover -s tests -v

The accompanying tests verify raw-byte extraction, the ASCII tag check, one-based section selection, and invalid/short-section handling.

## Next bounded task

Continue from MapData::SetRegulation and the structured scan beginning at offset 31. First recover the exact record grouping and sentinels. Do not assign coordinates or terrain semantics until cross-checked against the map consumers and a second map section.
