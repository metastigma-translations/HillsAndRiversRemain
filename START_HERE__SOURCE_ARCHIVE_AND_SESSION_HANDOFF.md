# START HERE — source archive and session handoff

**This is the mandatory first-read file for every resumed ChatGPT session on this project.**
Read it before asking the user for files, searching for binaries, or repeating reverse-engineering work.

## Original source archive — already supplied

The original analysis archive is stored in the user's persistent ChatGPT Library:

- **Filename:** `Hills and Rivers Remain.zip`
- **Library file ID:** `libfile_dfad21fe09d08191a4a8ccb3593f5e0c`
- **Size:** 4,672,642 bytes
- **SHA-256:** `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`

**Do not ask the user to upload this archive again. Do not start a broad search for it.**
At the start of a new session, retrieve this exact Library entry by its filename / Library file ID and materialize it into that session's working container. A path such as `/mnt/data/files/Hills and Rivers Remain_2.zip` is temporary and must not be assumed to survive between sessions.

The archive is a deliberately reduced analysis set, not a complete IPA backup.

## Main executable

Inside the archive:

`Payload/国破れて山河.app/国破れて山河`

- Size: 4,047,536 bytes
- SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`
- Universal Mach-O: ARMv6 + ARMv7
- Bundle directory: `Payload/国破れて山河.app/`

The same bundle contains `map.dat`, `freemap.dat`, `trial_map.dat`, `tgs2009_map.dat`, `stage.dat`, YAS resources, PNG assets, and English STRINGS. Audio, PVR textures, and full non-English localization payloads were intentionally omitted. The standalone no-extension `MapInfo` resource is absent; `English.lproj/MapInfo.strings` is a different binary plist and is not a substitute.

## Canonical repository

`https://github.com/metastigma-translations/HillsAndRiversRemain`

This repository is the durable project record. Before making changes:

1. Read this file.
2. Check the current `main` head, working-tree-equivalent Git state, open issues/PRs, and CI.
3. Read `docs/PROJECT_STATUS.md`, `docs/SOURCE_MATERIALS.md`, `docs/ROADMAP.md`, then only the relevant technical notes.
4. Continue from the next explicitly open bounded task. Do not redo completed work just to produce activity.

Latest main commit observed when this handoff was written: `8fd5f56ee5041e27d6e6499cb7a380425d0999da`. Always verify the live head rather than assuming this SHA is still current.

## Technical and workflow rules

- Python is for read-only inspection tools and tests, **not** the game runtime.
- The intended game is a new native portable C++ core. At the handoff commit, no game runtime or desktop/Android executable had been implemented.
- Work in small, bounded, reproducible steps. Report concrete results, not progress narration.
- Separate proven binary facts from hypotheses. Never change parsers based on an unverified interpretation.
- Extensive work is already documented in the repository: YAS parsing; indexed DAT containers; first map-record / BASE_DATA analysis; event dispatch and opcodes 0–42; ARMv6/ARMv7 comparisons; selector/resource call paths; and the first 180 bytes of stage.dat via StoryStageData::load(). See STAGE_DATA_NOTES.md; its 240-byte tail remains opaque. SaveData::NewStage and the 40-entry visual-order-to-map-ID permutation are decoded in NEW_STAGE_DATA_NOTES.md; do not redo this mapping. The campaign catalog-release ladder, IAP purchase markers, actual selection gate, and requested free pairwise replacement are documented in `docs/FREE_MAP_UNLOCK_NOTES.md`; do not redo those traces. The same note now records the verified result call order (`reserveMedal()` before `reserveAddFreeMap()`), the current-map-membership semantics of each step predicate, and the legacy-save migration rule for all-at-once Stage bits 22–39. The C++ Free Map policy/logical save-state layer and selection resolver are now `core/progression/free_map_unlocks.hpp`, with 17 tests in `tests/cpp/test_free_map_unlocks.cpp`; do not recreate it. The resolver accepts page/slot and can return only locked/open-details/invalid, with no BuyMap route. It exposes startup reconciliation and one-time first-clear notification handling. The dedicated progression chunk serializer is `core/progression/free_map_save_codec.hpp`, with seven tests in `tests/cpp/test_free_map_save_codec.cpp`; both are still standalone and not yet integrated into a general save manager or game runtime. Critical distinction: the old `releasePurchaseMap()` sets Stage/NewStage for all 18 former-IAP entries, but `Free::initMapState()` and `Free::mapSelectFadeIn()` still force unpaid entries through BuyMap. The same note confirms all 18 map payloads are already in the 40-section `freemap.dat` bundled locally; no map-content DLC download is involved. Do not repeat completed analysis unless new evidence contradicts it.
- The Free Map actual-ID resource path is now proven in ARMv7: getStageNo(page,slot) supplies an actual ID, which is passed through StageConfig / TeamConfig::FreeModeData into Game +0xA7E0, then copied to MapData +0x04 and used unchanged as the freemap.dat section index. The C++17 non-owning indexed reader and 40-section actual-ID helper are core/resources/indexed_dat.hpp; six native test groups are in tests/cpp/test_indexed_dat.cpp, and CI includes them. Do not trace this path or recreate the reader again.
- The owner-backed Free Map file loader is now `core/resources/free_map_resource.hpp`. `FreeMapResource` reads and owns the whole file, validates a 40-section indexed DAT, serves sections by actual map ID, rejects I/O/format/section-count errors, and safely rebinds its index view on move. Six file/lifetime test groups are in `tests/cpp/test_free_map_resource.cpp`; all native and Python CI jobs are green. It has also been compiled and run against the original archive's `freemap.dat` (329,995 bytes, 40 sections). Do not recreate this loader. It is not yet a general ResourceManager.
- The first C++ Free Map section-data projection is now core/resources/free_map_section.hpp. parseFreeMapSection(ByteView) decodes the native 31-byte prefix projections, 100 × 14-byte BASE_DATA seed records, two opaque spans skipped by the native loader, and the following raw mode byte. It preserves empty-target neighbor references; it does not decode terrain or the unresolved event/cursor tail. Five native test groups are in tests/cpp/test_free_map_section.cpp. The parser was run against all 40 original freemap.dat sections: 1,478 occupied seed records, 3,560 links, 64 links to empty targets, no out-of-range links. CI run 404 passed. Do not recreate this fixed record parser or claim the skipped spans are terrain.
- The first STATE_DATA field has now been traced: freemap section signed bytes 25–28 are copied to the four Game STATE_DATA[0..3] +0x04 head-base indices. GameStart() resets the four Game records; LoadMapData() mirrors them into temporary MapData, writes the four head-base seeds, rebuilds the eight per-base-type counters, and copies 688 bytes back. GameSceneInit() seeds Game +0xA624 from state 0; updateItemCursor() consumes this as a BASE_DATA index. selectPlayerHeadBase() and longTap() update the same state field. The StateDataSeed::initialHeadBaseIndex projection is in core/resources/free_map_section.hpp. Across the 40 original Free Map sections, 51 of 160 values are set and all point to occupied BASE_DATA entries. Details are in docs/MAP_RECORD_NOTES.md. STATE_DATA +0x24 is now traced as the AI item-use cooldown/cadence counter: initState(int) seeds it to 120 * (4 - Game+0xA7F0); updateComputer() invokes ComputerUseItem(), which decrements each state's counter once per update and clamps at zero; after AI item selection it reseeds the chosen state to 4 * (4 - Game+0xA7F0). GetItemIndex() suppresses automatic inventory scanning while +0x24 > 0 (after checking the explicit +0x18 slot override). Do not reinterpret it as turns or seconds. Details and ARMv7 addresses are in docs/MAP_RECORD_NOTES.md section STATE_DATA +0x24. Do not redo this trace. Deeper consumer details for the +0x84 per-category item-use counters remain open.
- STATE_DATA +0x10 is now identified as the Field HQ target-base index using the original ExplainItem.strings and Item.strings descriptions. UseItem() category 8 writes the selected target from Game +0xA888; its duration is held in STATE_DATA +0x5C[8]. Item IDs 8/18/28 are Field HQ / Field HQA / Field HQS and produce native durations of 3/4/5 turns. turnEnd() applies the normal HQ troop increase to both the primary head base +0x04 and the Field HQ target, then clears the target when the timer expires. SetBaseUser() clears it if ownership is lost; SetNewHead() clears it if promoted into the primary head. Story save create/load explicitly preserves +0x10. The full string cross-reference is docs/GAMEPLAY_STRINGS_REFERENCE.md. Other item-duration slots remain unresolved.
- The ten-element STATE_DATA +0x3C..+0x63 item-effect array is now cross-referenced to the original .strings and ARMv7: indices 0 Speed-up, 1 Battle, 2 Offense, 3 Defense, 4 Hold are generic effect counters; 7 Bomb and 8 Field HQ are turn counters handled by turnEnd(). Shield's timer is per-base at BASE_DATA +0x30; Teleporter and Draft are immediate and have no active STATE_DATA timer writes; indices 5/6/9 have no confirmed state-array timer semantics. UseItem() increments the separate category-use counter array at STATE_DATA +0x84. TurnEndFunc() skips slots 7/8; their counters decrement on the active faction's turn. The exact raw-counter-to-displayed-seconds scale is still unknown. Full table/function addresses: docs/MAP_RECORD_NOTES.md section STATE_DATA +0x3C and docs/GAMEPLAY_STRINGS_REFERENCE.md. Do not redo this cross-reference.
- Bomb's per-faction state fields and rate display are traced: STATE_DATA +0x08 is the selected target BASE_DATA index; +0x0C is itemID / 10 (0=Bomb, 1=BombA, 2=BombS). UseItem() sets these and timer +0x3C[7]=3. turnEnd() decrements on that faction's turn; at expiry the timer becomes -1 and BombAnimation starts. updateBombItem() resolves the troop/army values and clears +0x08 to -1 and timer slot 7 to 0. The [rate] UI macro is replaced by 1/2, 1/4, 1 for English item IDs 7/17/27. The native removal amounts for nonnegative n are floor(n/2), floor(3n/4), and n; one shared amount is applied through the ordered five-slot/army update with an owner-slot n-1 clamp, so do not model it as independent proportional scaling of every slot. ARMv6 and ARMv7 arithmetic match. The StorySlot copy path does not include +0x08/+0x0C; do not generalize that to all save paths. Full offsets and macro/troop resolution are in docs/MAP_RECORD_NOTES.md sections STATE_DATA +0x08 / +0x0C and ExplainItem [rate]. Do not redo this trace.
- The constructor-known STATE_DATA words +0x14/+0x18/+0x1C/+0x20 are now traced: +0x14 general/character ID (StoryStageData::getGeneral; Game::getGeneral returns it); +0x18 AI-selected inventory slot override (GetItemIndex honors it; ComputerUseItem clears it after processing); +0x1C AI selected item-target BASE_DATA index (for Teleporter, the owned source); +0x20 AI Teleporter destination BASE_DATA index checked by IsTeleport. +0x18 is a slot index, not an item ID. +0x1C is a general item target and is not only a Teleporter source. Keep these separate from BASE_DATA +0x20. Details and ARMv7 addresses are in docs/MAP_RECORD_NOTES.md section STATE_DATA +0x14 / +0x18 / +0x1C / +0x20. Do not redo this trace.
- STATE_DATA +0x00 is now traced as `teamIndex`: the constructor initializes it to 0; `Game::initState(int)` assigns the state-array index in mode branches 0, 2, and 3; and `MapData::SetRegulation()` can override all four values from unsigned section bytes 7–10 when prefix control bit 0x04 is set. `Game::IsUnion()` compares team values for distinct, non--1 state slots; WarInfo uses those comparisons for union counts and shared colors, and script expression selector 3 returns the team value. ARMv6/ARMv7 agree. This is distinct from BASE_DATA +0x04 owner_state_index. Details and addresses are in `docs/MAP_RECORD_NOTES.md` section STATE_DATA +0x00. Do not redo this trace.
- The cursor walk after the first DAT record remains unresolved: documented reads leave section bounds. Preserve the bounds-checked rejection; do not claim a crash or alter the parser without new evidence.
- The missing standalone `MapInfo` and omitted media are archive limitations, not reasons to ask the user to re-upload the same archive. `new_stage.dat` is an `NSUserDefaults` key, not a missing bundle file; see `docs/NEW_STAGE_DATA_NOTES.md`.

**Standing instruction: use this handoff and the existing archive. Do not ask the user where the binary or project files are again.**
