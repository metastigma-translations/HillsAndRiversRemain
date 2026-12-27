# Indexed DAT container — initial recovered structure

Status: the outer offset-table structure is verified for four containers. The first map record is partially decoded through its native reader, including the conditional slot scan and the 100 × 14-byte BASE_DATA input records. Native gameplay consumers prove base type, owner state, hit-test geometry, four numeric neighbor slots, passability rules, and three ItemDrop reward-code/threshold pairs. The 15×15 tail extents and mode-0 control word are also identified. The corrected native cursor trace reads 256 BE16 values total (initial control word included); selected later sections complete the walk but have event count 0. Their trailing bytes remain unresolved.

## Native binary evidence

The ARMv7 executable retains these helpers:

| Method | Address | Behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads a signed 16-bit big-endian value |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads a signed 32-bit big-endian value |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Reads the packed resource index/boundary data |
| MapData::readPackData(int) const | 0x6beec | Selects and reads packed map-data resources |

GetBuffTo2Byte sign-extends the first source byte as the high byte, then combines the second byte as the low byte; the result is a signed BE16. GetBuffTo4Byte does the same for four bytes, producing a signed BE32. ReadBuffPackData calls these helpers for its version and offset/boundary reads. In mode 0 it reads the version at byte offset 0, computes the section-table base as `2 * (version + 1 + 2 * section_index)`, reads the start BE32 there and the exclusive end BE32 four bytes later, then copies exactly that byte range.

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

`MapData::LoadMapData(bool)` calls `MapData::readPackData(int)`; the latter switches on MapData +0x00 (resource selector), not on the indexed-file section number.

| MapData selector | Bundle resource | `ReadBuffPackData` section index | Mode |
|---:|---|---:|---:|
| 0 | `map.dat` | MapData +0x04 (zero-based) | 0 |
| 1 | `freemap.dat` | MapData +0x04 (zero-based) | 0 |
| 2 | `map.dat` | 10 (zero-based) | 0 |
| 3 | `MapInfo` (no extension) | 11 (zero-based) | 0 |
| 4 | `map.dat` | 12 (zero-based) | 0 |
| 5 | same resource-loading block as selector 1: `freemap.dat` | MapData +0x04 (zero-based) | 0 |

All five branches use `ReadBuffPackData` mode 0. Selectors 1 and 5 share one code path. The exact call addresses and resource-entry availability are recorded in the later **MapData::readPackData — resource selector mapping** section.

In the ordinary in-image `Scene::Game::LoadMapData(bool)` path, `MapData::Initialize()` clears MapData +0x00 to zero and the caller copies Game +0xA7E0 into MapData +0x04. No write changes MapData +0x00 before `MapData::LoadMapData` calls `readPackData`, so that call selects resource 0 (`map.dat`). A fresh story sets Game +0xA7E0 to zero, selecting zero-based section index 0. A resumed story restores the saved raw value; its save/progression meaning remains unresolved.

Do not conflate the resource selector with the indexed-file section index: they are two separate levels. The first chooses a bundle resource; the second chooses a zero-based section inside that resource.

## First section — native reader findings

The ARMv7 code path is now traced through MapData::readPackData (0x6beec), FileManager::ReadBuffPackData (0x77d80), and MapData::LoadMapData (0x6c1e4). On the fresh-story path, MapData selector 0 chooses `map.dat` and the zero-based section index 0 selects the first record:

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
| 0 | 0x6BF7C | `map.dat` | 0x6BF9C | `MapData +0x04` (0-based) | 0 |
| 1 | 0x6BFD8 | `freemap.dat` | 0x6BFF8 | `MapData +0x04` (0-based) | 0 |
| 2 | 0x6C044 | `map.dat` | 0x6C060 | 10 | 0 |
| 3 | 0x6C09C | `MapInfo` | 0x6C0B8 | 11 | 0 |
| 4 | 0x6C0F4 | `map.dat` | 0x6C110 | 12 | 0 |
| 5 | shared with selector 1 at 0x6BFD8 | `freemap.dat` | shared with selector 1 at 0x6BFF8 | `MapData +0x04` (0-based) | 0 |

Selectors 1 and 5 branch to the same resource-loading block; they are not separate resource names. All five branches call `ReadBuffPackData` with mode 0. The selector-0 and selector-1/5 paths pass `MapData +0x04` as a **zero-based** section index; selectors 2, 3, and 4 use fixed zero-based indices 10, 11, and 12 respectively.

### Section-index base and runtime caller

`FileManager::ReadBuffPackData` at 0x77D80 reads the file version with `GetBuffTo2Byte(file, 0)`. With the supplied files' version value 1, section index `i` selects its start and exclusive-end table words at byte offsets `4 + 4*i` and `8 + 4*i`. Thus index 0 reads the two header words at file offsets 0x04 and 0x08; it is the first section, not an invalid section 0.

For the supplied `map.dat`, the eight header bytes are `00 01 00 0D 00 00 00 3C`, and the first end-offset word at 0x08 is `00 00 16 99`. Therefore zero-based index 0 resolves to file range `[0x3C, 0x1699)`.

The direct ARMv7 call to `MapData::readPackData(int) const` is at 0x6C390 inside `MapData::LoadMapData(bool)`; the paired ARMv6 call is at 0x6DB5C. At that call site the selector argument is loaded from `MapData +0x00`. `MapData::Initialize()` initially clears this field to zero (ARMv7 0x6B7CC; ARMv6 equivalent in the paired constructor path), but this is not its final value for every game mode: `Scene::Game::LoadMapData(bool)` subsequently copies `Game +0xA7E4` into `MapData +0x00`, and separately copies `Game +0xA7E0` into `MapData +0x04`. The latter is the zero-based section/map index; it is not the resource selector. The earlier statement that the in-image caller always chooses selector 0 was incorrect and is withdrawn. Selector 0 is the Story path; Free Map writes selector 1 and therefore selects `freemap.dat` as shown in the paired trace below.

`Scene::Game::startStoryGame()` at 0x3A420 clears `Game +0xA7E0` to zero for a fresh story. If the current Story save-slot flag at `SaveData::Story +0x360` is set, it calls `Scene::Game::loadSaveData()`, which copies `SaveData::Story +0x364` into `Game +0xA7E0`. It then calls `GameStart(false)`; `GameStart` calls `LoadMapData(true)` unconditionally. The fresh-story path therefore selects `map.dat` index 0, i.e. the first section. For a resumed story, the selected index is the value restored from the active save slot.

A separate save-data detail remains unresolved: `createSaveData()` writes `Game +0xA7E0 + 1` into the saved StorySlot field at +4, while `loadSaveData()` copies that field straight back to `Game +0xA7E0` without an observed decrement. Preserve this as a raw dataflow fact for now; do not normalize it or label it an off-by-one until the save/progression semantics are traced.

### Fresh-story first-section cursor — nonzero mode pending

The fresh-story path selects zero-based map.dat section index 0 (the first indexed section). For its 15×15 tail, dataEnd is 0x91F. The signed parser-control byte is therefore at section offset 0x91F and is 0x05, selecting mode 1. The first bytes after that control byte begin at 0x920; their first BE16 value is 0x000C, but this is payload data and must not be interpreted as the mode byte or as the first common-table control word.

The mode-1 prefix/cursor branch has not yet been reconstructed with the corrected control-byte offset. The former table showing reads at 0x920, 0x92E, and 0xFB3, and the conclusion that the fresh-story path leaves bounds before read four, are withdrawn. No fresh-story event offset or event count is currently established. The exact caller-level resource and section provenance remains valid; see the native branch audit in MAP_EVENT_NOTES.md.

The `ReadResourceData` wrapper calls `ipl::File::readAllFileBundle`, which resolves the resource through `NSBundle mainBundle` and `pathForResource:ofType:`. The resource type argument passed by this loader is an empty string, so `MapInfo` is requested as a bundle resource with no extension; it is not the localized `MapInfo.strings` dictionary.

### Availability in the supplied reduced archive

| Bundle entry | Present in archive | Size |
|---|---:|---:|
| `Payload/国破れて山河.app/map.dat` | Yes | 105,397 bytes |
| `Payload/国破れて山河.app/freemap.dat` | Yes | 329,995 bytes |
| `Payload/国破れて山河.app/MapInfo` | No | — |
| `Payload/国破れて山河.app/English.lproj/MapInfo.strings` | Yes | 2,894 bytes |

`English.lproj/MapInfo.strings` starts with `bplist00` and decodes as a 40-entry binary property list. It is a localized string dictionary, not the standalone packed `MapInfo` resource requested by selector 3. Do not substitute it for the missing resource. Selector 3 / section 11 therefore cannot be validated against this trimmed archive until the actual no-extension `MapInfo` resource is available.

### ARMv6/ARMv7 cross-check and three-file first-section comparison

The cursor implementation was compared instruction-by-instruction in both Mach-O slices. No architecture-specific difference explains the out-of-range cursor.

| Operation | ARMv7 | ARMv6 | Confirmed behavior |
|---|---:|---:|---|
| `MapData::LoadMapData(bool)` | 0x6C1E4 | 0x6D9B0 | Same native loader path |
| Width/height reads | 0x6CFCC–0x6CFD8 | corresponding path before 0x6E7E0 | Reads section bytes 0x597 and 0x598 |
| Initial skip cursor | 0x6D01C | literal loaded at 0x6E7E0 | Starts at 0x59B |
| Two 15×15 skip passes | 0x6D030–0x6D058 | 0x6E7F0–0x6E81C | Two passes of width×height iterations; each adds 2 |
| First mode-byte read | 0x6D06C | 0x6E82C | Reads the byte at section offset 0x920 |
| First BE16 table read | 0x6D0D4 | 0x6E898 | Reads at the post-prefix cursor |
| Eight-read group loop | 0x6D1C0–0x6D2DC | 0x6E9A4–0x6EAC4 | Repeats 32 groups, advancing the cursor by each signed value plus 2 |

The two skipped spans are exactly `2 × width × height × 2` bytes. With width=15 and height=15, the cursor moves from 0x59B by 900 bytes to 0x91F, then advances one more byte to 0x920. The mode byte is read there. When the raw mode is zero, the common signed-BE16 table begins at the same offset.

The byte reader itself is identical in signedness and byte order:

- ARMv7 `FileManager::GetBuffTo2Byte` at 0x77CC8: `ldrsb` loads the first byte as the signed high byte; `ldrb` loads the second byte; the routine combines them as a signed BE16.
- ARMv6 `FileManager::GetBuffTo2Byte` at 0x79524: the same three-instruction sequence and result.

Both slices implement the same cursor recurrence: read signed BE16 at the current cursor, then add `value + 2` to obtain the next cursor. Each group consumes eight values; the loop advances its group counter by eight until it reaches 256. The ARMv6/ARMv7 comparison therefore does not reveal a different endianness, signedness, starting address, skip count, or group stride.

The same initial bytes also occur in all three supplied scenario-map variants:

| File | First section bounds | Section length | Width × height | Mode byte at 0x920 | Reads at 0x920 / 0x92E / 0xFB3 |
|---|---|---:|---:|---:|---|
| `map.dat` | 0x3C–0x1699 | 5,725 | 15×15 | 0 | `000C / 0683 / 8142` |
| `trial_map.dat` | 0x38–0x16DC | 5,796 | 15×15 | 0 | `000C / 0683 / 8142` |
| `tgs2009_map.dat` | 0x3C–0x1646 | 5,642 | 15×15 | 0 | `000C / 0683 / 8142` |

The full section-relative byte slice `[0x59B, 0xFB5)` is identical across all three files: 2,586 bytes with SHA-256 `23da5414b6a19b897a6573ea5c8652f98eecfa3288fb42b8262b761af3ac1108`. This includes both 15×15 skipped spans, the mode byte, and all bytes reached by the first three cursor reads. Separately, `[0x59B, 0x920)` is 901 identical bytes (SHA-256 `22ea77de01f8f83774610dcff5c789c1b2f885b558a12e785b989edf519b6104`), and `[0x920, 0xFB5)` is 1,685 identical bytes (SHA-256 `1914d0f2886927f6d62caf2b40a83a70b5d18dd2b0953898ada7216b4ad5ae5a`). These are hashes of section-relative slices, not whole files.

For each of those files, the three signed values and resulting positions are the same:

| Read | Section offset | Bytes | Signed BE16 | Next cursor |
|---:|---:|---|---:|---:|
| 1 | 0x920 | `00 0C` | 12 | 0x92E |
| 2 | 0x92E | `06 83` | 1667 | 0xFB3 |
| 3 | 0xFB3 | `81 42` | -32446 | -0x6F09 |

The fourth read would therefore use a negative string index in all three first sections. This confirms that the byte sequence is shared by the supplied scenario-map variants and that the ARMv6 and ARMv7 readers agree. It does **not** establish whether the archive is incomplete, the table is being interpreted without some additional condition, or the original unchecked access happens to rely on behavior not yet modeled. Do not patch the parser or claim an original-game crash on this evidence alone.

### Fresh-story caller provenance audit — selector, section, and byte origin

The selected input was rechecked against the supplied archive and executable, rather than relying only on the earlier inventory:

| Material | Verified value |
|---|---|
| Supplied archive SHA-256 | `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62` |
| Universal executable SHA-256 | `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de` |
| `map.dat` SHA-256 | `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177` |
| First section | `[0x3C, 0x1699)`, 5,725 bytes |
| Extracted first-section SHA-256 | `74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc` |

The ARMv7 caller chain establishes the fresh-story inputs:

1. `Scene::Game::startStoryGame()` at `0x3A420` stores zero to `Game +0xA7E4` (resource selector), `Game +0xA7E8` (active state index), and `Game +0xA7E0` (map-section index). It writes 1 to `Game +0xA7F0`. It checks `SaveData::Story +0x360`; only a nonzero byte takes the call to `loadSaveData()` at `0x3A468`. On the fresh path, the zero section index is therefore not replaced by a StorySlot value. The function then calls `clearSuspendSaveData()` and `GameStart(false)` at `0x3A47C`.
2. `Scene::Game::GameStart(bool)` at `0x37F10` calls `initState()` at `0x37F28`, then calls `LoadMapData(true)` at `0x37F34`. The latter call receives literal 1 regardless of the incoming false argument.
3. `Scene::Game::initState(int)` at `0x1B744` reads `Game +0xA7E0` when obtaining StoryStageData general/item values (loads at `0x1B820` and `0x1B838`). The inspected function does not store to `Game +0xA7E0`; it does not change the selected section between `startStoryGame()` and map loading.
4. `Scene::Game::LoadMapData(bool)` at `0x37A7C` constructs and initializes a temporary MapData. It copies `Game +0xA7E4` into temporary `MapData +0x00` (resource selector) at `0x37B54..0x37B64`, and `Game +0xA7E0` into temporary `MapData +0x04` (section index) at `0x37B74..0x37B7C`. It then calls `MapData::LoadMapData(bool)` at `0x37BDC`.
5. `MapData::LoadMapData(bool)` invokes `MapData::readPackData(int)` with `MapData +0x00`. Selector 0 chooses `map.dat`; the unchanged `MapData +0x04` is passed as the zero-based section index. Thus the fresh path resolves to `map.dat`, section 0.
6. `FileManager::ReadBuffPackData` mode 0 reads that section's start/end offsets and copies precisely the half-open byte range `[start,end)` into the returned string. The section-relative cursor at `0x920` is therefore file offset `0x95C`; reads at `0x92E` and `0xFB3` come from file offsets `0x96A` and `0xFEF`, respectively. The indexed-file header and offset table are not part of the returned section string.

**Result:** the fresh-story caller audit confirms the exact resource, section index, extracted section bytes, and local cursor origin. No alternate selector, saved section index, or intervening write explains the negative fourth cursor. ARMv6 and ARMv7 also agree on the signed-BE16 reader and cursor recurrence, and the same first three values are present in all three supplied scenario-map variants.

The discrepancy is now narrowed to the interpretation/contract of the common cursor table or to source/runtime information absent from the reduced archive. The evidence does not establish that the map bytes are corrupt or that the original game crashes. Keep the inspector's bounds rejection; do not change signedness, cursor arithmetic, or parser behavior without new evidence.

## Next bounded task
## Next bounded task

The caller/provenance audit above is complete: the fresh-story path selects resource 0 (`map.dat`) and section 0, and no intervening Game/MapData write changes that selection before the common cursor table reads the extracted section. The 0x920 / 0x92E / 0xFB3 sequence still produces a negative fourth cursor in all three supplied first-section variants. The underlying cursor-table contract remains unresolved. Preserve the bounds-checked rejection; do not patch the parser or claim an original-game crash.

Selector 3 requests the separate no-extension `MapInfo` resource, which is absent from the trimmed archive. The similarly named `English.lproj/MapInfo.strings` is a distinct 40-entry binary plist and is not a substitute. A real section with a nonzero event count is also still required to cross-check nested-event parsing against production data.


## Story mode-3/control-7-or-11 sections — separate section framing and parser state

The section-relative dataEnd is 0x59B + 4*u8[0x597]*u8[0x598]. For the Story sections 6–7 (21×21) it is 0xC7F; for sections 8–9 (30×30) it is 0x13AB. The control byte is at dataEnd, and the prefix cursor starts at dataEnd+1. The control byte's low two bits select prefix mode while the full byte supplies the progress-counter bound. This is separate from header byte +0x0B and from the MapData+0x10 optional pre-scan flag. Full binary/data evidence and raw cursor traces: docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.

## Free Map selector-1 resource path — paired ARMv6/ARMv7 trace (2026-12-27)

**Purpose:** prove the original filename and exact loader chain for a new Free Map session. This is native code evidence, not a second parse of the 40 DAT sections and not a live runtime capture.

### Mode selector and map-index provenance

| Operation | ARMv7 | ARMv6 | Confirmed dataflow |
|---|---:|---:|---|
| `Scene::Game::startFreeGame(FreeModeData const&)` entry | `0x3A0D8` | `0x3B300` | New Free Map launch |
| Store selector 1 to `Game +0xA7E4` | `0x3A0F8` | `0x3B324` | Selects the `freemap.dat` branch |
| Copy `FreeModeData +0x00` to `Game +0xA7E0` | `0x3A10C` | `0x3B334` | Map ID / zero-based section index; native assert `<=39` |
| `Scene::Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38BA4` | Constructs the temporary `MapData` object |
| Copy `Game +0xA7E4` to temporary `MapData +0x00` | load `0x37B54`, store `0x37B64` | load `0x38C7C`, store `0x38C8C` | Resource selector |
| Copy `Game +0xA7E0` to temporary `MapData +0x04` | load `0x37B74`, store `0x37B7C` | load `0x38C9C`, store `0x38CA4` | Zero-based section index / map ID |
| Call `MapData::LoadMapData(bool)` | `0x37BDC` | `0x38D04` | Consumes the selected resource and section |
| `MapData::LoadMapData(bool)` calls `readPackData(int)` | `0x6C390` | `0x6DB5C` | Passes `MapData +0x00` as selector |

Thus a new Free Map session carries two distinct values: selector **1** chooses the bundle resource, while `FreeModeData +0x00` supplies the zero-based section index within that resource. `MapData::Initialize()`'s temporary zero does not override the later copy from `Game +0xA7E4`.

### Selector-1/selector-5 filename and indexed-section call

`MapData::readPackData(int) const` is ARMv7 `0x6BEEC` / ARMv6 `0x6D6B8`. Its switch maps selector 1 and selector 5 to the same basic-block path; neither has a separate filename or separate `ReadBuffPackData` call.

| Native operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Selector 1/5 common branch start | `0x6BFC4` | `0x6D790` |
| `FileManager::ReadResourceData(NSString*)` call | `0x6BFD8` | `0x6D7A4` |
| `FileManager::ReadBuffPackData(std::string const&,int,int)` call | `0x6BFF8` | `0x6D7C4` |
| `FileManager::ReadResourceData(NSString*)` entry | `0x77D08` | `0x79564` |
| Wrapper call to `ipl::File::readAllFileBundle(NSString*)` | `0x77D14` | `0x79570` |

The selector-1/5 branch constructs its `NSString` argument from an in-image CFString literal. The exact `__DATA,__cfstring` entries are:

| Slice | CFString object | C-string address | Length | Literal |
|---|---:|---:|---:|---|
| ARMv7 | `0x1023DC` | `0xF7F80` | `0x0B` | `freemap.dat` |
| ARMv6 | `0x1043DC` | `0xF9F80` | `0x0B` | `freemap.dat` |

The subsequent `ReadBuffPackData` arguments in both slices are: section index from `MapData +0x04`, and mode `0`. It does not use a fixed section number for selector 1/5. For Free Map this index is the `Game +0xA7E0` value originating from `FreeModeData +0x00` (0..39).

### Bundle lookup and byte-read wrapper

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `ipl::File::readAllFileBundle(NSString*)` entry | `0xC1A4` | `0xCADC` |
| Calls `ipl::File::bundlePath(NSString*)` | `0xC204` | `0xCB3C` |
| Calls `ipl::File::readAllFile(std::string const&)` | `0xC218` | `0xCB50` |
| `ipl::File::bundlePath(NSString*)` entry | `0x576E0` | `0x58BFC` |

`bundlePath` uses the main application bundle and the Objective-C resource-path lookup (`NSBundle mainBundle` / `pathForResource:ofType:`); the type argument is an empty string. Therefore the exact request is the no-subdirectory bundle resource `freemap.dat` with no extension type, not a synthesized filename and not a localized `MapInfo.strings` file. The `ReadResourceData` wrapper passes the resulting resource bytes to `ReadBuffPackData`, which then selects the indexed section using the zero-based `MapData +0x04` value.

### Evidence boundary

- **Confirmed:** a new Free Map start writes `Game +0xA7E4 = 1`; `Game::LoadMapData` transfers it to `MapData +0x00`; selector 1/5 requests the literal `freemap.dat`; both ARM slices use `ReadResourceData` → `readAllFileBundle` → `bundlePath` → `readAllFile`, then `ReadBuffPackData` with `MapData +0x04` and mode 0.
- **Confirmed:** `Game +0xA7E0` / `MapData +0x04` is a distinct section/map ID value, not the filename selector. The original bundle has `freemap.dat`; its outer indexed pack contains 40 sections as already recorded above.
- **Correction:** the earlier 'selector 0 is always used by Scene::Game::LoadMapData' statement was false. It confused `MapData::Initialize()`'s temporary zero with the subsequent Game-mode selector store. The correction is supported by paired instructions in both slices.
- **Open:** this trace establishes the data file consumed by the Free Map section loader. It does not claim that every texture, audio clip, PVR, localized string, or optional content asset needed to render/play the map has been enumerated or loaded.
