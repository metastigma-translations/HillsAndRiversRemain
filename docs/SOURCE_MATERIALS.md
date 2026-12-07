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

All 87 files begin with the four-byte signature YAS\0. A version-like field follows. Several files contain embedded PNG names in their header/table region (for example stage01_01.png, splash.png, title_chara_001.png). This strongly suggests a proprietary resource/animation container, but the complete record layout and payload encoding have not yet been established.

Do not assume that every YAS payload is a plain PNG or that a YAS file contains only one image.

### DAT

Five files are present:

- map.dat — 105,397 bytes
- freemap.dat — 329,995 bytes
- stage.dat — 420 bytes
- tgs2009_map.dat — 106,114 bytes
- trial_map.dat — 99,671 bytes

The map-like DAT files share a structured prefix containing a version/count-like pair and a sequence of big-endian offsets. The meaning of every field and the payload boundaries remain to be verified.

### STRINGS

The English game dictionaries are binary property lists. They can be decoded with a standard plist reader. Preserve keys and placeholders such as [sec], [rate], [condition], and line breaks exactly when extracting or reinserting text.

## Evidence handling

- Keep the original ZIP and executable unchanged.
- Verify SHA-256 before comparing future dumps.
- Record offsets as file offsets or virtual addresses explicitly; never mix them.
- Keep extracted analysis products outside the source archive.
- Do not commit proprietary binaries or original game assets to this repository. Commit tools, format notes, hashes, and legally appropriate metadata only.
