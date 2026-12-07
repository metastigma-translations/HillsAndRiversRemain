# First map DAT record — native read-path findings

Status: the outer indexed-container format is known. The first map record is partially decoded from the ARMv7 reader: its format marker, directly consumed header bytes, SetRegulation control bits, conditional 33-row scan, and 100-entry BASE_DATA initialization are documented. Native gameplay consumers now prove the empty-slot sentinel, base-type index, owner-state index, neutral count, soldier-count slot, and hit-test rectangle. Other BASE_DATA fields remain unresolved.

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
| 0 | s8 | 0x00 | base_type_index; -1 marks an empty BASE_DATA slot, otherwise indexes one of eight base-type counters |
| 1 | s8 | 0x04 | owner_state_index; 0..3 select one of four STATE_DATA records, -1 denotes a neutral base |
| 2 | u8 | 0x18 | owner-slot-4 soldier count; GetBaseSoldier reads this when owner_state_index is -1 |
| 3 | s8 | 0x34 | neighbor_base_up index; -1 means no link |
| 4 | s8 | 0x38 | neighbor_base_down index; -1 means no link |
| 5 | s8 | 0x3C | neighbor_base_left index; -1 means no link |
| 6 | s8 | 0x40 | neighbor_base_right index; -1 means no link |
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

These offsets and signed/unsigned conversions are direct data-movement facts from the loader. Bytes 3–6 are now identified as four directional neighbor-base indices by the native path/chain consumers below. Other BASE_DATA fields remain unlabeled until their consumers are traced.


### Four directional neighbor-base links

The signed input bytes 3–6 are copied into four 32-bit BASE_DATA fields at +0x34, +0x38, +0x3C, and +0x40. They store target BASE_DATA indices, not opaque chain IDs:

| Slot | BASE_DATA offset | Direction | Sentinel |
|---:|---:|---|---|
| 0 | +0x34 | Up | -1 = no neighbor |
| 1 | +0x38 | Down | -1 = no neighbor |
| 2 | +0x3C | Left | -1 = no neighbor |
| 3 | +0x40 | Right | -1 = no neighbor |

The slot order is established by combining the native consumers and the 10×10 matrix mapping:

- `Scene::Game::IsPassable(int baseIndex, int ownerState, int direction) const` (ARMv7 0x11124) computes the link field as `BASE_DATA + 0x34 + direction*4`. Its direction argument is the slot index 0..3.
- `Scene::Game::GetBasePath(int,int,int)` (0x11c58) checks passability for direction 0, then reads +0x34; direction 1 then +0x38; direction 2 then +0x3C; direction 3 then +0x40. It traverses these links while building its base path.
- `Scene::Game::GetChain(int baseIndex, int targetBaseIndex) const` (0x10d14) compares the target index against the four link fields in order. It returns 0, 1, 2, or 3 for the matching slot only if the target BASE_DATA record is occupied; otherwise it returns -1.
- Army creation/carry/movement callers use that return value as the chain-direction slot and preserve the referenced target base index in ARMY_DATA.

The direction names are consistent with the 10×10 matrix index: slot 0 targets are above (mostly index−10), slot 1 below (mostly index+10), slot 2 left (mostly index−1), and slot 3 right (mostly index+1). The occasional ±2 or diagonal-looking index delta is a target record index across omitted/empty matrix positions; it does not change the slot's native direction code.

### Actual neighbor-link validation

Every occupied BASE_DATA record in the four supplied indexed files has four signed link slots. Across each file:

- 20 occupied base records.
- 54 non-sentinel neighbor links.
- 0 out-of-range target indices.
- 0 links to empty BASE_DATA records.

The observed index-delta distribution by slot is identical in all four files:

| Slot / direction | Index deltas |
|---|---|
| 0 / up | -10: 13 links; -20: 1 |
| 1 / down | +10: 13; +20: 1; +11: 1; +9: 1 |
| 2 / left | -1: 10; -2: 1; -11: 1 |
| 3 / right | +1: 10; +2: 1; -9: 1 |

The link data should be represented as references to other base indices, not collapsed to a boolean or assumed one-cell movement. Game pathfinding and passability remain responsible for determining whether a particular link can be used in a given state.

### 10 × 10 matrix index and hit-test geometry

MapData::indexToMatrix (ARMv7 0x6b7fc) converts BASE_DATA array index i as:

- matrix_x = i % 10
- matrix_y = i // 10

The loader stores these values at BASE_DATA offsets +0x7C and +0x80. It derives hit-test origin coordinates:
- hit_test_origin_x = 160 * matrix_x + 240, stored at +0x84
- hit_test_origin_y = 144 * matrix_y + 160, stored at +0x88

The two origins are consumed by BASE_DATA::contain(CGPoint const&) (ARMv7 0x6b45c). For a nonempty base, that method constructs a CGRect at (+0x84, +0x88) with width 128 and height 128 and calls CGRectContainsPoint. Scene::Game::getBaseIndex(CGPoint const&) (0x19938) iterates the 100 BASE_DATA entries and uses contain() to identify the record under a point. Thus these floats are confirmed hit-test rectangle origins, not speculative world coordinates.

### Confirmed base-type and owner semantics from gameplay consumers

The first two record bytes now have stronger, consumer-backed names:

- Record byte 0 is base_type_index. It is stored at BASE_DATA +0 and used as an index into the 8-element base-type counter array in a STATE_DATA record. The valid range is therefore 0..7; -1 is the empty-slot sentinel.
- Record byte 1 is owner_state_index. It is stored at BASE_DATA +4 and selects one of four STATE_DATA records (0..3). The value -1 means the base is neutral and has no STATE_DATA owner link.

Relevant native consumers:

| Method | ARMv7 address | Confirmed behavior |
|---|---:|---|
| Scene::Game::isEmptyBase(int) const | 0x1024c | Returns true exactly when BASE_DATA +0 equals -1 |
| Scene::Game::isBaseUser(int,int) const | 0x10270 | Compares BASE_DATA +4 with the requested owner/user index |
| Scene::Game::GetBaseTotal() const | 0x10b3c | Counts all 100 records whose base_type_index is not -1 |
| Scene::Game::GetBaseNum(int) const | 0x1363c | Sums all eight base-type counters in STATE_DATA[state] |
| Scene::Game::getNeutralBaseCount() const | 0x1378c | Computes GetBaseTotal() minus GetBaseNum(0), (1), (2), and (3) |
| Scene::Game::GetBaseSoldier(int) const | 0x115d4 | Selects a soldier-count slot using owner_state_index; -1 selects slot 4 |
| BASE_DATA::contain(CGPoint const&) const | 0x6b45c | Rejects empty records and tests the 128×128 hit rectangle |

During loading, if owner_state_index is 0..3, the loader selects STATE_DATA[owner_state_index], indexes its eight-element counter array by base_type_index, and increments that counter. If owner_state_index is -1, this counting link is skipped; the record may still be a valid neutral base because base_type_index can be nonnegative.

GetBaseSoldier selects slot owner_state_index when it is 0..3. For owner_state_index == -1, it selects slot 4. The record's input byte 2 is copied to BASE_DATA +0x18, which is exactly integer slot 4 in the soldier-value array beginning at BASE_DATA +0x08. Therefore this byte supplies the neutral-owner soldier value read by GetBaseSoldier. The other four per-owner soldier slots are populated/modified by separate gameplay paths and are not decoded here.

Scene::Game::getNeutralBaseCount() confirms the neutral interpretation independently: neutral bases are the total occupied BASE_DATA records left after subtracting the base counts for all four STATE_DATA entries.

### Actual first-record BASE_DATA population in the supplied archive

All four resources have 20 occupied BASE_DATA slots, at the same indices:

0, 2, 3, 4, 10, 11, 12, 13, 14, 20, 21, 23, 24, 31, 32, 33, 34, 41, 42, 43.

| File | GetBaseTotal | base_type_index counts | owner_state_index counts | Neutral count |
|---|---:|---|---|---:|
| map.dat | 20 | type 0: 20 | state 0: 4; state 3: 2; neutral (-1): 14 | 14 |
| trial_map.dat | 20 | type 0: 18; type 2: 2 | state 0: 4; state 3: 2; neutral (-1): 14 | 14 |
| tgs2009_map.dat | 20 | type 0: 20 | state 0: 4; state 3: 2; neutral (-1): 14 | 14 |
| freemap.dat | 20 | type 0: 20 | neutral (-1): 20 | 20 |

For map.dat, trial_map.dat, and tgs2009_map.dat, the six owned records are indices 0, 10, 23, 33, 34, and 43. Their base_type_index is 0; owner_state_index is 3 for records 0 and 10, and 0 for records 23, 33, 34, and 43. All other occupied records are neutral. In trial_map.dat, the two type-2 records are indices 3 and 21 and are neutral. In freemap.dat all 20 occupied records are neutral.

These values match the native getters: total occupied records = 20; owned counts are 4 for STATE_DATA[0] and 2 for STATE_DATA[3]; neutral count = 20 - 4 - 2 = 14 (or 20 for freemap.dat).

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

The map-record tests cover prefix extraction, the exact 33-row/two-slot scan geometry, BASE_DATA parsing, directional neighbor fields, hit-test geometry, state ownership, and invalid/short inputs.

## Next bounded task

Continue with the remaining BASE_DATA fields populated from input bytes 8–13 and their gameplay consumers. Then inspect the two bytes at section offsets 0x597–0x598. The four directional links at +0x34..+0x40, GetChain(), GetBasePath(), and the soldier slot-4 path are already documented.
