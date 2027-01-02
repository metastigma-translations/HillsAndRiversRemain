# Project status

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


Last updated: 2026-12-15

## Current Stage 4 implementation checkpoint — 2026-12-15

- Latest fully CI-verified code commit: `9ea64cdeb8db4fb301d683230eb91ddfd9eaa283`. Exact-SHA GitHub Actions [#2847](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49641390538) passed `native-progression-tests`, `python-tests`, and `sdl3-platform-build`.
- **Selector 23 is implemented for all 47 known static records plus unknown keys.** Its four-argument overload uses the 25 horizontal records for mapKind 3 and the 22 vertical records for mapKind 1, with distinct first/second vector ownership; unknown keys use the parity-confirmed all-zero 40-byte record.
- **Outer-suspend OverrideMap replay is executable through GameEngineRuntime.** The payload-only overload extracts selector from word 2 and runs replay plus the native-equivalent 100-base sorted-index refresh using `MapRouteRuntime::updateSortedBaseData()`. The injected-host overload remains available. The native replay-executor suite passes 8 groups, including the stale-cache → replay → refresh ordering regression.
- **Application-level resume bridge is implemented and session-owned.** `GameApplication::prepareOuterSuspendResume(bytes,size)` decodes the caller-provided blob and stores its plan inside the application's owned `GameEngineRuntime`; a duplicate prepare is rejected while the session is pending. `restoreOuterSuspendResumeAfterGameStart()` completes the second phase without accepting an external plan, consumes the plan exactly once on success, and retains it after failure so map-load import can be retried. Exact-SHA CI #2847 covers map-baseline refusal/retry, duplicate prepare, one-shot consumption and malformed-input/no-mutation.
- **Production resume wiring remains external.** The current repository still has no owner that reads the outer-suspend bytes or native dispatcher/`Scene::Game` caller that invokes the two phases at the correct point. The SDL host only forwards platform/window events and Manager frames; SDL foreground restoration is not Game `suspendLoad`. The new application API consumes bytes supplied by the actual persistence owner and requires the actual post-map BASE_DATA image in its own MapRouteRuntime; it does not choose a save path or synthesize a resume event/host. Evidence is in sections 11.19–11.25 of `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.
- **Research and readiness remain distinct:** Stage 0–3 research is 65.4% (17/26 frozen weighted points). No defensible quantitative Stage 4 implementation percentage is currently assigned; the previously repeated ~44% was an unweighted estimate and is withdrawn. Playable-port readiness remains 0%.

## Historical checkpoint — input/update synchronous-action boundary — 2026-12-13



Current verified main before this documentation checkpoint: `23d3bfe0cc5614254b1124792de65df90bf022cb`; exact-SHA CI [#2384](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49035840643) passed native C++, Python and SDL3.

The static touch trace confirms no direct GamePlay/TurnEndFunc calls from the UIKit touch wrappers, but also records synchronous Sally route commitment through touchEnd → singleTapEnd → troop → SetArmyMove. Thus the absence of a GamePlay pulse does not mean all touch-driven gameplay effects wait for a later frame.

Historical next note at this checkpoint: check the synchronous touch action's direct callees for Game-local RNG draws. This is not the active task; the canonical current next action is in `docs/HANDOFF.md`.

## Current project progress

**Stage 0–3 research coverage: 65.4% (17.0 / 26 weighted control points).** The denominator is frozen to the literal roadmap points; the per-stage control-point states and weighted score are enumerated in `docs/ROADMAP.md`. Scoring: complete = 1, partial = 0.5, open = 0. The per-point crosswalk and future update rule are in `docs/ROADMAP.md`. The old ~70% / ~75% values were rough estimates without this denominator and are not comparable historical measurements; they do not prove a regression.

**Stage 4 portable core: no defensible quantitative completion percentage assigned.** The previous approximately 44% figure was an unweighted estimate and is withdrawn. Tested modules and an SDL3 application shell exist. Both Sally defender-elimination branches are already implemented and tested through their owner/capture sequences; the remaining gap is wiring their explicit callback requests to a production `Scene::Game` owner. The ordered process-9/TurnEndFunc logic is substantially projected but still depends on external host services and is not registered as a production process handler. A general Save Manager, complete integrated game loop, production presentation/renderer and release executable remain incomplete.

**Two-phase outer-suspend restore composition:** `core/engine/game_suspend_resume_coordinator.hpp` composes the pre-GameStart Game prefix, post-map STATE/BASE/ARMY restore, mapped Game/Script state, EventText, Result and OverrideMap replay in one staged operation. It preserves the actual post-map BASE_DATA baseline by reading it from MapRouteRuntime, checks that map/process selectors survived the GameStart boundary, includes Game +0xA854 result history, performs selector-ordered replay and sorted-base refresh, and rejects unresolved texture/unprojected effects rather than partially committing. Its little-endian overload consumes bytes through the existing payload codec and has an end-to-end restore test. The API is now exposed by the real `GameApplication` owner with explicit prepare/complete methods, but the external persistence reader/native dispatcher are still missing. See suspend serialization note sections 11.21–11.25.

**Native suspend codec and partial restore adapters:** `core/game/game_suspend_payload.hpp` validates the 4,204-word prefix and both branch tails. `core/game/game_suspend_runtime_adapter.hpp` atomically restores packed STATE_DATA, 35 selected BASE_DATA words per row, and all 30 ARMY_DATA records into MapRouteRuntime, preserving the ten unsaved BASE_DATA words from the required post-map-load baseline. `core/script/game_suspend_script_adapter.hpp` restores the known 72-word Script state: queue words 0–3, Fade/Flash/Tone words 4–22, EventFlag group0 words 23–30, substitution slots 31–50, timer fields 51–52, map-view floats 54–55 and sixteen pending queue slots 56–71. `core/script/game_suspend_event_text_adapter.hpp` restores non-18 four-word EventData records. `core/game/game_suspend_override_map_adapter.hpp` decodes the two outer-suspend streams as independently counted signed key pairs; `game_suspend_override_map_replay_plan.hpp` preserves their selector23/29/default replay order. The 47-word Game prefix and process-18 Result[4] have bounded typed projections; they do not supply a full Game/Result resume owner. The OverrideMap replay executor now has a GameEngine payload facade that performs selector-dependent replay and the owned sorted-base refresh, but it is not wired to a production suspendLoad owner.

**OverrideMap Stage 4 implementation:** `OverrideMapRuntime` separately owns the first live 40-byte chip vector at Game +0xA3E0 and opcode25/mapFill selectors (20/35 erase, 29 predefined toggle, 39 clear). `OverrideMapRewriteRuntime` owns the first and second mapReWrite vectors as separate snapshot fields. All six selector9 key pairs confirmed by the native dispatcher now have independent projections into the second vector at Game +0xA3EC: (9,4), (0,2), (0,9), (1,7), (6,9), (7,9), each with paired ARMv6/ARMv7 CGRect evidence. Both vectors round-trip independently through `GameEngineGlobalsSnapshot`. `override_map_rewrite_projection.hpp` also emits exact pair-keyed texture requests for selectors5/7; actual PVR loading remains an external service. Exact-SHA CI #2632 passes 8 mapFill groups, 4 opcode25 groups, 5 suspend replay-plan groups, 13 mapReWrite projection groups, 6 mapReWrite runtime groups and 82 GameEngineRuntime groups, alongside the 28 bounded suspend groups, 10 SaveData::Skip groups, Python and SDL3.

The selector9 two-argument path is covered for all accepted pairs. Selector 23's separate four-argument path is now implemented for 47 known records plus unknown-key default behavior. Selectors18/19/20/21/26/30/33/36/39 and actual PVR texture service integration remain incomplete. Automatic outer-suspend-to-engine replay at a real production resume callsite, a concrete GameEngineHost/Scene::Game binding, renderer and presentation remain external.

**Playable-port readiness: 0%.** There is no integrated playable game: production Game/Scene presentation ownership, complete renderer/UI, resource pipeline and full gameplay loop remain incomplete. An earlier Windows x64 SDL3 Free Map viewer shell build passed CI; the new Windows CI matrix now checks both Win32/x86 and x64 architectures, with its x86 result pending. Neither viewer artifact is a playable release and no complete live playthrough is claimed. Android and Linux application builds remain unimplemented; the required target order is Windows (Win32/x86 baseline + x64) → Android → Linux. Research percentage must never be presented as release readiness.

## Latest constructor/reset and RNG checkpoint — 2026-12-12

Current main before this checkpoint: `a79702210d79d0b4dbac4dd8adb8f5c128d3ece6`; exact-SHA CI #2370 is running for that SHA.

Lifecycle section 34 closes the ArmyInit partial-reset audit. RNG section 10 records the full static reproducibility boundary and the new raw native snapshot import/export tests. Exact original battle replay remains blocked on a real LLDB-captured seed/state; no synthetic seed is represented as native evidence. Next bounded audit: process/input gates for updateGamePlay().

ARMv7 core `SetBaseUser`: old-owner guard `0x2D124–0x2D12C`, one `IsSallyBase` call at `0x2D138`, reads `Game +0xABB8` at `0x2D150/0x2D168`, writes provisional `ARMY_DATA +0x14` at `0x2D15C`, calls `SetBattle` at `0x2D174`, and clears `Game +0xA698` at `0x2D180`. ARMv6: guard `0x2E09C–0x2E0A4`, `IsSallyBase` at `0x2E0B0`, literal `0x2E808=0xABB8` read at `0x2E0C8/0x2E0E0`, row target write at `0x2E0D4`, `SetBattle` at `0x2E0EC`, and A698 clear at `0x2E0F8` using `0x2E80C=0xA698`. `SetBattle` performs `ArmyInit(armyIndex)` internally before returning (V7 `0x2B43C` / V6 `0x2C364`); only then does the caller clear A698. ABB8 may remain a stale scalar. Full evidence is in Sally lifecycle audit section 27; the prior ambiguous wording in the ownership note is corrected.

## Latest portable runtime snapshots, process-9 composition and native Script timer constant — 2026-12-11

`MapRouteRuntime` exposes lossless BASE_DATA (100 × 0xB4), STATE_DATA (4 × 0xAC) and ARMY_DATA (30 × 14 int32) images composed by `NativeMapWorldSnapshot`.

`GameEngineRuntime` owns selected Game/Script timer fields, and composes logical `turnEnd()` at the TurnEndFunc zero boundary. Native Mach-O disassembly now confirms `Script::getTimerMax()` is an unconditional ARMv6/ARMv7 literal return: `0x001340CA` (1,261,770), at getter addresses ARMv6 `0x6F24C` and ARMv7 `0x6DA50`.

Latest full-green CI baseline: run [48804635827](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48804635827) passed exact source/test SHA `edc87f6531b031bf906022fbb5edbcf1dc8eb424`: 404 native groups, Python 52/52, SDL3 CTest 3/3. The portable Script EventCheck/queue owner now has a bounded engine-owned `ScriptEventRuntimeSnapshot`: raw 30-byte event descriptors and the 16-slot queue round-trip through `GameEngineGlobalsSnapshot`, and `runScriptEventCheck()` commits only the confirmed timer descriptor bytes (+0x22/+0x24) while preserving all other raw bytes. The loaded Script event directory is now parsed from `MapState.bytesAfterControl` by `core/script/free_map_event_loader.hpp`: exact 30-byte descriptors, nested command wire records, native marker+payload strings and raw directory bytes are retained. The Free Map GameApplication factory installs this snapshot in GameEngineRuntime and fails closed on malformed event data. Seven strict loader test groups and an end-to-end bootstrap assertion pass CI #1916. `EventDataInit`, `EventCtrl`/`ScriptFunc`, nested command execution, live Script object ownership and production Process9 registration remain unconnected. The Game +0xA808 result-counter semantics and `calcSoldierPoint()` formula are now resolved in `docs/BATTLE_RESOLUTION_NOTES.md`, section 18.

**Camera / map selector reverse-engineering checkpoint:** exact ARMv6/ARMv7 equations, six backing arrays and all 40 `Scene::StageMatrix` entries are documented in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`. `Game +0xA7E0` is the map/stage index; `+0xA7E4` independently selects Story/FreeMap/Tutorial/Epilogue/Network resource mode; `+0xA7E8` is the active state. Story uses 0–9, Free Map/Network use FreeModeData map IDs 0–39. StorySlot `+0x04` is confirmed as the next-stage cursor: Result saves current+1 before the live stage cursor increments, and load restores it directly. The outer suspend vector separately stores current `Game +0xA7E0` as element 2 / byte offset +0x08 and restores it unchanged before GameStart(true). The embedded Script component is a fixed 72-word snapshot at outer elements 4132–4203, including all 16 queue slots and two float ×100 projections. The tail after it is now mapped: process 18 stores a four-word Result-only block at elements 4204–4207; other processes store a variable EventText block followed by two count-prefixed OverrideMap coordinate streams. EventData and OverrideMap record strides, dynamic lengths, branch addresses and map-replay behavior are documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10.

The Script event queue/EventCtrl, audio/animation/Bombard/Popup services and production process-9 host remain unconnected. Process 9 stays unregistered.**Canonical game model:** [docs/GAMEPLAY_OVERVIEW.md](GAMEPLAY_OVERVIEW.md) records the project owner's description: a tower-defense-style strategy layer with a JRPG story, built around bases connected by roads, troop dispatches, battles at bases, ownership changes, base progression, infantry-to-cavalry progression, and scenario effects such as bridges and gold veins. This is the high-level model for interpreting future reverse-engineering; it is separate from native-code evidence for exact formulas.


## Hold item movement behavior

`docs/GAME_HOLD_ARMY_MOVEMENT_NOTES.md` records the confirmed ARMv6/ARMv7 behavior: a positive `STATE_DATA +0x3C[4]` Hold timer makes `Scene::Game::BattleFunc()` skip the increment of `ARMY_DATA +0x1C` (march progress). The walking animation continues; Hold blocks route progress, not animation playback.

## Overall status

**Stage 0 — source inventory and binary reconnaissance: complete for the supplied archive.**

**Stage 1 — YAS draw and first DAT map-record paths: traced in ARMv7, with ARMv6 comparison for YAS.**

**Portable game runtime: partial subsystem projections and a compiled SDL3 application shell are implemented; a full integrated simulation, production desktop executable and playable rendering remain unimplemented.** An isolated C++ Free Map policy/logical save-state layer models Stage/NewStage/first-clear arrays, legacy migration, one-time unlock notifications, and a no-StoreKit selection resolver. A separate 132-byte version-1 progression save chunk serializes those arrays with strict validation. Together the Free Map policy/state/selection, codec, indexed-DAT reader, owning FreeMapResource loader, and native-confirmed Free Map section parser retain their 41 tests. The consolidated battle reference adds nineteen native tests, and `core/battle/native_mt19937.hpp` adds six tests for the original Boost two-bank MT state model and snapshot restore; the initial 71 native C++ reference test groups passed in CI; subsequent game-runtime projection targets are tracked in the current handoff and CI (41 progression/resource, 19 battle, 6 MT19937, 5 event flags). It now includes architecture-specific GetUpParam lookup tables, owned-base aggregation, and the recovered GetUnionParam partner gates/averaging, alongside the proven arithmetic and loss-application kernels; there is still no full game-state model, simulation loop, general save container/manager, or UI integration.

The repository contains read-only YAS, indexed-DAT, native-confirmed map-record, and mode-aware map-event inspectors with automated tests. The first map record has a documented 100 × 14-byte BASE_DATA input layout, base-type/owner semantics, five-slot faction/neutral soldier-count array with combat and suspend-save/load paths, five-slot dispatch-pool and pending-send arrays at +0x8C/+0xA0, four per-direction outgoing-army reservation masks at +0x54..+0x60, bombard transient/target fields at +0x24/+0x28, +0x2C bits 0x01/0x02 and singleTapEnd full-word -1 writer, opaque BASE_DATA +0x20 with suspend-only persistence, per-base Shield counter and combat/presentation/update lifecycle at +0x30, hit-test geometry, numeric neighbor slots, passability rules, three ItemDrop reward-code/threshold pairs, runtime attacker-state lifecycle at BASE_DATA +0x1C, and flag bits at +0x2C. The map-event tracer was corrected: the signed control byte is at dataEnd (0x91F for the 15×15 case), and 0x920 begins the following payload. The verified terminating prefix branches are now decoded: mode 0 uses groups of four, mode 1 groups of one, mode 2 groups of two, and mode 3/control-3 groups of three. All 66 terminating sections complete 256 chained signed-BE16 reads and parse event payloads to section end (548 descriptors, 12,955 nested strings). Twelve mode-3 sections with control 7 or 11 enter a native non-advancing loop whose counter remains 3. The sequential Story path advances Game +0xA7E0 through map.dat sections 1–10 and passes LoadMapData(true) on every GameStart; sections 6–9 are mode 3/control 7 or 11, so the supplied path is statically blocked at stage index 5 if this archive is used unchanged. This is a static reachability finding, not a live runtime capture. Fresh-story map.dat section 1 (control 0x05, mode 1) is decoded and has six events. EventDataInit, IsEventAppear, ConditionCheck's six numeric condition types, and the 30-byte event descriptor/nested-record wire boundaries are documented. Script::ScriptFunc's 0..42 dispatch table has been checked directly in both ARMv6 and ARMv7. In the final command range, 34 is shared advance, 35 skipGoto, 36 yesNo, 37 if, 38 goto, 39 randomGoto, 40 gameEnd, 41 shared advance, and 42 ScriptFuncEnd. Opcodes 7–14 cover inventory, entry bits, base type/soldier/owner changes, neighbor links/ArmyCarry, AI exclusion, and WarInfo selection. Opcode 18's YAS and generic effects have their completion/update and draw paths documented in both slices; generic selectors 18–23 use the missing `base_flash.png` atlas. Opcode 20 fade direction/style and drawing consumers are traced; opcode 21 flash and opcode 22 tone update/draw/release paths are documented; opcode 23 has a tested Shake waveform reference model; opcode 24 scrolls toward a state head base or explicit grid coordinate; opcodes 25 and 27 update scenario-specific visual overlays/textures. Opcodes 30–33 cover BGM and sound effects. The new `docs/ARMY_DATA_NOTES.md` traces the 30 × 0x38-byte army array, constructor/partial reset, manual and AI allocation, path segmentation/progress, directional reservations, arrival/relay/merge, and suspend persistence in ARMv6/ARMv7. Ordinary battle arithmetic, casualty allocation, and capture order are also traced in both ARM slices; Sally Base's zero/nonzero pending-send branches and army cleanup are now documented, while the Sally index's normal activation precondition is now traced. nineteen battle tests now cover both extracted GetUpParam tables, explicit ARMv6/ARMv7 profile selection, owned-base aggregation by base type and state, all three selector columns, safe rejection of invalid matching type indices, and GetUnionParam's native partner gates and equal-weight integer average. The tables differ between the executable slices; GetUnionParam's partner order, entered-state mask, ruined-state gate, per-base positive-soldier check, team-index comparison, and signed division are identical in both slices. The separate casualty-loss resolver derives direct IsUnion coalition membership and the entered-mask subset eligible for proportional loss sharing. All 78 sections of the four supplied map packs were scanned (2,628 occupied BASE_DATA records; seed types 0..6), while script opcode 9 can write an unchecked signed-byte type into BASE_DATA +0x00; the helper therefore bounds-checks its eight extracted rows. The Game RNG static seed receiver and LLDB capture points are now tied to the same Game-local `Common::Rand` object in ARMv6/ARMv7; `NativeMt19937` reproduces the Boost two-bank `0x1384`-byte state and passes 20,000-output parity plus boundary snapshot tests. Still outstanding: a live seed/state capture from the original app, exact runtime call scheduling/replay, unresolved source/player-facing labels for general-data +0x0C/+0x10, drawView callback frequency, action/process gating outside the A744 countdown, exhaustive Sally invalidation proof, and full-state captured battle fixtures. The Game +0xA7E4 selector-4 audit is now complete for the identified bulk-memory/template-fill paths: sections 8–9 of docs/GAME_A82C_INITIALIZATION_NOTES.md list the six direct stores and classify all relevant Game memcpy/fill destinations in both slices; none overlaps the selector. A hand-written or otherwise unidentified indirect alias remains only a theoretical limit. Both static-address checks resolve to the same linked Boost optional function address and are not calls or runtime gates; their original source-level rationale is not recoverable from the final binary. A complete exact-offset census found six direct Game +0xA7E4 stores in both slices—Story 0, Free 1, Tutorial 2, Epilogue 3, Network 5, and startResumeGame's asserted 0/1 argument; no direct selector-4 store exists. See section 8 of docs/GAME_A82C_INITIALIZATION_NOTES.md. The original semantic labels of general-data +0x0C/+0x10 (their 12-row static table values and all traced AI consumers are now documented in docs/GENERAL_DATA_TABLE_NOTES.md) and the original design rationale for sharing Game +0xA890 across path search and scene-transition/fade progress, drawView callback frequency, turn-state reconstruction, exhaustive Sally invalidation proof, and full-state captured battle fixtures. The compiled m_generalDat table is now fully dumped as 12×0x14-byte records and compared across both ARM slices; +0x0C/+0x10 formulas and all traced AI consumers are in docs/GENERAL_DATA_TABLE_NOTES.md, while source/player-facing names remain unknown. Section 6 of docs/GENERAL_DATA_TABLE_NOTES.md now cross-checks the UI: `GeneralParameter::active/escape/item` are separate lazy lookup maps passed to display rows, and the localized Attack/Defense/Item labels do not map directly to m_generalDat +0x0C/+0x10. ComputerInroad's accumulator is now resolved: it sums active-state garrisons at bases whose BASE_DATA +0x1C attack marker is not -1, then contributes to the difficulty-scaled Random(100) threshold for the Battle/Offense/Defense item-selection candidate in ComputerUseItem; see section 8 of docs/COMPUTER_AI_NOTES.md. Game +0xA7F0 is resolved as the Free Map level/difficulty index 0–4 (Easy through Hardest); its picker, saved unlock ceiling, TeamConfig/FreeModeData propagation and AI/cooldown/achievement consumers are documented in docs/GAME_A7F0_AUDIT.md. ComputerAvoidBomb's complete bomb-target evacuation path, entry threshold, nearest eligible direction, troop allocation and duplicate dispatch-pool debit are now documented in docs/COMPUTER_AVOID_BOMB_NOTES.md; both ARM slices agree. ComputerSendArmy's ordinary candidate collection, route selection, exact divide-by-five Random bound, draw-before-reservation ordering and single dispatch-pool debit are documented in docs/COMPUTER_SEND_ARMY_NOTES.md. Game +0xA890 is no longer an unresolved AI comparator: GetBasePath writes its path-distance metric +1, then ComputerSendArmy chooses the smallest eligible metric with strict tie retention; the same word is reused by scene-transition/fade progress. See docs/GAME_A890_SHARED_FIELD_NOTES.md. `ComputerRetreat` is now reconstructed in docs/COMPUTER_AI_NOTES.md: its per-owned-base Random(200) gate, source under-attack/negative-GetBaseSolPow test, friendly/union destination ranking, leave-one-behind army allocation, and SetArmyMove handoff are verified in ARMv6/ARMv7. Correction: +0xA82C is restored by suspendLoad; suspendSave serializes it as integer vector entry 29, and suspendLoad reconstructs its destination as Game + (0xA744 + 0xE8) in both ARM slices. Its fresh-start read path is now narrowed: `initState(int)` invokes SetFreeItem for each state only when `Game +0xA7E4` selector is 1 or 4; selector 0 (fresh Story path) uses StoryStageData instead. For selector 1, the initial value is no longer unknown: StageConfig `getDispInitItem` returns 0/4/5 for map IDs 11/18/31 (or StageConfig fallback 2), then TeamConfig::gameStart's distinct `getInitItem` returns 0/3/0 and may overwrite FreeModeData +0x08 before startFreeGame copies it to Game +0xA82C. The +0xA82C selector-4 switch case remains without a direct writer: section 8 of docs/GAME_A82C_INITIALIZATION_NOTES.md lists all six exact-offset stores in each slice (Story=0, Free=1, Tutorial=2, Epilogue=3, Network=5, Resume argument 0/1). Only an alias-based or bulk write remains theoretically possible. Section 8 of docs/GAME_A82C_INITIALIZATION_NOTES.md completes the exact-offset writer census: six direct Game +0xA7E4 stores in both slices (Story=0, Free=1, Tutorial=2, Epilogue=3, Network=5, Resume argument 0/1). There is no direct selector-4 store; only an alias-based/bulk write remains theoretically possible. The suspend pre-read is now explained structurally: Manager switches to a newly allocated Game object, whose constructor's explicit fills omit +0xA82C, then suspendLoad calls GameStart/SetFreeItem before restoring saved vector entry 29. The concrete allocator-provided value is unknown and must not be modeled as zero or as the saved value. The item inventory/selection path is now reconstructed in docs/ITEM_SELECTION_NOTES.md: getPlayerItemList copies the five STATE_DATA slots, ItemSelect maps compact display indices back to raw slots, and both UI entry paths bind the same IsItemUse(itemID,activeState,selectedBase) predicate that ComputerUseItem also calls. All category-specific availability gates are documented, including the 100-base active Teleporter dispatch-pool scan versus the non-active selected-base soldier-count check. Selection completion is distinct from application; ordinary choices enter ItemUsed, while Teleporter has a special process-15/16 Sally dialog path. The full ItemUsed → UseItem → Teleporter effect → temporary ARMY_DATA arrival path is now reconstructed in docs/ITEM_APPLICATION_NOTES.md: ItemUsed completes after 31 update passes, inventory clearing depends on +0xABBC/active-state conditions, IsTeleport distinguishes friendly and neutral destinations, and teleportArmyArrival resolves the temporary army through AddSoldier or SetBattle before resetting +0xABBC. The item dialog/completion trace is now in docs/ITEM_DIALOG_NOTES.md: Game +0xA880 is the ItemDrop free-slot versus inventory-replacement flag driving dialog modes 3/4/5; Game +0x4788 is ItemEffect subobject +0x70 and is set only when outbound Teleporter YAS animation 13 ends; process 15/16 TextWindow modes 8/9 are dismiss-only prompts, with only process 16 entering IsTeleport destination selection. The exact localized system-text keys/wording remain unknown. The remaining UIKit input work is narrowed to child-object internal behavior rather than identity: constructor calls now identify every generic child target (IntroductionText, ItemSelect, ItemUsed, Menu, Result, GameOver, BaseSelectInfo, Ending, Congraturation, and MapView), and the Begin/Move/End/Cancel process routes are recorded separately in docs/INPUT_DISPATCH_NOTES.md. Native output-call audit is in docs/NATIVE_LOGGING_AUDIT.md: both ARM slices contain 102 direct NSLog sites across 64 functions and one fprintf in __alutSetError; no direct printf/puts sites were found. Game/Menu childTouch wrappers log null child targets but still proceed to vtable dispatch, so those logs are diagnostics rather than recovery. UIKit coordinate semantics are now resolved in docs/INPUT_DISPATCH_NOTES.md: Began and Moved forward current then previous EAGLView-local points; each Moved vector entry is one touch's pair; Ended queries both selectors but forwards current twice. The pair is consumed as current/previous by Game::scroll and Game::pinch. The native UIKit → EAGLView → Manager → Scene::Game touch path, process 9/15 admission, manual send arrow/destination routing, troop rechecks, adaptive FPS-derived double-tap threshold, deferred single/double-tap path, stationary long-press requirement, and process-specific child dispatch tables are documented in docs/INPUT_DISPATCH_NOTES.md. Correction: Game::touchCancel returns after its own transient cleanup for processes 9/15 and dispatches childTouchCancel only for other processes; neither route calls cancelArmy or clears the Sally provisional-send state. `touchBegin` initializes the hold counter on valid head-base/gauge presses, while any accepted `touchMove` unconditionally cancels it; longTap therefore requires a stationary press even when gauge dragging can continue separately. ComputerInroad's source/direction score, dynamic Random bound, amount clamp, and duplicate dispatch-pool debit are now documented in docs/COMPUTER_AI_NOTES.md; the duplicate debit is confirmed in both ARM slices and is recorded as native behavior, not labeled a bug.  Logical turn-end actions are now documented in docs/GAME_TURN_END_ACTIONS_NOTES.md: the Bomb countdown/animation and Field HQ reinforcement path, the selector-0 HQ reinforcement formula with +50% per active type-6 Gold Mine, Fort type 5 → 1 after five logical turns, and Gold Mine type 6 → 7 after three. Both ARMv6 and ARMv7 agree. The type-7 visual/source-level label remains unknown. No game code has been ported and no desktop or Android build exists yet.

- STATE_DATA +0x10 is now identified as the Field HQ target-base index from the original ExplainItem.strings and Item.strings descriptions: UseItem() category 8 stores the selected BASE_DATA index from Game +0xA888 and writes the duration to STATE_DATA +0x3C[8] (effective record offset +0x5C). Item IDs 8/18/28 are Field HQ / Field HQA / Field HQS, with native durations of 3/4/5 turns. Each turn, turnEnd() applies the HQ troop increase to both this target and the primary head base, decrements the timer, then clears the target at zero. Losing ownership clears it early; SetNewHead() promotes it if it becomes the sole remaining head candidate. Ordinary StorySlot save/load does not copy the target or its +0x5C[8] duration; the full suspend snapshot does preserve the complete STATE_DATA records. The other item-duration slots remain unresolved.

- The ten entries at STATE_DATA +0x3C..+0x63 are now mapped against Item.strings and native code: 0 Speed-up, 1 Battle, 2 Offense, 3 Defense, and 4 Hold are generic effect counters; 7 Bomb and 8 Field HQ are turn counters handled by turnEnd(); Shield stores its timer in BASE_DATA +0x30; Teleporter and Draft are immediate; active STATE_DATA timer semantics for slots 5/6/9 are not present in the current item path. The separate STATE_DATA +0x84..+0xAB array is now decoded as ten per-faction item-use counters indexed by itemID % 10. Free Map achievement checks use Teleporter <= 1, Speed-up <= 2, and total item use == 0. The constructor zero-fills the array; suspendSave/load round-trips it, while the ordinary StorySlot copy does not. ARMv6 and ARMv7 agree. The native Object::Item macro expansion and nominal duration scale are now documented in docs/ITEM_MACRO_EXPANSION_NOTES.md: category variants display 20/30/40 seconds for Speed-up/Battle/Offense/Defense, 15/20/25 for Hold, and 30/40/50 for Shield. These match the process-9 counter additions at 30 updates per displayed second; actual runtime update cadence remains unverified.

- Bomb's remaining two per-faction words are now identified: STATE_DATA +0x08 is the pending Bomb target BASE_DATA index, and +0x0C stores the item variant 0/1/2 (Bomb/BombA/BombS), not a literal percentage. UseItem() initializes them with the three-turn counter at +0x3C[7]. turnEnd() changes that counter to -1 at expiry and starts BombAnimation; updateBombItem() resolves troop/army values and clears +0x08 and the timer to -1/0. The English [rate] macro is now traced through getMacro/getAfter/replaceMacro: Bomb/BombA/BombS display 1/2, 1/4, and 1 (remaining troops). updateBombItem() removes floor(n/2), floor(3n/4), or n for nonnegative n, then applies the shared integer amount through the ordered five-slot/army update with an owner-slot n-1 clamp; this is not five independent percentage multiplications. ARMv6 and ARMv7 reduction instructions match.

- The remaining constructor-known STATE_DATA words +0x14/+0x18/+0x1C/+0x20 now have bounded meanings: +0x14 is the faction general/character ID loaded from StoryStageData and returned by Game::getGeneral(); +0x18 is the AI-selected inventory slot override (GetItemIndex honors it, then ComputerUseItem clears it); +0x1C is the AI-selected item target BASE_DATA index (Teleporter source); +0x20 is the AI Teleporter destination BASE_DATA index validated by IsTeleport(). These are not item timers. Full writer/consumer addresses and the separate BASE_DATA +0x20 caution are in MAP_RECORD_NOTES.md.

- STATE_DATA +0x00 is now identified as `teamIndex`: the constructor initializes it to 0; `Game::initState(int)` assigns the state index in modes 0, 2, and 3; and map control bit 0x04 can override all four values from unsigned section bytes 7–10. `Game::IsUnion()` compares the values for distinct, non--1 state slots; WarInfo uses equality for union counts and shared colors, and script expression selector 3 exposes the value. The same logic is present in ARMv6 and ARMv7. This is separate from BASE_DATA +0x04 owner_state_index.

## Stage breakdown

| Stage | Status | Evidence / exit condition |
|---|---|---|
| 0. Archive and executable inventory | Complete | Archive inventory, executable hash, Info.plist, Mach-O architectures, linked frameworks |
| 1. Binary symbol and code map | Initial pass complete; YAS draw and first DAT map-record paths traced | YAS ARMv6/ARMv7 paths compared; ARMv7 ReadBuffPackData, MapData::readPackData, SetRegulation control flow, and LoadMapData scan traced |
| 2. Resource format recovery | YAS format recovered; indexed-DAT outer parser and portable C++ indexed-DAT view owning FreeMapResource file loader, and native-confirmed Free Map section parser complete; first map-record and stage.dat payloads partially recovered | YAS: 87/87; four indexed DATs pass; first-record BASE_DATA and cursor path documented with the unresolved bounds discrepancy; stage.dat's first 180 bytes are decoded as 10 × 18 signed values and expanded to 10 × 72 runtime rows; its 240-byte tail remains opaque |
| 3. Game-state reconstruction | Initial native traces in progress; army movement, ordinary combat, and Sally Base settlement branches traced; rule primitives have deterministic coverage | ARMv6/ARMv7 agree on combat arithmetic, base-slot loss allocation, standard capture, Sally zero/nonzero pending branches, and ArmyInit's partial reset. The normal Sally activation path checks GetFreeArmy's -1 result before enabling +0xA698; stale +0xABB8 values can remain after deactivation. eighteen C++ tests cover N, caps, modifiers, chances, MT engine order, soldier/dispatch allocation and safeguards, both slice-specific GetUpParam tables and owned-base aggregation, plus GetUnionParam partner gates and averaging. RNG object ownership is now mapped: six translation-unit-local Common::Rand objects have separate time(0) initializers, and all 20 direct Scene::Game call sites share the Game-local engine. The caller-level bounds and gates for all 20 Game-local sites, GameStart/LoadMapData start-time calls, and GamePlay internal order have been documented. updateGamePlay calls BattleFunc/DamageCalculate before updateComputer, then TurnEndFunc, SetGameEnd, and BombardFunc. TurnEndFunc only calls turnEnd when its countdown reaches zero; turnEndBombard can perform multiple GetBombardTarget calls for type-4 bases. The complete logical turnEnd order is now in docs/GAME_TURN_END_ACTIONS_NOTES.md: an entered-state loop handles Bomb and Field HQ only when Game +0xA850 == -1; after it, turnEndBombard, turnEndFort and turnEndGoldMine run unconditionally in that order. The Game +0xA744 update-pass countdown and logical turn boundary are now documented in docs/GAME_TURN_STATE_NOTES.md: GameStart seeds it from its bool argument; TurnEndFunc decrements it once per reached process-9 GamePlay pass, calls turnEnd only when the post-decrement value is exactly zero, and rolls values <=-7 to 400. From a fresh local GameStart(false) value of 0, the first turnEnd occurs on invocation 407; later boundaries are 407 TurnEndFunc invocations apart if none are skipped. This is a pass count, not a time unit. The HUD linkage is now directly verified in docs/GAME_TURN_STATE_NOTES.md: TimerEffect is embedded at Game +0xA6D4, its draw method reads this +0x70 (= Game +0xA744) for the segmented progress graphic, and DrawPlayInfo passes Game +0xA7F8 to drawTurn. GameStart seeds both A744 and A7F8 from its bool argument; turnEnd increments A7F8, so it is the displayed turn counter. This confirms visual use of A744 but does not convert it to seconds. ComputerMoveHead/ComputerAvoidBomb use the corrected gate 1 + 10*(5 - Game+A7F0), producing 51/41/31/21/11 for difficulty 0–4; the earlier factor-9 note was wrong. The static Game-local MT state is not in the inspected Story/suspend payloads and is not reset by GameStart/retry. The Game +0xA7E4 selector-4 audit is complete for all identified direct and bulk-memory/template-fill writers: six direct stores only in both slices, and no Game memcpy or fill destination intersects the selector. No such writer was identified in mode-entry, constructor, GameStart, initState, LoadMapData or suspend paths; an arbitrary unrecognized hand-written alias remains a theoretical whole-binary limit. StageConfig and TeamConfig both load and compare the nonzero address of `boost::optional_detail::optional_base<int>::is_initialized() const` without calling it. This is a redundant static function-address comparison, not a runtime condition; the original C++ source spelling/design reason cannot be recovered from the linked binary. The detailed exact-offset and destination-range evidence is in sections 8–9 of docs/GAME_A82C_INITIALIZATION_NOTES.md. Other open areas include drawView callback frequency, internal child-control presentation details, the exact localized wording of the process-15/16 Teleporter prompts, exact runtime-state replay, the player-facing names of general-data +0x0C/+0x10 (the raw table and formulas are in docs/GENERAL_DATA_TABLE_NOTES.md) and the original source-level rationale for sharing Game +0xA890 across path search and scene-transition/fade progress, turn-state/event behavior outside the now-documented Game +0xA744 countdown, exhaustive Sally invalidation proof, and captured battle fixtures. The ComputerInroad/ComputerRetreat, ComputerSendArmy, GetImportantBase and ComputerAvoidBomb algorithms are now fully documented in docs/COMPUTER_AI_NOTES.md, docs/COMPUTER_SEND_ARMY_NOTES.md, docs/GET_IMPORTANT_BASE_NOTES.md and docs/COMPUTER_AVOID_BOMB_NOTES.md respectively. ItemSelect's availability logic is in docs/ITEM_SELECTION_NOTES.md; ItemUsed/UseItem/Teleporter application and arrival are now in docs/ITEM_APPLICATION_NOTES.md. The child-control identities and phase routes are now resolved from the Game constructor and per-callback switch tables in docs/INPUT_DISPATCH_NOTES.md. The matching NSLog guards and null-target fallthrough are checked in docs/NATIVE_LOGGING_AUDIT.md. Adaptive FPS-derived double-tap threshold, deferred single/double-tap behavior, process 6/9/15/16 expiry handlers, longTap head-base/gauge branches, exact UIKit CGPoint selector identities and ordering, per-touch vector pair shape, and Ended's duplicate-current forwarding are now documented in docs/INPUT_DISPATCH_NOTES.md. The outer render → Manager → Scene::Game::update → GameScene process table is in docs/GAME_UPDATE_DISPATCH_NOTES.md. ComputerInroad's recovered route scoring and dynamic RNG bound are in docs/COMPUTER_AI_NOTES.md. |
| 4. Portable core | Free Map progression/resource primitives plus a standalone battle arithmetic reference layer; integrated game simulation not started | The Free Map/resource components have 41 native tests. `core/battle/battle_math.hpp` adds native-derived arithmetic and stateful loss-application kernels with eighteen synthetic C++ tests, bringing the suite to 59. This is not a full Game model, turn loop, general save container/manager, or UI integration |
| 5. Windows application (Win32/x86 + x64) | In progress | Earlier x64 shell build passed; new MSVC Win32/x86 + x64 matrix is pending; playable scene, full gameplay loop, rendering and live playthrough remain open |
| 6. Android application | Not started — second target | Android 5.0/API 21 minimum; required ARMv7 `armeabi-v7a` + ARM64 `arm64-v8a`; SDK 36+ / NDK r28c+ current SDL3 toolchain; Activity/lifecycle, touch input, storage and packaging remain open |
| 7. Linux application | Not started — third target | Linux application build and packaging after Android; headless CI alone does not satisfy this target |
| 8. Parity and release | Not started | Scenario-based comparison against original behavior and packaged builds |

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
- stage.dat is a separate 420-byte file and does not use this indexed-container header. `StoryStageData::load()` reads its first 180 bytes as ten 18-byte signed records and expands them to 720 bytes of runtime records; the remaining 240 bytes are not consumed by that method. See STAGE_DATA_NOTES.md. `SaveData::NewStage` is a 40-entry Free Map notification array persisted as a 168-byte `NSData` value in `NSUserDefaults` under key `new_stage.dat`; it is not a missing bundle resource. ARMv6/ARMv7 load/save and the principal unlock/acknowledgement callers are documented in `NEW_STAGE_DATA_NOTES.md`. The Free Map campaign catalog-release chain is traced from the four initial AddScenario maps through the pairwise first-clear ladder. Important correction: the final `releasePurchaseMap()` methods set Stage/NewStage for all 18 former-IAP entries, but this only exposes their catalog cards; `Free::initMapState()` builds a separate purchase vector from the IAP receipt flags, and `Free::mapSelectFadeIn()` still routes unpaid selections into `BuyMap`. The IAP object has two 9-entry flag arrays; its first array records product completions. A free progressive replacement for the nine paywalled pairs is specified in `FREE_MAP_UNLOCK_NOTES.md`. Native first-clear order is verified in both slices: `Result::show()` calls `reserveMedal()` and then `reserveAddFreeMap()`; the former commits the first-clear byte before setting the new-clear gate, and the step predicates require the current map to belong to the tested group while all other members are already cleared. For migration, legacy Stage bits 22–39 must be recomputed because old `releasePurchaseMap()` set all of them at once. The supplied app bundle also contains `freemap.dat` with all 40 nonempty scenario sections, including all 18 IDs paired with the nine IAP products; MapData reads this file through the local bundle-path loader, while StoreKit handles product/payment state rather than map-content downloads. The 40-entry `FreeMaps` permutation is now decoded in both slices, mapping visual list positions to actual map IDs; `getStageNo(page,slot)` uses six slots per page, and the MapInfo descriptions and thumbnail numbers are cross-referenced in the same note.
- Free Map map-ID dataflow is now traced from the menu's getStageNo(page, slot) result through StageConfig, TeamConfig::FreeModeData, and Game +0xA7E0 to MapData +0x04; the value is used unchanged as the freemap.dat section index. The C++ non-owning reader and actual-ID resolver are in core/resources/indexed_dat.hpp, with six native test groups in tests/cpp/test_indexed_dat.cpp. The C++ reader also parsed the supplied 329,995-byte freemap.dat successfully: 40 nonempty sections, 0xA8 header, and valid bounds through the final file byte.
- `core/resources/free_map_resource.hpp` adds a move-only C++17 `FreeMapResource`: it reads a path into an owned byte vector, validates the indexed DAT and exact 40-section Free Map count, then exposes actual-ID section views. Failed reloads leave it unloaded; moves rebind the index view to the moved buffer. The component passed six native test groups in CI and was compiled/run against the supplied original `freemap.dat` (329,995 bytes; 40 sections; total section payload 329,827 bytes; section 31 is 8,690 bytes, section 39 is 7,260 bytes).
- core/resources/free_map_section.hpp projects the native Free Map section's fixed prefix, 100 × 14-byte BASE_DATA input records, raw trailing extents, two skipped opaque spans, and mode byte. It was run against all 40 original freemap.dat sections. Across them it parsed 1,478 occupied records, 3,560 neighbor links (64 to currently empty target slots; none out of range), and all 5,912 directional passability slots. Five native C++ test groups cover field offsets and bounds.
- The four signed Free Map prefix bytes at section offsets 25–28 are now traced into STATE_DATA[0..3] +0x04, the per-faction head-base index. GameStart() resets four Game-owned records, LoadMapData() copies them to a MapData mirror, fills these four indices from the map, rebuilds eight per-type base counters, then copies the 688-byte state array back. GameSceneInit() seeds Game +0xA624 from faction 0; updateItemCursor() consumes it as a BASE_DATA index. selectPlayerHeadBase() and longTap() update the same per-faction field. Across the 40 bundled Free Map sections, 51/160 seeds are set and all 51 point to occupied BASE_DATA records. Remaining STATE_DATA fields stay partially unknown.
- The first map DAT record starts with ASCII '1'; MapData::LoadMapData directly consumes section offsets 15 and 25–30, calls SetRegulation, and optionally scans 33 rows × 42 bytes from section offset 31 to 0x588.
- The loader then reads 100 sequential 14-byte BASE_DATA records from [0x1F, 0x597), expands them to 0xB4-byte in-memory records, and computes a 10 × 10 matrix index. Gameplay consumers confirm byte 0 is the base-type index/empty sentinel, byte 1 is the owner-state index (−1 = neutral), bytes 3–6 are numeric neighbor-base references in slots 0..3, byte 7 contains four directional passability rules, and derived coordinates are origins of 128×128 hit-test rectangles. GetChain validates references to occupied bases and returns the matching numeric slot. The five signed 32-bit soldier-count slots at +0x08..+0x18 are owner-indexed (0..3, with slot 4 selected for owner -1); input byte 2 seeds only slot 4. AddSoldier, SetBattle, ArmyArrival, the script setter, and DamageCalculate are traced as update paths, and suspendSave/load round-trips the five slots for all 100 records in both ARMv6 and ARMv7. See MAP_RECORD_NOTES.md. The two following five-int arrays at +0x8C..+0x9C and +0xA0..+0xB0 are also mapped: the first is the per-state dispatch pool, the second is the pending send-gauge amount. Gauge selection partitions the pool into the remaining base garrison and ARMY_DATA troops; commit/cancel, arrival, battle damage, AddSoldier, and Bomb paths maintain the values. Both arrays are part of the full suspend snapshot. ARMv6/ARMv7 agree; detailed addresses and the neutral-slot caution are in MAP_RECORD_NOTES.md. The preceding four words +0x54/+0x58/+0x5C/+0x60 are mapped as direction-indexed outgoing-army reservation masks: SetArmyMove sets the owner bit for the selected direction; ArmyArrival clears it on segment completion; ArmyCarry has whole-mask cleanup branches. IsTroops and AI route selection read the masks. All four are zero-initialized by MapData::LoadMapData and included in the full suspend snapshot. ARMv6/ARMv7 agree; details are in MAP_RECORD_NOTES.md. BASE_DATA +0x24 is a turnEndBombard-only increment/check/reset field (normal initialized cycle 0→1→0; exact design intent is not identified). +0x28 is a pending selected bombard target BASE_DATA index: map loading sets -1, turnEndBombard stores GetBombardTarget(), and BombardFunc consumes then resets it to -1. Both are included in the full suspend snapshot. ARMv6/ARMv7 agree; details and exact addresses are in MAP_RECORD_NOTES.md. BASE_DATA +0x2C has two separately interpreted bits: bit 0x01 is the ItemDrop one-shot guard; bit 0x02 is set/cleared by Script::forbiddenScript and read by ComputerInroad as an AI candidate exclusion. A separate singleTapEnd army-dispatch branch writes the whole word to -1 after debiting the source base's soldier slot, so both known bits and all unknown bits become set there. Direct +0x2C references were classified in both ARM slices; no third independent bit predicate was found. The full suspend snapshot preserves the raw word. A fresh StorySlot persistence audit confirms that no BASE_DATA record, including +0x20 and +0x2C, is included in the ordinary story save; only the full suspend snapshot preserves the raw word. BASE_DATA +0x30 stores the per-base Shield counter: UseItem adds 900/1200/1500 by tier, capped at 1800; TurnEndFunc decrements it once per updateGamePlay invocation and clamps at zero; getShieldPositions uses positive values for the active effect list; SetBaseUser clears it on ownership change; BattleFunc checks it in a separate enemy non-union army-progress branch. The raw timer is part of the full suspend snapshot, but ordinary StorySlot persistence is not established. The displayed-seconds conversion and exact user-facing effect of BattleFunc's branch remain open; ARMv6/ARMv7 agree. See MAP_RECORD_NOTES.md.
- ItemDrop() consumes three reward-code/threshold pairs at BASE_DATA +0x64..+0x78, uses Random(255), and selects the first threshold greater than the random result. BASE_DATA +0x1C is now decoded as the transient attacking STATE_DATA index: MapData loads it as -1, SetBattle assigns the arriving army's owner, battle-power calculations and ArmyArrival read it, and capture uses it for ItemDrop/EventCheck before transferring the base to that state and clearing it.
- The first record tail contains two 15×15-sized opaque spans, then a signed parser-control byte at 0x91F; 0x920 is the start of the following payload. Its low two bits select the parser branch. Modes 0–2 and the terminating mode-3/control-3 case are decoded. All 66 terminating sections complete the prefix and 256 chained signed-BE16 reads, then parse event payloads to section end. The 12 mode-3/control-7-or-11 sections cannot reach the cursor table because the native loop counter stalls at 3. See docs/MAP_EVENT_NOTES.md.
- Audio implementation symbols include ipl::BackGroundMusic and ipl::SoundEffect.
- Texture implementation symbols include ipl::Texture::loadPvr and ipl::PVRLoader.

## Next bounded task

All command slots 0–42 now have a native dispatch classification and the final control handlers are documented: opcode 40 stores the Game end-result/winner-present value and clears the script stack; opcode 41 uses the shared cursor-advance path; opcode 42 ends the event script and can restore a saved parent script. BASE_DATA +0x2C is confirmed as a runtime bitfield: bit 0x01 guards ItemDrop against repeat execution; opcode 13 toggles bit 0x02, which ComputerInroad uses to exclude a neighboring base from computer-player inroad selection. MapData::readPackData has a confirmed selector switch 0–5: selectors 1 and 5 share a resource path; selectors 2–4 use fixed sections 10, 11, and 12; all call ReadBuffPackData mode 0. Five ReadResourceData call sites now map to three bundle resource names: selectors 0, 2, and 4 use `map.dat`; selectors 1 and 5 share `freemap.dat`; selector 3 uses no-extension `MapInfo` and section 11. The trimmed archive lacks standalone `MapInfo`; `English.lproj/MapInfo.strings` is a separate 40-entry binary plist. The ARMv7 call-site audit found no second reader for the skipped 15×15 spans or opaque DAT tails. Runtime dataflow now shows that a fresh story sets `Game +0xA7E0 = 0`, `GameStart` calls `LoadMapData(true)`, and the sole readPackData call uses selector 0 with that zero-based value as the `map.dat` section index. Fresh-story startup selects map.dat section 1, whose corrected post-span control byte is 0x05 (mode 1). The old cursor result that claimed an out-of-bounds fourth read was based on the incorrect 0x920 mode-byte assumption and is withdrawn. Mode-1 cursor traversal must be decoded before making any claim about fresh-story event count or bounds. Opcode 29 is also a direct command-index advance path. ShakeFunc waveform selector 0 is decoded from the actual ARMv6/ARMv7 branch arithmetic into separate X/Y reference curves; the second-quarter truncation order and X-to-Y temporary store are tested. Its +178 counter is a 31-bit tick; command byte +9 is stored at Script +0x174 but has no direct load in either retained Script slice (no consumer is proven). The four scenario-30 mapFill key pairs and their source/destination CGRect values are decoded and cross-checked in ARMv6/ARMv7; their game-facing names remain unresolved. Fade rendering is now traced through DrawEventCtrl/drawFade/drawSpecialFade: +1 is direction, +2 is drawing style 0–3, style 0 is a full-screen RGB fade, and styles 1–3 are numeric rectangle-pattern paths; the draw order is tone → fade → flash. Flash/tone update cadence is tied to EventCtrl calls as documented; the visual names of the six generic effect selectors remain unknown because their `base_flash.png` atlas is absent from the reduced archive. The full state-18 update/release path is traced: YAS animation completion or the generic cursor-marker path releases the completion gate; the latter uses the modulo-10 visibility toggle, clears its marker vector after the 61st update call, and has a verified render gate in both ARMv6/ARMv7. The six generic selectors 18–23 map to six 128×128 atlas cells. The secondary SetBaseUser overload is now decoded as an adapter from flat BASE_DATA index to 10×10 matrix coordinates; the core three-argument method remains the ownership implementation. The runtime lifecycle of BASE_DATA +0x1C is resolved as the active attacking-state index. BASE_DATA +0x20 is separately traced: constructor/SetBattle/DamageCalculate write zero; suspendSave preserves it in the full 100×0xB4 snapshot and suspendLoad restores it; no gameplay read from a BASE_DATA pointer +0x20 is proven, so it remains an opaque raw word. Other opaque BASE_DATA offsets still need separate reader/writer traces. The fresh-story caller/provenance audit is complete: startStoryGame() initializes selector and section index to zero, its fresh path skips loadSaveData(), initState() only reads the section index, and LoadMapData() transfers selector 0 / index 0 unchanged to map.dat section 0. ReadBuffPackData() extracts the exact [0x3C, 0x1699) section. The negative fourth cursor remains unexplained; preserve bounds checks and do not infer a runtime crash or patch the parser. ARMv6 and ARMv7 use the same signed-BE16 recurrence, and all three supplied scenario-map first sections share the same first three cursor values. Keep the bounds-checked rejection; do not infer a runtime crash or patch the parser without new evidence. The separate `stage.dat` prefix is now validated by `tools/inspect_stage_data.py`; its 240-byte tail is preserved as opaque data, and the separate `SaveData::NewStage` preference persistence is decoded in `NEW_STAGE_DATA_NOTES.md`.


**Next native gameplay checkpoint:** keep general-data +0x0C/+0x10 as raw fields unless new native consumer or resource evidence directly establishes stronger names; section 6 of docs/GENERAL_DATA_TABLE_NOTES.md confirms that `GeneralParameter::active/escape/item` and the Attack/Defense/Item display labels come from separate lookup maps, not m_generalDat. The Game +0xA744 countdown, logical turn boundary and HUD rendering linkage are now resolved in [GAME_TURN_STATE_NOTES.md](GAME_TURN_STATE_NOTES.md): TimerEffect reads A744 through its subobject +0x70 for progress drawing, while DrawPlayInfo passes A7F8 to drawTurn and turnEnd increments A7F8. This proves display consumption but not a seconds conversion. The ComputerMoveHead/ComputerAvoidBomb gate is corrected to factor 10 and values 51/41/31/21/11. Continue with exact Game-local MT seed/state capture, remaining turn/event logic beyond +0xA744, exhaustive Sally invalidation and full-state native battle fixtures. Resume ordering in docs/BATTLE_RNG_STREAM_NOTES.md remains explicit: scene ID 4 creates a new Game object, whose allocator-provided +0xA82C is read by GameStart/SetFreeItem before saved vector entry 29 is restored. The selector-4 writer audit is no longer active; sections 8–9 of [GAME_A82C_INITIALIZATION_NOTES.md](GAME_A82C_INITIALIZATION_NOTES.md) cover identified direct and bulk/fill destinations. The Boost optional function-address check has no recoverable source-level rationale in the linked executable.

## Session handoff checklist

At the beginning of a resumed session:

1. Read this file, SOURCE_MATERIALS.md, PORTABILITY_AUDIT.md, YAS_FORMAT_NOTES.md, DAT_FORMAT_NOTES.md, MAP_RECORD_NOTES.md, MAP_EVENT_NOTES.md, and ROADMAP.md.
2. Check the current repository branch, latest commit, open issues/PRs, and CI status.
3. State overall port status and each stage status.
4. Continue only from the next bounded checkpoint; do not repeat completed inventory work unless new evidence contradicts it.


The native battle-resolution pass is documented in `docs/BATTLE_RESOLUTION_NOTES.md`. Sally's pending-send comparison is `!= 0`, not `> 0`: nonzero transfers the raw word to the base soldier/dispatch slots and skips ordinary capture events; zero runs ArmyInit/Game cleanup and then continues through ordinary capture. The temporary army count contributes to N, but casualty stores target BASE_DATA soldier/dispatch slots, not ARMY_DATA +0x08. The normal manual activation calls GetFreeArmy and rejects -1 before setting +0xA698, the gate used by IsSallyBase; ArmyInit itself does not clear +0xABB8, so a stale integer can remain after deactivation. nineteen tests in `core/battle/battle_math.hpp` / `tests/cpp/test_battle_math.cpp` cover N, modifiers, integer chances, explicit MT engine order, soldier/dispatch loss application, both slice-specific GetUpParam tables with owned-base aggregation, and GetUnionParam's native entered/ruin/soldier/team gates plus integer averaging. The exact execution sequence of Game-local RNG calls and runtime MT-state replay, exhaustive Sally invalidation, and complete DamageCalculate/full-state captured battle fixtures remain open. The meaning and scoring use of Game +0xA808 are now resolved in `docs/BATTLE_RESOLUTION_NOTES.md`, section 18. The six per-translation-unit RNG objects and direct caller map are recorded in docs/BATTLE_RNG_STREAM_NOTES.md.


## Current RNG checkpoint — 2026-12-09

The Game-local MT19937 is now mapped from process startup through its native state representation. In ARMv7, the Game initializer calls `time(0)` and passes its result by reference to Boost seed at `0x4FBAC`, with receiver `0x104EF0`; in ARMv6, the matching call is `0x50ED0`, receiver `0x106EF0`. Both receivers match the Game-local `Common::Rand` BSS symbol and the direct Game call sites.

The original Boost object is two 624-word banks plus an index at +`0x1380`, total `0x1384` bytes. The exact register capture recipe and bank alternation are in [BATTLE_RNG_STREAM_NOTES.md](BATTLE_RNG_STREAM_NOTES.md). The portable reference implementation is [native_mt19937.hpp](../core/battle/native_mt19937.hpp); [test_native_mt19937.cpp](../tests/cpp/test_native_mt19937.cpp) checks the canonical seed-5489 sequence, 20,000 consecutive outputs against `std::mt19937`, boundary snapshots/restores, invalid-index rejection, battle-helper compatibility and reseeding.

**Not yet captured:** no original-process LLDB session, time-derived runtime seed, or live `0x1384`-byte battle-boundary dump has been obtained. Seed 5489 remains a deterministic regression fixture, not a native-game observation. CI builds and runs the reference tests; it does not build a complete game executable.

## Turn-end EventCheck clarification — 2026-12-09

The exact ARMv6/ARMv7 call from `turnEnd()` is `EventCheck(4,1,0,0)` before incrementing `Game +0xA7F8`. It searches for an appearing type-4 event with descriptor byte +18 = 1, then applies Extra Event selector 1: the signed BE16 at descriptor +19..+20 must equal the pre-increment turn count (`Game +0xA7F8`), except sentinel `0x270F`, which passes unconditionally. A successful event is placed in the Script reservation queue only when there is no winner; the event body is not executed inline by turnEnd. The complete adapter/search/dispatch/queue trace is in [MAP_EVENT_NOTES.md](MAP_EVENT_NOTES.md), and the ordered caller is in [GAME_TURN_END_ACTIONS_NOTES.md](GAME_TURN_END_ACTIONS_NOTES.md). A concrete bundled match is now verified in fixed map.dat selector-2 section 11 (zero-based index 10), event index 5: type 4, immediate appearance, byte +18 = 1, signed BE16 +19..+20 = 0. It matches at displayed turn count zero when no winner exists; see the bundled event checkpoint below.


## Turn-end event scheduling — 2026-12-09

The turn-end EventCheck(4,1,0,0) path is now traced through ReserveScript, EventCtrl, ScriptFunc, ScriptFuncEnd, and isRun in ARMv6/ARMv7. A matching event becomes active immediately if Script is idle or waits in the 16-slot queue behind an active event. EventCtrl runs before the GameScene active-script gate; an event reserved during process-9 updateGamePlay() does not run inline and cannot block that already-entered pass, but it blocks subsequent ordinary process dispatch on the next scene update while active. This also pauses later process-9 TurnEndFunc() countdown decrements; process 20 is the explicit exception. A concrete section-11 descriptor matching the turnEnd selector-1 predicate is now documented; selector-2 resource runtime reachability remains separate and has not been live-captured. Details: docs/MAP_EVENT_NOTES.md, docs/GAME_UPDATE_DISPATCH_NOTES.md, and docs/GAME_TURN_END_ACTIONS_NOTES.md.

## Script stepping refinement — 2026-12-09

ScriptFunc command stepping is now traced in ARMv6/ARMv7. A handler returning zero completes synchronously and allows the dispatcher to advance through further commands in the same EventCtrl call; a nonzero handler result yields until a later update. The wait command advances the command cursor, sets state 28, and stores twice its first argument byte as a wait counter; the wait helper decrements this on subsequent update calls and releases state at <= 0. Other explicit state gates (0, 18, 24, 36 and 29) are recorded without assigning unproven semantics. The per-event command limit triggers ScriptFuncEnd and queue promotion. This refines the previously documented variable process-9 pause; no actual event duration is known because no nonzero event table has been confirmed in the supplied completed examples.

## Hold item application and duration

See `docs/GAME_HOLD_ITEM_LIFECYCLE_NOTES.md` for the ARMv6/ARMv7 trace. Hold item IDs 4/14/24 add 450/600/750 to timer slot `STATE_DATA +0x3C[4]` for factions hostile to the selected faction (excluding its union allies), saturating at 900. `TurnEndFunc()` decrements each positive slot once per eligible process-9 update pass, not once per logical turn. Walking animation continues while `BattleFunc()` skips route-progress increments.

## Hold timer persistence

`docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md` records that the native suspend-save/resume path preserves active Hold counters. Both ARMv6 and ARMv7 serialize and restore all ten integers at `STATE_DATA +0x3C` for all four faction records, including Hold slot `[4]`. The distinct compact StorySlot `createSaveData()` helper is not the full suspend payload.

## Item effect clocks and combat modifiers

See `docs/GAME_ITEM_TIMER_AND_COMBAT_EFFECTS_NOTES.md` for the category 0–9 ARMv6/ARMv7 mapping. Categories 0–3 add `600+300*tier` (cap 1800) to the using faction's process-9 counters; Speed-up recalculates moving armies with an additive +200 movement-parameter adjustment and again at expiry, preserving proportional route progress. Battle/Offense/Defense change the DamageCalculate ratings. Hold is a hostile-faction process-pass effect; Shield is a per-base process-pass timer at `BASE_DATA +0x30`; Bomb and Field HQ are logical-turn effects; Teleporter and Draft are immediate. The nominal `[sec]` conversion is resolved in docs/ITEM_MACRO_EXPANSION_NOTES.md: displayed seconds equal the native effect counter divided by 30. The original app's actual eligible process-9 updates per wall-clock second remain unmeasured.


## Sally/manual provisional army lifecycle

`docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md` now provides the ARMv6/ARMv7 direct-store census and distinguishes commit-to-movement, Teleporter/SetBattle transfers, explicit rollback, zero-troop cleanup, scripted adjustment and suspend normalization. UIKit touch cancellation is not equivalent to `cancelArmy()`.


## Item text macro expansion

`docs/ITEM_MACRO_EXPANSION_NOTES.md` records `Object::Item::getMacro`, `getAfter`, `replaceMacro`, and `multipleUseText` in ARMv6/ARMv7. The static `[sec]` values resolve to 20/30/40 for Speed-up/Battle/Offense/Defense, 15/20/25 for Hold, and 30/40/50 for Shield. These match process-9 counter additions at 30 updates per displayed second. Bomb `[rate]`, Field HQ `[num]`, Draft `[num]`, and multiple-use 30/60-second caps are also mapped. Only actual runtime process-9 update cadence remains open.


## EAGLView update cadence

`docs/EAGLVIEW_UPDATE_CADENCE_NOTES.md` closes the native configured interval: `shogunAppDelegate::startGame()` passes the exact `double 1/30` to `EAGLView::setAnimationInterval()` then starts the repeating NSTimer. `updateView → drawView → Manager::update` runs once per delivered timer callback in both ARMv6 and ARMv7. This corroborates 30 process updates per displayed item second as the nominal scale. Runtime timer delays, main-run-loop stalls and process/script gates can still extend actual wall-clock duration; live callback delivery has not been captured.


## Shield movement semantics

`docs/GAME_SHIELD_ENTRY_BARRIER_NOTES.md` resolves the BattleFunc consumer of `BASE_DATA +0x30`. A positive counter caps a hostile non-union army's progress at `progressLimit - segmentSpan - 1`, stopping it before the target base's final entry segment. Same-owner/union armies pass; an army already at/beyond that boundary is not rewound. The selector-5 network client bypasses this test; the server path retains it. Shield does not change DamageCalculate or casualty values. ARMv6/ARMv7 agree.


## Base ownership transition cross-reference

The full ARMv6/ARMv7 ownership-transfer audit is in `GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`. It covers `SetBaseUser()` per-state type-counter updates, `GetBaseNum()` aggregation, Shield/Cannon/Fort/Field-HQ cleanup, Sally handoff, Stable-triggered speed recalculation, and the AI neutral type-0 capture path in `SetComputerBase()`.
The AI capture path selects only unowned type-0 bases, transfers the neutral garrison from BASE_DATA +0x18 to the new owner's soldier slot, clears the neutral slot, then calls SetBaseUser. The optional bool branch assigns the new head base and calls EventCheck(2,5,newOwner,baseIndex).


The SetBaseUser caller inventory is now explicit in `docs/GAME_BASE_OWNERSHIP_TRANSITIONS_NOTES.md`: player head-base selection, three branches of `singleTapEndSelectHeadBase`, AI neutral type-0 capture, and scenario opcode 11 all invoke the same common ownership transition, but each caller performs its own garrison/transient/event work before or after it. Preserve this two-layer behavior in the port.


**Ownership-selector safety caveat:** the `SetBaseUser` entry assertion accepts -1..4, but the count update indexes a four-entry STATE_DATA array directly. Normal gameplay callers supply 0..3; script opcode 11 forwards signed byte +3 unchanged. Do not treat -1 or 4 as valid script owners until all supplied scenario command records are audited. See `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`.


## Trailing map section parser

`docs/MAP_RECORD_NOTES.md` now documents the two bytes immediately after the 100 BASE_DATA input records: unsigned bytes at section offsets `0x597` and `0x598` are multiplied; the product determines two consecutive spans of `2*product` bytes each, starting at `0x59B`; the control byte is at `0x59C + 4*product`; signed byte `0x599` is stored at `MapData +0x20`; signed byte `0x59A` is converted to bool at `MapData +0x24`. All four supplied first sections have factors 15×15 (225 entries; two 450-byte spans). The following parser uses the next control byte's low two bits, variable-length `GetBuffTo2Byte()` reads, and a fixed 256-iteration / eight-value follow-up. Exact domain meaning is still unknown; do not call the factors width/height or assign a map-grid meaning yet. These MapData fields are unrelated to BASE_DATA +0x20.


## Latest map-data checkpoint — 2026-12-09

The two 450-byte spans in the first map section (`0x59B..0x91E`) are still opaque. A bounded audit of the named ARMv7 `MapData` methods found no consumer that decodes or stores their 225 entries; `LoadMapData` only advances over both spans before parsing later data. `MapData::indexToMatrix()` independently uses a 10-column mapping and is not evidence that the 15×15 spans describe the playable grid. The combined 900-byte block is identical in all four supplied map packs. This is a scoped negative result, not proof the bytes are unused application-wide. See [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md), section “Trailing 15×15 block — first consumer audit”.


## Map trailing-span disposition — 2026-12-09

The 900-byte 15×15×2 tail is now traced through both native slices. In ARMv7 and ARMv6, `MapData::LoadMapData` advances the local section-string cursor across both 450-byte spans without reading or storing their elements; it then passes the string and post-span cursor to `Script::LoadMapEvent`. The only direct caller is `Scene::Game::LoadMapData`, which constructs a temporary `MapData`, copies selected parsed state into Game, and destroys the temporary. No 900-byte copy or retained pointer is present in this path. Scoped conclusion: the supplied native map loader ignores these spans; their format purpose remains unknown. See `docs/MAP_RECORD_NOTES.md`.


## stage.dat tail disposition — 2026-12-09

The 240-byte suffix at `stage.dat` offsets `0xB4..0x1A3` is confirmed ignored by the complete native `StoryStageData::load()` path in ARMv6 and ARMv7. The loader reads ten 18-byte records into 72-byte runtime rows, then destroys its local resource string; there is no second parse phase or tail copy into the singleton. The only direct load call is the manager startup path in each slice. Keep the suffix in the inspector and format model as opaque bytes; purpose remains unknown. See `docs/STAGE_DATA_NOTES.md`.


## Bundled turnEnd event validation — 2026-12-09

A real production-data example now exercises the previously static-only turnEnd event predicate. In the supplied map.dat (SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`), fixed zero-based section index 10 / one-based section 11 has control byte 0x02, mode 2, and an event count of 11 at section offset 0x1314. Event index 5 begins at section offset 0x1492 and has descriptor type 4, immediate appearance byte +6 = 0, byte +18 = 1, and signed BE16 +19 = 0. Its nine nested commands parse to section end. This is eligible for the native turnEnd() call EventCheck(4,1,0,0) at displayed turn count zero, provided no winner exists. ARMv6 and ARMv7 call setup, wrapper forwarding, target search, and Extra Event selector-1 comparison were checked in the executable. The event and command bytes are documented in MAP_EVENT_NOTES.md.

This section is the fixed selector-2 map.dat section 10; it is not sequential Story stage index 10. The Story mode-3/control-7-or-11 blocker at sequential section indices 5–8 remains unresolved and is not repaired by this finding. The next data-side task is to inspect other real nonzero records' condition operands and command patterns, preserving numeric meanings where native consumers are not proven. Exact live runtime timing and user-visible branch labels remain unverified.


## Native EventFlag and event command checkpoint — 2026-12-09

`Script::EventFlag(group,bitIndex,operation)` is now reconstructed in both ARMv6 and ARMv7 (ARMv7 0x700C4; ARMv6 0x718FC). It stores three independent bit groups at Script +0x14 (8 words / 256 bits), +0x34 (1 word / 32 bits), and +0x38 (16 words / 512 bits). Operations are 0=clear, 1=set, 2=xor, 3=check. ConditionCheck category 1 passes group selector from descriptor byte +10 low seven bits, the signed BE16 bit index from +8..+9, and literal operation 3; it compares the result with +10's high bit. This corrects the former note which had described literal 3 as the group selector.

Opcode 4 `flagScript` is traced at ARMv7 0x701FC / ARMv6 0x71A34. Its command fields are signed group byte +1, signed BE16 bit index +2..+3, and signed operation +4. The native EventFlag common tail copies all 16 group-2 words to SaveData::Skip +0x28 and calls save() for group 2 whenever operation != 3; group-2 check does not save. A portable policy kernel is now `core/events/native_event_flags.hpp`, with native group capacities, operations, bounds handling, check return values, and an explicit `requiresSkipSave` signal for the host save adapter. Five C++ test groups were added; they cover all groups, word boundaries, invalid indexes, operation behavior, and the group-2 save contract.

Corpus validation across the 66 terminating sections found 1,290 opcode-4 commands: 1,193 group-0 commands (552 clear, 641 set) and 97 group-2 set commands. No group-1 writes or opcode-4 xor/check commands occur in the supplied event lists. All observed bit indexes are within the native ranges. The 75 event descriptors with conditional appearance all use ConditionCheck category 1 and group 0; 49 expect a set flag and 26 expect a clear flag. The bits remain numeric and are not given story-specific names.

Local C++ compile used `g++ -std=c++17 -Wall -Wextra -Werror -pedantic`; the native EventFlag test executable passed. CI includes the new test target in `.github/workflows/validate.yml`; run #48341913659 passed on the code/workflow integration commit. Subsequent documentation-only README/status/handoff changes each trigger normal CI. No game runtime or UI integration is implied by this isolated rule module.


## Event script opcodes 1–2 checkpoint — 2026-12-09

Two more event-command handlers are now traced in ARMv6/ARMv7 and documented in docs/MAP_EVENT_NOTES.md.

Opcode 1 generalMessageScript is ARMv7 0x6F654 / ARMv6 0x70E80. It reads command byte +4 as a STATE_DATA index, loads the selected record's generalId from STATE_DATA +0x14, and calls addEventText with arguments: byte +3; byte +1 + generalId; generalId + 1; and byte [+6 + generalId] + generalOffset[generalId]. The static lookup base is VA 0xFE614 in both slices; its first eight 32-bit entries are 0,5,10,15,24,29,34,20. The handler sets Script +0x110 to 0, increments +0x10C once, and returns 1 (yield). EventData field 1 is the message lookup key; field 2 participates in name lookup; fields 0/3 remain positional/unassigned. The handler has no local bounds check for generalId or the dynamic string/table indexes.

The corpus contains 605 opcode-1 command strings: 597 in freemap.dat and 8 in tgs2009_map.dat; none in map.dat or trial_map.dat. All are 14 bytes. Byte +1 is always 12; byte +3 is 31 (177 records) or 169 (428); byte +4 selects STATE_DATA indices 0..3. The other fields are preserved, with byte +6+generalId used dynamically. Since generalId is runtime state rather than a fixed command byte, its universal range is not claimed.

Opcode 2 sentenceScript is ARMv7 0x6F5FC / ARMv6 0x70E20. It reads no command-string bytes. It increments Script +0x10C at entry and returns 0. For Game selector +0xA7E4 == 0 and stage index +0xA7E0 == 9, it calls isOwnOnlyAlive(); if that method finds exactly one state with a zero ruin flag in Game +0xA810 and that state equals Game +0xA7E8, it calls toEndingProcess(). Because the handler increments the cursor and returns 0, the shared ScriptFunc postamble increments +0x10C a second time: net advancement is two command positions. ARMv6/ARMv7 postambles agree.

There are 40 opcode-2 strings in the corpus (map 11, trial 10, tgs2009 12, Free Map 7), all 20 bytes in these samples. Their payload bytes are not consumed by this handler and remain opaque. These findings do not establish live dialog rendering or wall-clock timing.


## Event script opcodes 5–6 checkpoint — 2026-12-09

Opcode 5 substituteScript is traced in ARMv6/ARMv7 (ARMv7 0x6F2C8; ARMv6 0x70AD4). It reads BASE_DATA index from string +1, signed selector from +2, and destination Script substitution slot from +3. Destination >19 returns without a write. Selector 4 sums the five soldier words (+0x08..+0x18); selector -1 reads only neutral slot +0x18; other selectors read +0x08 + 4*selector, with no native local selector bounds check. Sally army +0x08 is added only through the IsSallyBase branch: selector4 always checks it; a specific non-neutral selector checks it when that selector is Game +0xA7E8. The result is stored at Script +0x78[slot]. GetExpressionVariable type6 reads this same Script +0x78 array (ARMv7 0x70240, ARMv6 0x71A78), and expressionScript action6 also writes it. A prior MAP_EVENT_NOTES label of this array as Game +0x78 is corrected.

The 66 terminating sections contain 12 opcode-5 strings: four each in map.dat/trial_map.dat/tgs2009_map.dat section11, none in freemap.dat. All strings are four bytes. Six are 05 16 00 00, six are 05 0C 00 00: destination slot0, selector0, and BASE_DATA index22 or12 respectively. No sample exercises selector4, -1, or Sally addition.

Opcode 6 timerScript is ARMv7 0x6E1D4 / ARMv6 0x6F9D0. Selector0 sets Script +0x0C bit0, sets/clears bit1 from signed byte +2 (nonzero sets), and stores signed BE16 +3 multiplied by30 into Script +0x10. Selector1 clears bit0 only; selector2 sets bit0 only; other values leave timer state unchanged. All branches return synchronously and the common command postamble increments the command cursor once. Named accessors establish bit0 as isTimerOn and bit1 as isTimerCountUp (ARMv7 0x6DA34 / 0x6DA40; ARMv6 0x6F230 / 0x6F23C).

The type-5 event consumer CheckTimerEvent is ARMv7 0x6F730 / ARMv6 0x70F5C. It rejects descriptors with +24 already nonzero; reads a signed BE16 target at +22; then compares it with Script +0x10 / 30 according to the count-up bit (bit1 set: target <= quotient; clear: target >= (timer+29)/30 for nonnegative timer values). Descriptor +21 zero takes a one-shot path that sets +24=1. Nonzero +21 enables interval adjustment using signed BE16 +19: add for count-up with terminal boundary 0xA44B; subtract for count-down with terminal condition below zero; write the updated target back at +22. This records native numeric behavior, not localized labels or wall-clock time.

The supplied corpus has only three opcode-6 strings, one in each of map.dat/trial_map.dat/tgs2009_map.dat section11; all are 06 00 00 00 02. Each turns the timer on, leaves count-up false, and stores 60 at Script +0x10. No supplied command demonstrates selector1/2, count-up true, or unsupported selector. Full evidence and boundaries are in docs/MAP_EVENT_NOTES.md; no C++ timer implementation or runtime timing claim is made here.


## Bundled timer-event lifecycle checkpoint — 2026-12-09

The type-5 timer-event chain is now traced from the real section-11 descriptors through the native caller and update loop in ARMv6/ARMv7. Detailed raw bytes and addresses are in docs/MAP_EVENT_NOTES.md.

The earlier EventDataInit type-5 description that read a BE16 from descriptor offset 0 is corrected: the native code copies original byte +18 to +21, clears +18, reads signed BE16 from +19..+20, writes it at +22..+23, then clears +24. The three supplied type-5 descriptors are identical; this produces +21=0 (one-shot), +22=0 (target), and +24=0 (not yet consumed).

The bundled setup event is type 4 at section-11 event index 4. Its +18 is 0 and signed byte +19 is 5. Game::UseItem(itemID,stateIndex) calls EventCheck(4,0,itemID,0) before its category dispatch (ARMv7 call setup 0x21C44–0x21C54; ARMv6 0x22A38–0x22A48); the fourth argument is 0 and stateIndex is not passed to this event check. Therefore this descriptor matches raw itemID == 5 exactly, not every item in category itemID % 10 == 5. Its sole command configures TimerOn, countdown mode, and Script +0x10 = 60. ItemApplication notes now record this exact calling convention.

Script +0x10 aliases Game +0x14 because the Script subobject starts at Game +0x04. TurnEndFunc is the only direct caller of the type-5 Game::EventCheck poll: it updates the counter before EventCheck(5,0,0,0). With TimerOn clear it skips the poll; with it set, count-up increments by one capped at 0x001340CA, while countdown decrements by one and clamps to zero. ARMv7 TurnEndFunc timer path 0x258EC–0x25980; ARMv6 0x2672C–0x267D4. TurnEndFunc itself is called only from updateGamePlay (ARMv7 call 0x30DCC; ARMv6 0x31DFC), reached through process 9 subject to the existing script/dialog gates. Network clients return before this per-update work.

For the supplied countdown record, type-5 target zero is compared after decrement against ceil(Script +0x10 / 30). The condition first becomes true when the counter reaches zero. The one-shot check sets descriptor +24=1; Script::EventCheck then reserves event index 6 if no winner exists. The follow-up contains wait/message/wait/gameEnd commands. This establishes a 60-eligible-update-pass timer path, not a guaranteed wall-clock deadline or live UI capture. Under uninterrupted process-9 callbacks, the configured EAGL 1/30-second interval gives a nominal two-second scale; active scripts, dialogs, process gates and delayed callbacks can extend elapsed time.

CI for the documentation chain passed: run #48350461207 on commit 1779fb6710bc3cf2042778134e2c247842e4a7a9 and run #48350510906 on commit 261f2573c5fbdc1ea2d4014792e6a9c6ba7fc1cb. No portable timer implementation or runtime capture is added by this checkpoint.


## Timer event lifecycle — full native path checkpoint — 2026-12-09

The earlier isolated opcode-6/CheckTimerEvent notes are now connected to their caller and to the aliased Game field. The Script object is embedded at Game +0x04, proven by the EventCheck wrapper adding 4 before forwarding to Script::EventCheck. Thus Script +0x10 == Game +0x14 (and Script +0x0C == Game +0x10); this timer counter is not Game +0xA744, the separate process-9 logical-turn countdown.

TurnEndFunc() (ARMv7 0x25658, ARMv6 0x264AC) polls the script timer after its base/state update loops. It calls isTimerOn; when bit0 is clear, neither the timer update nor type-5 EventCheck runs. When on, bit1 selects count-up (Game +0x14 += 1, capped by Script::getTimerMax) or count-down (Game +0x14 -= 1, clamped to 0). After writing the updated value it calls EventCheck(5,0,0,0), ARMv7 0x25980 / ARMv6 0x267D4. This is once per eligible TurnEndFunc pass, not only on logical turnEnd boundaries. TurnEndFunc is reached from updateGamePlay only while the scene process dispatcher allows process 9; active scripts pause later process-9 passes.

A correction to EventDataInit's type-5 transformation is also important: it copies descriptor +18 to +21, clears +18, copies signed BE16 descriptor +19..+20 into +22..+23, then clears +24. ARMv7 0x73FDC–0x73FF4 and ARMv6 0x75818–0x75838 agree. The previous status in MAP_EVENT_NOTES incorrectly stated that the source BE16 came from offset 0; that has been corrected.

The actual fixed map.dat selector-2 section 11 data forms this numeric chain:
1. Event index 4 is type 4 with +18=0 and +19=5. Game::UseItem(int itemID,int stateIndex) makes EventCheck(4,0,itemID,0) before its category switch (ARMv7 0x21C44–0x21C54; ARMv6 0x22A38–0x22A48). The third argument is raw itemID, not stateIndex or itemID%10. Therefore raw itemID 5 (category 5 = Shield) matches this descriptor; another tier with the same category but a different raw ID does not match this exact descriptor.
2. That event contains one opcode-6 string, 06 00 00 00 02. It turns timer-on on, selects count-down, and stores 60 in Script +0x10 / Game +0x14.
3. Event index 6 is type 5, +18=0, +19..+20=0, and +24 is cleared by EventDataInit. After initialization +21=0 and target +22=0, so CheckTimerEvent treats it as a one-shot target-zero event.
4. TurnEndFunc decrements the aliased Game +0x14 once per eligible timer-on process-9 pass, then calls EventCheck(5,0,0,0). For positive remaining values, zero is below the count-down threshold ceil(timer/30); when the pass decrements 1 to 0, the threshold becomes 0, the type-5 one-shot matches, +24 is set, and EventCheck reserves the event if no winner exists.
5. The type-5 event has four commands: wait20 update passes, addEventText(0,22,1,20), wait20 update passes, and opcode40 gameEndScript selector0.

This is a static ARMv6/ARMv7 + bundled-data reconstruction. It does not prove that the fixed selector-2 section is selected during ordinary Story mode; normal GameStart selector 0 still uses sequential map.dat section 0..9 and the mode-3 blocker remains separate. It also does not promise a wall-clock deadline. EAGL is configured for a nominal 1/30-second interval, so 60 uninterrupted eligible TurnEndFunc passes nominally correspond to about two seconds, but process/script gates and delayed callbacks can extend real time. Full instruction/data details are in MAP_EVENT_NOTES.md and the timer-field distinction is cross-referenced in GAME_TURN_STATE_NOTES.md.


## Event types 2–3 spatial predicate checkpoint — 2026-12-09

CheckBaseEvent and CheckAreaEvent are now reconstructed from the dispatch through their ARMv6/ARMv7 implementations and cross-checked against the 66 terminating sections. Full details and exact offsets are in docs/MAP_EVENT_NOTES.md.

Script::EventCheck hardcodes GetTargetEvent search start 0; its arguments are (eventType, descriptorByte18, predicateValue, auxiliaryValue). Type 2 CheckBaseEvent uses predicateValue as a BASE_DATA index, maps it to (3*(index%10)+1, 3*trunc(index/10)+1), and tests a signed-byte half-open rectangle at descriptor +2..+5. Descriptor +18 selectors 3, 4/5, and 6 have separate numeric branches: packed-nibble compare, auxiliary/owner equality with 4 wildcard, and all-nonempty-bases-in-rectangle owner test respectively. Other selectors return true after rectangle containment. The type-2 selector-3 branch is supported natively but absent from bundled records. The fourth EventCheck argument is caller-specific and must not be assigned one global meaning.

Type 3 CheckAreaEvent receives the candidate event index and the ARMY_DATA index from predicateValue. It resolves a map-space event anchor through Script::getEventPos(descriptor +2/-1,+3/-1), obtains the travelling army's interpolated point through Game::GetArmyPoint, and checks half-open extents descriptor +4*chipWidth and +5*chipHeight. Signed descriptor +19 filters getArmyUser (4 wildcard); +20==1 checks repeat suppression against the army's existing event index. The literal handler still writes setArmyEvent(eventIndex) and setEventArmy(armyIndex) after the duplicate check even when that check changes the boolean return to false. Geometry/owner failure clears army event attribution to -1. The only direct type-3 Game::EventCheck caller is BattleFunc's 30-slot army loop in both slices (ARMv7 0x2F174; ARMv6 0x30130), with EventCheck(3,0,armyIndex,0).

The data census finds 125 records: 85 type 2 and 40 type 3. Type 2 occurs 33 times in map/trial/tgs2009 and 52 times in freemap. Type 3 occurs only in freemap sections 17 (24), 19 (8) and 33 (8). All 40 type-3 records use condition category 1, group-0 flag set, byte +18=0, owner filters +19=0..3, and byte +20=0. For type 2, 52 are immediate and 33 conditionally check group-0 flags; 24 expect clear and 9 expect set. Complete selector, geometry, width/height and section distributions are in MAP_EVENT_NOTES.md. This is static binary/data evidence, not proof of live runtime activation for every record.

**Next bounded task:** trace EventDataInit's load-time handling for event types 0 and 1 and every reader/writer of Script +0x118, then census their 32 and 50 real descriptors. This completes the remaining event-type entry paths without reopening the finished timer or spatial handlers.


## EventDataInit types 0–1 and Script +0x118 checkpoint — 2026-12-09

EventDataInit type-0 and type-1 load behavior, the single deferred-start slot, every identified Script +0x118 access, and the 82 real descriptors are now documented in docs/MAP_EVENT_NOTES.md. Both ARMv6 and ARMv7 agree.

LoadMapEvent (ARMv7 0x74010 / ARMv6 0x75854) decodes the event list, calls ScriptStackClear, sets Script +0x11C=-1, calls ScriptInit, then loops through every event and calls EventDataInit (ARMv7 call 0x74324 / ARMv6 0x75B68). ScriptStackClear first fills the 16 queue entries at +0xC8 with -1 and sets +0x108, +0x110, and +0x118 to -1.

EventDataInit type0 calls IsEventAppear and immediately ReserveScript on success. All 32 supplied type0 records have +6=0, so they all pass immediately and queue during map-event initialization. Type1 calls IsEventAppear and writes its event index to the single Script +0x118 slot on success. All 50 supplied type1 records also have +6=0. The slot is not a queue: additional qualifying type1 entries would overwrite the preceding pending index; current data has at most one type1 record per section. RunStartScript (ARMv7 0x70CD0 / ARMv6 0x724FC) is the only ordinary runtime consumer: it moves a non--1 index into ReserveScript, clears +0x118, sets byte +0xB48=1 and returns 1. It does not execute ScriptFunc inline. Subsequent execution remains in EventCtrl. The previously unnamed +0xB48 byte is now traced narrowly: RunStartScript sets it to 1; ScriptFunc reads it to select between immediate ScriptFuncEnd when zero and its wait/cursor-limit continuation path when nonzero. EventCtrl itself never reads this byte.

The complete Script +0x118 map is: EventDataInit writes; ScriptStackClear clears; RunStartScript reads and clears; getSuspendSaveData serializes it as integer-vector element 3 (byte offset +12); setSuspendSaveData restores it from input offset +12. Routine/address details and the complete direct-reference audit in both slices are in MAP_EVENT_NOTES.md. The suspend getter/setter round-trip is distinct from ordinary StorySlot save behavior and is not generalized to all save paths.

The 66 terminating sections contain 32 type0 records (map 8, trial 7, tgs2009 6, Free Map 11; 197 nested commands total) and 50 type1 records (map 9, trial 8, tgs2009 9, Free Map 24; 1,559 nested commands total). Every type0/type1 record has +6=0, +7=0, +18..+20 all zero, and +4=+5=1. Descriptor byte +0 values and nested-command-count distributions are recorded without assigning unproven semantics. Type0 and type1 counts refer only to the 66 sections whose native prefix/cursor paths terminate; they do not include the twelve mode-3/control-7-or-11 sections that stall before event parsing.

RunStartScript has nine direct Game call sites in both slices: toStartAnimation; updateStageAnimation; updateMapView; two updateFadeIn branches; and four suspendLoad restore branches. The ARM addresses and the local selector/transition gates confirmed so far are listed in MAP_EVENT_NOTES.md. This confirms deferred scheduling points, not exact user-facing labels or live activation of every record.

**Next bounded task:** trace the RunStartScript caller-side transition gates together with Script::ScriptInit and byte Script +0xB48, to determine whether and how the deferred-start flag controls EventCtrl scheduling. Keep type-0 immediate reservation and type-1 deferred reservation separate; do not relabel the numeric event types. The mode-3 sequential Story blocker remains unchanged.


## Script +0xB48 and deferred event continuation — 2026-12-09

The remaining behavior of Script +0xB48 is now traced in both slices and recorded with direct references in docs/MAP_EVENT_NOTES.md.

- Script constructor initializes +0xB48=0: ARMv7 store 0x712A0; ARMv6 0x72ACC.
- RunStartScript unconditionally stores +0xB48=1 after its optional +0x118 → ReserveScript transfer: ARMv7 0x70CF8; ARMv6 0x72524. It sets the byte even when +0x118 is -1.
- ScriptInit is ARMv7 0x6D814 / ARMv6 0x6F00C. It does not write +0xB48. ScriptStackClear is ARMv7 entry 0x6E68C / ARMv6 0x6FE84; it also does not write +0xB48. Thus the byte remains set after RunStartScript across those two helpers; a newly constructed Script begins at zero.
- ScriptFunc reads +0xB48 at ARMv7 0x73BE4 / ARMv6 0x75428. For an active event and an operation state outside the explicit early-return states 36, 0, 24 and 18, zero takes the immediate ScriptFuncEnd path; nonzero instead allows the state-28/29 wait path or the ordinary command-cursor / per-event limit comparison. It still calls ScriptFuncEnd when the limit is reached.
- EventCtrl (ARMv7 0x73BF8 / ARMv6 0x7543C) always invokes ScriptFunc, MessageFunc, conditional SelectFunc for state36, then ShakeFunc, MapScrollFunc, EffectFunc, FadeFunc and ToneFunc. It does not inspect +0xB48; the byte is not an EventCtrl-level scheduling or global pause gate.

The only direct Script member accesses found in both complete slices are constructor write, RunStartScript write, and ScriptFunc read. Do not assign a source-level name or infer the full design intention. The supported description is a ScriptFunc continuation/completion control byte.

The nine RunStartScript caller gates and their ordering against GameScene/EventCtrl are now documented in MAP_EVENT_NOTES.md. Next: verify any remaining edge-case of deferred type-1 restoration against EventCtrl and save/restore, without reopening the closed timer and spatial handlers.


## RunStartScript caller and EventCtrl-order checkpoint — 2026-12-09

All nine direct RunStartScript call sites are now documented with ARMv7/ARMv6 addresses and caller-side conditions in docs/MAP_EVENT_NOTES.md. This closes the previous caller-gate task.

Ordinary call sites:
- toStartAnimation runs RunStartScript only when Game +0xA7E4 == 1, then plays its start YAS animation and sets process 8.
- updateStageAnimation calls it after the stage YAS completion path and process 1 transition, except selector 5.
- updateMapView requires byte +0x43A1 nonzero and selector 1 or 5; its direct RunStart call requires stage index 29..36 with bit (stageIndex-29) intersecting mask 0xBF. Its fallback to toStartAnimation can invoke RunStart only for selector1.
- updateFadeIn waits until Game +0xA890 > 37 and resets it. Selector3 calls RunStart then setProcess9; selector2 sets process1 then calls RunStart; selector1 builds MapView/process4 and does not call RunStart here.

Indirect callers through toStartAnimation are also catalogued: updatePreEvent after EventText completes and its stage-mask branch; singleTapEndSelectHeadBase after a successful head-base selection in selector1; updateWaitBaseSelect when every entered state has a nonnegative STATE_DATA head-base field and that count reaches GetEntryNum; and updateMapView's fallback. The indirect method still applies its internal selector1 gate.

Four suspendLoad calls are separate from the ordinary process switch: saved process18 special Result restore, saved process1, saved process5/6, and the generic restore branch for saved processes7–9/12–17 or values beyond the ordinary jump table. Exact ARM addresses and follow-on UI/state restoration are in MAP_EVENT_NOTES.md. Other saved process cases take GameStart/scene-init, Result/GameOver, Ending or Congraturation branches without RunStartScript.

GameScene order remains decisive: dialog/flag updates; EventCtrl; isRun guard (process20 exception); then process-specific dispatch. Thus RunStartScript called inside process handlers queues after this frame's EventCtrl and can first be consumed on the next GameScene update. Process8 is an early special branch that bypasses EventCtrl/isRun while updateStartAnimation runs; once that YAS animation ends it sets process9, and the next eligible GameScene update resumes EventCtrl. suspendLoad itself does not run EventCtrl.

These are static ARM control-flow and call-order findings, not live runtime captures. They do not prove that every resource's deferred event reaches every listed transition. The next verification is a narrow cross-check of deferred type-1 queue restoration against the suspend snapshot and subsequent EventCtrl entry, with no reopening of completed timer/spatial predicates.


## Script pending-event suspend/resume checkpoint — 2026-12-09

A direct ARMv6/ARMv7 trace now closes the pending type-1 event snapshot path. Details are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md and cross-linked from docs/MAP_EVENT_NOTES.md.

Game::suspendSave calls Script::getSuspendSaveData and copies the full returned vector into the outer suspend payload (ARMv7 call/copy 0x2C5EC/0x2C608; ARMv6 0x2D52C/0x2D548). The first four vector fields are Script +0x108, normalized max(+0x10C-1,0), +0x11C, and +0x118. Thus pending type-1 index is vector element 3 / byte offset +12; the active command cursor is deliberately serialized one less than its in-memory value (clamped at zero).

suspendLoad restores the Game stage index and performs GameStart(true)/an initial map-event load before setSuspendSaveData overwrites the Script fields from the saved vector. The setter is ARMv7 0x70F34 / ARMv6 0x72760; word 3 at input +0x0C is restored into Script +0x118 (ARMv7 store 0x70F60; ARMv6 0x7278C). The following getSuspendSaveData call is only used for vector-size accounting. No ScriptStackClear intervenes before ordinary RunStartScript restore calls.

RunStartScript (ARMv7 0x70CD0 / ARMv6 0x724FC) transfers a non--1 +0x118 value into ReserveScript, clears +0x118, sets +0xB48=1 and returns without executing ScriptFunc. ReserveScript activates it immediately if +0x108 == -1; otherwise it preserves the active script and appends the pending event to the 16-entry queue. First normal processing is a later GameScene EventCtrl/ScriptFunc pass.

Saved process 18 restores the embedded Result view inside the existing Game object; it does not switch Manager to a separate Result scene. GameScene still invokes EventCtrl before isRun/process dispatch for process18, so the restored active Script and queued events can execute before updateResult advances. Saved process 1 has a fallback after RunStartScript: on a failed nonzero-selector stage-mask gate it calls GameStart(false), which reloads the same stage and ScriptStackClear erases the first reservation. In the supplied data all type-1 descriptors have +6=0, so EventDataInit can reconstruct the pending +0x118 slot during that reload; it must later be released through a normal RunStartScript caller. Successful process-1 resume and the ordinary process-5/6 and generic process-9 branches do not take this second GameStart fallback. Saved processes 0, 2–4, 10–11 and 19–21 do not call RunStartScript immediately.

This is static resume-path reconstruction, not a live device capture. It does not imply immediate activation for every saved process. Process18 EventCtrl execution depends on reaching GameScene through the outer Game +0xABC0 and dialog gates. Its draw branch skips the ordinary Script overlay, as detailed in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md. The sequential Story mode-3/control-7-or-11 loader blocker remains unchanged.


## Script suspend command-cursor replay semantics — 2026-12-09

The +0x10C normalization has now been resolved against ScriptFunc and the yielded command handlers. Full details are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md and docs/MAP_EVENT_NOTES.md.

The native Script serializer stores max(Script +0x10C - 1, 0) as vector element 1; setSuspendSaveData restores the value directly. The vector omits Script +0x110 (operation/control state) and +0x114 (opcode-28 wait remainder). On the resume path, LoadMapEvent's ScriptStackClear leaves +0x110=-1, and the ordinary RunStartScript branches set +0xB48=1. ScriptFunc then enters the ordinary dispatcher using the restored +0x10C index.

For a handler that already incremented +0x10C before yielding, the saved index points back to that same yielded command. The first resumed ScriptFunc dispatch re-runs it; it does not resume the old operation state or remaining wait counter. ARM-confirmed examples:
- opcode 1 generalMessageScript increments the cursor and yields; resume re-queues that message command;
- opcode 18 effectScript with nonzero wait byte increments, sets state18 and yields; resume reinitializes the effect command;
- opcode 20 fadeScript, opcode 21 flashScript, opcode 22 toneScript (wait mode), opcode 23 shakeScript (wait mode), and opcode 24 mapScrollScript similarly advance before yielding; their command is re-dispatched;
- opcode 28 waitScript increments the cursor, stores state28 and 2×argument at +0x114, then yields. Since +0x110/+0x114 are not serialized, resume dispatches the same opcode28 and initializes the full wait again instead of continuing the pre-suspend remainder.

When the saved cursor is zero, the clamp keeps it at zero and the event starts from command zero. Synchronous handlers return zero and ScriptFunc advances/continues in the same EventCtrl invocation; a script that remains active across GameScene updates has reached a yielding command/state, so the rewind targets the command that last yielded. This is the observed native effect; no source-level intent is inferred.

**Porting constraint:** do not add one back to the restored cursor or restore stale +0x110/+0x114 state. Doing so would skip the native replay of the last yielded command or continue an operation whose native state is intentionally not present in the suspend vector.


## Saved process18 Result and Script execution/draw order — 2026-12-09

The earlier interpretation that process18's Result restore has no ordinary EventCtrl execution was incorrect and is withdrawn. Game::toResultScene does not replace Manager's scene; it sets Game process18 and calls Result::show on the embedded Result object at Game +0x24DC. In both slices GameScene calls EventCtrl before isRun/process dispatch for process18 (ARMv7 0x38810/0x38818; ARMv6 0x399D4/0x399DC). While Script::isRun remains true, updateResult is delayed, but EventCtrl continues to advance the active event and its queue on subsequent eligible GameScene updates. Game::toResultScene does not replace Manager's scene; it sets Game process18 and calls Result::show on the embedded Result object at Game +0x24DC. In both slices GameScene calls EventCtrl before isRun/process dispatch for process18 (ARMv7 0x38810/0x38818; ARMv6 0x399D4/0x399DC). While Script::isRun remains true, updateResult is delayed, but EventCtrl continues to advance the active event and its queue on subsequent eligible GameScene updates.

The process18 draw branch is separate from EventCtrl's update behavior: Result::draw is followed by a direct branch to the draw epilogue, bypassing Script::DrawEventCtrl and Game::drawDialog. ARMv7: Result draw 0x3E528 -> epilogue 0x3E640, while common Script/dialg draw calls 0x3E59C/0x3E5B4 are skipped. ARMv6: GameSceneDraw entry 0x3F708, Result draw 0x3F83C -> epilogue 0x3F954, skipping Script/drawDialog 0x3F8B0/0x3F8C8. Thus Script execution during process18 is established, but visible EventText overlays on Result are not.

After Script drains, updateResult proceeds with the restored Result flow. For selector0 at a non-final Story stage it increments the stage index and calls GameStart(false), whose LoadMapEvent/ScriptStackClear replaces the old Script event state; at final Story index9 it switches to process21/Congraturation. Selector1's Result exit uses Manager::setNextScene(2). This is static ARM control-flow, not a live screen capture.


## Saved process18 Result and Script execution/draw order — verified ARMv6/ARMv7

The process18 suspend branch has now been traced through the embedded Result object, GameScene update gate, draw dispatch and Result completion path. Full instruction-level details are in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md; docs/MAP_EVENT_NOTES.md has the concise event/suspend cross-reference.

- Game::toResultScene keeps the same Scene::Game instance, sets Game process18 and calls Result::show on the Result subobject at Game +0x24DC. It does not replace Manager's current scene.
- The process18 suspendLoad branch calls RunStartScript, restores Result pre-suspend data and Result-local suspend flags, and returns with process18. It does not call ScriptStackClear or replace the restored Script active event/16-slot queue.
- GameScene still calls EventCtrl before isRun/process dispatch for process18: ARMv7 0x38810/0x38818; ARMv6 0x399D4/0x399DC. If an event remains active after EventCtrl, isRun makes GameScene return before updateResult. Thus Result::update/completion is delayed while the restored active event and its queued followers execute through EventCtrl. A deferred +0x118 event is moved by RunStartScript into the active slot if idle, or behind the restored active/queued events otherwise.
- Once Script becomes idle, process18 reaches Game::updateResult / Result::update again. Story selector0 advances to the next stage and calls GameStart(false) (which reinitializes Script from the next map) unless stage index9, where it sets process21/Congraturation. Selector1 requests Manager scene2.
- Important correction: **process18 drawing does not use the ordinary Script overlay path.** ARMv7 Result::draw 0x3E528 branches to epilogue0x3E640, skipping Script::DrawEventCtrl0x3E59C and Game::drawDialog0x3E5B4. ARMv6 GameSceneDraw entry0x3F708 calls Result::draw0x3F83C then jumps to epilogue0x3F954, skipping Script::DrawEventCtrl0x3F8B0 and drawDialog0x3F8C8. Script execution is established; visible EventText overlays on top of Result are not.
- The ordinary GameScene path is still subject to the outer updateDialog guard and Game::update condition Game +0xABC0 >15. No live suspend/resume or UI capture is claimed.

The previous "process18 goes to a separate Result scene / no EventCtrl" interpretation and the subsequent "Result is drawn before Script overlays" interpretation are withdrawn. The sequential Story mode-3/control-7-or-11 loader blocker is unchanged.


## Result completion and next-Story-map Script lifecycle — 2026-12-09

The process18 Result exit is now traced through Result fade completion and into the next Story map load in both ARM slices. Full address-level detail is in docs/SCRIPT_SUSPEND_RESTORE_NOTES.md.

The completion byte polled by Game::updateResult is not a separate Game flag: Game +0x3165 aliases Result +0xC89 because Result is embedded at Game +0x24DC. Result::show sets +0xC89=0 and +0xC8A=0 (ARMv7 0x538F8 / ARMv6 0x54C70). Result::toNextStage sets +0xC8B=1 and clears reward item +0xC74 (ARMv7 0x53B80 / ARMv6 0x54F00). Result::update calls updateFadeOut while +0xC8B is set; updateFadeOut increments +0xC90 and after it exceeds 36, the embedded-Result case (+0xC8A=0) sets +0xC89=1 (ARMv7 0x52394 / ARMv6 0x536F8). Game::updateResult reads the alias after Result::update in the same call and only then disposes Result and chooses the transition (ARMv7 entry 0x386A4 / ARMv6 0x39854).

For selector0 and a non-final Story stage, updateResult increments Game +0xA7E0, clears +0xA84C, then calls GameStart(false) (ARMv7 call 0x38758 / ARMv6 0x39908). GameStart calls initState then LoadMapData(true) before returning (ARMv7 0x37F10; calls 0x37F28/0x37F34; ARMv6 0x39064; calls 0x3907C/0x39088). Game::LoadMapData initializes MapData with the new stage index and calls MapData::LoadMapData (ARMv7 0x37A7C/0x37BDC; ARMv6 0x38B90/0x38D2C). That synchronous section load reaches Script::LoadMapEvent, which calls ScriptStackClear, ScriptInit and EventDataInit (ARMv7 0x74010 / ARMv6 0x75854). This is where the previous Result-stage Script queue is replaced.

For the new map, type0 records with successful appearance checks immediately reserve Script events; type1 records store their index in +0x118 for a later RunStartScript. In the supplied corpus +6=0 for these records. Because updateResult is itself the process18 handler after that GameScene invocation's EventCtrl already ran, the new EventDataInit reservations are not dispatched inline; the first eligible EventCtrl on the next GameScene update sees them. Immediate type0 events can block process0 Introduction until their queue drains. Type1 remains pending until a later transition caller, including Story's updateStageAnimation completion path, releases it with RunStartScript.

Final Story stage index9 is separate: updateResult sets process21 and calls Congraturation::show without incrementing the stage, GameStart, LoadMapData or ScriptStackClear. Selector1's exit uses Manager::setNextScene(2). The active process18 Script queue must already be idle before updateResult can run because GameScene's isRun guard returns before process dispatch.

The existing sequential mode3/control7-or11 parser blocker remains unchanged. If a non-final Result transition increments the stage index into one of those supplied blocked sections, the subsequent synchronous GameStart(false) enters the same non-advancing MapData prefix loop; this Result path does not repair it. This is static ARMv6/ARMv7 reconstruction, not a live Result-to-stage screen capture.


## Story introduction and first map-event scheduling — 2026-12-09

The complete non-final Story transition after Result is documented in docs/STORY_INTRO_EVENT_ORDER_NOTES.md and cross-linked from docs/MAP_EVENT_NOTES.md.

After Result fade completion, Game::updateResult increments Game +0xA7E0 and calls GameStart(false). GameStart calls LoadMapData(true) synchronously; Script::LoadMapEvent then clears/reinitializes Script and runs EventDataInit before GameSceneInit/process0/IntroductionText::show. Type-0 descriptors reserve immediately; type-1 descriptors leave a pending index in Script +0x118. The current updateResult invocation occurs after that frame's EventCtrl, so the new reservations first dispatch on the next eligible GameScene update.

The actual 32 type-0 descriptors across the 66 terminating sections contain 197 nested commands. Opcode census: 25×2, 4×4, 22×9, 25×28, 24×31, 3×33, 25×35, 25×37, 18×41 and 26×42. No opcode0 messageScript or opcode1 generalMessageScript occurs in any of these type-0 records. The immediate Story type-0 event therefore does not itself queue ordinary EventText messages; it uses flags/base-type/conditional/BGM/wait/end operations. In map.dat Story sections 1–5, each type-0 event includes exactly one waitScript (raw command 1C 0F), which initializes a 30-pass Script wait. EventCtrl continues to advance the script while process0 is selected, but the isRun guard prevents updateIntroduction() until the event queue drains.

Process0 updateIntroduction then advances IntroductionText. On end it sets process2. For Story selector0, process2 updateFadeIn counts 38 eligible update calls and selects process4/initializes MapView; process4 updateMapView selects process3 and opens the stage YAS animation. When that animation ends, updateStageAnimation sets process1 and calls RunStartScript (ARMv7 0x17178 / ARMv6 0x17D20), releasing the new map's pending type-1 index. On the next eligible GameScene update the type-1 event begins through EventCtrl. After it drains, process1 updatePreEvent advances EventText; its completion reaches toStartAnimation, which does not make another RunStartScript call for Story selector0 (its internal release gate is selector1-only). Start YAS completion then selects process9.

Exact ARMv6/ARMv7 addresses, the first-Story-section raw command, actual DAT hashes, command census and wait/cursor behavior are recorded in docs/STORY_INTRO_EVENT_ORDER_NOTES.md. Wait and fade values are counts of native update passes, not wall-clock seconds. This is static code/data reconstruction, not a live playthrough. The sequential Story mode-3/control-7-or-11 loader blocker in map.dat sections 6–9 remains unchanged.


## Complete Game-to-Manager::setNextScene caller census — 2026-12-10

The supplied original universal Mach-O was re-read from the Library archive (ZIP SHA-256 recorded in SOURCE_MATERIALS.md). A fresh symbolized disassembly of both thin slices was used to enumerate every direct branch/call to the native symbol `Manager::setNextScene(int)`. The census contains **18 references in ARMv7 and 18 in ARMv6**. Only four references originate inside `Scene::Game`; the paired addresses and gates are:

| Game caller / behavior | ARMv7 callsite | ARMv6 callsite | Confirmed gate / result |
|---|---:|---:|---|
| `Game::toEndEpilogueMode` | 0x17978 | 0x18570 | Called only by `Script::ToneFunc` after selector `Game +0xA7E4 == 3` (V7 0x709B8–0x709C4; V6 0x721D4–0x721E8). Requests scene 1. This is Epilogue, not Tutorial selector 2. |
| `Game::updateFadeOut` | 0x34E24 | 0x35F14 | After `endEventScene`, requires `Game +0xA850 == Game +0xA7E8`; then selector is read from `Game +0xA7E4`. Selector 0/1 goes to `toResultScene`; selector 2 updates SaveData::Mode bytes and requests scene 1; selector >2 returns without this scene request. If the two compared fields differ, it goes to `toGameOverScene`. |
| `Game::updateGameOver` | 0x38288 | 0x39418 | Only GameOver result `Game +0x37B8 == 0` requests scene 1. Results 1 and 2 call `retryGameStart` in place; they do not replace Game/TutorialStatus. |
| `Game::updateResult` | 0x3872C | 0x398DC | Only selector 1 requests scene 2. Selector 2 follows the in-object stage-advance path; selector 0 final-stage handling enters Congraturation or advances in place. |

The other 14 references per slice are outside `Scene::Game` (Boot, Result, Title, Free, Menu, NetworkMenu, Congraturation, and Manager's start* wrappers). Therefore the earlier TutorialStatus lifetime checkpoint was incomplete: **Tutorial selector 2 has a second confirmed Game exit in `Game::updateFadeOut`, in addition to GameOver result 0.** Both lead to Manager scene 1 and therefore enter the Manager scene-replacement lifecycle already traced above. Retry and selector2 stage advancement remain same-object paths.

**Confirmed:** the direct Game callsite census is complete for both retained slices; the four callsites above agree in control-flow role across ARMv6/ARMv7. The selector-2 fade-out exit is gated by equality of the two Game fields at +0xA850 and +0xA7E8; their source-level semantic names are not assigned here.

**Open:** Menu/return scene transitions must still be traced by their requested scene IDs and entry paths to determine whether any can route back to Tutorial without a fresh scene-4 Game construction. The callsite census alone does not establish those indirect user flows.


## Implementation checkpoint — composed Free Map scenario loader — 2026-12-10

Added `core/resources/free_map_scenario.hpp` as the first owning integration boundary between the existing Free Map resource loader and section decoder. It loads the 40-section `freemap.dat` container, selects an actual map ID, decodes the native-confirmed section fields, and retains ownership of the source bytes for every non-owning skipped-span/trailing-data view. It is non-copyable and non-movable to prevent pointer-lifetime mistakes. Failed file loads, invalid IDs, parser failures, reloads, and close all fail closed without exposing stale views.

The new `tests/cpp/test_free_map_scenario.cpp` adds five integration test groups, and `.github/workflows/validate.yml` builds/runs them. This is an integration increment for the resource layer; it is not yet a simulation loop or playable build.


## Implementation checkpoint — owned platform-neutral MapState — 2026-12-10

Added `core/game/map_state.hpp` to copy a parsed Free Map section into an owned value type. The snapshot retains the 31-byte raw prefix, all 100 raw BASE_DATA records, decoded state seeds, raw geometry/control metadata and owned copies of both skipped spans and the trailing bytes. It provides occupied-base, per-state owner, and neutral-base count projections using the documented native count arithmetic. It does not retain pointers into the source file. Four focused C++ test groups cover copying, opaque-byte preservation, valid/invalid counts, invalid map IDs and malformed views. CI now compiles and runs the target.


## Implementation checkpoint — MapState navigation — 2026-12-10

The resource and map-state work now includes a first navigation query layer. `core/game/map_navigation.hpp` implements validated neighbor lookup, GetChain's first matching numeric direction slot, passability-rule evaluation for 0–3, and ordered one-edge traversal. Rule 1's state counter remains an explicit runtime input; it is not guessed from the Free Map section. Six focused C++ test groups are included in CI.

This is still a platform-neutral reference layer, not a completed simulation loop. Full GetBasePath search-distance parity, battle/turn integration, renderer/UI and desktop/Android shells remain unimplemented. See `docs/MAP_NAVIGATION.md` for the precise implemented contract and Open boundaries.


## Implementation checkpoint — directional reservation masks — 2026-12-10

Added `core/game/directional_reservations.hpp` as a separate runtime-state value type for one BASE_DATA record's four 32-bit outgoing-direction reservation masks. It implements the documented SetArmyMove owner-bit set, ArmyArrival owner-bit clear, ArmyCarry whole-word direction clear, map-load zero reset, and exact four-word raw snapshot restore. Six focused native C++ test groups validate owner/direction isolation, clear semantics, invalid inputs and preservation of unknown bits. See `docs/DIRECTION_RESERVATIONS.md`.

The masks are intentionally not part of the 14-byte Free Map input record or static `MapState` seed; runtime army integration is the next bounded implementation step.


## Implementation checkpoint — army route reservation lifecycle — 2026-12-10

Added `core/game/army_route_reservations.hpp` to connect route state to the per-base reservation table. The projection covers ARMY_DATA owner/source/direction/next-base fields and the documented reserve, per-owner arrival release and whole-direction carry cleanup paths. Six native C++ test groups exercise route field updates, atomic rejection, owner-bit isolation and whole-word cleanup. This does not yet model army march/interpolation or full ARMY_DATA. See `docs/ARMY_ROUTE_RESERVATIONS.md`.


## Implementation checkpoint — minimal MapRouteRuntime container — 2026-12-10

Added `core/game/map_route_runtime.hpp` as an owning integration boundary for MapState, partial ArmyRouteState slots and per-base reservation words. The army-slot count is supplied by the caller; no undocumented global ARMY_DATA capacity is assumed. The container connects reserve, arrival release and carry cleanup operations and has six native C++ test groups in CI. It does not yet model mutable base ownership/type, army movement interpolation, battle, turn logic or full pathfinding. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — mutable base type/owner runtime — 2026-12-10

Added `core/game/base_runtime_state.hpp` with mutable BASE_DATA base-type and owner fields initialized from, but independent of, MapState seeds. Runtime occupancy/owner counts and neighbor/GetChain queries now consult current state. `MapRouteRuntime` owns this projection. Six native C++ state tests and one container integration group are in CI. Other BASE_DATA runtime fields remain outside this projection. See `docs/BASE_RUNTIME_STATE.md`.


## Implementation checkpoint — STATE_DATA base-type counters — 2026-12-10

Added `core/game/state_base_type_counters.hpp` with the documented 4 × 8 signed counter structure, map-load initialization projection, checked raw setter/query, and runtime integration for passability rule 1 at numeric index 3. Five focused counter tests and two MapRouteRuntime integration groups are in CI. The field's gameplay label and complete native mutation lifecycle remain unassigned/open. See `docs/STATE_BASE_TYPE_COUNTERS.md`.


## Implementation checkpoint — ARMY_DATA movement progress and Hold — 2026-12-10

Added `core/game/army_movement_progress.hpp` as a value projection of signed ARMY_DATA +0x1C. It models SetArmySpeed(true)'s zero reset and BattleFunc's inactive/Hold gating while accepting the caller-computed next progress value. Positive Hold skips only the progress write; the value type contains no walking-animation state. Seven focused C++ tests and army-route/runtime integration assertions are included in CI. Speed geometry, interpolation and arrival are not yet implemented. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


## Implementation checkpoint — ARMY_DATA route thresholds — 2026-12-10

The army progress projection now carries ARMY_DATA +0x1C/+0x20/+0x24, including native constructor defaults (-1,0,1). MapRouteRuntime exposes route-threshold update and raw three-word restore. This stores computed values without implementing SetArmySpeed geometry or GetArmyPath segment/equality rules. Four additional C++ threshold tests and one runtime integration group are in CI. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


## Sally-selected SetBaseUser handoff — 2026-12-10

The portable game core now connects the documented `IsSallyBase` predicate to the Sally-specific SetBaseUser battle handoff. The operation is deliberately post-owner-write and caller-driven: it uses the previous owner and explicit base/active teamIndex inputs, moves the target index into the provisional army record, applies the existing SetBattle data writes, and clears the mode byte without resetting the provisional army index. Four focused integration test groups were added. General SetBaseUser ownership bookkeeping and its unrelated side effects remain separate follow-up work.


## Common SetBaseUser counters — 2026-12-10

The runtime now has an explicit common owner/type-counter transition for one occupied base. It preserves native write order (new-owner type counter increment, BASE_DATA owner update, previous-owner decrement unless neutral), 32-bit wrap, same-owner net behavior, and rejects invalid state/type indices before mutation. Three focused MapRouteRuntime integration groups cover the transition. Event, popup and ownership-dependent cleanup callbacks remain outside this projection.


## SetBaseUser Fort/Shield cleanup — 2026-12-10

The common owner-transition projection now includes the confirmed Fort +0x24 reset for raw type 5 and the unconditional Shield +0x30 reset on occupied records. Both runtime values are optional because MapState does not supply their initial contents. One focused MapRouteRuntime integration group verifies that non-Fort bases do not receive the +0x24 write.


## Raw-type-2 army-speed refresh candidates — 2026-12-10

The SetBaseUser path now exposes the confirmed candidate set for `SetArmySpeed(index,false)` on raw base type 2. Collection is capped at the native 30 ARMY_DATA records and is read-only; it does not recalculate thresholds or alter current movement progress.


## SetBaseUser sorted-base refresh — 2026-12-10

The final `updateSortedBaseData` call has a paired ARMv6/ARMv7 read/write-set checkpoint. It constructs 100 `{owner,+0x04 base index}` records, sorts on signed owner ascending, and writes original indices into Game +0xA408. Exact same-owner tie order and consumer requirements remain under investigation; no portable sort helper has been guessed.


## Sorted BASE_DATA indices — native algorithm traced — 2026-12-10

The Game +0xA408 sorted-index list is fully characterized at the algorithm level on ARMv6/ARMv7. Both use the same median-of-three introsort, equal-key swaps, 16-record insertion threshold and heapsort fallback. Four game readers preserve list traversal order, including visual draw order and BaseUser vector creation. A portable implementation is now appropriate, provided it reproduces the exact target sort path rather than relying on host std::sort.


## Sorted BASE_DATA indices — implementation — 2026-12-10

The portable core now owns a native-compatible Game +0xA408 projection. It uses a fixed 100-record workspace and reproduces signed owner-only ordering, native equal-key swaps and heap fallback; host std::sort is not used. MapRouteRuntime initializes and explicitly refreshes the cache. Four integration groups validate duplicate keys, owner-change call timing, vacant records and heap fallback.


## Sorted-base consumer audit — 2026-12-10

The original four Game +0xA408 consumers have no corresponding portable renderer or BaseUser UI source yet. The runtime exposes a read-only 100-index array for future integration, while rendering submission and BaseUser vector construction remain external engine responsibilities.


## SetBaseUser notification request boundary — 2026-12-10

The portable core now prepares difference-only EventCheck/PopupSetIn requests before the ownership write, preserving native arguments and order while leaving the actual event/UI callbacks to the engine integration. Three native tests cover changed-owner arguments, PopupSetIn raw-type filtering and same-owner/invalid cases. CI #1379 passed.


## Two-phase SetBaseUser composition — 2026-12-10

The portable core now composes pre-owner notification requests with the Cannon and common ownership/Sally transition. A validated phase-one snapshot is required; phase two checks that the base was not changed in between and requires the external notification boundary. The result exposes the post-owner continuation requests in native order without invoking engine UI, audio or SetNewHead functions. Three integration groups cover the phase boundary and stale preparation.


## Two-phase SetBaseUser composition — CI #1381 — 2026-12-10

Both CI jobs passed for `f6694f3`. The two-phase runtime API validates and captures the pre-owner state, gates phase two on external notification dispatch, applies Cannon cleanup and common owner/Sally writes, and returns the post-owner continuation requests. Native test totals: 67 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## SetNewHead candidate enumeration — 2026-12-10

The first ARMv6/ARMv7 SetNewHead checkpoint confirms MakeBaseList's input construction. It gathers every flat BASE_DATA index with owner +0x04 equal to previousOwner, in ascending 0..99 order, without checking base type/occupancy. Candidate indices are stored at Game +0xA898; count at +0xA894. Scoring and selection are the active investigation, not yet implemented.


## SetNewHead selection — native behavior proven — 2026-12-10

ARMv6/ARMv7 SetNewHead now has a complete paired implementation trace: MakeBaseList owner-filtered ascending candidates, base garrison score, GetChain adjacency bonus from global GetSoldier(owner)/10+4, Field-HQ candidate exclusion and sole-candidate promotion, strict maximum/tie behavior, no-candidate -1 write, Field-HQ clear fields and EventCheck(2,5,head,owner). It remains a call-request boundary in portable code until the next implementation sub-milestone.


## SetNewHead portable selection projection — 2026-12-10

The runtime now has a pure SetNewHead selection result: ascending MakeBaseList candidates, garrison scores, GetChain global-soldier bonus, Field-HQ special handling, strict-greater tie selection, explicit empty-list -1 write, Field-HQ clear values and EventCheck request. The native GetSoldier aggregate is supplied explicitly to avoid assuming unconfigured army rows are empty. Seven new integration groups cover the branches and edge cases.


## SetNewHead integrated into SetBaseUser continuation — 2026-12-10

Phase-two SetBaseUser accepts explicit per-state GetSoldier aggregates and returns the selected previous-owner head base, optional STATE_DATA +0x04 and Field-HQ write requests, and EventCheck request via the single `setNewHeadSelection` result. The duplicate legacy SetNewHead call-request field is removed. Callback execution and actual STATE_DATA writes remain caller responsibilities.


## SetNewHead linked path through phase two — CI #1387 — 2026-12-10

CI #1387 passed after strengthening the phase-two fixture to exercise a positive linked candidate bonus. The selection result contains chain direction 2, score 6, selected base 0, main-head write 0 and EventCheck(2,5,0,0); the changed-base Field-HQ cleanup is a separate request. Native totals: 74 MapRouteRuntime, 7 BaseRuntimeState, 5 StateBaseTypeCounters.


## SetNewHead phase-two completion — 2026-12-10

Phase-two native test coverage now includes linked candidate scoring, the sole Field-HQ candidate special case, and neutral capture. The phase-two API returns one complete `setNewHeadSelection` result; its duplicate legacy call-request field and result types have been removed. Actual STATE_DATA writes and EventCheck execution remain external integration responsibilities.


## SetBaseUser post-SetNewHead continuation — 2026-12-10

The two-phase SetBaseUser flow now has an explicit gated continuation after SetNewHead. The gate checks external acknowledgements and phase-two freshness, preflights ArmySpeed updates to avoid partial changes, applies the separate changed-base Field-HQ clear, updates moving-army timing, then releases the BGM and sorted-base refresh steps in order.


## STATE_DATA projection scope — 2026-12-10

The SetBaseUser continuation will receive a four-field STATE_DATA projection only. It will preserve the known signed main-head seed, conditionally seeded team values and unknown Field-HQ fields without inventing initial zeros or a full 0xAC record layout.


## StateDataRuntime projection — 2026-12-10

The portable runtime now owns an explicit projection of STATE_DATA +0x00/+0x04/+0x10/+0x3C[8]. Only the known map-seeded fields are initialized; unseeded team and Field-HQ values remain optional. It can copy all team indices atomically and clear a matching Field-HQ target/duration pair.


## StateDataRuntime / SetBaseUser integration — 2026-12-10

The four-field StateDataRuntime now participates in the complete SetBaseUser continuation. The runtime reads team/head/Field-HQ values from the projection, applies SetNewHead state writes there and performs the parent Field-HQ clear without caller-owned integer references. Only external EventCheck dispatch remains caller-acknowledged. Unknown state fields fail before side effects. CI #1397 passed.


## STATE_DATA suspend serialization layout — 2026-12-10

The original ARMv6/ARMv7 suspend serializer and loader agree on a 40-word (160-byte) packed record per STATE_DATA. It contains +0x00/+0x04/+0x08/+0x0C/+0x10/+0x14/+0x24 followed by arrays +0x28[5], +0x3C[10], +0x64[8] and +0x84[10]. The in-memory record stride is 0xAC; +0x18..+0x23 are skipped. The prior five-scalar-field description was incomplete; +0x00 and +0x24 are now documented. The lossless StateDataRuntime adapter is the next implementation checkpoint.


## Lossless STATE_DATA suspend adapter — 2026-12-10

The portable core now retains each state's exact 40-word suspend record alongside the four-field StateDataRuntime projection. Export is lossless for all untouched fields and updates only teamIndex, main-head, Field-HQ target and Field-HQ duration. No record is synthesized when only MapState seeds are available. Four native test groups cover mapping, opaque preservation, unavailable snapshots and invalid input.


## STATE_DATA suspend adapter — CI #1401 — 2026-12-10

The fixed 40-word record adapter and StateDataRuntime snapshot overlay pass native and Python CI. Four new regression groups passed as part of 84 MapRouteRuntime groups; all opaque packed words remain intact when the four projected fields change. A complete record cannot be synthesized from a MapState-only runtime.


## Suspend STATE_DATA block cursor — 2026-12-10

The surrounding suspend serializer/loader confirms that the four packed records are an inline 160-word segment at the current vector cursor. There is no count prefix or fixed global offset. The correct block API boundary is caller-supplied cursor + exact word count; global suspend parsing remains outside the StateDataRuntime adapter.


## Four-state suspend block helpers — 2026-12-10

StateDataRuntime now restores/exports the exact 160-word four-state suspend segment from a caller-owned current cursor. Both directions are atomic, and export retains every non-projected word. No outer suspend parser or global offset is assumed. Two native test groups added.


## Four-state STATE_DATA suspend block — CI #1404 — 2026-12-10

The new cursor-relative block restore/export helpers pass native and Python CI. The test target confirms 86 MapRouteRuntime groups, including full 160-word opaque preservation and atomic all-four-state handling.


## suspendLoad StateData seed precedence — 2026-12-10

The saved four-state block restores after GameStart(true) and LoadMapData(true), so it supersedes the earlier MapState +0x00/+0x04 seeds and fills +0x10/+0x3C[8]. A dedicated four-state regression test covers this order. The portable suspend adapter is complete as a cursor-relative 160-word core API; the outer engine suspend vector owner is not present in this repository.


## Current StateDataRuntime / suspend state — 2026-12-10

MapState seeds +0x04 and conditionally +0x00; it does not provide an initial map seed for +0x10 or +0x3C[8]. On suspendLoad, both ARMv6 and ARMv7 call GameStart(true) (initState then LoadMapData(true)) before restoring the 40-word STATE_DATA record, so saved words 0,1,4,20 overwrite the map-seeded values and restore the previously unseeded Field-HQ target/duration. The portable core retains each full 40-word record and exposes atomic, cursor-relative 160-word restore/export for all four states; it never fabricates opaque words or a fixed outer-vector offset. CI #1408 passes both Python and native jobs for main SHA `13876872febaa68147fea63b5b578fd6c11e264e`; native output: 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. No outer Game suspend-vector owner is implemented in this repository.


## Latest CI verification — 2026-12-10

CI #1409 passed both Python and native jobs for main SHA `93938449226170f78f71deda4143b45cbf7f953e`. The native job passed 227 test groups, including 87 MapRouteRuntime groups and the focused STATE_DATA suspend restore/export regression coverage. This confirms the isolated modules and tests only; it does not establish an integrated simulation or playable build.


## Latest documentation checkpoint — 2026-12-10

CI #1410 passed both Python and native jobs for main SHA `0a154c2fbaec381e46243edb0089d08f97ba4ec0`. No runtime source changed in this checkpoint; the 227-group native verification from CI #1409 remains the latest detailed test-group report.

## Latest CI verification — GitHub Actions #1411 — 2026-12-10

CI #1411 passed both jobs for main SHA `cc982cc5b4f36d660f80fb198e041d93544356ee`: `python-tests` ran 52 tests and `native-progression-tests` passed 227 test groups (87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups). This was a documentation-only checkpoint; runtime source did not change. The recursive tree still has no outer suspend-vector owner or `Scene::Game::suspendLoad` implementation, so the exact 160-word STATE_DATA adapter remains an implemented caller-cursor boundary rather than a connected game suspend path.

## Battle casualty runtime integration — next implementation increment — 2026-12-10

The existing battle arithmetic layer already includes native-derived coalition casualty selection and stateful soldier/dispatch loss application, but it is not yet connected to `MapRouteRuntime`. The current runtime owns all required projections: five BASE_DATA soldier slots, four faction dispatch/pending-send slots, and optional STATE_DATA team indices. A narrow, explicit-base adapter is now specified in `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`. This is not full DamageCalculate or a complete battle loop; trial calculation, RNG chronology, active-state accumulation and capture lifecycle remain outside its boundary.

## BattleRuntime — base-local casualty application — 2026-12-10

Implemented `core/game/battle_runtime.hpp` to connect the existing native-derived coalition loss kernel to live `MapRouteRuntime` base state. `applyBattleCasualtiesAtBase` applies a caller-supplied side casualty count to one occupied BASE_DATA row, using StateDataRuntime team identity, BaseRuntimeState soldier slots and BaseDispatchRuntime pools. Five dedicated integration test groups verify direct same-team denominator vs entered partner eligibility, matching soldier/dispatch debits, pending-send preservation, the minimum-one fallback and neutral-slot behavior. It remains a narrow casualty-application boundary, not a full DamageCalculate or battle loop. CI #1415 passed 232 native groups and 52 Python tests.

## Two-sided BattleRuntime calculation — 2026-12-10

Added calculateBattleRound to core/game/battle_runtime.hpp. It composes the existing native-derived kernels for shared N, both coalitions, ARMv6/ARMv7 GetUnionParam, item modifiers, integer chances and ordered attacker-then-defender RNG consumption. All non-MapRouteRuntime inputs remain caller supplied; the function is read-only. Four additional BattleRuntime tests bring the integration target to 9 groups. CI #1418 passed 236 native test groups and 52 Python tests. The complete DamageCalculate state machine and battle settlement remain incomplete.

## Atomic two-sided battle casualty application — 2026-12-10

Added applyBattleRoundCasualties to core/game/battle_runtime.hpp. The round calculation result now carries the pre-round battle-base soldier/dispatch/pending snapshot, team-index identity and all 100 base type/owner pairs. The application validates that snapshot, rejects overlapping attacker/defender coalitions and atomically commits both sides' losses from the same pre-round state. Three integration groups cover dual-side results, stale snapshots and overlap rejection. CI #1421 passed 239 native test groups and 52 Python tests. The post-loss outcome classifier and battle settlement lifecycle remain incomplete.

## Read-only BattleRuntime outcome classification — 2026-12-10

Added evaluateBattleRoundOutcome to core/game/battle_runtime.hpp. It reads the active SetBattle marker, current owner, five soldier slots and team identity, computes GetTotalSoldier for both coalitions, and returns attacker-eliminated / battle-continues / defender-settlement-required in native branch order. Three additional test groups exercise zero-total precedence, neutral defense and invalid/missing inputs. CI #1423 passed 242 native test groups and 52 Python tests. The classifier performs no state writes and does not implement Sally or ordinary capture.

## Battle outcome base-field transitions — 2026-12-10

Added applyBattleRoundOutcomeBaseFlags with a stale-result check. It applies the confirmed +0x1C=-1 write for attacker elimination, or +0x20=0 for battle continuation, and leaves defender-eliminated settlement untouched. Four integration groups cover both writes, the no-write settlement boundary and stale-result rejection. CI #1425 passed 246 native test groups and 52 Python tests.

## Battle settlement request planner — 2026-12-10

Added buildBattleSettlementPlan as a read-only ordered action planner for ordinary capture and the two Sally pending-send branches. It preserves the native pending != 0 test (negative included), direct dispatch overwrite, conditional owner writes, Game transient offsets and ordinary event order. Five integration groups cover the action sequence and invalid/stale inputs. CI #1427 passed 251 native test groups and 52 Python tests. No callbacks or state mutations are executed by the planner.


## Sally settlement runtime integration — 2026-12-10

Implemented both internal Sally settlement branches in \`core/game/battle_runtime.hpp\`:
- \`applySallyNonzeroPendingSettlementTransfer\`: after caller-owned SetBaseUser(active), copies the exact nonzero raw pending word (including negative values) into the active soldier slot and dispatch pool, clears pending to -1, applies partial ArmyInit, clears Sally mode/raw settlement fields and BASE_DATA +0x20, and preserves provisional army +0xABB8.
- \`applySallyZeroPendingSettlementCleanup\`: after caller-owned SetBaseUser(active), requires pending still exactly zero, preserves soldier/dispatch/pending, applies partial ArmyInit and the confirmed Sally/raw cleanup and +0x20 clear, then leaves ordinary capture to the caller.

Both adapters validate stale inputs and the Sally base/active/provisional-army identity before mutation. Four new zero-branch tests and the prior four nonzero-branch tests bring BattleRuntime integration to 32 groups.

CI #1433 passed on tested source SHA \`96f1d3b55115d8d89b2d0726c749d61e32779056\`: 259 native test groups and 52 Python tests; both GitHub Actions jobs succeeded. Earlier #1431/#1432 failures were confined to the new tests' invalid default runtime construction and were fixed before #1433.

The ordinary-capture branch remains a plan plus caller-owned callback sequence. Next: connect it to the existing two-phase SetBaseUser API without moving EventCheck, PopupSetIn, ItemDrop, sound or sorted-base continuation boundaries.


## Ordinary battle capture / SetBaseUser phase-one bridge — 2026-12-10

Implemented \`prepareBattleCaptureSetBaseUserTransition\` in \`core/game/battle_runtime.hpp\`. Battle settlement planning now captures base type, all five soldier slots and four team indices; the bridge validates these snapshots and the precise planned capture action order before mutation. It requires caller acknowledgement for Sound(4), ItemDrop and EventCheck(2,4), supports ordinary capture and the completed Sally zero-pending path, prepares the existing \`MapRouteRuntime::prepareSetBaseUserTransition\` token, then clears BASE_DATA +0x1C. SetBaseUser EventCheck(4,5)/PopupSetIn and all later callbacks remain external.

Five integration groups added; BattleRuntime target now reports 37 groups. Source commit \`1cf77ac546d3de7811ffa65797187081c1139f52\`; CI status pending.

Next: carry the returned phase-one token through the existing SetBaseUser phase-two apply and three-phase continuation, then attach the battle-specific post-capture EventCheck(2,6) and optional head-base/EventCheck(2,5) actions without changing callback order.


CI #1435 verified the battle capture → SetBaseUser phase-one bridge at source commit \`1cf77ac546d3de7811ffa65797187081c1139f52\`: 264 native groups (37 BattleRuntime) and 52 Python tests, both jobs successful. GitHub Actions run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48614122783


## Battle capture → SetBaseUser phase-two/three continuation — 2026-12-10

Added the phase-two wrapper, post-head completion adapter and gated attacker head-base update:
- existing SetBaseUser phase two is entered only after EventCheck(4,5)/PopupSetIn acknowledgement;
- existing SetNewHead writes and phase-three callback gate remain intact;
- completion requires successful Field-HQ/ArmySpeed continuation and BGM handling when requested, then performs SortedBaseData refresh before returning battle EventCheck(2,6);
- optional attacker STATE_DATA +0x04 assignment is applied only after EventCheck(2,6), with EventCheck(2,5) returned afterward.

Three test groups added, BattleRuntime target now 40 groups. Source commit \`f05c99b4f1e59fe5079a704cdb50a294271b2206\`; verified on descendant CI #1446 with 267 native groups and 52 Python tests.


## Battle capture → SetBaseUser full ordinary path verified — 2026-12-10

CI #1446 passed at source/test commit \`247e81fa528e018ea36da9ca8ace11cb9c79f756\`: 267 native groups including 40 BattleRuntime integration groups, plus 52 Python tests. Both GitHub Actions jobs passed. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48616153389

The tested ordinary path now spans pre-capture callback acknowledgement, SetBaseUser phase one, notification acknowledgement, phase two, SetNewHead writes/notification barrier, phase three, Field-HQ/ArmySpeed continuation, BGM acknowledgement, sorted-base refresh, battle EventCheck(2,6), optional attacker head-base update and EventCheck(2,5). Native callbacks remain caller-owned.

Next: validate Sally zero-pending's two-step owner path into the same ordinary capture continuation, maintaining counter and notification ordering.


## Sally SetBaseUser mode-order fix verified — 2026-12-10

CI #1453 passed: 268 native test groups (41 BattleRuntime integration groups) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48618389323

Plan-aware Sally mode handling now distinguishes whether the plan contains SetBaseUser(active): after that handoff, +0xA698 must be zero; without it, mode remains active through zero-pending cleanup. Negative tests assert the flag value at the exact pre-/post-transition point. Test/source SHA: \`d34977981c2a77bece15fdc61791304b213d3908\`.

Next: validate the full Sally zero-pending branch through ordinary capture and the second SetBaseUser transition, with distinct Sally-active and battle-attacker states.


## Full Sally zero-pending capture verified — 2026-12-10

CI #1456 passed: 269 native test groups, including 42 BattleRuntime integration groups, and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48619603204

The new end-to-end Sally zero-pending test now covers owner/counter transitions 0→1→2, actual Sally SetBaseUser same-owner/no-battle handoff and mode clear, zero cleanup, the ordinary capture path through SetBaseUser phase two/three, sorted refresh, EventCheck(2,6), attacker main-head assignment and EventCheck(2,5).

Remaining boundary: callback acknowledgement is still provided by the caller; the portable runtime does not execute Sound, ItemDrop, EventCheck, PopupSetIn or BGM. Next step is to identify the actual live game-loop/event dispatcher callsite before attempting engine integration.


## Live callback integration boundary — 2026-12-10

The complete GitHub tree (136 entries, not truncated) contains 20 C++ translation units and every one is under \`tests/cpp/\`. There is no production engine/game-loop or Objective-C implementation in this repository. The native call chain is documented in \`GAME_UPDATE_DISPATCH_NOTES.md\`, \`MAP_EVENT_NOTES.md\` and \`INPUT_DISPATCH_NOTES.md\`, but these are disassembly findings, not source callsites. Live Sound, ItemDrop, EventCheck, PopupSetIn and BGM integration needs the external Scene::Game/Manager implementation or binding layer. The portable API must keep caller acknowledgements explicit.

## Sally nonzero-pending complete handoff test — 2026-12-10

Added a full native integration test through SetBaseUser(active), Sally same-owner/no-battle handoff, phase-three/sorted refresh and nonzero pending/ArmyInit. It checks that this branch bypasses ordinary capture callbacks and the second SetBaseUser. BattleRuntime now reports 43 groups. Final tested commit \`1e476fd32aaf68023a100b7e96aafcac4774f0e2\`; CI #1470 passed with 270 native groups and 52 Python tests. The Sally zero-pending chain separately passed CI #1456: 269 native groups, 42 BattleRuntime groups and 52 Python tests.


## Current battle implementation status — 2026-12-10

CI #1470 passed: 270 native test groups (43 BattleRuntime integration groups) and 52 Python tests; both jobs succeeded. Tested source/test SHA: \`1e476fd32aaf68023a100b7e96aafcac4774f0e2\`. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48621603156.

The portable battle settlement path now covers both Sally branches. Zero pending runs the Sally cleanup then ordinary two-owner capture path through EventCheck(2,5). Nonzero pending runs the Sally handoff and raw pending transfer/partial ArmyInit, and explicitly bypasses ordinary capture callbacks and the second SetBaseUser.

Live engine callback integration remains unavailable in this repo: complete tree inspection found 136 entries and 20 C++ source translation units, all under \`tests/cpp/\`; no production game-loop/Scene::Game or Objective-C engine implementation is present. External Scene::Game/Manager source or the corresponding binding layer is required before connecting actual Sound, ItemDrop, EventCheck, PopupSetIn and BGM callbacks. Portable acknowledgements are not live dispatch.


## Game engine runtime foundation — 2026-12-10

Inspected CRO-U-metastigma-0.7.4 as the user's architecture reference. The reusable design lessons are the C++ core / SDL3 platform split, renderer-device interface, explicit event host and independently tested lifecycle/input cancellation. CRO-U is GPL-2.0; no code was copied and no game-specific implementation was transplanted.

Added core/engine/game_engine_runtime.hpp: an owning GameEngineRuntime over MapRouteRuntime, host interfaces for the native scene-update services, process-handler registration, and the recovered GameScene guard/dispatch ordering. It preserves the 0..23 setter versus 0..22 switch mismatch and reports missing handlers instead of silently succeeding. The runtime does not add a synthetic frame rate. Nine standalone native test groups and CI wiring were added. CI #1475 passed on main SHA `0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab`: 279 native groups total and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920.

This is the scheduler/ownership foundation, not a playable engine yet. The outer Manager scene map, concrete process handlers, SDL3 application shell, rendering, audio, storage and packaging remain to be implemented. See docs/ENGINE_ARCHITECTURE.md.


## GameEngineRuntime native/CI verification — 2026-12-10

CI #1475 passed for main SHA `0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab`: 279 native test groups (including 9 GameEngineRuntime groups) and 52 Python tests. Both jobs succeeded. The native output includes 87 MapRouteRuntime and 43 BattleRuntime integration groups. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920.

The engine runtime is verified as a platform-neutral scheduler/ownership foundation only. It is not yet a playable app; concrete process bodies, outer Manager scene ownership, SDL3 application shell, rendering, audio, storage and packaging remain. The next implementation layer is SDL3 lifecycle/input/platform glue, not a second game loop.


## SDL3 application/platform shell — implementation started — 2026-12-10

Added platform/sdl3/sdl3_application.hpp/.cpp with SDL window ownership, typed keyboard/mouse/touch/gamepad/window event translation, mobile background/foreground watch, interruption cancellation, and surface-restored notification. The host supplies onFrame(), so the game core still controls native update-before-draw order and no fixed FPS is imposed. OS cancellation targets transient input only and is deliberately separate from explicit cancelArmy/Sally rollback.

Added root CMake configuration with optional SDL3 discovery/FetchContent and eight headless event-routing tests; a dedicated GitHub Actions job builds against SDL3 and runs those tests. Renderer and game-process host remain injected. CI pending.


## SDL3 CI environment prerequisite — 2026-12-10

The first SDL3 CI configure attempt stopped at SDL's required X11/Wayland detection because the GitHub Ubuntu runner did not include desktop development packages. Python and the existing native-progression jobs passed. The SDL3 job now installs the official SDL3 Linux build dependencies before configuration, retaining a normal window-capable SDL library rather than the headless console build. Adapter compilation and event-test results are still pending.


## SDL3 platform build and event adapter — CI verified — 2026-12-10

CI #1478 passed on main SHA `dcbc5da957d34493e6c05976192c7803d41bef84`: 279 native test groups, 52 Python tests, and a successful SDL3 platform build. The separate SDL3 job installed the Linux window/audio development dependencies, configured SDL3 with standard window support, built `hnr_sdl3_platform` and its event-test binary, and passed CTest 1/1. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48628286230.

The platform adapter is compile- and event-translation-verified. Physical desktop/mobile window creation, app suspension/resume, controller hardware and GPU context loss have not been tested on devices. The game is not yet playable: rendering, live process handlers, script callback owner, audio, storage and packaging remain.


## Native PVR texture parsing — first resource-side renderer building block — 2026-12-10

Recovered the PVR v2 subset from ARMv6 and ARMv7. The native loader accepts the PVR! tag at file offset +0x2C and format bytes 24/25 at +0x10; width/height are +0x08/+0x04, data bytes +0x14, alpha-mask word +0x28, and payload begins at +0x34. The formats map to RGBA PVRTC 2bpp (GL 0x8C03) and RGBA PVRTC 4bpp (GL 0x8C02). Mip levels are calculated from payload length using the native min-2-block PVRTC formulas, with a 16-level table and compressed glCompressedTexImage2D upload. The original bundle ZIP has no PVR file payloads, although the executable names them; no production PVR fixture has been tested.

Added core/resources/pvr_texture.hpp as a bounded non-owning parser and tests/cpp/test_pvr_texture.cpp with seven synthetic groups. Strict C++17 -Werror and ASan/UBSan local builds pass. The parser is not a decoder or GPU backend. See docs/PVR_TEXTURE_FORMAT_NOTES.md. CI pending.


## PVR v2 parser — CI verified — 2026-12-10

CI #1481 passed on main SHA `43f2769e30db9c193a81ed99c72dd51cb28c5dae`: 286 native groups (7 new PVR parser groups), 52 Python tests and the independent SDL3 platform build/CTest job all succeeded. The PVR parser compiles under `-Wall -Wextra -Werror -pedantic`; the SDL3 adapter still builds with normal desktop-window support. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48631433959.

The PVR tests use synthetic data because the trimmed archive has no PVR payload. No production PVR file or GPU upload has been validated. Next renderer prerequisite: recover UIImage/PNG upload and global GL state before defining the backend interface.


## Renderer native Texture path — disassembly checkpoint — 2026-12-10

Performed a paired ARMv6/ARMv7 disassembly pass on the materialized original Mach-O, not just a symbol lookup. Verified the PVRLoader header/mip/upload path, Texture::loadPvr wrapper, Texture::getCoord/filter/draw methods and the UIImage/CoreGraphics image-upload helper. Exact addresses, raw offsets, PVRTC formulas, GL call arguments and the list of unresolved graphics behavior are preserved in docs/RENDERER_NATIVE_PATH_AUDIT.md.

This establishes actual texture upload and quad primitives, but not a full renderer. The Library ZIP contains no PVR payload; the seven PVR parser tests are synthetic and CI-verified. No real PVR file was uploaded to a GPU. The global render state and scene-level draw order remain unimplemented/unrecovered.


## Native renderer control flow and gameplay draw sequence — 2026-12-10

A paired ARMv6/ARMv7 disassembly pass now covers EAGLView framebuffer creation and per-frame presentation, Manager constructor/destructor global GL setup, Manager's active-scene drawing dispatch, Scene::Game's projection gate and process draw switch, and Game::DrawGamePlay. The exact addresses, native call order, GL constants, state guards and explicitly open questions are in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 10–15.

Newly established on both slices: GL defaults are blend ONE / ONE_MINUS_SRC_ALPHA, TEXTURE_2D + BLEND enabled, vertex and UV client arrays enabled, clear color opaque black; EAGLView does viewport/clear → Manager update → Manager scene draw → renderbuffer present; Game scene draw resets projection identity and gates on +0xABC0; process selectors 0..22 choose scene draw routines; strategic gameplay draw is split into the map/army/animation layer, then a later HUD/UI layer.

Still not a complete renderer: per-helper GL state mutation census, fade behavior, non-game scene rendering, exact blending/alpha details per layer, device rendering and visual comparison remain open. Existing PVR upload and Texture quad findings remain in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 1–9.


## Whole-binary GL census and native clipping helpers — 2026-12-10

Parsed the full ARMv6 and ARMv7 disassemblies for direct GL import stubs and assigned every call to its containing function. Both slices have 264 call sites across 37 imported GL functions; every API/function pair has the same call frequency. Section 16 of docs/RENDERER_NATIVE_PATH_AUDIT.md contains the full counts. No direct glScissor or direct depth/cull/stencil/blend-equation import was found; 13 glClipPlanef sites exist.

Disassembled the generic ipl::pushClip/popClip helper pair and representative clip callers (WarInfo, ChangeBaseUser, TitlePicker, NumberPicker, LargePicker). The generic helper defines/enables clip planes 0 and 1; the picker/UI paths generally use plane 0. Also disassembled ipl::Graphic::drawLine/fillRect and Scene::Game::drawMap: texturing and color-array state are switched for primitive drawing, while drawMap disables blend for its map tile pass and restores blend before override-map work. Exact addresses and scope limits are in audit sections 16–19.

Still open: decode all other glEnable/glDisable enum arguments, audit every early-return/restore path, fully map clip-plane equations to logical edges and prove all matrix stack invariants.


## GL state argument classification — 2026-12-10

Completed the call-site argument trace for all 18 glEnable and 18 glDisable imports in both ARMv6 and ARMv7. They resolve to GL_TEXTURE_2D (6 each), GL_BLEND (4 each) and GL_CLIP_PLANE0/1 (8 each). Also decoded all 27 glEnableClientState and 27 glDisableClientState arguments: the Manager baseline pair is GL_VERTEX_ARRAY and GL_TEXTURE_COORD_ARRAY; every other direct call uses GL_COLOR_ARRAY. The 25 containing draw functions are enumerated in docs/RENDERER_NATIVE_PATH_AUDIT.md section 20.

Special control-flow caveats are recorded: NumberPicker has two plane enables and one disable site; ChangeBaseUser has two separate clip cleanup sites; ReplaceItem::draw's color-array disable is conditional. Product::drawProductIcon uses a two-vertex GL_LINES path with float colors and line width 1.0, unlike Graphic::drawLine's unsigned-byte color path.

This closes the direct enum arguments, not complete lifetime/restoration proof. Remaining renderer work includes each caller's early-return/exception behavior, full clip-plane geometry, fade/scene composition and device-side visual comparison.


## Generic ipl clip geometry — verified — 2026-12-10

Paired ARMv6/ARMv7 disassembly of ipl::pushClip/popClip proves that the helper consumes only CGRect.origin.y (+0x04) and CGRect.size.height (+0x0C), constructs clip planes (0,+1,0,-y) and (0,-1,0,y+height), then enables planes 0 and 1. It does not use x or width, so it clips a vertical y-band in the coordinate space at the call. OpenGL's current model-view transform still affects the resulting eye-space planes.

popClip only disables the two planes; there is no saved prior state or nested clip stack. Only direct callers found in either slice are EventText::drawRight and EventText::drawLeft. Section 21 of docs/RENDERER_NATIVE_PATH_AUDIT.md has exact addresses and operand derivation. Caller normal/unwind pairing remains the next task.


## EventText clip caller geometry and unwind cleanup — 2026-12-10

Paired ARMv6/ARMv7 disassembly of EventText::drawRight/drawLeft now confirms their stack CGRect values and cleanup order. drawRight passes {20,77,472,90}; drawLeft passes {148,228-signed32(EventText+0x20),472,90}. Since ipl::pushClip uses only y/height, the actual caller-space bands are 77..167 and dynamic y..y+90.

Both functions' normal exit runs popClip then disables GL_COLOR_ARRAY. Their SjLj unwind landing pads run popClip then __Unwind_SjLj_Resume, without a local GL_COLOR_ARRAY disable first. This establishes only a potential color-array state leak on that exception path, not an ordinary rendering issue or a proven runtime failure. Full addresses are in section 22 of docs/RENDERER_NATIVE_PATH_AUDIT.md.


## Active implementation queue reset — 2026-12-10

The active workstream is engine implementation, not additional renderer reverse-engineering. Existing GL/PVR findings remain recorded for later use. The immediate gap is composition: SDL3 ApplicationHost is not connected to GameEngineRuntime::runFrame and platform events/lifecycle are not forwarded to a game-side host. Implement GameApplicationHost as a thin adapter with no invented gameplay mappings, plus strict headless integration tests. After that, implement the outer scene/Manager owner and register real process handlers from already documented native behavior.


## SDL3 GameApplicationHost bridge — CI target correction — 2026-12-10

Added platform/sdl3/game_application_host.hpp and four headless integration groups. The bridge forwards neutral platform events and lifecycle callbacks to GamePlatformServices, and calls GameEngineRuntime::runFrame once per ApplicationHost::onFrame. The source compiled successfully in CI #1489, while the SDL event tests passed. CTest could not start the new game-application-host binary because the workflow's cmake --build --target list omitted test_game_application_host. The workflow now includes the missing target; rerun CI before marking this connection verified.


## Outer ManagerRuntime implementation — 2026-12-10

Added core/engine/manager_runtime.hpp and core/engine/game_engine_scene.hpp. ManagerRuntime owns an ID-to-shared-scene registry and implements the confirmed Manager update/draw gates: pause, pending transition callback and pending reset, active scene update, updateFps, and suppression of draw while paused or a transition remains pending. GameEngineScene adapts GameEngineRuntime to separate ManagedScene update/draw callbacks. Scene factory/transition animation remain host-owned and are not simulated.

Seven strict native test groups cover active update/FPS/draw order, pending transition before active-scene update, transition draw gate, pause, missing scene, registry validation and GameEngineScene integration. CI verification is pending.


## ManagerRuntime scene ownership and dispatch — CI verified — 2026-12-10

Added core/engine/manager_runtime.hpp and core/engine/game_engine_scene.hpp. ManagerRuntime owns an ID-to-shared-scene registry and implements the confirmed Manager update/draw gates: pause, pending transition callback and pending reset, active scene update, updateFps, and suppression of draw while paused or a transition remains pending. GameEngineScene adapts GameEngineRuntime to separate ManagedScene update/draw callbacks. Scene factory/transition animation remain host-owned and are not simulated.

CI #1491 passed on main SHA 9fb670c50881a50a385397729ba496c3036e4e9e: 286 native test groups (including 9 GameEngineRuntime and 7 ManagerRuntime groups), 52 Python tests, and SDL3 CTest 2/2. All three jobs succeeded: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643101576.

Next composition step: change GameApplicationHost to call ManagerRuntime::runFrame, then cover the full SDL → Manager → GameEngineScene → GameEngineRuntime frame chain with an integration test.


## SDL → Manager → GameEngineScene → GameEngineRuntime frame composition — implementation started — 2026-12-10

Refactored GameApplicationHost to receive ManagerRuntime and ManagerRuntimeHost and call ManagerRuntime::runFrame once per SDL host frame. The active registered GameEngineScene then calls GameEngineRuntime update and draw. Four headless bridge tests verify complete outer/inner update order, FPS placement, draw, unchanged input forwarding, lifecycle forwarding and explicit missing-scene reporting. CI pending.


## Full SDL → Manager → GameEngine frame chain — CI verified — 2026-12-10

GameApplicationHost now dispatches through ManagerRuntime, which invokes the registered GameEngineScene; that adapter calls GameEngineRuntime update/draw separately. The platform host therefore uses one full outer/inner game frame per SDL iteration. Four headless tests cover event forwarding, lifecycle forwarding, full update/FPS/draw order, and explicit missing-scene outcomes.

CI #1493 passed on code SHA 5ed2c56ba4dfd12b0f26a74162829894922f82ec: 286 native test groups, 52 Python tests, and SDL3 CTest 2/2; all three jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643588411.

Next implementation slice: a top-level GameApplication owner that creates/registers the default GameEngineScene and owns ManagerRuntime, host bridge and SDL3 Application, with external game services injected.


## GameApplication top-level bootstrap — implementation started — 2026-12-10

Added the top-level SDL3 GameApplication owner. It owns GameEngineRuntime, the shared GameEngineScene, ManagerRuntime, GameApplicationHost and SDL3 Application. It registers and selects the caller-supplied initial scene ID, passes the initial MapState and army-slot count into the runtime, and exposes start/iterate/run/shutdown plus manager/runtime/frame diagnostics. GameEngineHost, ManagerRuntimeHost and GamePlatformServices remain injected and non-null; no fake implementations are supplied.

Three headless bootstrap tests and an SDL3 CMake/CTest target are added; CI pending.


## GameApplication CMake target correction — 2026-12-10

The first GameApplication CI attempt (#1495) stopped during CMake generation because the new hnr_sdl3_platform source-list line contained literal backslash-n text, so CMake treated STATIC as a source path. The source-list declaration is now corrected to normal CMake multiline syntax; explicit standard-library includes were also added. The bootstrap C++ source had not yet been compiled in #1495; verification remains pending.


## GameApplication actual freemap.dat loader — implementation started — 2026-12-10

Added `GameApplication::createFromFreeMapFile`, which loads a 40-section indexed freemap.dat through FreeMapScenario, selects the requested actual map ID and copies the decoded section into an owned MapState before creating the runtime/scene/Manager/SDL owner. The copy preserves opaque spans and tail bytes, so it remains valid after the loader's file buffer is released. Factory errors preserve the resource-load and MapState-copy categories. Five bootstrap test groups cover section selection, BASE_DATA/base runtime projection, neutral soldier slot, STATE_DATA head-base seeds, opaque bytes and file/ID errors. CI pending.


## Current main / full GameApplication bootstrap verification — 2026-12-11

Current main SHA: `4caa050474179c0b2d5e65555a3b79a20361e443`. Latest commit loads a selected 40-section Free Map scenario through GameApplication::createFromFreeMapFile() and copies the chosen section into an owned MapState before constructing the engine/scene/Manager/SDL owner.

CI #1497 passed on this exact SHA: 293 native test groups, 52 Python tests and SDL3 CTest 3/3. The SDL3 job built the SDL3 dependency, `libhnr_sdl3_platform.a`, `test_sdl3_platform_events`, `test_game_application_host` and `test_game_application`. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48645579097.

**Build boundary:** the latest root CMake file has no `game_app` or production executable target, and no main entry point exists under `platform/`. The tested executable files are test binaries only. GameEngineHost, ManagerRuntimeHost and GamePlatformServices are still abstract injected dependencies; no production host implementation or rendering backend is present. The GameEngineRuntime process table is not populated by GameApplication.

**Bootstrap test boundary:** the five GameApplication factory groups use a generated synthetic 40-section freemap.dat. They test actual map ID selection, BASE_DATA/BaseRuntime projection, neutral soldier slot, four state head-base seeds, opaque byte lifetime after file removal and resource/map-ID errors. They do not prove a full startup against the original archive or a rendered game frame. The pre-existing FreeMapResource validation against the original freemap.dat is a separate prior result.


## Engine implementation checkpoint — Free Map session initialization — 2026-12-11

The GameApplication factory's existing constructor chain was audited end-to-end. The selected Free Map section becomes an owned MapState, then GameEngineRuntime constructs MapRouteRuntime from it. MapRouteRuntime already builds StateDataRuntime (four unconditional STATE_DATA +0x04 head-base seeds, conditional +0x00 team indices only under SetRegulation bit 0x04), BaseRuntimeState (decoded base type/owner and neutral soldier slot only), StateBaseTypeCounters (occupied rows with valid type/owner), and the initial SortedBaseData cache.

No duplicate initializer was added. The GameApplication CTest now asserts these values through the application-owned runtime and verifies that +0x00 remains unknown when bit 0x04 is absent, while unseeded Field HQ values remain unknown. Code/test commit: `a2b2e1c2654513d032b955d5363c3514edae3748`; CI #1500 passed on that exact SHA: 293 native groups, 52 Python tests and SDL3 CTest 3/3. This is runtime integration progress, not a production executable or playable-game milestone.


## Engine implementation checkpoint — Game +0xA744 countdown kernel — 2026-12-11

Implemented a narrow portable GameTurnCountdownRuntime for the countdown portion of TurnEndFunc(), with exact client/server gate, decrement-to-zero request, <= -7 rollover to 400, GameStart seed and suspend-restore overwrite. The helper returns caller requests rather than executing turnEnd(), effects, Script/EventCheck or network transport. Six C++ test groups were added and included in the native CI workflow. CI pending. This does not constitute a complete process-9 handler or playable application.


## Engine implementation checkpoint — Game +0xA744 countdown kernel — CI #1512 passed — 2026-12-11

The six-group GameTurnCountdownRuntime test suite passed in CI #1512 on exact code/test SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf`. Full validation: 299 native C++ groups, 52 Python tests and SDL3 CTest 3/3. The change implements a bounded countdown sub-operation only; no complete process-9 handler, production host or playable application is claimed. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48658850856.


## Engine implementation checkpoint — process-pass effect timers — 2026-12-11

Added a pure GameTurnEffectTimerPass kernel over four explicit STATE_DATA timer rows and 100 BASE_DATA Shield values. It decrements only the proven process-pass slots 0..4 and per-base Shield counters; it leaves Bomb/Field HQ logical-turn slots and unassigned slots unchanged. Speed-up 1→0 transitions are returned as caller requests for later moving-army recalculation. Six native test groups were added; CI pending. The kernel does not claim ownership of unknown or un-restored timer words.


## Engine implementation checkpoint — Script timer pass — 2026-12-11

Added a pure Script timer transition for TurnEndFunc's tail path. It reads the raw timer-on/count-up bits, accepts the caller's getTimerMax value, applies signed 32-bit increment/decrement and the native clamps, and returns a request to dispatch EventCheck(5,0,0,0). The timer-off branch leaves the timer unchanged and does not request the event. Six native test groups and CI integration are added; validation pending. This is not a Script interpreter or live event queue implementation.


## Engine implementation checkpoint — TurnEndFunc timer sub-operations — CI #1515 passed — 2026-12-11

Three isolated portable TurnEndFunc operations now have strict tests: +0xA744 countdown, process-pass effect/Shield timers, and Script timer +0x14 update with type-5 EventCheck request. CI #1515 passed on code/test SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`: 311 native C++ groups, 52 Python tests, SDL3 static application build and CTest 3/3. The helpers return boundary requests; they do not compose full TurnEndFunc or implement process 9. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48659989721.


## Engine implementation checkpoint — Speed-up expiry army refresh — CI #1520 passed — 2026-12-11

Connected the documented TurnEndFunc Speed-up expiry scan to the existing native-derived SetArmySpeed(false) calculation. MapRouteRuntime scans the first 30 ARMY_DATA slots in order and recalculates only configured rows with matching owner and nonnegative +0x1C progress, using timer zero to remove the +200 bonus. It preserves route progress proportionally and reports partial sequential completion if a later candidate is invalid. Four new tests passed CI #1520 on code/test SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4`: 315 native groups, 52 Python tests, SDL3 CTest 3/3. The caller composition from SpeedUp expiry flag is still not wired into a full TurnEndFunc/process-9 implementation.


## Engine implementation checkpoint — logical turn Bomb / Field-HQ timers — 2026-12-11

Added a pure snapshot transition for the gated Bomb and temporary Field-HQ timer work in `turnEnd()`. It preserves +0xA850 and entered-state gates, Bomb expiry `-1` marker/target request, Field-HQ AddSoldier request/duration decrement/target clear, and native state order. Reinforcement amounts and side effects remain caller inputs/requests. Six strict tests were added and CI integration is pending. This does not complete logical turnEnd or process 9.


## Engine implementation checkpoint — logical turn Bomb / Field-HQ timers — CI #1522 passed — 2026-12-11

Added a pure snapshot transition for the Bomb and Field-HQ timer block inside `turnEnd()`. It applies the +0xA850 gate and entered-state mask, changes Bomb slot 7 to -1 on expiry and returns valid Bomb target indices, and returns Field-HQ AddSoldier requests before decrementing slot 8 and clearing the target at expiry. Six strict tests passed CI #1522 on exact SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native groups, 52 Python tests, SDL3 CTest 3/3. This is a logical-turn sub-operation, not a complete `turnEnd()` implementation or process-9 handler.


## Engine implementation checkpoint — turn-end reinforcement calculation — CI #1525 passed — 2026-12-11

Added an architecture-aware portable calculator for the `turnEnd()` primary-HQ reinforcement amount. `MapRouteRuntime` derives GetUpParam selector-0 input from the current 100 mutable BASE_DATA records and obtains Gold Mine count from the live type-6 state counter. It applies the exact signed-integer division order and preserves ARMv6/ARMv7 GetUpParam table differences. Four new test groups cover both profiles, the Gold Mine multiplier, owner transfer and invalid input rejection. CI #1525 passed on exact code/test SHA `e83cd96386b116cd219995f1e4a4c04990abff7a`: 325 native groups, 52 Python tests and SDL3 CTest 3/3. The helper returns the amount; native AddSoldier application, 999 cap/Sally adjustment and live turnEnd caller remain unimplemented.


## Engine implementation checkpoint — native AddSoldier algorithm — CI #1527 passed — 2026-12-11

Implemented the original AddSoldier operation beyond the prior post-cap writer. The pure calculator includes the owner-dependent 1/0 floor, individual 999 cap, faction-wide GetSoldier 999 cap using all occupied BASE_DATA soldier slots plus all 30 matching ARMY_DATA rows, and selector-2 100 combined Sally cap in the native order. MapRouteRuntime commits the final soldier slot and matching +0x8C delta, leaving +0xA0 unchanged. Complete 30-row army data and raw Sally inputs are mandatory; missing values are rejected. Nine new groups passed CI #1527 on exact SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native groups, 52 Python tests and SDL3 CTest 3/3. The live logical turnEnd caller is still unconnected.


## Engine implementation checkpoint — Fort and Gold Mine turn-end transforms — CI #1537 passed — 2026-12-11

`BaseRuntimeRecord` now retains the constructor-confirmed shared +0x24 timer (seed 0) and Shield +0x30 duration (seed 0). `MapRouteRuntime::applyTurnEndFortAndGoldMine()` applies Fort type5→type1 on the fifth logical turn-end and Gold Mine type6→type7 on the third, in native Fort-then-Gold-Mine pass order, with corresponding STATE_DATA type-counter transfers. It returns Fort popup/sound requests but does not execute those callbacks or the surrounding turnEnd dispatcher. Five new test groups passed CI #1537 on exact SHA `478ed1c02b62453a3dfa5c516c5432e357737af6`: 339 native groups, 52 Python tests and SDL3 CTest 3/3.


## Engine implementation checkpoint — entered-state turnEnd reinforcement orchestration — CI #1553 passed — 2026-12-11

`MapRouteRuntime::applyTurnEndReinforcementPass` now composes the gated entered-state Bomb / primary-HQ / Field-HQ portion of logical `turnEnd()`. It derives input from `StateDataRuntime`, computes one per-state architecture-specific amount, calls the native AddSoldier projection on the primary HQ and then an active Field HQ using that same amount, and commits Bomb/Field-HQ timer transitions. A staged copy makes the combined operation atomic when calculation, state data or AddSoldier validation fails. Four groups passed CI #1553 on exact SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native groups, 52 Python tests and SDL3 CTest 3/3; MapRouteRuntime has 97 groups. The live process-9/turnEnd caller, BombAnimation, Bombard and unconditional Fort/Gold-Mine callback dispatch remain unconnected.


## Engine implementation checkpoint — native BASE_DATA positions and Bomb target resolution — CI #1560 passed — 2026-12-11

The original MapData loader's deterministic BASE_DATA matrix/world positions are now represented by `BaseNativePosition` (+0x7C/+0x80 and +0x84/+0x88). `MapRouteRuntime::applyTurnEndReinforcementPass` resolves Bomb expiry target indices into native world points and returns ordered BombAnimation position requests; invalid indices fail atomically. Three new tests verify the 10×10 world mapping, target index 23 and invalid-target rejection. CI #1560 passed on exact SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests and SDL3 CTest 3/3. The actual BombAnimation host operation is still external.


## Logical turnEnd integration — next implementation boundary

`MapRouteRuntime::applyTurnEndReinforcementPass()` now derives its AddSoldier owner/+0x08 input directly from the owned 30-row ARMY_DATA table; no parallel external army snapshot is accepted. CI #1655 passed on SHA `0f639ef8265417385069ff59e15c51e1dd4c4b1d` with 379 native groups, Python 52/52 and SDL3 CTest 3/3.

The next bounded task is a caller-driven logical `turnEnd()` coordinator over the current runtime primitives. It must preserve sound3/EventCheck(4,1,0,0)/+A7F8 entry order; conditional entered-state reinforcement/Bomb/Field-HQ and BombAnimation; and unconditional Bombard→Fort callbacks (PopupSetIn+sound15 at each Fort conversion) → GoldMine. This coordinator is not a process-9 handler and does not provide missing Battle/AI/SetGameEnd/WarInfo owners.

## Logical turnEnd coordinator — implementation checkpoint

`GameEngineRuntime::runLogicalTurnEnd()` now exposes the new caller-driven coordinator. It preserves SE3/EventCheck/+A7F8 entry order, conditional entered-state reinforcement and BombAnimation, and unconditional Bombard/Fort callbacks/Gold-Mine tail. The coordinator uses explicit host methods for external sound, Script/EventCheck, BombAnimation, Bombard and PopupSetIn and rejects missing input before entry side effects. CI #1658 passed with 383 native groups, Python 52/52 and SDL3 CTest 3/3.

The remaining production gap is ownership: raw Game fields still arrive from the caller, Script/audio/BombAnimation/Bombard/Popup services are injected, and no actual Game/Script owner registers this method at the `TurnEndFunc → turnEnd()` callsite. Do not register process 9 until all process-9 operations are backed by their actual owners.

## Script EventCheck/queue portable projection — first native checkpoint — 2026-12-11

`core/script/script_event_runtime.hpp` now models the confirmed 16-entry Script queue/active event, ReserveScript idle and first-free paths, ScriptFuncEnd queue-head promotion, and the EventCheck index-zero search/reservation gate. Type-4 selectors 0/1 and type-5 one-shot/interval timer descriptor state are implemented; types 2/3, IsEventAppear, hasWinner, queue-full fallback and EventCtrl remain injected/open.

All three jobs in workflow [48802413009](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48802413009) passed on SHA `bee1b6f631d228a0c0f1ff4301743f97f7509bc8`: 399 native groups, Python 52/52 and SDL3 CTest 3/3. This module is not yet wired to live Game/MapData Script descriptors and does not make Process9 registerable.

## Story save cursor semantics — 2026-12-11

`Game::createSaveData()` writes `Game +0xA7E0 + 1` into StorySlot `+0x04` before the Result-stage transition increments the live cursor. `Game::updateResult()` performs that increment only after Result fade completion, and `loadSaveData()` restores the stored next-stage cursor directly. The final Story index 9 is not saved. This is now traced through both direct `createSaveData()` callers and both ARM slices in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 9. Do not subtract one during StorySlot restore.


## Outer suspend map cursor — 2026-12-11

The first Game cursor scalar in the outer suspend vector is mapped in ARMv6/ARMv7: vector elements 0 and 1 are literals 1 and 0; element 2 is a direct `Game +0xA7E0` push and therefore occupies NSData byte offset `+0x08`. `suspendLoad()` restores that same word into `Game +0xA7E0` before `GameStart(true)`. See `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.


## Outer suspend scalar prefix — 2026-12-11

The outer Game suspend vector now has an ARMv6/ARMv7 mapping for elements 0–10. It stores `Game +0xA7E0` directly at element2 / byte offset `+0x08`, then saves A844/A7EC/A7F0/A7F4/A7E8/A7F8/A7FC/A850 in elements3–10. `A844` restores before `GameStart(true)`; the remaining saved fields restore after. `A7E4` is passed by `startResumeGame(int)` rather than serialized. Exact addresses and raw-field caveats are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.


## Outer suspend payload prefix expansion — 2026-12-11

The exact Game suspend payload mapping is now verified through vector element 17 in ARMv6/ARMv7. After elements 0–10, the next entries are: 11 Manager +0x3C BGM source; 12 normalized Game +0xA87C 4/0 projection; 13 raw Game +0xA884; 14 raw Game +0xA800; 15 Game +0xA804 byte normalized on restore; 16/17 Game +0xA808[0]/[1]. Manager element 11 is consumed as a BGM argument via Game::playBgm rather than copied directly back into Manager; process 8 may replace it with literal 3. Exact addresses and branch rules are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 3. Next open range begins at element 18.


## Outer suspend payload mapping through STATE_DATA — 2026-12-11

`Game::suspendSave()` / `suspendLoad()` now have exact paired ARMv6/ARMv7 outer-vector mapping through element 206. Elements 18–46 contain the remaining Game scalars and arrays; elements 47–206 are four packed 40-word STATE_DATA records (160 words total) restored to Game +0x5450..+0x5700 with source stride 0xAC. The A810 int→bool and A828 byte normalization rules are preserved. Full address tables are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, sections 4–5. The next outstanding payload block starts at element 207 with the 100-row BASE_DATA projection.


## Outer suspend BASE_DATA projection — 2026-12-11

The 100-row BASE_DATA suspend payload has been mapped in ARMv6/ARMv7. A 100 × 0xB4 memcpy from Game+0x5700 is an intermediate stack staging copy; the actual outer vector stores 35 words per row (140 bytes): +0/+4, +8[5], +8C[5], +A0[5], +1C..+30 (six words), +34[4], +44[4], +54[4]. The third array at +0xA0 is pending-send and is included. Ten words +0x64..+0x88 are omitted. Elements 207–3706 cover all 100 rows; restore writes the same projection to Game+0x5700..+0x9D50 using 0xB4 row stride. See `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6. The next payload block starts at element 3707 and contains ARMY_DATA.


## Outer suspend ARMY_DATA block — 2026-12-11

All 30 ARMY_DATA records are now mapped in the outer suspend vector in ARMv6/ARMv7. Each contributes fourteen words (`+0x00..+0x34`) and uses the exact `0x38` in-memory stride; payload elements 3707–4126 (420 words, `0x690` bytes). `suspendLoad()` restores the complete 14-word rows at `Game +0x9D50`. If Sally `+0xA698` is active, the selected temporary snapshot row (`+0xABB8`) has only +0x00/+0x04 set to -1; live state is untouched, and the saved values are restored as-is. See `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 7. Next outer payload entry is 4127 (camera/Game auxiliary values).


## Outer suspend camera auxiliary projection — 2026-12-11

The five Game-owned entries after ARMY_DATA are now mapped in both ARM slices: vector elements 4127–4129 are A644/A648/A64C saved as signed integer hundredths then restored as float32/100; element 4130 is raw A688; element 4131 is byte A88C with nonzero→1/zero→0 restore. `setScrollLimit(restored A644)` runs after camera restoration. The Script component vector is appended starting at element 4132. See `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 8.


## EventText / EventData field lifecycle — 2026-12-12

The four 32-bit fields of each `Scene::EventText::EventData` record are now traced through both ARM slices. Field 0 selects rendering route; field 1 is the message key and secondary map-specific name override selector; field 2 is the primary name lookup/cache key; field 3 controls the portrait sub-rectangle for low name IDs. The exact `getName(field2,field1)` order, the two direct Script producer paths, text-page versus record lifecycle, and vector clear boundary are documented in `docs/EVENT_TEXT_DATA_LIFECYCLE_NOTES.md`. The suspend copy continues to preserve the four words raw. The low-ID face-atlas table and field-3 producer value domain remain open.

## EventText face-coordinate and native command-string census — 2026-12-12

The native nested Script strings are marker + payload; the signed payload-length byte is excluded. The corrected census shows all 605 opcode1 resulting strings are 13 bytes. generalMessageScript field3 is dynamically read as cmd[6+generalId] + generalOffset[generalId]; six commands in tgs2009_map.dat section 13 read beyond that string because the loaded general IDs are 10, 9, and 8. Opcode0 field3 is direct unsigned command byte +4, with its complete corpus domain recorded in EVENT_TEXT_DATA_LIFECYCLE_NOTES.md. Both ARMv6 and ARMv7 low-ID face tables and high-ID two-column grid formulas are confirmed and identical. Correction: the prior alleged V6 __cfstring discrepancy came from an arithmetic mistake; the PC-relative address resolves to the matching __TEXT,__const table at 0x10073C. The remaining open work is to resolve real per-record nameId values through Event::Map::getNameId.

## EventData name-ID lookup checkpoint — 2026-12-12

The original ARMv6/ARMv7 `Event::Map::getNameId()` dictionary is now decoded in `docs/EVENT_NAME_ID_MAPPING_NOTES.md`: all Story, Tutorial, Epilogue and Free Map/Network vectors, key selection and fallback predicates are recorded. The next research item is the corpus join between all actual opcode-0/opcode-1 records in the 66 terminating DAT sections and their runtime mode/map/state/generalId lookup keys; this remains a research task and is not claimed complete.


## EventData name-ID corpus checkpoint — 2026-12-12

`docs/EVENT_NAME_ID_CORPUS_AUDIT.md` joins all actual opcode-0/opcode-1 records in the terminating DAT corpus to the current resource-selector evidence and the native name-ID vectors. It resolves all 839 opcode-0 records in Story/Tutorial/Free Map domains (838 indexed lookups plus one negative `field2` no-name sentinel), with zero nonnegative out-of-range indexes; it classifies 711 archive-only/unmapped opcode-0 records. Of the 597 Free Map opcode-1 records, 24 in Free Map ID32 are fully resolved from header-seeded general IDs 6/4 and the other 573 are expressed in terms of user-selected FreeModeData general IDs. Eight TGS archive records are kept separate, including the six native out-of-string dynamic accesses. Network selector5 is not silently aliased to mode1; its EventText/name lookup path remains open.


## Engine implementation checkpoint — conditional EventDataInit appearance — CI #2017 — 2026-12-12

The portable EventDataInit implementation now honors native IsEventAppear for type-0/type-1 records with nonzero descriptor +6 through the existing optional GameEngineHost Script predicate seam. A +6==0 record is unconditional true; a nonzero condition with true reserves/writes the deferred slot as appropriate, false skips it, and missing/unknown predicate outcomes fail explicitly without partial snapshot mutation. GameApplication::createFromFreeMapFile() passes the host service into bootstrap.

Five new native tests cover type-0/type-1 true, false suppression, unknown/failure atomicity and queue capacity; two GameApplication integration tests cover the supplied host and unknown-predicate failure. GitHub Actions [#2017](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48916538150) passed exact main SHA 4d039c5aa828506db90d05ee28c0961c2d63efba: native-progression-tests, python-tests and sdl3-platform-build all success. Native logs include 28 Free Map Script event test groups and 40 GameEngineRuntime groups.

This is not a full ConditionCheck implementation: the semantics of the condition expression and its Game/STATE_DATA-backed dependencies remain external. Research-only progress stays frozen at approximately 70%; no playable-port claim is made.


## Engine implementation checkpoint — EventCheck IsEventAppear fast path — CI #2023 — 2026-12-12

ScriptEventRuntime::eventCheck() now checks the retained raw descriptor +6 byte before invoking the IsEventAppear host. If +6==0, the predicate succeeds immediately without a host call, matching the native IsEventAppear body. Nonzero +6 preserves injected true/false/nullopt behavior; a synthetic decoded descriptor without raw bytes continues to require the host rather than assuming an unconditional appearance.

Three regression groups exercise both fast-path and injected paths. GitHub Actions [#2023](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917000522) passed exact SHA b903d8250b6fd526bc0948bfaf9832f9c3cee17a: native progression, Python and SDL3 platform jobs all succeeded. Native test output includes 28 Free Map Script groups and 43 GameEngineRuntime groups.

Next implementation area: EventText name-ID lookup using the already documented ARMv6/ARMv7 mode/map vectors and joined DAT corpus. Keep selector 5 unregistered and return an explicit missing-key result; do not infer a fallback.


## Engine implementation checkpoint — EventText name-ID runtime integration — CI #2033 — 2026-12-12

Added the native numeric name-ID table projection in `core/events/event_name_id_lookup.hpp` and connected it to engine-owned `ScriptEventTextRuntime` through derived accessors for a record index and the current cursor. The implementation preserves mode/map key routing, both Free Map bit masks, vector lengths, negative field2 sentinel, and separate field1 override behavior. Explicit statuses distinguish a missing mode/map key from an invalid Free Map ID and a portable vector bounds failure.

The current record follows the append/change and seek-bar selection paths. The four raw EventData words and suspend snapshot layout are not modified. Network selector 5 remains an unregistered dictionary key; no Free Map alias is used.

GitHub Actions [#2033](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917654603) passed exact SHA `3b4b833659e71e77950473383daae93340b1ff93`: native-progression-tests, python-tests and sdl3-platform-build all succeeded. Native logs: 7 standalone lookup groups, 13 EventText runtime tests, 43 GameEngineRuntime test groups.

Still not implemented: the independent Event::Data/getMessageId dictionary, localized strings, face texture creation, animation and dialogue rendering. Research-only estimate stays frozen around 70%.


## Engine implementation checkpoint — EventText face-coordinate projection — CI #2043 — 2026-12-12

Added the numeric projection of native `getFaceCoord(field3,nameId)` and connected it to the EventText-owned raw records. Seven low-name offsets and signed-delta behavior match ARMv6/ARMv7; high-name IDs use the two-column grid and ignore field3. Rectangle dimensions are exact IEEE-754 binary32 constants. Runtime resolution uses the final post-override name ID and retains separate outcomes for no-name and dictionary-unavailable records.

GitHub Actions [#2043](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918094252) passed exact SHA `1ff62ed79abd58e7c75df78ea60be971101b38bc`: native progression, Python and SDL3 platform jobs all succeeded. Native output: 17 Script EventText runtime tests, 7 name-ID lookup groups, 4 face-coordinate groups, and 43 GameEngineRuntime groups.

Still open: Event::Data/getMessageId dictionary, localized strings, face texture creation and dialogue rendering. Research-only estimate stays frozen around 70%.


## Script EventFlag opcode 4 — engine integration — CI #2058 — 2026-12-12

Script opcode 4 now routes through `ScriptEventFlagCommandHost` to the shared `executeEventFlag()` implementation. The five-byte native command string is decoded as signed group, signed BE16 bit index, and signed operation. The Script-owned snapshot now contains all 8+1+16 native words and round-trips them through `GameEngineGlobalsSnapshot`.

All operations and invalid-address semantics are preserved. For valid group-2 operations except check, the host receives the complete post-mutation 16-word array. The engine requires an injected persistence service and exposes explicit missing/failed-host errors; staged state and command cursor are not committed on persistence failure. The end-to-end GameEngine test covers opcode dispatch from `GameEngineRuntime::update()` through EventCtrl/router and checks persistence callback arguments/order.

GitHub Actions [#2058](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918799026) passed exact main SHA `fa9cb097274e8766f321141a2b19e0af6b80409b`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs report 11 Script EventFlag command groups and 45 GameEngineRuntime groups.

**Boundary:** this repository does not yet contain a concrete `SaveData::Skip` implementation. The save operation remains an explicit injected `GameEngineHost` service; group-2 mutations fail atomically without it. No disk-persistence claim is made. Numeric flag-bit meanings remain unlabeled. The research-only estimate remains frozen around 70%.


## ConditionCheck category 1 — built-in EventFlag evaluation — CI #2072 — 2026-12-12

Nonzero descriptor +6 with category byte +7 equal to 1 now evaluates natively from the Script-owned EventFlagState: signed BE16 bit index +8..+9, group selector +10 low seven bits, expected state +10 high bit, EventFlag operation 3. Invalid native addresses return zero and are compared against the expected state as in the original implementation. The read uses a copy and is side-effect-free, including for group 2; no persistence callback is invoked.

The evaluator is wired to both Free Map EventDataInit and engine EventCheck. Categories 0 and 2–5, and synthetic descriptors without a raw byte image, retain the injected host path.

GitHub Actions [#2072](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919417787) passed exact SHA `12b82c9056ae7512adbf25fa41cbf3b7b0837088`: native progression, Python and SDL3 jobs all succeeded. Logs: 32 Free Map event groups, 48 GameEngineRuntime groups, and a five-group dedicated ConditionCheck/EventFlag target.

Next bounded target: ConditionCheck category 5 using the already-owned optional Game +0xA7EC entry-state mask. Category 2 item-count lookup and category 4 STATE_DATA lookup remain external-owner boundaries until those data stores are connected to GameEngineRuntime.


## ConditionCheck category 5 — Game +0xA7EC entry-state mask — CI #2084 — 2026-12-12

Implemented the native category-5 predicate from the owned optional Game +0xA7EC mask. Descriptor +8 selects bit 0..31 and descriptor +9 is compared directly with its 0/1 value. The helper is active only for nonzero +6 and +7==5. Missing masks and indexes >=32 retain the injected predicate fallback; no zero default or shift rule is fabricated.

The same optional mask is passed from GameEngineHost into Free Map EventDataInit and seeded into engine-owned GameEngineState; runtime EventCheck uses the same Game field. GameEngineGlobalsSnapshot copy/restore keeps it.

GitHub Actions [#2084](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919907795) passed exact SHA `53e6754d9f564c63b22fb821f325ee6e9de887ba`: native, Python and SDL3 jobs all succeeded. Native outputs include 8 ConditionCheck predicate groups, 33 Free Map Script groups and 49 GameEngineRuntime groups; SDL3 integration passed 9 GameApplication bootstrap groups.

Next: ConditionCheck category 4 using STATE_DATA main-head data already owned by MapRouteRuntime::stateDataRuntime(). Category 2 item-count inventory and full category 3 base predicates remain open until all required inputs can be proven and supplied.


## ConditionCheck category 4 — exact native comparison confirmed — 2026-12-12

Paired ARMv6/ARMv7 instructions resolved the prior prose ambiguity. `isHeadEmpty` returns 1 exactly when STATE_DATA +0x04 is -1. ConditionCheck category 4 does not simply accept an arbitrary-byte inequality: it branches on the returned head-empty bit, accepts only expected bytes 0/1, and returns true exactly when payload +9 equals head presence (`mainHeadBaseIndex != -1`). Values 2..255 return false in both branches.

Exact ARM sites and the truth table are recorded in `docs/SCRIPT_EVENT_FLAG_RUNTIME_NOTES.md` and corrected in `docs/MAP_EVENT_NOTES.md`. This was re-read from the supplied universal executable; archive and executable SHA-256 values are documented in the technical note.


## ConditionCheck category 4 — STATE_DATA head-presence — CI #2102 — 2026-12-12

Implemented paired ARMv6/ARMv7 ConditionCheck category 4. The predicate reads descriptor +8 STATE_DATA index and +9 expected head-presence byte. It returns true only for expected byte 0/1 matching `mainHeadBaseIndex != -1`; expected bytes greater than one return false. Four optional head-base indices are supplied from the MapRouteRuntime-owned StateDataRuntime, and Free Map bootstrap derives the same initial values from the exact MapState before EventDataInit.

The path is active in both EventDataInit and runtime EventCheck, with host fallback for unavailable state or indices outside 0..3. It does not mutate StateData or Script flags.

GitHub Actions [#2102](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48920956274) passed exact SHA `d6548666e19ef7561797998933907a41319fb4fd`: native progression, Python and SDL3 jobs all success. Logs: 11 ConditionCheck groups, 34 Free Map Script groups and 50 GameEngineRuntime groups. GameApplication factory integration test also passed as part of the SDL3 job.

Next candidate: ConditionCheck category 3, using the existing MapRouteRuntime BASE_DATA and STATE_DATA owner/head projections. Category 2 item-count lookup still lacks an owned inventory store.


## ConditionCheck category 3 — paired ARM predicates confirmed — 2026-12-12

ARMv6/ARMv7 category-3 callee bodies are now audited. Subtype 0 compares BASE_DATA +0x04 ownerStateIndex with payload +10 minus one (without checking occupancy); subtype 1 compares STATE_DATA +0x04 mainHeadBaseIndex against payload +8; subtype 2 checks BASE_DATA +0x00 baseTypeIndex == -1 and compares that boolean with payload +10==1. Unknown subtype values return true in both ARM versions, correcting the old note which said false. Exact instruction addresses are recorded in SCRIPT_EVENT_FLAG_RUNTIME_NOTES.md.

The required data already belongs to MapRouteRuntime (BaseRuntimeState and StateDataRuntime), so category 3 can be implemented without adding a fake predicate service. Invalid owner array indices remain host fallback.


## ConditionCheck category 3 — BASE_DATA / STATE_DATA integration — CI #2120 — 2026-12-12

Implemented all native category-3 subtypes with paired ARMv6/ARMv7 semantics. The Script predicate receives only 100 raw BASE_DATA owner/type values and four optional STATE_DATA main-head indices. Subtype 0 compares raw owner to payload +10 minus one without an occupancy gate; subtype 1 compares a STATE_DATA head-base with payload +8; subtype 2 tests baseTypeIndex == -1 against payload +10 == 1. Expected values >1 are false for subtype 2, and unknown signed subtype values return the native default true.

The predicate is integrated into Free Map EventDataInit and runtime EventCheck. Bootstrap builds the owner projection from the same MapState that the long-lived MapRouteRuntime later owns; runtime EventCheck reads current BaseRuntimeState and StateDataRuntime values. Missing owner data and indices outside native array extents remain injected-host paths.

GitHub Actions [#2120](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48921991492) passed exact SHA `380c7693108c0dc5d89cefeeb86297fca6977560`: native progression, Python and SDL3 jobs all succeeded. Logs: 17 predicate groups, 35 Free Map Script groups and 51 GameEngineRuntime groups.

Still open: category 2 needs a real owned inventory/item-count source; SaveData::Skip disk persistence remains an external injected host. No data or save behavior is fabricated.


## ConditionCheck category 2 — raw STATE_DATA inventory integration — CI #2146 — 2026-12-12

Category 2 now reads the native five-slot STATE_DATA inventory through the existing raw owner. The new read-only `StateDataRuntime::copyItemInventorySnapshot()` distinguishes a complete imported 4×5 inventory image from an unavailable one; MapState-only construction does not fabricate empty slots.

The Script evaluator parses signed state selector +8, exact item value +9 and strict threshold +10. Selector -1 aggregates all 20 slots; 0..3 counts one five-slot row; invalid state or missing raw snapshot remains host fallback. The implementation uses exact 32-bit stored item IDs and does not apply the separate last-digit item-class comparison.

Free Map EventDataInit and runtime EventCheck both consume this inventory. GameApplication accepts an optional complete STATE_DATA image from GameEngineHost, uses it for bootstrap EventDataInit, and installs the same image into the long-lived MapRouteRuntime. No shadow inventory store or separate guessed count is introduced.

GitHub Actions [#2146](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48924660371) passed exact SHA `ee5de4149af5d8f1db88275b1c4db9d40ac9d5e4`: native progression, Python and SDL3 platform jobs all succeeded. Native logs: 119 MapRouteRuntime, 38 Free Map Script, 21 ConditionCheck predicate and 52 GameEngineRuntime groups. SDL3 Application host integration tests also passed.

Research-only estimate remains frozen around 70%. This implementation does not supply an inventory snapshot to the application by itself: the real save/game owner must provide `GameEngineHost::scriptInitialStateDataSnapshot()`; without it, category 2 stays injected-host fallback.


## Script ConditionCheck category 0 — partial expression runtime integration — 2026-12-12

Added the category-0 evaluator and connected it to both EventDataInit and runtime EventCheck. It decodes signed variable selectors, signed BE16/BE32 operands and all six comparison operators. The optional second GetExpressionVariable operand is read only when byte +12 equals exactly 1. Current engine-owned source providers cover Game turn count, neutral and per-state base counts, STATE_DATA team index, and general ID (regulation override first, raw STATE_DATA otherwise).

A native false result suppresses an event and cannot be overridden by an injected host true. Missing source owners continue to use the host fallback. Types/arguments still explicitly unavailable include GetAliveStateCount, Game +0x10/30, GetSoldierCount, event-army getters and Script +0x78. No similarly named soldier-count method is substituted without proof.

Validation corrections: the Free Map false fixture now places immediate BE32 value 4 at descriptor +17 rather than +14 and runs its unknown-source fallback assertions; the GameEngine category-0 fixture now sees a forward declaration for its shared timer-descriptor helper. The exact current CI is workflow #2168 on the post-fix commit; do not claim success until all jobs complete.


## ConditionCheck type-2 source resolved — original binary verified — 2026-12-12

Recovered and inspected the original universal Mach-O from the Library. In ARMv6 and ARMv7, `Game::getSoldierCount(int) const` is an unconditional tail-call to `Game::GetSoldier(int) const`; ExpressionVariable type 2 passes argument minus one. The exact native aggregation is now documented: neutral state reads BASE_DATA slot 4 across occupied rows only and returns before scanning armies; states 0..3 sum their matching BASE_DATA slot then every matching-owner ARMY_DATA +0x08 word. Signed additions use native 32-bit wrapping.

This closes the earlier method-identity research question. The next code change will use MapRouteRuntime's existing 100 base records and complete 30-row army image, not a second snapshot or the distinct GetBaseSoldier API. Incomplete army rows remain unavailable rather than being treated as empty.


## ConditionCheck type-2 GetSoldierCount integration — CI #2189 — 2026-12-12

Implemented the native Game::getSoldierCount aggregate over existing BASE_DATA and ARMY_DATA projections. Its native GetSoldier semantics are preserved: neutral state -1 sums slot 4 of all occupied bases and does not scan armies; states 0..3 sum their base slot followed by +0x08 from every matching-owner row in the complete thirty-row ARMY_DATA table. Native 32-bit arithmetic and incomplete-snapshot behavior are preserved.

Category-0 type-2 arguments 0..4 now resolve from owned MapRouteRuntime data in GameEngine EventCheck and Free Map EventDataInit. The factory can receive an optional raw initial army snapshot from GameEngineHost; otherwise faction-dependent values remain unavailable and use host fallback, while neutral values remain computable.

GitHub Actions [#2189](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48928132090) passed exact SHA `7f33e0067ff4970559fb08040851c0c21207b399`: all native, Python and SDL3 jobs succeeded. Test outputs include 123 MapRouteRuntime groups and 56 GameEngineRuntime groups.


## ConditionCheck type-0 argument 0 — native owner traced — 2026-12-12

Resolved the exact `GetAliveStateCount()` implementation and four-flag lifecycle from both ARM slices. It counts only mask-selected states whose Game-owned ruin flag is false. SetGameEnd marks a state ruined when GetSoldier returns zero; GameStart(false) clears four bytes, while GameStart(true) preserves them. suspendSave serializes all four and suspendLoad restores them after GameStart(true).

The portable runtime still needs an owned optional four-bool ruin-state snapshot. Unknown flags must remain unavailable and use the injected appearance predicate; no default all-alive state is allowed.


## ConditionCheck type-0 GetAliveStateCount — engine-owned ruin flags — CI #2210 — 2026-12-12

The portable category-0 type-0/argument-0 path now calculates native `Game::getAliveStateCount()` from Game +0xA7EC and the four Game +0xA810 ruin flags. The flags are optional engine-owned state and participate in `GameEngineGlobalsSnapshot`; the host import explicitly supplies either fresh-game flags or the four suspend-restored values. Free Map EventDataInit and runtime EventCheck both consume this same owner. Missing state remains unavailable, while a known native false is final and is not overridden by host true.

GitHub Actions [#2210](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48963808926) passed exact main SHA `df96908a3eaee7d29948baa3b79f63f2bb4f276a`: native, Python and SDL3 jobs all succeeded. Native outputs: 41 Free Map Script groups, 27 ConditionCheck predicate groups, 59 GameEngineRuntime groups. SDL3 CTest: 3/3 passed including `game-application-bootstrap`.

The #2206–#2210 failures were confined to the alive-state test fixture. It was corrected to create forty descriptors inside the one Free Map section actually selected by the factory; no production resource-selection behavior was changed. Full run/failure history is in `docs/HANDOFF.md`.

Remaining category-0 candidates (Game +0x10/30, current event army, Script +0x78) are not assumed resolved. Continue only when writers, owner lifecycle and suspend semantics are proven. The frozen research-only estimate remains around 70%; this is not a playable-port claim.


## ConditionCheck type-0 argument 2 — Script timer value — CI #2221 — 2026-12-12

Corrected the native GetExpressionVariable source to signed Script +0x10 divided by 30. The current engine already owns this word as optional `scriptTimerValueA714`; it is now passed into the shared expression resolver for both runtime EventCheck and Free Map bootstrap via a new optional GameEngineHost initial-value getter. The same optional value is retained in the long-lived engine state. A missing source remains unknown, while signed division truncates toward zero.

GitHub Actions [#2221](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48964949222) passed exact main SHA `488d308212d50de6632c1ea9c8bab5ee91729087`: native progression, Python and SDL3 jobs all succeeded; SDL3 CTest 3/3. Native logs report 41 Free Map Script groups, 27 ConditionCheck groups and 61 GameEngineRuntime groups. The exact ARMv6/ARMv7 pointer/offset evidence is now in `docs/MAP_EVENT_NOTES.md`.

Next owner audit: GetExpressionVariable type 6's 20 signed words at Script +0x78. Inspect constructor/reset/suspend state and all opcode-5/expression-action-6 writers before adding an owned snapshot; don't initialize unknown words to zero.


## Script +0x78 substitution-array lifecycle — source audit checkpoint — 2026-12-12

The twenty signed words are read by GetExpressionVariable type 6 and written by both opcode 5 substituteScript and expressionScript action selector 6. They are also fully included in Script getSuspendSaveData/setSuspendSaveData. However, the fresh Game allocation is not zero-filled, Base constructor only writes its vptr, and neither Script constructor nor ScriptInit writes Script +0x78..+0xC7. Therefore fresh untouched slots are uninitialized and must stay unknown in the portable runtime. The correct model is twenty optional signed words; known writes/restores establish only the proven slots.

The full ARMv6/ARMv7 instruction evidence and save ordering are recorded in `docs/MAP_EVENT_NOTES.md`. Next step is to add this optional-slot model to ScriptEventRuntimeSnapshot and the expression resolver, then implement the action-6 writer without fabricating unknown slots or RNG.


## Script GetExpressionVariable type 6 — owned optional slots — CI #2237 — 2026-12-12

The engine now owns the twenty signed Script substitution words at `+0x78..+0xC4) as optional per-slot values inside `ScriptEventRuntimeSnapshot`. Fresh construction retains all slots as unknown, matching the absence of native constructor/ScriptInit writes. The shared expression resolver reads type-6 indexes 0..19 only when their slots are known; invalid indexes return native zero.

A complete validated 72-word Script suspend component restores exactly words 31..50 into these slots. Partial/oversized vectors do not mutate the existing known mask. Both Free Map EventDataInit and runtime GameEngine EventCheck consume the same Script-owned optional values; missing values use the existing predicate-host fallback rather than zero. GameEngine snapshot copy/restore includes the values and known mask.

GitHub Actions [#2237](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966363263) passed exact SHA `b54b6fa40b7349c9c347519a6b2884d1eb7fcb6a): native progression, Python and SDL3 jobs all succeeded. Native logs: 43 Free Map Script groups, 7 type-6 reader/suspend groups, 63 GameEngineRuntime groups.

Next: implement expressionScript outer action selector 6 writes for operations 0/1/2, then operation 3 only through the separate Script-local Common::Rand service. Opcode 5 remains blocked on the concrete BASE_DATA/Sally/event-army owner; it must not fabricate a soldier count. Research-only estimate stays frozen around 70%.


## Script expressionScript action 6 — implementation checkpoint — CI #2250 — 2026-12-12

The portable Script action-6 writer is now connected to EventCtrl. It decodes the immediate or expression-variable RHS, reads/writes only the selected optional Script +0x78 slot, requires a known old value for add/subtract, and models native signed 32-bit wrap without undefined C++ overflow. Synchronous success/no-op leaves the cursor for ScriptFunc's common postamble.

Operation 3 uses a dedicated Script-local RNG host. The host supplies one raw uint32 from Script's own MT stream; the portable handler applies the native `(output >> 4) % (rhs+1)` transform. A non-positive bound returns zero without a draw. A missing positive-bound RNG service or missing raw output fails without changing the slot or cursor. The Game RNG is not reused.

GitHub Actions [#2250](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966999354) passed exact SHA `6dbb079cddd060d96b72c385f1fe82e21c99477a`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs report 14 expressionScript action-6 command groups and 66 GameEngineRuntime groups.

Next: check if current BASE_DATA, STATE_DATA team-index, Sally raw fields and provisional ARMY_DATA row provide every input for opcode 5 `substituteScript`. Implement observed selectors 0 and -1 only where every value is owned; keep the other selector/Sally branches explicit unavailable if not. Research-only estimate stays frozen around 70%.


## Script substitution array writers — opcode 5 integrated through GameEngine EventCtrl — CI #2280 — 2026-12-12

The Script-owned twenty-word array at +0x78 now has all three relevant portable paths connected: type-6 expression reads, expressionScript outer action selector 6 writes, and opcode-5 `substituteScript` writes. The action-6 implementation and RNG contract are documented in `docs/SCRIPT_EXPRESSION_ACTION6_RUNTIME_NOTES.md`; the native array/writer offsets and corpus evidence are in `docs/MAP_EVENT_NOTES.md`.

Opcode 5 is implemented in `core/script/script_event_substitute_command.hpp` and injected into `ScriptEventTextCommandRouter`. `GameEngineRuntime::currentScriptSubstituteInputs()` reads:
- per-base signed soldier words and owner indexes from the owned BASE_DATA projection;
- each STATE_DATA team index;
- Game Sally raw fields (active state, selected base, mode flag and provisional army index);
- provisional ARMY_DATA +0x08 soldier counts from the MapRoute army rows.

This uses one owner set at the command's actual EventCtrl call point. Free Map/GameApplication bootstrap accepts optional raw BASE_DATA, STATE_DATA, ARMY_DATA and Sally snapshots through the existing GameEngineHost seam, validates the snapshots, seeds the temporary EventDataInit MapRoute, and installs the same snapshots into the persistent runtime. A malformed complete BASE_DATA snapshot fails bootstrap rather than partially replacing the owned projection.

The handler preserves the native destination check and selector behavior. Destination values >19 return synchronously before BASE_DATA access. Selector -1 reads slot 4 and skips Sally. Selectors 0..3 read their matching signed slot and only enter the Sally predicate when the selector matches the active state. Selector 4 wrap-sums all five words and always evaluates Sally. `IsSallyBase` requires the enabled Sally byte, an occupied base owner, selected-base equality, and equality of the base owner's and active state's team indexes. A true predicate adds the soldier count at the provisional ARMY_DATA row. Required unknown input is not converted into zero/false; the operation fails without writing the destination slot. Native 32-bit addition is modeled with defined wrap arithmetic.

CI #2280 passed exact current main SHA `13c1ba56162c290602b5a39d7c3a8a7000b33b14`: native progression, Python and SDL3 jobs all succeeded. Native outputs include 17 Script substituteScript command groups and 68 GameEngineRuntime groups; SDL3 CTest passed 3/3. The full Engine EventCtrl test covers BASE_DATA selector 3 (40 troops) plus provisional ARMY_DATA (20 troops) and verifies Script slot 6 becomes 60. The incomplete BASE_DATA regression proves missing selector data stays unknown and preserves the event/cursor. The opcode-5 command tests also cover the neutral selector, selector 4, selector-specific Sally, missing Sally/team/army sources, invalid destination, wrapping and dedicated router dispatch.

**Remaining adjacent expression owner:** GetExpressionVariable type 5 reads Game's current event army through `getEventArmyUser()`, `getEventArmySoldier()`, and `getEventArmyDestBase()`. The selector mapping is documented, but its current event-army owner/lifecycle still needs to be tied to the portable GameEngine snapshot. This is distinct from Sally's transient provisional army index (+0xABB8); do not conflate the two.


## Script GetExpressionVariable type 5 — canonical EventArmy owner integrated — CI #2287 — 2026-12-12

The portable type-5 resolver is now wired to the native Game +0xA800 current event-army selector and the selected MapRouteRuntime ARMY_DATA row. The selector's one canonical runtime owner is `BombItemRuntimeState::matchArmyIndex`, already included in `GameEngineGlobalsSnapshot`; no duplicate GameEngineState field is maintained. This same field is read after EventCheck type-3 success, after GameStart(false), and after BombItem/ArmyInit mutation.

Type-5 arguments 0/1/2 read the selected ARMY_DATA row +0x00 owner, +0x08 soldiers and +0x14 destination. Known -1 yields native zero; unknown selector, invalid active index or unowned active row does not invent a value. A live ConditionCheck test verifies type-5 expression evaluation through EventCheck, and the 71-group GameEngineRuntime suite covers selector bounds, native unsupported-argument zeros, known absent sentinel, row ownership, type-3 writer timing, GameStart/ArmyInit and snapshot round-trip.

The cross-system regression proves one owner is shared by the expression resolver and the post-lava BombItem path: a Sally provisional army is read through type 5, then BombItem zero-soldier resolution runs ArmyInit and clears `matchArmyIndex` to -1; the subsequent type-5 read sees the native absent state. This prevents a second stale +0xA800 copy.

CI #2287 passed exact current main/test SHA `57018eff6e72f7a372bc1480429281a62d8feac5`: native progression, Python and SDL3 jobs all succeeded. The native log includes `[PASS] 71 GameEngineRuntime test groups`.

**Next distinct Script task:** implement `Script::expressionScript` outer selector 5 against the current event-army owner. This is separate from outer selector 6 (Script +0x78 array) and from opcode 5 `substituteScript`. Its three subselectors mutate ARMY_DATA owner +0x00, soldiers +0x08 with Game::GetSoldier's 999 cap / reservation release / ArmyInit path, and route reversal (+0x0C/+0x10/+0x14/+0x18/+0x1C). Paired ARM disassembly and exact transformations are recorded in `docs/MAP_EVENT_NOTES.md`. Research-only estimate remains frozen near 70%.


## Script expression outer selector 5 — current EventArmy mutation integrated — CI #2301 — 2026-12-12

The portable `Script::expressionScript` outer selector 5 path is now implemented. This is separate from Script +0x78 selector 6 and opcode-5 `substituteScript`.

- Dedicated `ScriptExpressionAction5CommandHost` is wired through `ScriptEventTextCommandRouter` and GameEngine EventCtrl.
- Subselector 0 mutates current ARMY_DATA owner +0x00; subselector 1 mutates soldiers +0x08 and enforces the Game::GetSoldier state-wide cap of 999; subselector 2 reverses the ARMY_DATA route and progress.
- Zero/negative final soldiers release only the selected route owner's reservation bit, then call the same partial ArmyInit path that clears Game +0xA800 only for the matching current army.
- The reservation release is idempotent for a valid key. A GameScene regression verifies the case where the owner bit is already clear and the ArmyInit still completes.
- Selector 5 and selector 6 share a mutable expression-variable input object. After an army mutation, a following selector-6 expression RHS using type 5 sees the new owner value.
- All three paths use the canonical Game +0xA800 source: `BombItemRuntimeState::matchArmyIndex`.

CI #2301 passed exact source/test SHA `552f375220821f97806a9ac6a97dda83d49b6aad`: native progression, Python and SDL3 all succeeded. Native test logs report 20 expressionScript action-5/action-6 command groups and 74 GameEngineRuntime groups.

Next adjacent expressionScript paths are the state-record actions 3 and 4: native notes show action 3 conditionally calls Game::BetrayFunc and stores a STATE_DATA word, while action 4 writes a STATE_DATA +0x14 field. Trace the paired ARM callers and exact state-data ownership before adding those command hosts. Research-only estimate remains frozen around 70%.

## Sally-mode offset audit — additional updateSelectableBase reader — 2026-12-12

The direct ARMv6/ARMv7 census has identified an additional `Game +0xA698` byte reader in `Scene::Game::updateSelectableBase()` (ARMv7 `0x0E5A8`, ARMv6 `0x0EEF4`). It returns immediately for a zero flag; when the flag is nonzero it advances/clamps the adjacent binary32 `Game +0xA618` field in 0.1 steps according to `Game +0xA614`. This is a read/update gate, not a lifecycle store. See `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 9. The broader direct offset census remains active.


- Story transform checkpoint: `GameSceneInit` stores 0.5f at Game+42564 on ARMv6/ARMv7. All six stage getters use the selected `Scene::Matrix` object's two pointers to 11-element integer/float arrays. Matrix[0]=(5,5) and the full 40-entry index table is identical across slices; all six 11-element tables are recovered and byte-identical across ARMv6/ARMv7; see `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.

- Story Matrix[0] numeric geometry is recovered: width 1247, height 1023, scroll max X/Y (-3.2, 4.48), scroll offset X/Y (4.2, 5.6). All six 11-value table byte spans match across slices. Remaining task: decode VFP formula and calculate final view target; see `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.

- Story worldToViewPos math is now decoded and matched between ARMv6/ARMv7. The V7 +64 world-anchor offset is a confirmed final-target delta (-0.0256616,+0.0738221) at initial scale 0.5; exact event-time targets remain dependent on dynamic Game+42564 zoom state. See `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.

- Game map scale is dynamically zoomable but clamped to [0.5,1.0] by updateZoom. The V7/V6 view-target delta from the extra +64 anchor depends on the live scale; endpoint values are recorded in `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`. Exact Story event-time scale remains to be correlated with script/zoom chronology.

- GameScene's EventCtrl/MapScrollFunc phase precedes normal updateZoom. An active script bypasses the normal gameplay zoom tick, but direct pinch/double-tap input handlers may still change scale. Selector-specific input gating is the remaining event-time scale question.

- Script-time scale may still be changed by direct pinch: child selectors 6/16 bypass the selector-9/15 Script::isRun guard and can call pinch→zoom if Game+0xABC0>15 and Game+0xA87C==0. Determine event-time selector/gates before assuming a fixed scale.

- Next Story camera task: trace the Game::EventCheck caller for section-9 group 150 entry 2 and recover the active process/child selector and Game+0xABC0/+0xA87C gates to establish the actual event-time scale.
