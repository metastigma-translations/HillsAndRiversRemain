# Source materials and reproducibility

## Supplied archive

Library filename: Hills and Rivers Remain.zip

- ZIP size: 4,672,642 bytes
- SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62
- Files inside ZIP: 337 (directory entries excluded)
- Total uncompressed size: 8,741,356 bytes

The archive is a deliberately reduced analysis set. It is not a complete IPA backup.

### File inventory

| Type | Count | Total uncompressed bytes |
|---|---:|---:|
| PNG | 171 | 2,892,015 |
| YAS | 87 | 720,280 |
| STRINGS | 61 | 114,306 |
| DAT | 5 | 641,597 |
| PLIST | 5 | 5,809 |
| NIB | 1 | 1,814 |
| CRC | 1 | 32 |
| No extension | 6 | 4,365,503 |

The six extensionless files include the main executable, iTunesArtwork, PkgInfo, CodeResources and bundle/signature-related entries.

### Production-source availability audit — 2026-12-12

The original ZIP was materialized from the project Library and independently enumerated without modifying it. Its SHA-256 matches the archive identity above. The inventory contains 337 files / 8,741,356 uncompressed bytes and **zero source-code files** with C/C++/Objective-C/Swift extensions (`.c/.cc/.cpp/.h/.hh/.hpp/.m/.mm/.swift`). The six extensionless entries are iTunesArtwork, app CodeResources, PkgInfo, the two signature metadata files, and the compiled main executable.

The only application implementation payload is `Payload/国破れて山河.app/国破れて山河`: 4,047,536 bytes, SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`, first four bytes `CA FE BA BE` (universal Mach-O). Thus the supplied original archive provides the executable and bundled resources for disassembly, **not** the production `Scene::Game` C++ source, a portable Game/Scene implementation, or its binding layer. This archive cannot satisfy the external presentation-owner dependency in the active handoff; do not request the same ZIP again.

### Localization layout

- English.lproj contains 241 files, including 56 game .strings dictionaries and the English PNG/YAS resources.
- French.lproj, German.lproj, Japanese.lproj and Spanish.lproj each contain only Settings.bundle/Root.strings.
- The game localization payloads for those other languages are not included in this archive.
- The 56 English game .strings files are binary property lists containing 1,375 key/value entries in total.
- The five Settings.bundle/Root.strings files are ordinary UTF-8/BOM text property lists, not binary plists.

### Intentionally excluded material

The archive provider explicitly omitted WAV/M4A audio, PVR texture files, and the full game payloads for other languages. Treat these omissions as deliberate. Do not repeatedly request them for the initial binary/resource-format investigation.

The executable nevertheless references audio playback code and PVR loading code. Their implementation can be analyzed from the binary without having the corresponding media payloads.

## Main executable

Bundle path: Payload/国破れて山河.app/国破れて山河

- Size: 4,047,536 bytes
- SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de
- Format: universal Mach-O
- Slices: ARMv6 and ARMv7
- Info.plist: app version 2.0.0, minimum iOS 3.0, SDK iphoneos4.3
- Bundle identifier: com.square-enix.HillsAndRiversRemain

## Important resource families

### YAS

All 87 files use a 32-byte little-endian header, a 32-byte texture-name slot table, a 32-byte texture-record table, and variable-length frame records. The ARMv6/ARMv7 loader confirms the section layout. Animation::draw exposes the destination rectangle, source rectangle, signed horizontal/vertical flip controls, and a uniform RGBA modulation byte. The read-only inspector validates all 87 files, 5,269 frames, 11,878 texture records, and 72,100 frame-to-texture references. Several texture-record fields are still unknown and are preserved verbatim. See YAS_FORMAT_NOTES.md and tools/inspect_yas.py.

The trimmed archive includes 13 PNG assets referenced by YAS; 9,084 texture records referencing those files have source rectangles that fit their PNG dimensions. Another 57 referenced PNG names (2,794 texture records) are absent from this archive, which prevents visual validation for those records but does not affect the binary-structure validation.

### DAT

Five files are present:

- map.dat — 105,397 bytes
- freemap.dat — 329,995 bytes
- stage.dat — 420 bytes
- tgs2009_map.dat — 106,114 bytes
- trial_map.dat — 99,671 bytes

Four files (map.dat, trial_map.dat, tgs2009_map.dat, freemap.dat) share an 8-byte big-endian prefix: u16 version, u16 section count, and u32 first-section start/header size. The end-offset table begins at byte 8 and contains one big-endian u32 exclusive end offset per section. The header-size equation 8 + 4*section_count holds; offsets are strictly increasing; the final offset equals the file length. All four pass the read-only inspector.

The native MapData::readPackData / FileManager::ReadBuffPackData path has been traced for the first section. MapData::LoadMapData checks for ASCII '1' at section byte 0, calls SetRegulation, and directly reads bytes at offsets 15 and 25–30. SetRegulation's control-bit behavior and an optional 33-row scan from section offset 31 are documented. The scan checks two 14-byte slots per 42-byte row and writes candidate indices to two internal int[100] arrays under exact sentinel predicates. The loader then reads 100 sequential 14-byte BASE_DATA records from section offset 31 through 0x596 and expands them to 0xB4-byte in-memory structures. Gameplay consumers confirm the first byte is a base_type_index (−1 marks an empty slot; valid values index eight base-type counters), the second is owner_state_index (0..3 select STATE_DATA; −1 denotes a neutral base), and bytes 3–6 are signed neighbor-base indices in numeric direction slots 0..3, and byte 7 stores four 2-bit passability rules. GetChain returns the matching numeric slot for a referenced occupied target; IsPassable and GetBasePath consume these links. GetBaseTotal counts occupied records, GetBaseNum sums base-type counters per state, and getNeutralBaseCount subtracts the four state counts from the total. The loader converts each record index to a 10 × 10 matrix coordinate and derives the origin of a 128×128 hit-test rectangle. GetBaseSoldier uses the owner state to select a five-slot soldier value, with owner −1 mapped to slot 4; input byte 2 populates the neutral slot. Input bytes 8–13 form three signed reward-code / unsigned threshold pairs consumed by ItemDrop(). The first passing threshold (strictly greater than Common::Random(255)) wins. ItemDrop writes the selected code to the first free slot in the five-value inventory of the active attacking state at BASE_DATA +0x1C. The field is initialized to -1 by the constructor and map loader, set from the arriving army in SetBattle, read during battle resolution, and cleared on capture/ownership change or betrayal; ARMv6 and ARMv7 lifecycle sites are documented in MAP_RECORD_NOTES.md. BASE_DATA +0x20 is a separate semantically unknown 32-bit word: it is initialized/reset to zero, preserved in the full suspend snapshot and restored on load, but no gameplay read from a BASE_DATA pointer +0x20 is proven. Its instruction-level evidence is recorded in MAP_RECORD_NOTES.md. BASE_DATA +0x2C is a runtime bitfield: the constructor zeros it, bit 0x01 is the ItemDrop one-shot guard, and bit 0x02 is toggled by opcode 13 and checked by ComputerInroad to skip that base as an AI route candidate. Actual base counts and ownership distribution are in MAP_RECORD_NOTES.md. All 54 neighbor links in each supplied map file point to occupied BASE_DATA entries; none are out of range. All 80 passability rules per file are 0, although the native IsPassable function also implements rule values 1, 2 and 3. The direction-specific index deltas are recorded numerically in MAP_RECORD_NOTES.md.

The first record tail stores extent bytes 15 and 15 at offsets 0x597/0x598. The native control byte is at `dataEnd = 0x59B + 4 × (extent0 × extent1)`; the prefix payload begins immediately after that byte. The earlier wording that placed the control word at 0x920 is withdrawn: in the common 15×15 case the control byte is at 0x91F and 0x920 is the first prefix/payload byte. The low two bits of the control byte select one of four grouping branches; the full unsigned byte is the count of length-prefixed entries. After the prefix, the paired native cursor walk makes exactly 256 chained signed-BE16 reads, then passes the final offset to Script::LoadMapEvent. Empty event-count sections branch directly to cleanup; nonzero sections are parsed as 30-byte descriptors, signed BE16 nested-command counts and marker/signed-length/payload records. The two 15×15 spans are skipped by cursor arithmetic without dereferencing their bytes. The old claims that the first sections of map.dat/trial_map.dat/tgs2009_map.dat leave bounds and that freemap.dat section 1 leaves bounds are withdrawn by the corrected 256-read trace in MAP_EVENT_NOTES.md: all 66 terminating sections parse their event payloads to section end, including all 40 Free Map sections. Only twelve scenario sections with mode 3/control 7 or 11 enter the native non-advancing prefix loop. The standalone reader, exact field semantics and opaque skipped-span data remain bounded separately; see DAT_FORMAT_NOTES.md, MAP_RECORD_NOTES.md, MAP_EVENT_NOTES.md, tools/inspect_map_pack.py, tools/inspect_map_record.py, tools/inspect_map_event_directory.py, and tools/inspect_map_events.py.

MapData::readPackData switches on a MapData selector 0..5 before reading the packed resource. Selectors 1 and 5 share a resource path and use MapData +0x04 as the section index; selectors 2, 3, 4 use fixed section indices 10, 11, 12. Each path calls ReadResourceData and then ReadBuffPackData in mode 0. The five ReadResourceData call sites resolve to three unique resources: selectors 0, 2, and 4 use `map.dat`; selectors 1 and 5 share `freemap.dat`; selector 3 requests the no-extension `MapInfo` resource. The latter is absent from this reduced archive. See DAT_FORMAT_NOTES.md.

stage.dat (420 bytes) does not use this indexed header. Its `StoryStageData::load()` reader consumes a 180-byte prefix: ten 18-byte signed records, stored as three general values followed by three five-value item arrays, expanded to ten 72-byte runtime rows. The remaining 240 bytes are not read by this method and are retained as opaque tail data by `tools/inspect_stage_data.py`. The `new_stage.dat` literal used by `SaveData::NewStage::load()/save()` is an `NSUserDefaults` key for a 168-byte `NSData` preference value, not a separate bundle resource. Its 40 boolean notification flags and save/load layout are documented in NEW_STAGE_DATA_NOTES.md. No standalone resource file is required.

### STRINGS

The English game dictionaries are binary property lists. They can be decoded with a standard plist reader. Preserve keys and placeholders such as [sec], [rate], [condition], and line breaks exactly when extracting or reinserting text.

## Evidence handling

- Keep the original ZIP and executable unchanged.
- Verify SHA-256 before comparing future dumps.
- Record offsets as file offsets or virtual addresses explicitly; never mix them.
- Keep extracted analysis products outside the source archive.
- Do not commit proprietary binaries or original game assets to this repository. Commit tools, format notes, hashes, and legally appropriate metadata only.
