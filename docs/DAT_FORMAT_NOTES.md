# Indexed DAT container — initial recovered structure

Status: the outer offset-table structure is verified for four containers. The first map record is partially decoded through its native reader, including the conditional slot scan and the 100 × 14-byte BASE_DATA input records. Native gameplay consumers prove base type, owner state, hit-test geometry, four numeric neighbor slots, passability rules, and three ItemDrop reward-code/threshold pairs. The 15×15 tail extents and mode-0 control word are also identified. The corrected native cursor trace reads 256 BE16 values total (initial control word included); selected later sections complete the walk but have event count 0. Their trailing bytes remain unresolved.

## Native binary evidence

The ARMv7 executable retains these helpers:

| Method | Address | Behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads a two-byte big-endian value |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads a four-byte big-endian value |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Reads the packed resource index/boundary data |
| MapData::readPackData(int) const | 0x6beec | Selects and reads packed map-data resources |

GetBuffTo2Byte combines the first source byte as the high byte and the second as the low byte. GetBuffTo4Byte uses the same big-endian ordering for four bytes. ReadBuffPackData calls these helpers for its version and offset/boundary reads. Its mode-0 path reads a section start at byte offset 2*(selector+1), then the exclusive end four bytes later, and copies exactly that byte range.

## Outer header

The indexed files begin with an 8-byte big-endian prefix:

| Offset | Width | Field |
|---|---:|---|
| 0x00 | u16 BE | version |
| 0x02 | u16 BE | section_count |
| 0x04 | u32 BE | first_section_start (equal to header_size) |

The offset table immediately follows at 0x08 and contains section_count unsigned 32-bit big-endian end offsets.

The header-size invariant is:

header_size = 8 + 4 * section_count

The u32 at offset 0x04 is both the first section start and the complete header size. The u32 end-offset table begins at offset 0x08 and contains one exclusive end offset per section. The first section is therefore [first_section_start, end_offsets[0]); each later section begins at the preceding end offset. The final table entry equals the complete file size.

For section i:

- start[0] = header_size
- start[i] = end[i - 1] for i > 0
- size[i] = end[i] - start[i]

The table stores end offsets, not section-start offsets.

## Confirmed files

| File | Size | Version | Sections | Header size | Final offset |
|---|---:|---:|---:|---:|---:|
| map.dat | 105,397 | 1 | 13 | 0x3C | 0x19BB5 |
| trial_map.dat | 99,671 | 1 | 12 | 0x38 | 0x18557 |
| tgs2009_map.dat | 106,114 | 1 | 13 | 0x3C | 0x19E82 |
| freemap.dat | 329,995 | 1 | 40 | 0xA8 | 0x5090B |

All four files pass:
- header size equals 8 + 4 * section_count;
- offsets are strictly increasing;
- no section boundary is before the header or beyond the file;
- the final end offset equals the file length exactly.

Several section lengths repeat across map.dat, trial_map.dat, and tgs2009_map.dat. This is a useful lead for comparing the section payload schemas, but does not yet prove that each section has the same semantic identity.


## MapData resource-source dispatch

`MapData::LoadMapData(bool)` (ARMv7 0x6C1E4) obtains its selected section by calling `MapData::readPackData(int)` (0x6BEEC). The latter switches on the first 32-bit field of its MapData object. The selector range is 0..5; other values take the fallback path.

The switch has five resource-loading branches because selectors 1 and 5 share the same branch:

| MapData selector | Resource-loading path | ReadBuffPackData section selector | Mode argument |
|---:|---|---:|---:|
| 0 | resource path A | MapData +0x04 | 0 |
| 1 | resource path B | MapData +0x04 | 0 |
| 2 | resource path C | 10 | 0 |
| 3 | resource path D | 11 | 0 |
| 4 | resource path E | 12 | 0 |
| 5 | same path as selector 1 | MapData +0x04 | 0 |

Each path first calls `FileManager::ReadResourceData(NSString*)`, then calls the common `FileManager::ReadBuffPackData(std::string const&, int, int)` with the table index and mode shown above. The first and second resource paths use the section index stored at MapData +0x04; selectors 2–4 use fixed section indices 10, 11, and 12 respectively. All five paths use ReadBuffPackData mode 0.

The five NSString resource-name literals are separate PC-relative addresses in the native code. Their exact filenames have not yet been resolved against the ARMv7 constant-string data, so they are intentionally called resource paths A–E here. Do not equate these selector values directly with the four files map.dat, trial_map.dat, tgs2009_map.dat, and freemap.dat; that mapping is not proven by this switch alone.

This is an additional level above the outer DAT offset table:
1. MapData selector chooses a bundled resource path.
2. The chosen resource path is loaded into a byte string.
3. ReadBuffPackData selects a section from that resource using either MapData +0x04 or a fixed section index.
4. LoadMapData parses the returned section payload.

The switch and ReadBuffPackData call arguments are visible at ARMv7 0x6BF3C–0x6C134. This source dispatch should be recovered before trying to assign the skipped per-cell spans or opaque tails to other logical data sets.

## First section — native reader findings

The ARMv7 code path is now traced through MapData::readPackData (0x6beec), FileManager::ReadBuffPackData (0x77d80), and MapData::LoadMapData (0x6c1e4). For selector 1, the native mode-0 reader selects the first record:

- map.dat: [0x3C, 0x1699)
- trial_map.dat: [0x38, 0x16DC)

MapData::LoadMapData checks that the first section byte is ASCII '1'; it then passes the whole record to MapData::SetRegulation (0x6b994). It directly reads section-relative byte offsets 15, 25, 26, 27, 28, 29, and 30. The current evidence records their native destinations and signedness, but does not yet assign game-semantic names. See MAP_RECORD_NOTES.md.

When MapData's byte at +0x10 is nonzero, an optional native scan begins at section-relative offset 31. It processes 33 rows of 42 bytes, checking two 14-byte slot starts per row (row offsets +0 and +14). A slot is accepted only when its byte at +1 is 0xFF and its value byte is neither 0xFF nor 0x03. Accepted indices are written to the int[100] list at MapData +0x440; nonzero values are also written to the second int[100] list at +0x5D0. The native index for each row/slot is 3*row + slot. The third 14-byte span in each row is not read by this loop. Exact predicates and actual-file candidate lists are in MAP_RECORD_NOTES.md. This still does not establish terrain or map-object semantics. The same bytes are subsequently consumed as a 100-entry BASE_DATA input array. Native getters prove that byte 0 is a base-type index/empty sentinel, byte 1 is an owner-state index (with -1 for neutral), bytes 3–6 are four signed neighbor-base indices in numeric direction slots 0..3, and byte 7 contains four 2-bit passability rules. GetChain validates links to occupied target bases and returns the matching numeric slot. The derived coordinates form a 128×128 hit-test rectangle. Actual links and ownership/type counts are documented in MAP_RECORD_NOTES.md.

### Supplied first-section comparison

| File | Bounds | Size | Byte 0 | Byte 15 | Bytes 25–30 |
|---|---|---:|---:|---:|---|
| map.dat | 0x3C–0x1699 | 5,725 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| trial_map.dat | 0x38–0x16DC | 5,796 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| tgs2009_map.dat | 0x3C–0x1646 | 5,642 | 0x31 | 0x00 | 22 FF FF 0A 05 05 |
| freemap.dat | 0xA8–0x158F | 5,351 | 0x31 | 0x01 | FF FF FF FF 05 05 |

map.dat and trial_map.dat have identical first 31 bytes. They differ at 34 positions within the first 0x589 bytes; the complete trial_map.dat first section is 71 bytes longer. Their sections 2–8 are byte-identical. These comparisons do not yet identify the semantic meaning of those differences.

## Deliberately different file

stage.dat is 420 bytes and does not have this indexed-header signature. Do not feed it to this parser or treat its first bytes as a section count. It requires its own separate format investigation.

## Inspector

tools/inspect_map_pack.py is read-only. It decodes the big-endian header and end-offset table, derives section starts/lengths, and validates all file boundaries. tools/inspect_map_record.py reports only the native-confirmed fields in a selected section; it does not attempt to decode the full record or rewrite payloads.

Run:

    python tools/inspect_map_pack.py path/to/map.dat
    python tools/inspect_map_pack.py path/to/map.dat --json
    python tools/inspect_map_record.py path/to/map.dat --section 1
    python tools/inspect_map_record.py path/to/trial_map.dat --section 1 --json
    python -m unittest discover -s tests -v

Five tests cover the indexed-container parser; 13 more cover native-confirmed record fields, BASE_DATA links/rules/item-drop pairs, the conditional scan, tail offsets, section selection, and invalid/short inputs.

## MapData::readPackData — resource selector mapping (ARMv7)

`MapData::readPackData(int) const` at 0x6BEEC switches on the signed selector at the beginning of its argument record. The five `ReadResourceData` call sites resolve to three unique bundle resource names:

| Selector | ReadResourceData call site | Resource name | ReadBuffPackData call site | Section argument | Mode |
|---:|---:|---|---:|---:|---:|
| 0 | 0x6BF7C | `map.dat` | 0x6BF9C | argument-record +4 | 0 |
| 1 | 0x6BFD8 | `freemap.dat` | 0x6BFF8 | argument-record +4 | 0 |
| 2 | 0x6C044 | `map.dat` | 0x6C060 | 10 | 0 |
| 3 | 0x6C09C | `MapInfo` | 0x6C0B8 | 11 | 0 |
| 4 | 0x6C0F4 | `map.dat` | 0x6C110 | 12 | 0 |
| 5 | shared with selector 1 at 0x6BFD8 | `freemap.dat` | shared with selector 1 at 0x6BFF8 | argument-record +4 | 0 |

Selectors 1 and 5 branch to the same resource-loading block; they are not separate resource names. All five branches call `ReadBuffPackData` with mode 0. For selectors 0 and 1/5 the section index is read from the caller's argument record at +4; selectors 2, 3, and 4 use fixed section indices 10, 11, and 12 respectively.

The `ReadResourceData` wrapper calls `ipl::File::readAllFileBundle`, which resolves the resource through `NSBundle mainBundle` and `pathForResource:ofType:`. The resource type argument passed by this loader is an empty string, so `MapInfo` is requested as a bundle resource with no extension; it is not the localized `MapInfo.strings` dictionary.

### Availability in the supplied reduced archive

| Bundle entry | Present in archive | Size |
|---|---:|---:|
| `Payload/国破れて山河.app/map.dat` | Yes | 105,397 bytes |
| `Payload/国破れて山河.app/freemap.dat` | Yes | 329,995 bytes |
| `Payload/国破れて山河.app/MapInfo` | No | — |
| `Payload/国破れて山河.app/English.lproj/MapInfo.strings` | Yes | 2,894 bytes |

`English.lproj/MapInfo.strings` starts with `bplist00` and decodes as a 40-entry binary property list. It is a localized string dictionary, not the standalone packed `MapInfo` resource requested by selector 3. Do not substitute it for the missing resource. Selector 3 / section 11 therefore cannot be validated against this trimmed archive until the actual no-extension `MapInfo` resource is available.

## Next bounded task

Resolve why the common 256-read cursor table leaves section bounds in most supplied sections after their raw mode prefixes are parsed. Keep the existing bounds failures; do not force sections through a guessed layout.

Selector 3 requests the separate no-extension `MapInfo` resource, which is absent from the trimmed archive. Obtain the actual resource before attempting a real-file validation of that selector. The similarly named `English.lproj/MapInfo.strings` is a distinct 40-entry binary plist and is not a substitute. A real section with a nonzero event count is also still required to cross-check nested-event parsing against production data.
