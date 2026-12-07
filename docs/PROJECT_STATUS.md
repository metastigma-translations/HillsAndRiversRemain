# Project status

Last updated: 2026-12-07

## Overall status

**Stage 0 — source inventory and binary reconnaissance: complete for the supplied archive.**

**Portable runtime: not started.**

The repository is initialized and contains the initial research baseline. No game code has been ported and no desktop or Android build exists yet. The YAS format now has a read-only parser with automated tests; this is a data-inspection tool, not a playable runtime.

## Stage breakdown

| Stage | Status | Evidence / exit condition |
|---|---|---|
| 0. Archive and executable inventory | Complete | Archive inventory, executable hash, Info.plist, Mach-O architectures, linked frameworks |
| 1. Binary symbol and code map | Initial pass complete | ARMv6/ARMv7 symbol records and source-path metadata extracted; gameplay routines still need bounded analysis |
| 2. Resource format recovery | YAS container layout recovered; texture-record tail still opaque | Read-only YAS parser; ARMv6/ARMv7 loader comparison; all 87 supplied files validate, including 5,269 frames and 72,100 references |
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
- The symbol table preserves method names, method addresses, and many original source/header path records. The YAS loader and frame updater have been traced in both ARMv6 and ARMv7 slices.
- Audio implementation symbols include ipl::BackGroundMusic and ipl::SoundEffect.
- Texture implementation symbols include ipl::Texture::loadPvr and ipl::PVRLoader.\n- The YAS container has a recovered 32-byte header, fixed 32-byte name and texture tables, and bounded variable-length frame records.

## Next bounded task

Decode the remaining 28 bytes of each 32-byte YAS texture record through the native draw path. Keep DAT-map analysis as a separate task.

## Session handoff checklist

At the beginning of a resumed session:

1. Read this file, SOURCE_MATERIALS.md, PORTABILITY_AUDIT.md, and ROADMAP.md.
2. Check the current repository branch, latest commit, open issues/PRs, and CI status.
3. State overall port status and each stage status.
4. Continue only from the next bounded checkpoint; do not repeat completed inventory work unless new evidence contradicts it.
