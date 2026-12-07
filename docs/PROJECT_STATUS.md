# Project status

Last updated: 2026-12-07

## Overall status

**Stage 0 — source inventory and binary reconnaissance: complete for the supplied archive.**

**Stage 1 — YAS draw and first DAT map-record paths: traced in ARMv7, with ARMv6 comparison for YAS.**

**Portable runtime: not started.**

The repository contains read-only YAS, indexed-DAT, and native-confirmed map-record inspectors with automated tests. No game code has been ported and no desktop or Android build exists yet.

## Stage breakdown

| Stage | Status | Evidence / exit condition |
|---|---|---|
| 0. Archive and executable inventory | Complete | Archive inventory, executable hash, Info.plist, Mach-O architectures, linked frameworks |
| 1. Binary symbol and code map | Initial pass complete; YAS draw and first DAT map-record paths traced | YAS ARMv6/ARMv7 paths compared; ARMv7 ReadBuffPackData, MapData::readPackData, SetRegulation control flow, and LoadMapData scan traced |
| 2. Resource format recovery | YAS format recovered; DAT outer index and first-record selection predicates partially recovered | YAS: 87/87; four indexed DATs pass; SetRegulation control bits and 33-row conditional scan documented; BASE_DATA semantics remain open |
| 3. Game-state reconstruction | Not started | Documented state structures, turn/update order, movement, battle, AI, events and victory conditions |
| 4. Portable core | Not started | Platform-independent simulation with deterministic tests |
| 5. Desktop shell | Not started | Windows and Linux builds, input, rendering, saves |
| 6. Android shell | Not started | Android build using the same core |
| 7. Parity and release | Not started | Scenario-based comparison against original behavior and packaged builds |

## Verified technical findings

- App bundle identifier: com.square-enix.HillsAndRiversRemain
- App version: 2.0.0
- Minimum iOS version: 3.0
- Build SDK: iphoneos4.3
- Universal executable slices: ARMv6 and ARMv7
- The native game layer is C++ and exposes Scene:: and ipl:: symbols.
- The application shell uses Objective-C/UIKit and EAGLView/OpenGL ES.
- The symbol table preserves method names, method addresses, and many original source/header path records.
- The YAS container has a recovered 32-byte header, fixed 32-byte name and texture tables, and bounded variable-length frame records.
- The YAS texture record has a recovered destination rectangle, source rectangle, signed flip controls, and a uniform RGBA modulation byte.
- Four DAT containers use a common version/count/header-size prefix and a big-endian table of exclusive section-end offsets. Their final offsets match file sizes exactly.
- stage.dat is a separate 420-byte file and does not use this indexed-container header.
- The first map DAT record starts with ASCII '1'; MapData::LoadMapData directly consumes section offsets 15 and 25–30, calls SetRegulation, and optionally scans 33 rows × 42 bytes from section offset 31 to 0x588. Each row has two scanned 14-byte slot starts with exact sentinels documented in MAP_RECORD_NOTES.md.
- Audio implementation symbols include ipl::BackGroundMusic and ipl::SoundEffect.
- Texture implementation symbols include ipl::Texture::loadPvr and ipl::PVRLoader.

## Next bounded task

Trace how the two selected index lists feed the later BASE_DATA initialization in MapData::LoadMapData. Keep semantic names provisional until the consumers establish them.

## Session handoff checklist

At the beginning of a resumed session:

1. Read this file, SOURCE_MATERIALS.md, PORTABILITY_AUDIT.md, YAS_FORMAT_NOTES.md, DAT_FORMAT_NOTES.md, MAP_RECORD_NOTES.md, and ROADMAP.md.
2. Check the current repository branch, latest commit, open issues/PRs, and CI status.
3. State overall port status and each stage status.
4. Continue only from the next bounded checkpoint; do not repeat completed inventory work unless new evidence contradicts it.
