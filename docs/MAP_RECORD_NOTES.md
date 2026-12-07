# First map DAT record — native read-path findings

Status: the outer indexed-container format is known. The first map record is partially decoded from the ARMv7 reader: its format marker, directly consumed header bytes, SetRegulation control bits, conditional 33-row scan, and the 100-entry BASE_DATA initialization are documented. Several BASE_DATA fields and the meaning of its records in gameplay remain unresolved.

## Binary read path

The ARMv7 executable contains these routines:

| Method | Address | Confirmed behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads two big-endian bytes |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads four big-endian bytes |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Selects a byte range from the indexed data buffer |
| MapData::readPackData(int) const | 0x6beec | Chooses the map-data resource and calls ReadBuffPackData |
| MapData::SetRegulation(std::string const&) | 0x6b994 | Reads the record's regulation/control header and updates internal arrays/flags |
| MapData::LoadMapData(bool) | 0x6c1e4 | Consumes the selected map record |

The ARMv7 instructions in GetBuffTo2Byte and GetBuffTo4Byte explicitly combine the first byte as the most significant byte. The format is big-endian.

For the mode-0 path used by MapData::readPackData, ReadBuffPackData:
1. Reads a u16 value from source offset 0.
2. Computes a source byte offset as 2 * (selector + 1).
3. Reads a u32 start offset at that byte offset.
4. Reads a u32 end offset four bytes later.
5. Copies exactly end - start bytes from the source buffer into the output string.

For selector 1, this yields the first payload section:
- map.dat: [0x3C, 0x1699)
- trial_map.dat: [0x38, 0x16DC)

This confirms the first section's byte range against the offsets in the outer header. The selector is taken from a MapData member at offset +4; its full relationship to stage identifiers has not yet been named.

## Outer indexed-container header clarification

| Offset | Width | Field |
|---|---:|---|
| 0x00 | u16 BE | version |
| 0x02 | u16 BE | section_count |
| 0x04 | u32 BE | first section start (also the header size) |
| 0x08 onward | section_count × u32 BE | exclusive end offset of each section |

The first section begins at the u32 stored at offset 4; the first exclusive end is the u32 at offset 8. The end-offset table has one entry per section, and the final one equals the file length. The complete header size is 8 + 4 * section_count.

## First section — bytes read by MapData::LoadMapData

The selected first section begins with byte 0x31, ASCII '1'. MapData::LoadMapData reads the first character and logs an error if it is not '1'. It then passes the full section string to MapData::SetRegulation.

The native code directly reads these section-relative offsets:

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

## SetRegulation — confirmed control behavior

MapData::SetRegulation (ARMv7 0x6b994) interprets the first few bytes and updates internal state. The following behaviors are visible directly in its instructions; labels such as "regulation count" below describe mechanics, not the game's final semantics.

1. It selects a 12-byte row in a compiled-in table using the MapData word at +0x5064. The row's third u32 (row offset +8) is copied to MapData +0x18 as a default count-like value.
2. If the byte at MapData +0x5068 is nonzero, that value is overridden with 4.
3. If the input string is nonempty and its signed byte at section offset 1 is not -1, that byte is treated as unsigned and the count-like value becomes byte[1] + 2.
4. It resets the count at MapData +0x506C, then fills an int[12] at MapData +0x5070 with consecutive values beginning at 7, for the current count-like value.
5. It compares two signed 32-bit values per selected compiled-in table row against this list. The code can replace a generated value of the form value+7 with the table value, or append the table value. The exact gameplay meaning of these table entries is not established yet.

The unsigned byte at section offset 11 is stored as a control bitfield at MapData +0x50A0:

| Bit | Native behavior |
|---|---|
| 0x01 | Clears MapData byte +0x10, which disables the later optional scan branch |
| 0x02 | Copies section bytes 3, 4, 5, and 6 as unsigned bytes into STATE_DATA[0..3] field +0x14 |
| 0x04 | Copies section bytes 7, 8, 9, and 10 as unsigned bytes into the first field of STATE_DATA[0..3] |
| 0x08 | Set when section byte[1] is not -1; the code builds a low-N-bit mask at MapData +0x0C, where N is the count-like value at +0x18 |
| 0x10 | Set when section byte[2] is not -1 |

The bitfield and destination offsets are proven by the stores and bit tests. The meaning of each state field and each flag in gameplay terms remains open.

## Optional scan area beginning at section offset 31

MapData::LoadMapData checks the object's byte at +0x10. If it is zero, this branch is skipped. When nonzero, the native scan traverses the fixed region from section offset 31 up to (but not including) 0x589.

The geometry is exact:

- 0x589 - 31 = 1,386 bytes
- 1,386 = 33 × 42 bytes
- the scan performs 33 iterations, advancing the row base by 42 bytes each time
- in each 42-byte row, it checks two 14-byte slot starts: row offset +0 and +14
- the third 14-byte span at row offset +28 is not read by this particular scan loop; it may be consumed elsewhere

For each of the two inspected slots:
1. Read the signed byte at slot offset +1. It must equal -1 (raw byte 0xFF).
2. Read the unsigned value byte at slot offset +0. Reject it if it is 0xFF or 0x03.
3. If accepted, append the slot's native index to the int[100] list whose count is at MapData +0x440.
4. If the value byte is nonzero, also append that index to a second int[100] list whose count is at MapData +0x5D0.

The index sequence is not contiguous: for row r, the two inspected indices are 3*r and 3*r+1. The index 3*r+2 corresponds to the third 14-byte span, which this scan loop does not inspect.

This is a byte-accurate description of the branch predicates and writes. It does not establish that these values are cities, bases, terrain, or map coordinates. The inspector reports the values and candidate index lists conditionally; it cannot know whether a particular MapData instance entered the optional branch.

## Conditional scan results in the supplied files

Applying exactly the native slot predicates to each first section:

| File | Primary-list candidate indices | Nonzero-list candidate indices |
|---|---|---|
| map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | none |
| trial_map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | 3, 21 |
| tgs2009_map.dat | 3, 4, 12, 13, 21, 24, 31, 42 | none |
| freemap.dat | 0, 3, 4, 10, 12, 13, 21, 24, 31, 33, 34, 42, 43 | none |

These are the lists the branch would build if MapData +0x10 enabled the scan. They are not yet named game objects.


## BASE_DATA — 100 fixed 14-byte records

After the optional scan, MapData::LoadMapData initializes exactly 100 BASE_DATA entries from the same section-relative data area.

- Input record area: [0x1F, 0x597), i.e. 31 + 100 × 14 = 1,431 bytes.
- Input record size: 14 bytes.
- Record i begins at section offset 31 + 14*i.
- Record 99 begins at 0x589 and ends at 0x597.
- This explains the scan's end at 0x589: the optional scan covers the first 99 record positions in a 3-slot row arrangement, while the subsequent initializer consumes all 100 records linearly.
- Two bytes at offsets 0x597 and 0x598 are read by a later path, but their meaning has not yet been recovered.

The in-memory array is a 100-element boost::array<BASE_DATA,100>. The native operator[] computes a 0xB4 (180-byte) stride per BASE_DATA object. The file record is only 14 bytes; the loader expands its values into a larger in-memory structure.

### Input-byte to BASE_DATA field mapping

All input offsets below are relative to the beginning of each 14-byte record.

| Record byte | Input type | BASE_DATA byte offset | Native operation |
|---|---|---:|---|
| 0 | s8 | 0x00 | Stored as signed byte; used as a STATE_DATA counter-array index |
| 1 | s8 | 0x04 | Stored as signed byte; used as a STATE_DATA index, -1 disables the link |
| 2 | u8 | 0x18 | Copied as unsigned byte |
| 3 | s8 | 0x34 | Copied as signed byte |
| 4 | s8 | 0x38 | Copied as signed byte |
| 5 | s8 | 0x3C | Copied as signed byte |
| 6 | s8 | 0x40 | Copied as signed byte |
| 7 | u8 | 0x44, 0x48, 0x4C, 0x50 | Split into four 2-bit values, from most-significant pair to least-significant pair |
| 8 | s8 | 0x64 | Copied as signed byte |
| 9 | u8 | 0x70 | Copied as unsigned byte |
| 10 | s8 | 0x68 | Copied as signed byte |
| 11 | u8 | 0x74 | Copied as unsigned byte |
| 12 | s8 | 0x6C | Copied as signed byte |
| 13 | u8 | 0x78 | Copied as unsigned byte |

The 2-bit fields derived from record byte 7 are:
- bits 7..6 -> BASE_DATA +0x44
- bits 5..4 -> BASE_DATA +0x48
- bits 3..2 -> BASE_DATA +0x4C
- bits 1..0 -> BASE_DATA +0x50

These offsets and signed/unsigned conversions are direct data-movement facts from the loader. Do not assign game-semantic labels to the remaining fields yet.

### 10 × 10 matrix index

MapData::indexToMatrix (ARMv7 0x6b7fc) converts the BASE_DATA array index i as:

- matrix_x = i % 10
- matrix_y = i // 10

The loader stores these values at BASE_DATA offsets +0x7C and +0x80. It also derives two floats:
- x-derived value = 160 * matrix_x + 240, stored at +0x84
- y-derived value = 144 * matrix_y + 160, stored at +0x88

The 10×10 index mapping is proven by the division/remainder operations. The two derived floats are preserved as formulae; their final use (screen position, world position, or another layout coordinate) has not yet been established.

### Proven connection to STATE_DATA

The first two record bytes have a confirmed consumer:

1. Record byte 1 is loaded as signed state_data_index.
2. If it is -1, the loader skips the STATE_DATA link.
3. Otherwise it selects STATE_DATA[state_data_index] (there are four STATE_DATA records).
4. Record byte 0 is used as an index into that STATE_DATA entry's eight-element integer counter array.
5. The selected counter is incremented.

Thus state_data_index and state_counter_index are safe functional names for these two bytes. They are not yet names for a particular in-game owner, faction, settlement, or resource.

### Actual first-record data in the supplied archive

| File | Records with state_data_index != -1 | Record indices | state_counter_index | state_data_index |
|---|---:|---|---|---|
| map.dat | 6 | 0, 10, 23, 33, 34, 43 | 0 for all six | 3, 3, 0, 0, 0, 0 |
| trial_map.dat | 6 | 0, 10, 23, 33, 34, 43 | 0 for all six | 3, 3, 0, 0, 0, 0 |
| tgs2009_map.dat | 6 | 0, 10, 23, 33, 34, 43 | 0 for all six | 3, 3, 0, 0, 0, 0 |
| freemap.dat | 0 | none | — | — |

The optional scan lists described above are derived from only two of the three 14-byte positions per 42-byte row. The BASE_DATA initializer, in contrast, loads all 100 records linearly. The candidate lists and the BASE_DATA array must not be conflated.

## Comparison of supplied first sections

| File | First section bounds | Size | Byte 0 | Byte 15 | Bytes 25–30 |
|---|---|---:|---:|---:|---|
| map.dat | 0x3C–0x1699 | 5,725 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| trial_map.dat | 0x38–0x16DC | 5,796 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| tgs2009_map.dat | 0x3C–0x1646 | 5,642 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| freemap.dat | 0xA8–0x158F | 5,351 | 0x31 | 0x01 | FF FF FF FF 05 05 |

map.dat and trial_map.dat have identical first 31 bytes. They differ in 34 byte positions within the first 0x589 bytes, and the complete first section is 71 bytes longer in trial_map.dat. Their sections 2–8 are byte-identical; that observation is useful for later work but does not establish those sections' meanings.

## Read-only inspector

tools/inspect_map_record.py reports the native-confirmed prefix fields and mirrors the optional scan's selection predicates. Its index lists are explicitly marked conditional on MapData +0x10; it does not infer semantic names.

Run:

    python tools/inspect_map_record.py path/to/map.dat
    python tools/inspect_map_record.py path/to/trial_map.dat --section 1 --json
    python -m unittest discover -s tests -v

Seven tests cover prefix extraction, the exact 33-row/two-slot scan geometry, sentinels, section selection, and invalid/short inputs.

## Next bounded task

Continue from MapData::SetRegulation's compiled-in 12-byte table and the later BASE_DATA initialization. Establish how the selected index lists are consumed and what the fields in BASE_DATA represent before assigning map/grid semantics.
