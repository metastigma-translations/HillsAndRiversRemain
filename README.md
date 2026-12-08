# Hills and Rivers Remain — portable runtime reconstruction

> **Required at every session start:** read [START HERE — source archive and session handoff](START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md). The original archive is already in the user's Library; do not ask for another upload.

This repository is for reconstructing a portable version of **Hills and Rivers Remain** for **Windows, Android, and Linux**, using the original iOS application as a behavioral reference.

This is not a source-level recompilation. The supplied archive contains a universal ARMv6/ARMv7 Mach-O executable and game data, not the original source tree or Xcode project. The work combines binary analysis, reproducible resource tools, and a new platform-neutral game runtime.

## Verified starting point

- The original executable is a universal Mach-O with ARMv6 and ARMv7 slices.
- Info.plist identifies app version 2.0.0, SDK iphoneos4.3, and minimum iOS 3.0.
- The executable retains an unusually useful symbol table: C++ method names, function addresses, and original source/header path records.
- The ARMv7 symbol metadata exposes 151 original source-file paths and 133 header-file paths. These are metadata only; the source files themselves are not present.
- The game uses a custom C++ layer (Scene::, ipl::) under an Objective-C/UIKit/OpenGL ES application shell.
- The supplied trimmed archive contains English game resources, PNG assets, .yas resources, .dat data files, and binary-plist .strings dictionaries.

The audio files, PVR texture files, and full non-English game-localization payloads were intentionally excluded from this initial research archive. Their absence is not an accidental archive omission. The executable still contains code paths and symbol names for audio and PVR loading, which can be investigated independently of those payloads.

Tools and format notes:
- [Decoded gameplay strings reference](docs/GAMEPLAY_STRINGS_REFERENCE.md) — original control, rules, item, Field HQ, and special-base descriptions.
- [YAS inspector](tools/inspect_yas.py) and [YAS format notes](docs/YAS_FORMAT_NOTES.md)
- [Indexed DAT inspector](tools/inspect_map_pack.py), [native map-record inspector](tools/inspect_map_record.py), [DAT format notes](docs/DAT_FORMAT_NOTES.md), and [first-record and BASE_DATA findings](docs/MAP_RECORD_NOTES.md), [map-event and nested-record analysis](docs/MAP_EVENT_NOTES.md), [event cursor tracer](tools/inspect_map_event_directory.py), and [nested event parser](tools/inspect_map_events.py)
- [ShakeFunc waveform reference model](tools/shake_waveform_model.py) and the ARM trace in [map-event notes](docs/MAP_EVENT_NOTES.md)
- [SaveData::NewStage preference format and Free Map notification lifecycle](docs/NEW_STAGE_DATA_NOTES.md)
- [Free Map campaign unlock progression and IAP purchase state](docs/FREE_MAP_UNLOCK_NOTES.md)
- [C++ Free Map progression policy](core/progression/free_map_unlocks.hpp) and [native tests](tests/cpp/test_free_map_unlocks.cpp)
- [Portable Free Map progression save codec](core/progression/free_map_save_codec.hpp) and [codec tests](tests/cpp/test_free_map_save_codec.cpp)
- [C++ indexed-DAT reader and actual-ID Free Map section resolver](core/resources/indexed_dat.hpp) with [native tests](tests/cpp/test_indexed_dat.cpp)
- [Native battle arithmetic reference](core/battle/battle_math.hpp), [16 deterministic tests](tests/cpp/test_battle_math.cpp), and [fixture/evidence notes](docs/BATTLE_TEST_FIXTURES.md)
- [Owning FreeMapResource file loader](core/resources/free_map_resource.hpp) with [file-I/O and lifetime tests](tests/cpp/test_free_map_resource.cpp)
- [Native-confirmed Free Map section parser](core/resources/free_map_section.hpp) with [section tests](tests/cpp/test_free_map_section.cpp)
- Scenario-30 `mapFill` override pairs and numeric source/destination rectangles are documented in [map-event notes](docs/MAP_EVENT_NOTES.md).

See:
- [Project status](docs/PROJECT_STATUS.md)
- [Source materials and hashes](docs/SOURCE_MATERIALS.md)
- [Portability audit](docs/PORTABILITY_AUDIT.md)
- [Reconstruction roadmap](docs/ROADMAP.md)

## Technical direction

1. Preserve and identify the original binary and supplied data.
2. Recover the custom resource formats and the game's data model.
3. Reconstruct deterministic game rules and state transitions from the retained native symbols and ARM code.
4. Build a platform-neutral C++ game core.
5. Put rendering, input, storage, lifecycle, audio, and platform services behind adapters.
6. Bring up desktop targets first, then reuse the same core on Android.

The renderer and platform stack will be selected after the original rendering requirements and resource formats are better understood. No engine choice is assumed yet.

## Development rules

1. Keep original application binaries and proprietary media out of Git. Record hashes and evidence instead.
2. Preserve unknown fields and resource bytes; never normalize or discard unexplained data.
3. Distinguish confirmed behavior from hypotheses.
4. Add a small reproducible test for each recovered file-format rule or game-state transition.
5. Keep the simulation independent from rendering and platform APIs.
6. At the start of each resumed session, read docs/PROJECT_STATUS.md, docs/SOURCE_MATERIALS.md, and docs/ROADMAP.md. Report the overall port status, stage breakdown, blockers, and repository/CI state before implementation work.
7. Do not ask for the original archive again while the existing Library copy remains available; verify its recorded SHA-256 before relying on prior offsets or findings.

## Current state

The initial binary/archive inventory, YAS container recovery, and outer DAT index-table recovery are complete. Read-only inspectors and tests are in place for YAS, the four indexed DAT containers, and native-confirmed fields in the first map record. The first record's conditional slot-selection scan and 100-entry BASE_DATA input layout are documented, including the transient attacking-state lifecycle at BASE_DATA +0x1C. The five MapData::readPackData resource call sites map to `map.dat`, `freemap.dat`, and a separate no-extension `MapInfo` resource; the latter is absent from the trimmed archive, and `English.lproj/MapInfo.strings` is a different 40-entry binary plist. The runtime caller initializes MapData's selector to 0 and passes `Game +0xA7E0` as a zero-based `map.dat` section index; a fresh story selects index 0. ARMv6 and ARMv7 use the same signed-BE16 cursor recurrence; the entire 2,586-byte region 0x59B–0xFB5 is byte-identical in the first sections of all three supplied scenario-map variants, where the fourth cursor becomes negative. Native gameplay consumers now prove base-type and owner-state fields, neutral-base counting, the neutral soldier slot, hit-test geometry, numeric neighbor slots, passability rules, and three ItemDrop reward-code/threshold pairs. The first map record's 15×15 tail extents and raw mode-prefix/count fields are also identified. The separate `stage.dat` resource is now decoded through its native `StoryStageData::load()` path: ten 18-byte signed records are expanded into ten 72-byte runtime rows; its remaining 240 bytes are retained as opaque tail data (see `docs/STAGE_DATA_NOTES.md`). `SaveData::NewStage` is also decoded: 40 Free Map “new” markers are persisted as a 168-byte `NSData` value in `NSUserDefaults` under the key `new_stage.dat`; this is not a missing bundle resource (see `docs/NEW_STAGE_DATA_NOTES.md`). A bounds-checked tracer parses the raw mode byte's length-prefixed entries (grouped according to its low two bits), then mirrors the native 32×8 signed BE16 cursor reads. Only selected later sections complete all 256 reads; their event-count bytes are zero, while most other sections leave bounds. An ARMv7 call-site audit found no second reader for the skipped 15×15 spans or opaque DAT tails. EventDataInit's numeric dispatch, IsEventAppear, and ConditionCheck's six numeric condition categories/operator codes are documented, including the operand layouts for types 2–5. The 30-byte event descriptor and nested marker/length/payload wire layout is documented from native instructions, and a bounds-checked parser has synthetic tests; corrected supplied sections have zero event counts, and their opaque tails are preserved verbatim rather than misidentified as event records. The leading marker byte is mapped to Script::ScriptFunc command opcodes 0..42. Opcode 7 (itemScript) is traced to its three input bytes and five-slot STATE_DATA inventory updates; opcode 8 (entryScript) sets the entry-state bitfield; opcode 9 (setBaseTypeScript) changes a BASE_DATA type and performs additional reference cleanup when the new type is -1; opcode 10 (setBaseSoldierScript) changes owner-specific soldier data or delegates to AddSoldier; opcode 11 (setBaseUserScript) transfers soldiers to a new owner before updating ownership and clearing other owner slots; opcode 12 (baseChainScript) changes paired base links/passability and updates or removes matching active armies; opcode 13 toggles BASE_DATA bit 0x02 to exclude that base from the computer player's inroad selection, and opcode 14 selects the WarInfo win-requirements text; opcode 18 dispatches cannon, lava, YAS-animation, and generic effects by numeric selector and supports map/base positioning. Opcodes 20–23 have their visual/update paths documented; shake offsets feed the map-view displacement fields, and opcode 24 (mapScrollScript) moves the map toward a selected base/grid target in fixed update steps; opcode 25 (mapFillScript) manipulates scenario-specific visual override rectangles; opcode 27 (mapWriteScript) updates pair-keyed map textures or inserts scenario-specific visual override records; opcodes 30–31 select BGM tracks through Manager::playBgm, opcode 32 maps command selectors to sound-effect IDs, and opcode 33 stops the current BGM stream; opcode 35 (skipGotoScript) configures a deferred skip target; opcode 36 (yesNoScript) stores two BE16 branch targets selected later through Game state; opcode 37 (ifScript) conditionally branches through ConditionCheck; opcode 38 (gotoScript) performs an absolute command-index jump; opcode 39 (randomGotoScript) selects one from multiple BE16 targets; opcode 40 (gameEndScript) stores the end-result selector and clears the script stack; opcode 41 uses the shared cursor-advance path; opcode 42 ends the current script function and may restore a saved parent script; opcode 30's traced handler itself does not perform a fade; opcode 28 (waitScript) has a confirmed one-byte operand and update-pass countdown. Opcode 0 (messageScript) forwards four arguments into the dialogue event structure, and opcode 3 (expressionScript) has its variable sources and action branches mapped; some event-army fields remain open. The initial Free Map progression/resource components retain their 41 native tests. A consolidated C++17 battle arithmetic reference at `core/battle/battle_math.hpp` has 16 deterministic tests for N, caps, item modifiers, integer chances, MT mapping and engine draw order, stateful coalition soldier/dispatch allocation, the minimum-one fallback, the neutral slot, and real owned-base coefficient aggregation. `GetUpParam` uses separately extracted ARMv6 and ARMv7 tables selected through an explicit `NativeBattleSlice`; the helper scans the 100 base records and applies `baseTypeIndex * 3 + selector`. The tables genuinely differ between the two executable slices. `GetUnionParam` now reproduces the native partner scan (indices 0..3), entered-state mask at Game +0xA7EC, ruined-state flags at +0xA810, positive soldier count at the selected base, `IsUnion` team-index comparison, and equal-weight signed-integer average. These gates and averaging formula match in both executable slices. Invalid matching type indices outside the extracted eight-row table are rejected safely; the original script opcode 9 can write unchecked signed-byte type values, so this is a deliberate portable safety boundary. Casualty-loss partner-selection inputs, original time-based/cross-system RNG replay, and full DamageCalculate/Game integration remain open; these kernels are not a full Game/DamageCalculate port. The FreeMapResource loader was compiled and run against the original freemap.dat. No integrated portable game runtime, simulation loop, general save manager, full ResourceManager, or desktop/Android build exists yet.
