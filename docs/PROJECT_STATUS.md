# Project status

Last updated: 2026-12-07

## Overall status

**Stage 0 — source inventory and binary reconnaissance: complete for the supplied archive.**

**Stage 1 — YAS draw and first DAT map-record paths: traced in ARMv7, with ARMv6 comparison for YAS.**

**Portable runtime: not started.**

The repository contains read-only YAS, indexed-DAT, native-confirmed map-record, and mode-aware map-event inspectors with automated tests. The first map record has a documented 100 × 14-byte BASE_DATA input layout, base-type/owner semantics, neutral-base soldier slot, hit-test geometry, numeric neighbor slots, passability rules, three ItemDrop reward-code/threshold pairs, runtime attacker-state lifecycle at BASE_DATA +0x1C, and flag bits at +0x2C. The map-event tracer reads the raw mode byte at 0x920, parses its length-prefixed entries using the low-two-bit grouping selector, then mirrors 32 × 8 signed BE16 cursor reads. Only selected later sections complete the common table; those valid supplied examples have event-count byte 0. EventDataInit, IsEventAppear, ConditionCheck's six numeric condition types, and the 30-byte event descriptor/nested-record wire boundaries are documented. Script::ScriptFunc's 0..42 dispatch table has been checked directly in both ARMv6 and ARMv7. In the final command range, 34 is shared advance, 35 skipGoto, 36 yesNo, 37 if, 38 goto, 39 randomGoto, 40 gameEnd, 41 shared advance, and 42 ScriptFuncEnd. Opcodes 7–14 cover inventory, entry bits, base type/soldier/owner changes, neighbor links/ArmyCarry, AI exclusion, and WarInfo selection. Opcode 18's YAS and generic effects have their completion/update and draw paths documented in both slices; generic selectors 18–23 use the missing `base_flash.png` atlas. Opcode 20 fade direction/style and drawing consumers are traced; opcode 21 flash and opcode 22 tone update/draw/release paths are documented; opcode 23 has a tested Shake waveform reference model; opcode 24 scrolls toward a state head base or explicit grid coordinate; opcodes 25 and 27 update scenario-specific visual overlays/textures. Opcodes 30–33 cover BGM and sound effects. No game code has been ported and no desktop or Android build exists yet.

## Stage breakdown

| Stage | Status | Evidence / exit condition |
|---|---|---|
| 0. Archive and executable inventory | Complete | Archive inventory, executable hash, Info.plist, Mach-O architectures, linked frameworks |
| 1. Binary symbol and code map | Initial pass complete; YAS draw and first DAT map-record paths traced | YAS ARMv6/ARMv7 paths compared; ARMv7 ReadBuffPackData, MapData::readPackData, SetRegulation control flow, and LoadMapData scan traced |
| 2. Resource format recovery | YAS format recovered; indexed-DAT outer parser complete; first map-record and stage.dat payloads partially recovered | YAS: 87/87; four indexed DATs pass; first-record BASE_DATA and cursor path documented with the unresolved bounds discrepancy; stage.dat's first 180 bytes are decoded as 10 × 18 signed values and expanded to 10 × 72 runtime rows; its 240-byte tail remains opaque |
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
- stage.dat is a separate 420-byte file and does not use this indexed-container header. `StoryStageData::load()` reads its first 180 bytes as ten 18-byte signed records and expands them to 720 bytes of runtime records; the remaining 240 bytes are not consumed by that method. See STAGE_DATA_NOTES.md. `new_stage.dat` is a distinct resource referenced by `SaveData::NewStage` and is absent from the reduced archive.
- The first map DAT record starts with ASCII '1'; MapData::LoadMapData directly consumes section offsets 15 and 25–30, calls SetRegulation, and optionally scans 33 rows × 42 bytes from section offset 31 to 0x588.
- The loader then reads 100 sequential 14-byte BASE_DATA records from [0x1F, 0x597), expands them to 0xB4-byte in-memory records, and computes a 10 × 10 matrix index. Gameplay consumers confirm byte 0 is the base-type index/empty sentinel, byte 1 is the owner-state index (−1 = neutral), bytes 3–6 are numeric neighbor-base references in slots 0..3, byte 7 contains four directional passability rules, and derived coordinates are origins of 128×128 hit-test rectangles. GetChain validates references to occupied bases and returns the matching numeric slot.
- ItemDrop() consumes three reward-code/threshold pairs at BASE_DATA +0x64..+0x78, uses Random(255), and selects the first threshold greater than the random result. BASE_DATA +0x1C is now decoded as the transient attacking STATE_DATA index: MapData loads it as -1, SetBattle assigns the arriving army's owner, battle-power calculations and ArmyArrival read it, and capture uses it for ItemDrop/EventCheck before transferring the base to that state and clearing it.
- The first record tail contains two 15×15-sized spans, one skipped byte at 0x91F, and a raw mode byte at 0x920. Its low two bits select one of four grouping branches; the full unsigned value is the count of length-prefixed entries. The common cursor table then performs 256 signed BE16 reads. The archive has selectors 0–3; sections 11 and 12 of map.dat, trial_map.dat, and tgs2009_map.dat complete the walk but yield event count 0. Other sections are rejected by bounds checks after their prefixes are parsed.
- Audio implementation symbols include ipl::BackGroundMusic and ipl::SoundEffect.
- Texture implementation symbols include ipl::Texture::loadPvr and ipl::PVRLoader.

## Next bounded task

All command slots 0–42 now have a native dispatch classification and the final control handlers are documented: opcode 40 stores the Game end-result/winner-present value and clears the script stack; opcode 41 uses the shared cursor-advance path; opcode 42 ends the event script and can restore a saved parent script. BASE_DATA +0x2C is confirmed as a runtime bitfield: bit 0x01 guards ItemDrop against repeat execution; opcode 13 toggles bit 0x02, which ComputerInroad uses to exclude a neighboring base from computer-player inroad selection. MapData::readPackData has a confirmed selector switch 0–5: selectors 1 and 5 share a resource path; selectors 2–4 use fixed sections 10, 11, and 12; all call ReadBuffPackData mode 0. Five ReadResourceData call sites now map to three bundle resource names: selectors 0, 2, and 4 use `map.dat`; selectors 1 and 5 share `freemap.dat`; selector 3 uses no-extension `MapInfo` and section 11. The trimmed archive lacks standalone `MapInfo`; `English.lproj/MapInfo.strings` is a separate 40-entry binary plist. The ARMv7 call-site audit found no second reader for the skipped 15×15 spans or opaque DAT tails. Runtime dataflow now shows that a fresh story sets `Game +0xA7E0 = 0`, `GameStart` calls `LoadMapData(true)`, and the sole readPackData call uses selector 0 with that zero-based value as the `map.dat` section index. The fresh-story first section leaves the reconstructed cursor walk before read 4 in both ARMv6 and ARMv7. Both slices use the same 0x59B-to-0x920 skip, the same signed-BE16 cursor logic, and the same eight-read grouping. The entire section-relative region 0x59B–0xFB5 is byte-identical in the first sections of map.dat, trial_map.dat, and tgs2009_map.dat (2,586 bytes; SHA-256 `23da5414b6a19b897a6573ea5c8652f98eecfa3288fb42b8262b761af3ac1108`); the fourth cursor is negative in all three. This is not an architecture-specific difference, and it is not evidence by itself that the original game crashes. Opcode 29 is also a direct command-index advance path. ShakeFunc waveform selector 0 is decoded from the actual ARMv6/ARMv7 branch arithmetic into separate X/Y reference curves; the second-quarter truncation order and X-to-Y temporary store are tested. Its +178 counter is a 31-bit tick; command byte +9 is stored at Script +0x174 but has no direct load in either retained Script slice (no consumer is proven). The four scenario-30 mapFill key pairs and their source/destination CGRect values are decoded and cross-checked in ARMv6/ARMv7; their game-facing names remain unresolved. Fade rendering is now traced through DrawEventCtrl/drawFade/drawSpecialFade: +1 is direction, +2 is drawing style 0–3, style 0 is a full-screen RGB fade, and styles 1–3 are numeric rectangle-pattern paths; the draw order is tone → fade → flash. Flash/tone update cadence is tied to EventCtrl calls as documented; the visual names of the six generic effect selectors remain unknown because their `base_flash.png` atlas is absent from the reduced archive. The full state-18 update/release path is traced: YAS animation completion or the generic cursor-marker path releases the completion gate; the latter uses the modulo-10 visibility toggle, clears its marker vector after the 61st update call, and has a verified render gate in both ARMv6/ARMv7. The six generic selectors 18–23 map to six 128×128 atlas cells. The secondary SetBaseUser overload is now decoded as an adapter from flat BASE_DATA index to 10×10 matrix coordinates; the core three-argument method remains the ownership implementation. The runtime lifecycle of BASE_DATA +0x1C is resolved as the active attacking-state index. BASE_DATA +0x20 is separately traced: constructor/SetBattle/DamageCalculate write zero; suspendSave preserves it in the full 100×0xB4 snapshot and suspendLoad restores it; no gameplay read from a BASE_DATA pointer +0x20 is proven, so it remains an opaque raw word. Other opaque BASE_DATA offsets still need separate reader/writer traces. Investigate whether additional runtime/resource context affects the bytes supplied to the common cursor table. ARMv6 and ARMv7 use the same signed-BE16 recurrence, and all three supplied scenario-map first sections share the same first three cursor values. Keep the bounds-checked rejection; do not infer a runtime crash or patch the parser without new evidence. The separate `stage.dat` prefix is now validated by `tools/inspect_stage_data.py`; its 240-byte tail is preserved as opaque data, and the distinct missing `new_stage.dat` path is documented separately in `STAGE_DATA_NOTES.md`.

## Session handoff checklist

At the beginning of a resumed session:

1. Read this file, SOURCE_MATERIALS.md, PORTABILITY_AUDIT.md, YAS_FORMAT_NOTES.md, DAT_FORMAT_NOTES.md, MAP_RECORD_NOTES.md, MAP_EVENT_NOTES.md, and ROADMAP.md.
2. Check the current repository branch, latest commit, open issues/PRs, and CI status.
3. State overall port status and each stage status.
4. Continue only from the next bounded checkpoint; do not repeat completed inventory work unless new evidence contradicts it.
