# Reconstruction roadmap

> # **!!! ABSOLUTE PRIORITY — A WORKING, RUNNABLE GAME FOR HANDS-ON TESTING AND BUG FIXES !!!**
>
> **PRIORITY #1: IMPLEMENT AND RUN THE GAME.** The immediate deliverable is a playable application that launches, accepts gameplay input, updates real game state, renders the result, and can be repeatedly tested and corrected.
>
> **RESEARCH IS SUPPORT WORK — NEVER THE GOAL.** Reverse engineering and further research are allowed only to unblock a specific implementation task that lacks confirmed data. Reuse existing confirmed evidence first, inspect only the missing behavior, then return directly to implementation.
>
> **DOCUMENTATION, CI, BUILD AUDITS, AND RESEARCH PERCENTAGES MUST NOT REPLACE GAMEPLAY PROGRESS.** A passing test suite, a map-viewer shell, or a higher research percentage is NOT a playable-game milestone.
>
> **THIS RULE OVERRIDES ANY OLDER RESEARCH-FIRST WORDING. Every task must be judged by whether it moves us toward a working game that can be play-tested and fixed.**
>

> # **!!! PLATFORM PRIORITY — WINDOWS FIRST, ANDROID SECOND, LINUX THIRD !!!**
>
> **1. WINDOWS — PRIMARY TARGET AND FIRST PLAYABLE RELEASE.**
> **Windows x86 (32-bit) is the mandatory baseline; Windows x64 (64-bit) is also a required build target.**
> **2. ANDROID — SECOND TARGET. IT MUST NOT BE DROPPED OR SKIPPED.**
> **ANDROID BASELINE: Android 5.0 / API 21 minimum; `armeabi-v7a` (ARMv7 32-bit) + `arm64-v8a` (ARM64) both required; current SDL3 toolchain: SDK 36+ / NDK r28c+. ARMv6 Android devices are not supported.**
> **3. LINUX — THIRD TARGET. START AFTER ANDROID.**
>
> **macOS IS NOT A PROJECT TARGET. DO NOT ADD macOS PORT OR CI WORK.**


## Guiding principle

Rebuild the game as a portable implementation whose observable behavior is checked against the original iOS executable. Do not attempt to run or recompile the ARM Mach-O on desktop/Android, and do not start by recreating every menu and visual effect.

Keep the work incremental. Each stage must produce a testable artifact before the next stage expands scope.

Interpret gameplay using the project owner's [canonical gameplay overview](GAMEPLAY_OVERVIEW.md): a tower-defense-style strategy game with a JRPG story, where armies move between connected bases, fight at destinations, and capture bases. Do not invent generic genre mechanics; derive exact rules from the original executable and data.

## Stage 0 — Baseline and evidence

**Status: complete for the supplied archive.**

- Inventory the archive and record hashes.
- Identify Mach-O slices, SDK/deployment target and linked frameworks.
- Extract Objective-C metadata and native symbol/source-path records.
- Record intentionally excluded material.

Deliverables: README, PROJECT_STATUS, SOURCE_MATERIALS, PORTABILITY_AUDIT.

## Stage 1 — Binary map and function catalogue

**Status: paired ARMv6/ARMv7 source-attributed function inventory and static direct-call graph are generated and validated; indirect control flow and detailed per-function analysis remain partial.**

1. [x] Preserve symbol tables for ARMv6 and ARMv7.
2. [x] Produce a machine-readable function catalogue with original/demangled names, architecture, virtual address, size and original source path (`docs/FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz`; extraction provenance in `docs/FUNCTION_CATALOG_NOTES.md`).
3. [~] Generate the paired static direct-call graph, resolving N_FUN entries and `__symbol_stub4`; keep BLX-register destinations, tail transfers and Objective-C dispatch semantics separate. Results and limits: `docs/FUNCTION_CALLGRAPH_NOTES.md`.
4. [~] Analyze one bounded function at a time, beginning with resource loading and map-data parsing; the direct-call graph now supplies caller/callee navigation.
5. [~] Keep ARMv6/ARMv7 comparisons to detect architecture-specific differences; symbol inventory and direct-edge multiplicities match, but exhaustive runtime/instruction semantics remain selective.

Exit condition: a reproducible symbol database and a prioritized list of verified gameplay/resource routines.

## Stage 2 — Resource formats

**Status: YAS parser complete for recovered fields; indexed-DAT outer parser, portable C++ indexed-DAT view, owning FreeMapResource file loader, and native-confirmed Free Map section projection complete; first map-record, partial STATE_DATA initialization/head-base dataflow, and stage.dat native read paths partially decoded.**

Order:
1. [x] Recover YAS header and section boundaries from ARMv6/ARMv7 code.
2. [x] Recover texture-name slots, 32-byte texture records, frame records, destination/source rectangles, signed flips, and RGBA modulation.
3. [x] Recover and validate the outer big-endian section-end tables in map.dat, trial_map.dat, tgs2009_map.dat, and freemap.dat.
4. [ ] Decode the remaining unknown YAS fields only if native reads are found.
5. [~] Trace the first record of map.dat / trial_map.dat: ASCII marker, SetRegulation control bits, 33-row conditional scan, 100 × 14-byte BASE_DATA input mapping, base type, owner state, neutral soldier slot, 128×128 hit-test geometry, numeric neighbor slots, passability rules, and three ItemDrop code/threshold pairs are documented. The two skipped spans end at dataEnd; the signed control byte is at dataEnd (0x91F for 15×15) and the next payload starts at 0x920. Modes 0–2 and mode-3/control-3 are decoded and validated: 66 sections complete the prefix, all 256 chained BE16 reads, and event payload parsing. Twelve mode-3/control-7-or-11 sections enter a native non-advancing prefix loop (counter stalls at 3). The sequential Story path advances map.dat section indices 0–9 and passes LoadMapData(true); sections 6–9 (1-based) hit this loop, statically blocking progression at stage index 5 if the supplied archive is used unchanged. Fresh-story section 1 is mode 1 and has six events. This is static reachability, not a live runtime capture. A bounded ARMv7 MapData-method audit found no named consumer of the two 450-byte trailing spans; their meaning remains opaque, and the 10-column indexToMatrix mapping is separate. The 900-byte two-span region is now confirmed ignored/not retained by the native loader in ARMv6 and ARMv7; all 78 sections pass the structural span-bounds check; their corrected mode distribution is recorded in MAP_EVENT_NOTES.md.
6. [~] Recover remaining freemap.dat sections and stage.dat: the native `StoryStageData::load()` layout for the first 180 bytes (10 × 18 signed bytes) is decoded and tested; the 240-byte trailing area remains opaque. `SaveData::NewStage` is an `NSUserDefaults` value under key `new_stage.dat`, not a missing bundle resource. The stage.dat 240-byte suffix is confirmed ignored/not retained by StoryStageData::load() in both ARM slices; purpose remains unknown.
7. [~] Document localized string dictionaries and placeholder preservation: original binary .strings audit and both read-only parsers are implemented; native [sec]/[rate]/item [num], StageConfig [num], Result person names and [min]/[sec], RankList/MapDetail labels, BuyMap purchase text, Network macros and GameOver kPersons are documented. [itemname] and Settings are closed; Achievement and Lite PlayStage? have bounded audits; no static Lite key consumer was found. Network WinLoseCount/WaitBaseSelect/player-name/IsPlay paths are bounded (no static playername/IsPlay consumer; malformed shared table pointer documented). Game.strings keys35,57,81,82,99 have no fixed Game consumer or selector-0 EventData pair. [enemy] has no proven Game-table consumer. Save.strings key 4 source value `Items acquired: [num]` is confirmed; `Scene::Save::updateItemCount()` calls `Text::getSaveText(4)` in both slices, counts occupied entries in the selected StorySlot five-item array and feeds a texture at `Save+0x184`. Save key4's caller/helper/render path is now mapped: its helper requests the nonnumeric filename key and has architecture-specific fallback pointers; caller uses `%d`/`[num]` and texture Save+0x184 is drawn. Direct Text::getSaveText caller census is complete: seven callsites across both slices map to Save keys 0–4; all share the malformed filename-key helper/fallback mismatch. Save keys 0–4 direct callers and key 0–3 caller guards/message-window paths are now documented; the shared malformed Save helper remains an architecture-specific runtime anomaly. Next select one truly unmapped resource/token from the placeholder coverage inventory and trace it once.
8. [x] Recover the PVR v2 subset accepted by PVRLoader and add a bounded header/mip parser. [~] Production-asset/GPU validation and portable PVRTC decoding or compressed upload still require a real PVR fixture and backend.

Each parser must have:
- explicit endian and field-width definitions;
- bounds/overflow checks;
- unknown-field preservation;
- tests from multiple real files;
- byte-preserving or semantically validated round-trip tests.

The current read-only milestones are tools/inspect_yas.py, tools/inspect_map_pack.py, tools/inspect_map_record.py, tools/inspect_map_event_directory.py, tools/inspect_map_events.py, and tools/inspect_stage_data.py, with bounds/reference checks, opaque-tail preservation, and unit tests. Do not build bulk extractors or repackers yet.

## Stage 3 — Game rules and data model

**Status: initial STATE_DATA structure, headBaseIndex/Field HQ target, mixed per-item effect counters, Bomb resolution/rates, general identity, AI item/Teleporter selection, and team/union identity decoded; ARMY_DATA's 30-record movement lifecycle and the ordinary BattleFunc → SetBattle → DamageCalculate round are traced in ARMv6/ARMv7. Sally Base zero/nonzero pending-send branches and the normal +0xABB8 activation precondition are traced. The former unknown Game +0xA808 two-int result accumulator is decoded in both slices, including its casualty-credit/active-loss update, `calcSoldierPoint()` formula and result/sendTurnEnd consumers (see `docs/BATTLE_RESOLUTION_NOTES.md`, section 18). nineteen battle C++ tests cover N, caps, modifiers, integer chances, MT output mapping/draw order, stateful soldier/dispatch loss handling, architecture-specific GetUpParam table aggregation, and native GetUnionParam partner gates/averaging and casualty-loss partner selection. A separate six-test `NativeMt19937` suite now validates the original Boost two-bank object layout, canonical output sequence, 20,000 draws against `std::mt19937`, snapshot continuation across bank boundaries, invalid snapshot rejection and reseeding; full-state captured battle fixtures remain open.**

Recover and document:
- map grid, terrain, bases and sea routes;
- factions, troop counts, headquarters and ownership;
- movement/pathfinding and arrival timing;
- battle resolution and modifiers;
- turn/timer processing;
- items and status effects;
- computer-player decision logic;
- scripted/story events and stage progression;
- save/suspend data and win/loss conditions.

Use symbol names to find candidate routines, then confirm each rule in machine code. Build small deterministic fixtures for every recovered rule.

## Stage 0–3 research scoring crosswalk — updated 2026-12-14

The 26 control points are the literal Stage 0–3 roadmap entries: four Stage 0 evidence checks, five Stage 1 catalogue/analysis checks, eight Stage 2 resource checks, and nine Stage 3 gameplay/data domains. Each point is scored once: complete = 1, partial = 0.5, open = 0.

| Stage | Control points | Complete | Partial | Open | Weighted points | Stage score |
|---|---:|---:|---:|---:|---:|---:|
| Stage 0 — Baseline and evidence | 4 | 4 | 0 | 0 | 4.0 / 4 | 100% |
| Stage 1 — Binary map and function catalogue | 5 | 2 | 3 | 0 | 3.5 / 5 | 70% |
| Stage 2 — Resource formats | 8 | 3 | 4 | 1 | 5.0 / 8 | 62.5% |
| Stage 3 — Game rules and data model | 9 | 0 | 9 | 0 | 4.5 / 9 | 50% |
| **Total** | **26** | **9** | **16** | **1** | **17.0 / 26** | **65.4%** |

The per-point status as of this update is:

**Stage 0 — all complete (4/4):** archive inventory/hashes; Mach-O slices, SDK/deployment target and frameworks; Objective-C metadata and symbol/source-path extraction; explicit exclusions.

**Stage 1 — two complete, three partial, none open (3.5/5):**
- Complete: preserve the ARMv6/ARMv7 symbol tables; generate the complete paired STABS function catalogue with original/demangled names, architecture, virtual address, size and source path.
- Partial: subsystem grouping/call relationships (the direct ARM BL/BLX graph is mapped; all 65 BLX-register sites are classified; the full BX census records 33 non-LR tail transfers per slice across vtable, Boost.Function, Boost member-pointer and startup paths. Nine of the 23 object-vtable BX sites are receiver-resolved (`Scene::Free::restoreTransaction`, both Game dialog sites, both Game child-touch sites, both Menu child-touch sites and both Explain child-touch sites); the remaining 14 require receiver-specific audit. Both Game dialog BX methods have all selector branches 3–9 resolved, including selector 3 → `Scene::ItemGet` through `Game+0xE90 +0x0C = Game+0xE9C`. The Game dialog BLX begin/end selector-3 route is tied to ItemGet slots +0x14/+0x1C; Congraturation begin/end are now fully receiver/slot-resolved across selectors 0–4; remaining begin/end raw slot work is Game/Menu/Explain; other receiver-specific virtual-slot contents and Objective-C dispatch remain bounded follow-up work; exhaustive ARMv6/ARMv7 instruction/behavior comparison.

**Stage 2 — three complete, four partial, one open (5/8):**
- Complete: YAS header/section bounds; YAS texture/frame/rectangle/flip/color records; outer big-endian indexed-DAT section-end tables.
- Partial: first map/trial-map record and event framing; freemap.dat/stage.dat payloads; localized dictionaries and placeholder-consumer coverage; PVR production-asset/GPU validation beyond the bounded parser. The PVR parser/header subset exists, but production-fixture/backend validation does not.
- Open: remaining YAS fields, to be decoded only if paired native reads are found; do not invent meanings for unread bytes.

**Stage 3 — all nine domains partial (4.5/9):** map grid/terrain/bases/routes; factions/troops/headquarters/ownership; movement/pathfinding/arrival; battle resolution/modifiers; turn/timer processing; items/status effects; computer-player logic; scripted events/stage progression; save/suspend and win/loss. Each has substantial static evidence, but none is a complete, integrated, fully fixture-validated rules domain.

**Scope:** this is reverse-engineering coverage for Stage 0–3 only. It does not measure Stage 4 implementation, Stage 5 presentation, desktop/Android work, or playable readiness. Stage 4 does not currently have a defensible quantitative completion percentage; playable readiness remains 0%. The previous 61.5% snapshot preceded completion of the Stage 1 function-catalogue control point; the denominator remains 26 and the updated score is 17/26 = 65.4%. Future updates must change individual control-point states first and recalculate from this table.

## Stage 4 — Portable simulation core

**Status: provisional weighted implementation snapshot 50.0% (6.0/12 control points), scored below.** Tested portable modules cover Free Map progression/resource handling, battle math and casualty transactions, native MT state, Script/EventFlag operations, and substantial GameEngine projections. Importantly, both Sally settlement branches (nonzero pending transfer and zero-pending cleanup followed by ordinary capture) are already implemented as caller-driven portable transactions and have end-to-end tests through the capture sequence; do not list Sally transfer/capture mechanics themselves as unimplemented. TurnEndFunc, logical turnEnd and the ordered process-9 body are composed in `GameEngineRuntime`, but every audio, Script/EventCheck, BombAnimation, Bombard, PopupSetIn, network and presentation operation remains an explicit host callback. There is no concrete production `Scene::Game`/GamePlay host or registered process-9 handler in this repository, so live callback integration and a complete game loop are still incomplete. A general Save Manager and production presentation/renderer also remain unimplemented.

### Stage 4 implementation scoring crosswalk — 2026-12-16

This is an implementation-only snapshot requested by the project owner. It is separate from the Stage 0–3 research crosswalk above. Each implementation control point is scored complete = 1, partial = 0.5, open = 0; no project-wide average is calculated across unlike stages.

| # | Portable simulation-core workstream | Status |
|---:|---|---|
| 1 | Free Map unlock/progression policy and its strict save chunk | Complete |
| 2 | MapState topology and deterministic navigation primitives | Complete |
| 3 | BASE_DATA / STATE_DATA / ARMY_DATA owned runtime projections | Partial |
| 4 | Army movement, route progress and reservation lifecycle | Partial |
| 5 | Battle calculation, atomic casualties and capture/Sally settlement | Partial |
| 6 | Script, EventFlag and EventCtrl command subset | Partial |
| 7 | Logical turn, timers and ordered process-9 composition | Partial |
| 8 | GameEngine state/snapshot ownership, RNG and Manager scheduling | Partial |
| 9 | Native outer-save/suspend codec and currently mapped adapters | Partial |
| 10 | Two-phase suspend restore, OverrideMap replay and Apple preference backend | Partial |
| 11 | Portable computer-player decision/action runtime | Open |
| 12 | Production GamePlay host, complete executable game loop and general Save Manager | Open |
| | **Total** | **2 complete + 8 partial + 2 open = 6.0 / 12 = 50.0%** |

The 50% score does not mean half the game is playable. The complete points are bounded standalone modules; the partial points still lack at least one of complete native field coverage, host callback integration, real scene lifecycle, or full end-to-end gameplay validation. The Apple NSUserDefaults provider is implemented and automatically owned by GameApplication on Apple, but the production Manager scene factory/GameStart/map loader is absent, so the suspend path remains a portable/test-host integration rather than a live game resume.

**Suspend-save codec and partial runtime adapters:** `game_suspend_payload.hpp` validates the 4,204-word outer prefix and process-specific tails; the world-table adapter restores packed STATE_DATA, selected BASE_DATA fields and all ARMY_DATA rows while preserving unsaved map-initialized BASE_DATA bytes. The Script adapter restores all currently mapped queue, Fade/Flash/Tone, EventFlag group0, substitution, timer, map-view and pending-event ranges; EventText and Result have bounded projections; OverrideMap decode and selector-specific replay planning preserve both independent count-prefixed key streams.

**OverrideMap Stage 4 owners:** the first 40-byte vector at Game +0xA3E0 is owned by `OverrideMapRuntime` and opcode25/mapFill implements selectors20/35 erase, 29 predefined toggle and 39 clear. `OverrideMapRewriteRuntime` separately owns both mapReWrite vectors and preserves them independently in `GameEngineGlobalsSnapshot`. All six accepted selector9 pairs now have exact 40-byte projections to the second vector at Game +0xA3EC: (9,4), (0,2), (0,9), (1,7), (6,9) and (7,9). Each pair has its own CGRect and paired ARMv6/ARMv7 constructor/literal audit. Selectors5/7 produce exact PVR resource requests; actual texture loading remains an external host service. Exact-SHA CI #2632 passed native C++, Python and SDL3, including 8 mapFill runtime groups, 5 outer-suspend replay-plan groups, 13 mapReWrite projection groups, 6 mapReWrite runtime groups and 82 GameEngineRuntime groups.

The selector9 two-argument path is covered for all six accepted pairs, but this is not a full map renderer or outer-suspend executor. Selectors18/19/20/21/26/30/33/36/39, the four-argument selector23 path, real PVR texture ownership, automatic suspend replay and production Scene::Game presentation remain open.

Implement the full C++ core with no platform or renderer dependency. The initial standalone modules are `core/progression/free_map_unlocks.hpp` (free pairwise map-unlock policy, logical state, legacy migration, one-time notifications, and a selection resolver with no IAP route), `core/progression/free_map_save_codec.hpp` (strict 132-byte v1 progression chunk), `core/battle/battle_math.hpp` (native-derived arithmetic and stateful loss reference kernels, not a complete Game simulation), and `core/battle/native_mt19937.hpp` (the native Boost two-bank MT19937 state layout with raw snapshot/restore). Seventy-one native C++ test groups pass in CI: 41 progression/resource, 19 battle arithmetic, 6 MT19937 engine/snapshot, and 5 native EventFlag tests. The battle tests cover confirmed arithmetic, GetUpParam for both original slices, GetUnionParam partner gating and averaging, casualty-loss partner selection, explicitly seeded MT engine draw order, and stateful soldier/dispatch loss application, but do not implement a full combat loop. The indexed-DAT reader is a non-owning memory view; FreeMapResource owns the file bytes, validates the 40-section freemap.dat container, and returns section views by actual map ID. The section projection decodes the native 100 × 14-byte BASE_DATA input array and retains the two cursor-skipped spans as opaque data. It was validated against the original bundled freemap.dat. This is still a narrow single-resource loader, not a general ResourceManager; it is not wired to a game screen, simulation loop, or general save container/manager.

Initial API concepts:
- load a decoded stage/map model;
- initialize a game state;
- submit player commands;
- advance simulation by a defined time step;
- emit state/events for presentation;
- serialize and restore save state.

Use deterministic seeds and fixed-step tests. Keep simulation time separate from wall-clock time.

## Stage 5 — Resource and presentation runtime

**Status: initial FreeMapResource loader plus FreeMapScenario composition of the owning file buffer and native section parser are tested. Presentation and the general asset pipeline are not started.**

- Load PNG and decoded YAS assets.
- Recreate texture atlases/animation timing.
- Implement map, units, bases, effects and UI.
- Match original coordinate system, scaling, blending and draw order.
- Add PVR decoding only when the original data format is available or its exact format can be proven from code.

Choose a renderer after the audit: a small SDL-based shell with a suitable graphics backend is a candidate, not a decision yet.

## Stage 6 — Windows application (PRIMARY TARGET; Win32/x86 BASELINE + x64)

**Status: in progress.** The SDL3 viewer shell has an earlier verified Windows x64 CI build. The Windows CI is now configured to build both Win32/x86 (32-bit) and x64 (64-bit); Win32 compatibility remains pending the new matrix run.

Deliver the first playable application on Windows using the shared C++ game core and resource layer.

**Architecture requirement:** Win32/x86 (32-bit) is the mandatory baseline and must remain buildable; x64 (64-bit) is also a required Windows build. The game's original behavior does not impose a 64-bit requirement, so do not introduce pointer-width assumptions into game data, save formats or simulation state. Keep platform handles and pointers pointer-sized, and use fixed-width integers for serialized/native game fields.

Minimum first playable milestone:
- title/menu entry;
- one complete map;
- player input;
- army movement and battle;
- victory/defeat;
- save/load;
- a verified Win32/x86 build and actual playable run, with the x64 build also passing CI.

Keyboard/mouse support must coexist with touch-style controls so the same game core can be reused on Android.

## Stage 7 — Android application (SECOND TARGET; REQUIRED)

**Status: not started.**

**Required OS/ABI baseline:** Android 5.0/API 21 minimum; `armeabi-v7a` (ARMv7 32-bit) and `arm64-v8a` (64-bit ARM) both required. Current SDL3 build baseline is SDK 36+ / NDK r28c+. ARMv6 devices are explicitly outside this target. Google Play `targetSdk` is API 36 as of 2026-12-31; confirm the latest policy at release. See [Android platform target](ANDROID_PLATFORM_TARGET.md) for the full ABI/API rationale.

Android is the required second application target, immediately after the Windows playable milestone. Do not omit it, demote it, or let Linux work jump ahead of it.

Reuse the exact same GameCore and resource readers. Implement the Android build, Activity/window/input/storage/lifecycle adapter, touch controls and packaging. Validate gestures, suspend/resume and aspect-ratio behavior on multiple screen sizes.

## Stage 8 — Linux application (THIRD TARGET)

**Status: not started.**

Start Linux application work only after the Android target has been brought up. Reuse the same GameCore and resource readers; implement and package the Linux window/input/storage adapter. Linux headless/native CI does not count as completion of the Linux application target.

## Stage 9 — Optional systems and parity

**Status: not started.**

- Audio adapter and original audio assets.
- Online/multiplayer and ranking, if recoverable and still meaningful.
- Legacy purchase/unlock migration.
- Additional scenarios and full content.
- Performance, controller support, packaging and release automation.

## Historical Stage 5–8 presentation and port scoring snapshot — 2026-12-16

This table preserves the old 2026-12-16 scoring labels and is not the current platform sequence. The owner-set implementation order is now **Windows (Win32/x86 + x64) → Android → Linux** (current roadmap Stages 6–8); the old desktop/Linux-first label below must not override that order. These stage snapshots use separate, explicit stage-local workstreams. Complete = 1, partial = 0.5, open = 0. They are not averaged with Stage 0–4 because the workstreams have different scope and readiness criteria.

| Stage | Control points | Complete | Partial | Open | Weighted points | Snapshot |
|---|---:|---:|---:|---:|---:|---:|
| Stage 5 — Resource and presentation runtime | 6 | 0 | 1 | 5 | 0.5 / 6 | **8.3%** |
| Stage 6 — Desktop ports | 8 | 0 | 1 | 7 | 0.5 / 8 | **6.25%** |
| Stage 7 — Android port | 4 | 0 | 0 | 4 | 0 / 4 | **0%** |
| Stage 8 — Optional systems and parity | 5 | 0 | 0 | 5 | 0 / 5 | **0%** |

**Stage 5 (0.5/6):** the initial owning FreeMapResource/FreeMapScenario file loader and section projection are tested (partial); runtime PNG/YAS image loading, PVR decode/upload, texture ownership/atlases/animation, world rendering, effects and UI presentation remain open.

**Stage 6 (0.5/8):** the SDL3 Linux application/window/event shell and GameApplication host bootstrap build and pass CI (partial); Windows build, actual title/menu entry, rendered playable map, gameplay command/input integration, complete movement/battle/turn loop, victory/defeat plus save/load, and desktop packaging/release remain open. No live desktop playthrough is claimed.

**Stage 7 (0/4):** no Android build, Activity/lifecycle adapter, touch integration or Android storage/resource adapter is implemented.

**Stage 8 (0/5):** audio, online/ranking, legacy purchase migration, expanded scenario/content parity, and final performance/controller/packaging work remain open.

The overall playable-port readiness remains **0%**: there is no production Game scene/renderer/gameplay host and no complete playable scenario. The percentages above are stage-local progress snapshots, not a single combined completion number.

## Immediate next checkpoint

The army movement lifecycle is documented in docs/ARMY_DATA_NOTES.md. The battle reference is docs/BATTLE_RESOLUTION_NOTES.md: DamageCalculate's shared N, coalition coefficients, integer MT-based casualty trials, BASE_DATA soldier/dispatch loss allocation, and ordinary capture sequence are traced in ARMv6/ARMv7. Sally handling has two outcomes after defender elimination: nonzero pending-send transfers the raw amount to soldier/dispatch slots and bypasses ordinary capture events; zero pending-send performs army/Game cleanup then proceeds through ordinary capture. The current army count contributes to the temporary N input but is not a direct casualty-allocation slot. The normal Sally activation route is now traced: singleTapEnd checks GetFreeArmy != -1 and initializes the row before setting +0xA698; IsSallyBase additionally checks the active selected base, owner/team and mode flag. ArmyInit does not clear +0xABB8, so stale values can remain after mode deactivation; suspendSave normalizes only the copied row and does not serialize the scalar +0xABB8. nineteen synthetic battle-rule tests now cover N, participant caps, rating modifiers, integer chances, explicitly seeded MT draw order, stateful soldier/dispatch loss allocation, the minimum-one fallback, neutral slot handling, slice-specific GetUpParam aggregation, and GetUnionParam's entered/ruin/soldier/team gates plus integer average. The test seed 5489 is a reproducibility fixture, not the original runtime seed. The RNG audit now maps six separate translation-unit-local Common::Rand objects and all 30 direct operator call sites across ARMv6/ARMv7; all 20 Scene::Game calls share one engine, while MapData, Script, TeamConfig, and StoryStageData use separate engines. The caller-level bounds and main branch gates for all 20 Game-local direct RNG sites are mapped. The internal updateGamePlay order is now confirmed: updateCharacter/BattleFunc (and DamageCalculate) → updateComputer (unless mode 5) → TurnEndFunc → SetGameEnd → BombardFunc. `docs/GAME_TURN_STATE_NOTES.md` now documents the +0xA744 decrement/zero-call/-7-to-400 rollover, Network client/server guard and per-difficulty ComputerMoveHead/ComputerAvoidBomb checkpoint. The follow-on logical turnEnd action order and timed special-base transitions are recorded separately in docs/GAME_TURN_END_ACTIONS_NOTES.md. Section 6 also verifies its HUD consumer: TimerEffect is embedded at Game +0xA6D4 and reads this+0x70 (= Game +0xA744) for the segmented progress graphic; DrawPlayInfo passes Game +0xA7F8 to drawTurn, GameStart initializes both fields from its bool argument, and turnEnd increments +0xA7F8. This confirms display use but does not convert the countdown into seconds. TurnEndFunc only calls turnEnd when Game +0xA744 expires; turnEndBombard can then make multiple GetBombardTarget calls across type-4 bases. GameStart and retry do not reseed the Game-local static MT; suspend/Story saves do not include its state, while resume's GameStart/LoadMapData may make conditional SetComputerBase draws. Next bounded Stage 3 task: complete the exact-offset Game +0xA698/+0xABB8 Sally-mode reader/writer/lifetime audit in both slices. Reuse the activation, ArmyInit, stale-value and suspend findings already recorded in `docs/BATTLE_RESOLUTION_NOTES.md` and `docs/BATTLE_RNG_STREAM_NOTES.md`; do not repeat them. Keep indirect/bulk aliases open unless the actual target range is proven. The UI cross-check in docs/GENERAL_DATA_TABLE_NOTES.md section 6 shows `GeneralParameter::active/escape/item` are separate lazy lookup maps passed to display rows; `System.strings` Attack/Defense/Item labels do not establish a connection to m_generalDat. The Game +0xA744 update-pass countdown, logical turn boundary, and HUD link are now resolved in docs/GAME_TURN_STATE_NOTES.md: fresh GameStart(false) begins at 0, TurnEndFunc decrements once per reached process-9 GamePlay pass, calls turnEnd on post-decrement zero, then clamps values <=-7 to 400. TimerEffect reads +0xA744 through its subobject +0x70 to calculate segmented progress, while DrawPlayInfo passes +0xA7F8 to drawTurn; turnEnd increments +0xA7F8. Neither value establishes a wall-clock duration. This yields 407 TurnEndFunc invocations to the first local turnEnd and 407 between later boundaries if none are skipped; it is not wall-clock time. ComputerMoveHead/ComputerAvoidBomb's exact difficulty gate is 1 + 10*(5 - Game+A7F0), values 51/41/31/21/11; the earlier factor 9 was incorrect. The static Game-local time-derived seed call and receiver are now confirmed in both ARM slices; the LLDB capture protocol and `0x1384`-byte two-bank snapshot layout are documented in `docs/BATTLE_RNG_STREAM_NOTES.md`. The reference engine matches 20,000 sequential `std::mt19937` outputs and restores snapshots across the 624/1248 bank boundaries. Still open: acquiring the actual time-derived seed and a live native battle-boundary memory dump, exact runtime call scheduling/replay, turn/event logic beyond the now-documented turnEnd action sequence, Sally invalidation and full native battle fixtures. The Bomb/Field HQ entered-state phase, unconditional Bombard → Fort → Gold Mine call order, selector-0 HQ reinforcement formula, Fort 5→1 after five logical turns and Gold Mine 6→7 after three are in docs/GAME_TURN_END_ACTIONS_NOTES.md; both ARM slices agree. The selector-4 writer audit is complete for all identified paths: sections 8–9 of docs/GAME_A82C_INITIALIZATION_NOTES.md list six direct stores and classify all relevant Game memcpy/fill destinations in both slices; none overlaps +0xA7E4. A wholly unidentified hand-written alias remains only a theoretical limit. Both static checks compare the nonzero address of the same Boost optional `is_initialized() const` function without calling it; their original source-level spelling/reason cannot be recovered from the linked binary. The exact-offset writer census is complete in both slices: six direct Game +0xA7E4 stores only—Story=0, Free=1, Tutorial=2, Epilogue=3, Network=5, and startResumeGame's argument after assert <=1. No direct selector-4 store exists. The suspend pre-read itself is already bounded: a newly allocated Game object's constructor omits +0xA82C, and suspendLoad reads it via GameStart/SetFreeItem before restoring entry29; the value is allocator-provided and statically indeterminate. initState still contains selector 4 → SetFreeItem, but no named launch/re-entry writer of 4 has been found (see docs/GAME_A82C_INITIALIZATION_NOTES.md). The dual selector-1 tables are now recovered in docs/GAME_A82C_INITIALIZATION_NOTES.md: StageConfig's `getDispInitItem` returns IDs 11/18/31 → 0/4/5 when the optional is engaged; TeamConfig's later `getInitItem` returns 0/3/0 and overwrites FreeModeData +0x08 when its optional is engaged (so map 18 changes 4 to 3). The extra non-null checks compare static symbol addresses and are true in both supplied binaries, not independent runtime gates. Exact ARMv6/ARMv7 call/store addresses are recorded there. The full 12×0x14-byte table is now dumped and cross-slice-compared, with all current AI formulas documented in docs/GENERAL_DATA_TABLE_NOTES.md. Game +0xA890's operational use is now resolved: GetBasePath writes a path metric and ComputerSendArmy selects the smallest eligible route metric with strict tie retention; the same word is reused by scene-transition/fade progress. See docs/GAME_A890_SHARED_FIELD_NOTES.md. The ComputerInroad accumulator is resolved in section 8 of docs/COMPUTER_AI_NOTES.md: active-attack-base garrison total → difficulty-scaled Random(100) threshold in the Battle/Offense/Defense item-selection candidate, divided by GetSoldier(state) and reduced by positive effect timers. ComputerAvoidBomb is now completely reconstructed in docs/COMPUTER_AVOID_BOMB_NOTES.md, including its entry Random(100) threshold, Bomb owner/target/countdown scan, active-owned-base candidate list, four-direction nearest eligible neighbor selection, and confirmed double dispatch-pool debit. ComputerSendArmy's ordinary candidate/source/direction path and exact divide-by-five RNG bound are in docs/COMPUTER_SEND_ARMY_NOTES.md. GetImportantBase's full directional ranking formulas, both static eight-row base-type tables, signed integer order and stable tie selection are in docs/GET_IMPORTANT_BASE_NOTES.md. ComputerRetreat is now recovered: its Random(200) per-owned-base gate, source under-attack/negative-GetBaseSolPow test, friendly/union destination ranking, leave-one-behind army allocation, and SetArmyMove handoff are documented in docs/COMPUTER_AI_NOTES.md and agree in ARMv6/ARMv7. The corrected resume lifecycle is now in docs/BATTLE_RNG_STREAM_NOTES.md: Manager constructs a new Game object for scene ID 4; the constructor leaves +0xA82C outside its fill ranges; GameStart/SetFreeItem reads the allocator-provided value before suspendLoad restores vector entry 29. Do not model this as prior-object state or saved state. Game +0xA7F0 is now identified as the Free Map level/difficulty index 0–4; the original Level.strings labels, LargePicker unlock ceiling, TeamConfig/FreeModeData propagation, All-S-Rank unlock to Hardest and AI/cooldown/achievement consumers are documented in docs/GAME_A7F0_AUDIT.md. Its suspend persistence is already symmetric in both slices (entry 29; suspendLoad computes Game + (0xA744 + 0xE8)). The selector-1 Free Map fresh-start path is now explicitly sourced: StageConfig `getDispInitItem` produces 0/4/5 for map IDs 11/18/31 when its optional is engaged (fallback 2 when empty); after `setStageConfig`, TeamConfig::gameStart's separate `getInitItem` overwrites FreeModeData +0x08 with 0/3/0 for those IDs when its optional is engaged, before `startFreeGame` copies the final value to Game +0xA82C. The apparent extra null tests compare static link-time addresses and are true in both supplied binaries. Selector 0 Story still uses StoryStageData and bypasses SetFreeItem in initState. The selector-4 switch branch remains in initState and calls SetFreeItem, but the complete direct-offset writer census finds only six Game+0xA7E4 stores in both slices (0/1/2/3/5 plus the resume argument constrained to 0/1). No direct selector-4 writer exists. Section 9 classifies the identified Game memcpy and template-fill destinations in both slices and none intersects +0xA7E4; only a hypothetical hand-written or unidentified indirect alias remains outside the audited paths. Do not invent a selector-4 mode name. See section 8 of docs/GAME_A82C_INITIALIZATION_NOTES.md. Item selection and application are now separate native-confirmed references: docs/ITEM_SELECTION_NOTES.md covers inventory mapping and IsItemUse; docs/ITEM_APPLICATION_NOTES.md covers ItemUsed's 31-update-pass display, conditional inventory consumption, UseItem category dispatch, IsTeleport destination gates, temporary +0xABBC ARMY_DATA context, Teleporter completion and AddSoldier/SetBattle arrival. The shared dialog/completion trace is in docs/ITEM_DIALOG_NOTES.md: +0xA880 is the ItemDrop free-slot/replacement result driving modes 3/4/5; +0x4788 is ItemEffect +0x70 and is set only when outbound Teleporter YAS animation 13 ends; process-15/16 TextWindow modes 8/9 are dismiss-only prompts, and only process 16 enters the IsTeleport destination picker. Only the exact localized system-text keys/wording remain unknown. Preserve the active-state Teleporter all-100-base dispatch-pool test versus the non-active selected-base soldier-count test. The child identities and per-phase routes are now resolved in docs/INPUT_DISPATCH_NOTES.md: IntroductionText, MapView, BaseSelectInfo, ItemSelect, ItemUsed, Menu, Result, GameOver, Ending and Congraturation. Process 6 uses dedicated head-base begin/move/end logic; process 16—not 15—uses dedicated item-base begin/move/end logic. UIKit point semantics are now resolved in docs/INPUT_DISPATCH_NOTES.md: Began and Moved forward current then previous EAGLView-local points; Moved builds one pair per active touch; Ended queries the previous point but passes current twice to Manager. Game::scroll consumes each pair as current/previous, while Game::pinch uses the current positions from two pairs. The native input note maps childTouchBegin/Move/End/Cancel in separate process switches with constructor-confirmed child classes; do not flatten them into one assumed process-to-widget table. The native logging inventory is now in docs/NATIVE_LOGGING_AUDIT.md: 102 direct NSLog sites in 64 functions and one ALUT fprintf site per architecture; the Game/Menu childTouch null-target logs are diagnostics and do not stop the following vtable dispatch. Game::touchCancel returns after transient cleanup for processes 9/15 and dispatches childTouchCancel only for other processes; neither path calls cancelArmy or rolls back the Sally provisional-send state. The same note records the adaptive FPS-derived double-tap threshold, deferred single/double-tap behavior, process-specific long-press path, and manual send/cancel flow. `touchBegin` initializes the hold counter on valid head-base/gauge presses, while every accepted `touchMove` resets it to -1 before gesture routing; longTap therefore requires a stationary press even though gauge drag can still call touchGauge. The +0xA82C suspend save/load path is symmetric, but Free Map resume has a distinct pre-restore read: Manager switches to scene ID 4, allocates a new 0xAC44-byte Game object, and its constructor's fills omit +0xA82C. suspendLoad calls GameStart/SetFreeItem before restoring vector entry 29, so that first value is allocator-provided and statically indeterminate. Do not model it as zero, the old Game value or the saved value; see section 6.1 of docs/GAME_A82C_INITIALIZATION_NOTES.md. ComputerRetreat's per-base Random(200) gate and evacuation selection are now documented in docs/COMPUTER_AI_NOTES.md. Continue with ComputerSendArmy and ComputerAvoidBomb candidate models, and the accumulated value passed into ComputerUseItem. The outer render → Manager → Scene::Game::update → GameScene chain and process 0–22 table are in docs/GAME_UPDATE_DISPATCH_NOTES.md; do not infer a fixed update frequency from drawView. ComputerInroad's full source/direction score, dynamic RNG bound, amount clamp and duplicate dispatch-pool debit are in docs/COMPUTER_AI_NOTES.md. See docs/BATTLE_RNG_STREAM_NOTES.md. Do not equate this with a full combat simulator. Do not equate movement progress with turns or seconds, and do not replace the native modulo path with a generic RNG. The fresh-story DAT cursor issue remains separately unresolved: preserve bounds-checked rejection and do not infer an original-game crash. A real nonzero event-list section and the actual standalone MapInfo resource are still needed for production-data validation; stage.dat's 240-byte tail also remains opaque.


## Latest checkpoint — 2026-12-09: native Game MT19937 model

**Completed statically and in portable tests:** Game-local static initialization is identified in both ARMv6/ARMv7 slices. The seed word is the result of that initializer's `time(0)` call; the receiver is verified as the Game-local `Common::Rand` object used by all 20 Game direct call sites. The Boost engine's native object is two 624-word banks plus its cursor (`0x1384` bytes). A byte-compatible layout and replay engine now exist in `core/battle/native_mt19937.hpp`.

**CI evidence:** the dedicated suite verifies the canonical seed-5489 sequence, 20,000 outputs against `std::mt19937`, snapshot restore around both bank transitions, rejection of invalid cursor values, battle-helper compatibility and reseeding. The full `Validate` workflow passes with 66 native test groups (41 progression/resource, 19 battle and 6 MT19937).

**Next bounded task:** obtain a live LLDB capture from the original application at the Game seed call and at a chosen battle boundary. Save the actual seed word and full `0x1384`-byte Game engine block, then compare the next raw outputs and wrapper results against the portable model. Do not treat seed 5489 as the original game's seed. Until that capture exists, exact native battle replay remains unverified.


## Turn-end event trigger — 2026-12-09

The `turnEnd()` event check is now decoded beyond the call-site arguments in both ARM slices. The native call is `EventCheck(4,1,0,0)`, before the increment of Game +0xA7F8. It searches for an appearing type-4 event with signed descriptor byte +18 = 1. Extra Event selector 1 reads a signed BE16 at descriptor +19..+20; the value must equal the pre-increment Game +0xA7F8 turn count, except sentinel `0x270F`, which passes unconditionally. If the event matches and no winner exists, the event index is reserved in the 16-slot Script queue for later EventCtrl processing. It is not executed inline by `turnEnd()`. The archive's supplied completed event-table examples have event count 0, so no concrete bundled match is claimed. Full evidence and ARM addresses are recorded in `docs/MAP_EVENT_NOTES.md` and `docs/GAME_TURN_END_ACTIONS_NOTES.md`.

The former `EventCheck(0,4,1,0)` description was an argument-order error and must not be reused.


## Event/script scheduling follow-up — 2026-12-09

- [x] Trace turn-end EventCheck reservation into EventCtrl and the active-script gate in both ARM slices.
- [x] Confirm that EventCtrl advances the current script before isRun gates the process switch; process 20 is the exception.
- [x] Confirm that a turn-end event reserved during process 9 cannot interrupt the current updateGamePlay() invocation, but can block later process-9 passes and therefore pause the +0xA744 countdown while active.
- [ ] Obtain a nonzero event-table example or runtime capture to validate a concrete event descriptor and observe its actual script duration/branch behavior.

## Script command stepping follow-up — 2026-12-09

- [x] Trace ScriptFunc command dispatch and synchronous versus deferred handler returns in ARMv6/ARMv7.
- [x] Confirm wait opcode setup and update-countdown semantics (state 28, counter = 2 × first argument byte).
- [x] Confirm per-event command-limit completion and queue promotion through ScriptFuncEnd.
- [ ] Obtain a real nonzero event record or runtime trace before claiming concrete scenario command sequences or event durations.


Base ownership bookkeeping is now reverse-engineered in `docs/GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`; implementation should preserve its type-specific cleanup and Stable speed recalculation rather than treating capture as a single owner-field write.


The SetBaseUser caller inventory is now explicit in `docs/GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`: player head-base selection, three branches of `singleTapEndSelectHeadBase`, AI neutral type-0 capture, and scenario opcode 11 all invoke the same common ownership transition, but each caller performs its own garrison/transient/event work before or after it. Preserve this two-layer behavior in the port.


## Trailing map section parser

`docs/MAP_RECORD_NOTES.md` now documents the two bytes immediately after the 100 BASE_DATA input records: unsigned bytes at section offsets `0x597` and `0x598` are multiplied; the product determines two consecutive spans of `2*product` bytes each, starting at `0x59B`; the control byte is at `0x59C + 4*product`; signed byte `0x599` is stored at `MapData +0x20`; signed byte `0x59A` is converted to bool at `MapData +0x24`. All four supplied first sections have factors 15×15 (225 entries; two 450-byte spans). The following parser uses the next control byte's low two bits, variable-length `GetBuffTo2Byte()` reads, and a fixed 256-iteration / eight-value follow-up. Exact domain meaning is still unknown; do not call the factors width/height or assign a map-grid meaning yet. These MapData fields are unrelated to BASE_DATA +0x20.


## Bundled turnEnd event validation — 2026-12-09

The supplied map.dat fixed section index 10 (one-based section 11) contains 11 fully parsed events. Event index 5 has type 4, immediate appearance, descriptor byte +18 = 1 and signed BE16 +19 = 0, matching turnEnd()'s EventCheck(4,1,0,0) at displayed turn count zero. Its nine nested commands parse exactly to section end. The same descriptor predicate is present in the corresponding section 11 records of trial_map.dat and tgs2009_map.dat. ARMv6/ARMv7 call setup and EventCheck path agree. Full descriptor, raw command strings and boundaries are in docs/MAP_EVENT_NOTES.md.

This is a fixed selector-2 resource section, not sequential Story progression. It does not resolve the mode-3/control-7-or-11 Story blocker. Next bounded data task: audit condition operands and command patterns across the already-parsed nonzero event records, without inventing meanings for opaque numeric fields. Live runtime execution remains unverified.


The native event-flag policy is now another isolated module: `core/events/native_event_flags.hpp` models the three Script flag groups (256/32/512 bits), clear/set/xor/check operations, native bounds handling, and the group-2 SaveData::Skip persistence request. Its five C++ test groups are part of Validate. This is a rule kernel, not a script interpreter or integrated save system.

## Native EventFlag checkpoint — 2026-12-09

EventFlag and opcode 4 are traced in both ARM slices and implemented as a portable reference kernel. The corpus contains 1,290 direct flag commands and 75 conditional appearance checks; measured values, group usage and save behavior are in docs/MAP_EVENT_NOTES.md. Literal operation 3 is the check operation, while the event descriptor's byte +10 low seven bits is the group selector.

Opcodes 1 (generalMessageScript) and 2 (sentenceScript) are now traced and checkpointed in docs/MAP_EVENT_NOTES.md. Next bounded task: inspect the native handlers and real payloads for opcode 5 (substituteScript) and opcode 6 (timerScript). Preserve numeric fields and branch behavior; do not infer user-facing labels or timer units from names alone.


## Event script opcode 1–2 checkpoint — 2026-12-09

Opcode 1 generalMessageScript is traced in ARMv6/ARMv7 and called for 605 supplied commands (597 freemap, 8 tgs2009). It reads the selected state's STATE_DATA +0x14 generalId and constructs four addEventText arguments, including a dynamic command-byte index [+6 + generalId] plus the numeric static generalOffset table at VA 0xFE614. It sets script state 0, advances the cursor once itself and returns 1 (yield). Message/name consumers are cross-referenced to EventText; fields without proven meanings remain positional. The local bounds of generalId/table/string indexing remain a portability guard.

Opcode 2 sentenceScript is traced in both slices and appears 40 times in the corpus (map 11, trial 10, tgs2009 12, freemap 7). The handler reads no command-string bytes. In Story selector 0 at stage index 9 it calls isOwnOnlyAlive() and transitions to Ending only when exactly one unruined state remains and it is Game +0xA7E8. The handler itself increments the command cursor and returns 0; ScriptFunc's common postamble increments it again, so the net advance is two. All 40 observed strings are 20 bytes, but payload bytes remain opaque.

Opcodes 5 substituteScript and 6 timerScript are traced. The three real type-5 timer descriptors, the UseItem(itemID=5) setup trigger, exact EventDataInit +19..+20 → +22..+23 normalization, TurnEndFunc timer update and type-5 polling are now documented in docs/MAP_EVENT_NOTES.md. CheckBaseEvent (type 2) and CheckAreaEvent (type 3) are now traced in both ARM slices and their 125 real descriptors are counted in docs/MAP_EVENT_NOTES.md. EventDataInit types 0/1 and all Script +0x118 accesses are now traced; see the checkpoint below.


## Event script opcode 5–6 checkpoint — 2026-12-09

Opcode 5 substituteScript writes a computed BASE_DATA-derived integer to Script +0x78[slot], which is read by GetExpressionVariable type 6 and also written by expressionScript action 6. The native special selectors are 4 (sum all five soldier words) and -1 (neutral slot); other signed selectors read +0x08 + 4*selector without a native local range check. The real corpus has 12 commands, all writing Script slot 0 from soldier slot0 of BASE_DATA 12 or 22. ARMv6/ARMv7 behavior agrees.

Opcode 6 timerScript has native selectors 0/1/2 for configure/clear-on/set-on. Selector0 sets isTimerOn, sets or clears isTimerCountUp from signed byte +2, and stores signed BE16 +3 × 30 into Script +0x10. The real corpus has three identical commands 06 00 00 00 02, one each in map/trial/tgs2009 section11, configuring the timer to 60 with count-up false. CheckTimerEvent's thresholds, one-shot flag and interval update are now mapped in both slices. No timer kernel or wall-clock interpretation is added.

The type-0/type-1 entry paths, Script +0x118 lifecycle and 32/50-record census are now complete. Next: determine how Script::ScriptInit and byte Script +0xB48 interact with the transition-gated RunStartScript callers and EventCtrl scheduling.


## Bundled type-5 timer-event lifecycle — 2026-12-09

The complete timer trigger/update chain is now recovered statically in both ARM slices:
- the type-4 setup descriptor in section 11 has +18=0 and +19=5, and matches Game::UseItem's exact EventCheck(4,0,itemID,0) call only for raw itemID 5 (not every variant in category 5);
- its opcode-6 command turns the timer on, selects countdown and stores 60 at Script +0x10;
- EventDataInit for the type-5 descriptor copies +18 to +21, clears +18, copies BE16 +19..+20 into +22..+23, and clears +24. The previous offset-0 description is withdrawn;
- Script +0x10 aliases Game +0x14; TurnEndFunc updates this counter, clamps countdown at zero, then calls EventCheck(5,0,0,0). It is reached through eligible process-9 updateGamePlay passes; a timer-off path skips the poll;
- the one-shot type-5 target zero becomes true at counter zero and reserves event index 6 when there is no winner.

See docs/MAP_EVENT_NOTES.md and docs/PROJECT_STATUS.md. This gives a 60-update-pass chain and nominal two-second scale only under uninterrupted 1/30 callback conditions; it is not a guaranteed wall-clock deadline or live runtime capture. No timer implementation is added to the portable core.

The type-0/type-1 entry paths and Script +0x118 lifecycle are now documented. Next: trace Script::ScriptInit, all consumers of Script +0xB48, and the nine RunStartScript caller gates to determine whether +0xB48 controls EventCtrl scheduling or a separate start-animation state.


## Event types 2–3 spatial predicates — 2026-12-09

CheckBaseEvent and CheckAreaEvent are now decoded in both ARM slices. EventCheck starts GetTargetEvent at index 0 and passes (eventType, descriptor byte +18 filter, predicate value, auxiliary value). Type 2 uses a base index mapped to a 10×10 logical point, half-open rectangle containment and a numeric +18 dispatch (selector 3 packed nibbles; 4/5 auxiliary equality or wildcard 4; 6 all occupied bases in rectangle must match owner; other values return true after geometry). Type 3 uses the current interpolated ARMY_DATA position against a getEventPos map anchor and chip-sized extents, then checks army owner and optional same-event suppression. Its only direct Game caller is BattleFunc's 30-slot army loop in both slices. Raw handler addresses, argument mapping, return-side effects and caller inventory are in MAP_EVENT_NOTES.md.

The real corpus contains 85 type-2 and 40 type-3 records. Type-3 appears only in Free Map sections 17, 19 and 33; all 40 use a group-0 set flag, owner bytes 0..3, and no +20 repeat-guard. Type-2 has 52 immediate and 33 group-0 flag-conditioned records; 24 expect clear and 9 set. All selector/dimension frequencies are in the note. No live playthrough capture is claimed.

EventDataInit types 0/1, the Script +0x118 save/restore and runtime consumer map, and all 82 real descriptors are now documented in MAP_EVENT_NOTES.md. Next: trace Script::ScriptInit, consumers of byte Script +0xB48, and caller-side RunStartScript transition gates. Timer types 4/5 and spatial types 2/3 remain closed.


## EventDataInit types 0–1 and deferred start slot — 2026-12-09

EventDataInit's remaining type-0/type-1 entry paths are traced in both ARM slices. During LoadMapEvent, the native path decodes the event list, clears the Script queue and pending fields through ScriptStackClear, sets Script +0x11C=-1, calls ScriptInit, then calls EventDataInit for every record.

Type 0 calls IsEventAppear and immediately ReserveScript on success. All 32 supplied type-0 records use +6=0 and therefore reserve during the initialization pass (197 nested commands total). Type 1 calls IsEventAppear and stores the index in the single Script +0x118 slot. All 50 supplied type-1 records also use +6=0 (1,559 nested commands total). Multiple qualifying type-1 records would overwrite the single slot, but no current section contains more than one.

Script +0x118 is reset by ScriptStackClear, conditionally written by EventDataInit type1, consumed and cleared by RunStartScript, and round-tripped as suspend-save vector element 3 at byte offset +12. The complete ARM reference inventory, caller addresses and data census are in MAP_EVENT_NOTES.md. The ordinary runtime consumer RunStartScript transfers the pending event into ReserveScript; it does not execute ScriptFunc inline. Byte +0xB48 remains an unnamed state flag.

Script::ScriptInit, Script +0xB48 and EventCtrl behavior are now traced: RunStartScript sets +0xB48=1, ScriptFunc uses it to select immediate ScriptFuncEnd versus its wait/cursor-limit continuation path, and EventCtrl does not inspect it. Next bounded task: inspect the nine RunStartScript caller-side transition gates and relative ordering against EventCtrl, distinguishing normal start/map transitions from suspend restoration.


## Script +0xB48 continuation control — 2026-12-09

The complete direct-reference map for Script +0xB48 is now documented in MAP_EVENT_NOTES.md. Constructor initializes it to 0; RunStartScript sets it to 1 unconditionally (even without a pending +0x118 event); ScriptInit and ScriptStackClear do not reset it. ScriptFunc reads it in its non-early-return state path: zero goes directly to ScriptFuncEnd, nonzero permits the normal wait-state or command-cursor/limit path and still ends at the per-event command limit. EventCtrl itself never reads the byte and always executes its normal chain (ScriptFunc, MessageFunc, conditional SelectFunc, ShakeFunc, MapScrollFunc, EffectFunc, FadeFunc, ToneFunc).

This supports the narrow name "ScriptFunc continuation/completion control byte"; it does not prove a source-level name or global pause semantics.

The nine RunStartScript callers and EventCtrl ordering are mapped. The pending type-1 slot round-trip through the suspend Script vector, active-versus-queued ReserveScript behavior, process-specific restore branches and first subsequent EventCtrl pass are now documented in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md. Next bounded task: explain the saved Script command-cursor normalization (+0x10C - 1) against ScriptFunc's dispatch and asynchronous handler state so the port can resume an active event without guessing whether to replay or skip its last command.


## RunStartScript transition callers — 2026-12-09

All nine direct RunStartScript callers are now mapped in both ARM slices. Normal callers are:
- toStartAnimation: selector1 only, then starts the YAS animation and sets process8;
- updateStageAnimation: after animation completion, sets process1, calls RunStart unless selector5;
- updateMapView: requires byte +0x43A1 nonzero, selector1/5, and a 29..36 stage-index bit intersecting 0xBF; its fallback toStartAnimation only releases the deferred event in selector1;
- updateFadeIn: after A890 >37, selector3 queues then process9; selector2 sets process1 then queues; selector1 only builds MapView/process4.

Indirect toStartAnimation paths are updatePreEvent after EventText completion and its stage-mask check, singleTapEndSelectHeadBase after successful head-base selection in selector1, updateWaitBaseSelect when all entered states have nonnegative head bases and the count reaches GetEntryNum, and updateMapView fallback. Full entry/call pairs and field-level gates are in docs/MAP_EVENT_NOTES.md.

Suspend restore callers are separate:
- saved process18 special Result return;
- process1 restores process1 then RunStartScript, followed by selector/stage-index checks that can instead rebuild Game and process2;
- process5/6 queues, then process5/BaseSelectInfo;
- generic saved processes7–9/12–17 or values beyond the ordinary jump table queue, restore dialog state and process9.
Other saved process branches (0,2–4,10–11,19–21) do not call RunStartScript.

EventCtrl ordering is confirmed: ordinary GameScene runs EventCtrl, checks isRun, then dispatches the selected process. Thus process-handler RunStartScript calls happen after the current EventCtrl and reserve for the next eligible GameScene update. Process8 bypasses EventCtrl/isRun during the start YAS animation; updateStartAnimation sets process9 only after the animation ends. suspendLoad queues outside GameScene and leaves the first processing pass to a later scene update. This is static scheduling evidence, not proof that every stored event runs on every resource/transition.

**Next:** cross-check suspend snapshot preservation of type-1 pending +0x118 against the following RunStartScript/ReserveScript call on resume and EventCtrl's first active pass. Do not reopen completed opcode5/6, timer type4/5, spatial type2/3, or EventDataInit type0/1 rules absent new evidence.


## Script pending-event suspend/resume — 2026-12-09

The Script suspend vector includes active event +0x108, a normalized cursor max(+0x10C-1,0), +0x11C and deferred type-1 slot +0x118. The Game suspend path serializes the whole vector; suspendLoad restores the Game stage index and runs an initial GameStart/map load, then setSuspendSaveData overwrites the Script fields from the saved vector. This restores +0x118 as input word 3. Exact ARMv6/ARMv7 addresses and dataflow are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

RunStartScript transfers +0x118 into ReserveScript without inline execution. ReserveScript activates it if no active event exists; otherwise it queues behind the restored active event. The first ordinary EventCtrl/ScriptFunc pass is on the subsequent GameScene update. Saved process18 restores the embedded Result view but retains the Game scene at process18; GameScene still invokes EventCtrl before isRun/process dispatch, so the restored Script event runs while Result is displayed and updateResult waits until the Script queue drains. A saved-process-1 fallback can reload the same stage after RunStartScript; that reload's ScriptStackClear clears the reservation, but supplied immediate-appearance type-1 data re-derives +0x118 during EventDataInit.

The +0x10C suspend-cursor behavior is now resolved: the Script vector omits +0x110/+0x114 and stores +0x10C-1; ScriptStackClear leaves +0x110=-1 and RunStartScript sets +0xB48=1, so ScriptFunc re-dispatches the command that last yielded. Opcode 1, 18, 20–24 and 28 examples confirm that active messages/effects/fades/flashes/tones/shakes/scrolls/waits restart from the command. Do not increment the restored cursor or restore the old wait remainder. Full detail is in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.


## Suspend cursor rewind and yielded-command replay — 2026-12-09

The active Script snapshot is not a byte-for-byte continuation state. Its element 1 is max(+0x10C-1,0), and the vector omits Script +0x110 and +0x114. LoadMapEvent's ScriptStackClear leaves +0x110=-1; ordinary RunStartScript restore calls set +0xB48=1. ScriptFunc then dispatches the restored cursor index.

For commands that advance +0x10C before returning nonzero, the saved index is that same yielded command. It is re-executed from its start after resume. This is proven for opcode1 generalMessageScript, opcode18 effect wait, opcodes20–24 transition/effect waits and opcode28 waitScript. In particular opcode28 restarts its full 2×argument update-pass count rather than resuming the old +0x114 remainder. Synchronous commands return zero and continue within the same ScriptFunc invocation; the cursor rewind targets the command that yielded and left the event active.

Do not increment the restored cursor or restore stale +0x110/+0x114 operation state. That would skip the native replay of the last yielded command or continue an operation whose state the native snapshot omits. Full ARM evidence and limits are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

## Saved process18 — embedded Result and Script event execution — 2026-12-09

Game::toResultScene does not switch Manager to a separate Result scene. It sets Game process18 and calls Result::show on the embedded Result subobject at Game +0x24DC. On eligible GameScene updates, EventCtrl runs before isRun and process dispatch; while Script remains active, updateResult is held, but EventCtrl continues to advance the restored active Script event and any deferred +0x118 event queued behind it.

Game::draw confirms the composition order: process18 calls Result::draw, then the common draw tail calls Script::DrawEventCtrl. ARMv7 order is 0x3E528 then 0x3E59C; ARMv6 is 0x3F83C then 0x3F8B0. Script overlays can therefore draw after the embedded Result view, subject to their own state/visibility checks. Full addresses, Result vector details, process18 EventCtrl/isRun order, and Result completion flow are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

The Script queue is processed before Result transition can continue. For selector0 at a non-final Story stage, updateResult later increments the stage index and calls GameStart(false), whose LoadMapEvent/ScriptStackClear replaces the old Script event state; at final Story index9 it switches to process21/Congraturation. Selector1's Result exit uses Manager::setNextScene(2). This is static ARMv6/ARMv7 evidence, not a live Result UI capture.

**Next bounded task:** trace the process18 Result exit into next-map GameStart/LoadMapEvent, proving exact order of Result fade completion, stage-index increment, ScriptStackClear, new EventDataInit reservation and first EventCtrl. Keep non-final Story and final stage9 branches separate.

## Result fade completion and next-Story-map Script lifecycle — 2026-12-09

The Result completion byte is an alias: Game +0x3165 == Result +0xC89 because Result is embedded at Game +0x24DC. Result::show resets +0xC89/+0xC8A; toNextStage starts fade-out by setting +0xC8B=1. Result::updateFadeOut increments +0xC90 and, after it exceeds36, sets +0xC89=1 for the embedded-Result case (+0xC8A=0). Game::updateResult observes this after Result::update in the same GameScene process18 call.

For selector0 and a non-final Story stage, updateResult increments Game +0xA7E0, then calls GameStart(false). GameStart calls initState and LoadMapData(true) synchronously. The new stage section is loaded through MapData::LoadMapData/Script::LoadMapEvent; LoadMapEvent invokes ScriptStackClear, ScriptInit and EventDataInit, replacing the old Result-stage Script queue. Type0 events reserve immediately; type1 stores its index in +0x118 for a later RunStartScript transition caller (Story updateStageAnimation completion is one such path).

The updateResult call occurs after the current GameScene EventCtrl call, so the newly loaded map's EventDataInit reservations are first processed by EventCtrl on the next eligible GameScene update. Immediate type0 events can block process0 Introduction until their queue drains. Type1 remains pending until its later RunStartScript release.

At final Story stage index9, updateResult sets process21/Congraturation without incrementing stage, GameStart, LoadMapData or ScriptStackClear. Selector1's Result exit uses Manager::setNextScene(2). The active process18 Script queue must already be idle before updateResult can run because GameScene's isRun guard returns before process dispatch.

Full ARMv6/ARMv7 addresses and sequence are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md. The sequential mode3/control7-or11 loader blocker remains unchanged and is encountered synchronously by the non-final GameStart(false) if the incremented stage selects one of those sections. No live Result-to-stage screen capture is claimed.

The process0 → process2 → process4 → process3 → process1 → process8 → process9 Story introduction path is now reconstructed in docs/STORY_INTRO_EVENT_ORDER_NOTES.md. The 32-record type0 corpus has 197 commands and no opcode0/1 message commands; the first five Story sections each contain one waitScript(15), i.e. 30 Script update passes, which holds process0 IntroductionText behind the isRun gate. Story selector0 releases the type1 pending slot from updateStageAnimation completion at ARMv7 0x17178 / ARMv6 0x17D20. **Next bounded task:** trace IntroductionText::show/loadText into its plist-key lookup and actual text shaping/drawing path, keeping Introduction.strings keys separate from StoryTxt00/01 dialogue resources. Do not infer stage names from numeric plist keys. Keep the mode-3 Story loader blocker separate.

## Story introduction and first map-event scheduling — 2026-12-09

The complete static Story path after a non-final Result is in docs/STORY_INTRO_EVENT_ORDER_NOTES.md.

- updateResult increments Game +0xA7E0 and calls GameStart(false); GameStart synchronously calls LoadMapData(true). LoadMapEvent clears/reinitializes Script and runs EventDataInit before GameSceneInit, process0 and IntroductionText::show(stageIndex).
- The 32 actual type0 descriptors in the 66 terminating sections contain 197 nested commands: opcode2=25, 4=4, 9=22, 28=25, 31=24, 33=3, 35=25, 37=25, 41=18, 42=26. None use opcode0 or1, so these type0 scripts do not enqueue normal EventText messages through messageScript/generalMessageScript.
- The first five Story map.dat sections each have one immediate type0 event and exactly one waitScript command 1C 0F. It initializes a 30-pass Script wait. EventCtrl continues, but isRun blocks updateIntroduction while that event is active.
- When IntroductionText ends, process0 sets process2. Story selector0 process2 counts 38 eligible update calls then selects process4 and initializes MapView. process4 selects process3 and opens the stage YAS. On YAS completion updateStageAnimation sets process1 and calls RunStartScript (ARMv7 0x17178 / ARMv6 0x17D20), releasing the new type1 pending slot.
- Process1 then waits for Script/type1 to drain before updatePreEvent advances EventText; its completion reaches toStartAnimation, which does not make a second RunStartScript call for selector0. Start animation completion selects process9.
- Wait and FadeIn counters are native update-pass counts, not seconds. This is static code/data reconstruction, not a live playthrough. The mode3/control7-or11 Story blocker remains unchanged.

**Next bounded task:** trace IntroductionText::show/loadText to its plist dictionary key lookup, text conversion/layout and rendering consumers. Keep the 17 keys in Introduction.strings (0–9, 29–34, 36) separate from the StoryTxt00/01 dialogue dictionaries; do not infer which key represents which stage from numeric coincidence.


## Current execution priority — native reverse engineering (owner-directed 2026-12-17)

The former implementation-first priority below is superseded by the project owner's explicit direction on 2026-12-17: resume native reverse engineering because unresolved original-game behavior is blocking meaningful integration. Do not switch back to implementation, renderer/platform work, or CI housekeeping without a new owner instruction.

**Active bounded task:** reconstruct the original Game-scene creation/startup call chain in ARMv6 and ARMv7. Starting at the two confirmed Manager scene-map insertion paths, close the Game factory → Manager::startGame helper → fresh Game entry-point call chain, then census every direct caller and ordering edge for GameSceneInit(), createTexture(), GameStart(bool), and LoadMapData(bool). Record per-mode gates/arguments for Story, Free Map, Tutorial, Epilogue, Network, retry/re-entry, and Resume only where native callsites prove them. Distinguish fresh objects from existing Game objects. The exact action and evidence prerequisites are in docs/HANDOFF.md.

The reason this is the current critical RE target is concrete: the portable repository still lacks a production Game scene factory/host and the native GameStart/map-loader owner. The investigation must derive the original lifecycle contract from the executable rather than inventing a factory or wiring SDL callbacks to guessed methods.

**Evidence already available:** docs/FUNCTION_MANAGER_VTABLE_TARGET_NOTES.md, docs/GAME_A82C_INITIALIZATION_NOTES.md, docs/GAME_UPDATE_DISPATCH_NOTES.md, and sections 11.26–11.35 of docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md. Reuse these results and do not repeat closed audits. Preserve exact ARMv6/ARMv7 PCs and negative callsite results in a dedicated technical note. First confirmed fact → note + RESEARCH_STATUS + HANDOFF → commit → verify → continue.

The earlier Stage 4 implementation-priority paragraph is retained here only as historical context; it is no longer the active queue.

### Stage 4 implementation sub-milestone — MapState snapshot

The first platform-neutral `MapState` value type is now implemented in `core/game/map_state.hpp`. It copies the confirmed section fields and opaque byte spans out of the resource owner, so simulation data no longer depends on a file buffer's lifetime. Occupied, per-owner, and neutral counts have dedicated synthetic tests. Next: implement neighbor/passability queries from the existing documented native rules, without reopening broad disassembly.


## Implementation checkpoint — native map navigation primitives — 2026-12-10

The portable core now has an owned `MapState` plus `core/game/map_navigation.hpp`: numeric neighbor lookup, ordered GetChain direction resolution, passability rule evaluation, and a one-edge traversal query. Six C++ test groups run in the native progression CI job. The full GetBasePath search algorithm remains Open until its local worklist/visited/tie-breaking behavior is established; do not substitute generic BFS. See `docs/MAP_NAVIGATION.md`.


## Implementation checkpoint — directional outgoing-army reservations — 2026-12-10

Added `DirectionReservationMasks` in `core/game/directional_reservations.hpp` as one BASE_DATA record's four runtime 32-bit route-reservation words. The type supports native owner-bit set/release, whole-direction cleanup, map-load reset, and raw snapshot restore without discarding unknown bits. Six native test groups run in CI. The next step is to connect these primitives to the army route lifecycle; the masks are not fields in the 14-byte map input record. See `docs/DIRECTION_RESERVATIONS.md`.


## Implementation checkpoint — army route reservation lifecycle — 2026-12-10

The directional reservation value type is now connected to a narrow `ArmyRouteState`: reserve/write the selected numeric direction and next BASE_DATA index, release the owner bit on arrival, and clear the whole direction word for the documented carry cleanup. Six C++ test groups run in CI. Full army movement interpolation and the complete ARMY_DATA runtime remain separate work. See `docs/ARMY_ROUTE_RESERVATIONS.md`.


## Implementation checkpoint — minimal map route runtime — 2026-12-10

Added a small owning `MapRouteRuntime` container over MapState, partial army route slots and per-base directional reservation words. Six C++ test groups run in CI and cover route issue/arrival/carry integration. The next step is a separate mutable base-runtime projection; this container is not a full simulation or pathfinding implementation. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — mutable base type/owner runtime — 2026-12-10

Added mutable `BaseRuntimeState` for BASE_DATA base type/owner, initialized from MapState but mutated independently. Runtime occupancy and GetChain/neighbor queries use current state, while map links/passability rules remain in immutable seed data. Six C++ test groups and one MapRouteRuntime integration group run in CI. See `docs/BASE_RUNTIME_STATE.md`.


## Implementation checkpoint — STATE_DATA rule-1 counter input — 2026-12-10

Added an explicit `StateBaseTypeCounters` runtime projection for the documented eight-element per-state base-type counters. MapRouteRuntime uses the value at numeric index 3 for passability rule 1 with the exact `> 0` predicate. Signed raw values are retained; the field is not conflated with item timer slots at STATE_DATA +0x3C. Five counter test groups and two route-runtime integration groups were added. See `docs/STATE_BASE_TYPE_COUNTERS.md`.


## Implementation checkpoint — army movement progress/Hold gate — 2026-12-10

Added a small ARMY_DATA +0x1C progress value to `ArmyRouteState`. SetArmyMove route setup resets it to zero; BattleFunc's active/Hold timer gate is represented without pausing animation or guessing the progress increment. Seven direct tests and route/runtime integration assertions run in CI. +0x20/+0x24 thresholds and segment interpolation are the next narrow extension. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


## Implementation checkpoint — raw army route thresholds — 2026-12-10

Extended the ARMY_DATA progress value with raw +0x20 route-end threshold and +0x24 path-segment span, preserving constructor defaults and exposing raw setter/restore APIs. No interpolation or strict boundary rule is guessed. Four threshold tests and one MapRouteRuntime integration group run in CI. See `docs/ARMY_MOVEMENT_PROGRESS.md`.

## Stage 4 implementation checkpoint — battle casualty integration boundary — 2026-12-10

The current tested battle kernel already resolves the two native casualty-partner sets and applies proportional soldier/dispatch losses, including the minimum-one safeguard and neutral slot. MapRouteRuntime owns the exact corresponding soldier, dispatch, pending-send and team-index projections but does not yet call the kernel. The next bounded implementation is the base-local adapter in `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`. It remains explicitly separate from full DamageCalculate, RNG chronology, the unresolved active-state accumulator and capture side effects.

## Stage 4 implementation checkpoint — BattleRuntime base-local casualty application — 2026-12-10

Added the first battle-state application adapter: `applyBattleCasualtiesAtBase` in `core/game/battle_runtime.hpp`. It connects the extracted coalition-loss kernel to MapRouteRuntime and applies only proven BASE_DATA soldier/dispatch writes from an explicit side casualty count. Five integration groups pass in CI. Next: compose the two-sided DamageCalculate arithmetic and RNG loops with explicit input snapshots; do not merge casualty application ordering or native capture side effects until independently covered.

## Stage 4 implementation checkpoint — two-sided BattleRuntime calculation — 2026-12-10

Added calculateBattleRound as a calculation-only composition of the existing native-derived formulas. It reports both side totals/caps, coefficients, modifiers, integer chances and ordered trial results; it reads MapRouteRuntime but does not mutate it. The caller supplies external native state and RNG engine. CI #1418 passed 236 native test groups and 52 Python tests. Next: atomic application of the two casualty results from one pre-round snapshot, rejecting overlap rather than assuming side independence.

## Stage 4 implementation checkpoint — atomic two-sided battle casualty application — 2026-12-10

The calculation-only battle result now carries the exact inputs used for its base/dispatch/team/ownership calculation. applyBattleRoundCasualties checks these inputs for staleness, rejects overlapping coalitions, calculates both side loss transitions from the same pre-round snapshot and commits the merged result atomically. CI #1421 passed 239 native test groups and 52 Python tests. Next: read-only classification of attacker-eliminated, battle-continues and defender-eliminated/settlement-required outcomes, without lifecycle side effects.

## Stage 4 implementation checkpoint — post-casualty battle outcome classification — 2026-12-10

evaluateBattleRoundOutcome provides a read-only classification of attacker-eliminated, battle-continues and defender-eliminated/settlement-required outcomes from the native coalition soldier totals. It does not execute base writes or settlement callbacks. CI #1423 passed 242 native test groups and 52 Python tests. Next: stale-result-checked application of only the confirmed +0x1C/-1 and +0x20/0 non-settlement writes.

## Stage 4 implementation checkpoint — battle outcome flag transitions — 2026-12-10

Added stale-result-checked application of the two confirmed non-settlement writes: attacker elimination sets BASE_DATA +0x1C=-1; battle continuation sets BASE_DATA +0x20=0. Defender elimination remains settlement-required with no automatic mutation. CI #1425 passed 246 native test groups and 52 Python tests. Next: read-only ordered planner for Sally vs ordinary defender settlement.

## Stage 4 implementation checkpoint — ordered battle settlement planning — 2026-12-10

Added buildBattleSettlementPlan, a read-only action planner for ordinary capture and Sally nonzero/zero-pending branches. It preserves the exact event order and treats any nonzero pending value as transfer, including negative values. CI #1427 passed 251 native test groups and 52 Python tests. Next: failure-atomic application of the Sally nonzero transfer's internal runtime fields after caller-owned SetBaseUser.


## Engine implementation — first runtime scheduler slice — 2026-12-10

Added core/engine/game_engine_runtime.hpp as the first executable coordinator. It owns the tested map/runtime projection, exposes platform/event/draw services through GameEngineHost, applies the native texture-loading and GameScene gates, and dispatches only explicitly registered process handlers. It preserves process 8 and 20 exceptions and the setter/switch range mismatch. Nine native test groups are added to CI. CI #1475 passed: 279 native test groups and 52 Python tests; both jobs succeeded on main SHA `0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab` (https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920).

**Next:** implement the SDL3 application/lifecycle/input shell as a separate platform adapter. Do not copy CRO-U game logic and do not adopt its 20 Hz simulation clock. The exact H&R native drawView-driven update boundary remains authoritative. Renderer backend selection stays open pending logical draw-contract and PVR-path work.


## Engine scheduler test checkpoint — CI #1475 — 2026-12-10

The first GameEngineRuntime slice is verified on main SHA `0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab`: 279 native groups, including 9 engine scheduler groups, and 52 Python tests. Both GitHub Actions jobs passed. The next implementation task is the SDL3 platform/lifecycle/input boundary, while renderer and all unimplemented process handlers remain explicit future work.


## SDL3 platform adapter — first executable shell — 2026-12-10

Added an optional SDL3 platform target and typed event/lifecycle adapter. It owns the SDL window, routes keyboard/mouse/touch/gamepad/window events through a neutral record, cancels transient gestures on focus/minimize/touch cancellation/background, and notifies the host when the surface must be restored. The host is called once per SDL iteration; no fixed simulation frequency is imposed. Eight headless event-mapping tests and a dedicated SDL3 CMake CI job are added.

CI #1478 passed for main SHA `dcbc5da957d34493e6c05976192c7803d41bef84`: 279 native groups, 52 Python tests, SDL3 platform adapter compiled and linked, and CTest passed 1/1. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48628286230.

**Next:** add a separate render-device contract and ground its logical drawing operations in the original PVR texture upload/draw path before selecting a backend. Do not equate window creation with playable rendering.


## SDL3 shell CI verification — 2026-12-10

CI #1478 verified the SDL3 target on main SHA `dcbc5da957d34493e6c05976192c7803d41bef84`: 279 native test groups, 52 Python tests, SDL3 adapter compile/link and CTest 1/1 passed. The SDL3 job uses normal X11/Wayland-capable configuration after installing its build dependencies; it does not switch to console-only mode. Physical-device lifecycle and graphics validation remain open.


## Renderer prerequisite — native PVR parser slice — 2026-12-10

The PVR v2 subset accepted by the original iOS binary is now parsed in core/resources/pvr_texture.hpp. ARMv6/ARMv7 agree on the 52-byte header, formats 24/25, RGBA PVRTC 2/4bpp constants, mip-level sizing and compressed GL upload. Seven synthetic parser tests are added to CI. The current trimmed ZIP has no PVR files, so production fixture validation remains open.

**Next:** recover the UIImage/PNG upload and global GL render-state setup (projection, blend, scissor and draw ordering) before defining RenderDevice. The known Texture::draw textured quad is only the minimum geometry contract, not the whole renderer.


## PVR parser verification checkpoint — 2026-12-10

CI #1481 passed for main SHA `43f2769e30db9c193a81ed99c72dd51cb28c5dae`: 286 native groups, 52 Python tests and the SDL3 platform build/CTest job. Seven PVR parser tests passed. The parser matches the bounded PVR v2 subset extracted from both ARM slices; the source ZIP lacks production PVR payload files, so real-asset validation remains open.

**Next:** trace UIImage/PNG upload and global GL projection/blend/scissor state; do not lock the RenderDevice contract based only on the textured quad.


## Renderer reverse-engineering checkpoint — binary Texture paths — 2026-12-10

The original archive and both Mach-O slices were rechecked. The source ZIP has 337 non-directory members and no PVR/PVRTC payload; the universal executable SHA-256 is fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de. The following methods were disassembled and compared in ARMv6 and ARMv7: PVRLoader::LoadFromMemory/Submit, Texture::loadPvr, Texture::getCoord/filter/draw, and createTextureFromImage. Exact addresses, fields, PVRTC block arithmetic, GL upload arguments and the evidence boundary are recorded in docs/RENDERER_NATIVE_PATH_AUDIT.md.

**Confirmed now:** PVR v2 codes 24/25 and 16-entry native mip table; compressed mip upload; separate UIImage/CoreGraphics RGBA upload; CLAMP_TO_EDGE on those two upload paths; separate min/mag filter helper; four-vertex triangle-fan Texture primitive with UV permutations. Existing IntroductionText work independently documents its line textures, gradation board and whole-Mach-O sampler writes.

**Still open:** no production PVR fixture, no real GPU upload, no portable PVRTC decoder/backend, and no complete global GL state or scene-level render ordering. Next task is the global state/scene draw-order trace, not another pass over already-proven PVR headers.


## Renderer control-flow checkpoint — framebuffer, scene dispatch and gameplay draw order — 2026-12-10

ARMv6/ARMv7 paired disassembly now confirms the complete outer frame callback sequence, EAGL framebuffer attachment/projection setup, Manager's baseline GL state and active-scene dispatch, Game's projection reset and process-specific draw switch, and the ordered strategic gameplay draw calls. Exact function addresses and call sequences are in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 10–15.

**Still open:** whole-binary GL-state mutation census, helper-level blend/array/matrix restoration, fade/tone/flash drawing, non-Game scene render paths and physical GPU validation. The next task is to enumerate the actual GL state mutators across both Mach-O slices and disassemble each bounded caller; no graphics backend has been selected.


## Whole-binary GL-state and clipping checkpoint — 2026-12-10

Paired ARMv6/ARMv7 direct-import census complete: 264 direct GL call sites across 37 GL functions per slice, with all (API,function) pair counts matching. The 13 glClipPlanef callers and absence of direct glScissor imports have been verified. The generic ipl clip stack, picker/UI plane-0 callers, line/fill primitive state and Game map blend toggle have been disassembled and documented in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 16–19.

**Still open:** decode remaining glEnable/glDisable argument values, audit state restoration and early-return paths, map all clip equations to logical rectangle boundaries, then trace non-Game scene composition. Do not equate the current GL census with complete visual parity.


## GL enable/disable argument classification checkpoint — 2026-12-10

All direct arguments to the 18 glEnable and 18 glDisable calls are now resolved in ARMv6/ARMv7: GL_TEXTURE_2D, GL_BLEND and GL_CLIP_PLANE0/1. All 27 client-state enable and 27 disable arguments are resolved as the Manager's vertex/UV arrays plus GL_COLOR_ARRAY in 25 draw helpers. The full caller list and conditional cleanup caveats are recorded in docs/RENDERER_NATIVE_PATH_AUDIT.md section 20.

**Still open:** verify state restoration on all exits, especially conditional/early-return paths; derive logical rectangle orientation for clip planes; inspect remaining scene/fade layers and validate on a GPU.


## SDL → Manager → GameEngine composition checkpoint — 2026-12-10

GameApplicationHost now sends each SDL frame through ManagerRuntime; Manager dispatches the active GameEngineScene, which performs GameEngineRuntime update then draw. CI #1493 passed: 286 native groups, 52 Python tests, SDL3 CTest 2/2 (https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643588411).

**Next:** add the top-level GameApplication lifecycle/ownership object with injected host services, initial scene registration and start/iterate/run/shutdown operations. Keep concrete process handlers and renderer separate.


## GameApplication bootstrap — implementation started — 2026-12-10

Added a top-level owner for GameEngineRuntime, its initial GameEngineScene, ManagerRuntime, GameApplicationHost and SDL3 Application. Host services are injected; the constructor registers/selects an explicit scene ID and does not initialize SDL until start. The owner exposes start/iterate/run/shutdown and frame diagnostics. Three headless bootstrap tests and a dedicated CTest target have been added.

**Next:** compile and verify the full bootstrap, then add a concrete service implementation only for a native process path whose rules and required data are already ported. No fake GameEngineHost or empty scene factory.


## GameApplication freemap.dat bootstrap — implementation started — 2026-12-10

Added a factory that reads the existing 40-section indexed Free Map resource, selects an actual map ID, copies the native-confirmed BASE_DATA/STATE_DATA seed projection into an owned MapState and constructs the initial Game runtime/scene/Manager/SDL owner. Opaque span/tail data is copied before the loader buffer is released. Five tests cover this path and explicit failure reporting. CI pending.


## GameApplication Free Map bootstrap — CI #1497 verified — 2026-12-11

GameApplication::createFromFreeMapFile() now connects FreeMapScenario → selected actual map section → copyMapState → GameEngineRuntime → GameEngineScene → ManagerRuntime → SDL3 GameApplication. The owned MapState preserves opaque spans/tail after the temporary loader buffer is released. Five new bootstrap tests use a synthetic 40-section DAT and cover map ID 23, BASE_DATA/BaseRuntime, neutral soldier slot, four STATE_DATA head-base seeds, opaque data lifetime, invalid ID and missing file.

CI #1497 passed on main SHA `4caa050474179c0b2d5e65555a3b79a20361e443`: 293 native groups, 52 Python tests and SDL3 CTest 3/3. Build log: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48645579097.

**Explicit remaining boundary:** no CMake `game_app` executable or production main exists; CMake builds the SDL3 static library and test binaries. All platform/game service interfaces remain injected, no production process handlers are registered and no renderer is connected. The next step is a real production host + entry point built from implemented operations, never empty-success placeholders.


## Engine application-shell checkpoint — 2026-12-11

The SDL3 platform adapter, outer ManagerRuntime, GameEngineScene adapter and GameApplication owner are implemented and built in CI. The GameApplication factory loads a selected actual map ID from the 40-section Free Map resource and constructs the owned runtime projection chain. This is a compiled lifecycle/bootstrap shell, **not** a production desktop executable or playable game.

The production executable remains gated on:
- concrete host services for native GameEngineHost and ManagerRuntimeHost operations;
- at least one process handler whose complete body and dependencies are already implemented;
- a renderer with a recovered logical draw contract and a validated backend.

Do not count test doubles as production services and do not add empty no-op process handlers to make a target link. The immediate next engineering task is to inspect implemented process-level modules for the first complete, callable native process slice and define only its real host dependencies.


## Production integration source boundary — 2026-12-11

A complete repository-tree and interface audit found no production game-loop translation units or Objective-C/Objective-C++ scene source. `GameEngineHost` still requires seven concrete game operations; `ManagerRuntimeHost` needs actual scene-transition/FPS services; `GamePlatformServices` needs platform lifecycle handlers. No process handler is registered by GameApplication. The existing battle/map modules are bounded portable runtimes, not full implementations of native process bodies or live Script/UI callbacks.

Therefore `main.cpp`/`game_app` is not the next valid implementation task by itself. A window executable with placeholder services would not be a working port. The production integration gate is now specifically the native `Scene::Game` owner/binding layer and its callback implementations. Until that is available, continue only self-contained portable modules with evidence-backed inputs and CI tests; do not mark the application as playable.


## Process-9 TurnEndFunc countdown substep — 2026-12-11

The signed Game +0xA744 countdown is now represented by a small portable runtime contract. It captures the network-client early return, server/local decrement, exact-zero turnEnd request, <= -7 rollover to 400, and the saved-value overwrite after GameStart seeding. Six strict tests cover the 407-pass local cadence and the network/suspend boundaries.

This is only the countdown decision inside TurnEndFunc(). The surrounding process-9 pipeline still needs its ordered per-state/per-base timers, computer/army/battle work, turnEnd action dispatch and actual engine callback owner. Do not register process 9 as implemented on the basis of this helper.


## Process-9 TurnEndFunc countdown substep — CI verified — 2026-12-11

The Game +0xA744 portable countdown helper and six strict C++ tests passed CI #1512 on exact SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf`: 299 native groups, 52 Python tests and SDL3 CTest 3/3. This is a tested reusable operation inside TurnEndFunc(), not a complete updateGamePlay implementation or registration of process 9.


## Process-9 generic effect timer substep — 2026-12-11

The process-pass timer decrement now has a pure snapshot transition for STATE_DATA +0x3C[0..4] and BASE_DATA +0x30. Logical-turn slots and unused offsets are preserved; Speed-up expiry is returned as a pending movement-recalculation request. Six strict tests cover the transition and raw snapshot preservation. The complete process-9 call sequence and live callback owner remain outside this helper.


## Process-9 Script timer substep — 2026-12-11

A third TurnEndFunc primitive is represented: the Script timer-on/count-up flags, update direction, maximum/zero clamp, and type-5 EventCheck request. The helper receives the native maximum as an explicit input and does not fake the callback. Six strict tests cover the transition; CI pending. Full Script/EventCtrl/Scene::Game ownership remains a separate integration requirement.


## TurnEndFunc timer sub-operations — verified — 2026-12-11

The three isolated timer operations (+0xA744 countdown, process-pass STATE_DATA/Shield decrement, and Script timer +0x14/type-5 request) all pass CI. Latest #1515: 311 native groups, 52 Python tests, SDL3 CTest 3/3 for exact SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`. This still does not complete the surrounding updateGamePlay pipeline or register process 9.


## Speed-up expiry army refresh — verified — 2026-12-11

MapRouteRuntime now exposes the native 30-row Speed-up expiry scan and calls the already implemented SetArmySpeed(false) calculation for moving armies of the expired owner. The caller must trigger this from the `1→0` timer transition. Four strict test groups passed CI #1520 on SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4`: 315 native groups, 52 Python tests and SDL3 CTest 3/3. Full process-9 timer/state ownership and TurnEndFunc composition remain incomplete.


## Logical turn Bomb / Field-HQ timer substep — 2026-12-11

The gated four-state timer block in `turnEnd()` now has a pure portable projection. It emits BombAnimation target requests and Field-HQ AddSoldier requests while updating only the two documented duration slots and Field-HQ target clear. Six tests cover the gates/order/expiry behavior. It remains separate from the +0xA744 per-pass countdown and does not execute the callbacks or the three unconditional special-base processors.


## Logical turn Bomb / Field-HQ timer substep — verified — 2026-12-11

The gated Bomb slot-7 and Field-HQ slot-8 timer transition in `turnEnd()` now has a pure portable contract with six strict test groups. CI #1522 passed: 321 native groups, 52 Python tests and SDL3 CTest 3/3 on SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`. The helper emits requests only; actual AddSoldier, BombAnimation, reinforcement calculation and the unconditional Bombard/Fort/Gold-Mine processors remain separate integration tasks.


## Turn-end reinforcement amount calculator — verified — 2026-12-11

`MapRouteRuntime::calculateTurnEndReinforcement(stateIndex,slice)` now connects live BaseRuntimeState owner/type rows and the STATE_DATA type-6 Gold Mine counter to the architecture-specific GetUpParam selector-0 aggregator. The integer formula and ARMv6/ARMv7 differences are tested in four native groups. CI #1525 passed on SHA `e83cd96386b116cd219995f1e4a4c04990abff7a`: 325 native groups, 52 Python tests, SDL3 CTest 3/3. This remains calculation-only: AddSoldier/999 cap/Sally adjustment and the live turnEnd caller still need integration.


## Native AddSoldier algorithm — implemented and CI verified — 2026-12-11

`calculateNativeAddSoldier` and `MapRouteRuntime::applyNativeAddSoldier` now implement the per-base and faction-wide 999 caps, selector-2 Sally 100 combined cap, `GetSoldier`'s all-base/all-30-army aggregation and synchronized dispatch-pool delta. Nine strict groups passed CI #1527 on SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native groups, 52 Python tests and SDL3 CTest 3/3. The remaining gap is live turnEnd/process-9 ownership and supplying the full native input snapshot at the correct caller point.


## Fort / Gold Mine logical-turn transforms — implemented and CI verified — 2026-12-11

The shared BASE_DATA +0x24 counter now has its constructor-confirmed zero seed in BaseRuntimeState. `MapRouteRuntime::applyTurnEndFortAndGoldMine()` implements the unconditional Fort scan followed by the Gold Mine scan, including five-/three-turn thresholds and type-counter transfer. Five strict tests passed CI #1537 on SHA `478ed1c02b62453a3dfa5c516c5432e357737af6`: 339 native groups, 52 Python tests and SDL3 CTest 3/3. The live turnEnd caller must still invoke it after Bombard and dispatch PopupSetIn/sound requests in native order.


## Entered-state turnEnd reinforcement pass — implemented and CI verified — 2026-12-11

The new `MapRouteRuntime::applyTurnEndReinforcementPass` composes the existing GetUpParam amount, native AddSoldier and Bomb/Field-HQ timer code. It processes only the supplied entered-state bits and Game +0xA850 gate, applies one calculated amount to a valid primary HQ and then an active Field HQ, and stages the combined writes atomically. Four strict groups passed CI #1553 on SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native groups, 52 Python tests and SDL3 CTest 3/3. Still open: real process-9 / turnEnd caller and Game-state owner, BombAnimation position/animation callback, Bombard, Fort/Gold-Mine call sequencing and UI/audio callbacks.


## Native BASE_DATA coordinate projection and Bomb expiry points — implemented and CI verified — 2026-12-11

`BaseRuntimeState` now stores the 10×10 `MapData::indexToMatrix` result and native +0x84/+0x88 float coordinates. Bomb slot-7 expiry target indices are resolved to real native world points by the entered-state turnEnd pass. Three strict groups passed CI #1560 on SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests and SDL3 CTest 3/3. The host still needs to load/configure/play BombAnimation and update Game +0xA806.
