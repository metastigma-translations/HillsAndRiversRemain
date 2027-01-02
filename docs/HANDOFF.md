# Current handoff — 2027-01-01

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

## Companion-repository storage vs expanded game filesystem — Windows EXE resource root (2026-12-31)

**The original game app filesystem contains loose resource files, not ZIP archives.** The root-level `file_catalog.csv` in HillsAndRiversRemainFiles is the map of that expanded filesystem: it records actual relative paths, names, extensions and sizes under `Payload/国破れて山河.app/`. This catalog is authoritative for the game's resource tree.

The ZIP containers (`dat.zip`, `yas.zip`, `png.zip`, `English.lproj.zip`, locale/audio ZIPs and `pvr.zip.001..004`) exist **only in the companion GitHub repository** as a workaround for GitHub's file-storage limits. They are repository transport/storage packaging, not files that exist in the original app bundle and not a format the game understands. The staging tool accepts either input form. Prefer an already-expanded app directory: when its loose required files and all sixteen catalogued map32 PVR files are present, it copies them directly and does not look for ZIPs. When the input is the companion GitHub checkout representation, it expands only the required repository containers into those same loose paths. In neither mode are ZIP containers copied beside the EXE. Other PVR resources remain unstaged until needed.

At runtime the Windows viewer opens `freemap.dat`, YAS resources, localized files, individual `map_fr32_{x}_{y}.pvr` files, the native 30 WAV effects and the ten M4A music tracks directly from the EXE resource directory. All audio lookup is beside the EXE; it does not read or require any ZIP file.

For a machine that already has the expanded game filesystem, the resource helper can be run directly without the companion repository's ZIP storage:

```powershell
python tools/prepare_free_map_resources.py --source-app-dir "C:\path\to\Payload\国破れて山河.app" --output-dir "C:\HRR-FreeMapResources"
```

The `file_catalog.csv` must be at the repository root beside `Payload`. Copy the matching Win32/x86 or x64 `hnr_sdl3_free_map_viewer.exe` into `HRR-FreeMapResources`, then launch `RUN_VIEWER.bat`.
 The two `map_fr24_special_bases01/02.pvr` assets in the catalogue belong to the separate native map-index-23 override-map branch; they are not the base textures for this viewer's section-31/map32 scene and are intentionally not substituted into its map32 tile set.

The Windows executable is hnr_sdl3_free_map_viewer.exe, not the original extensionless iOS Mach-O Payload/国破れて山河.app/国破れて山河. Put the Windows EXE beside freemap.dat, shared YAS files, all original root WAV/M4A audio files, and the other root-level game assets; put localized strings below English.lproj. The EXE resolves this root from SDL_GetBasePath(), not current working directory. RUN_VIEWER.bat launches the EXE from its own directory using %~dp0 and DisableDelayedExpansion, so Explorer/shortcut/PowerShell launch location and paths containing spaces, Cyrillic or exclamation marks do not alter the resource root.


## Windows resource-bundle CI access

The companion repository `metastigma-translations/HillsAndRiversRemainFiles` is private. A workflow in `HillsAndRiversRemain` cannot read it with the default `GITHUB_TOKEN`. To enable the optional full loose-resource playtest artifact on both Windows architectures, configure repository secret `COMPANION_GAME_FILES_READ_TOKEN` with a fine-grained token granting **Contents: read** only to that companion repository. Without the secret, Windows EXE build, CTest and PE architecture checks still run; the full asset expansion and original-PVR smoke test are explicitly skipped with a warning. The original executable still consumes loose resource files only.

## SDL Free Map terrain renderer — implementation in progress

The current PR branch now contains a CPU PVRTC decoder and SDL3 terrain layer. `core/resources/pvr_texture_image.cpp` parses the full legacy PVR v2 mip table and decodes the largest mip for PVR 2bpp/4bpp into RGBA8888 using the pinned PowerVR Native_SDK MIT decoder. `FreeMapViewHost::loadMapTexture()` consumes the native sixteen-tile sequence, the viewer stages/loads the map32 `map_fr32_0_0.pvr` … `map_fr32_3_3.pvr` set, and `drawMap()` paints these tiles beneath its existing roads/base/army rendering. Stage31 dimensions are obtained from the existing native matrix table (2047×1759), so edge tile geometry is clipped to the actual scene dimensions. Tests were added for decoder formats, full ten-level synthetic 512×512 PVR payloads, bounded file loading, scene dimensions and catalog-driven loose PVR staging from repository-only ZIP storage. These tests are synthetic; the original production tile bytes and final visual orientation/pixel parity still require a Windows viewer run. Keep this work on the existing PR branch; do not merge to main.


- **StageConfig UI integration (2027-01-01):** the standalone Windows viewer now blocks inventory generation and RunStartScript behind the native numeric difficulty/count step. The user can change Game +0xA7F0 (0–4) and SetFreeItem count +0xA82C (0–5) with keyboard or mouse/touch; confirming then proceeds to the existing participant/General setup. The selected values are staged until confirmation. A regression in `test_game_application` verifies that the inventory projection and event queue remain untouched before confirmation, the selected values are committed, and the chosen one-item count is passed to SetFreeItem before the startup queue is released. The five pure StageConfig model groups and this end-to-end host test are registered for Windows x86/x64 builds; current CI must pass before this checkpoint is called verified.
- **Active implementation checkpoint — Windows playable-game integration:** Free Map startup asks for participant states and a General ID per participating faction. Keys2–4 toggle States2–4; Tab changes the faction whose General is edited; Up/Down cycles the FreeMode candidates plus map-specific Piece IDs; the SDL picker still does not reproduce SaveData::Stage progression locks or the initFixGenerals static-pointer guard. MapData SetRegulation bit0x02 remains authoritative. Fresh-start SetFreeItem runs before RunStartScript: the 12×30 General weight table uses the Game-local Common RNG and removes selected residual weights to prevent duplicates; its five-slot inventory projection does not fabricate the remaining raw 0xAC STATE_DATA fields. Unmodified new-start item counts are 2 normally and 0/3/0 for maps11/18/31; The standalone Windows SDL viewer now presents StageConfig before participant setup: difficulty index 0–4 and starting items 0–5 are adjustable before SetFreeItem runs; the native defaults remain 1 and the map-specific 2/0/3/0 item counts. Fresh Free Map now also owns the confirmed AI item-selection fields as typed projections: team +0x00=stateIndex (later SetRegulation bit0x04 override), AI selected slot +0x18=-1, target +0x1C=-1, and cooldown +0x24=120*(4-difficulty). The viewer now preselects native Normal difficulty index1 and exposes the StageConfig controls before gameplay; when the default is retained, the initial AI cooldown is360. A full raw 0xAC STATE_DATA image is still absent; unknown bytes remain unknown. The parameterless ComputerUseItem pass reads the typed inventory and AI fields; an ordinary selected item for a non-active state now enters the shared process13/31-pass ItemUsed path, applies EventCheck/counter/effect, consumes its original slot, and returns to process9. Regression covers AI State2 using Battle (item1): 31st pass, counter13→14, timer600, no fabricated raw record. AI category6 Teleporter now has a separate runtime transaction after the ComputerUseItem candidate is selected: it reads source `STATE_DATA +0x1C` and destination `+0x20`, validates `IsItemUse`/`IsTeleport`, derives the native GetTotalSoldier amount, allocates the first free ARMY_DATA row, writes the temporary source/destination/progress fields, debits source garrison and dispatch pool, stores the temporary index in Game `+0xABBC`, and starts process13. The 31st ItemUsed update consumes the non-active AI slot, enters process14, and the common arrival path performs AddSoldier/SetBattle plus ArmyInit cleanup. The per-state ComputerUseItem overload now chooses the source and destination and writes +0x18/+0x1C/+0x20 into the typed StateData owner (and raw STATE_DATA when present). A regression fixture with +0x20 initially -1 proves the target is selected from the neutral-base score before the next parameterless pass consumes the item. The complete raw 0xAC STATE_DATA image and a full interactive playthrough are still not claimed. Manual U inventory connects categories0–5,7,8,9 through process13. **Manual category6 Teleporter now covers both native branches:** an active Sally send with a positive pending amount enters process16/dialog9, dismisses the prompt, then taps an eligible occupied friendly/neutral destination; process16 validates IsTeleport, writes the temporary ARMY_DATA destination, debits the source dispatch pool and transfers +0xABB8 to +0xABBC. The common 31-pass ItemUsed stage retains the active inventory slot while the temporary army is pending; process14 then resolves arrival by AddSoldier merge or SetBattle, runs ArmyInit cleanup, clears +0xABBC and returns to process9. With no active Sally send, or with a nonpositive pending amount, category6 enters process15/dialog8; the prompt is dismiss-only, the inventory slot is retained, no destination is offered, and a prepared zero-pending Sally row is partially ArmyInit-reset before the prompt. The host now loads the three original Teleporter YAS files and advances inbound/move/outbound with native frame ticks and movement threshold before process14 arrival. Original effect_001.png and effect_003.png are now embedded from the companion files repository; the SDL host renders Teleporter YAS frames with native per-phase positions, source crops, UV flips and modulation. Caller-specific placement and live visual validation remain open. Process15 now uses the native Manager-FPS adaptive threshold FPS × 8 / 30: a single release dispatches only after the incremented process-update counter becomes strictly greater than the threshold, while a second release below the threshold takes the double-tap zoom path. DoubleTap now uses the native StageMatrix/StageSize arrays and nativeWorldToMapViewPosition() per tick, keeps the tap focus through the +0xAB84/+0xAB88 anchor relation, and updates normalized +0xA648/+0xA64C runtime state; the four setScrollLimit()/limitScroll() outputs (A668/A66C/A670/A674) are now calculated from the StageMatrix/ScrollMax/ScrollOffset tables and applied after every anchored zoom step; auxiliary A658..A664 fields remain outside the typed Game state projection. The prompt acknowledgement release is discarded and cannot become the first map tap. On single-tap expiry, ordinary source selection enters beginManualArmySend(); while Sally is active, a connected destination-base tap commits troop(direction) immediately and an invalid destination calls the explicit cancelManualArmySend() rollback; Enter remains a keyboard fallback. WarInfo text lookup/display is connected for map32; its native texture layout/formatting and isSelectDestBase destination gating remain approximate. Single-pointer process9/process15 pan now uses the native delta/200 scroll update, StageMatrix clamp and SDL camera inverse; release without movement follows the adaptive tap route, while a drag suppresses selection. Game::touchCancel semantics are preserved: a cancelled process15 gesture re-arms the tap window and does not roll back Game +0xA698 or the provisional ARMY_DATA row. GameEngineRuntime seeds the native constructor sentinels +0xABB8/+0xABBC=-1. The SDL item-use panel and effect feedback are approximations, not UIKit texture/sound parity. Fresh Free Map supplies all 30 initial ARMY_DATA rows as known empty rows; effect branches requiring that table still fail closed when a complete owner is absent. Fresh-start +0xA82C is resolved; the Windows StageConfig screen now writes both its count and difficulty selection before inventory generation. Native resume's pre-restore +0xA82C read remains a separate hazard; fresh defaults are not applied to it. Native resume's pre-restore +0xA82C read remains a separate hazard; fresh defaults are not applied to it. Process9 calls the composed GamePlay path: BattleFunc movement/arrivals, bounded army AI, TurnEndFunc countdown, logical turnEnd at A744 zero, process-pass timers, then SetGameEnd/Bombard and post-lava Bomb/WarInfo. BombAnimation now advances the original c_hit_001.yas one-shot for 19 native update ticks before updateBombItem resolves losses; Cannon mode0 target→shot→hit also advances through its original 15/7/19 frames (41 native ticks) before BombardFunc sampled casualties consume BASE_DATA +0x28. Bomb and Cannon now use the original embedded cannon_001.png atlas through SDL_RenderGeometry; geometry markers remain only as a failure fallback. Lava Cannon mode1 also uses c_sho_001/c_hit_002 with that same atlas. Teleporter continues to use its native inbound/move/outbound clocks and now renders the original embedded effect_001.png/effect_003.png atlases. Automatic battle/capture test pacing remains 1000ms per round (port policy, not native AttackAnimation timing); F toggles it, R/C are manual diagnostics. Native Sound(4) now routes to se_05.wav; Script opcode32 routes all 35 selectors through the recovered native table to the 30 loose WAV effects. Script opcodes30/31/33 now start, switch and stop the ten loose M4A tracks through the Windows Media Foundation decoder and SDL3 looping stream. The shared CommonConfig audio gain defaults to native 0.5 and applies to both effects and music; the Windows settings persistence/UI remains open.
- **AI Teleporter runtime checkpoint (commit `ba88388`, CI verified):** `GameEngineRuntime::beginNativeComputerTeleporterItemUse()` connects the non-active AI category6 candidate to native +0x1C/+0x20, `GetFreeArmy`, `IsTeleport`, the native GetTotalSoldier amount, ARMY_DATA creation, source garrison/dispatch debit, Game +0xABBC and process13. The 31st ItemUsed pass enters the common process14 arrival/ArmyInit path. Regression also confirms a missing raw/suspend +0x20 target fails closed without allocating or debiting. [CI run 52964535548](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52964535548) passed native progression (including 136 GameEngineRuntime groups), Python, Windows Win32/x86 and x64; both Windows CTest and PE architecture checks passed. This proves the data-complete engine path, not default Free Map availability or a full live playthrough.
- **Automatic AI army-update integration (commit `062ad2c1`, CI verified):** the Free Map process-9 handler now executes the bounded Game-owned Computer army update after BattleFunc movement/arrivals. `117 GameEngineRuntime` groups, Python tests, Windows SDL3/EventText tests, and executable machine-type verification passed for both Win32/x86 and x64 in [run 52851501714](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52851501714). This does **not** claim a complete updateComputer/item-use path or a full live playthrough. Manual keys remain useful for diagnosis; `R`/`C` are still manual battle/capture controls.
- **Automatic battle progression and capture (commit `0a70b454`, CI verified):** the process-9 host now advances all active battles once per 1000 ms, after movement/AI and only when Script is not presenting. It calls the existing Game-owned `DamageCalculate` round and, on defender elimination, the existing capture settlement pipeline; `F` toggles automatic playtest pacing, while `R`/`C` remain manual diagnostic controls. This interval is an explicit test-build policy, not native AttackAnimation timing. Regression `testFreeMapViewHostAutomaticallyAdvancesAndSettlesBattlesOnCadence` checks the interval gate, Map32 base11 ownership transfer, Event10 queue dispatch, selection restoration and duplicate-tick suppression. [CI run 52853075788](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52853075788) passed Python, native progression, and both Windows x86/x64 builds; each Windows CTest run passed 7/7 and PE machine checks. Downloadable viewer artifacts: x86 SHA-256 `c17317210ea6fca93e89c8267a8a3e87877f20524373947c0853d6487caf0e1b`; x64 SHA-256 `64196fd00c1fb2d27d3eea1f11129b9fd995aa98c80898c142960d2834888450`. These are map-viewer/playtest executables, not a claim of full original-game parity or a completed live playthrough.
- **AI item preselection status:** the paired ARMv6/ARMv7 per-state order is connected through category6: hostile-army Hold, category3/2/1 combat bonus, accelerated Hold (`Random(100) < 5*GetArmy(state)` when +0x4C is zero), category9 then8, Shield5, Bomb7, Teleporter6. Earlier +0x18 selections block later GetItemIndex branches. Category9/8 writes its selected owned MakeBaseList row to +0x1C; Bomb preserves the native global strongest-power accumulator and direction3 own-power fallback. AI category6's +0xABBC temporary-army/process13/process14 path remains separate from manual Sally +0xABB8/process16. The active implementation now also contains native-timed Teleporter and Cannon mode0 YAS sequences, process15 deferred ordinary map-tap dispatch, and sampled Cannon bombard casualties. Remaining item/effect work includes mapping the original base_flash.png tiles/cadence and sound_seekbar.png crop/placement, exact native WarInfo/arrow/destination hit regions, and the auxiliary Game camera normalization fields +0xA658..+0xA664 remain outside the typed projection. Textured Bomb/Cannon/Teleporter/Lava Cannon YAS rendering is connected; live visual parity is still unverified. Keep unknown raw STATE_DATA bytes unavailable; do not fabricate the 0xAC record. See `docs/ITEM_APPLICATION_NOTES.md`, `docs/ITEM_SELECTION_NOTES.md`, `docs/COMPUTER_AI_NOTES.md` §8.13–8.15 and `docs/YAS_FORMAT_NOTES.md`.
- **Startup queue and dialogue wait:** SDL startup calls native `RunStartScript` before process9; type0 remains active; deferred type1 is queued behind it; Script +0x118 is cleared and +0xB48 is set. Paired ARMv6/ARMv7 `messageScript` / `generalMessageScript` both set Script +0x110=0, increment +0x10C themselves and return1 (yield). `MessageFunc` consumes Game +0xBE1 and sets +0x110=-1. Successive-frame tests cover yield → acknowledge → ScriptFuncEnd.
- **Map32 Event0/1 implementation coverage:** Event0's ifScript type1 checks group2 bit49 and its branch target; the audio command records signed track2 but does not claim playback. Event1's known 29-command sequence now has handlers/tests for message yield, native wait/skip/cursor behavior, both map-scroll commands, the two selector18 cursor effects (including state18 wait), and the actual gate0 `bgmFadeScript` no-op. MapScroll is projected onto the SDL base graph using the native 0.06 movement step scaled to the current viewport; this is a platform projection, not an exact native pixel transform. `base_flash.png` is an ordinary root-level PNG in the expanded game filesystem (the companion repository stores its bytes in `png.zip` only as a storage workaround); neutral markers remain until its native tile crops and six-frame cadence are mapped. WAV/M4A playback is implemented, but original-source decoder validation remains skipped when CI has no read token for the private companion repository. EventText fade progression/bypass/visibility is implemented; the native page-icon cell is now rendered from the original CommonWindow atlas. Original low-ID Free Map portraits are now loaded from the nested resource archive and rendered using the native final name ID plus EventData word3 crop. Native `drawLeft()` portrait destination `(4,160,124,148)` and speaker-name anchor `(385,184)` are now applied; SDL approximates name width with its 8-pixel debug font. `CommonWindow::drawLeftSentence()` now renders the six native atlas slices; frame bounds are `(4,172,472,144)` and message body `(36,204,408,112)`. Both native six-slice CommonWindow frames are now connected. The right variant selects from cached EventData word0, moves the face to `(348,9,124,148)` and the name anchor to `(95,33)`. EventText+0x16 show/add/touchEnd/skip lifecycle is integrated; glyph raster and exact native text width remain approximate.
- **Confirmed body-text creation path:** `EventText::changeText()` builds `+0x48` from per-line `NSString*` entries through `ipl::createTextPtr()` on both ARM slices. It forwards integer args `(16,1)` on ARMv6 and `(16,0)` on ARMv7 to `Texture::createText()`; only the numeric arguments are confirmed, not their meaning. `drawMessage()` later draws those textures and calls `getTextWidth()`, which reads a 64-bit metric at Texture+0x34.
- **Windows EventText text presentation:** the SDL host now uses a bounded GDI/Arial 16px raster cache for proportional UTF-8 text and measured line widths. Windows/MSVC build passed and CTest passed 7/7, including `windows-event-text-rasterizer`; artifact [18260821161](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52796513552/artifacts/18260821161) is uploaded. This intentionally approximates UIKit's original `systemFontOfSize:16`, not pixel-perfect iOS glyph rasterization. Exact native RGB/shadow passes and the ARMv6/ARMv7 second integer argument remain open.
- **EventText+0x16 frame visibility:** integrated and verified. `show`/new map context and `add`/new EventData record clear suppression; pointer `touchEnd()` sets it only when the incremented cursor reaches the EventData vector end; `Game::skip()` sets it unconditionally. Keyboard acknowledgement is not treated as native touchEnd. The 9-group native regression and Windows CTest 7/7 passed, as did the Apple Foundation test job.
- **Apple CI target-list correction:** run [52798856798](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52798856798) exposed `test_script_event_text_runtime` registered in CTest but omitted from the explicit Apple build list. Workflow commit `32fef84` added that target; the subsequent Apple CTest passed.
- **Deferred EventText fidelity:** native `Rgb const&`, V6/V7 `Texture::createText()` argument naming and exact CoreGraphics glyph/shadow parity are parked. Do not resume that work unless a concrete playability blocker points to it.
- **Owned battle-input checkpoint (2026-12-30):** commit `3a5d5a77` adds `buildNativeDamageCalculateInputs()` and `runNativeDamageCalculateRoundFromOwnedState()`. The builder reads Game +0xA7EC/+0xA810, STATE_DATA +0x3C slots1–3, and conditionally validates/reads the active Sally ARMY_DATA row. Tests in `31eb410c` verify the full owned-input round and fail-closed missing-mask path. The current Free Map host does not yet own/supply +0xA7EC, so this is not presented as live round integration. See `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`.
- **Windows ComputerAvoidBomb substep (verified):** `GameEngineRuntime::runNativeComputerAvoidBomb(state,eventHost)` applies the traced `ComputerAvoidBomb` logic using owned Game/STATE/BASE/ARMY data, raw general row +0x10, one Game-local Random(100), Bomb countdown==1, 0..3 Bomb-state order, native nearest-neighbor/tie behavior, `GetFreeArmy` sentinel and `GetArmy` owner+progress>=0 filter. It commits the native ARMY_DATA row, route reservation, speed, EventCheck(2,2), source garrison debit and the caller+SetArmyMove double dispatch debit. Windows keys1–4 select state and A invokes one explicit step. Regression `testGameEngineComputerAvoidBombMovesBombedBaseAway` checks random 26/25, direction0 tie, nine soldiers, pool82, pending clear and exclusion of a progress=-1 Sally row. This is not yet automatic ComputerFunc cadence. Details in `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md` and the existing native behavior trace `docs/COMPUTER_AVOID_BOMB_NOTES.md`.
- **A744-gated ComputerFunc prefix (Windows/native regression verified on dcc25a8):** `GameEngineRuntime::runNativeComputerFuncHeadAndBomb()` reads `turnEndCountdownRuntime_.value()` (Game +0xA744) and compares it to `1 + 10*(5-difficulty)`; exact values 51/41/31/21/11 for difficulty0..4. Match → `ComputerMoveHead` then `ComputerAvoidBomb`; miss → neither call nor Game RNG draw. Regression extends the native GetImportantBase/MoveHead fixture: difficulty2/A74431 yields MoveHead(no candidate) then one Bomb Random(100) draw; A74430 leaves the full MT snapshot unchanged. Windows key A is this manual prefix, M is isolated MoveHead, B is isolated Bomb. This is not an automatic updateComputer scheduler.
- **ComputerUseItem and AI item use:** the Game-local RNG, parameterless cooldown/candidate pass and per-state AI selection are integrated. The per-state order now includes both category4 Hold checks (including accelerated `Random(100) < 5*GetArmy(state)`), category3/2/1 combat bonus, category9/8, Shield5, Bomb7 and Teleporter6, with the native +0x18 short-circuit preserving priority. Ordinary AI candidates enter process13/31-pass ItemUsed for non-active states. AI category6 uses its independent +0x20 destination and separate `GetFreeArmy`/`IsTeleport`/temporary ARMY_DATA `+0xABBC` transaction, then process13 and process14; manual active-Sally category6 remains `+0xABB8`/process16. Fresh Free Map has narrow typed owners for inventory, General, +0x18/+0x1C/+0x20/+0x24; the complete raw 0xAC STATE_DATA image and unrelated opaque words are still absent and are not synthesized. See `docs/COMPUTER_AI_NOTES.md` §8.13–8.14.
- **Windows capture-settlement integration (verified):** `C` on a defender-eliminated battle invokes the pre-existing ordered engine pipeline. Ordinary and Sally-zero-pending branches run ItemDrop/EventCheck(2,4), EventCheck(4,5)/PopupSetIn, SetBaseUser phase two, SetNewHead writes/EventCheck(2,5), phase-three army-speed/Field-HQ/sorted-base work, BGM request enqueue, EventCheck(2,6) and optional attacker-head update. Sally nonzero pending performs its separate SetBaseUser/Sally ArmyInit transfer. Windows MessageBeep is a temporary Sound(4) substitute; BGM queueing is not playback. Mid-sequence retries are locked after mutation. See `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`.
- **Battle round implementation:** `GameEngineRuntime::runNativeDamageCalculateRound` reads attacker from live BASE_DATA +0x1C, calculates through the Game-local MT stream, atomically applies both sides' losses, then evaluates the post-loss outcome. `runNativeDamageCalculateRoundFromOwnedState` now assembles Game +0xA7EC/+0xA810, STATE_DATA +0x3C and conditionally the Sally provisional ARMY_DATA bonus internally. The SDL playtest host invokes one automatic round per active battle on a 1000 ms test interval after process-9 movement/AI; `F` toggles it, and explicit `R` remains available for diagnostics. Attacker eliminated → close battle; battle continues → permit next round; defender eliminated → latch capture-pending and block further casualty passes, then the host immediately attempts the existing settlement pipeline. This is a port pacing policy, not reconstructed AttackAnimation timing.
- **Map32 capture bridge:** ordinary capture requires the Sound(4) caller acknowledgement, then itself executes native `ItemDrop(baseIndex)` using imported BASE_DATA/STATE_DATA and the Game-local MT stream before `EventCheck(2,4,baseIndex,old BASE_DATA+0x1C)`. It accepts `success`, `no_reward` or `already_processed`; missing native tables/RNG block EventCheck and leave +0x1C unchanged. Actual CheckBaseEvent geometry/group flags select Event10 for base11 and Event11 for base15 when old marker is zero. A nonzero old marker is preserved as auxiliary arg and doesn't match Map32's +19=0 filters. Queue/predicate/winner errors do not clear +0x1C. The zero-pending Sally path runs its native cleanup prefix first, then uses the same ItemDrop/EventCheck(2,4) continuation. The nonzero-pending Sally transfer path bypasses ordinary capture callbacks entirely.
- **Engine-owned settlement planning/application:** GameEngineRuntime::buildNativeBattleSettlementPlan(outcome) derives both IsSallyBase checks, active state, raw pending-send, provisional ARMY_DATA owner and attacker main-head base from its own Game/BASE_DATA/STATE_DATA/ARMY_DATA state. Missing full native BASE_DATA fails closed instead of treating internal constructor zeros as native state. applyNativeBattleSallySettlement(plan) now applies either Sally transaction after any required SetBaseUser(active) owner transition and clears Game +0xA800 only for the matching army row. Nonzero pending bypasses ordinary capture; zero pending cleanup continues through ItemDrop/EventCheck(2,4) before +0x1C reset. End-to-end tests include Map32 Event10 on the zero path.
- **Native ItemDrop / full-inventory UI (2027-01-01):** ARMv6 VA 0x161DC / ARMv7 0x156E4 share three ordered `threshold > Random(255)` checks with short-circuit draws, the one-shot BASE_DATA +0x2C bit0 and first-free five-slot inventory write. On a full inventory, slot sentinel5 leaves STATE_DATA unchanged and requests Game +0xA880/+0xA884. The capture host consumes the active-owner mode3 ItemGet request, then advances the UI through FullItemMessage and ReplaceItem; confirmation writes only the selected raw five-slot index, cancellation does not mutate. Regression coverage drives the actual Map32 base11 capture through reward selection, all three panels and the replacement commit, plus a separate cancel path. The offline viewer still does not implement native `sendStateData()` networking or reproduce the original ReplaceItem GL layout.
- **Latest earlier verified Windows/native implementation checkpoint:** code/test SHA `dcc25a8784396dd89becef8dbbbd239ab4c3d274`, push run [52841150383](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52841150383): Python passed; native progression passed with **114 GameEngineRuntime test groups**; Windows/MSVC x64 viewer build passed; Windows CTest **7/7** passed; x64 viewer artifact [18279175116](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52841150383/artifacts/18279175116) uploaded. That historical run did not test Win32. The Windows CI now includes separate Win32/x86 and x64 MSVC matrix entries; x86 compatibility is not claimed until that job passes. This covers the GetItemIndex/cooldown fix, IsItemUse, category3/2/1 combat bonus and the parameterless ComputerUseItem cooldown/candidate pass. Actual ItemUsed/process13 presentation and category6 Teleporter transaction remain open. No live playthrough has been run.
- **Remaining integration boundary:** there is still no complete production `Scene::Game`/Manager/AttackAnimation owner; Free Map runs a bounded process-9 composition rather than claiming whole-game parity. Native YAS timing is now connected for Teleporter inbound/move/outbound, Cannon mode0 target/shot/hit (15/7/19 ticks) and BombAnimation's one-shot hit child (19 ticks). Cannon target selection and sampled BombardFunc casualty resolution consume BASE_DATA +0x28 only after the final hit frame; active/union Sally loss paths are covered by native regressions. Manual process15 fallback retains and dispatches the next separate map tap through ordinary SDL map selection, without IsTeleport; adaptive tap-counter timing is now connected for process9/process15, and single-pointer drag pans through native scroll/clamp; the complete generic singleTapEnd side effects, long-press/touchGauge and pinch remain open. Historical archive boundary (superseded for the full source corpus): the earlier reduced research/code archive did not include effect_001.png, effect_003.png or cannon_001.png. Those images were later found in HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip, copied byte-for-byte into resources/sdl3/yas_atlases/, and embedded by the SDL build. Do not describe them as absent from the source game; only live caller placement/parity remains to be play-tested. The Free Map host still lacks the complete raw 0xAC STATE_DATA image; unknown fields are not fabricated. Native StageConfig's SaveData::Stage progression locks and initFixGenerals static-pointer guard are still not reproduced by the SDL participant/General picker. The numeric difficulty/count screen is connected; Windows MessageBeep substitution, queued-only BGM and a complete live playthrough remain open.
- **TARGET ORDER — OWNER-SET:** **1. WINDOWS — PRIMARY AND ACTIVE DELIVERY TARGET, WITH WIN32/x86 32-BIT AS THE REQUIRED BASELINE AND x64 ALSO REQUIRED; 2. ANDROID — REQUIRED SECOND TARGET; 3. LINUX — THIRD TARGET. macOS IS OUT OF SCOPE.** Complete the playable Windows milestone and verify both Windows architectures first, then Android, then Linux. Android must not be forgotten or silently skipped. Ubuntu headless/native CI is supporting test infrastructure only, not the Linux application deliverable.
- **ANDROID TARGET SPECIFICATION (Stage 7; reserved until Windows playable milestone):** Android 5.0/API 21 minimum; build with SDK 36+ and NDK r28c+; ship both `armeabi-v7a` (ARMv7 32-bit) and `arm64-v8a` (ARM64). ARMv6 Android devices are not supported by the current SDL3/NDK baseline. `targetSdk` is API 36 for Google Play as of 2026-12-31 and must be rechecked at release. Full source and rationale: [docs/ANDROID_PLATFORM_TARGET.md](ANDROID_PLATFORM_TARGET.md).
- **EventText control checkpoint:** original Skip/Log assets are embedded. Skip is shown from `Script::isSkipable() -> Game+0xD80 == EventText+0x1B4`, bounds `(347,3,128,48)`; Log bounds `(5,3,128,48)`; Slider has its own `+0x1C/+0x20` path and native hit rect. `GameApplication::createFromFreeMapFile()` loads/parses descriptors, runs `initializeFreeMapScriptEvents()` and installs the initialized snapshot before the app starts. `GameEngineRuntime::update()` automatically runs `runNativeEventCtrl()` because `FreeMapViewHost` supplies both Script command/controller interfaces; opcode35 routes through `ScriptSkipTargetCommandHost` to update `skipTarget11C`, and `ScriptEventTextCommandHost` mirrors that eligibility into +0x1B4 before creating the message. Skip release models `skipEnd` (clear +0x1B4, set Game+0xBE3 latch), then `Game::skip` (EventText step if Game+0xA87C==7, clear mode, then Script::skip). Script saved view +0x754/+0x758 comes from suspend words54/55; Game scale/position A644/A648/A64C comes from outer words4127–4129. The portable resume coordinator restores both owners and `native_map_view_transform.hpp` inverts normalized MapView coordinates into the SDL world camera using Matrix[40] and six stage/scroll tables. This is a world-graph projection, not pixel-exact native MapView rendering. ScriptInit opaque fields and native live pinch/zoom remain open. See `docs/EVENT_TEXT_DATA_LIFECYCLE_NOTES.md`. **Resource correction:** EventText+0x38 uses `window_serihu.png`, now verified inside `HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip` and embedded as a 128×128 CgBI atlas for the SDL renderer. `drawRight()` uses source `(112,112,16,16)` and destination `(332,139 + +0x18C,16,16)`; the separate `freemap_page_icon.png` is not substituted. The atlas resource/icon cell is implemented; exact native glyph texture/blend and full CommonWindow frame composition remain open. Details: `docs/EVENT_TEXT_ANIMATION_RUNTIME_NOTES.md` and `docs/EVENT_TEXT_RESOURCE_LOOKUP_NOTES.md`.
- **Branch discipline:** keep implementation changes on `implementation/battlefunc-movement-pass`; PR #1 remains open and unmerged. At this checkpoint `main` is `a0759773a9edc3b6d27b9af72d3d7a1ecf1cbcfd`; PR #1 still records base `7b9de5c9a87758f56894becd410494f2be15e98e`, so do not merge it without reconciling the branch base.
- **Research accounting:** Stage0–3 research remains 65.4% (17/26 weighted points). This is separate from application readiness.


## Native end-of-game flow — implementation checkpoint (2027-01-01)

## Native SetGameEnd faction-loss processing (2027-01-01)

The SDL host now calls the Game-owned SetGameEnd pass. For every entered state not already marked at Game +0xA810, it reads native GetSoldier; only zero-soldier states are marked ruined. It then invokes type-4 EventCheck selectors 4 and 7 in native order. Selector 4 uses signed descriptor byte +19 equality. Selector 7 requires its candidate state to be entered and eliminated, then checks entered rival states 1..3: same-team states are ignored, and every different-team rival must still have soldiers. The host now returns the runtime's A810 flags on later updates instead of replacing them with four false values. Missing soldier/team/event inputs stop process 9 before Bombard/transition; a saturated Script queue follows the native ReserveScript direct-activation fallback instead of failing. State flags and earlier reservations are not rolled back, matching native sequential side effects.

Regression covers the two event reservations and queue order, living-state preservation, selector-7 same/different-team cases, signed selector-4 comparison, already-ruined skip, and missing-ARMY fail-closed behavior.

Follow-up commit `890de0fb` makes the selector order strictly fail-fast: selector 7 is not invoked until selector 4 returns an accepted result. The full 16-slot queue no longer blocks SetGameEnd: selector-4 and selector-7 reservations now use the native direct-activation fallback where required, while genuinely unknown winner/army/event inputs still stop and retain the exact continuation. The runtime now stores the exact failed selector as a sidecar continuation; the next Game update retries selector 4, or resumes directly at selector 7 if selector 4 had already reserved successfully. The exact EventCheck continuation is included in in-memory GameEngineGlobals snapshots (with a restore-round-trip regression), and a separate process-9 phase bit records any SetGameEnd failure that occurs before a selector is known (for example, missing A810/ARMY inputs). Both are cleared by a fresh GameStart(false); neither is misrepresented as a native Game/suspend field. Any later frame resumes at SetGameEnd rather than replaying Character/Computer/TurnEndFunc; the missing-A810 regression verifies that a newly available snapshot can then complete the same process-9 tail. The original queue-full behavior is now implemented from the paired ARMv6/ARMv7 `Script::ReserveScript` bodies (V6 `0x721F4`, V7 `0x709CC`): once all sixteen pending words are occupied, ReserveScript directly replaces active `+0x108`, resets command cursor `+0x10C=0`, operation state `+0x110=-1` and skip target `+0x11C=-1`, while leaving all sixteen queued indices untouched. `EventCheck`, `RunStartScript`, and Free Map EventDataInit now accept and report this fallback as a successful active reservation. A regression covers a one-shot type-5 descriptor: its +0x24 mutation is retained and the matched event is directly activated rather than treated as a failed reservation. Further regressions cover selector-4 then selector-7 when one slot remains (selector 4 queues; selector 7 directly activates) and map startup with more than sixteen immediate descriptors. The queue-full Tutorial side path is wired through the SDL presentation owner before active-event replacement. `FreeMapViewHost` resolves the returned message number through the native `Tutorial.strings` catalog (selector 4) and displays it only when that exact localization key exists; missing keys remain hidden. The standalone Free Map factory sets Game +0xA7E4 to 1, so its ordinary mode does not enter the Tutorial-only branch (mode 2); the callback remains available to a mode-2 owner. `runNativeScriptStart` accepts the same tutorial-message host for deferred-event overflow. A regression verifies callback order before direct activation.
The Tutorial-mode `ReserveScript` overflow side path has also been projected: when Game +0xA7E4 equals 2, event indices 2/7/8/9/10 bypass the +0xB44/WarInfo write; other indices store the event index at Script +0xB44. Event indices 0/1/3/5 request WarInfo tutorial message numbers 4/12/16/8 respectively. The queue result carries this request so the adapter can call the corresponding WarInfo method without changing the generic activation semantics. Regression covers all four message mappings, the five excluded indices, and the non-Tutorial mode.  The process-9 integration regressions also verify that a failed SetGameEnd callback stops before Bombard/Lava/WarInfo and cannot schedule process 10, and that a later frame resumes at SetGameEnd without repeating Character/Computer/TurnEndFunc before it continues with Bombard/Lava/WarInfo. The Free Map adapter clears its prior callback-failure latch only after a previously pending SetGameEnd succeeds; ordinary Character/AI callback errors are not cleared by the same method. The engine refuses to enter Bombard while the sidecar continuation remains pending; a hostile-adapter regression returns success without consuming the pending continuation and verifies that the process-9 tail still stops before Bombard. Windows CI on the exact descendant commit remains the required compilation/runtime check.

The SDL Result summary now displays time points and soldier points independently whenever their corresponding native input is known. The combined total and tier remain unavailable unless both Game +0xA7FC and Game +0xA808 inputs are present; the UI no longer hides a known component just because the other input is missing.

The process-9 shell now evaluates the confirmed A850 winner gate only after the local Bomb/WarInfo tail, clears the SDL capture-notification display cache, resets Game +0xA890 and schedules process10. The registered process10 handler runs the existing atomic 30-row ArmyInit reset and enters process11. Process11 advances +0xA890 once per update through the strict 39th-increment boundary, then selects process18 when A850 equals active-state A7E8 or process19 otherwise. The SDL host freezes gameplay input and cancels pending taps/zoom as soon as process 9 schedules the end transition, then displays a terminal Result/GameOver summary panel. On the Result path it also calls the existing native time/soldier point projection and Story-tier recording helper, displaying time, component points, combined total and tier when the raw inputs are available; missing A7FC/A808 inputs remain explicitly unavailable.

**Known integration boundary:** the native ChangeBaseUser deque itself is not imported; only the SDL visible capture-notification cache is cleared at the matching point. The fade progress counter and destination selector are native-derived, but the original endEventScene/Result/GameOver layouts, sound, controls and full result-data presentation are not ported. Process10 remains fail-closed when any of the 30 ARMY_DATA records is unavailable. Windows CI on the exact new commit must pass before calling this checkpoint verified.

## Historical implementation/research handoffs

## Archived handoffs

# Historical handoff — 2026-12-27

- **Facet replacement call-graph checkpoint (2026-12-28):** named-locale C1 calls `_M_replace_categories`, which calls `_M_replace_category`, then `_M_replace_facet` (V7 `0x942E→0x8AD0→0x77B8→0x7780`; V6 `0xCFD4→0xC184→0xA4F0→0xA490`). The classic `_S_initialize_once()` path creates `c_locale_impl` through `_Impl(2)` and does not call these replacement methods. Next compare the numeric lazy IDs for `time_put<char>::id` and public `ctype<char>::id`; exact call graph is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Cache-table checkpoint (2026-12-28):** _Impl::_M_install_cache (V7 0x79BC / V6 0xA82C) uses only _Impl+0x0C, the separate cache pointer table. It is called by the six narrow/wide numpunct/moneypunct __use_cache helpers, not by ctype. It cannot register public ctype<char>::id in the facet table at _Impl+0x04. Exact slots, store instructions and caller addresses are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Classic-locale accessor checkpoint (2026-12-28):** std::locale::classic() on ARMv7 (0x878C) and ARMv6 (0xBCC8) only calls _S_initialize() and returns static c_locale (0x4E288 / 0x6F288). It does not construct or install another facet. The public narrow ctype ID question is still open; next inspect _Impl::_M_install_cache, _M_replace_facet, and category-replacement callers for any independent table mutation.
- **Current exact SDK facet-install census (2026-12-28):** all 28 direct `_M_install_facet` calls in the pinned iPhoneOS 4.3 `_Impl::_Impl(unsigned long)` C2 are now attributed in both ARM slices. Corrected raw row3 (`0x8040 / 0xB278`) is `numpunct_c` under `numpunct<char>::id`; raw row4 (`0x8072 / 0xB2BC`) is `num_get_c` under `num_get<char>::id`. Handoff-labelled pairs25–27 at `0x8440 / 0xB8B8`, `0x8462 / 0xB8F0` and `0x8486 / 0xB92C` are closed (raw ordinals26–28). Historical detailed labels from pair4 onward remain one lower than raw census ordinals because row4 was omitted from the original sequence; that row is now documented separately, and completed labels are not silently renumbered. Next: trace why the complete `_Impl` census does not register public `std::ctype<char>::id` (`0x4F418 / 0x70418`) and identify the separate classic-locale initialization route, using existing native traces as anchors.

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 11 registers static `time_get_c` (`0x4E620` V7 / `0x6F620` V6) under `std::time_get<char,istreambuf_iterator<char>>::id` (`0x505E4` / `0x715E4`), at install call PCs `0x81FA` / `0xB4F8`. Exact ID slots and vtable symbols are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–10 are separately confirmed. Next: pair 12 (`0x8222` / `0xB530`).

- **Corrected exact SDK facet-install pair 12 checkpoint (2026-12-28):** call `0x8222` V7 / `0xB530` V6 registers static `time_put_c` (`0x4E628` / `0x6F628`) under `std::time_put<char>::id` (`0x505E0` / `0x715E0`). The prior `messages_c` attribution was shifted by one call; `messages_c` belongs to pair13 at `0x824A` / `0xB56C`. Corrected source/ID/object mapping and the duplicated use of the `time_put<char>::id` (also used by pair1 with `ctype_c`) are documented in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: independently record pair13.

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** corrected pair12 is `time_put_c` (`0x4E628` V7 / `0x6F628` V6) under `std::time_put<char>::id` (`0x505E0` / `0x715E0`); pair13 is `messages_c` (`0x4E630` / `0x6F630`) under `std::messages<char>::id` (`0x505E8` / `0x715E8`) at install PCs `0x824A` / `0xB56C`. Exact literal, ID-slot and constructor argument evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: pair14 (`0x826E` / `0xB5A8`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair14 registers static `ctype_w` (`0x4E640` V7 / `0x6F640` V6) under `std::ctype<wchar_t>::id` (`0x4F41C` / `0x7041C`), at install call PCs `0x826E` / `0xB5A8`. This is not the public narrow `ctype<char>::id`. Exact constructor, ID-slot and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: pair15 (`0x8292` / `0xB5E4`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair15 registers static `codecvt_w` (`0x4EB78` V7 / `0x6FB78` V6) under `std::codecvt<wchar_t,wchar_t,mbstate_t>::id` (`0x4F414` / `0x70414`), at install call PCs `0x8292` / `0xB5E4`. The V6 object literal is `0xBB68`; exact constructor and ID-slot evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is the wide counterpart to pair2's narrow `codecvt_c`. Next: pair16 (`0x82CA` / `0xB644`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair16 registers static `numpunct_w` (`0x4EB5C` V7 / `0x6FB5C` V6) under `std::numpunct<wchar_t>::id` (`0x50670` / `0x71670`), at install call PCs `0x82CA` / `0xB644`. Preceding constructor calls are `0x82B8→0x32FEC` V7 and `0xB628→0x4A780` V6. Exact ID slots and constructor argument evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: pair17 (`0x82EC` / `0xB67C`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair17 registers static `num_get_w` (`0x4EB68` V7 / `0x6FB68` V6) under `std::num_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50674` / `0x71674`), at install call PCs `0x82EC` / `0xB67C`. Exact object/ID literal and nlist evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`; no unproven constructor/lifecycle edge is assigned. Next: pair18 (`0x830E` / `0xB6B4`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair18 registers static `num_put_w` (`0x4EB70` V7 / `0x6FB70` V6) under `std::num_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x50678` / `0x71678`), at install call PCs `0x830E` / `0xB6B4`. Exact ID slots and object-literal/nlist evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`; no constructor edge is inferred. Next: pair19 (`0x8332` / `0xB6F0`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair19 registers static `collate_w` (`0x4EB50` V7 / `0x6FB50` V6) under `std::collate<wchar_t>::id` (`0x5068C` / `0x7168C`), at install call PCs `0x8332` / `0xB6F0`. Preceding constructor calls are `0x8320→0x3257C` V7 / `0xB6D4→0x49898` V6. Exact ID slots and literal evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is the wide counterpart to pair5's narrow `collate_c`. Next: pair20 (`0x836A` / `0xB750`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair20 registers static `moneypunct_wf` (`0x4EB90` V7 / `0x6FB90` V6) under `std::moneypunct<wchar_t,false>::id` (`0x50660` / `0x71660`), at install call PCs `0x836A` / `0xB750`. Preceding constructor calls are `0x8358→0x3369C` V7 / `0xB734→0x4B0DC` V6; the saved pointer argument is left uninterpreted. Exact ID slots and object literals are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: pair21 (`0x83A2` / `0xB7B0`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair21 registers static `moneypunct_wt` (`0x4EB84` V7 / `0x6FB84` V6) under `std::moneypunct<wchar_t,true>::id` (`0x50664` / `0x71664`), at install call PCs `0x83A2` / `0xB7B0`. Preceding constructor calls are `0x8390→0x33344` V7 / `0xB794→0x4AC28` V6; the saved pointer argument remains unnamed. Exact ID slots and object-literal/nlist evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Together with pair20, both wide moneypunct boolean facets are confirmed. Next: pair22 (`0x83C4` / `0xB7E8`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair22 registers static `money_get_w` (`0x4EB9C` V7 / `0x6FB9C` V6) under `std::money_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50668` / `0x71668`), at install call PCs `0x83C4` / `0xB7E8`. Its effective ID slots are V7 `0x4B414` and V6 `0x6C414`, resolved by PC-relative arithmetic from literals `0x43056` / `0x60C28`; both are `__nl_symbol_ptr` entries. Exact calculation and symbol evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is the wide counterpart to pair8's narrow `money_get_c`. Next: pair23 (`0x83E6` / `0xB820`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair23 registers static `money_put_w` (`0x4EBA4` V7 / `0x6FBA4` V6) under `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x5066C` / `0x7166C`), at install call PCs `0x83E6` / `0xB820`. Effective ID slots are `0x4B4AC` / `0x6C4AC`; vtable slots `0x4B4A0` / `0x6C4A0` resolve to the matching wide `money_put` vtable. Exact dual-slice literal arithmetic is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: pair24 (`0x841E` / `0xB880`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair24 registers static `timepunct_w` (`0x4EBAC` V7 / `0x6FBAC` V6) under `std::__timepunct<wchar_t>::id` (`0x5067C` / `0x7167C`), at install call PCs `0x841E` / `0xB880`. Preceding constructor calls are `0x840C→0x32E24` V7 / `0xB864→0x4A510`; the saved pointer argument remains unnamed. Exact ID slots and constructor evidence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is the wide counterpart to pair10's narrow `timepunct_c`. Next: pair25 (`0x8440` / `0xB8B8`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** handoff-labelled pair25 registers static `time_get_w` (`0x4EBC0` V7 / `0x6FBC0` V6) under `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50684` / `0x71684`), at install call PCs `0x8440` / `0xB8B8`. ID slots are `0x4B3B4` / `0x6C3B4`; vtable slots `0x4B488` / `0x6C488` resolve to the matching wide `time_get` vtable. Exact dual-slice literal arithmetic and the no-constructor object-setup boundary are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is raw installer ordinal26. Next contiguous calls: `0x8462 / 0xB8F0`, then `0x8486 / 0xB92C`; raw census row4 (`0x8072 / 0xB2BC`) is now attributed separately as `num_get_c` under `num_get<char>::id`.

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** handoff-labelled pair26 registers static `time_put_w` (`0x4EBC8` V7 / `0x6FBC8` V6) under `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x50680` / `0x71680`), at install call PCs `0x8462` / `0xB8F0`. ID slots are `0x4B49C` / `0x6C49C`; vtable slots `0x4B4A8` / `0x6C4A8` resolve to the matching wide `time_put` vtable. Exact dual-slice literal arithmetic and object-setup boundary are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is raw installer ordinal27. Next/final contiguous call: `0x8486 / 0xB92C`.

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** handoff-labelled pair27 registers constructed static `messages_w` (`0x4EBD0` V7 / `0x6FBD0` V6) under `std::messages<wchar_t>::id` (`0x50688` / `0x71688`), at install call PCs `0x8486` / `0xB92C`. C1 constructor calls are `0x8474→0x32950` / `0xB910→0x49E08`; C1 delegates to C2, which installs `__ZTVSt8messagesIwE` via slots `0x4B210` / `0x6C210`, yielding vptrs `0x4D2F0` / `0x6E2F0`. Exact constructor, ID-slot and dual-slice literal evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is raw census ordinal28 and closes the contiguous tail.

## Active workstream — native reverse engineering

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 10 registers static `timepunct_c` (`0x4E60C` V7 / `0x6F60C` V6) under `std::__timepunct<char>::id` (`0x505DC` / `0x715DC`), at install call PCs `0x81D2` / `0xB4C0`. Exact ID slots and preceding constructor-call arguments are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–9 are separately confirmed. Next: pair 11 (`0x81FA` / `0xB4F8`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 9 registers static `money_put_c` (`0x4E604` V7 / `0x6F604` V6) under `std::money_put<char,ostreambuf_iterator<char>>::id` (`0x505CC` / `0x715CC`), at install call PCs `0x8192` / `0xB460`. Exact ID slots and vtable symbols are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–8 are separately confirmed. Next: pair 10 (`0x81D2` / `0xB4C0`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 8 registers static `money_get_c` (`0x4E5FC` V7 / `0x6F5FC` V6) under `std::money_get<char,istreambuf_iterator<char>>::id` (`0x505C8` / `0x715C8`), at install call PCs `0x816A` / `0xB428`. Exact ID slots and class vtable symbols are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–7 are separately confirmed. Next: pair 9 (`0x8192` / `0xB460`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 7 registers static `moneypunct_ct` (`0x4E5E4` V7 / `0x6F5E4` V6) under `std::moneypunct<char,true>::id` (`0x505C4` / `0x715C4`), at install call PCs `0x8142` / `0xB3F0`. Exact ID slots and preceding constructor-call arguments are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–6 are separately confirmed. Next: pair 8 (`0x816A` / `0xB428`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** pair 6 registers static `moneypunct_cf` (`0x4E5F0` V7 / `0x6F5F0` V6) under `std::moneypunct<char,false>::id` (`0x505C0` / `0x715C0`), at install call PCs `0x8102` / `0xB390`. Exact ID slots and preceding constructor-call arguments are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Pairs 1–5 are separately confirmed. Next: pair 7 (`0x8142` / `0xB3F0`).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** historical pair5 (raw census ordinal6) registers static `collate_c` (`0x4E5B0` V7 / `0x6F5B0` V6) under `std::collate<char>::id` (`0x505EC` / `0x715EC`), at install call PCs `0x80C2` / `0xB330`. Exact ID slots and preceding constructor-call arguments are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. The completed prefix is pair1–3, separately attributed raw row4, then historical pair4/5. Next: historical pair6 (`0x8102` / `0xB390`, raw ordinal7).

- **Most recent exact SDK facet-install checkpoint (2026-12-28):** historical pair4 (raw census ordinal5) registers static `num_put_c` (`0x4E5D0` V7 / `0x6F5D0` V6) under `std::num_put<char,ostreambuf_iterator<char>>::id` (`0x505D8` / `0x715D8`), at install call PCs `0x809A` / `0xB2F4`. It follows raw row4's separate `num_get_c` registration; exact ID slots and vtable symbols for both are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: historical pair5 (`0x80C2` / `0xB330`, raw ordinal6).

- **Corrected exact SDK facet-install pair3 checkpoint (2026-12-28):** raw census row3 at V7 `0x8040` / V6 `0xB278` registers static `numpunct_c` (`0x4E5BC` / `0x6F5BC`) under `std::numpunct<char>::id` (`0x505D0` / `0x715D0`). Its C2 constructor calls are `0x802C→0x1D4B4` / `0xB25C→0x2A548`, and it installs `__ZTVSt8numpunctIcE`. The prior `num_get_c` object/ID attribution belonged to raw census row4 and is corrected separately below.

- **Most recent exact SDK facet checkpoint (2026-12-28):** `_Impl` constructs the named static `ctype_c` object (`0x4E390` V7 / `0x6F390` V6) as `std::ctype<char>` (C1 calls `0x7FC4→0x4424` / `0xB1C0→0x5750`) then registers it through `_M_install_facet` (`0x7FD8→0x758C` / `0xB1DC→0xA14C`). The install's local ID pointer is `0x505E0` / `0x715E0`, whereas the named public `ctype<char>::id` is `0x4F418` / `0x70418`; reconciling those exact pointers is the next task. Full trace in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

- **Most recent exact SDK runtime checkpoint (2026-12-28):** the iPhoneOS 4.3 `_Impl` constructor creates static `codecvt_c` as `codecvt<char>(1)` and registers it through `_M_install_facet` under the exact `codecvt<char>::id` in both ARM slices. V7 addresses: object `0x4E5D8`, id `0x4F410`, slot `0x4B470`, constructor `0x7FEC → 0x2F7C`, install `0x8000 → 0x758C`; V6: object `0x6F5D8`, id `0x70410`, slot `0x6C470`, constructor `0xB1FC → 0x3878`, install `0xB218 → 0xA14C`. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`; remaining facets and the filebuf `+0x1F0` retrieval remain open.

- **Most recent exact SDK runtime checkpoint (2026-12-28):** iPhoneOS 4.3 `_S_initialize()` checks `_S_classic` (not `_S_global`) and calls `_S_initialize_once()` only when null. The once routine constructs `c_locale_impl` with `_Impl::Impl(2)` and writes that address into both `_S_classic` and `_S_global` in ARMv6/ARMv7. Exact GOT slots, symbols and paired PCs are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`; final `c_locale` setup/facet installation remains open.

- **Most recent exact SDK runtime checkpoint (2026-12-28):** the iPhoneOS 4.3 dylib's actual symbol table and paired ARM disassembly confirm `std::locale::locale()` C1→C2→`_S_initialize()` and identify `_S_initialize_once()`, `classic()` and `_S_classic` symbols in both slices. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`; selection of the global/classic `_Impl` and `codecvt<char>` attachment are still open.

**Owner direction:** reverse-engineer the original ARMv6/ARMv7 game before resuming further implementation. No feature implementation, renderer/platform work, CI housekeeping, or status-only sessions while this direction remains active.

- **Most recent verified native RE checkpoint (2026-12-27):** Free Map ID23's exact sixteen per-tile PVR names are now confirmed in both ARM slices (`map_fr24_0_0.pvr` through the full 4×4 argument grid). `getMapFileName` uses `map_fr%02d_%d_%d.pvr`; `mapID+1=24`, followed by the counter remainder and quotient. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`. The four-argument caller order is also confirmed: `getMapFileName(mode=Game+0xA7E4, mapID=Game+0xA7E0, remainder=Game+0xABC0%4, quotient=floor(Game+0xABC0/4))`. The fresh map's sixteen normal-return calls therefore pass `(1,23,remainder,quotient)` for counter values0..15. Exact call PCs and all tuples are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`; output filename formats remain the next bounded task. Free Map ID23 override PVR requests and fresh tile-texture entry are also confirmed. `Game+0xABC0` is explicitly zeroed by `Game::LoadMapData` before the fresh first update; `startFreeGame → GameStart(false) → LoadMapData(true)` reaches that reset, then `Game::update` selects `loadMapTexture` for values0..15. Each normal-return call increments the counter. See `docs/GAME_UPDATE_DISPATCH_NOTES.md`. `startFreeGame → loadStageTexture → loadOverrideMap` selects mapID23 and requests `map_fr24_special_bases01.pvr` and `map_fr24_special_bases02.pvr`; `Texture::loadPvr` resolves them through main-bundle `pathForResource:ofType:@""`, then `UTF8String` and `ifstream::open`. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`. The earlier `freemap.dat` selector/index correction remains in `docs/DAT_FORMAT_NOTES.md`. Fresh LoadMapEvent zeroes the eight-word EventFlag bank and all20 expression slots before event descriptors are submitted; slot4 remains zero until event0 command1 on fresh section24, while group0 can change through events1–5 before first turnEnd. Suspend-load restores both ranges from the saved 72-word Script component after GameStart/map load. Full addresses/ranges and the evidence boundary are in docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md.
- **Previous native body checkpoint (2026-12-19):** section24 event0's full 344-command path is decoded. G0–G9 setup and ten cleanup alternatives are documented through cmd343; all100 baseChain records were replayed and the50 cleanup source/direction pairs exactly match the corresponding setup pairs (50/50, zero mismatches). FreeMap ID23 routes ordinary mapWrite/mapFill to no-op, while baseChain's separate four-argument mapReWrite performs kind1/3 vertical/horizontal overlay updates. The random selector's ten targets and the no-bit13 fallback are confirmed. Full bytes, hashes and paired ARMv6/ARMv7 effects are in `docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md`.
- **Last fully green code checkpoint:** `e57360d59519b776e5118fc77bda961e32c34e36`; exact-SHA Actions #49818233333 passed Apple Foundation, native progression, Python and SDL3.
- **Priority checkpoint:** `5044877189adfef104139a6b142135213e003907` records the owner-directed RE priority.
- **Research baseline:** Stage 0–3 remains 65.4% (17/26 weighted points). Do not alter the denominator or increase the score for documentation alone.
- **Playable-port readiness:** 0% in `docs/PROJECT_STATUS.md`. This is not the research percentage; do not promise a release date from Stage 0–3 progress.

### Section10 group2/bit35 and user-skip caller audit — 2026-12-19

The completed static census and paired native input/skip path are saved in `docs/SECTION10_BIT35_SKIP_PATH_AUDIT_NOTES.md`.

- The original archive scan consumed 66 valid DAT sections: 548 events and 12,955 commands. It found one unique group2/bit35 setter (section10 event1 command143) and two unique clear-bit checks (event0 command6 / event1 command4), repeated as identical duplicate assets in `map.dat`, `tgs2009_map.dat` and `trial_map.dat`.
- The twelve mode-3 sections6–9 are explicitly not covered by that scan. Their native progress counter still stalls; diagnostic reconstructed directories do not prove stock event execution.
- On both ARM slices, `Script::skip()` has only one direct caller, `Scene::Game::skip()`; `Game::skip()` is called only from `Game::updateDialog()`. The `EventText+0x17` touch-release latch aliases `Game+0xBE3`; a configured `Script+0x11C` destination is consumed only after this separate user-input chain.
- **Static section9 allocation audit: CLOSED.** In both ARMv6/ARMv7, MapData::LoadMapData clones the leaked ReadBuffPackData temporary into the working string at sp+0x1C0, dropping the temporary's spare capacity. Working _Rep: length/capacity 0x2ED6, refcount -1; C++ allocation request 0x2EE3; default iPhoneOS 4.3 scalable-zone class 0x3000, clear=0. First invalid logical index 0x2EEB maps to allocation-base +0x2EF7, inside that physical class, with 0x109 bytes remaining. The static request/class/COW arithmetic is complete in sections12–14 of docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md.
- **Next active task:** continue the transitive dependency inventory: inspect CoreSurface, CoreTelephony, Security, SystemConfiguration, `libsqlite3`, `liblockdown`, SpringBoardServices and the remaining AppSupport/GraphicsServices children. For each available ARMv6/ARMv7 Mach-O, record UUID, `__mod_init_func`, Objective-C non-lazy class/category lists, ordinary ObjC list distinction, and direct C++ locale imports. Then inspect the remaining UIKit direct dependencies (JavaScriptCore, ImageIO, AddressBook, WebKit, WebCore, ProofReader, CFNetwork, libAccessibility, Accelerate, PrintKit, CoreText and MobileCoreServices). Finish the bounded `_libSystem_initializer` → private libkernel/keymgr/pthread/dispatch trace. SDK UUIDs remain candidates until matched to actual target-device images. Do not repeat the already closed dyld state45, CoreGraphics, IOSurface, MobileKeyBag, GraphicsServices or current IOKit/IOMobileFramebuffer/AppSupport passes.

### Section28 native caller and short-event trace — 2026-12-19

`docs/FREEMAP_SECTION28_NATIVE_CALLER_TRACE_NOTES.md` records paired ARMv6/ARMv7 routes for selector4 (SetGameEnd), selector5 (SetBaseUser), selector1 (turnEnd wildcard0x270F) and selector7 (SetGameEnd union/ruin predicate), plus the deferred type1 slot. All30 short-event commands, the 33-command selector1 turnEnd body and the 99-command selector5 owner-change body are decoded. The long bodies share a 94/99-command-string graph; section28's five thresholds are preserved as neutral-count14 and high per-state count21.

### Section28 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION28_STRUCTURAL_NOTES.md` records bounds, section SHA, dimensions, 12 CP932 prefix entries, 256 cursor reads and all eight descriptors/162 nested commands. Its type4 selector set is 4,5,1,7 and the type1 record is event6. Caller routes and body semantics remain Open.

### Section29 event5 final two command-record correction — 2026-12-19

The original DAT confirms command97 is `29 00` (opcode41 shared advance), not the earlier table's `26 02 00 61` messageScript record. Command98 therefore starts at section offset `0x272A` / file `0x3BF6D`, ends at `0x272C`, and does not overlap the next descriptor. Full 99-record cursor replay is recorded in `docs/FREEMAP_SECTION29_NATIVE_CALLER_TRACE_NOTES.md`; semantic graph/hash are unchanged.

### SetGameEnd EventCheck fourth-argument correction — 2026-12-19

Paired ARMv6/ARMv7 inspection corrects the older selector4/selector7 tuple text in the section28/29 notes: `SetGameEnd` calls `EventCheck(4,4,state,0)` and `EventCheck(4,7,state,0)`. Argument3 is the state index; argument4 is `GetSoldier(state)` and is zero at the passed gate. Section27's matching descriptors are decoded using this corrected tuple.

### Related SetGameEnd selector4 tuple correction — 2026-12-19

The same `EventCheck(4,4,state,state)` wording in Map32/33/34 trigger notes was corrected to `EventCheck(4,4,state,0)`. SetGameEnd passes the state index as argument3 (selector4 compares it to descriptor+19); argument4 is `GetSoldier(state)` and must be zero to pass the call gate.

### Section24 event0 full 344-command structural branch map — 2026-12-19

`docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md` records all344 command indices and branch groups. Census:11 expression,20 flag,100 baseChain,50 mapFill,100 mapWrite,11 ifScript,20 goto,one ten-target opcode39,30 advances and one ScriptFuncEnd. Phase A has ten 16-command groups at7,27,47,67,87,107,127,147,167,187; each uses five baseChain, ten mapWrite and clears its group0 bit (bits0,1,2,3,4,5,6,11,12,13). Phase B uses ten 14-command alternatives selected by cmd203 targets204 through330; each has five baseChain/five mapFill, sets the matching group0 flag, carries an action6 operation0 record and exits to343/ScriptFuncEnd. Exact RNG/slot4 operation and detailed per-command tuples remain Open.

### Section24 event0 selector1 caller trace — 2026-12-19

`docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md` records paired selector1 path. `Scene::Game::turnEnd()` calls `EventCheck(4,1,0,0)` before turn-count increment at V7 `0x1D550` / V6 `0x1E1F0`. CheckExtraEvent selector1 accepts descriptor word `0x270F` unconditionally. The common hasWinner gate still applies; successful EventCheck then calls ReserveScript(0), whose direct-active or queue path depends on Script+0x108. Event0 body has344 commands, `[0x19D9,0x24A3)`, wire2762/native2418, SHA `94ca254f…ce64aeaf`.

### Section24 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION24_STRUCTURAL_NOTES.md` records bounds `[0x2EA00,0x31355)`, size0x2955, section SHA `5a9d1533…cf9c91dc6`; mode0/control0x0C and12 CP932 prefixes; cursor table0xB24 with256 signed-BE16 reads ending at0x19B8; eight event descriptors/473 commands/3,740 wire/3,267 native bytes; exact end0x2955 and zero trailing bytes. Event0 is selector1 wildcard0x270F and has344 commands, the next caller/body target. Section25 has separate complete source replay closure.

### Section25 source replay closure — 2026-12-19

All17 section25 event bodies were independently replayed from the original extracted freemap.dat after the individual traces. Every wire length, descriptor/body interval, native body length and SHA-256 matches `FREEMAP_SECTION25_STRUCTURAL_NOTES.md`; totals197 commands/1,460 wire/1,263 native; last cursor0x2421 exactly the section size. No nested bytes or discrepancies remain at the static parser boundary. Section25 is statically closed; actual runtime gates, Sally-base reachability, generalId and localized outputs are still Open.

### Section25 event3 — complete type4/selector4 state3 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §22 records all16 wire/native commands and exact bounds/hash. Event3 maps to SetGameEnd state3 and tests GetAliveStateCount()==1. False executes tone-in/generalMessage(state3,base26)/tone-out/set group0 bit8/ScriptFuncEnd. True skips to the second sequence, does tone-in/generalMessage/tone-out, wait10, messageScript `(2,0,0,0)`, then set bit8, wait10, generalMessage(state0/base11), and gameEndScript(0) clears ScriptStack. The true-path wait/message/flag order is distinct from events1/2.

### Section25 event2 — complete type4/selector4 state1 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §20 records all16 wire/native records and exact bounds/hash. Event2 maps to SetGameEnd state1. Command0 checks GetAliveStateCount()==1; false performs tone-in/generalMessage(state1,base26)/tone-out/set group0 bit10/ScriptFuncEnd; true branches to the second block, message `(2,0,0,0)`, waits, generalMessage(state0,base11), then gameEndScript(0) clears ScriptStack. Runtime ruin/entry state, localized output and result0 label remain Open.

### Section25 event1 — complete type4/selector4 state2 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §18 contains all16 wire/native records and exact bounds/hash. Event1 maps to SetGameEnd state2. Command0 checks GetAliveStateCount()==1; false executes tone-in/generalMessage(state2,base26)/tone-out/set group0 bit9/ScriptFuncEnd, true branches to the second block, message `(2,0,0,0)`, wait10, generalMessage(state0,base11), then gameEndScript(0) clears ScriptStack. Runtime ruin/entry state, localized output and result0 label remain Open.

### Section25 event0 — complete type4/selector4 state0 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §17 records all7 wire/native records, exact offsets and hashes. Event0 is called by SetGameEnd for state0. It performs tone-in, generalMessage on STATE_DATA[0] using base26, tone-out, sets group0 bit7, wait10, messageScript `(2,1,0,0)`, and gameEndScript(1) clears the ScriptStack after writing Game+0xA850=1. Runtime gates, generalId/text and selector1 meaning remain Open.

### Section25 type1 event6 — complete deferred-start body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §16 preserves all7 wire/native records and exact bounds/hash. EventDataInit type1 stores event index6 in Script+0x118; RunStartScript later submits it to ReserveScript and clears the slot, so the body is not executed during LoadMapEvent. Four opcode3/action3 commands write STATE_DATA+0 values for indices0,2,3,1 to0,1,1,2; on a changed old team they call paired `BetrayFunc` before the final store. Opcode14 selects WinInfo 0x68, opcode28 waits20 update calls, and final message tuple is `(2,223,0,0)`. See §16 for paired addresses and runtime evidence boundaries.

### Section25 type2/selector4 corpus closure — 2026-12-19

The complete section25 type2/selector4 corpus (event5 and events7–16) has now been decoded. The only caller is DamageCalculate, with caller gates owner==active state and IsSallyBase; it passes baseIndex and BASE_DATA[baseIndex]+0x1C to EventCheck. All11 descriptor rectangles resolve to BASE_DATA indices66,38,2,61 and the auxiliary match set is exact. The consolidated flag/body matrix is in `docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §15. No runtime execution, Sally-base configuration, or +0x1C value is claimed.

### Section25 event15 type2/selector4 one-command body — 2026-12-19

Event15 maps to BASE_DATA[38], auxiliary2. Its one command is wire `04 04 00 00 02 00`, native `04 00 00 02 00`, `EventFlag(0,2,0)` and clears group0 bit2. Descriptor file `0x3372A`; body file `0x3374A`; native SHA `1a1dd4d3…7c41fad89`.

### Section25 event14 type2/selector4 one-command body — 2026-12-19

Event14 maps to BASE_DATA[2], auxiliary1. It is the same `EventFlag(0,3,0)` body as events10/11, clearing group0 bit3. Wire `04 04 00 00 03 00`, native SHA `d0afec12…7cf588d3b`; descriptor/body files `0x33704/0x33724`.

### Section25 event13 type2/selector4 one-command body — 2026-12-19

Event13 maps to BASE_DATA[61], auxiliary1. Its one command is wire `04 04 00 00 01 00`, native `04 00 00 01 00`, `EventFlag(0,1,0)` and clears group0 bit1. Descriptor file `0x336DE`; body file `0x336FE`; native SHA `b01cca9e…b2655792`.

### Section25 event12 type2/selector4 one-command body — 2026-12-19

Event12 maps to BASE_DATA[38], auxiliary1. Its one command is wire `04 04 00 00 02 00`, native `04 00 00 02 00`, `EventFlag(0,2,0)` and clears group0 bit2. Descriptor file `0x336B8`; body file `0x336D8`; native SHA `1a1dd4d3…7c41fad89`.

### Section25 event11 type2/selector4 one-command body — 2026-12-19

Event11 maps to BASE_DATA[2], auxiliary3. Its body is byte-identical to event10: wire `04 04 00 00 03 00`, native `04 00 00 03 00`, `EventFlag(0,3,0)` clears group0 bit3. Descriptor file `0x33692`; body file `0x336B2); native SHA `d0afec12…7cf588d3b`.

### Section25 event10 type2/selector4 one-command body — 2026-12-19

The original archive confirms event10 maps to BASE_DATA[2], auxiliary2. Its only command is native `04 00 00 03 00`, which is `EventFlag(0,3,0)`: clear group0 bit3. Wire `[0x2337,0x233D)`, file `[0x3368C,0x33692)`, native SHA `d0afec12…7cf588d3b`. The flagScript and EventFlag ARMv6/ARMv7 addresses and operation0=flopClear are documented in the section25 note §9.

### Section25 event9 type2/selector4 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §8 records all ten wire/native commands and exact offsets/hash. Event9 maps to BASE_DATA[61], aux0. It waits20 updates, sets group0 bit1, requires bits2 and3 set, and ends without result on either failed gate. Success submits `(2,137,0,0)`, waits20, generalMessage(STATE_DATA0,base11), then gameEndScript(0). Events7/8 rotate the initially-set bit and the two gate bits.

### Section25 event8 type2/selector4 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §7 records all ten wire/native commands and exact offsets/hash. Event8 maps to BASE_DATA[2], aux0. It waits20 updates, sets group0 bit3, requires bits1 and2 set, and ends without result on either failed gate. Success submits `(2,137,0,0)`, waits20, generalMessage(STATE_DATA0,base11), then gameEndScript(0). Event7 uses the same successful tuple/tail but sets bit2 and gates bits1/3.

### Section25 event7 type2/selector4 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §6 preserves all ten wire/native commands and exact offsets/hash. Event7 maps to BASE_DATA[38], aux0. It waits20 updates, sets group0 bit2, tests bits1 and3 as already-set gates; either failure reaches ScriptFuncEnd. Both set gates lead to EventData `(2,137,0,0)`, wait20, dynamic generalMessage(STATE_DATA0,base11), then result0 via gameEndScript and ScriptStackClear.

### Section25 event5 type2/selector4 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §5 records all seven original wire/native records and exact offsets/hash. Event5 is the wildcard selector4 for BASE_DATA[66]. Its commands do tone-in, state0 generalMessage, tone-out, set group0 bit0, wait10, submit EventData `(2,136,0,0)`, then `gameEndScript(1)` writes Game+0xA850=1 and clears the ScriptStack.

### Section25 type2 CheckBaseEvent caller audit — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §5 records all11 eventType2 call sites in each executable. Only DamageCalculate uses selector4: V7 `0x2EB90`, V6 `0x2FB3C`, arguments `(2,4,baseIndex,BASE_DATA[baseIndex]+0x1C)`, after owner/IsSallyBase gates and before clearing +0x1C. The other10 callers use selectors1,2,3,5 or6. Section25 type2 rectangles resolve to BASE_DATA indices66 (wildcard),38,2,61 with the exact aux values tabled.

### Section25 event4 complete 91-command selector5 body — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §4 records all91 wire/native strings with section/file offsets,697 wire bytes,606 native bytes and SHA. Branch graph: neutral>=11 short-circuit; high states0/3/2/1 >=21; low states0/3/2/1 <=3; two group0 set-bit gates per candidate skip it; action bodies merge at cmd89/cmd90. All25 ifScript conditions,15 gotos,10 cursor advances,16 tone commands,8 generalMessage commands,16 group0 flag writes and final low-D clear-bit16 anomaly are preserved.

### Section25 native caller matrix — 2026-12-19

`docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` maps selector4 events0–3 to SetGameEnd states0,2,1,3 and selector5 event4 (+19=4 wildcard) to SetBaseUser valid-owner-change calls. It includes paired call PCs/argument tuples, the exact event4 descriptor and 82/91 command-string comparison against section27 event1. Nine changed indexes carry thresholds11, four high21, four low3.

### Section25 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION25_STRUCTURAL_NOTES.md` validates bounds `[0x31355,0x33776)`, section SHA, dimensions30×21, mode0/control0x0C,12 CP932 prefix entries,256 signed-BE16 cursor reads and17 descriptors/197 nested commands. It ends exactly at `0x2421` with zero trailing bytes. Event4 is type4/selector5 wildcard4 with91 commands; it shares82 native command strings with section27 event1 and differs at indexes1,5,16,27,38,49,60,71,82.

### Section26 event6 complete 99-command body — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION26_NATIVE_CALLER_TRACE_NOTES.md` §4 preserves all99 wire/native records, exact offsets and SHA. Neutral-base gate is>=17; the four high-count predicates are>=32; the four low predicates are<=4. All candidate branches, message/tone/flag operations and common ending are mapped. High D checks entry-state2 but counts/messages state1; Low D clears group0 bit16 rather than17.

### Section26 caller and initial event lifecycle — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION26_NATIVE_CALLER_TRACE_NOTES.md` maps event0 type4/selector1 to turnEnd at pre-increment count29; events2/3/4 selector4 to SetGameEnd states0/2/1; event6 selector5 wildcard4 to valid-base owner changes; type0 event1 to direct activation after ScriptStackClear; and type1 event5 to Script+0x118. It records that BASE_DATA[8]/[80] begin type0/owner-1/soldier5. Type0 event1 removes both; event0 restores both, changes owner to0 and calls mapReWrite(0,8) / mapReWrite(8,0). Each owner transition calls selector5 EventCheck. ReserveScript directly activates when no script is active and does not deduplicate indices in its normal queued path.

### Section26 nested-command count correction — 2026-12-19

The section26 structural note's total row was corrected from147 to152 nested commands. The seven source counts sum as9+2+7+16+16+3+99=152. The 1,151 wire-byte sum,999 native-byte sum, all exact stream boundaries and zero trailing bytes remain unchanged.

### Section26 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION26_STRUCTURAL_NOTES.md` records bounds `[0x33776,0x35A22)`, section SHA, dimensions27×27, mode0/control0x0C,12 CP932 prefixes, all256 chained signed-BE16 cursor reads, seven descriptors/152 commands and exact-end parse. Event0 is type4/selector1 with signed BE16 operand0x001D; event6 is selector5/wildcard4; event1 is type0 immediate; event5 is type1 deferred.

### Section27 short event bodies — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION27_NATIVE_CALLER_TRACE_NOTES.md` §3 records all27 wire/native command rows for events0,2,3,4,5. Event0 sets group0 bit7, waits, submits tuple (2,1,0,0) and writes Game+A850 result1; events2/3/4 set bits9/8/10 after tone/generalMessage pairs; event5 submits tuple (2,0,0,0), state0 generalMessage and ends via wait0/end-of-list. No descriptor-order execution claim is made.

### Section27 caller and event1 trace — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION27_NATIVE_CALLER_TRACE_NOTES.md` maps all six type4 descriptors to paired ARMv6/ARMv7 routes and decodes the complete91-command selector5 owner-change event1. Exact SetGameEnd tuples are (4,4,state,0) / (4,7,state,0); selector5 is (4,5,newOwner,0). Event1 has global neutral-count threshold12, four high candidates at>=23, four low candidates at<=4, no entry-state predicates, and one preserved Low D bit16-clear anomaly.

### Section27 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION27_STRUCTURAL_NOTES.md` records bounds `[0x35A22,0x379F3)`, section SHA, dimensions21×21, mode0/control0x0C, 12 CP932 prefix entries, all256 signed-BE16 cursor reads, six type4 descriptors and118 nested commands. It ends exactly at the section boundary. No previous section27 or Map ID26 native trace was found in the current HANDOFF/RESEARCH_STATUS or map-trace document inventory.

### Section28 selector5 99-command body — 2026-12-19

`docs/FREEMAP_SECTION28_NATIVE_CALLER_TRACE_NOTES.md` §7 preserves every wire/native command record, section/file offset, source stream SHA and paired caller route. The body short-circuits at neutral-base count>=14, then scans high candidates at>=21 and low candidates at<=4 in state order0,3,2,1. The High D entry-state index2 and Low D clear of group0 bit16 are preserved as original source asymmetries.

### Section29 native caller and short-event trace — 2026-12-19

`docs/FREEMAP_SECTION29_NATIVE_CALLER_TRACE_NOTES.md` records paired ARMv6/ARMv7 SetGameEnd and SetBaseUser EventCheck arguments, selector4/5/7 predicates, the deferred type1 slot, all30 short-event records and the full99-command event5 semantics. The two-pass GetBaseCount priority scan, dynamic general messages, tone pairs and group0 flag writes are mapped; the High D / Low D asymmetries are explicit. The next task is to audit remaining freemap.dat section coverage and select a genuinely untraced section.

### Section29 structural checkpoint — freemap.dat — 2026-12-19

`docs/FREEMAP_SECTION29_STRUCTURAL_NOTES.md` records the original section hash, bounds, 12 CP932 prefix entries, 256 chained signed-BE16 cursor reads, seven event descriptors and 129 nested commands. The native-format parse reaches exact section end; event order and triggers remain Open.

### Section9 diagnostic event0/event1 command trace — 2026-12-19

`docs/MAPDAT_SECTION9_STARTUP_TRACE_NOTES.md` preserves all 108 wire/native records and paired handler semantics.

- map.dat section9 bounds `[0xF891,0x12767)`, length `0x2ED6`, SHA `8dee6e11cdfa21e32f93bb91c75916d32fa75bff53390cafdafddf719a93907f`; tgs/trial share section bytes except event1 command90's two coordinate bytes.
- Diagnostic event0/type0 has7 commands; event1/type1 has101. The directory begins at section-relative `0x2505` and parses exactly to section end, but stock mode3 control0x0B stalls at progress3 and does not reach that directory.
- event0 sets BASE_DATA[12]+0x2C bit0x02, checks group2/bit29, conditionally sets skip target6, requests BGM2, then sentenceScript double-advances over wait15 and reaches ScriptFuncEnd.
- event1 checks the same group2/bit29 and conditionally configures skip target100; its ordinary body has19 EventText tuples, five selector11/mode2 YAS effects for STATE_DATA[3,1,0,3,1], one generic selector22/mode0 coordinate effect, eight map-scroll commands, 33 waits (620 update passes), one flash, two fades, one SE selector24→Manager index17, BGM track7, then sets group2/bit29.
- At iteration193/entry3, the stock mode3 byte cursor first requests index0x2EEB from a string of length0x2ED6. SDK operator[] does not bounds-check; the physical result of the following LDRB remains unknown.
- Research Stage0–3 stays65.4% (17/26 weighted points); documentation alone does not change it.

### Section8 diagnostic startup event decode — 2026-12-19

`docs/MAPDAT_SECTION8_STARTUP_TRACE_NOTES.md` preserves all 40 wire/native command records and the paired handler map.

- section8 bounds in map.dat `[0xCE52,0xF891)`, size `0x2A3F`, SHA-256 `275d73552caa906fae57a37b4db0531a40c6f1ac87de8f7a40e5107b2d43af57`; identical bytes occur in tgs2009_map.dat and trial_map.dat.
- The diagnostic directory is exact-end: nine descriptors, event0/type0 has 8 commands, event7/type1 has32; 256 chained cursor reads; no trailing bytes. Native control `0x07` still stalls at progress3, so no stock execution is claimed.
- event0 clears base_type_index for BASE_DATA[74] and [85] through opcode9's removal/cleanup path; checks group2/bit25, conditionally configures skip target7, requests BGM2, then sentenceScript double-advances over wait15 and reaches ScriptFuncEnd.
- event7 checks the same group2/bit25, optionally configures skip target31, scrolls to STATE_DATA[1] and [0] head-bases, plays two selector11/mode2 YAS effects for states1 and0, submits five EventText tuples, and sets group2/bit25 at its terminal flag command.
- Its nine opcode28 waits total 180 Script/EventCtrl update passes, excluding effect completion and distance-dependent map-scroll waits.
- Research Stage0–3 remains 65.4% (17/26 weighted points); diagnostic decode and documentation do not increase the score.

### Section7 startup event decode — 2026-12-19

`docs/MAPDAT_SECTION7_STARTUP_TRACE_NOTES.md` preserves all 70 wire/native command records and the paired handler map.

- section7 bounds `[0xA832,0xCE52)`, size `0x2620`; SHA-256 `a99c8b44a3ebb4859be2f5acd5c5cd76817273928bc3e73f77c617b6c9c89f86`. The same bytes occur in tgs2009_map.dat and trial_map.dat.
- The diagnostic directory is exact-end: seven descriptors, event0 6 commands, event1 64 commands; no trailing bytes. Native control `0x07` still stalls at progress3, so no stock execution is claimed.
- event0 sets BASE_DATA[32]+0x2C bit0x02, checks group2/bit22, conditionally configures skip target5, requests BGM2 and double-advances through sentenceScript.
- event1 sets STATE_DATA first-word values [0,1,1,0] across indices0..3, uses the same group2/bit22 clear gate / skip target63, emits 17 EventText tuples, performs three selector11/mode2 YAS effects and two STATE_DATA head-base scrolls, and sets group2/bit22 at the end.
- Its 22 opcode28 waits total 390 Script/EventCtrl update passes, excluding effect completion and distance-dependent map-scroll waits.
- Research metric remains 65.4% (17/26); diagnostic decode and documentation do not increase the weighted score.

### Confirmed native results saved

`docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md` contains the paired Game lifecycle/Resume RE; `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` contains the full native data/command trace for map IDs 29 and 35.

**Completed map-29 startup pair:**
- All 38 nested commands of deferred type-1 event index 0 are decoded: branch gates, skip target, waits, base effects, scroll operations, all nine EventText argument tuples, gated no-op BGM command, final flag mutation and ScriptFuncEnd.
- EventDataInit immediately reserves type-0 event index 1; updateMapView's RunStartScript later appends type-1 event index 0 behind it. The type-0 script therefore runs first; then the deferred event; then start YAS.
- Both events test EventFlag group2 bit43. The deferred event sets that same bit at command36; group2 mutation persists through SaveData::Skip/direct_flag.dat.
- **Inferred:** bit43 is the repeat-visit completion/skip-enable marker: first run leaves skip targets disabled; after deferred event completion the bit is saved; repeat runs configure type0 target5 and deferred target37. Its user-facing label remains Open.
- Map35's full 27-command state-gated inventory conversion event remains in the same dedicated native note.

### Map ID 30 / section 31 — first confirmed checkpoint

The first structural fact is saved in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 3 and `docs/RESEARCH_STATUS.md`:

- Original section bounds `[0x3DBAC,0x3F4FF)`, size `0x1953`; mode-0 prefix and all 256 chained BE16 cursor reads complete, event-count byte at `0x15EE` is 6, and the parser consumes the complete section with no trailing bytes.
- Event index 1 is type 0 (6 commands); event index 2 is type 1 (31 commands).
- Both command-0 records test EventFlag group2 bit45 for clear. Their skipGoto configuration strings set raw targets 5 (type0) and 30 (type1).
- This does not assign a user-facing meaning to bit45 or equate it with map29 bit43.

### Completed map ID 30 / section 31 command-level trace

The full command trace is saved in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 3 and summarized in `docs/RESEARCH_STATUS.md`.

- Type-0 event index 1 (six commands) checks EventFlag group2 bit45. Clear branches over skipGoto; set configures target5. It requests BGM selector2; sentenceScript's synchronous internal + common cursor increments skip wait15 before ScriptFuncEnd.
- Deferred type-1 event index 2 (31 commands) checks the same bit and configures target30 when set. All commands are decoded, including ten numeric EventText tuples; selector11/mode2 state-0 base-point effect; selector18/mode0 matrix(2,0) generic base-cursor effect with state18 wait; BGM-fade gate zero/no-op; and final flag set.
- The final command is EventFlag(group2,bit45,operation1/set). Group2's native common tail persists its sixteen words via SaveData::Skip. **Inferred:** bit45 is a persistent map30 event-pair completion/skip-enable marker; no player-facing name is assigned.
- The 31-command event contains no opcode24 mapScrollScript. The generic selector18 atlas visual name is Open because base_flash.png is absent from the source archive.

### Map ID 31 / section 32 — startup Script trace completed

Full raw-command table and handler evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 4. General opcode-7 behavior is updated in `docs/MAP_EVENT_NOTES.md`; summary is in `docs/RESEARCH_STATUS.md`.

- Event index2 (type0, 6 commands) is reserved immediately; event index1 (type1, 42 commands) is deferred in Script+0x118 and released later by RunStartScript. MapID31 is in the FreeMap mask 0xBF set-bit route; type0 executes before type1 despite the reversed event indices.
- Paired native `itemScript`: ARMv7 0x6EB8C / ARMv6 0x70390, matching block layout. Positive control inserts into the first empty slot of STATE_DATA+0x28; negative control removes exact-value matches; zero is a no-op. Map31 type1 commands 0–4 each request +1 for item values 0, 2, 3, 7, 5 in STATE_DATA[0]. Existing occupied slots are not overwritten.
- Both startup events check EventFlag(group2,bit47,operation3) for clear. Immediate event configures skip target5 only when bit47 is set; deferred event configures target41 only when bit47 is set. The five item additions happen before the deferred event's check.
- Deferred event then runs base-point YAS effect on STATE_DATA[0] with state18 wait; emits eleven numeric EventText tuples; map-scrolls to explicit matrix coordinate (8,0); plays a second base-point YAS effect at (8,0) with wait; then scrolls to the current STATE_DATA[0] head-base.
- Final command sets EventFlag(group2,bit47,operation1); group2 changes persist through SaveData::Skip/direct_flag.dat. **Inferred:** bit47 is a persistent map31 completion/skip-enable marker. It does not auto-skip: opcode35 configures Script+0x11C and Script::skip() consumes it after a separate skip request.
- Event index0 type2 and indexes3–5 type4 remain separate EventCheck-triggered records, not part of this startup pair. Pre-event inventory and localized names remain Open.

### Map ID 32 / section 33 — structural checkpoint

Saved in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 5 and `docs/RESEARCH_STATUS.md`.

- Section bounds: `[0x416F1,0x438F2)`, size `0x2201`; 21×21 dimensions; mode0 control `0x0C`; 12 prefix entries; all 256 signed-BE16 cursor reads end at event-count offset `0x1624`; event count 16; the event parser consumes the complete section with no trailing bytes.
- Event0 is type0/12 commands; event1 is type1/29; events2–4 type4/16,23,51; events5/6 type3/28 each; event7 type4/9; events8/9 type3/28 each; events10/11 type2/9 each; events12–15 type3/28 each.
- The structure is saved, but startup order and the actual role of the other fourteen records are not yet claimed.

### Map ID 32 / section 33 — startup and area-event trigger trace completed

Full records are in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 5; handler definitions in `docs/MAP_EVENT_NOTES.md`; summary in `docs/RESEARCH_STATUS.md`.

- Section `[0x416F1,0x438F2)`, size `0x2201`; 21×21; mode0/control `0x0C`; 12 prefix entries; all 256 chained BE16 reads end at `0x1624`; 16 descriptors parse exactly to section end.
- Type0 event0 (12 commands) is queued immediately; type1 event1 (29 commands) is deferred at Script+0x118 and released later by RunStartScript. MapID32 follows the set-bit branch of FreeMap mask0xBF.
- Type0 sets group0 bits1–4, then checks group2 bit49; requests BGM selector2; sentenceScript skips the following wait15 in Free mode. Deferred event1 checks bit49, emits eight numeric EventText records, map-scrolls to explicit coordinate(3,2), appends selector18 cursor markers at(1,1)/(5,1) with state18 wait only on the latter, scrolls to the state0 head base, uses a disabled BGM gate, then sets group2 bit49. Group2 mutation persists through SaveData::Skip/direct_flag.
- **New confirmed link:** type3 descriptor records 5/8 require group0 bit1, 6/9 bit2, 12/13 bit3, and 14/15 bit4, all expected set. Each pair shares one 1×1 chip-area anchor and uses owner filters0/1 respectively; +18 and +20 are zero.
- BattleFunc checks EventCheck(3,0,armyIndex,0) for its 30 ARMY_DATA rows; CheckAreaEvent tests the interpolated army position against descriptor rectangle and owner filter before recording army/event attribution. Thus the four startup group0 flags gate eight spatial army events, not just isolated script state.
- Still unproven: whether an army actually enters a target region in live play, and localized/game-facing meanings.

### Map ID 32 / section 33 — all eight type-3 area scripts decoded

Full raw template, offsets, parameter differences and branch analysis are saved in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 5.5; summary in `docs/RESEARCH_STATUS.md`.

- All eight type3 command lists are 28 commands. Only indexes9/17/26/27 differ. Three generalMessage commands select STATE_DATA row matching owner filter0/1; final flagScript clears the pair's group0 bit.
- Command0 assigns Random(101) to Script+0x78[11]. Command1 jumps to27 when this value >75. Otherwise randomGoto selects among [3,3,3,11,11,20], encoded multiplicities 3:2:1.
- Branches submit EventText (2,135,0,0), (2,136,0,0) or (2,137,0,0), then use expression outer selector5/subselector1 to add +3/+5/+7 soldiers to the current EventArmy row at ARMY_DATA+0x08, subject to native row/owner-total cap999. GeneralMessage derives dynamic text key/offset from the selected state's STATE_DATA+0x14 field.
- Every path clears the triggering group0 bit at command27. The >75 branch clears it without message/troop change. The 28-command lists end implicitly at index28; no explicit opcode42. No opcode18/22/24/25/26 occurs.
- **Inferred:** each bit gates a one-shot spatial opportunity shared by its owner0/owner1 descriptor pair. Actual RNG outcome, live map traversal and dialogue names remain Open.

### Map ID 32 / section 33 — all triggered-event records traced; Map32 closed

Full paired-architecture evidence is saved in:
- `docs/MAP32_TRIGGER_EVENT_TRACE_NOTES.md` — type2/type4 callers, selector dispatch, corrected event4 descriptor and all 51 raw nested records/control flow;
- `docs/MAP_EVENT_NOTES.md` — shared ConditionCheck default behavior for categories above5;
- `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md` — SetBaseUser owner-change call semantics;
- `docs/RESEARCH_STATUS.md` — current summary and active next task.

Map32 type-2 events10/11 are called from DamageCalculate. Type-4 events2/3 are SetGameEnd selector4 candidates for state0/state1; event7 is the turnEnd selector1 record. Event4 is distinct: selector5, +19=4 wildcard, and is reached from the old/new-owner-different branch of SetBaseUser via `EventCheck(4,5,newOwner,0)` (V7 core/compare/call `0x2CE2C/0x2CF10/0x2CF38`; V6 `0x2DDA4/0x2DE88/0x2DEB0`).

**Critical confirmed Map32 event4 behavior:** the original 51-command stream parses exactly, but command0 opcode41 advances to command1 opcode37, whose category is 13 and encoded target is 0. Both ConditionCheck implementations return true for category >5 by default (V7 `0x73420 → 0x73778`; V6 `0x74C68 → 0x74FC0`). ifScript stores target-1, ScriptFunc increments back to0 and its internal command dispatch loop repeats. The cycle is inside a single ScriptFunc invocation (V7 fetch/advance/backedge `0x73890/0x73BB8/0x73BD4`; V6 `0x750D8/0x753FC/0x75418`). Commands2–50, including the later EventText/tone/flag records, are unreachable from this path. A gameplay stall is inferred, not a confirmed observed UI symptom. Do not retain earlier handoff statements that event4 is shadowed on selector4 or that selector5 compares +19/+20 as a BE16.

### Map ID 33 / section 34 — closed

Full evidence: `docs/MAP33_TRIGGER_EVENT_TRACE_NOTES.md`; status: `docs/RESEARCH_STATUS.md`.

Map33 section34 `[0x438F2,0x45550)`, size `0x1C5E`; five event records parse exactly. Event2/event3 are SetGameEnd selector4 candidates for state0/state1; event4 is a SetBaseUser selector5 owner-change candidate. All three triggered scripts are fully decoded: event2 ends with gameEnd result1; event3 tests/sets group2 bit53, has BGM/flash/sound/12 EventText records and ends result0; event4's distinct 51-command acyclic graph tests neutral/base counts and group0 bits13/14/10/17/7/21/24 and applies four possible tone/EventText/flag branches.

Map33's own startup pair is also closed. Event0/type0 is reserved immediately; event1/type1 is held in Script+0x118 and later reserved by updateMapView's RunStartScript (V7 `0x17288`, V6 `0x17E38`), behind event0. Both run before the later toStartAnimation/YAS route on map IDs29–34. They both check group2 bit52 for clear; when set, they configure skip targets5 and35 respectively. Event0 requests BGM2 and sentenceScript double-advances over wait15; event1 emits 15 numeric EventText tuples, sets group2 bit52 and persists the group2 flag array through SaveData::Skip. The final EventText tuple is `(2,125,0,30)`.

### Map ID 34 / section 35 — closed

Full original-resource trace: `docs/MAP34_TRIGGER_EVENT_TRACE_NOTES.md`; current summary: `docs/RESEARCH_STATUS.md`.

Section35 bounds `[0x45550,0x4707B)`, size `0x1B2B`; mode0/control `0x0C`; 12 prefix entries; first BE16=26 at `0x0FEC`; 256 chained signed-BE16 reads end at `0x17F0`; five records parse to end with zero trailing bytes. Event directory: type0/6, type1/45, type4/7, type4/19, type4/51.

Important parser invariant: the nested record's signed-length byte is not part of the command string. All command analysis uses `marker + payload`, exactly as native LoadMapEvent constructs std::string.

Type0 event0 and deferred type1 event1 both check group2 bit54. Event0 configures skip target5 only when bit54 is set, requests BGM2, then sentenceScript double-advances past wait15. Event1 configures skip target44 on set bit; it has a state0 head-base effect wait, two map-scroll operations (explicit matrix coordinate3,7 then STATE_DATA[0] head base), tone and EventText sequence, then sets bit54 and persists group2 through SaveData::Skip. updateMapView RunStartScript reserves event1 behind event0 (V7 `0x17288`, V6 `0x17E38`); both run before the YAS route.

Type4 events2/3 are SetGameEnd selector4 state0/state1: event2 is tone/EventText/wait then gameEnd result1; event3 tests/sets group2 bit55, can configure skip17, emits BGM/EventText sequence, then gameEnd result0. Type4 event4 is SetBaseUser selector5 owner-change; its 51-command acyclic graph tests neutral-base count<=17, group0 bits7/14/21, state0 base count<=26/>=4 and chooses one of two tone/EventText/flag branches (s

### Map ID 35 / section 36 — all triggered-event bodies traced (2026-12-18)

Technical evidence: docs/MAP35_TRIGGER_EVENT_TRACE_NOTES.md; summary: docs/RESEARCH_STATUS.md.

- Section36 [0x4707B,0x490FE), size 0x2083; eight event records parse exactly to section end. No type0 record. Event5 is the separate, already-decoded type1/27-command startup script.
- All seven type4 trigger routes and nested bodies are closed: selector4 events0–3 (7/5/5/5 commands), selector1 event4 (33), selector5 event6 (99), selector7 event7 (5). Paired ARMv6/ARMv7 callers, selector gates, command graphs and side effects are recorded in the technical note.
- Event6's 99-command SetBaseUser graph and event4's 33-command turnEnd graph are forward-only; no Map32-style non-terminating command cycle.
- Open: initial Script+0x78 slots4/5, runtime branch-state values, active army matches, dynamic generalId/localized message content and exact visual meaning of overlay chips. Do not assign a turn schedule without proving initial counter va
### Map ID 36 / section 37 — all trigger routes, startup order and bodies closed (2026-12-18)

Technical evidence: docs/MAP36_TRIGGER_EVENT_TRACE_NOTES.md; shared semantics: docs/MAP_EVENT_NOTES.md.

- Section37 [0x490FE,0x4AAAF), size 0x19B1, 15×30; mode0/control 0x0C; 12 prefix entries; 256 chained BE16 cursor reads end at event count5; all nested bodies consume to section end.
- Directory: event0 type0/6; event1 type1/34; event2 type4/7; event3 type4/39; event4 type4/51.
- Type4 caller routes and bodies closed: event2 SetGameEnd state0; event3 SetGameEnd state1; event4 SetBaseUser owner change after sentinel gate. All three nested command streams decoded in paired ARMv6/ARMv7.
- Startup order proven: event0/type0 is reserved immediately; event1/type1 stored at Script+0x118 then updateMapView RunStartScript reserves it behind active event0. Map36 bit7 is set in mask0xBF. Both run before YAS transition.
- Event0 six-command body: group2 bit56 condition, optional skip target5, BGM2 request, opcode2 sentenceScript ignores payload under Free Map and double-advances cursor, skipping the apparent waitScript(15), then ScriptFuncEnd.
- Event1 34-command body: same bit56/optional skip33; 12 numeric EventText records; 14 waitScript commands, total190 update passes; selector14→SE index10 request; 8-pass red flash; inactive BGM fade; set/save group2 bit56; ScriptFuncEnd.
- Event3's group2 bit57 mutation and Event4's four-way forward-only graph are documented. Category0 comparison operand order B op A is corrected in shared notes and Map33/34/35 prose.
- Open only runtime values, playback outcomes, localized text, resource names and authored story intent. Research Stage0–3 remains 65.4%
### Map ID 37 / section 38 
### Map ID 37 / section 38 — all six type4 routes and all seven event bodies closed (2026-12-18)

Technical evidence: docs/MAP37_TRIGGER_EVENT_TRACE_NOTES.md; generic semantics: docs/MAP_EVENT_NOTES.md; startup census: docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md.

- Section38 [0x4AAAF,0x4CA16), size0x1F67, section SHA-256 545ac5077deeac30b5e001a8792b32210f62abe426fcf6f9f6629f878aec072f, dimensions24×24; mode0/control0x0C; 12 prefix entries; all256 chained signed-BE16 reads end at event count7; zero trailing.
- Directory: events0–3 type4 counts7/5/5/5; event4 type1 count3; event5 type4 count99; event6 type4 count5.
- Type4 caller routes: events0–3 selector4 SetGameEnd state slots0,2,1,3; event5 selector5 SetBaseUser after BASE_DATA sentinel and owner-change; event6 selector7 reference state0 predicate from each SetGameEnd state branch. All paired ARMv6/ARMv7 callsites and guards are recorded.
- Type1 startup event4: no type0 event. MapID37 misses first mask0xBF; after BGM3 request it matches bit27 of second mask0x2A06FFC3, then updateMapView RunStartScript reserves event4 and clears +0x118. Three commands: wait20, numeric EventText(2,218,0,0), wait20.
- Short type4 bodies events0–3 and6 are fully decoded: tones, dynamic generalMessageScript, group0 flag updates, waits, numeric results. generalId remains dynamic through STATE_DATA+0x14.
- 99-command event5 fully decoded. 33 conditionals,15 gotos,10 cursor advances,16 tone commands,8 generalMessage commands,16 flag writes, one ScriptFuncEnd. All48 branch edges are forward. Global neutral count >=18 exits; high phase uses state base counts >=30, low phase <=4; eight mutually exclusive presentation paths. Raw anomalies preserved: command39 tests isEntryState(2) in state1's first-phase group, and final low state1 action clears group0 bit16.
- Open only runtime state/count/gates, selector7 repeated reservation frequency, dynamic generalId and audio/text/flag presentation meaning. Stage0–3 remains65.4% (17/26).

### Map ID 38 / section 39 — all type4 caller routes and bodies closed (2026-12-18)

Technical evidence: docs/MAP38_TRIGGER_EVENT_TRACE_NOTES.md; shared semantics: docs/MAP_EVENT_NOTES.md.

- Section39 [0x4CA16,0x4ECAF), size0x2299, section SHA-256 78e25aff1c8ba71951853790bf8c3e10af117214c3b3c5989b197f10b558233f, dimensions27x30; mode0/control0x0C; 12 prefix entries; all256 chained BE16 reads end at0x1E5C; five events; exact parse to end.
- All five type4 caller routes proven in paired ARMv6/ARMv7: event0 selector4 SetGameEnd state0; event1 selector4 state2; event2 selector4 state1; event3 selector5 guarded SetBaseUser owner change; event4 selector7 relation predicate reference state0.
- Four short command streams are byte-identical to independently traced Map37 bodies; Map38 routes were separately matched. The 99-command event3 graph has 48 forward-only edges, neutral-count short circuit>=20, high state-count>=36, low state-count<=4 and eight mutually exclusive tone/generalMessage/flag branches.
- Preserve event3 anomalies: command39 checks isEntryState(2)==0 in state1's first phase; final low state1 action clears group0 bit16, not bit17.
- Open only runtime flags/counts, entry/ruin/union relations, dynamic generalIds, audio/text outcomes, and authored/player-facing meaning.

### Map ID 39 / section 40 — all nine event streams traced (2026-12-18)

Technical evidence: docs/MAP39_TRIGGER_EVENT_TRACE_NOTES.md; shared semantics: docs/MAP_EVENT_NOTES.md.

- Section40 is the final Free Map section (freemap.dat has 40 sections): [0x4ECAF,0x5090B), size0x1C5C, section SHA-256 c613a09e770678f1dedc41d28fe7d150982b51d296b3fb595f489fc6c03aabfe, dimensions21x15; mode0/control0x0C; 12 prefix entries; all256 chained BE16 reads end at0x1702; count9; exact consumption to end.
- Directory: event0 type4/15 raw01 27 0F; event1 type0/1; events2/3/4 type4/5 raw04 02 00 / 04 01 00 / 04 03 00; event5 type1/3; event6 type4/99 raw05 04 00; event7 type4/7 raw04 00 00; event8 type4/5 raw07 00 00.
- All seven type4 callers confirmed in paired ARMv6/ARMv7: event0 selector1 turnEnd wildcard0x270F; events2/3/4/7 selector4 SetGameEnd states2/1/3/0; event6 selector5 guarded SetBaseUser owner change; event8 selector7 reference0 entry/ruin/union predicate through SetGameEnd.
- Startup queue confirmed: type0 event1 immediately reserves index1; type1 event5 deferred in Script+0x118. Map ID39 fails mask0xBF then passes bit29 of 0x2A06FFC3 after BGM3 request; updateMapView RunStartScript reserves event5 behind event1.
- Startup bodies: event1 writes base_type_index=-1 to explicit BASE_DATA[23] with native reference cleanup; event5 wait20 → numeric EventText(2,219,0,0) → wait20.
- Short type4 bodies events2/3/4/7/8 are decoded. Event0's 15-command selector1/turnEnd graph is decoded: counter Script+0x78[4] increments; count3 sets BASE_DATA[23] type4, waits6 and appends `(3,2)` overlay via opcode26 mapWriteScript; count7 clears the first OverrideMapChip vector via opcode25 mapFillScript, waits6, resets base_type_index to -1 with cleanup and counter0; other values end.
- Event6's 99-command selector5 graph is fully decoded: neutralBaseCount>=12 short-circuit; high phase state0>=16/state3>=22/state2>=16/state1>=16; low phase all states<=3; eight mutually exclusive tone/generalMessage/flag bodies; 48 forward-only edges and no cycles. Preserve the high-state1 `isEntryState(2)` guard and low-state1 clear of bit16 rather than bit17.
- Shared corrections: mapWriteScript is opcode26, mapFillScript opcode25. ToneScript arguments +3..+5 are RGB, +6 is maximum alpha, +7 wait flag. The affected Map35–Map39 traces decode `00 00 00 80 01` as black RGB / max alpha128 / wait1.
- Remaining Open items are live runtime gate/count/flag values, actual turnEnd/owner-change cadence, dynamic generalIds, audio/text/rendered outcomes, loc
### map.dat section 1 — all six event bodies and all type4 caller routes traced (2026-12-18)

Technical evidence: docs/MAPDAT_SECTION1_EVENT_TRACE_NOTES.md; native handlers/callers: docs/MAP_EVENT_NOTES.md, docs/DAT_FORMAT_NOTES.md, docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md and docs/GAME_UPDATE_DISPATCH_NOTES.md.

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; map.dat size105397, SHA-256 b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177; version1, 13 sections, header0x3C.
- Fresh Story `startStoryGame()` sets Game+0xA7E4/A7E8/A7E0=0; GameStart(false) calls LoadMapData(true); MapData selector0 selects map.dat, index0 selects first section.
- Section1 [0x3C,0x1699), size0x165D, section SHA-256 74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc, extents15x15. Control0x05 at section0x91F: mode1, five prefix records grouped one each; table0x94D, first signed BE16 +238, initial cursor0x0A3D; all256 reads end at event count offset0x1237; six records; exact consumption to end.
- Directory: event0 type0/9; event1 type1/46; event2 type4/28 raw `03 01 04`; event3 type4/22 raw `04 03 00`; event4 type4/4 raw `04 00 00`; event5 type4/43 raw `05 04 00`.
- All four type4 callers are proven in paired ARMv6/ARMv7: event2 selector3 SetBattle owner pair (third/fourth are armyOwner+1/baseOwner+1; descriptor +19/+20 require values1/4 collectively and `isBattled` false); event3 selector4 SetGameEnd state3; event4 selector4 state0; event5 selector5 SetBaseUser only after valid BASE_DATA sentinel and actual owner change.
- Fresh Story scheduling: type0 event0 reserves immediately; type1 event1 is deferred in Script+0x118. The path is process0 IntroductionText → process2 FadeIn → process4 MapView → process3 stage YAS. After that YAS completes, updateStageAnimation calls RunStartScript for selector0, which submits event1 behind event0 and clears +0x118. Event0 gets the first EventCtrl opportunity; event1's first ordinary EventCtrl opportunity is the GameScene update following YAS completion.
- Event0/type0 body (9): group2 bit1 clear condition, optional skip target8 if set, BGM2, sentenceScript (at fresh section index0 its terminal check is bypassed; double cursor increment skips command4), shared advances, wait30 update passes and ScriptFuncEnd.
- Event1/type1 body (46): SHA-256 bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d. Entry gate checks group2 bit1 clear; if set, configures skip target45. Three selector11/mode2 effect waits target STATE_DATA0/3/0. Twelve numeric EventText tuples (1,1,1,20), (0,2,2,0), (1,3,1,20), (0,4,2,0), (1,5,1,20), (0,6,2,0), (0,7,3,5), (1,8,4,21), (0,9,3,5), (1,10,4,21), (0,11,3,5), (2,12,0,0). Sixteen waitScript commands (60,20,10,20,10,10,10,30,20,10,10,10,10,30,20,20 EventCtrl update passes). Opcode30 at command43 is no-op; command44 sets/saves group2 bit1; command45 ScriptFuncEnd.
- Event2/type4 SetBattle body (28): SHA-256 8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2. Entry checks group2 bit2 clear; if set, skip target27. Three SE command selectors map to SoundEffect indices19/20/8. Two flash commands use RGB(127,127,127), alpha128, countdown4; draw only on odd countdown. Tone-in/out are black RGB, max alpha128, eight ToneFunc updates each. Six numeric EventText tuples `(0,13,3,5)`, `(1,14,2,3)`, `(0,15,3,5)`, `(1,16,2,2)`, `(0,17,3,5)`, `(1,18,2,2)`. Eleven waitScript commands (14/20/20/20/30/10/10/10/10/10/20 update passes). Command26 sets/saves group2 bit2; command27 ScriptFuncEnd.
- Event3/type4 SetGameEnd state3 body (22): SHA-256 185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2. It waits20, submits EventText(2,24,0,0), no-op bgmFade, and checks group2 bit3 clear. If bit3 is set it configures skip target20 and requests BGM2; otherwise it jumps directly to command6. The body tones black in/out over eight updates, submits five numeric EventText tuples `(0,19,2,0)`, `(1,20,1,20)`, `(0,21,2,0)`, `(1,22,1,20)`, `(0,23,2,0)` with waits, no-op bgmFade, sets/saves group2 bit3 and runs gameEndScript(0). Opcode40 clears ScriptStack; trailing opcode42 at command21 is unreachable.
- Event4/type4 SetGameEnd state0 body (4): SHA-256 f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98. It waits20, submits EventText(2,25,0,0), gated no-op bgmFade, then `gameEndScript(3)`. Opcode40 stores Game+0xA850=3 and clears ScriptStack. No result label is assigned.
- Event5/type4 SetBaseUser body (43): SHA-256 b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09. Global short-circuit neutralBaseCount>=6 → ScriptFuncEnd. Otherwise first qualifying branch among: group0 bit0 clear & state3 base count>=15; bit1 clear & state0>=3; bit2 clear & state3<=3; bit3 clear & state0<=3. Each selected body tone-in/message/tone-out (black RGB, max alpha128, 6 ToneFunc updates) plus two group0 flag changes. Numeric EventText tuples `(0,110,3,6)`, `(0,105,2,1)`, `(0,112,3,7)`, `(0,107,2,2)`. The graph has 16 strictly forward conditional/goto edges and no cycles. Preserve the exact group0 set/clear transitions; group0 does not use EventFlag's special group2 SaveData::Skip tail.
- Group2 bits1/2/3 are set/saved by events1/2/3; event0 and the respective bodies check those bits on entry. Event5 changes group0 marker bits0–3. Initial values, skip-input use and group0 persistence via other mechanisms are Open.
- Remaining Open items for section1: live owner/state/count/flag predicates, actual event trigger reachability, sound/flash/tone/dialog presentation, localized text and authored meaning. All six event bodies and all type4 caller routes are decoded.

### map.dat section 1 — all six event bodies and all type4 caller routes traced (2026-12-18)

Technical evidence: docs/MAPDAT_SECTION1_EVENT_TRACE_NOTES.md; source and native-handler notes: docs/DAT_FORMAT_NOTES.md, docs/MAP_EVENT_NOTES.md, docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md and docs/GAME_UPDATE_DISPATCH_NOTES.md.

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; map.dat size105397, SHA-256 b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177; version1, 13 sections, header0x3C.
- Fresh Story start selects map.dat section index0. Section1 is [0x3C,0x1699), size0x165D, section SHA-256 74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc, extents15x15; mode1/control0x05; all256 cursor reads end at0x1237; six records and exact nested parse.
- Directory: event0 type0/9; event1 type1/46; event2 type4/28 raw `03 01 04`; event3 type4/22 raw `04 03 00`; event4 type4/4 raw `04 00 00`; event5 type4/43 raw `05 04 00`.
- All four type4 callers are proven in paired ARMv6/ARMv7: event2 selector3 SetBattle owner pair (third/fourth are armyOwner+1/baseOwner+1; descriptor +19/+20 require values1/4 collectively and `isBattled` false); event3 selector4 SetGameEnd state3; event4 selector4 state0; event5 selector5 SetBaseUser only after valid BASE_DATA sentinel and actual owner change.
- Fresh Story scheduling: type0 event0 reserves immediately; type1 event1 is deferred in Script+0x118. The path is process0 IntroductionText → process2 FadeIn → process4 MapView → process3 stage YAS. After that YAS completes, updateStageAnimation calls RunStartScript for selector0, which submits event1 behind event0 and clears +0x118.
- Event0/type0 body (9): group2 bit1 clear condition, optional skip target8 if set, BGM2, sentenceScript (at fresh section index0 its terminal check is bypassed; double cursor increment skips command4), shared advances, wait30 update passes and ScriptFuncEnd.
- Event1/type1 body (46): SHA-256 bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d. Entry gate checks group2 bit1 clear; if set, skip target45. Three selector11/mode2 effect waits target STATE_DATA0/3/0. Twelve numeric EventText tuples (1,1,1,20), (0,2,2,0), (1,3,1,20), (0,4,2,0), (1,5,1,20), (0,6,2,0), (0,7,3,5), (1,8,4,21), (0,9,3,5), (1,10,4,21), (0,11,3,5), (2,12,0,0). Sixteen waits; command44 sets/saves group2 bit1; command45 ScriptFuncEnd.
- Event2/type4 SetBattle body (28): SHA-256 8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2. Entry checks group2 bit2 clear; if set, skip target27. Three SE selectors map to indices19/20/8; two flash commands use RGB(127,127,127)/alpha128/countdown4; black tone-in/out; six numeric EventText tuples; eleven waits; command26 sets/saves group2 bit2 and ends.
- Event3/type4 SetGameEnd state3 body (22): SHA-256 185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2. Wait20/EventText(2,24,0,0)/no-op BGM; group2 bit3 condition and optional skip/BGM2; black tone-in/out, five numeric EventText tuples and waits; set/save bit3; gameEndScript(0) clears ScriptStack; trailing opcode42 unreachable.
- Event4/type4 SetGameEnd state0 body (4): SHA-256 f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98. Wait20, EventText(2,25,0,0), no-op BGM, gameEndScript(3); stores A850=3 and clears ScriptStack.
- Event5/type4 SetBaseUser body (43): SHA-256 b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09. NeutralBaseCount>=6 short-circuits. Otherwise first eligible branch among group0 bit0 clear/state3>=15; bit1 clear/state0>=3; bit2 clear/state3<=3; bit3 clear/state0<=3. Each body black tone-in/message/tone-out and paired group0 writes. Tuples `(0,110,3,6)`, `(0,105,2,1)`, `(0,112,3,7)`, `(0,107,2,2)`. Sixteen strictly forward branch edges, no cycles; preserve exact set/clear transitions.
- Group2 bits1/2/3 are set/saved by events1/2/3; event0 and corresponding bodies test those bits. Event5 manipulates group0 bits0–3; persistence via other mechanisms remains Open. All six event bodies and type4 caller routes are decoded; remaining Open items are live predicates, branch occurrence, media/localization and authored meaning.
### map.dat section 2 — Story stage1 fully traced (2026-12-19)

Technical evidence: docs/MAPDAT_SECTION2_EVENT_TRACE_NOTES.md; shared semantics: docs/MAP_EVENT_NOTES.md; Story progression/resource selection: docs/DAT_FORMAT_NOTES.md and docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md.

- Section2 `[0x1699,0x2E75)`, size`0x17DC`, SHA-256 `9627b42d2d2068a5d66d20740c9337a9280bfb76c10def6c48729a10398bc377`, 15×15; mode3/control3, prefix0/6/12, 256 chained BE16 reads end at event-count `0x14A3`, six records, exact consumption/no trailing.
- Directory: event0 type0/6; event1 type1/37; event2 type4/20 raw`03 01 03`; event3 type4/20 raw`04 02 00`; event4 type4/4 raw`04 00 00`; event5 type4/23 raw`05 04 00`.
- Story progression/startup confirmed in ARMv6/ARMv7: non-final Result increments Game+A7E0 to1; EventDataInit immediately reserves type0 event0 and defers type1 event1 in +0x118; stage-YAS-completion RunStartScript submits event1 behind event0.
- All four type4 caller routes closed: event2 selector3 SetBattle owner pair; event3 selector4 SetGameEnd state2; event4 selector4 state0; event5 selector5 guarded SetBaseUser owner change.
- All six bodies decoded in `docs/MAPDAT_SECTION2_EVENT_TRACE_NOTES.md` §§7–12: event0 sentenceScript double-increment skips wait15; event1 37 commands/10 EventText/14 waits/230 passes/two state18 effects/two map scrolls/persistent bit4; event2 20 commands/three SE selector mappings/two flashes/174 wait passes/persistent bit5; event3 20 commands/five EventText/70 wait passes/BGM2/persistent bit6/gameEnd0; event4 four commands/EventText/gameEnd2/ScriptStackClear; event5 23-command SetBaseUser graph with neutral count>=10, state0 count>=23 high or <=5 low and toggled group0 bit0/1 markers.
- Open only runtime state/flag/count values, branch occurrence, media/localization and authored meaning. Stage0–3 metric remains65.4% (17/26); no denominator/score change is implied by documentation closure.

### map.dat section 3 — Story stage2 fully traced (2026-12-19)

Technical evidence: `docs/MAPDAT_SECTION3_EVENT_TRACE_NOTES.md` §§1–11; shared native semantics: `docs/MAP_EVENT_NOTES.md`.

- Section3 `[0x2E75,0x4438)`, size`0x15C3`, SHA-256 `82a4b59bac23cade9dff269a75a8fed1260c5435b0c3b394d2641c0faac72eaa`, dimensions15×15; mode0/control`0x04`, four prefix entries in one group, table`0x944`, first signed delta+358/initial cursor`0x0AAC`, all256 reads end at event-count`0x129B`, count6, exact parse/no trailing.
- Directory: event0 type0/6; event1 type1/26; event2 type4/24 raw`03 01 02`; event3 type4/23 raw`04 01 00`; event4 type4/4 raw`04 00 00`; event5 type4/23 raw`05 04 00`.
- Progression/startup proven: nonfinal Story updateResult increments Game+0xA7E0 1→2 and selects `map.dat` zero-based section2. Event0/type0 immediately reserves; event1/type1 defers to Script+0x118 and stage2 YAS-completion RunStartScript queues it behind event0.
- All four type4 caller routes paired-architecture confirmed: event2 selector3→SetBattle owner pair `{1,2}` (either orientation) and not-battled predicate; event3 selector4→SetGameEnd state1 `(4,4,1,0)`; event4 selector4→state0 `(4,4,0,0)`; event5 selector5→guarded SetBaseUser `(4,5,newOwner,0)`.
- All six bodies closed: startup event0/1; selector3 event2; selector4 events3/4; selector5 event5. Exact native bytes/hash and handler addresses reside in §§6–11. Event5 has neutral-count>=6 short-circuit, state0 count>=15 and <=3 alternate presentation branches, and group0 bits0/1 exchange.
- **Open:** only live branch/gate values, owner pair, state/flag/count values, branch occurrence, media/localization, and player-facing meanings.

### map.dat section 4 — Story stage3 fully traced (2026-12-19)

Technical evidence: `docs/MAPDAT_SECTION4_EVENT_TRACE_NOTES.md` §§1–14; shared native semantics: `docs/MAP_EVENT_NOTES.md`.

- Section4 `[0x4438,0x63CB)`, size`0x1F93`, SHA-256 `a4754531f04b29496a8f88c774e22f36a3e24cb502f88ec0181f08e1a231e9b0`, dimensions21×21; mode0/control`0x08`, eight prefix entries grouped4/4; table`0x0CD6`, first signed delta+246/initial cursor`0x0DCE`; all256 reads end at event-count`0x18F1`, count8, exact parse/zero trailing.
- Directory: event0 type0/6; event1 type1/37; event2 type4/25 raw`03 01 03`; event3 type4/41 raw`04 02 00`; event4 type4/31 raw`03 01 02`; event5 type4/4 raw`04 00 00`; event6 type4/65 raw`05 04 00`; event7 type4/41 raw`04 01 00`.
- Story transition: paired `updateResult()` stage index2 !=9 increments `Game+0xA7E0` to3, then `GameStart(false) → LoadMapData(true)` selects map.dat section index3. Startup: EventDataInit immediately reserves event0/type0 index0; event1/type1 is stored at Script+0x118; stage-YAS completion `updateStageAnimation()` calls RunStartScript and reserves event1 behind event0.
- All six type4 caller routes paired-architecture proven: event2 selector3→SetBattle owner pair{1,3}/not-battled; event4 selector3→SetBattle pair{1,2}/not-battled; event3 selector4 SetGameEnd state2; event5 selector4 state0; event7 selector4 state1; event6 selector5 guarded SetBaseUser owner change. See technical §6.
- SetGameEnd fourth-argument correction: EventCheck argument4 is `GetSoldier(state)` return; under its zero guard actual tuples are `(4,4,state,0)` and `(4,7,state,0)`, not duplicate state index. Earlier affected map wording is corrected.
- Event0/type0 (6): group2 bit10 condition; clear bit goes to BGM2, set bit configures skip5; sentenceScript ignores payload and synchronously double-increments cursor, skipping encoded wait15 at Story index3; ScriptFuncEnd.
- Event1/type1 (37): group2 bit10 condition/optional skip36; 14 waits=290 Script/EventCtrl passes; selector11/mode2 effectScript runs head-base YAS animations for STATE_DATA[2]/[0] with state18 completion waits; selector34→non-looping SE index22; nine numeric EventText records; inactive bgmFade gate; set/save bit10; ScriptFuncEnd.
- Event2/type4 selector3 (25): SetBattle owner pair{1,3}/actual IDs{0,2}, not-battled; group2 bit11/optional skip24; black tone-in/out; SE indices19/20/8; two flash commands store RGBA(127,127,127,128), each duration4 EventCtrl passes; four numeric EventText tuples; nine waits=194 passes; set/save group2 bit11; ScriptFuncEnd.
- Event4/type4 selector3 (31): SetBattle owner pair{1,2}/actual IDs{0,1}, not-battled; group2 bit12/optional skip30; black tone-in/out; SE indices19/8/8; two flash commands store RGBA(127,127,127,128), each duration4 EventCtrl passes; seven numeric EventText tuples; twelve waits=224 passes; set/save group2 bit12; ScriptFuncEnd.
- Event3/type4 selector4/state2 (41): group0 bit6 test; clear bit→short EventText(1,45,1,12), set group0 bit7 and ScriptFuncEnd; set bit→long branch with group2 bit13/optional skip39, BGM2 request, black tone-in/out, 13 numeric EventText submissions, twelve waits=200 passes, inactive BGM-fade gates, set/save bit13, then gameEnd result0 clears ScriptStack; trailing ScriptFuncEnd unreachable.
- Event5/type4 selector4/state0 (4): wait20; EventText(2,31,0,0); inactive bgmFade gate0; gameEnd result2 writes Game+0xA850=2 and clears ScriptStack/returns1.
- Event7/type4 selector4/state1 (41): short branch tests group0 bit7; clear→EventText(1,44,5,17), set group0 bit6 and ScriptFuncEnd; set→commands6–40 byte-identical to event3/state2's long branch.
- **Event6/type4 selector5 (65): closed in main commit `4dd69818`.** All65 native strings are decoded; concatenated length394 and SHA-256 `80964938d8ec6e02bf972d09d223c5f392174f113975bda7d1b267fdd7906a5f` match the event directory. Neutral-base count>=10 ends early. Otherwise six ordered state/count predicates (state2/1/0 high>=23, then state2/1/0 low<=5) select at most one tone/EventText/tone action; each action exchanges a group0 high/low marker pair. Graph has26 strictly forward branch edges, no cycles, and no wait/SE/BGM/flash/effect commands. Preserve cross-state guard: second high branch checks `isEntryState(2)` for state1; final low branch clears group0 bit16 rather than bit17.
- **Open:** only live runtime owner/state/flag/count values, branch occurrence, actual audio/text output, localization, and authored meanings.

### map.dat section 5 — Story section fully traced (2026-12-19)

Technical evidence: `docs/MAPDAT_SECTION5_EVENT_TRACE_NOTES.md` §§1–14; shared semantics: `docs/MAP_EVENT_NOTES.md`.

- Section5 `[0x63CB,0x8395)`, size`0x1FCA` (8138), section SHA-256 `1894b6a74ca1e656a1dff2c3c8cb4a85a14c53bc87382e95538d60c905c92073`, dimensions21×21; mode1/control`0x05`; five one-entry prefix groups; 256 chained BE16 reads end at count offset`0x19DD`, count8; exact parse to `0x1FCA`, zero trailing.
- Story progression/startup: prior index3 non-final; selector0 updateResult increments Game+0xA7E0 to4 and GameStart(false)→LoadMapData(true) loads section5. Event0/type0 immediately reserves index0; event1/type1 is deferred in Script+0x118 and released by Story stage-YAS completion RunStartScript behind event0.
- All six type4 caller routes paired-architecture proven: events2/4 selector3 SetBattle pair{1,3}/{1,2}, independently matching +19/+20 against armyOwner+1/baseOwner+1 and requiring not-battled; events3/5/6 selector4 SetGameEnd states2/0/1 with actual arguments `(4,4,state,0)` and A7EC/completion/GetSoldier gates; event7 selector5 guarded SetBaseUser owner change `(4,5,newOwner,0)` after coordinate/range/sentinel checks.
- All eight nested event streams are fully decoded and hash-verified: event0/type0 six commands; event1/type1 67 commands; type4 events2/3/4/5/6/7 with21/26/22/4/3/65 commands.
- Event0/type0: checks group2 bit14/optional skip5; requests BGM2; sentenceScript ignores its payload and double-increments cursor under Story index4 (not final9), skipping encoded waitScript15, then ScriptFuncEnd.
- Event1/type1: hash `36130d6e4e360867b8ed355a8ab4093fac07962ebbac0d9f035e51e4daa7534a`; optional skip66 by bit14; two STATE_DATA action3 writes; four map-scrolls; two state18 head-base YAS waits and one generic selector20 marker effect; SE selector14→index10;17 numeric EventText records;24 waitScript sites=390 passes; inactive bgmFade; set/save bit14.
- Event2/type4 selector3 caller pair{1,3}: bit15/skip20; black tone-in/out; SE selector10→8 and selector28→20; two flash RGBA(127,127,127,128), each four EventCtrl passes; three numeric EventText; seven waits=124 passes; set/save bit15; ScriptFuncEnd.
- Event4/type4 selector3 caller pair{1,2}: bit16/skip21; black tone-in/out; SE selector28→20; one flash RGBA(127,127,127,128)/four EventCtrl passes; five numeric EventText; eight waits=124 passes; set/save bit16; ScriptFuncEnd.
- Event3/type4 selector4/state2: bit17/skip24; BGM2; black tone-in/out; eight numeric EventText; eight waits=140 passes; set/save bit17; terminal gameEnd result0 clears ScriptStack; trailing ScriptFuncEnd unreachable.
- Event5/type4 selector4/state0: wait20; EventText(2,31,0,0); inactive bgmFade; gameEnd result2 writes Game+0xA850=2 and clears ScriptStack.
- Event6/type4 selector4/state1: wait30; EventText(1,44,2,17); set group0 bit6; no explicit terminator, command-limit invokes ScriptFuncEnd.
- Event7/type4 selector5: hash `4c028236e3e00e0784d2beb2d1a5f00c8fb72c29fa70dbe01ddf55888141fb94`, 394 native bytes, 26 forward branch edges, no cycles. NeutralBaseCount>=10 exits. High state2/1/0 gates>=20; low state2/1/0 gates<=4. Six mutually exclusive tone-in/EventText/tone-out/paired group0 flag bodies; pairs (0,3)/(1,4)/(2,5). No waitScript, SE/BGM, flash, effect or map-scroll commands.
- **Open:** only live runtime caller/owner/state/count/flag values, actual route occurrence, map scale/head-base positions, audio/visual output, localized EventText text, and authored story meaning.

### map.dat sections 6–9 — mode3 prefix-loop blocker; no direct in-image bypass (2026-12-19)

Technical evidence: `docs/MAPDAT_SECTION6_MODE3_STALL_TRACE_NOTES.md` §§1–7; broader paired native trace: `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.

- Section6 is zero-based index5 / one-based6, `[0x8395,0xA832)`, size0x249D, SHA `331ce123ab9574278836bfb67d41aa215011242beb27db0d96358c8479a08ae1`, control0x07. Sections7/8 also control0x07; section9 control0x0B. All use mode3.
- Native mode3 prefix counter cycles0→1→2→3 on first group and3→4→2→3 thereafter; cursor continues advancing but the bound7/11 is not reached on an in-bounds completed group. Section6 iteration200 entry1 reads exactly at section size0x249D; entry2 requests0x249E, the first strictly out-of-range index. This is static cursor arithmetic, not a deterministic crash/runtime claim.
- Full linked ARMv6/ARMv7 direct-call census: each slice has one `MapData::readPackData` caller, one `Script::LoadMapEvent` caller, and five `ReadBuffPackData` callsites all inside `readPackData`; `MapData::LoadMapData` has one `Scene::Game::LoadMapData` caller. `StoryStageData::load` is separate and does not call the map/event loader. No in-image direct bypass or alternate control-buffer supplier found.
- Therefore no valid in-bounds event directory is established for sections6–9; do not infer event counts, descriptors or nested bodies. The evidence does not establish a deterministic runtime exception/crash after out-of-range `std::string` access.

### map.dat section 10 — Story final-stage, trigger routes and event0–14 body coverage (2026-12-19)

Technical evidence: docs/MAPDAT_SECTION10_EVENT_TRACE_NOTES.md, docs/MAP_EVENT_NOTES.md, original archive/map.dat and paired ARMv6/ARMv7 disassembly.

- Section10 is zero-based index9 / one-based section10, bounds [0x12767,0x1622B), size 0x3AC4, SHA 1cc6d90fae60f3dc63c4c93c8baa8bbd36c3f4c0481e808558a41d77bb155e15; 15 descriptors, exact section consumption.
- Static Story route cursor8→9 selects section10; StorySlot saves/restores9; cursor9 is final and routes to Congraturation. Stock section9 mode3/control0x0B remains a reachability blocker. Event0/type0 immediate; event1/type1 deferred in Script+0x118 and released by Story stage-animation completion.
- Trigger callers: type4 events2–4 SetBattle selector3 pairs {0,1}/{0,2}/{0,3}; events5–8 SetGameEnd selector4 states1/2/3/0; event14 SetBaseUser selector5 only after valid non-empty base and real owner change. Type2 events9–13 DamageCalculate selector4 on ordinary capture, targeting BASE_DATA64/71/45/36/96 with group0 bits3–7 clear.
- Events2/3/4 have independent 16/12/12-command bodies and set group2 bits36/37/38 on the ordinary path.
- Events5/6/7 have 89 commands each; distinct group0 preambles, mostly identical suffix, shared group2/bit39 test/set. Common opcode18 selector13/mode0/wait1 still depends on residual Script+0x75C.
- Event8: four commands; wait20, EventText (2,78,0,0), BGM gate0 no-op, gameEnd selector1 stores Game+0xA850=1 and clears ScriptStack.
- Events9–13 are type2 base-capture setup bodies targeting BASE_DATA64/71/45/36/96; group0 bits3–7 are their appearance gates and matching bits are set by their bodies. Exact base type/link/soldier/mapWrite mutations are in the technical trace.
- Event14: type4 selector5, SetBaseUser owner-change caller, 89-command body fully mapped. Category0 uses neutral/base counts and thresholds; category1 gates through group0 flags; the 15 gotos and eight alternative message blocks are mapped. EventText IDs remain numeric.
- Event0: type0 immediate body, 12 commands, SHA 5804c374..., stream [0x2B66,0x2BAD) to event1. It removes base_type_index from BASE_DATA20/49/90/97/96/71 via opcode9 cleanup; checks group2/bit35, configures skip target11 if already set, otherwise calls BGM track2 and sentenceScript. On Story cursor9, sentenceScript checks isOwnOnlyAlive and may call toEndingProcess; its double cursor increment skips wait15 and reaches ScriptFuncEnd. Event0 does not call effectScript or write Script+0x75C; ScriptInit and consumed Script::skip reset +0x75C to -1.
- Event1 structure and all145 static command semantics/branch graph are closed. Deferred type1 at section0x2BAD/file0x15314; count145; wire `[0x2BCD,0x2EE5)` / file `[0x15334,0x1564C)`; 792 wire/647 native bytes; directory-matching SHA `0212a670...a24eb2ac`; event1 is held in Script+0x118 and released by RunStartScript. Detailed raw/decoded commands, including terminal wire/native bytes, are in the technical trace. Only runtime flags/skip, base data, localization/presentation and live execution remain Open.
- SaveData::Skip group2 persistence: Manager startup loads NSUserDefaults `direct_flag.dat`; payload58 ints/232 bytes; EventFlag group2 writes all16 words, and every Script::LoadMapEvent restores them to Script+0x38 before ScriptStackClear/ScriptInit/EventDataInit. Group0/1 reset each map. Exact paired PCs and layout in technical trace. Device-specific saved values remain unknown.
- Event1 skip request: Game::addEventText sets EventText+0x1B4 from Script::isSkipable; a touch down/up on the skip Control::Button calls EventText::skipEnd, which latches Game+0xBE3. Game::updateDialog consumes the latch and calls Game::skip→Script::skip. Paired xrefs show one caller to Game::skip and one to skipEnd per slice. This allows command142 only if a real skip to140 occurs before command130 sets bit15; actual human input remains Open.
- Archive-wide bit35 scan:66 parsed sections/548 events/12,955 commands; Event1 command143 is the only group2/bit35 mutation found, identical in map.dat/tgs2009_map.dat/trial_map.dat section10. Twelve mode3/control7-or11 sections are blocked and not included.
- Event1 census: 145/145 native markers classified with no unknown marker. All operand/handler families and terminal branch semantics are decoded; counts and exact command-index sets remain in the technical trace. Numeric EventText/audio IDs and live presentation remain Open.
- Event1 waitScript: all54 op28 commands are mapped to state28, with 5→10 (25 records),10→20 (20),15→30 (3),20→40 (6) stored countdowns. Each ScriptFunc call decrements by1; state28 clears at <=0. This is update-call count, not seconds or frames.
- Event1 expression commands1–3: opcode3/selector3, literal RHS1, targets STATE_DATA rows1/2/3; if each old team differs, native BetrayFunc is called, then caller writes STATE_DATA+0x00=1. Keep BetrayFunc row-level effects dependent on runtime state.
- Event1 command10: opcode18 selector11/mode2/STATE_DATA0/wait1. It resolves that state's head base and plays the Script-owned YAS animation, writes Script+0x75C=0 and +0x760=0, then enters +0x110=18 and increments the command cursor. EffectFunc routes mode0 to updateBasePointEffect; Animation::isPlayEnd releases the wait by writing +0x110=-1. Paired ARMv6/ARMv7 PCs and operand bytes are in the technical trace.
- Event1 command132: opcode18 selector23/mode2/wait0. Both ARM slices handle only selector11 in mode2; command132 takes the zero-wait return, runs no effect and writes none of +0x75C/+0x760/+0x110. It leaves the mode0 state written by command10 untouched.
- **Open:** actual NSUserDefaults saved values and real EventText skip-button timing relative to command130; runtime head-base/owner/garrison and conditional AddSoldier result; possible bit35 writers in12 parser-blocked mode3 sections or external preference edits; Event0 BGM/ending, Event14 live trigger gates, localized text/media, stock section9 reachability and live execution.

### Next bounded native action

Decode diagnostic/counterfactual map.dat section7 event0/type0 (6 commands) and event1/type1 (64 commands) against existing paired ARMv6/ARMv7 handler contracts. Preserve every wire record and native marker+payload string after removing the signed length byte, command index and section/file offset; map opcodes, operands, branch/skip targets, EventText tuples, wait/effect behavior and static cursor effects. Keep EventFlag group/bit/resource IDs numeric. This is not stock execution: section7 control07 stalls native mode3 progress at3 and no direct loader bypass exists. Section6 startup body semantics and full section6–9 directory/hash inventories are now saved. No live heap or stock event execution is claimed.

# Verified implementation checkpoint — ConditionCheck categories 1, 3, 4 and 5

- Verified source/test main SHA: `380c7693108c0dc5d89cefeeb86297fca6977560`.
- GitHub Actions [#2120](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48921991492) completed with success on that exact SHA. Native progression, Python and SDL3 platform jobs all succeeded.
- Native logs report 17 ConditionCheck predicate groups, 35 Free Map Script event groups and 51 GameEngineRuntime groups.
- EventFlag opcode 4 remains implemented and tested; its group-2 durable save still requires an external SaveData::Skip persistence host.
- ConditionCheck category 1 reads Script-owned EventFlag groups, preserves native invalid-address zero comparison, and is read-only.
- ConditionCheck category 5 reads optional Game +0xA7EC for bit indexes 0..31; unknown mask/out-of-range indexes remain host fallback.
- ConditionCheck category 4 reads the four STATE_DATA main-head base indices and returns true only for expected bytes 0/1 matching `mainHeadBaseIndex != -1`; expected bytes greater than one are false.
- ConditionCheck category 3 reads raw BASE_DATA owner/type and STATE_DATA head fields from MapRouteRuntime. Subtype 0 compares owner without occupancy gating, subtype 1 compares STATE_DATA main-head base, subtype 2 tests `baseTypeIndex == -1`; unknown signed subtype defaults true. Invalid/missing owner inputs remain host fallback.
- Free Map EventDataInit constructs the same initial BASE_DATA/STATE_DATA projections from the MapState later used to construct the long-lived GameApplication runtime.
- Categories 0 and 2 remain externally hosted. Category 2 requires a concrete inventory owner; it is not implemented by borrowing item counters or guessing quantities.
- No complete SaveData::Skip disk persistence, full getMessageId dictionary, localized dialogue, or playable game is claimed. That historical checkpoint quoted an approximately 70% working estimate; it was not a project-owner-approved freeze and is superseded by the current assessment in `docs/RESEARCH_STATUS.md`.

### Verified implementation checkpoint — ConditionCheck category 2 inventory

- Verified source/test main SHA: `ee5de4149af5d8f1db88275b1c4db9d40ac9d5e4`.
- GitHub Actions [#2146](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48924660371) completed with success on that exact SHA. `native-progression-tests`, `python-tests`, and `sdl3-platform-build` all succeeded.
- `StateDataRuntime::copyItemInventorySnapshot()` projects only the five signed raw item words at +0x28..+0x38 from all four imported `0xAC` STATE_DATA records. It returns unavailable until the complete raw snapshot is restored; empty slots are represented only by the actual -1 words in that snapshot.
- Category2 uses descriptor +8 signed state index (-1 = four-state aggregation, 0..3 = one row), +9 exact unsigned item value, +10 unsigned strict threshold. It counts exact stored 32-bit item values and returns `count > threshold`; no last-digit/class comparison or item-use statistic is used.
- The same optional inventory view is wired into Free Map EventDataInit and runtime Script EventCheck. GameApplication obtains an optional initial `NativeStateDataSnapshot` from `GameEngineHost::scriptInitialStateDataSnapshot()`, applies it to the temporary bootstrap owner and then installs the same raw image into the long-lived MapRouteRuntime. Missing images and invalid state selectors remain host fallback, not zero-count assumptions.
- Native logs report 119 MapRouteRuntime groups, 38 Free Map Script groups, 21 ConditionCheck predicate groups and 52 GameEngineRuntime groups. SDL3 platform build and Application host tests also passed.
- The runtime implements access to an inventory image but does not manufacture one; the actual game/save adapter must supply it through the optional host service. That historical checkpoint quoted an approximately 70% working estimate; it was not a project-owner-approved freeze and is superseded by the current assessment in `docs/RESEARCH_STATUS.md`.

### Working implementation checkpoint — ConditionCheck category 0 and expression owners

- Current main source/test SHA at this documentation update: `34fc1d3aeb6fd50463cd7f53420efe0366f6e26d`.
- Category 0 is no longer an unimplemented branch. `evaluateConditionCheckType0()` is integrated into Free Map EventDataInit and runtime Script EventCheck; it decodes signed fields, all six comparisons, and the optional second lookup selected only by +12==1.
- Engine-owned providers cover GetExpressionVariable type 0/argument 1 (turn count); type 1/arguments 0..4 (neutral/per-state base counts); type 3 (STATE_DATA team index); type 4 (STATE_DATA general index with regulation override precedence).
- A native false is final and cannot be replaced by host true. Missing owner inputs remain host fallback.
- Remaining unowned sources are explicit: type 0/argument 0 (GetAliveStateCount), type 0/argument 2 (Game +0x10/30), type 2 (Game::getSoldierCount), type 5 (current event army), and type 6 (Script +0x78). Do not treat GetSoldier/GetBaseSoldier as GetSoldierCount without confirming the actual native body.
- Category-0 test corrections: commit `dbf88c716fb87f67fbc709a4e1e7981c33a14e32` moved the immediate BE32 value from +14 to +17 and restored a reachable unknown-source host-fallback assertion. Commit `34fc1d3aeb6fd50463cd7f53420efe0366f6e26d` added the missing forward declaration for the GameEngine test fixture.
- Recent CI history: #2166 failed on the wrong BE32 fixture; #2167 passed the Free Map Script test step but failed GameEngine test compilation due fixture declaration order. Workflow #2168 is validating the declaration fix; CI is not green-confirmed yet.
- Detailed owner map and boundaries: `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`. That historical checkpoint quoted an approximately 70% working estimate; it was not a project-owner-approved freeze and is superseded by the current assessment in `docs/RESEARCH_STATUS.md`.

### Verified native evidence checkpoint — ConditionCheck type-2 source resolved

- Source archive: existing Library `Hills and Rivers Remain.zip`, SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- In both ARM slices, `Game::getSoldierCount(int) const` is a one-instruction branch to `Game::GetSoldier(int) const`: ARMv6 0x13E98 → 0x13B24; ARMv7 0x13450 → 0x130DC. `GetBaseSoldier` is a separate per-base method and is not involved.
- ExpressionVariable type-2 caller maps argument 0..4 to `GetSoldier(-1..3)`: ARMv6 0x71B2C..0x71B3C; ARMv7 0x702F4..0x70304.
- `GetSoldier(-1)`: sum BASE_DATA slot 4 (+0x18) for occupied rows 0..99 (skip only base type +0x00 == -1), then return without reading ARMY_DATA.
- `GetSoldier(0..3)`: sum the matching BASE_DATA soldier slot over all occupied rows, irrespective of owner, then scan all 30 ARMY_DATA rows and add +0x08 when +0x00 owner matches the state. Native arithmetic wraps at 32 bits.
- Original archive retrieval, symbols, and both instruction traces are recorded in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md` and `docs/MAP_EVENT_NOTES.md`. This resolves the previous method-identity unknown.

### Verified implementation checkpoint — ConditionCheck type-2 GetSoldierCount

- Verified source/test main SHA: `7f33e0067ff4970559fb08040851c0c21207b399`.
- GitHub Actions [#2189](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48928132090) passed on that exact SHA. All three jobs succeeded: native progression, Python and SDL3 platform build/integration.
- Native logs report `[PASS] 123 MapRouteRuntime test groups` and `[PASS] 56 GameEngineRuntime test groups`.
- Original dual-architecture evidence shows `Game::getSoldierCount(int)` is a one-instruction tail-call to `Game::GetSoldier(int)` on ARMv6 and ARMv7. The type-2 expression caller maps argument 0..4 to states -1..3.
- `MapRouteRuntime::nativeGetSoldierCount()` now matches the complete native aggregate: occupied BASE_DATA slot sum first; for states 0..3, add matching-owner rows from all 30 ARMY_DATA records; for state -1 return before ARMY_DATA. Native 32-bit wrapping is preserved.
- `ScriptExpressionVariableInputs::soldierCountByExpressionArgument[0..4]` supplies the type-2 variables. Both EventCheck and Free Map EventDataInit use the same MapRoute calculation.
- Free Map startup may provide a complete 30-row ARMY_DATA snapshot through `GameEngineHost::scriptInitialArmyDataSnapshot()`. If absent, faction-specific soldier counts remain unavailable/host-fallback; the neutral count remains computable without armies.
- Strict tests include neutral early return, all faction states, owner matching, base slot summation irrespective of owner, signed values, 32-bit wrap, incomplete army rows and Free Map initial/runtime paths.
- Original binary checksums, symbol addresses, call trace, and source contract are recorded in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`.

### Verified native evidence checkpoint — GetAliveStateCount and ruin-state lifecycle

- Source archive/executable checksums are recorded in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`.
- ARMv6 `Game::getAliveStateCount() const`: 0x1029C. ARMv7: 0xF8C8. Both loop states 0..3 and count only entries where the corresponding bit in Game +0xA7EC is set and Game +0xA810+i bool is false.
- Category-0 GetExpressionVariable type0/argument0 directly calls this function (ARMv6 0x71ACC..0x71AD4; ARMv7 0x70294..0x7029C).
- `SetGameEnd()` ARMv6 0x167B8 / ARMv7 0x15CA4 sets a selected ruin flag true after `GetSoldier(i)==0`. It never clears that flag.
- `GameStart(false)` ARMv6 0x39064 / ARMv7 0x37F10 clears exactly [Game +0xA810, Game +0xA814). `GameStart(true)` skips the fill.
- `suspendSave(bool)` serializes the four bools; `suspendLoad()` calls `GameStart(true)` then restores the four values. Resume state is distinct from a fresh start.
- Existing engine already owns the A7EC mask in `GameEngineState::enteredStateMaskA7EC`. Ruin flags are still not represented; don't synthesize all-false/all-alive values just from a MapState.

### Next bounded implementation task — own ruin flags and wire type0/argument0

1. Add an optional complete four-bool ruin-state image in `GameEngineState`, e.g. `optional<array<bool,4>> ruinStateFlagsA810`. Existing GameEngineGlobalsSnapshot copies GameEngineState, so preserve it through suspend/global copy/restore without a separate opaque field.
2. Add a `GameEngineHost` provider for the current/initial four ruin-state flags. The default must return nullopt. The same source can seed Free Map EventDataInit before application construction and refresh GameEngineRuntime during host update. Document the contract: new GameStart(false) supplies four false values; resume supplies values restored from suspendLoad; missing snapshot remains unknown.
3. Add a pure helper `evaluateGetAliveStateCount(mask, ruinFlags)`: require both mask and all four ruin flags; count i=0..3 where mask bit i is set and ruinFlags[i]==false. Do not inspect BASE_DATA or ARMY_DATA. Bits above 3 are outside this method's loop.
4. Add `aliveStateCount` optional to ScriptExpressionVariableInputs and change category0/type0/argument0 to return it. Keep argument2 (Game +0x10/30) and type5 current event-army getters separate.
5. Wire helper output into EventCheck and Free Map EventDataInit expression variable builders. A missing ruin snapshot or mask must continue through the existing injected predicate host; native false is final and cannot be overridden.
6. Provide a narrow engine setter/update path for ruin flags only if an owning adapter invokes it from the confirmed SetGameEnd/GameStart/suspend path. Do not implement SetGameEnd side effects or mark states ruined solely from the current base/army projections without the full native gates.
7. Test zero mask, every individual selected state, combinations, ruined/live mixes, mask missing, flags missing, snapshot round-trip, host fallback, and new-game vs resume seed semantics.
8. Commit first implementation slice, verify exact-SHA CI, update this handoff, and continue automatically.

Remaining expression owners after this task: type0 argument2 (Game +0x10 / 30), type5 current event-army getters, and type6 Script +0x78. Keep the SaveData::Skip disk adapter and independent Event::Data/getMessageId dictionary separate.

### Parked reverse-engineering findings — not the active workstream

- The `TeamConfig::createGenerals()` candidate list and the subsequent Piece → `FreeModeData +0x10` → `STATE_DATA +0x14` → conditional `SetRegulation` overwrite are documented in `FREE_MODE_GENERAL_SELECTION_NOTES.md`. This is a closed research checkpoint, separate from the active portable Script bridge.
- Network selector 5 is statically shown in both ARM slices to reach `Game::addEventText` / EventText through GameScene → EventCtrl → ScriptFunc when an opcode 0/1 message is dispatched. Both Event::Map dictionaries lack mode-5 keys and request `(5,mapId)` directly. This proves a missing-key lookup hazard, not a live runtime exception or that every online map dispatches a message. See `EVENT_NAME_ID_MAPPING_NOTES.md` section 7 and `EVENT_TEXT_DATA_LIFECYCLE_NOTES.md` section 11.
- The previous handoff called Network/EventText reachability an open research gate. That statement is withdrawn: static reachability is now confirmed. Live map-specific triggering and runtime capture remain unverified and are parked.
- The `initFixGenerals()` static-pointer guard and duplicate Piece-slot/UI mutation questions remain Open in their technical note; they are not active unless they block an implementation requirement.

### Latest closed reverse-engineering item — Game +0xA808

The former unknown is resolved and documented in `docs/BATTLE_RESOLUTION_NOTES.md`, section 18:

- `Game +0xA808` is a two-int result accumulator. Element 0 tracks opposing-loss credit capped by the active state's proportional casualty share; element 1 tracks active-state battle losses.
- Both counters saturate at 99,999; `GameStart(false)` resets them. The Sally path subtracts surviving temporary ARMY_DATA soldiers from the post-round active-state loss calculation.
- `calcSoldierPoint()` computes `min(1 + trunc0(40*A/max(10*B,10)), 10)`. `toResultScene()` combines this with the time score; `sendTurnEnd()` serializes both counters.
- The derived Result tier is `3 - trunc0(wrap32(wrap32(timePoint + soldierPoint) - 1) / 5)`. `toResultScene()` stores it at Game `+0xA854[Game +0xA7E0]` only when `Game +0xA7E4 == 0`, then passes both component scores and the tier to the embedded `Result::show()`. See `docs/BATTLE_RESOLUTION_NOTES.md`, section 18. The ten-word history is constructor-zeroed, suspend-persisted at prefix words 37–46, and now owned/restored by the portable engine; a Story-mode-only helper records the current 0–9 stage tier without simulating Result UI.
- Result time display components are `minute = trunc0(rawA7FC/1800) %60` and `second = trunc0(rawA7FC/30) %60`, with signed C++-style truncation toward zero; locale zero formats `%d`, other locales `%02d`. The localized `kMinutesSeconds` template replaces `[min]` and `[sec]`. Engine-owned numeric projection is now exposed separately from UI localization. CFString addresses and the paired Result::show/getTimeText callsites are in section 18.
- Exact paired-slice addresses are recorded in the technical note. This closes the field semantics, not portable Game-level accumulation or full combat-loop integration.

### Verified source/test checkpoint

- Current main source/test baseline before the documentation commits: `edc87f6531b031bf906022fbb5edbcf1dc8eb424`.
- CI [#1776](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48804635827) succeeded on that exact SHA: **404 native test groups**, Python **52/52**, SDL3 CTest **3/3**.
- This is a green portable-runtime baseline, not a claim that the desktop game is playable.

### Latest closed input and camera research — gauge, pinch, camera tables, and map selector

`docs/GAME_TOUCH_GAUGE_STATE_NOTES.md` sections 1–9 close the paired gauge routing/repeat mechanics. `docs/GAME_MAP_ZOOM_PINCH_NOTES.md` sections 1–8 record pinch/zoom, camera coordinate formulas, the six static backing arrays, all 40 `Scene::StageMatrix` pairs and the `Game +0xA7E0/+0xA7E4/+0xA7E8` domain distinction. `+0xA7E0` is a map/stage index; `+0xA7E4` chooses the game/resource mode; `+0xA7E8` selects an active state. Story uses a zero-based 0–9 cursor; Free Map and Network use checked map IDs 0–39 from FreeModeData. Tutorial/Epilogue reset the map index to zero and use fixed resource entries. StorySlot `+0x04 = current + 1` is confirmed as the next-stage cursor: Result saves before the live Game cursor increments; load restores it directly.

### Latest closed persistence finding — StorySlot next-stage cursor

`docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 9, closes the apparent `+1` asymmetry. `Result::show()` saves `Game +0xA7E0 + 1` while the live cursor still identifies the completed Story stage. `Game::updateResult()` increments the live cursor only after the Result fade finishes; `loadSaveData()` correctly restores the already-incremented next-stage cursor directly. Stage 9 is not saved. The two direct `createSaveData()` callers are documented in both slices. Do not subtract one on load.

### Latest closed suspend finding — outer Game map cursor

`Game::suspendSave()` stores literal 1, literal 0, then the current `Game +0xA7E0` directly as vector element 2 / NSData byte offset `+0x08`. `suspendLoad()` restores that exact word before `GameStart(true)`. Paired ARMv6/ARMv7 addresses and vector order are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`. Do not conflate this with StorySlot, which deliberately stores the next-stage cursor (`current + 1`).

### Latest closed suspend finding — outer Game scalar words 0–10

`GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md` now maps vector elements 0–10. Elements0/1 are literals1/0; element2 is direct `Game +0xA7E0`; element3 `A844` process; element4 `A7EC` entered-state mask; element5 `A7F0` Free Map difficulty; element6 raw `A7F4`; element7 `A7E8` active state; element8 `A7F8` turn counter; element9 raw `A7FC`; element10 `A850` entered-state turn gate. `A844` restores before GameStart(true); elements4–10 after. `A7E4` is passed separately via `startResumeGame(int)`. Do not redo this prefix.

### Latest closed suspend finding — outer ARMY_DATA block, elements 3707–4126

`GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 7, closes the 30-row ARMY_DATA block in ARMv6/ARMv7. Each row contributes all fourteen words `+0x00..+0x34`, stride `0x38`; payload elements are 3707–4126 (420 words, `0x690` bytes). `suspendLoad()` restores all fourteen words to the same 30 rows at `Game +0x9D50`. One save-side exception: when Sally byte `+0xA698` is active, only the temporary saved copy of the `+0xABB8` selected row has `+0x00/+0x04` replaced with -1; the live row is not mutated. Do not repeat elements 0–4126.

### Latest closed suspend finding — camera/auxiliary elements 4127–4131

`GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 8, maps all five Game-owned camera/auxiliary fields. The Script component is now closed as a fixed 72-word vector at outer elements 4132–4203 (byte `0x4090..0x41AC`); its exact 72-field map and paired setter are in `SCRIPT_SUSPEND_RESTORE_NOTES.md` and outer pointer proof is in section 9 of the Game suspend note. `reserve(100)` is not the serialized length. Do not repeat outer elements 0–4203 or the Script's 72-word field map.

### Latest closed outer suspend tail — mutually exclusive Result vs EventText/OverrideMap

`GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10, closes the variable tail after Script. Process 18 stores/restores only four Result words at outer elements 4204–4207 and skips EventText/OverrideMap. All non-18 branches store EventText (`W=4N`, component length `W+1`) followed by two count-prefixed OverrideMap coordinate streams (`2+W1+W2` words). `EventData` is 16 bytes/four raw words; `OverrideMapChip` is 8 bytes/two ints in this path. Restore replays map edits and uses `mapFill` for selector 29 and the multi-argument rewrite for selector 23. The exact branch and address map is recorded in section 10. Do not revisit the Script 72-word component or this tail layout.

### Latest closed EventText record lifecycle — four fields and two producers

`docs/EVENT_TEXT_DATA_LIFECYCLE_NOTES.md` closes the 16-byte `EventData` lifecycle in both ARM slices. Field 0 selects left/right/message rendering; field 1 is the message lookup key plus secondary selector for special name overrides; field 2 is the `getNameId`/texture-cache key; field 3 feeds the face-coordinate sub-rectangle helper for low name IDs. The exact call order is `getName(field2,field1)`. Opcode 0 and opcode 1 are the only direct `Game::addEventText` producers. Seek-bar selection, text update, skip, and end are distinguished so that only `end()` clears the vector logically. Suspend still round-trips the four raw words unchanged.

### Latest closed EventText face-coordinate research — both ARM slices and corrected native command census

EVENT_TEXT_DATA_LIFECYCLE_NOTES.md, section 8, records the matching ARMv6/ARMv7 low-ID offsets [0,5,10,15,24,29,34], the signed delta/modulo-2 formula and binary32 rectangle dimensions. Both high-ID branches use delta=nameId-7 and the same two-column grid. The corrected DAT census uses native resulting strings (marker + payload; length byte excluded): opcode1 strings are 13 bytes, their real +3 values are 0/1, and opcode1 field3 is cmd[6+generalId]+generalOffset[generalId]. Six TGS section-13 commands index beyond the command string because the loaded general IDs are 10/9/8. The prior alleged V6 __cfstring discrepancy was an address-arithmetic error; V6 table base is 0x10073C and matches V7.

### Latest closed EventData name-ID dictionary — all registered vectors

`docs/EVENT_NAME_ID_MAPPING_NOTES.md` now records the complete `Event::Map::getNameId()` lookup: mode/map key selection, native masks `0xBF` / `0x14007DE1`, all ten Story vectors, Tutorial/Epilogue, shared Free Map fallback and all 19 dedicated Free Map keys/vectors. ARMv6 and ARMv7 agree. Negative `field2` returns -1; nonnegative vector indexing has no native length check. The raw EventData field lifecycle, face-coordinate formula and map-specific EventText overrides are already documented elsewhere.

### Latest closed EventData DAT join — actual records and name IDs

`docs/EVENT_NAME_ID_CORPUS_AUDIT.md` closes the data join wherever runtime inputs are proven. All 839 opcode-0 records in the active Story/Tutorial/Free Map resource domains are joined to actual name-ID vectors and post-lookup overrides; one negative field2 returns -1 and no nonnegative index is out of range. Of 597 Free Map opcode-1 records, 24 in actual Free Map ID32 are fully resolved by section-seeded general IDs 6/4. The other 573 carry exact formulas but depend on the user's `FreeModeData +0x10` selected general IDs. Eight TGS opcode-1 records are archive-only and retain the six documented out-of-string accesses. Important correction: Network selector5 is not Free Map mode1; no mode5 name-ID vector is registered.

## Verified implementation history and foundations

The material below is retained as implementation/evidence history. Embedded historical “Next” labels are not active instructions unless explicitly promoted in the active workstream above. Never repeat a completed research or implementation checkpoint without new contradictory evidence.


The material below is retained as implementation/evidence history. Embedded historical “Next” labels are not active instructions unless explicitly promoted above. Never repeat a completed research or implementation checkpoint without new contradictory evidence.
### Top-level GameApplication owner — implemented and CI-verified on the preceding code checkpoint



Added platform/sdl3/game_application.hpp/.cpp. GameApplication owns GameEngineRuntime, a shared GameEngineScene, ManagerRuntime, GameApplicationHost and SDL3 Application. The caller injects GameEngineHost, ManagerRuntimeHost and GamePlatformServices, and supplies the game scene ID, initial MapState and army slot count. The bootstrap registers/selects the initial scene and exposes start/iterate/run/shutdown, runtime/manager accessors and frame diagnostics. Five headless bootstrap groups cover ownership, Manager→GameScene execution, missing-scene reporting, Free Map factory loading and resource/map-ID errors. CI #1497 verifies the SDL3 library and all three CTest cases. Rendering and production host implementations remain unbuilt.

### Free Map session initialization — traced through the existing constructors

The loaded MapState is already passed by value through GameApplication → GameEngineRuntime → MapRouteRuntime. MapRouteRuntime constructs StateDataRuntime, BaseRuntimeState and StateBaseTypeCounters directly from that owned map, then performs the initial SortedBaseData refresh. StateDataRuntime always seeds the four STATE_DATA +0x04 head-base values; it seeds +0x00 only when rawControlFlagsByte11 & 0x04 is set, using unsigned prefix bytes 7..10. +0x10 and +0x3C[8] remain unknown. BaseRuntimeState seeds only decoded type/owner and the neutral soldier slot; other runtime fields remain optional/unknown. No duplicate initializer is needed.

The GameApplication factory CTest now inspects these fields through the owned application runtime. It checks all four +0x04 values, the conditional team-index path, untouched Field HQ fields, owner/type counters and the initial sorted-base cache. A second synthetic DAT clears SetRegulation bit 0x04 and verifies all four team indices remain unknown. Commit `a2b2e1c2654513d032b955d5363c3514edae3748` contains this test expansion; CI #1500 passed on its exact SHA with 293 native groups, 52 Python tests and SDL3 CTest 3/3.

**Next production boundary:** identify the first native process whose body and required host operations are fully implemented. Only then add its real handler and the concrete services it actually needs. A game_app executable remains gated on a truthful GameEngineHost, ManagerRuntimeHost, GamePlatformServices and renderer; empty-success stubs are prohibited.

### Implementation rules

1. Keep GameEngineRuntime and ManagerRuntime platform-neutral; SDL3 belongs in adapters.
2. One native-derived engine frame per SDL application iteration; no invented fixed tick.
3. Missing process handlers/scenes stay explicit; no fake successful no-ops.
4. Scene creation, input mapping and renderer behavior remain injected until implemented.
5. Every increment gets strict tests, CI, an updated handoff and a verified main SHA.

### Historical technical record

The material below is retained as prior evidence and historical checkpoints. Any old “Next” task in that record is not an active work instruction unless promoted above.

## Completed YAS draw findings

- Animation::draw V7 0x7932C / V6 0x7AB80 selects each frame's ordered u32 reference, multiplies by 32, and indexes the texture-record table at Animation +0x58.
- The record's first u32 selects a Texture from the shared map at Animation +0x68 when no direct Texture is set at +0x64. Record +31 feeds a 4×RGBA `glColorPointer` array.
- Signed source s16 fields +16/+18/+20/+22 become normalized UV boundaries using Texture +0x2C/+0x30. Negative width/height control U/V flips through Texture +0x44/+0x45 UV-array swaps.
- Signed destination s16 fields +4/+6/+12/+14 produce CGRects. Crucial branch correction: if Animation +0xA8 vector is empty, x/y add scalar +0x18/+0x1C; if the vector is nonempty, each Vector2 replaces those scalar offsets (do not add both).
- Callback +0xB8 is a positive CGRect predicate: true draws; false skips. Empty callback draws directly.
- Texture::draw(CGRect) forwards to float draw; four vertices are ordered (x,y),(x,y+h),(x+w,y+h),(x+w,y). Stage/start YAS draws are outside the map matrix; GamePlay YAS draws are inside it.
- Animation/Texture draw do not set GL_BLEND; global Manager blend setup exists but each caller's state must be respected. The note records exact paired V7/V6 addresses and corrections.

## Next bounded task — trace Animation producers and field access

**Completed +0xA0 constructor and direct-writer audit:** `yas::Animation` C2 initializes +0xA0=0 (V7 0x78D8C / V6 0x7A5E4), +0xA8/+0xAC/+0xB0 to an empty Vector2 vector, and +0xB8 to empty callback storage. The complete direct byte-store inventory contains exactly three stores per slice: default constructor, copy constructor (V7 0x81868 / V6 0x83128), and copy assignment (V7 0xDD814 / V6 0xDF5B8). Copy routines propagate source +0xA0; no independent direct setter/gameplay writer is present in the direct inventory. Animation::draw reads the byte at V7 0x79498 / V6 0x7ACF0 for the nonnegative-source-width fallback to Texture +0x44. Preserve +0xA0 in the layout and copy operations; do not invent a runtime setter.

**First +0xA8 producer checkpoint:** Game::UseItem feeds a Game-owned ItemEffect staging vector at ItemEffect +0x48. ItemEffect::play(itemID) selects child Animation by itemID%10 and copies that vector into Animation +0xA8 via setPositions (V7 0x9B6EC / V6 0x9D11C). Game::UseItem has two multi-position routes (`setPositions` then `play`: V7 0x21E90→0x21E9C and 0x221F0→0x22200; V6 0x22C80→0x22C90 and 0x22FE8→0x22FF4) and one single-position route (`setPosition` then `play`: V7 0x22590→0x2259C; V6 0x23384→0x23390). The child map key is itemID%10; no visual label is inferred.

**Completed A8 subtask — UseItem category1–4 list membership:** categories1–3 scan all BASE_DATA[0..99] and append occupied records (type +0x00 != -1) owned by stateIndex (+0x04); category4 appends records whose owner is neither stateIndex nor -1 and whose owner is not allied according to IsUnion. All four use the raw +0x84/+0x88 Vector2 pair, preserve ascending BASE_DATA index order and do not sort/deduplicate. IsUnion returns true when two valid, unequal states have the same STATE_DATA teamIndex at +0x00. Exact ARMv7/ARMv6 scan/append addresses are in docs/YAS_FORMAT_NOTES.md.

**Completed A8 subtask — Shield category5:** Game::UseItem updates selected BASE_DATA +0x30 by `min(old + 900 + 300*trunc0(itemID/10),1800)`, then uses generic ItemEffect +0x48 → Animation map key5. `getShieldPositions` scans all 100 BASE_DATA records and includes only rows whose signed +0x30 >0; it copies raw +0x84/+0x88 in ascending index order, without owner/type/union filtering. When the initial map-key-14 effect completes, `updateItemEffect` recomputes the list, copies it to ItemEffect +0x60 and child Animation map key11 +0xA8, then `playShield` runs map-key11/mode2. `updateGamePlay` calls `updateShield`; `TurnEndFunc` refreshes the map-key11 position vector, and a suspendLoad restore branch reconstructs it from restored BASE_DATA counters if nonempty. Exact V7/V6 addresses and limits are in docs/YAS_FORMAT_NOTES.md.

**Completed scalar CGPoint producer — Game::updateItemCursor:** Game +0x444C is a standalone yas::Animation constructed in Game::GameC2 (V7 0x32744 / V6 0x33814). updateItemCursor reads Game +0xA624 as a signed BASE_DATA index, takes raw point (+0x84,+0x88), calls Animation::setPosition (V7 0x1FA68 / V6 0x20790), then Animation::update. updateGamePlay calls it at V7 0x30D5C / V6 0x31D8C; DrawGamePlay draws the same object at V7 0x3DE78 / V6 0x3F164 after drawSelectableBase/drawFlag and before drawShield, inside the map matrix. Full details are in docs/YAS_FORMAT_NOTES.md.

**Next bounded step — TutorialStatus::updateWait CGPoint producer:** trace its three wait counters and threshold, child Animation map at TutorialStatus +0x90, Texture member at +0x48, resource key/open/load path, exact setPosition x/y formula and play/update/draw order. Starting references: updateWait V7 0xE624C / V6 0xE8094; setPosition V7 0xE6360 / V6 0xE81A4. Derive which slot maps to which Animation key and how its position formula is formed. Keep this independent of Script::effectScript and preserve the update-pass unit.

## Source evidence available locally

- ARMv7 disassembly: `/mnt/data/hrr_armv7.dis`
- ARMv6 disassembly: `/mnt/data/hrr_armv6.dis`
- Original executable: `/mnt/data/hrr_extract/Hills and Rivers Remain/Payload/#U56fd#U7834#U308c#U3066#U5c71#U6cb3.app/#U56fd#U7834#U308c#U3066#U5c71#U6cb3`
- Introduction plist: `/mnt/data/story_intro_audit/Introduction.strings`
- Main technical note: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`

## Relevant existing flow

The non-final Story transition is already documented: Result completion → GameStart(false) → synchronous map/event load → type-0 immediate reservation and type-1 pending +0x118 → GameSceneInit/process0/IntroductionText → process2 → process4 → process3 stage YAS → process1/RunStartScript release. The immediate type-0 wait blocks IntroductionText updates until Script drains. Do not repeat this flow unless a new contradiction appears.

## Open blocker kept separate

The sequential Story loader still stalls for map.dat sections 6–9 (mode3/control7 or11). Preserve the bounds-checked validation error; do not silently patch the parser. This does not block the current IntroductionText resource/render analysis.

## Checkpoint discipline

At the first new independently confirmed fact: update the relevant technical note, this handoff, and `docs/RESEARCH_STATUS.md`; commit; verify exact SHA and `main`; immediately continue to the next fact. Clearly separate Confirmed / Inferred / Open. Research percentage measures documented research only, not playability.


## Latest checkpoint — IntroductionText line extraction

- Technical note commit: 9d6a93b4596296f55ef0996396def376eae8deec (docs/STORY_INTRO_EVENT_ORDER_NOTES.md).
- Status commit: 0f05cecb8fea8f702c4bfff2c552824d4c2783af (docs/RESEARCH_STATUS.md).
- Confirmed in both ARM slices: localized NSString is walked using lineRangeForRange: with a zero-length range at the current cursor; each returned range is extracted with substringWithRange:, copied/autoreleased, and appended to a temporary vector<NSString*>. Cursor advances by range location + range length and is compared with source string length. Exact PCs are in the Story note.
- Per-line createTextPtr calls: ARMv7 0x7D768 / ARMv6 0x7EFF0. Wrapper entries: ARMv7 0x7DBBC / ARMv6 0x7F44C. Next resolve actual createText parameters and texture storage/lifetime before drawing/update analysis.


## Latest confirmed fact — old IntroductionText textures are released before replacement

Technical note: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`; fact commit `a5e778f9dab0d04073b99a5ac882210cf6d2861d`.

In both ARM slices, after Foundation line extraction and before the first `createTextPtr`, `IntroductionText::loadText` destroys the existing `boost::shared_ptr<ipl::Texture>` elements in the member vector at +0x04, resets its end pointer to the begin pointer, then resizes to the new line count.

- ARMv7: `_Destroy` 0x7D67C–0x7D690; end=begin 0x7D6B8–0x7D6C0; resize 0x7D6C4–0x7D6F0; first `createTextPtr` call 0x7D768.
- ARMv6: `_Destroy` 0x7EF04–0x7EF18; end=begin 0x7EF40–0x7EF48; resize 0x7EF4C–0x7EF78; first `createTextPtr` call 0x7EFF0.

This proves each previous shared_ptr element releases its ownership before the new per-line set is created. Actual Texture deletion at that point still depends on whether another shared owner exists. Vector capacity reuse is not yet established.

**Next:** trace `ipl::createTextPtr` into `ipl::Texture::createText`; establish the semantics of the `16`, `4`, and `Rgb` arguments from the callee/font helper in both slices. Then continue the cleanup/allocation and update/draw analysis.

## Latest checkpoint — IntroductionText system font and per-line Texture construction

Technical note commit: `4317c0ae510ada48ec4ccee6cbadba035bc689fd`; status commit: `8d691a7d38790e94f64ac7f9bd9a1536fa6e4a40`.

Correction: the line-extraction call table previously listed `substringWithRange:` as a second `lineRangeForRange:` address. Correct: lineRange ARMv7 0x7D5F8 / ARMv6 0x7EE80; substring ARMv7 0x7D624 / ARMv6 0x7EEAC. There is one lineRange call site reused by the loop.

`loadText` calls `createTextPtr(line,16,1,rgb)`. The 16 becomes UIFont.systemFontOfSize(16). Existing shared texture slots are destroyed/released before the vector is resized and repopulated. Mode 1's meaning is not yet established. Exact per-call addresses and evidence are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.


## Latest checkpoint — IntroductionText RGBA rasterization

- Technical note commit: `bbba853dd623b765a02da255bc47124b557177c2` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).
- Research status commit: `68276fc6ef135fb826a96be2ed25d8eea4587406` (`docs/RESEARCH_STATUS.md`).
- Confirmed in both slices: `createTextTexture` uses independent width/height buckets 32/64/128/256/512/1024, zero-fills width×height×4 bytes, creates an 8-bit DeviceRGB bitmap context with row stride width×4, then uploads GL_RGBA/GL_UNSIGNED_BYTE using glTexImage2D. Logical dimensions are returned separately from allocated bucket dimensions. Exact ARMv7/ARMv6 PCs are in the technical note.
- Open: mode1/2 positioning, text drawing/wrapping selectors, RGB/alpha, GL min/mag filters and wrap state, then IntroductionText update/draw cadence.

## Latest checkpoint — IntroductionText linear filtering and composition

- Technical note commit: a2bd107e939a1567de7c5815870ee5add1eafec6 (docs/STORY_INTRO_EVENT_ORDER_NOTES.md).
- Research status commit: a38582eafa5d6a865afdb935facf85eba1508e6d (docs/RESEARCH_STATUS.md).
- Confirmed: IntroductionText::drawText binds each line Texture, calls filter(GL_LINEAR=0x2601), then draws it. Texture::filter writes that value to GL_TEXTURE_MAG_FILTER and GL_TEXTURE_MIN_FILTER (ARMv7 0x58984/0x58994; ARMv6 0x59EF8/0x59F08).
- `drawText` iterates the texture vector and uses Texture logical dimensions (+0x2C/+0x30); ARMv7 placement is x=240-width/2, y=scrollOffset+20×lineIndex.
- `drawGradationBoard` independently binds/filters/draws a 320×480 texture; `IntroductionText::draw` calls it after the text.
- The previous task block's filter/wrap questions are partially closed: min/mag=GL_LINEAR at draw time; no wrap S/T writes occur in the reviewed creation/filter/draw methods. Do not infer more than that.

## Latest confirmed fact — IntroductionText horizontal layout modes

Technical note commit: `7dbc2bb2011a3483a84dd129ea5e6d00a63bc96d` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).

- Actual Story caller passes mode 1: ARMv7 `r3=1` in 0x7D750–0x7D768; ARMv6 0x7EFD8–0x7EFF0. The intermediate literal 4 is reduced by 3; do not mistake it for the mode.
- `createTextTexture` mode1 centers using `abs(allocatedWidth-measuredTextWidth)/2`; mode2 right-aligns using `allocatedWidth-measuredTextWidth`; all other values use zero offset.
- ARMv7 mode reads/branch: 0xBD80–0xBD8C; mode1 half-difference 0xBDC4–0xBDDC; mode2 compare/calc 0xBDE8 and 0xBE30–0xBE38; common store 0xBE40; x point prepared 0xBE5C–0xBE88.
- ARMv6: mode compare 0xC6AC–0xC6B8; centered half-difference 0xC6E8–0xC708; mode2 compare/calculation 0xC714 and 0xC754–0xC764; common store 0xC76C; x point prepared 0xC788–0xC7B8.
- `drawAtPoint:withFont:` selector refs: ARMv7 0x001005A8; ARMv6 0x001025A8. Detailed dataflow and caveats are in the technical note.

**Next:** trace the RGB argument source and conversion to RGBA bitmap bytes, including alpha and channel ordering, then continue IntroductionText update/skip/scroll state. Preserve numeric values if source labels remain unproven.

## Latest confirmed fact — IntroductionText RGB normalization and opaque fill

Technical note commit: `30a9e0f393b21ab339b4c1e031b3dd66cc93f82f` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).

- `ipl::Rgb` fields +0/+4/+8 are loaded as signed 32-bit components and used as red/green/blue. Each is converted to float and divided by 255.0.
- ARMv7: fields +0/+4 load 0xBC90–0xBC98; +8 load 0xBC84; 255.0 literal 0xC024; conversions/divisions around 0xBC8C–0xBCC4; color factory selector send 0xBCD0; `set` send 0xBCE4.
- ARMv6: fields load 0xC5B0/+0 and +4, +8 at 0xC5B4; 255.0 literal 0xC950; alpha literal 1.0 at 0xC5C8 with stack store 0xC5D8; color factory at 0xC5FC; `set` at 0xC610. VFP opcodes display as raw `.long` in this disassembly, but register/stack setup and constant match the ARMv7 path.
- Alpha is exactly 1.0 (`0x3F800000`) in `[sp,#4]`. ObjC selector references: ARMv7 0x001005B4 = `colorWithRed:green:blue:alpha:`, 0x001005B0 = `set`; ARMv6 refs 0x001025B4 / 0x001025B0.
- The returned color object receives `set` while the bitmap graphics context is current, before NSString text drawing. The actual `Rgb` initializer/source/values and factory receiver class remain Open; do not assume particular RGB values or name the class from the selector alone.

**Next:** continue IntroductionText `update/isEnd/touch skip` and texture/object lifetime using ARMv6 and ARMv7 disassembly. Keep update-pass counts separate from wall-clock time.

## Latest confirmed fact — IntroductionText scroll completion and skip persistence

Technical note commit: `da3b9eb64683578863750577f92b932a62156d87` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).

- `isEnd()` returns only byte `+0x7A`: ARMv7 0x7CAD4; ARMv6 0x7E338.
- `update()` computes strict natural-scroll bound `-21 × (lineCount + 1)` and sets latch +0x79 when current +0x5C offset falls below it: ARMv7 0x7CE68–0x7CE98; ARMv6 0x7E6D8–0x7E708.
- The next `update()` sees +0x79, sets +0x7A=1, calls `saveSkipData()`, then enables Manager multi-tap: ARMv7 0x7CE1C–0x7CE44; ARMv6 0x7E68C–0x7E6B4. Crossing and final completion are distinct update calls.
- `saveSkipData()` uses stage/index +0x58 in the 40-entry `SaveData::Skip` bool array; an already-true entry returns, otherwise it sets true and calls save. ARMv7 0x7CAF8; ARMv6 0x7E35C.
- `doubleTapEnd()` ends only if `SaveData::Skip[+0x58]` was already true; it sets +0x7A and enables multi-tap without another save. ARMv7 0x7CB40–0x7CB74; ARMv6 0x7E3A4–0x7E3D8.

**Next:** trace `touchBegin`, `touchMove`, `touchEnd`, `touchCancel` and the update animation state for scroll offset +0x5C. Resolve the meaning of the velocity/target fields and mode flags from writers/consumers; leave fields numeric if no stable source name is proven. Then inspect constructor/destructor resource cleanup.

## Latest confirmed fact — IntroductionText touchEnd and double-tap gate

Technical note commit: `5bd726bb76310e9cfaab5b33e02f482de911bca1` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).

- `touchBegin`: +0x60=0 and byte +0x6C=1 (ARMv7 0x7CAA4/0x7CAA8; ARMv6 0x7E308/0x7E30C).
- `touchCancel`: +0x70=5; byte +0x6D=0, +0x6C=0; +0x74=-1 (ARMv7 0x7CAB4–0x7CAD0; ARMv6 0x7E318–0x7E334).
- `touchEnd` entry ARMv7 0x7CD0C / ARMv6 0x7E578. It clears +0x6C. Strict `abs(+0x64)>1.0` classifies drag: set +0x6D=1, copy +0x64 to +0x60, clear +0x64. Otherwise (including exactly 1) set +0x70=5 and +0x6D=0.
- If +0x74<0, touchEnd resets it to 0; if +0x74==0, it returns. If positive, calls getDoubleTapDuration and only accepts a double tap when elapsed update count is strictly less than the duration. Then +0x74=-1 and it tail-calls doubleTapEnd. Existing SaveData::Skip[+0x58] gate inside doubleTapEnd remains required.
- Paired ARM addresses and all conditions are in the technical note; do not convert the counter to seconds.

**Next bounded task:** do a narrow whole-binary reference/call-path audit for GL texture parameters on IntroductionText per-line texture IDs after `Texture::createText`. We know createTextTexture does not set wrap S/T and `Texture::filter` changes only MIN/MAG. Check all remaining `glTexParameteri` sites and all callers of Texture::filter/draw on those same texture objects; establish whether any later code changes wrap S/T. Then close remaining UIKit baseline/dimension edge questions where the binary permits.

## Latest confirmed fact — IntroductionText touchMove coordinate delta and edge constraints

- Technical fact commit: `3db4e01f7bc1e5bc2f39733dea58f09788301b6b` in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.
- Research-status commit: `28fab64e16c0e455dd261a19cbd2d0b42f75525f`.
- Confirmed in both ARM slices: `touchMove` reads the first input `pair<CGPoint,CGPoint>` only. Input dispatch notes establish pair.first=current and pair.second=previous. The method subtracts their Y coordinates as `previousY-currentY` and stores that result at IntroductionText +0x64. It then subtracts the delta from +0x5C, giving `newOffset = oldOffset + currentY - previousY`.
- Before reading the point pair it computes `36 - abs(21 × (lineTextureCount+1))`; if current +0x5C is strictly below this lower acceptance bound it clears +0x64 and returns.
- For negative delta it checks the upper edge selected by byte +0x78: 320 when zero, 290 when nonzero. If current +0x5C is already greater than that selected limit, it clamps +0x5C to the limit, clears +0x64 and returns.
- Final delta cleanup is asymmetric: values strictly below -10 are clamped to -10; otherwise |delta| strictly below 1 is cleared; other values are retained. The handler does not impose a matching +10 cap on positive values.
- ARMv7 touchMove entry 0x7CFD8; ARMv6 entry 0x7E850. Exact instruction subranges and ARMv6 raw VFP-byte caveat are in the technical note.
- The method reads the vector's begin pointer directly and does not check the input touch-vector length or iterate additional pairs; callers supply a nonempty vector in this path.
- No source-level names are assigned to +0x60/+0x64/+0x70/+0x78.

**Next bounded task:** reconstruct the remaining `IntroductionText::update()` transform after touchEnd releases the active latch: exact +0x60 integration/change, +0x70 countdown/transition, +0x78 latch behavior, and how +0x6D affects the update branches. Work through ARMv7 instructions first and cross-check ARMv6 branch structure/raw VFP words. After checkpointing that, continue to constructor/destructor texture cleanup. Do not pause after the next documentation commit.


## Latest confirmed fact — IntroductionText update integrator

- Technical fact commit: `d4b24eb6ed0de8df7db40be449f69cf6ec45158a` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`); correction commit: `d451129d233801973adfb16a3db237710d510036`.
- Research-status commit: `2316929a8e481620855666fbb79d71230c31842e`.
- `IntroductionText::update()`: ARMv7 entry 0x7CDD0 / ARMv6 0x7E640. The active-touch latch +0x6C skips the integrator. Otherwise it computes candidate offset = old +0x5C − step +0x60.
- The upper-edge latch +0x78 correction is essential: it is set when the **old step +0x60 is negative**. The VFP flags from candidate-vs-edge are overwritten by the later compare of +0x60 against zero before the conditional store. It is not set by candidate-offset crossing the edge. Once +0x78 is 1, the selected edge is 290 instead of 320; negative-step candidate offsets above the selected edge are clamped and +0x60 is cleared.
- If +0x6D is nonzero, the step is adjusted around 1.0: below 1.0 it adds candidateOffset, above 1.0 it subtracts candidateOffset; equality bypasses adjustment. Crossing conditions clear +0x6D/+0x60 and set +0x70=4. This asymmetric arithmetic is native and must not be replaced with generic friction.
- +0x70 counts down on later eligible updates; when it reaches zero, +0x60 is set to 1.0. With +0x6D cleared, later updates subtract that one-unit step from +0x5C. Counts are update calls, not milliseconds/seconds.
- ARMv6 has the same branch/store structure and addresses listed in the technical note; VFP operation words are retained as raw bytes where the tool does not decode them.
- Explicit correction in technical note: the earlier initial interpretation that +0x78 set on candidate-offset crossing was wrong; the final conditional store depends on negative +0x60. Preserve the corrected statement only.

**Next bounded task:** analyze the IntroductionText constructor/destructor to establish the lifetime and cleanup of the per-line `vector<boost::shared_ptr<Texture>>` at +0x04, the gradation `ipl::Texture` object at +0x10, and the Base subobject. Include normal destruction, exception/unwind paths and any shared ownership of the gradation resource. Record paired ARMv6/ARMv7 addresses. Then continue the still-open texture wrap S/T and gradation asset/alpha investigation if binary references permit. Do not stop after the documentation checkpoint.


## Latest confirmed fact — IntroductionText constructor/destructor and texture ownership

- Technical fact commit: `78091ac26ec3e54e4d3eb3ce830a3870752b8fa2` in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.
- ARMv6 address correction: `04f939a591303a9e8ba0bbc22c302de073062848`.
- Research-status commit: `736db29ba6a9be337c5e20ba1d11261e437f3b38`.
- Constructor: ARMv7 0x7D254 / ARMv6 0x7EADC. Per-line vector starts at +0x04 and is initialized empty; separate embedded ipl::Texture is constructed at +0x10. Initial state includes selected index +0x58=-1, +0x74=-1, scroll offset +0x5C=320, step +0x60=1.0, touch delta +0x64=0, and touch/settle/latch bytes/fields initialized to zero. Exact member stores are in the technical note.
- D2 normal destruction: embedded Texture +0x10 first, per-line shared_ptr vector +0x04 second, Base subobject last. D0 repeats this and then operator-deletes the allocation. ARMv7/ARMv6 PCs and SjLj exception-state cleanup paths are documented.
- Texture destructor in both slices calls dispose(): if Texture +0x00 GLuint is nonzero it calls glDeleteTextures(1,&id), then writes zero. Destroying the vector decrements each per-line shared_ptr; actual Texture/GL deletion depends on whether the pointer was the final strong owner. The gradation Texture is a direct embedded object and is disposed directly.
- No gradation asset name/alpha or extra +0x10 shared owner is asserted yet. Address typo in ARMv6 +0x74 ctor store corrected to 0x7EBCC in commit 04f939a.

**Next bounded task:** follow the +0x10 gradation Texture through all load/assignment call sites, drawGradationBoard, resource path constants and archive. Determine exact asset and load/filter/wrap behavior if supported, whether it can be shared, and whether loadText reuses/disposes it. Then close remaining text baseline/wrap and texture wrap S/T questions. Continue automatically after each confirmed checkpoint.


## Latest confirmed fact — IntroductionText gradation image and sampler path

- Technical fact commit: `d1163754e40d5f64bb2ce0d3ba2141793486b196` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).
- `loadGradationBoard`: ARMv7 0x7CB7C / ARMv6 0x7E3E0. It checks the GLuint at `[this+0x10]`; a nonzero ID returns, otherwise it calls `ipl::Texture::load` with the CFString `gradationboard.png`.
- CFString objects: ARMv7 0x10248C -> cstring 0x0F81B4, length 18; ARMv6 0x10448C -> cstring 0x0FA1B4, length 18. Both strings are exactly `gradationboard.png`.
- `IntroductionText::show` calls `loadText` then `loadGradationBoard`: V7 show 0x7D864 / loadText 0x7D8C8 / gradation branch 0x7D8D4; V6 show 0x7F0EC / loadText 0x7F150 / branch 0x7F15C.
- `Texture::load` first disposes current texture then `createTexture`; bundle data is read via `File::readAllFileBundle` (V7 0xB7E4; V6 0xC10C). `createTextureFromImage` sets GL_TEXTURE_WRAP_S=GL_CLAMP_TO_EDGE (0x812F) and GL_TEXTURE_WRAP_T=GL_CLAMP_TO_EDGE. This is the UIImage upload helper, not the separate text-raster upload path.
- `drawGradationBoard` binds the embedded Texture, applies `filter(GL_LINEAR=0x2601)` and draws (0,0,320,480): V7 0x7CBA8/0x7CBB8/0x7CBC0/0x7CBD8; V6 0x7E40C/0x7E41C/0x7E424/0x7E43C.
- Both supplied reduced ZIPs have 348 members and neither contains `gradationboard.png`; its actual pixels/alpha remain unavailable. `createTextureFromImage` does not read its second integer argument; do not claim the 0x2601 passed by Texture::load is where min/mag get set. drawGradationBoard applies GL_LINEAR.

**Next bounded task:** finish the per-line text raster path and its own sampler state: Texture::createText → createTextTexture → drawText; exact measured dimensions, font baseline/line-height, logical-vs-bucket dimensions, upload formats/parameters and whether text textures set or inherit wrap S/T. Keep this separate from UIImage/gradation `GL_CLAMP_TO_EDGE`. Then continue remaining asset/lifetime questions.

## Latest confirmed fact — two-pass IntroductionText text rasterization and sampler state

- Technical fact commit: `7eef80a1974a0241415b72a4f9f481039a46b22b` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).
- Status commit: `0a5a67ba7b02f2f23ce08161b9434f829ad5bdc7` (`docs/RESEARCH_STATUS.md`).
- `createTextTexture` performs two NSString passes: measure/count, then reslice/draw. Measurement-pass callsites in ARMv7/ARMv6: `lineRangeForRange:` 0xB9E8/0xC310; `substringWithRange:` 0xBA14/0xC33C; `systemFontOfSize:` 0xBA34/0xC35C; `sizeWithFont:` 0xBA48/0xC370. Draw-pass line-range 0xBD50/0xC67C and substring 0xBD7C/0xC6A8.
- The per-line y increment is `fontSize + trunc0(fontSize/4)` (signed division), stored in local +0x78. Actual IntroductionText fontSize16 therefore yields 20 logical points per line.
- Logical measured dimensions are kept distinct from power-of-two backing buckets. Width and height independently use <=31→32, <=63→64, <=127→128, <=255→256, <512→512, otherwise1024. Exactly 512 selects1024.
- Upload uses glGenTextures/glBindTexture/glTexImage2D with GL_RGBA/UNSIGNED_BYTE: ARMv7 0xBFB4/0xBFC0/0xBFF0; ARMv6 0xC8E0/0xC8EC/0xC91C.
- No `glTexParameteri` calls occur in createTextTexture or its Texture::createText wrapper. The known UIImage/PVR CLAMP_TO_EDGE helpers are separate. The line draw path uses Texture::filter(GL_LINEAR) which writes MIN/MAG only.
- Exact UIKit glyph baseline/ascent/descent and pathological dimensions remain Open. Preserve ARMv6 VFP blocks as raw byte intervals where undecoded.

**Next bounded task:** audit every remaining `glTexParameteri` site and Texture::filter/draw caller to ensure no later path mutates S/T for an IntroductionText line texture after creation. Then address only those baseline/logical dimension questions that have a direct native consumer. Continue automatically after each verified checkpoint.

## Current checkpoint — IntroductionText whole-binary sampler audit (2026-12-09)

Technical evidence is in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit a82e396b743f7386b066a4cfac3e7e3398568ec0.

Confirmed in the complete ARMv6/ARMv7 disassemblies:
- Exactly three two-call regions reference glTexParameteri: createTextureFromImage, Texture::filter, and Texture::loadPvr. There are six instructions per slice; no glTexParameterf or glTexParameteriv reference was found.
- createTextureFromImage and Texture::loadPvr set WRAP_S (0x2802) and WRAP_T (0x2803) to CLAMP_TO_EDGE (0x812F).
- Texture::filter(int) sets MAG_FILTER (0x2800) and MIN_FILTER (0x2801) from its argument; ARMv7 calls 0x58984/0x58994, ARMv6 0x59EF8/0x59F08.
- IntroductionText creates per-line textures through Texture::createText at ARMv7 0x7DC78 / ARMv6 0x7F508. drawText accesses the shared_ptr vector at this+0x04, binds, filters with GL_LINEAR, and draws: ARMv7 0x7CC28/0x7CC30/0x7CC74; ARMv6 0x7E490/0x7E498/0x7E4D8.
- Neither text creation nor the per-line draw path calls the UIImage or PVR loaders. Texture::draw contains no texture-parameter mutator. Therefore no later native path found in either slice mutates WRAP_S/T on these text line IDs. The resulting default wrap value remains Open because this path leaves it untouched.

The whole-binary sampler task is complete. Research status is docs/RESEARCH_STATUS.md; its current research-only coverage estimate remains approximately 70%. All changes are recorded on main through the sampler technical/status and compatibility commits.

## Latest confirmed checkpoint — CGSize conversion and Texture dimension map

Technical note: docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 7fc52af416e4b8152ed5088d03b64925766a3c90 and a586fb18661bf73d0fe448587ede3092affa1790. Research status checkpoint: 1c77c2d289f5d694e628b29d25d2ed808d6a8fd5.

Confirmed in ARMv6/ARMv7:
- NSString.sizeWithFont returns CGSize width/height; both are converted to unsigned 32-bit values using VCVT.U32.F32, truncating toward zero. ARMv7 width 0xBA54–0xBA68, height 0xBA8C–0xBAA8. ARMv6 corresponding VFP words are retained as raw .long around 0xC384–0xC390 and 0xC3B4–0xC3F4.
- The rasterizer independently tracks maxLineWidth and maxLineHeight. Logical width = maxLineWidth; logical height = lineCount * maxLineHeight. lineCount initializes to 1 before the first NSString line extraction.
- Correct Texture field map: +0x2C allocated POT backing width, +0x30 allocated POT backing height, +0x34 lineCount converted to float, +0x38 logical measured height (float), +0x40 logical measured width (u32). Earlier +0x2C/+0x30-as-logical-dimensions statements are withdrawn.
- Texture::draw(float,float) sizes its quad from backing +0x2C/+0x30. IntroductionText centers that backing using 240 - backingWidth/2; mode1 separately centers the measured line inside the backing bitmap. This is a two-stage center, not a logical-width direct draw.
- A non-null empty NSString is not short-circuited before the first line extraction; lineCount is already 1. Its exact empty-substring CGSize remains a UIKit result. Zero values fall through the bucket logic to 32.

## Latest checkpoints — native UIFont metric audit and source plist structure

- Whole-Mach-O metric selector audit is saved in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit f7aa103f8e00bee155ce4abfdc0b2f5d98417814. Only systemFontOfSize:, sizeWithFont:, and drawAtPoint:withFont: occur in the text path; no ascender/descender/leading/lineHeight/capHeight/xHeight/baseline/fontDescriptor/pointSize selector string occurs in either slice. The game passes CGPoint origin to UIKit but requests no numeric glyph baseline. Native baseline derivation is closed as Open/owned by UIKit.
- The exact Introduction.strings source structure is saved in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 67f850278be9aced115be045871c10c430da8293. The 5,915-byte plist (SHA-256 4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183) has 17 numeric keys, only CRLF separators (169), 186 delimiter-separated fragments, 22 empty fragments and 11 two-space-only fragments. Per-key counts are in the technical note. Do not equate this raw split with exact Foundation lineRangeForRange ranges or a confirmed GL texture count.

## Latest checkpoints — Foundation line ranges, per-line textures and scroll bounds

Technical note: docs/STORY_INTRO_EVENT_ORDER_NOTES.md.

- Apple documents NSString.lineRangeForRange: as returning complete line ranges including terminators and treating CRLF as the longest delimiter. The actual Introduction.strings file has only CRLF hard line breaks (SHA-256 4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183, 17 keys). Swift Foundation 6.2 returns 186 ranges across those keys; 22 are CRLF-only blank paragraphs and 11 are two-space-only fragments. Each returned range advances to the exact NSString.length. ARM loop: V7 0x7D5F8 / V6 0x7EE80 lineRange; V7 0x7D624 / V6 0x7EEAC substring; push V7 0x7D644 / V6 0x7EECC; length comparison/backedge V7 0x7D668–0x7D66C / V6 0x7EEF0–0x7EEF4. The 186 target-iOS count is an Inference from Apple contract + Corelibs comparison, not live capture. Technical commit 031275170e5d7a8620fd0c1e6ac2cb26fa3063dd.
- A second Foundation pass over every extracted substring returns exactly one inner line range for all 186 fragments. Blank paragraphs are the nonempty substring CRLF, not empty NSStrings. Each target per-line Texture is therefore inferred to have lineCount 1 and Texture +0x34 = 1.0; exact CGSize/pixels for CRLF and whitespace-only inputs remain Open. Technical commit a3e98f8703b7c66a474e4363e5d29dd53b2b204b.
- show(index) resets scroll offset +0x5C=320, step +0x60=1.0 and clears touch/latch/settle fields (V7 0x7D890–0x7D8B8; V6 0x7F11C–0x7F144). Natural completion tests strict offset < -21×(N+1), latches +0x79 on the crossing update, then sets +0x7A/saveSkipData on the next. Each key loads only its own N=5–19 textures; key8 (N=19) takes 741 movement updates plus one latch update. These are native method calls, not seconds. Full table: commit 8f3681095999c09db62d429526ad491700a35b51.

## Latest confirmed checkpoint — native YAS Animation playback semantics

Technical note: docs/YAS_FORMAT_NOTES.md, commit af4d14db7247d5d70369e5e2bba77248bea73567.

Confirmed in both ARM slices:
- Animation::play(int) V7 0x78538 / V6 0x79D9C: if state +0x08 is nonzero, stores mode +0x10, sets playing +0x0C=1, resets frame +0x48/ticks +0x4C=0 and sets state +0x08=3. If state is zero, it returns without starting.
- isPlayEnd V7 0x785B4 / V6 0x79E18 checks exactly state +0x08==5. stop() clears only playing +0x0C; it does not set terminal state5. toEndFrame() jumps to last frame and sets state5.
- update() V7 0x786E8 / V6 0x79F4C requires playing +0x0C and visible +0x14, increments elapsed ticks once per call, compares with the current 12-byte descriptor duration and advances when elapsed reaches it.
- At end of frame list: mode0 holds last frame and sets state5; mode1 hides (+0x14=0), resets frame index0 and sets state5; mode2 resets frame index0 but remains active and loops. Thus caller's play(1) is one-shot with hide-at-end, not a looping animation.
- All 5,269 supplied frame records in the 87 YAS resources have duration1, so each reached Animation::update advances one frame in this corpus. This is a per-method-call unit, not seconds.

## Latest confirmed checkpoints — stage YAS receiver and Story filename selection

Technical notes: `docs/YAS_FORMAT_NOTES.md` and `docs/RESEARCH_STATUS.md`.

**Receiver/first-frame checkpoint:** commit `e8326715ffc9d631ab7c99e21941f3e9e0ff3732`.
- Game constructor creates Animation at Game +0x4514 (ARMv7 0x32764 / ARMv6 0x33834); updateStageAnimation and drawStageAnimation use this same receiver.
- Update receiver: V7 0x170C8–0x170CC; V6 0x17C70–0x17C74. play(1): V7 0x17120 / V6 0x17CC8. common-tail update: V7 0x17180 / V6 0x17D28.
- Draw receiver: V7 0x3E180–0x3E184; V6 0x3F480–0x3F484. Animation::draw: V7 0x3E188 / V6 0x3F488.
- Earlier Game +0xA614 draw-receiver claim was wrong; +0xA614 is a separate unnamed scalar used by updateSelectableBase (V7 0xE5A8/0xE5BC/0xE630; V6 0xEEF4/0xEF08/0xEF7C).
- All supplied YAS durations are 1. The play(1) update consumes frame0 before same-callback draw. F>1 first draws frame1 and exposes F−1 frames; F=1 is hidden before first draw. Static path conclusion, not live device capture. Six-call A890 terminal tail and process1/RunStartScript release remain documented in YAS_FORMAT_NOTES.md.

**Story resource map checkpoint:** commit `b5d547751fe2fb6382d384457cc1175f27bc3fe6`; research status commit `070a394774a0675db5b17af715769093a73188d7`.
- startStoryGame sets Game +0xA7E0=0 (V7 0x3A444; V6 0x3B68C).
- process-4 updateMapView indexes a ten-entry YAS filename pointer table by Game +0xA7E0 directly, then passes that filename to Animation::open. Table bases: ARMv7 0x103968; ARMv6 0x105968. Entries stage01.yas … stage10.yas.
- Thus zero-based stage0 → stage01.yas, stage1 → stage02.yas, … stage9 → stage10.yas. For Story selector0 the corresponding map.dat section is one-based stage index+1 (1..10); do not generalize to other mode selectors.

**Next bounded task:** trace Animation::draw in ARMv7 and ARMv6 from the selected YAS frame record and texture-record index to the generated quad/vertices and final Texture/Graphic draw helper. The changed stage01/04/08 330-record subset now has exact numeric relations: drawW=positive signed sourceW, drawH=positive signed sourceH; drawY-sourceY is constant per file (-51/-45/-46); drawX-sourceX is variable; coordinate deltas do not simply mirror source deltas. The 460 unchanged records carry the 20 negative source-width/height flips and 30/38 draw-vs-source size exceptions. See docs/YAS_FORMAT_NOTES.md. Confirm instruction-by-instruction how signed source sizes select flip, how draw coordinates are transformed, whether +8/+10/+24/+26 and modulation +31 are read, and which state/alpha/blend path is used. Preserve unknown fields unless direct loads are seen.

## Stage03 YAS clip checkpoint

Technical note commit: `b32e581b2ed07eaff68e75537f0bc18e7744fb3d`; research status commit: `7c7abb81e866c4b729f166399424f05235b09a63`.

Story stage index2 / map.dat section3 selects stage03.yas. SHA-256 `7cce8df5df0d459168df6cbc471056d607b9c1928e0baad969273e65f026cc33`, size42,500, parsed exactly to0xA604. 119 frames; 745 texture records; 4,403 references; 37 per frame; all indices0..744 used. Name slot0 empty, slot1 `stage03_01.png`; all durations1. Frame0 refs `[0,1×36]`; frame1 `[2,3,4,5,6,0,1×31]`. First draw sees index1; at most118 frames visible on the static process-3 path.


## Stage04 YAS clip checkpoint

Technical note commit: `53aafdb7e35b692b904643705209ef57a8d78dc1`; status commit: `774ca5464d07195ac7d50afa53d1173730a63572`.

Story stage index3 / map.dat section4 selects stage04.yas. SHA-256 `e8bdc62b343818322097b4e9b5ae26235fbadd6838c957be6cc3312193777986`, size44,892, parsed exactly to0xAF5C. 119 frames;790 records;4,641 refs;39 per frame; all indices0..789 used. Name slot0 empty, slot1 `stage04_01.png`; every duration1. Frame0 `[0,1×38]`; frame1 `[2,3,4,5,6,0,1×33]`. First draw sees index1; at most118 frames visible on the static process-3 path.


## Stage04 YAS clip checkpoint

Technical note commit: 53aafdb7e35b692b904643705209ef57a8d78dc1; research status commit: 774ca5464d07195ac7d50afa53d1173730a63572.

Story stage index3 / map.dat section4 selects stage04.yas. SHA-256 e8bdc62b343818322097b4e9b5ae26235fbadd6838c957be6cc3312193777986, size44,892, parser ends exactly at0xAF5C. 119 frames;790 records;4,641 refs;39 per frame; all indices0..789 used. Name slot0 empty, slot1 stage04_01.png; all durations1. Frame0 [0,1×38]; frame1 [2,3,4,5,6,0,1×33]. First draw sees index1; at most118 frames visible.

## Stage01 / stage04 frame-topology comparison

Technical note commit: 55fd2e7111b3f61f54361c9375e84f9b9b8a97df; research status commit: d1edb9c89b71edd1ff8ad97dede0be05453f199e.

Full 119-frame ordered duration/reference streams are identical in stage01 and stage04 (39 refs per frame); all 790 record indices are referenced by both. 330/790 texture records differ, but only in geometry fields +4..+23: draw X/Y all330; width240; height210; source X300; source Y210; source width240; source height210. +8/+10 remain unchanged. Name-slot word and +24..+31 unknown/opaque/modulation tail match for all records. Slot1 is a different file name (stage01_01.png vs stage04_01.png). This proves same frame-reference topology, not same image pixels, theme, or file identity.

## Stage05 YAS clip checkpoint

Technical note commit: `f6cd430a1ccf7258436dadabe82da1d46cfc8b4f`; research status commit: `a5855cf03c26c7d8a0e2a32cab1e8438b30323af`.

Story stage index4 / map.dat section5 selects stage05.yas. SHA-256 `98171629553e4fd7309288be6a1f1ea83cfc57d74157cfb4013c28e26fe0cfae`, size32,932, parser ends exactly at0x80A4. 119 frames;565 texture records;3,451 refs;29 per frame; all indices0..564 used. Name slot0 empty, slot1 stage05_01.png; all durations1. Frame0 [0,1×28]; frame1 [2,3,4,5,6,0,1×23]. First draw sees index1; at most118 frames visible. This is static metadata only; section5 is the first sequential Story stage known to hit the native mode3/control7-or11 stall.


## Stage05 YAS clip checkpoint

Technical note commit: `f6cd430a1ccf7258436dadabe82da1d46cfc8b4f`; research status commit: `a5855cf03c26c7d8a0e2a32cab1e8438b30323af`.

Story stage index4 / map.dat section5 selects stage05.yas. SHA-256 `98171629553e4fd7309288be6a1f1ea83cfc57d74157cfb4013c28e26fe0cfae`, size32,932, parser ends exactly at0x80A4. 119 frames;565 texture records;3,451 refs;29 per frame; all indices0..564 used. Name slot0 empty, slot1 stage05_01.png; all durations1. Frame0 [0,1×28]; frame1 [2,3,4,5,6,0,1×23]. First draw sees index1; at most118 frames visible. This is static resource analysis, while map.dat section5 is within the native prefix-loop blocker span.

## Stage06 YAS clip checkpoint — static resource, runtime blocked

Technical note commit: `db30df11e4486664596e0395e6f618507513759a`; research status commit: `90c73040e6eee1e24389994e5dbe838355997cab`.

Story stage index5 / map.dat section6 statically selects stage06.yas. SHA-256 `49375a01ef94349a168316f24137f93602f351b495e398e827aca10f59ec5e28`, size52,068, parser ends exactly at0xCB64. 119 frames;925 texture records;5,355 refs;45 per frame; all indices0..924 used. Name slot0 empty, slot1 stage06_01.png; all durations1. Frame0 [0,1×44]; frame1 [2,3,4,5,6,0,1×39]. If process3 were reached, first draw would use frame1 and expose at most118 frames, but map.dat section6 is one of the native mode3/control7-or11 non-advancing prefix-loop blockers. The YAS parsing does not prove runtime reachability.


## Stage07 YAS clip checkpoint — static resource, runtime blocked

Technical note commit: `6ca2fae0387d71b61150bf117cb58094ef359272`; research status commit: `add0d40965393509e4ba2b478d1939bbd934b578`.

Story stage index6 / map.dat section7 statically selects stage07.yas. SHA-256 `473102498cdd09f90c9ea6a1e6b841736c66b28b7d79807546964787317e9929`, size52,068, parser ends exactly at0xCB64. 119 frames;925 records;5,355 refs;45 per frame; all indices0..924 referenced. Name slot0 empty, slot1 stage07_01.png; all durations1. Frame0 [0,1×44]; frame1 [2,3,4,5,6,0,1×39]. If process3 were reached, first draw would use frame1 and expose at most118 frames. Map.dat section7 is one of the native mode3/control7-or11 prefix-loop blockers; no runtime reachability is claimed.


## Stage08 YAS clip checkpoint — static resource, runtime blocked

Technical note commit: `b7b5c496fdf58129432b28bd3ce0b46992104d4b`; research status commit: `7c0706d11be1df75f0bd2d921365586485c3e54b`.

Story stage index7 / map.dat section8 statically selects stage08.yas. SHA-256 `e475609cd0ac1f0a1bd9349308626ed172220df1feb2f23270d692950f5f0e4d`, size44,892, parser ends exactly at0xAF5C. 119 frames;790 records;4,641 refs;39 per frame; all indices0..789 used. Name slot0 empty, slot1 stage08_01.png; all durations1. Frame0 [0,1×38]; frame1 [2,3,4,5,6,0,1×33]. If process3 were reached, first draw would use frame1 and expose at most118 frames. Map.dat section8 is blocked in the native prefix loop; this is static file metadata only.


## Stage09 YAS clip checkpoint — static resource, runtime blocked

Technical note commit: `ecb9120014c8e1086f47796dc9a6efe346064e11`; research status commit: `2b5b8e7e3124b9f940f21a424da95ddcee1e703f`.

Story stage index8 / map.dat section9 statically selects stage09.yas. SHA-256 `3af20649b851cffbdeec88f8517440e541ae273af9d567a1b1018c7844cc89f3`, size56,852, parsed exactly to0xDE14. 119 frames;1,015 records;5,831 refs;49 per frame; all indices0..1014 used. Name slot0 empty, slot1 stage09_01.png; all durations1. Frame0 [0,1×48]; frame1 [2,3,4,5,6,0,1×43]. If process3 were reached, first draw would use frame1 and expose at most118 frames. Map.dat section9 is blocked by the native mode3/control7-or11 prefix loop; this is static file metadata only.


## Stage10 YAS clip checkpoint — final Story stage

Technical note commit: `25c5d3a2961dbbd980c1aaac02cba05c33a08fa9`; research status commit: `a4d1e1a0c74ed998a836f275b2edf8e9077a98b1`.

Story stage index9 / map.dat section10 selects stage10.yas. SHA-256 `382d73839d9cc67f742575f6795c919f030877fd1841c4bbb524a9716bbf34b0`, size66,132, parser ends exactly at0x10254. 119 frames;1,186 records;6,783 refs;57 per frame; all indices0..1185 used. Name slot0 empty, slot1 stage10_01.png; all durations1. Frame0 [0,1×56]; frame1 [2,3,4,5,6,0,1×51]. If process3 is reached, first draw sees frame1 and at most118 frames are visible. This is the final Story stage: its Result path goes to process21/Congraturation rather than incrementing to a further Story section.

## Complete ten-file Story YAS census

Research-status commit: `a4d1e1a0c74ed998a836f275b2edf8e9077a98b1`. All ten stage01–stage10 YAS files have been parsed to exact file end, with in-bounds frame refs, every texture record used, and all 1,190 frame durations=1. Aggregate: 10 files, 1,190 frames, 8,791 texture records, 51,170 frame references, total file size496,472 bytes. Complete per-file table and member SHA256 values are in docs/RESEARCH_STATUS.md and docs/YAS_FORMAT_NOTES.md.

Story stage indices0–9 map to stage01.yas–stage10.yas and map.dat sections1–10. Important: indices5–8 / sections6–9 are static-resource-only because the native mode3/control7-or11 prefix loop stalls. Stage10 is the final Story stage; Result completion goes to process21/Congraturation. Process-3 first draw remains frame1 for each 119-frame duration1 clip, if that path is reached.


## Complete ten-file topology comparison checkpoint

Technical note commit: `3f2b997144d59539f248477998b575df928356f3`; research status commit: `8c150a13ea3bc7fe487efc72542db9c3b1d08f65`.

Across all ten Story clips, the only full frame-reference equivalence class is stage01/stage04/stage08 (119 frames,39 refs/frame), canonical topology SHA-256 `eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9`. stage02,03,05,06,07,09,10 all have unique full sequence hashes; exact values are in docs/YAS_FORMAT_NOTES.md. This canonical digest includes signed duration, reference count and every ordered texture index for every frame.

stage06 and stage07 are an important counterexample to count-only classification: both have 45 refs/frame but differ in72 of119 frame lists and719 reference positions. Their records also differ (506/925), including geometry, +8 unknown field and modulation byte+31.

**Next bounded task:** compare all three member texture-record tables for stage01/04/08. Determine whether the exact same 330/790 record indices differ in each pair, verify all other indices remain byte-identical, and preserve per-field signed values rather than deriving labels. Then compare the actual draw geometry/source rectangles and identify any stable index-to-frame use relation. Continue automatically after each verified checkpoint.


## Stage01 / stage04 / stage08 shared geometry-index checkpoint

Technical note commit: `e6e46cf75b6b09deb9aa4efb8619c9ba1581efce`; research status commit: `9d8dc488c19148d033083819b477d9e54ac6dffd`.

For the exact-topology trio stage01/stage04/stage08, every pair has the same changed texture-record index set of330 records; the remaining460 records are byte-identical across all three. Every changed record is pairwise distinct across all three. Changed-index set spans35..684; sorted u32-LE index-list SHA-256 `2befaae527b9386177d56a29a280fe73d88e57e3b8c832533b8b4cb6bcef20eb`.

Three-way values:
- drawX/+4 and drawY/+6 differ across all three for each of the330 records, and all three are distinct values at each changed index;
- drawWidth/+12: all-three-distinct30, two-same300;
- drawHeight/+14: all-three-distinct120, two-same210;
- sourceX/+16: all-three-distinct210, two-same90;
- sourceY/+18: all-three-distinct30, two-same270;
- signed sourceWidth/+20: all-three-distinct30, two-same300;
- signed sourceHeight/+22: all-three-distinct120, two-same210.
Name-slot index, unknown fields +8/+10/+24/+26, opaque bytes +28..+30 and modulation +31 are all identical across all three, at every record index. Full per-pair counts are in YAS_FORMAT_NOTES.md.

**Next:** test actual numeric signed coordinate/size relationships across the shared330 indices; preserve flip signs. Then trace the native Animation draw path if required to understand coordinate consumption. Do not assign player-facing labels.


## Numeric stage01/04/08 geometry checkpoint

Technical note commit: `b159e6c4d5bbc0cf30de01c4f7743dc0270b57eb`; research status commit: `b36b1411e22bc50d2b692268d2ea594fb9c353fc`.

At the common330 changed record indices:
- draw width equals positive signed source width, and draw height equals positive signed source height in every clip;
- drawY-sourceY is exactly -51 for stage01, -45 for stage04, -46 for stage08 across all330;
- drawX-sourceX is not constant (9/9/8 unique values), and draw coordinate deltas between clips do not equal source coordinate deltas;
- no single global affine transform fits all changed records.
The remaining460 records are byte-identical across the trio and include all sign-flipped source sizes and size exceptions: 20 negative source widths,20 negative source heights,30 draw/source width mismatches,38 draw/source height mismatches. Exact common exception index sets are enumerated in the YAS note.


## Latest checkpoint — first native Animation::draw pass

The YAS render investigation has moved from file-to-file geometry comparison into the executable draw routine. The first pass is recorded in `docs/YAS_FORMAT_NOTES.md`; it establishes frame-reference → 32-byte texture record lookup, texture selection/cache, +31 color-array use, signed source/draw field reads, and Texture::coord / Texture::draw call paths in ARMv6/ARMv7.

**Next:** follow Texture::coord and Texture::draw(CGRect) in both slices to prove UV normalization, signed flip consumption, destination CGRect transformation, +0xA8 offsets and +0xB8 predicate behavior. Then audit remaining record fields and blend/alpha state. Do not stop after this checkpoint.


### First confirmed A805 exclusion checkpoint — 2026-12-10

Technical commit `ce104f4bc7f36829f22d445d540e2ca056a285ee`; status commit `2060af14ff2e843837c6474846f10a5c3b55df39`.

Both ARM slices agree: the early `_memcpy` ranges are Game +0x5700 length0x4650 and Game +0x9D50 length0x690, so they end at +0x9D50 and +0xA3E0, well before A805. Later the scalar vector pushes A804 at element15, reads +0xA808/+0xA80C as a two-int array, then copies bool[4] from +0xA810 and int[5] from +0xA814. The adjacent serialization skips +0xA805. This is a confirmed exclusion for these ranges, not yet a whole-function claim that A805 is not saved.

**Continue now:** audit the remaining vector-backed data blocks in suspendSave, then the matching suspendLoad cursor and Game constructor initialization. Keep A805 global persistence and pre-GameSceneInit initialization Open until those proofs are complete.

### Second A805 payload checkpoint — OverrideMapChip vector

Technical commit `6248110c10924b59fcbe14837e1a45b1d0a7b193`; status commit `8ee322722408b947086d717a292f6bca96b99721`.

The final Game-owned integer vector in suspendSave comes from Game::getSuspendOverrideMapData (V7 0x18884 / V6 0x194B4), called by suspendSave at V7 0x2C6EC / V6 0x2D62C and appended at V7 0x2C724 / V6 0x2D664. It serializes only the two OverrideMapChip vectors at Game +0xA3E0 and +0xA3EC. The matching setSuspendOverrideMapData (V7 0x36C2C / V6 0x37D40) restores those same containers. The other vector payloads in the sequence are Script, Result and EventText component getters. This removes the OverrideMapChip vector as an indirect A805 save route.

**Continue immediately:** inspect Game::GameC2 constructor and any field/member fill ranges around Game +0xA800. Prove whether A805 is initialized before GameSceneInit in either slice. Then trace suspendLoad's post-A804 reads and restore ranges to finish the omission claim.

### Third A805 checkpoint — Game constructor does not initialize owner flags

Technical commit `9954a4bd16021b5ea3f85cfc1bfd0132c91ed5df`; status commit `457cf1c3ce330f78a3c889fe657e1cf7284d449c`.

Game::GameC2 is ARMv7 0x32400 / ARMv6 0x334D0. No direct A804/A805 access, GameSceneInit call, or whole-object memset/memcpy covering the A800 area occurs in the constructor. The only two generic fills in the nearby region are [Game+0xA830, Game+0xA844) = -1 (V7 0x33960 / V6 0x34A4C) and [Game+0xA854, Game+0xA87C) = 0 (V7 0x3393C / V6 0x34A28). Neither includes the owner bytes. The first explicit initial zero stores identified are the separate GameSceneInit clears. Do not model A804/A805 as guaranteed zero immediately after Game construction.

**Next, finish A805 suspend restore audit:** in suspendLoad prove the scalar cursor moves from the restored A804 entry to A808/A80C, then bulk-copied arrays A810/A814, and does not restore A805. Cross-check all later component getter blocks and the final OverrideMapChip setter. Then make the bounded/global conclusion about A805's suspend persistence. Preserve the difference between ‘not saved’, ‘constructor does not initialize it’, and ‘later GameSceneInit clears it’.

### A805 suspend persistence — audit closed — 2026-12-10

Technical note commit `f07954d66fdc9c872aa638f57f886f9559efa0f0`; research summary commit `63ed7ab08603292c25ff2bbe7e444a76868d1c1a`.

Both ARM slices agree: suspendSave serializes A804 but has no source read/push for adjacent A805. Its only Game bulk copies end at +0x9D50 and +0xA3E0. The scalar sequence explicitly skips +0xA805, and later arrays/getter blocks do not contain it: Script, Result, EventText and the two OverrideMapChip vectors are separate component payloads. suspendLoad restores A804, then writes +A808/+A80C and copies +A810/+A814; no A805 read or destination write occurs.

Game::GameC2 also does not initialize A804/A805: no direct references or broad clear cover them. Its two nearest fills are [A830,A844)=-1 and [A854,A87C)=0. GameSceneInit is the explicit reset for both. In suspendLoad this occurs only for process0, process2–4 and failed nonzero-selector process1 fallback; the other listed restore branches leave A805 without a constructor/suspend-provided value. Script::playLava sets A805; updateLavaAnimation clears it after second Cannon completion.

Preserve the distinction: A804 is explicitly saved/restored; A805 is not saved and has a constructor/restore initialization gap. Do not allocate a normalized A805 value or silently force it to zero on every resume.

## Latest confirmed checkpoint — Script::effectScript mode-2 selector-11 CGPoint — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `a37347cc6e7b2b22dbeaeaf525c8d406284b3769`. Research-status commit: `8f18df33dec7023ff8f245cb3213dcc767ce4973`.

**Confirmed ARMv7:** mode2 + selector11 reads signed command byte +5 as STATE_DATA index; selected STATE_DATA +0x04 headBase resolves BASE_DATA; raw +0x84/+0x88 goes through Game::toLocalPoint. It then uses p=float32(Game +0xA644), scale=64*(1-p), final x=localX-scale+4 and y=localY-scale-4. Literal 32.0 is V7 0x73338. Script-owned Animation is +0x7C0; setPosition 0x73164, setVisible 0x73170, play(1) 0x7317C.

**ARMv6 confirmed path:** effectScript 0x746A0; signed +5 0x74928; STATE_DATA[] 0x74934 and headBase load 0x7493C; BASE_DATA[] 0x74944; coordinates +0x84/+0x88 0x74950/0x74954; toLocalPoint 0x74964; setPosition 0x749A0; visible 0x749AC; play 0x749B8. VFP opcodes around 0x74910–0x7499C remain raw .long in the stored ARMv6 disassembly; only the V7 scalar formula has mnemonic-level decode, so do not overstate the V6 arithmetic proof.

Portable bound rule: validate signed state index 0..3 and BASE_DATA headBase 0..99 before indexing; -1 is not a valid target. Game +0xA644's source/range and selector11's player-facing visual label remain open.

**Next:** investigate the remaining ARMv6 localization table/key mismatch. The prior supposed receiver anomaly is corrected: the first TutorialStatus::getText message is `[NSBundle mainBundle]` in both slices. V7 selector-ref 0x100528 → `mainBundle`, classref 0x100734 has external relocation record10 to `_OBJC_CLASS_$_NSBundle`; V6 selector-ref 0x102528 → `mainBundle`, classref 0x102734 has the same external relocation. The second call is `localizedStringForKey:value:table:`. V7 table/key values match Tutorial.strings; V6 passes table `o_` and keys `CommonSentence`, `MoveHead`, `40`. Determine whether `o_` exists as a table alias elsewhere or whether an alternate localized resource is present/missing; do not claim key40 comes from CommonSentence.strings unless the actual table argument is reconciled.

## Latest confirmed checkpoint — TutorialStatus delayed checkmark Animation — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `c48a1d1d24de00537acf58cb4f339d31207e5cb5`. Research-status checkpoint: `b1e03f3bf840084667bd6561887aebe9de016f23`.

**Confirmed ARMv7/ARMv6:** the object is embedded at Game +0x41E0. It owns Texture +0x00, shared Texture +0x48, unordered_map<int,yas::Animation> +0x90, Texture[3] +0xAC, and int[3] wait counters +0x184 initialized to -1. `check(int)` resets the matching counter to zero only when the map key is absent. `updateWait()` increments active counters and fires only when incremented value >30 (31 calls from zero): clears slot, plays SE20, inserts/gets AnimationMap[key], opens `checkmark.yas`, loads shared +0x48 Texture, sets visible, positions `{341.0f,71+26*i}`, plays mode0. `update` calls updateWait before updating map Animations; `draw` draws window, section Textures and then map Animations. Section textures use GL_LINEAR at X364/Y74,100,126; window uses GL_NEAREST.

ARMv7 open path/setPosition are 0xE62E8/0xE6360 and string VA 0xFA23C. ARMv6 open/setPosition are 0xE8130/0xE81A4 and string VA 0xFC23C. ARMv6 VFP instructions are raw `.long` in the stored disassembly, but its integer coordinate expression and call path agree.

**Next:** trace `TutorialStatus::check` caller arguments/conditions (V7 0x22F54, 0x2A730, 0x311F8 and paired V6 sites), then resolve the +0x48 Texture::load NSString resource and the three getText NSString keys. Do not guess UI labels.

## Latest confirmed checkpoint — TutorialStatus delayed checkmark slot assignment — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `c48a1d1d24de00537acf58cb4f339d31207e5cb5`; caller mapping appended in commit `6da3b6bfe1713a9bfc645c3b7060bcad349c4ef2`. Research Status checkpoint: `6d4439e07c80d30bd60f78a8ea8a8020827f52ee`.

All three direct Game callsites of TutorialStatus::check(int) resolve to the three fixed slots:
- slot0: Game::troop(int), V7 entry/call 0x22E80/0x22F54; V6 0x23C84/0x23D58. r10 starts zero. Check called only after IsTroops success, BASE_DATA +0xA0 positive, SetArmyMove, and selector Game +0xA7E4==2.
- slot1: Game::longTap(), V7 0x2A610/0x2A730; V6 0x2B514/0x2B634. Literal key1 after sendHeadBase() and only selector2.
- slot2: Game::updateItemEffect(), V7 0x30FB4/0x311F8; V6 0x32030/0x32274. Called after ItemEffect::playShield() only selector2; r1 still equals2. The nearby -1 stack local is cleanup state, not the key.

These are three concrete selector-2 TutorialStatus actions: troop, long-tap/head-base, shield effect. Numeric keys stay unnamed; localized UI labels are not proven by this caller mapping.

**Next:** resolve both Texture::load NSString constants in createTexture (TutorialStatus +0x00/+0x48) and all three getText NSString inputs for Texture[3] at +0xAC. Trace getText's localization table name and lookup path, and map raw constant-string addresses to exact strings in both Mach-O slices. Do not infer labels from slot indices.

## Latest confirmed checkpoint — TutorialStatus Objective-C resource inputs — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `bc7346d9b7fb37798683755fcfbbed136fd908ba`. Research-status checkpoint: `e9f797ffabb5a6361a067c456050346726741074`.

**Confirmed constant NSString resources:**
- TutorialStatus Texture +0x00 loads `window_tutorial_01.png`: V7 CFString object0x1033DC, V6 0x1053DC.
- Texture +0x48 loads `checkmark.png`: V7 object0x1033EC, V6 0x1053EC.
- createTexture also builds three Textures at +0xAC from getText keys, passed to Texture::createText with size12 and style0.

**Confirmed architecture-specific getText inputs:** V7 keys are `Troop` (CFString0x1033FC), `MoveHead` (0x10340C), `Item` (0x102B9C), table `Tutorial` (0x10262C). V6 keys are `CommonSentence` (0x1045FC), `MoveHead` (0x10540C), `40` (0x104A9C), table `o_` (0x10452C). The V6 source references these different constant objects even though separate CFStrings `Troop` and `Item` exist in the V6 image; do not silently substitute them. Both slices pass fallback `wholebody_damon.png` (V7 object0x102EFC; V6 0x104EFC).

`getText`'s second objc_msgSend is `localizedStringForKey:value:table:` (V7 call0xE5F74, SELRef0x1005E0; V6 call0xE7DB8, SELRef0x1025E0). It passes the method key in r2, fallback CFString in r3 and table CFString as stack arg0.

**Open anomaly:** the preceding objc_msgSend that supplies this call's receiver references selector `setFloat:forKey:` in V7 (SELRef0x100628) and `networkStatusNotificationsEnabled` in V6 (SELRef0x102228); the associated classref cells 0x100734/0x102734 are zero on disk. Do not call it `NSBundle.mainBundle` until its runtime class/receiver mapping is proven. The table/key divergence may be real or a bad pointer interpretation; continue to investigate it directly.

## Latest confirmed checkpoint — TutorialStatus Objective-C strings and localization arguments — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `bc7346d9b7fb37798683755fcfbbed136fd908ba`. Research-status commit: `e9f797ffabb5a6361a067c456050346726741074`.

**Confirmed resource names:** Texture +0x00 = `window_tutorial_01.png` (V7 CFString0x1033DC / V6 0x1053DC); Texture +0x48 = `checkmark.png` (V7 0x1033EC / V6 0x1053EC). The 3 text texture keys from createTexture are V7 `Troop`, `MoveHead`, `Item`; V6 `CommonSentence`, `MoveHead`, `40`.

`getText`'s second Objective-C call is `localizedStringForKey:value:table:` (V7 call0xE5F74, SELRef0x1005E0; V6 call0xE7DB8, SELRef0x1025E0). It passes the input key in r2, fallback CFString `wholebody_damon.png` in r3, and a table string as stack arg0. TableName is V7 `Tutorial` (CFString0x10262C) and V6 `o_` (CFString0x10452C). Preserve this architecture discrepancy exactly.

**Open prelude:** the preceding objc_msgSend receiver setup uses selector `setFloat:forKey:` (V7 SELRef0x100628) versus `networkStatusNotificationsEnabled` (V6 SELRef0x102228); associated classref cells 0x100734/0x102734 are zero on disk. It is not yet proven that this is `[NSBundle mainBundle]`, and the first call's return is used as the receiver for localizedString. Investigate this instead of assuming standard Foundation flow.

## Latest confirmed checkpoint — TutorialStatus V7 labels matched to supplied Tutorial.strings — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `ec4e5a62b9bd56f243024d7dbd8b1f0be0451037`. Research-status checkpoint: `9d18a7c36b4efa4e27f69ed1899594700f6a94eb`.

The supplied `English.lproj/Tutorial.strings` binary plist has 28 entries and directly maps the V7 getText keys: `Troop` → `Move Troops`, `MoveHead` → `Relocate HQ`, `Item` → `Items`.

V6 remains discrepant: its getText arguments are table `o_`, keys `CommonSentence`, `MoveHead`, `40`; there is no `English.lproj/o_.strings` in the extracted .app. `CommonSentence.strings` contains key40 → `Woo hoo!\r\nNow we're cookin'!\r\n  `, but V6 does not pass `CommonSentence` as its table name. Keep the V6 output unresolved; do not synthesize labels from another table.

**Next:** reconcile the first Objective-C message send in TutorialStatus::getText. The second send is correctly identified as `localizedStringForKey:value:table:` and its arguments are known. The preceding receiver setup has V7 selector `setFloat:forKey:` with zero-on-disk classref 0x100734, versus V6 selector `networkStatusNotificationsEnabled` with zero-on-disk classref 0x102734. Compare with the known-good `IntroductionText::loadText` mainBundle→localizedString sequence; inspect exact selector/classref cells, relocations/binds, Objective-C metadata and surrounding method ABI. Do not call this `[NSBundle mainBundle]` until proven, and do not normalize the two architecture slices.

## Latest correction — TutorialStatus Objective-C receiver is NSBundle mainBundle in both slices — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `eb9901af8af8753a8d7dcf0a3b154141dc6b2e8d`; research-status correction `ef30ca4e45c411d90bb21bd3108ba76b3af702c5`.

The previous claim that the first TutorialStatus::getText objc_msgSend had `setFloat:forKey:` / `networkStatusNotificationsEnabled` selectors was an address-calculation error and is withdrawn. Correct indexed-LDR effective addresses:
- ARMv7 0xE5F48 reads SELRef 0x100528 → cstring 0xF5C28 `mainBundle`; ARMv7 0xE5F4C reads classref 0x100734.
- ARMv6 0xE7D8C reads SELRef 0x102528 → cstring 0xF7C28 `mainBundle`; ARMv6 0xE7D90 reads classref 0x102734.
- Each classref has a zero raw word but external relocation record index10, r_info0x0C00620E, symbol index25102 `_OBJC_CLASS_$_NSBundle`, pcrel0/length2/extern1/type0. Zero-on-disk is normal for this relocated class pointer.

Thus both slices call `[NSBundle mainBundle]`, then localizedStringForKey:value:table:. The true remaining discrepancy is only V6 table/key data (`o_`, `CommonSentence`, `MoveHead`, `40`) versus V7 (`Tutorial`, `Troop`, `MoveHead`, `Item`).

**Next:** search the complete extracted bundle for localization resources/table aliases matching `o_` and inspect the V6 CFString/table call arguments against all resource lproj directories. Keep the existing CommonSentence.strings key40 value as a separate observation; do not treat it as the value returned by table `o_`.

## Latest correction — TutorialStatus getText receiver is NSBundle mainBundle in both slices — 2026-12-10

Technical note: `docs/YAS_FORMAT_NOTES.md`, correction commit `eb9901af8af8753a8d7dcf0a3b154141dc6b2e8d`; V6 bundle inventory commit `167fcb4edd9f802213aa1ee453c8f98060cd97f5`; research status correction `62f9c0c17e03f5c89234712a27e9249c2bd07d97`.

The previous claim that the first TutorialStatus::getText objc_msgSend had mismatched selectors was wrong and is withdrawn. Correct indexed-LDR effective addresses:
- ARMv7: `0xE5F48` reads SELRef `0x100528` → cstring `0xF5C28` = `mainBundle`; `0xE5F4C` reads classref `0x100734`.
- ARMv6: `0xE7D8C` reads SELRef `0x102528` → cstring `0xF7C28` = `mainBundle`; `0xE7D90` reads classref `0x102734`.
- Both classrefs are zero in the file but have external relocation record10 (`r_info=0x0C00620E`, symbol index25102 `_OBJC_CLASS_$_NSBundle`, pcrel0/length2/extern1/type0). Thus both slices call `[NSBundle mainBundle]`, then `localizedStringForKey:value:table:`. The earlier claimed SELRefs 0x100628/0x102228 were unrelated cells.

**True remaining issue:** V6 getText passes table `o_`, keys `CommonSentence`, `MoveHead`, `40`. V7 passes `Tutorial`, `Troop`, `MoveHead`, `Item`. The V6 table-name CFString at0x10452C has flags0x7C8, pointer0xFA210, length2, cstring `o_`. In the extracted .app, Info.plist SHA-256 `7a440225f43c837ffcdc17175ae5daa5545347c77a5ec14e6a07ae44179deb2b` has CFBundleDevelopmentRegion English and no CFBundleLocalizations; only English.lproj and Settings.bundle language folders appear. No `o_.strings` or `o_.lproj` is in the extracted bundle.

`English.lproj/Tutorial.strings` (SHA-256 `c8691a3bdc1924bb5b1e48868c7fb37eb3bc2c23d9d4424982222bf83a47ce83`, 28 entries) resolves V7 labels exactly: Troop→Move Troops, MoveHead→Relocate HQ, Item→Items. `CommonSentence.strings` (SHA-256 `04be52ac67c23ae0ce5f407cfcc8d332577910c7063534ba1fdf1c445f652a16`, 54 entries) has key40→`Woo hoo!\r\nNow we're cookin'!\r\n  `, but V6 does not pass table CommonSentence. Do not equate that resource with the native `o_` lookup.

**Next:** continue tracing native consumers/fallback behavior for TutorialStatus labels/resources and inspect all callers for alternate initialization/selector branches that could replace V6's key/table values. Keep V6 output unresolved; do not normalize it to V7. Absence of `o_.strings` is confirmed only for the supplied reduced bundle, not necessarily every original distribution.

## Latest confirmed checkpoint — TutorialStatus V6 fallback enters text rasterization — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, new “TutorialStatus V6 missing-table fallback is passed through the text rasterizer” section.

- V6 getText inputs: keys CommonSentence / MoveHead / 40, table o_, fallback CFString wholebody_damon.png.
- All three results are immediately passed to Texture::createText at ARMv6 0xE7E48 / 0xE7E80 / 0xE7EB8, into TutorialStatus +0xAC[0..2]. They do not enter Texture::load.
- Texture::createText calls createTextTexture; that path measures and draws NSString text with UIFont into an RGBA GL Texture. Thus wholebody_damon.png is a text fallback string, not a PNG load path.
- The supplied reduced bundle has no o_.strings. Under ordinary NSBundle lookup behavior all three misses return the nonempty fallback value; this implies the same text string in all three labels. Apple documents the value fallback and NSShowNonLocalizedStrings exception at https://developer.apple.com/documentation/foundation/bundle/localizedstring%28forkey%3Avalue%3Atable%3A%29.
- **Confirmed from the full extracted catalogue:** no o_.strings or o_.lproj resource exists in the shipped app tree. **Open:** whether an external/runtime localization registration supplies this table, the NSShowNonLocalizedStrings device setting, and live rendered output. Do not claim a runtime screenshot or silently substitute Tutorial/CommonSentence.

**Next bounded task:** trace whether Game::createTexture, TutorialStatus::update and TutorialStatus::draw are all selector-gated in ARMv6/ARMv7, and search the complete Mach-O for any alternate direct TutorialStatus::createTexture/getText/update/draw callsites that could replace the three V6 label values. Record the negative callsite census and exact branch addresses before closing the resource-override question.


## Latest confirmed checkpoint — TutorialStatus is fully selector-2 gated — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, new complete direct-call census section.

- Sole TutorialStatus::createTexture call is inside Game::createTexture and is guarded by Game +0xA7E4 == 2: ARMv7 compare 0x1667C / branch 0x16680 / call 0x16750; ARMv6 compare 0x171B8 / branch 0x171BC / call 0x1728C.
- All six Game::createTexture callers in each architecture converge through that internal gate: updateIntroduction, startEpilogue, startTutorial, startNetworkGame, startFreeGame, startResumeGame.
- TutorialStatus::update has one direct call, from updateGamePlay, selector-2 gated (V7 0x30DA0/0x30DA4/0x30DB0; V6 0x31DD0/0x31DD4/0x31DE0).
- TutorialStatus::draw has one direct call, from DrawGamePlay, selector-2 gated (V7 0x3DFE8/0x3DFEC/0x3DFF8; V6 0x3F2D4/0x3F2D8/0x3F2E4).
- Complete direct-call scan: exactly three getText calls per slice, all within createTexture; no other internal label override path in retained __TEXT,__text. The previously documented three check(int) callsites remain the only UI tutorial-slot producers.

The V6 o_ table/fallback issue therefore affects only the selector-2 TutorialStatus path; Story/Free/Epilogue/Network/Resume callers that enter shared Game::createTexture cannot bypass the selector check.

**Next bounded task:** trace the failure semantics of Texture::load for the two TutorialStatus image resources window_tutorial_01.png and checkmark.png, which are named by the constants but absent from the supplied reduced bundle. Establish whether the native loader leaves an empty Texture, asserts, substitutes a fallback, or retains prior data; compare ARMv6/ARMv7 and do not infer original full-app behavior from reduced-archive absence.

## Latest confirmed checkpoint — TutorialStatus Texture::load failure semantics — 2026-12-10

Detailed ARMv6/ARMv7 flow is in docs/YAS_FORMAT_NOTES.md.

- Texture::load V7 0x58BD8 / V6 0x5A160 calls Texture::dispose before loading. dispose V7 0x58B84 / V6 0x5A10C deletes nonzero GL texture and sets Texture +0=0.
- createTexture enters V7 0xB77C / V6 0xC0A4; reads NSBundle resource through File::readAllFileBundle and File::readAllFile.
- If ifstream state after open is nonzero, readAllFile logs “File::readAllFile : invalid file(%s)” and calls __assert_rtn (V7 state 0x57858–0x57860/assert 0x57898 line27; V6 state 0x58D74–0x58D7C/assert 0x58ED4 line43). No empty/placeholder texture path exists.
- bundlePath has no explicit nil guard between pathForResource:ofType:, UTF8String and std::string construction; the UIImage→CGImage path has no explicit nil guard either.
- **Correction from the full extracted catalogue:** window_tutorial_01.png and checkmark.png both exist as root-level files at Payload/国破れて山河.app/, and are present in the companion repository's png.zip. Thus the missing-image failure branch does not describe the full supplied app bundle; it applies only when a runtime folder is genuinely missing either file. The Windows TutorialStatus renderer still needs to load/draw this pair. No device runtime capture is claimed.

**Superseding resource correction (2026-12-31):** the full extracted file catalogue confirms window_tutorial_01.png and checkmark.png as root-level files in Payload/国破れて山河.app/; both are members of the companion repository's png.zip and the Windows resource-preparation script extracts that archive beside the data/YAS files. The missing-image branch below is conditional only for a runtime folder that omits either file. The remaining work is to connect these confirmed images to the Windows TutorialStatus renderer, not to search for missing original assets.

## Latest confirmed checkpoint — checkmark.yas data and TutorialStatus texture override — 2026-12-10

Detailed ARM/data evidence is in docs/YAS_FORMAT_NOTES.md.

- Supplied checkmark.yas: 928 bytes; SHA-256 c0760e64a719d686b2404d57afc077484d57463a9224c7a0c37124b94c7c846d; version1; 15 frames; 2 name slots; 11 texture records; 480 frame-data bytes.
- Name slot0 empty; slot1 `checkmark.png` at file offset0x40. All 11 texture records use slot1. Every one of the 15 frames has duration tick1 and six texture references; the complete frame references indices0..10.
- Animation::open V7 0x78804 / V6 0x7A05C uses File::bundlePath/readAllFile on cache miss (V7 0x78990/0x789A4; V6 0x7A1E8/0x7A1FC).
- TutorialStatus passes shared Texture +0x48 as second arg to Animation::loadTexture (V7 add 0xE62F8/call 0xE6300; V6 add 0xE8140/call 0xE8148).
- Animation::loadTexture V7 0x78EB8 / V6 0x7A710 stores a non-null supplied pointer at Animation +0x64 and branches around `loadTexturePtr` (V7 0x79024→0x79170; V6 0x7A87C→0x7A9C8). Animation::draw binds/filters +0x64 (V7 0x79374/0x7937C; V6 0x7ABC8/0x7ABD0); per-ID map +0x68 is used only when +0x64 is null.
- Therefore checkmark.yas does not independently reload its embedded `checkmark.png` per texture record in the TutorialStatus path. The shared Texture +0x48 still comes from `Texture::load("checkmark.png")` during TutorialStatus::createTexture; if PNG is missing from the runtime bundle, the earlier fail-fast load behavior remains.
- Reduced archive absence is confirmed; original/full app contents and live rendered behavior are Open.

**Next bounded task:** trace whether the shared Texture +0x48 is disposed/reloaded across TutorialStatus teardown/recreation and whether the Animation map's shared_ptr/object cleanup releases only its frame metadata or also the shared Texture. Preserve the distinction between externally supplied +0x64 (non-owning override input) and internally owned Animation +0x68 map resources. This determines lifetime/ownership and whether failed reloads can retain or clear the previous image.

## Latest confirmed checkpoint — TutorialStatus shared Texture lifetime — 2026-12-10

Detailed direct ARM evidence is in docs/YAS_FORMAT_NOTES.md.

- Animation C2 initializes +0x64=0 (V7 0x78E80; V6 0x7A6D8). TutorialStatus passes +0x48 to Animation::loadTexture, which stores the pointer directly at +0x64 (V7 0x79020; V6 0x7A878); it is borrowed, not shared_ptr-owned.
- Animation::close V7 0x78614 / V6 0x79E78 does not clear +0x64, +0x68 or +0x84. Animation::open calls close; TutorialStatus then rewrites +0x64 using its current +0x48.
- Animation::disposeTexture V7 0x787D4 / V6 0x7A02C clears only internal shared_ptr map +0x68. Its only two direct callers per slice are Game::updateStartAnimation (Game +0x45DC; V7 0x17060/V6 0x17C00) and Game::updateStageAnimation (Game +0x4514; V7 0x17154/V6 0x17CFC). No TutorialStatus AnimationMap entry is passed to these callsites.
- Animation destructor V7 0x78B30 / V6 0x7A388 destroys its +0x68/+0x84 owned maps and +0xA8 vector, not the borrowed +0x64 pointer.
- TutorialStatus destructor V7 0x467F0 / V6 0x47B0C destroys its AnimationMap +0x90 before Texture +0x48. Therefore the owner Texture outlives all AnimationMap values that borrow its address.

**Next bounded task:** trace the Game/TutorialStatus construction and destruction/recreation paths for selector2, determine whether Game::createTexture can reload +0x48 on a live object or whether it is one-shot per Game lifetime, and check if any reset of AnimationMap occurs before TutorialStatus destructor. Preserve exact caller gates and do not infer lifecycle frequency from the number of static callers alone.

## Latest confirmed checkpoint — Game/TutorialStatus owner and selector-2 lifetime — 2026-12-10

Detailed ARMv6/ARMv7 trace is in docs/YAS_FORMAT_NOTES.md.

- TutorialStatus is embedded at Game +0x41E0, constructed by Game::GameC2 (V7 0x326DC; V6 0x337AC) and destroyed by Game::GameD2 (V7 alternative SjLj cleanup PCs 0x31FA0/0x31FBC; V6 0x33070/0x3308C).
- startTutorial stores selector2 (V7 0x39C38; V6 0x3AE40), calls GameStart(false), then GameSceneInit. GameSceneInit sets process2 (V7 0x38134; V6 0x392A0) and does not reconstruct TutorialStatus or clear AnimationMap. startTutorial then calls Game::createTexture (V7 0x39C68; V6 0x3AE70) before loadStageTexture.
- The separate updateIntroduction Game::createTexture call (V7 0x17614; V6 0x181E0) belongs to process0 after IntroductionText::isEnd; it is not the second call in normal tutorial startup because GameSceneInit already set process2.
- Game::createTexture's selector2 block loads Texture +0x00/+0x48 and writes text Textures +0xAC; it does not clear AnimationMap +0x90 or reset TutorialStatus counters.
- A hypothetical same-object re-entry would keep the +0x48 Texture object address stable while Texture::load disposes/reloads its GL name, so borrowed +0x64 pointers would still reference the member; this remains an inference absent runtime re-entry capture.

**Next bounded task:** trace the Game::startTutorial full flow after `loadStageTexture` and prove how it enters GameScene process2→3→4→6/9, and when first TutorialStatus::check may occur relative to createTexture. This determines if TutorialStatus's AnimationMap can be nonempty before any later creation path; retain mode gates and exact caller order.

## Latest confirmed checkpoint — Tutorial selector-2 flow and first TutorialStatus checks — 2026-12-10

Detailed ARMv6/ARMv7 trace is in docs/YAS_FORMAT_NOTES.md.

- Normal Tutorial selector2 startup follows process2→1→8→9 (not process2→3→4): startTutorial sets selector2 then GameStart/GameSceneInit process2/createTexture/loadStageTexture; updateFadeIn waits until Game +0xA890 increments beyond37, then sets process1 and calls RunStartScript (V7 0x173D8/0x173E4; V6 0x17F94/0x17FA0); updatePreEvent waits for EventText +0xBE0 then calls toStartAnimation (V7 0x175E0; V6 0x181A8); toStartAnimation calls RunStartScript only for selector1, starts YAS and sets process8 (V7 0x15210; V6 0x15CE8); updateStartAnimation completion sets process9 (V7 0x1706C; V6 0x17C0C).
- TutorialStatus::check has exactly three direct callsites per slice: slot0 after SetArmyMove in Game::troop (V7 0x22F54 / V6 0x23D58); slot1 in Game::longTap after sendHeadBase path (V7 0x2A730 / V6 0x2B634); slot2 after shield ItemEffect completion in Game::updateItemEffect process14 (V7 0x311F8 / V6 0x32274).
- Slot0 is reached from singleTapEnd's right-arrow troop(3) or selected destination-base troop route. Slot1 is a long-press head-base path; the native branch does not test sendHeadBase's return before check(1). Slot2 uses effect selector Game +0x47A4 ==5, then checks mode2 after process9 has been set.
- check() does not reset a counter if the AnimationMap already contains that slot key. If absent it resets +0x184+4*slot to zero. updateWait increments each nonnegative counter and creates the checkmark only once the incremented value >30 (31 updateWait invocations after reset).
- TutorialStatus::update is called only from process9 updateGamePlay and only for selector2 (V7 compare/branch/call 0x30DA0/0x30DA4/0x30DB0; V6 0x31DD0/0x31DD4/0x31DE0). Slot0/1 actions occur earlier in updateGamePlay, so may get their first increment in that same pass; slot2 begins ticking only when process9 resumes from the completed shield effect.

**Next bounded task:** trace the three slot-specific predicates in Game::troop and Game::longTap plus shield-effect state path into actual TutorialStatus checkmark map keys and YAS geometry/positions. Separate which exact gameplay condition causes each slot from the later 31-pass animation delay. Preserve numeric keys and do not assign player-facing text labels without localization-table evidence.

## Latest confirmed checkpoint — TutorialStatus slot predicates and checkmark geometry — 2026-12-10

Detailed ARM/data trace is in docs/YAS_FORMAT_NOTES.md.

- Slot0 check(0): Game::troop requires IsTroops and source BASE_DATA +0xA0 >0, calls SetArmyMove, then selector2 check (V7 0x22F54/V6 0x23D58). It is reached from singleTapEnd right-arrow troop(3) or chosen destination route.
- Slot1 check(1): Game::longTap validates the touched base/head-base path, calls sendHeadBase, then selector2 check (V7 0x2A730/V6 0x2B634). There is no branch on sendHeadBase return before the check.
- Slot2 check(2): process14 Game::updateItemEffect waits for shield effect completion, sets process9, closes effect, then for selector +0x47A4==5 and mode2 calls check(2) (V7 0x311F8/V6 0x32274). It starts ticking on the next process9 pass.
- check() looks in AnimationMap +0x90; if key exists it does not reset. If missing, it resets TutorialStatus +0x184+4*slot to zero. updateWait uses strict incremented_value>30; 31 calls after reset create the checkmark map entry and play SE20.
- Position arithmetic is x=71+26*slot, y=341.0; slot0=(71,341), slot1=(97,341), slot2=(123,341), V7 0xE6330–0xE6360, V6 0xE8170–0xE81A4.
- checkmark.yas actual metadata: 15 frames, tick1 each; six refs/frame; 11 records all using name slot1 checkmark.png. The records draw 8×8 patches at local cells (0,0),(0,8),(8,0),(8,8),(16,0) from source cells (8,8),(8,16),(16,8),(16,16),(24,8). Source PNG pixel semantics stay Open.

**Next bounded task:** trace the three gameplay trigger branches beyond the check calls into any event-message/script or other TutorialStatus side effect, and determine whether `check()` is purely a delayed visual acknowledgement or gates gameplay progression. Search callers/consumers of TutorialStatus::check, its counters and AnimationMap completion state in both slices; preserve a negative result if no gate exists.

## Latest confirmed checkpoint — TutorialStatus is visual-only; checkmarks persist — 2026-12-10

Detailed ARMv6/ARMv7 evidence is in docs/YAS_FORMAT_NOTES.md.

- TutorialStatus::check is void; it only finds a key in map +0x90 or resets the matching counter at +0x184. It does not write Game/Script state or return a condition. Three action callers do not branch on a result.
- updateWait only counts, plays SE20, creates the keyed checkmark Animation and starts it. TutorialStatus::update advances AnimationMap entries; draw() draws them. No isPlayEnd check, erase, clear or progression callback is present in those methods.
- play(0) starts animation with active +0x0C=1 and visible +0x14=1. At terminal playback mode0 stores final frame index and state +0x08=5, but leaves active/visible flags set. Animation::draw checks +0x0C/+0x14, not +0x08, so the final frame keeps drawing.
- AnimationMap keys remain until TutorialStatus destruction; subsequent check(slot) does not reset/replay an existing key. The 15-frame sequence is a one-shot visual acknowledgement, then a persistent final-frame marker.

**Confirmed conclusion:** TutorialStatus::check and the three checkmark slots do not gate gameplay progression or process transitions. They only provide delayed visual feedback and SE20. This is binary/control-flow evidence; live PNG artwork and device screenshot remain Open.

**Next bounded task:** trace the selector-2 TutorialStatus panel's lifetime across Game process 9 and all mode exit/re-entry paths; establish exactly when the persistent AnimationMap is destroyed and whether returning to Tutorial after leaving creates a new Game/TutorialStatus or can reuse the same marker map. Preserve object ownership evidence and do not infer reset behaviour from process changes alone.

## Latest confirmed checkpoint — TutorialStatus AnimationMap lifetime across scene changes — 2026-12-10

Detailed ARMv6/ARMv7 addresses in docs/YAS_FORMAT_NOTES.md.

- Internal process transitions and selector2 stage advancement retain the same Game/TutorialStatus object. `Game::updateResult` selector2 follows GameStart(false) → GameSceneInit → process0/IntroductionText on the same object (V7 0x38758/0x387A0/0x387B4/0x387C0; V6 0x39908/0x39950/0x39964/0x39970). No AnimationMap +0x90 clear occurs.
- GameOver result1/2 calls retryGameStart in place (V7 0x382B0; V6 0x39440); persistent checkmark entries survive retry. Result0 requests Manager scene1 (V7 setNextScene call 0x38288; V6 0x39418).
- Manager scene replacement: startChangeScene V7 0xE0218 / V6 0xE2018 resets and erases the old scene-map shared_ptr entry (V7 0xE02D0/0xE02DC; V6 0xE20D0/0xE20DC), then calls sceneFactory for the requested ID.
- sceneFactory case4 allocates 0xAC44 and calls Game constructor (V7 0xDF2EC/0xDF2F8/0xDF308; V6 0xE10B8/0xE10C4/0xE10D4). Manager::startTutorial requests scene4 and sets selector2 (V7 0xE0038–0xE004C; V6 0xE1E38–0xE1E4C). Re-entry produces a new Game and new TutorialStatus +0x41E0 with a fresh map/counters.
- TutorialStatus destructor destroys AnimationMap before shared Texture +0x48. Old marker map therefore dies with the old Game. Persistent checkmarks last for one Game/TutorialStatus lifetime.

**Next bounded task:** trace any Tutorial selector2 transition which leaves Game through a path other than GameOver result0/Manager scene1, particularly Result selector branch and menu/return handlers. Confirm all direct Manager::setNextScene callsites from Game and identify whether any leave and later re-enter without object reconstruction. Keep retry and internal GameStart paths separate; do not assume every mode switch replaces Game unless setNextScene is actually called.

## Latest confirmed checkpoint — complete direct Game-to-Manager scene-exit census — 2026-12-10

Fresh disassembly of the original archive confirms 18 direct `Manager::setNextScene(int)` references in each ARM slice, four inside `Scene::Game`. The newly established Tutorial selector-2 exit is `Game::updateFadeOut`: V7 callsite 0x34E24, V6 0x35F14; it follows `endEventScene`, requires Game +0xA850 == Game +0xA7E8, then selector +0xA7E4==2 and requests scene1 after updating SaveData::Mode. This is separate from GameOver result0 (V7 0x38288 / V6 0x39418). The remaining Game callers are `toEndEpilogueMode` (selector3; V7 0x17978 / V6 0x18570) and `updateResult` (selector1→scene2; V7 0x3872C / V6 0x398DC). ARMv6/ARMv7 gates agree. Full census and negative boundaries are in docs/YAS_FORMAT_NOTES.md.

**Parked reverse-engineering task:** trace non-Game Manager::setNextScene callers and menu/return destinations only if a concrete implementation issue later requires it. This is no longer the active task.

## Current handoff — implementation-first, 2026-12-10

The active workstream is implementation. Do not continue broad ARM/YAS audits or add research branches.

**Latest verified checkpoints:**
- MapState navigation/GetChain layer: `510a2d6e3ac8a8e008f77916624fd055f83d7603`, CI #1322 success.
- Directional reservations and army route operations: `e5e8141bcc2ecc384ce4cbb0a3a8a29d5ee465fe`, CI #1326 success.
- Minimal MapRouteRuntime: `4238218eace87c9d286031352a31314fceca7154`, CI #1327 success.
- Mutable base type/owner runtime: `07d4f0133efeceafee70a23b78f34c3a5fb735a1`, CI #1328 success.
- STATE_DATA counter index 3 and runtime passability helpers: `bf25ee4ecc0e08735d9562cf1ef2e7a943d880b4`, CI #1330 success.
- ARMY_DATA +0x1C progress/Hold gate: `b03e6892b0acebe54eef3b039bdca9b16b6d452f`, CI #1331 success.

**Latest verified implementation increment:** the army progress value preserves the raw +0x20 end threshold and +0x24 segment span, including constructor defaults 0 and 1, plus raw route-threshold set/restore APIs. Commit `02fdf866a8a1a747697a1676fbd2370c5d8bf608` is on `main`; CI #1332 completed successfully in both `python-tests` and `native-progression-tests`. Route interpolation and exact segment-boundary selection remain unimplemented.

**Delivered:** owned Free Map loader and MapState; numeric neighbor/GetChain/passability; runtime directional reservations; army route reserve/arrival/carry operations; owning MapRouteRuntime; mutable base type/owner; explicit 4 × 8 STATE_DATA base-type counters for rule 1; army progress + Hold gating; raw route thresholds +0x20/+0x24.

**Next bounded implementation task:** keep implementing from the recorded army path contract, beginning with a pure segment-selection projection only after the existing note's equality/boundary semantics are explicit. Do not invent strict versus inclusive comparisons or implement point interpolation prematurely.

That historical checkpoint quoted an approximately 70% working estimate; it was not a project-owner-approved freeze and is superseded by the current assessment in `docs/RESEARCH_STATUS.md`. Implementation progress is measured by code, tests and integrated behavior, not by adding reverse-engineering topics.


## Implementation checkpoint — complete ARMY_DATA runtime record — 2026-12-10

Added a full fourteen-word signed value projection to `ArmyRouteState`. Native constructor defaults and raw import/export use explicit native word order rather than compiler struct layout. The implementation preserves inactive-slot trailing values, models ArmyInit's partial +0x00/+0x04/+0x08 reset, exposes +0x28 event accessors and a checked +0x34 0..3 presentation selector, and retains +0x2C/+0x30 as raw words.

Successful reserve=true route setup applies documented SetArmyMove writes (+0x10/+0x14, +0x28=-1, +0x2C=-1, +0x30=0, +0x1C=0 and initial +0x34=owner). +0x18 remains caller-supplied GetChain output; +0x20/+0x24 remain supplied native geometry results. Tests cover record defaults, round-trip, partial ArmyInit, route resets and MapRouteRuntime integration.

**Completed in this checkpoint:** MapRouteRuntime now exposes explicit caller inputs for +0x18 GetChain, +0x28 army-event value and +0x34 movement-visual state. Exact GetArmyPath equality/boundary semantics and geometry-derived +0x34 transitions remain Open; do not infer them.\n\n**Completed in this checkpoint:** `relayArmyRouteSegment` / `MapRouteRuntime::continueArmyRouteSegment` now validate the saved target, release only this army's current reservation, then promote +0x14 to +0x0C. General `completeRouteSegment` remains release-only. Failed release or invalid target does not advance source. The next direction/chain is still caller-supplied.

**Completed:** `startArmyRouteSegmentWithoutReservation` and `MapRouteRuntime::startUnreservedRouteSegment` now implement the common route-record setup for `SetArmyMove(..., reserve=false)`. It validates source/direction/neighbor/owner; updates +0x10/+0x14, +0x28/+0x2C/+0x30, +0x1C and initial +0x34; preserves caller-supplied +0x18/+0x20/+0x24; and leaves all reservation words unchanged. The reserve-only `EventCheck` branch is omitted.

**Completed:** `BaseDispatchRuntime` now owns all five words of BASE_DATA +0x8C..+0xB0 per base. `commitArmyDispatchAccounting` applies the explicit reserve=true SetArmyMove post-branch writes (subtract army +0x08 from +0x8C+4*owner and zero +0xA0+4*owner); reserve=false never invokes it. The fifth slot is preserved without inventing neutral-send behavior.

**Next bounded implementation task:** model the five ordinary BASE_DATA soldier-count words (+0x08..+0x18) and the documented `AddSoldier` update that applies the same old/new soldier delta to +0x8C. Keep initial soldier values explicit unless their seed source is already modeled; preserve slot five as raw state.


## Verified checkpoint — complete ARMY_DATA runtime record — 2026-12-10

- Implementation commit: `8c49beb9044b72f43d3f6c2bbdac68a95e0bd80e`.
- Test-fixture correction: `42fc11185962bda79c35f61c1a3a92cfa0ba758d` (removed the stale duplicate function body that caused CI #1334's compile failure).
- Verified `main`: `42fc11185962bda79c35f61c1a3a92cfa0ba758d`.
- CI run #1335: `native-progression-tests` SUCCESS; `python-tests` SUCCESS.

The next route-lifecycle increment is a separate source-base transition after reservation release for the native continue/relay branch. Merge/stop/battle branches must remain caller-selected and must not advance automatically.


## Implementation checkpoint — explicit army relay transition — 2026-12-10

Added `relayArmyRouteSegment` and `MapRouteRuntime::continueArmyRouteSegment`. This is a distinct continue/relay outcome: validate +0x14, release the current owner bit from the original +0x0C/+0x10 reservation, then promote +0x14 to +0x0C. The generic `completeRouteSegment` remains release-only for non-relay outcomes. Invalid targets and missing reservations leave the current source unchanged. The next direction and chain remain caller inputs.

Direct tests cover successful promotion, owner-bit isolation, invalid target, missing reservation, and MapRouteRuntime integration. The next narrow implementation item is the documented non-reserving SetArmyMove path.


## Verified checkpoint — explicit relay transition and idempotent release — 2026-12-10

- Relay implementation: `2fc993086125957302cedb8a21674425cd0b3333`.
- Semantic/test correction: `50d378c83b77924595993f0ce618a5056d238737`; wired idempotent-release test: `19d58a472a53e59306190ee54662534a50627ab0`.
- Current verified `main`: `19d58a472a53e59306190ee54662534a50627ab0`.
- CI #1339: both `native-progression-tests` and `python-tests` SUCCESS.
- CI #1337 initially failed because the new test incorrectly expected an already-clear owner bit to make release fail. `DirectionReservationMasks::release` validates indices and performs an unconditional bit clear; absence of the bit is not an error. The test and docs now encode this idempotent behavior.

The relay-only API validates target/route fields, applies the idempotent release, and promotes the saved target to source after a valid release call. Generic completion remains release-only. Next: implement the common SetArmyMove route initialization when `reserve=false`, without setting reservation bits or running the reserve-only EventCheck branch.


## Implementation checkpoint — non-reserving SetArmyMove path — 2026-12-10

Added `startArmyRouteSegmentWithoutReservation` and `MapRouteRuntime::startUnreservedRouteSegment`. This implements the common ARMY_DATA route record setup for `SetArmyMove(..., reserve=false)`: validated link and owner, direction/target, +0x28/+0x2C/+0x30 reset, progress +0x1C=0 and initial visual selector +0x34=owner. Caller inputs +0x18/+0x20/+0x24 remain preserved. The reservation-mask and EventCheck branch is absent; the complete reservation table is tested unchanged.

The code uses shared validation/common-write helpers with the reserve=true path. Tests cover unchanged unrelated reservation bits and atomic no-link rejection. Dispatch pool writes at BASE_DATA +0x8C/+0xA0 remain a separate projection.


## Implementation checkpoint — BASE_DATA dispatch runtime — 2026-12-10

Added `BaseDispatchRuntime` with the complete five-word +0x8C dispatch pool and five-word +0xA0 pending-send arrays for all 100 bases. Both arrays default to zero. The fifth word remains preserved; army commit accepts faction owners 0..3.

Added `commitArmyDispatchAccounting` and the MapRouteRuntime read/write/commit API. The explicit reserve=true commit subtracts ARMY_DATA +0x08 from the matching source/owner dispatch pool and clears that pending-send word. It is not automatic and is not invoked by reserve=false setup. The helper uses explicit 32-bit word subtraction, avoiding signed-overflow UB without adding a clamp or availability check.

Tests cover zero defaults, all five words, owner/base isolation, invalid indices, 32-bit wrap and MapRouteRuntime integration. The workflow now builds a dedicated `test_base_dispatch_runtime` executable.


## Implementation checkpoint — BASE_DATA soldier slots and AddSoldier post-cap update — 2026-12-10

Added the five BASE_DATA soldier-count words to `BaseRuntimeState`: slots 0..3 initialize to zero, slot 4 initializes from the map input's unsigned neutral-soldier byte 2. Added checked raw slot access and `MapRouteRuntime::applyAddSoldierFinalCount`, which accepts an already-computed post-cap count, writes slot 0..3, and applies the same `final - previous` delta to the corresponding +0x8C dispatch pool. Owner -1 is a no-op and does not modify neutral slot 4; +0xA0 pending-send remains unchanged.

The native 999 cap and Sally Base adjustment remain unimplemented; this is explicitly a post-cap state projection, not a full AddSoldier replacement. Tests cover seed values, delta increase/decrease, pending-send preservation, and neutral/invalid-owner cases.

**Completed:** `MapRouteRuntime::mergeArmyIntoTargetBase(slot)` now implements the caller-selected ArmyArrival merge/stop data writes: after the caller releases the original route, it adds army +0x08 to target +0x14's owner soldier slot and +0x8C dispatch pool. It leaves +0xA0, the route fields and the ARMY_DATA allocation untouched; battle/relay selection and ArmyInit remain separate.

**Completed:** `MapRouteRuntime::handoffArmyToBattle(slot)` implements the selected SetBattle data handoff after caller-selected route release. It applies the target +0x1C attacker marker, writes army +0x08 into the attacker soldier slot, clears target +0x20, and debits target +0x8C. Same-owner returns without mutation. Animation, DamageCalculate and ArmyInit are separate.

**Completed:** `MapRouteRuntime::applyArmyInitPartialReset(slot)` exposes the proven partial ArmyInit write: +0x00=-1, +0x04=-1, +0x08=0. It deliberately preserves +0x0C..+0x34 and does not clear reservation masks or the external Game +0xA800 scalar. It remains caller-triggered after the required lifecycle step; SetBattle/merge do not invoke it automatically.

**Completed:** `MapRouteRuntime::cancelPendingArmySend(selectedBase,state,armySlot)` models the explicit cancelArmy rollback: restore soldier slot from +0x8C pool, clear +0xA0 pending amount, then apply only the three-word ArmyInit reset to the supplied row. Selection is explicit; Game +0xA620/+0xA698/+0xABB8 remain outside this runtime.

**Completed:** `applyTouchGaugeSelection(selectedBase,activeState,armySlot,requested)` now implements the integer partition after UI selection: clamp to zero and dispatch pool, reserve one on an active-owned base when pool is nonzero, write pending +0xA0 and army +0x08, and store pool-minus-selection in the garrison slot. Dispatch pool is unchanged; UI hit-testing and Game globals remain caller inputs.

**Completed:** `commitSelectedArmySend(slot,direction,routeAuthorization)` now composes the caller-authorized manual send: require positive pending +0xA0, issue the reserve=true route, then debit +0x8C by army +0x08 and clear +0xA0. Failure before commit leaves pool/pending unchanged. The caller supplies IsTroops/route authorization; EventCheck and Game Sally flag are not executed here, and +0xABB8 remains untouched.

**Completed:** `SallyModeRuntimeState` now stores the five Game scalars as optional raw values (+0xA620/+0xA698/+0xA7E8/+0xABB8/+0xABBC). Manual send/cancel clear only +0xA698 and preserve stale +0xABB8. Teleporter transfer copies +0xABB8 to +0xABBC, sets +0xABB8=-1 and clears +0xA698; arrival clears +0xABBC. Uninitialized fields stay unknown.

**Completed:** `commitSelectedSallyArmySend` and `cancelPendingSallyArmySend` now accept `SallyModeRuntimeState&`. Both require a known active +0xA698 flag and clear it only after the underlying send or rollback succeeds. Failure leaves mode active. Neither resets +0xABB8; Teleporter transfer/arrival remains separate.

**Completed:** `SallyModeRuntimeState::isSallyBase(candidateBase,baseOwnerState,baseOwnerTeam,activeStateTeam)` implements the four confirmed conditions using explicit owner/team inputs: active +0xA698, owner != -1, teamIndex equality, and candidate == +0xA620. It requires known active state +0xA7E8 but does not read STATE_DATA or compare owner IDs.

**Completed:** `MapRouteRuntime::handoffSallySelectedBaseToBattle` connects `IsSallyBase` to the Sally-only `SetBaseUser` branch after the common BASE_DATA owner write. It requires a pre-existing owner, a true team/selection guard, and the known provisional army slot; it writes ARMY_DATA +0x14, reuses SetBattle's data writes, and clears +0xA698 after both successful and same-owner returns. Ordinary ownership changes and non-Sally SetBattle callers remain separate.


## Implementation checkpoint — ArmyArrival merge/stop data path — 2026-12-10

Added `MapRouteRuntime::mergeArmyIntoTargetBase(slot)` as an explicit merge-only operation. After caller-selected release of the completed source/direction reservation, it adds army +0x08 to the target +0x14 soldier slot selected by owner +0x00 and adds the same amount to the target's +0x8C dispatch-pool slot. It leaves pending-send +0xA0, all army route fields, and the army allocation untouched. It does not choose between merge, relay, and battle.

Tests cover successful owner-scoped merge, independent other-owner/source slots, pending-send preservation, invalid target and invalid owner atomic rejection. This increment does not implement SetBattle, battle animations/damage rounds, or ArmyInit.


## Implementation checkpoint — SetBattle handoff data writes — 2026-12-10

Added `MapRouteRuntime::handoffArmyToBattle(slot)` as an explicit battle-only outcome. After caller-selected release of the incoming route, it checks the target and owner; same-owner returns without mutation. For a hostile branch, it stores the attacker at target +0x1C, replaces the attacker's target soldier slot with army +0x08, clears target +0x20, and subtracts army +0x08 from target +0x8C. Pending-send +0xA0 remains unchanged.

The runtime records +0x1C/+0x20 as values populated by the explicit SetBattle call, rather than inventing constructor defaults. Tests cover success, same-owner no-op, invalid state/target, dispatch accounting, pending preservation, and separation from route release/ArmyInit. Battle animation and damage rounds remain unimplemented.


## Implementation checkpoint — explicit partial ArmyInit — 2026-12-10

Added `MapRouteRuntime::applyArmyInitPartialReset(slot)` to expose the native ArmyInit write already modeled by `ArmyRouteState`. The operation changes only +0x00=-1, +0x04=-1 and +0x08=0. Tests assert all trailing words +0x0C..+0x34 survive, including progress and thresholds, and that unconfigured/out-of-range slots are rejected.

The external Game +0xA800 match-clear is not modeled because MapRouteRuntime does not own that scalar. No route reservation, target battle marker, or map state is changed by this ArmyInit projection.


## Implementation checkpoint — explicit cancelArmy pending-send rollback — 2026-12-10

Added `MapRouteRuntime::cancelPendingArmySend(selectedBase,state,armySlot)`. It restores the selected soldier slot from the corresponding dispatch-pool value, clears the matching pending-send amount, and then invokes the explicit partial ArmyInit on the supplied army row. The dispatch pool itself is preserved. Tests verify other state slots are untouched, all trailing ARMY_DATA words survive partial reset, and invalid inputs do not mutate garrison/pool/pending/army state.

The base, faction state and provisional row are explicit inputs; no Game/UI globals are inferred. Game +0xA698 and +0xABB8 remain outside this component.


## Implementation checkpoint — touchGauge integer partition — 2026-12-10

Added `MapRouteRuntime::applyTouchGaugeSelection` for the post-UI integer selection. It clamps to [0,pool], or [0,pool-1] when the selected base belongs to the active state and pool is nonzero. It writes the selection to ARMY_DATA +0x08 and BASE_DATA +0xA0, writes pool-selection to the faction soldier slot, and leaves dispatch pool +0x8C unchanged.

The active state, selected base, provisional army slot and requested amount are explicit inputs. UI hit-testing, gauge rendering and Game globals are not modeled. Tests cover owned-base leave-one, full-pool send from another owner's base, negative selection, empty pool and atomic invalid-input rejection.


## Implementation checkpoint — manual troop(direction) send commit — 2026-12-10

Added `commitSelectedArmySend(slot,direction,routeAuthorization)`. It consumes an explicit caller-supplied route authorization, requires positive pending +0xA0, issues the reserve=true route segment, and only then subtracts army +0x08 from the source +0x8C pool and clears +0xA0. Blocked/no-pending/route-failure paths do not debit the pool or clear pending state.

The code does not execute IsTroops/union/passability, the native EventCheck callback, or Game +0xA698 clear. It does not clear stale +0xABB8. These remain separate Game/UI behavior. Tests cover success, authorization rejection, zero pending, route failure and state preservation.


## Implementation checkpoint — explicit Sally Mode Game scalars — 2026-12-10

Added `SallyModeRuntimeState` as a separate optional-value projection for Game +0xA620, +0xA698, +0xA7E8, +0xABB8 and +0xABBC. The mode flag is an unsigned byte; the remaining indices are signed 32-bit values. No constructor defaults are inferred.

Manual send and cancel clear only +0xA698, retaining stale +0xABB8. Teleporter handoff copies +0xABB8 to +0xABBC, sets +0xABB8=-1 and clears +0xA698; arrival clears +0xABBC. A dedicated strict-warning C++17 CI target covers the known transitions and absent/unknown state. The Game scalar projection remains separate from MapRouteRuntime.


## Sally-mode send/cancel wrapper integration — 2026-12-10

Added explicit wrappers `commitSelectedSallyArmySend` and `cancelPendingSallyArmySend` accepting `SallyModeRuntimeState&`. They require a known active mode byte. Each delegates to the existing tested operation and clears +0xA698 only after success. Denied/failed/no-pending paths do not clear mode. The provisional +0xABB8 value is deliberately preserved, including as stale after send or cancel.

The Teleporter handoff/arrival methods are not implicitly invoked by these wrappers. MapRouteRuntime does not own or infer selected base, active state or other Game globals.


## Implementation checkpoint — explicit IsSallyBase predicate — 2026-12-10

Added `SallyModeRuntimeState::isSallyBase` with explicit arguments for candidate base, its owner state index, base-owner teamIndex and active-state teamIndex. It checks active +0xA698, non-neutral owner, teamIndex equality, and selected-base match +0xA620. The active state index +0xA7E8 must be known, but no Game or STATE_DATA global is read implicitly.

Tests prove that two different owners on the same team satisfy the predicate, different teams do not, and inactive/unknown/neutral/selection-mismatch inputs fail.


## Implementation checkpoint — Sally-selected SetBaseUser battle handoff — 2026-12-10

Added `MapRouteRuntime::handoffSallySelectedBaseToBattle` as a narrow projection of the native Sally branch after SetBaseUser has already written the new BASE_DATA owner. The caller supplies the pre-transition owner plus the teamIndex values for the post-write base owner and active state. The wrapper requires a non-neutral previous owner and a successful IsSallyBase guard, resolves the provisional slot through +0xABB8, writes the changed base to ARMY_DATA +0x14, and then invokes the existing SetBattle data projection.

The native cleanup order is preserved: +0xA698 is cleared after SetBattle, including its same-owner/no-battle return, while +0xABB8 remains untouched. Guard and input failures leave the Sally flag and battle state unchanged. This branch is separate from ArmyArrival and does not release a route reservation.

Four integration test groups cover a same-team/different-owner handoff, nonmatching/neutral/no-previous-owner guards, same-owner cleanup, and invalid provisional indices. CI #1353 completed successfully in both Python and native C++ jobs. Verified `main` SHA: `221b161312a815cee9aa306a89a3f2f1044b6994`.

**Completed:** `MapRouteRuntime::setBaseUserOwnerTransition` now models the common SetBaseUser counter/owner sequence for an occupied base with a valid raw type. It increments the new owner's type counter, writes BASE_DATA +0x04, then decrements the previous owner's counter unless it is -1. Same-owner calls preserve the native increment/write/decrement order and net counter; invalid values are rejected before mutation.

**Completed:** the common SetBaseUser transition now resets BASE_DATA +0x30 to zero for each occupied record and resets +0x24 only when raw base type is 5. Both are represented as optional runtime values so initial words absent from MapState are not guessed. The writes occur before type-counter and owner writes.

**Next bounded implementation task:** preserve the native ordering around the Sally handoff and old-owner counter decrement. Add a staged/combined SetBaseUser API so the order is: per-base reset, new-owner counter increment, BASE_DATA owner write, conditional Sally IsSallyBase → SetBattle → +0xA698 clear, then old-owner counter decrement. Keep the existing raw/caller-selected helpers available for isolated tests; do not merge EventCheck/PopupSetIn, Cannon scans, head-base/Field HQ, army-speed or BGM into this stage.


## Implementation checkpoint — common SetBaseUser owner/type-counter transition — 2026-12-10

Added `MapRouteRuntime::setBaseUserOwnerTransition` for the common native ownership bookkeeping. It validates the base, raw type 0..7, new owner 0..3 and previous owner (-1 or 0..3); then increments the new owner's counter, writes BASE_DATA +0x04, and decrements the old owner's counter unless neutral. Same-owner calls preserve the native ordered writes and leave the count unchanged. Invalid inputs are rejected before mutation.

Three integration test groups cover ordinary transfer, neutral capture, same-owner behavior and invalid-input atomicity. Direct owner/type setters remain raw; type-counter updates occur only through this explicit transition. The unrelated SetBaseUser event and cleanup side effects are not included.

**Next bounded implementation task:** add the directly documented per-base cleanup writes: BASE_DATA +0x30 Shield timer to zero on the common occupied-base path, and BASE_DATA +0x24 to zero only for raw type 5. Do not combine Cannon target scans, head-base/Field HQ, army-speed, BGM, EventCheck/PopupSetIn, or Sally handoff into that field-reset increment.


**CI correction note — runs #1354–#1356:** #1354 compiled the native MapRouteRuntime target but failed its new neutral-capture assertion because the fixture already contained another state-2 type-4 base; the expected count was corrected from 1 to 2. A transient tree-construction mistake caused #1355 to run against an incomplete intermediate commit; the full tree was restored in #1356. The restored commit passed both Python and native C++ jobs, including `[PASS] 38 MapRouteRuntime test groups`.


## Implementation checkpoint — SetBaseUser Fort/Shield reset fields — 2026-12-10

Added optional runtime values for BASE_DATA +0x24 and +0x30 without guessing their initial contents. The common SetBaseUser operation now writes +0x24=0 only for raw type 5 and +0x30=0 for every occupied record, before updating STATE_DATA type counters and BASE_DATA owner. Tests cover a Fort and a non-Fort base, including the absence of an unsupported +0x24 write for other types.

**Completed:** `MapRouteRuntime::setBaseUserOwnerTransitionWithSally` preserves the full native ordering around the Sally handoff: per-base reset, new-owner counter increment, BASE_DATA owner write, conditional IsSallyBase/SetBattle/+0xA698 clear, then previous-owner counter decrement. The Sally branch result is returned separately; a declined guard does not cancel common ownership transfer.

**Completed:** `MapRouteRuntime::clearPreviousOwnerFieldHqIfTargeted` clears the previous owner's STATE_DATA +0x10 to -1 and +0x3C[8] to zero only when +0x10 equals the changed base. It mutates only caller-supplied references to those two fields; nonmatches and invalid/neutral previous-owner inputs are no-ops.

**Completed:** `MapRouteRuntime::makePreviousOwnerSetNewHeadRequest` returns the confirmed `SetNewHead(previousOwner,changedBase)` request only when the previous owner exists, the changed base is occupied, and the prior owner's supplied STATE_DATA +0x04 equals the changed base. It does not choose or write the replacement base.

**Completed:** `MapRouteRuntime::collectSetBaseUserArmySpeedRefreshRequests` scans at most 30 ARMY_DATA rows for raw type 2, selecting rows with owner +0x00 != -1, progress +0x1C >= 0, and owner equal to the new or previous owner. Each result requests `SetArmySpeed(index,false)`; collection is read-only.

**Active bounded implementation task:** the ARMv6/ARMv7 integer-update parity is now recorded in `docs/ARMY_DATA_NOTES.md`: both paths use `R=trunc((31200+400D)/192)`, `L=max(3,trunc(100R/V))`, false-branch progress scaling via low32 `oldProgress*L / old+0x20`, and `+0x24=max(1,trunc(39L/(D+78)))`. Next resolve only the geometry input `D`: verify `GetBasePoint(index,false)` return representation, direction/chain lookup table offsets and map coordinate source against the existing port data. Do not implement the formula until `D` is reproducible and zero-divisor behavior is explicit; portable code must return an error for zero divisors rather than invoke undefined division.


## Ordered SetBaseUser Sally composition — 2026-12-10

Added `MapRouteRuntime::setBaseUserOwnerTransitionWithSally`, using a shared begin/finish implementation so the native sequence is explicit: per-base Fort/Shield resets, increment the new owner's type counter, write BASE_DATA +0x04, run the Sally IsSallyBase/SetBattle/+0xA698 branch when a previous owner exists, and only then decrement the old owner's type counter. The return value separates common ownership success from the optional Sally branch status. A false/inactive Sally guard still permits the common owner transition to finish.

One new integration group verifies a successful Sally handoff within the combined path, the new base owner at SetBattle, the preserved provisional army index, and the old-owner counter decrement. The previous no-Sally helper and standalone Sally handoff remain available for focused tests.


## Implementation checkpoint — previous-owner Field HQ cleanup — 2026-12-10

Added `clearPreviousOwnerFieldHqIfTargeted` as a narrow projection of the native SetBaseUser Field HQ cleanup. It takes explicit references to previous-owner STATE_DATA +0x10 and +0x3C[8], changes them to -1 and 0 only when the target base matches the ownership transition, and leaves mismatches, invalid inputs and other StateData slots unchanged. One integration test group covers match, mismatch, neutral/invalid owner and invalid base cases.


## Implementation checkpoint — previous-owner main head-base request — 2026-12-10

Added `makePreviousOwnerSetNewHeadRequest` as a caller-driven projection of the native SetBaseUser callsite. It produces `SetNewHead(previousOwner,changedBase)` only when the previous owner is valid, the changed base is occupied, and the supplied old STATE_DATA +0x04 equals that base. No replacement selection or STATE_DATA write is inferred. One integration test group covers the match and all no-request guards.


## Implementation checkpoint — raw-type-2 army-speed refresh candidates — 2026-12-10

Added the native 30-row ARMY_DATA scan as `collectSetBaseUserArmySpeedRefreshRequests`. For a raw-type-2 changed base, it returns configured rows with owner +0x00 other than -1, movement progress +0x1C nonnegative, and owner matching either the new or previous owner. Results explicitly set `resetRoute=false` to represent `SetArmySpeed(index,false)`. The fixed-capacity result preserves native row order and avoids allocation. The collector does not invoke the speed routine or mutate progress/route data.

Two integration test groups cover both owner sides, inactive/empty/nonmatching rows, the 30-record cap, neutral previous owner, invalid state inputs, non-type-2 guard and read-only behavior.


**CI correction note — run #1361:** the raw-type-2 candidate implementation compiled, and the first candidate-selection test passed. The second test initially configured two army slots but left their native default progress at -1, then expected an active row. The fixture now explicitly restores progress 0 for the new-owner row and positive progress for the other-owner row, so the previous-owner=-1 assertion exercises the owner filter rather than an inactive record.


## SetArmySpeed formula checkpoint — ARMv7 first pass — 2026-12-10

The original archive hash is verified. ARMv7 `SetArmySpeed(int,bool)` begins at `0x21964`. The current confirmed instruction-level facts are in `docs/ARMY_DATA_NOTES.md`; no speed/progress formula has been implemented. Resume with the matching ARMv6 function body at `0x2275C`, then compare the false/new-route branches before deciding whether the formula is fully proven.


## SetArmySpeed integer formula checkpoint — ARMv6/ARMv7 parity — 2026-12-10

The full integer update sequence is now recorded in `docs/ARMY_DATA_NOTES.md`. Both architectures agree on the minimum new +0x20 limit of 3, signed-truncating integer division, 32-bit low-word progress multiplication on the false branch, and the +0x24 result clamped to at least 1. Native zero-divisor cases are explicitly noted; no runtime approximation is implemented.

**Completed:** `army_movement_speed.hpp` implements exact matrix-derived route distance and SetArmySpeed's ARMv6/ARMv7 integer formula; `MapRouteRuntime::updateArmySpeed` derives GetUpParam(owner,2) from current ownership and accepts STATE_DATA +0x3C[0] explicitly.

**Active bounded implementation task:** connect the native raw-type-2 SetBaseUser loop. The disassembly places it after owner/Sally handling, old-owner counter debit, SetNewHead and Field HQ cleanup. It scans ARMY_DATA rows 0..29 and calls `SetArmySpeed(i,false)` for occupied rows with +0x1C >= 0 and owner=new or previous. Preserve per-owner +0x3C[0] timer inputs and row order; do not combine the subsequent BGM, Cannon or event/popup side effects.


**CI correction note — run #1365:** the first native compile found that the insertion boundary before the existing ArmyArrival test had dropped its opening brace. The SetArmySpeed implementation/header compiled; this is a test-source syntax fix. The boundary is restored before re-running the native suite.


## SetArmySpeed geometry and integer implementation — 2026-12-10

The original archive has been revalidated against the recorded SHA-256. ARMv6/ARMv7 geometry and integer-update parity are recorded in `docs/ARMY_DATA_NOTES.md`; implementation is in `core/game/army_movement_speed.hpp`. `MapRouteRuntime::updateArmySpeed` derives GetUpParam(owner,2) from current BASE_DATA ownership and receives STATE_DATA +0x3C[0] explicitly. True/false behavior, low-word MUL and zero/overflow division safety are covered by four integration groups.

### Native SetBaseUser order for the raw-type-2 loop

Both ARMv6 and ARMv7 place the raw-type-2 scan after: new-owner type counter increment, BASE_DATA +0x04 write, optional Sally IsSallyBase/SetBattle/+0xA698 clear, previous-owner counter decrement, conditional SetNewHead, and previous-owner Field HQ target/timer cleanup. The type-2 branch then scans the native 30 ARMY_DATA records in slot order and calls SetArmySpeed(slot,false) only for rows with +0x00 != -1, +0x1C >= 0, and owner equal to the new or previous owner.

**Completed:** `MapRouteRuntime::applySetBaseUserArmySpeedRefreshes` applies the proven raw-type-2 candidate list in native slot order using each army owner's explicit STATE_DATA +0x3C[0] timer and `updateArmySpeed(slot,timer,false)`. It treats non-type-2 bases as a successful no-op and reports the first per-army failure while preserving prior row updates, matching sequential native calls.


**CI correction note — run #1367:** the new type-2 loop test used `armyRecordRawWords()` as if it returned a bare array. Its API returns `optional<array<14>>`; the assertions now first require both records to exist and dereference the optionals before indexing. Runtime algorithm is unchanged.


## Implementation checkpoint — SetBaseUser raw-type-2 army-speed loop applied — 2026-12-10

Added `applySetBaseUserArmySpeedRefreshes` to apply the already-proven candidate list in native slot order. It reads the timer input for each army's owner, invokes the exact SetArmySpeed(false) projection, reports request/applied counts and stops on the first invalid row. Non-type-2 bases skip successfully. CI #1368 passed with 50 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.

**Completed:** both raw-type-4 Cannon cleanup passes are implemented in `applySetBaseUserCannonTargetCleanup`, with optional +0x28 values and explicit STATE_DATA team inputs. They clear only matching targets that have become friendly, with validation before mutation.

**Completed:** `MapRouteRuntime::requestSetBaseUserBgm` now mirrors the native post-ArmySpeed BGM branch, including old/new owner and Game +0xA7E4 skip guards, GetBaseNum/GetBaseTotal/IsUnion semantics, entered-state mask and strict thresholds returning track 3, 4 or 5. It returns a request only; it does not play audio.

**Confirmed in this checkpoint:** `updateSortedBaseData` walks all 100 BASE_DATA rows, builds 8-byte `{ownerStateIndex, baseIndex}` records from BASE_DATA +0x04, sorts by signed owner ascending only, and writes the sorted base indices to Game +0xA408. ARMv6/ARMv7 bodies and the final SetBaseUser callsite agree; detailed addresses and the exact read/write set are in `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`.

**Completed:** the paired ARMv6/ARMv7 sorting helper and all readers of Game +0xA408 are identified. The comparator and full introsort/insertion/heap-fallback path are sufficiently decoded to reproduce equal-key permutation exactly. Drawing and BaseUser consumers preserve sorted traversal order, so tie compatibility matters.

**Completed:** `SortedBaseData` and `MapRouteRuntime::updateSortedBaseData()` now build all 100 raw `{owner,index}` records and reproduce the ARMv6/ARMv7 introsort and heap fallback without host `std::sort`. The accessor exposes the Game +0xA408-compatible 100-index array. Construction initializes it; owner writes leave it unchanged until the explicit native refresh callsite.

Four native test groups cover the all-equal owner golden permutation, owner-transfer refresh timing, inclusion of vacant rows by their raw owner word, and exact duplicate-key heap fallback order.

**Completed:** all four original Game +0xA408 readers preserve array traversal order, but the portable repository contains no draw/render module and no BaseUser UI/vector consumer. `MapRouteRuntime::sortedBaseIndices()` is therefore the correct read-only adapter boundary; no placeholder renderer/UI was added.

**Next bounded implementation task:** expose the difference-only pre-owner callback sequence as a portable request: when BASE_DATA +0x04 differs from the requested owner, request `EventCheck(4,5,newOwner,0)`, then request `PopupSetIn(baseIndex,baseType,newOwner)` only for raw types 1..6. Keep these callbacks external and read-only; ensure the request is prepared before Cannon cleanup and before the owner/count write. Do not execute UI/audio/script callbacks in the portable core.


**CI correction note — run #1369:** Cannon tests attempted to mutate target words through the read-only `baseRuntime()` accessor. Added the explicit `MapRouteRuntime::setBaseCannonTargetIndex28` wrapper and changed fixtures to use it; the target cleanup algorithm remains unchanged.


**CI correction note — run #1371:** one Cannon fixture explicitly called the setter with target `-1`, then incorrectly asserted that the optional remained unknown. The expected value is now `optional<int32_t>{-1}`; `nullopt` remains reserved for an unmodeled initial target.


## Implementation checkpoint — SetBaseUser BGM selection — 2026-12-10

Added `requestSetBaseUserBgm` as a pure projection of the native BGM decision after the raw-type-2 ArmySpeed loop. It uses GetBaseNum as the wrapping sum of all eight type counters, GetBaseTotal as the number of occupied BASE_DATA type words, and IsUnion as the native team-index equality check with identical-state exclusion. The Game +0xA7E4==2 and unchanged-owner guards are preserved. The method returns BGM 3, 4 or 5 and does not call an audio manager.

Four integration groups cover the dominant active state (4), large entered non-union group (5), strict threshold equality (3), and skip guards.


## Implementation checkpoint — SetBaseUser BGM branch — 2026-12-10

CI #1373 passed both Python and native jobs for main commit `dd17e6cce241881da182c949a7c9f4b98325b6fb`. Native output: 57 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups.

The BGM request helper implements the three native track-selection outcomes and both skip guards without invoking an audio API. The next remaining SetBaseUser tail is the final `updateSortedBaseData` call. Its sort semantics are not yet modeled; inspect exact ARMv6/ARMv7 data accesses and tie-breaking before writing a portable implementation.


## Implementation checkpoint — updateSortedBaseData read/write set — 2026-12-10

The first ARMv6/ARMv7 pass on `updateSortedBaseData` is recorded in `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`: it builds 100 `{owner,baseIndex}` records from BASE_DATA +0x04, sorts by signed owner ascending, and writes the sorted base indices to Game +0xA408. The final SetBaseUser calls are ARMv7 0x2D458 / ARMv6 0x2E3D0. Tie order is not yet a portable contract because native `std::sort` is unstable and the comparator has no secondary key.

CI #1374 passed both Python and native jobs for the preceding implementation/docs checkpoint `973ffa975e51526f6a4c43a458b68b87fe8c250c`.


## Implementation checkpoint — native sorted-base tie order and consumers — 2026-12-10

Completed the second ARMv6/ARMv7 pass on `updateSortedBaseData`. The specific introsort implementation, median sample, two-sided equal-key swaps, 16-record insertion threshold, depth limit 12, and heap fallback are now documented with paired function addresses. All four readers are identified: drawBase, drawGoldMineAnimation, drawBuildFort and drawBaseCount. Their traversal order is retained, so exact tie order affects presentation and BaseUser vector order.

**Next:** implement the fixed-size native-compatible sorter and explicit MapRouteRuntime refresh/accessor, with golden duplicate-owner tests. CI #1375 passed for the preceding documentation checkpoint `1f66d03ea5a01fc305a83b771c90a038f7edb528`.


## Implementation checkpoint — native-compatible sorted BASE_DATA index list — 2026-12-10

Added `core/game/sorted_base_data.hpp` with the fixed 100-record `{ownerStateIndex,baseIndex}` buffer, signed owner-only comparator, ARM-compatible median-of-three introsort, full-record equal-key swaps, 16-record final insertion pass, and make_heap/adjust_heap/push_heap/sort_heap depth fallback. No host standard sort is used.

`MapRouteRuntime` initializes its cached list on construction and exposes `updateSortedBaseData()` plus `sortedBaseIndices()`. Refresh remains explicit after owner changes, matching the distinct native initBase/TurnEndFunc/suspendLoad/SetBaseUser callsites.

Four new integration groups lock the native all-equal tie permutation, owner-transfer update timing, inclusion of vacant rows using the raw owner word, and the heap fallback's duplicate-key order. CI verification is pending.


## Implementation checkpoint — sorted-base reader audit — 2026-12-10

Audited the four original Game +0xA408 readers against the portable tree. The core contains no rendering/draw module and no BaseUser UI or vector implementation; the four consumers remain original-engine integrations. The new `sortedBaseIndices()` accessor preserves the complete native 100-index traversal order and is the appropriate read-only adapter. No fake rendering/UI consumer was introduced.

CI #1377 passed both Python and native jobs for main commit `007c2f0f0ebe6ccd0ba1f6cc56ddd804538466af`; native output: 61 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


**CI correction note — run #1378:** the notification projection compiled; native compilation failed in its fixture because the request structs have no aggregate equality operator, and the next ArmyArrival test insertion dropped its opening brace. The assertions now compare each request field explicitly, and the following function boundary is restored. Runtime behavior is unchanged.



## Implementation checkpoint — SetBaseUser pre-owner notification requests — 2026-12-10

Added `prepareSetBaseUserNotificationRequests` to expose the native difference-only callback sequence. It returns EventCheck(4,5,newOwner,0) on any actual owner change, then an optional PopupSetIn(baseIndex,rawBaseType,newOwner) only for raw types 1..6. Same-owner transitions skip both; vacant/invalid rows are rejected. The helper is read-only and does not invoke event/UI code.

CI #1379 passed both Python and native jobs for main commit `de82178fbed8ef905663446adcf805a8cd43d9cb`. Native output: 64 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. CI #1378 was a test-fixture compile failure (missing aggregate equality operators and a lost opening brace); both were corrected without changing runtime behavior.

**Next bounded implementation task:** assemble the already-proven SetBaseUser stages into an explicit two-phase integration boundary. Phase 1 should validate the changed base and expose the difference-only EventCheck/PopupSetIn requests plus the required Cannon cleanup inputs; the external engine executes those callbacks in order. Phase 2, called only after that external boundary, should apply Cannon target cleanup, Fort/Shield resets, new-owner counter increment and BASE_DATA owner write, Sally handoff, old-owner decrement, previous-owner head/Field-HQ cleanup requests, raw-type-2 army-speed refresh, BGM request and explicit sorted-base refresh in native order. Keep engine-owned EventCheck/Popup/audio/SetNewHead calls as requests, not fake side effects, and make phase ordering/invalid-input behavior testable.


## Implementation checkpoint — two-phase SetBaseUser composition — 2026-12-10

Added `prepareSetBaseUserTransition` as the phase-one validated snapshot and ordered EventCheck/PopupSetIn request bundle. Added `applySetBaseUserTransitionAfterNotifications` as phase two: it requires the external notification-dispatch acknowledgement, checks that the base's raw type/previous owner still match the prepared token, preflights owner counters, applies the pre-owner Cannon target cleanup, and then runs the common Fort/Shield/counter/owner/Sally core.

The phase-two result carries the post-owner continuation in native order: SetNewHead request, Field HQ clear request, raw-type-2 ArmySpeed candidate list, BGM request and a pending final sorted-base refresh. The caller executes SetNewHead first, applies Field HQ writes second, applies `applySetBaseUserArmySpeedRefreshes` next, dispatches the BGM request, and calls `updateSortedBaseData` last. No engine-owned UI, SetNewHead, audio or callback behavior is faked inside the portable runtime.

Three new integration groups cover the notification-dispatch gate, the successful two-phase raw-type-2 transition with ordered post-owner requests, and stale phase-one token rejection without mutating Cannon/base state. CI #1381 passed both Python and native jobs for main SHA `f6694f35dc329cb6bf118226b0f21eb0dd46f3ee`; native output is 67 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.

**Completed:** the complete SetNewHead selection path is now matched between ARMv6 and ARMv7 and recorded in `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`. It scores owner-specific garrisons plus a GetChain adjacency bonus, excludes the Field-HQ target from ordinary scoring, has a sole-Field-HQ-candidate promotion branch, and keeps the first/lowest-index candidate on equal maximum scores. The empty-list and no-positive-score cases are recorded exactly.

**Completed:** `MapRouteRuntime::selectPreviousOwnerSetNewHead` now returns the native MakeBaseList candidate sequence and per-candidate scores, an optional STATE_DATA +0x04 write (explicit -1 for no candidates), the sole-Field-HQ-candidate clear request and the EventCheck(2,5,head,previousOwner) request. `GetSoldier(previousOwner)` is an explicit input; no partially represented army table is treated as empty. Seven native tests cover empty, sole Field-HQ, ordinary one-candidate, linked-bonus, equal-score tie, Field-HQ score exclusion and all-zero general selection.

**Completed:** phase two now accepts `getSoldierTotalByState[4]` explicitly and returns `setNewHeadSelection` alongside the original SetNewHead call request. The previous owner's supplied aggregate is selected only for a valid previous owner; neutral capture does not index the array. The composition retains the native order: caller applies SetNewHead head/Field-HQ writes and dispatches its EventCheck, then applies the separate changed-base Field-HQ cleanup, ArmySpeed, BGM and sorted-base refresh.

**Completed:** the main two-phase SetBaseUser fixture exercises a real linked SetNewHead candidate. Base 0 links to changed base 8; its garrison is 1 and phase 2 receives GetSoldier(oldOwner)=11, producing chain direction 2, score 6, selected base 0, STATE_DATA +0x04 write 0, and EventCheck(2,5,0,0). The parent SetBaseUser Field-HQ clear for changed base 8 is a separate subsequent request. CI #1387 passed Python and native jobs; native output confirms 74 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.

**Completed:** phase-two tests now cover the linked-candidate scoring branch, the sole-Field-HQ-candidate promotion/clear branch, and neutral capture without indexing GetSoldier totals. The native continuation exposes SetNewHead's selected candidate, optional STATE_DATA +0x04 write, special Field-HQ clear and EventCheck through `setNewHeadSelection`.

**Completed:** removed the duplicate legacy `setNewHead` call-request result from `SetBaseUserTransitionApplyResult`. `validatePreviousOwnerSetNewHeadCallsite` now names the narrow owner/head-index guard; `selectPreviousOwnerSetNewHead` is the single complete algorithm/result. Tests and runtime docs no longer imply that selection is unimplemented or that a second request object must be dispatched.

**Next bounded implementation task:** add a native-order post-SetNewHead continuation gate. It must require the caller to acknowledge application of the selected STATE_DATA +0x04 / special Field-HQ writes and dispatch of EventCheck(2,5,head,owner) when present. Only then may the runtime apply the separate changed-base Field-HQ clear, invoke the raw-type-2 ArmySpeed refresh loop, return the BGM request and mark sorted-base refresh pending. Reject an unacknowledged or stale phase-two continuation without applying any later side effects. Keep event/STATE_DATA writes external.


## Implementation checkpoint — linked SetNewHead path in phase two — 2026-12-10

The SetBaseUser phase-two integration test now drives a real candidate adjacency edge and asserts the exact composed SetNewHead output: candidate base 0, chain direction 2, score 6, selected index/write 0, EventCheck(2,5,0,0), and no SetNewHead-specific Field-HQ clear. The separate changed-base SetBaseUser Field-HQ cleanup remains a later request. CI #1387 passed both Python and native jobs for `d85a92d9d9e477f08a8e343828e03b3b21177174`; native output is 74 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## Implementation checkpoint — SetNewHead phase-two result and stale API cleanup — 2026-12-10

CI #1390 passed Python and native jobs for main SHA `ac08a445cf9576338b22ee6c81f465b910bd0ff6`; native output is 76 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups. The two additional tests cover the sole-Field-HQ-candidate branch and neutral capture without indexing GetSoldier totals.

Removed the duplicate `SetNewHeadCallRequest` / `PreviousOwnerSetNewHeadRequestResult` path and the redundant `SetBaseUserTransitionApplyResult::setNewHead` field. The old callsite helper is now named `validatePreviousOwnerSetNewHeadCallsite` and returns only a status; `selectPreviousOwnerSetNewHead` remains the single complete selection result used by phase two. Updated the native callsite note, runtime documentation, test names/assertions and research/project status to remove the obsolete claim that candidate selection is external or unimplemented. This cleanup is pending CI verification.


## Implementation checkpoint — post-SetNewHead continuation gate — 2026-12-10

Added `continueSetBaseUserTransitionAfterSetNewHead` as phase three. The phase-two result carries a generation and the changed-base/owner/type, Field-HQ and BGM snapshot. Phase three requires acknowledgements for the optional SetNewHead STATE_DATA writes and EventCheck; it rejects stale/replayed generations, changed base ownership/type, changed army candidate lists and changed BGM counters.

The continuation precomputes all raw-type-2 `SetArmySpeed(false)` values before touching the parent Field-HQ fields or any ARMY_DATA row. On success it applies the changed-base Field-HQ clear, commits army updates in native slot order, returns the BGM request, and marks Game +0xA408 refresh pending. The caller still executes EventCheck/STATE_DATA writes and audio externally and refreshes sorted base data last.

Two new integration groups cover stale phase-two rejection and atomic preflight when a later army has an invalid zero progress limit. The linked candidate, sole-Field-HQ and neutral-owner phase-two tests now flow through the phase-three gate. CI verification is pending.

**Completed:** the SetBaseUser phases now consume the owned four-field StateDataRuntime. Phase two reads all teamIndex values, the previous owner's +0x04 main-head index and +0x10 Field-HQ target from the projection and refuses missing values before Cannon or ownership mutation. `applySetNewHeadStateWrites(phaseTwo)` applies the actual +0x04 and special +0x10/+0x3C[8] writes. Phase three checks those stored values, applies the parent Field-HQ clear through StateDataRuntime, and retains only the external EventCheck-dispatch acknowledgement. The old raw Field-HQ references and state-write acknowledgement boolean are gone.

**Next bounded implementation task:** inspect the paired ARMv6/ARMv7 suspend serializer and loader for the existing STATE_DATA record fields. Determine whether the exact byte ranges for +0x00, +0x04, +0x10 and +0x3C[8] are present in the suspend payload and what raw values are restored. Add only a lossless adapter from those exact bytes to StateDataRuntime; leave missing fields unknown and preserve the full opaque +0x3C array and all other record words. Do not invent a partial record serializer or defaults.


**CI correction note — run #1392:** native compilation found two test-source insertion errors in the new phase-three coverage: the neutral-owner lambda needed to be wrapped in the test helper's `expect(...,description)` call, and the following no-candidates test lacked its opening brace. No production runtime source changes are needed for this correction; rerun the native suite before treating phase three as verified.


## Implementation checkpoint — STATE_DATA projection contract — 2026-12-10

Recorded the exact four-field scope and initial-value provenance for the next implementation. STATE_DATA records have a 0xAC stride; +0x04 is loaded from four signed map bytes, +0x00 is conditionally seeded by SetRegulation bit 0x04 from unsigned bytes 7..10, and +0x10/+0x3C[8] have no currently modeled initial map source. The full +0x3C array is included in suspend serialization. No defaults are inferred for unknown fields.

**Next:** add the fixed four-state projection, wire SetNewHead writes and changed-base Field-HQ cleanup through it, and let phase three validate the resulting projection directly. EventCheck remains an external callback.


## Implementation checkpoint — StateDataRuntime seed projection — 2026-12-10

Added `core/game/state_data_runtime.hpp` with only the four STATE_DATA fields used by the SetBaseUser continuation. +0x04 is initialized from the four signed MapState head-base seeds. +0x00 is initialized from unsigned section bytes 7..10 only when SetRegulation bit 0x04 is set; otherwise all four teamIndex values remain unknown. +0x10 and +0x3C[8] remain optional until explicitly restored/written. A read-only all-four team-index copy refuses incomplete projections without modifying its output; a matching Field-HQ clear writes -1 and 0 as a pair.

MapRouteRuntime now owns this projection. One integration test group verifies signed head seeds, unsigned team values (including 0xFF), unknown initial Field-HQ values and the matching cleanup. The phase-three API is not yet wired to these accessors; that remains the active next step.


## Implementation checkpoint — StateDataRuntime wired into SetBaseUser — 2026-12-10

Completed the narrow four-field projection integration. Phase two no longer accepts external copies of team/head/Field-HQ values: it reads StateDataRuntime directly and returns explicit unknown-field statuses before side effects. Added `applySetNewHeadStateWrites` to apply the optional main-head write and special Field-HQ pair to the projection. Phase three now validates those stored values and applies the parent changed-base Field-HQ clear through StateDataRuntime. Removed the ad-hoc Field-HQ integer references and the boolean claiming the caller had applied STATE_DATA writes; only external EventCheck dispatch remains.

The phase fixtures now restore only known runtime values explicitly. A dedicated test proves unknown +0x00 and +0x10 inputs fail before Cannon target, owner and counter mutation. CI #1397 passed both Python and native jobs for main SHA `811d8ad17221400c618ff7afd619bd72def37471`; native output: 80 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## Implementation checkpoint — exact STATE_DATA suspend packed layout — 2026-12-10

Rechecked the source archive directly (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`) and compared both ARMv6 and ARMv7 `suspendSave` and `suspendLoad`.

The packed STATE_DATA contribution is exactly 40 32-bit words (160 bytes) per faction, not a full 0xAC-byte memory record. Order: +0x00, +0x04, +0x08, +0x0C, +0x10, +0x14, +0x24, +0x28[5], +0x3C[10], +0x64[8], +0x84[10]. The +0x18..+0x23 gap is omitted. All four records are visited at a 0xAC source/destination stride. Both ARM architectures restore the same order to the same offsets.

This corrects the earlier incomplete note which listed only five scalar words and omitted +0x00 and +0x24. The exact address map, packed indices and load/store ranges are recorded in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`. All four StateDataRuntime fields are present; +0x24 and the other 35 words outside the projection must be preserved opaquely.

**Completed:** added `core/game/state_data_suspend_record.hpp` and attached one full optional packed snapshot to each StateDataRuntime state. Restore accepts exactly 40 int32 words, seeds the four projected fields from packed words 0, 1, 4 and 20, and retains all 40 words. Export copies the retained snapshot and overlays only those four values. A MapState-only runtime returns `suspend_record_unavailable`; no unknown word is synthesized.

Four native test groups cover offset mapping and the omitted gap, bit-exact round-trip/overlay behavior (including +0x24 and Hold +0x3C[4]), refusal to fabricate records without a restored snapshot, and invalid/truncated input atomicity.

**Next bounded implementation task:** compare the packed adapter against the suspend payload cursor setup/length accounting on both ARMv6 and ARMv7, including the surrounding Game scalar/vector sections and the four-record block boundary. Add a block-level helper only if the caller can establish the exact starting word and 160-word extent without guessing; otherwise keep the current per-record adapter as the precise integration boundary and document the caller-owned cursor contract.

## Implementation checkpoint — lossless STATE_DATA suspend adapter — 2026-12-10

Added `StateDataSuspendRecord`, an exact 40-word packed-record type with native offset lookup. The mapper deliberately rejects the omitted +0x18..+0x23 words. StateDataRuntime now stores a complete optional raw snapshot for each of the four states. Restore from exactly 40 int32 words seeds +0x00/+0x04/+0x10/+0x3C[8]; export copies all 40 saved words and overlays only those four live projection values.

Four focused tests cover packed offset mapping, bit-for-bit preservation of all non-projected words (+0x24 and Hold included), no fabricated output from MapState-only state, and invalid/truncated input atomicity. CI verification is pending.

**Confirmed:** the four-record STATE_DATA segment is appended inline to the existing suspend vector, with no count/length marker. The loader enters it using the current cursor and proceeds to the next payload section immediately after four records. The exact segment is 160 contiguous int32 words, but there is no absolute word index in the STATE_DATA loop. Paired ARM addresses and fall-through boundaries are recorded in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.

**Completed:** added cursor-relative four-state block helpers. Restore accepts only a non-null pointer and exactly 160 int32 words; it stages all four 40-word rows in a copied runtime and commits atomically. Export requires all four retained snapshots, stages a complete 160-word output, overlays only the four projected fields for each row and copies to the caller only after all four succeed. The helper does not assume any global offset in the outer suspend vector.

Two native tests cover row order and per-state field mapping, exact opaque-word preservation across the 160-word block, and atomic rejection of incomplete snapshots or invalid cursor lengths.

**Completed:** the outer vector cursor contract is confirmed in both ARM architectures. Save appends the 160-word state block at the current vector end; load consumes 160 words from its current cursor and falls through to the next payload group. There is no global fixed offset or length marker. The per-record and four-state cursor-relative adapters are implemented and CI-verified.

CI #1404 passed both Python and native jobs for `f0136d248a3882afae28635f91c63e2d56da9a30`; native output: 86 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.

**Completed:** ARMv6 and ARMv7 suspendLoad both call GameStart(true) first. GameStart calls initState() and LoadMapData(true); only after it returns does suspendLoad enter the packed four-record STATE_DATA restore loop. The saved 40-word records therefore override the map-seeded +0x00/+0x04 values and populate +0x10/+0x3C[8], which may have no MapState seed. This exact order is recorded with paired addresses and covered by `testSuspendLoadRestoredStateDataOverridesGameStartMapSeeds`.

The suspend adapter workstream is now complete at the portable core boundary: per-record 40-word restore/export and atomic four-state cursor-relative 160-word restore/export are implemented and covered. The repository has no full native `Scene::Game::suspendLoad` owner or outer suspend-vector parser, so the caller must supply its live cursor; do not fabricate a new outer format/parser.

**Completed:** audited the current Project/Research status summaries and the compatibility README. No current summary falsely claims that +0x10/+0x3C[8] are absent from suspend data: PROJECT_STATUS already says the full suspend snapshot preserves STATE_DATA. Historical statements that these fields have no MapState seed remain correct; they describe initial map provenance, not post-suspend state. Historical HANDOFF checkpoints are retained as history.

The current state is now stated explicitly in PROJECT_STATUS and RESEARCH_STATUS: GameStart(true) / LoadMapData(true) runs before the packed restore; the 40-word records then override +0x00/+0x04 and restore +0x10/+0x3C[8]. The portable 40-word record and atomic 160-word cursor-relative block adapters are implemented and covered by CI #1406.

**Next bounded implementation task:** wait for a real platform suspendLoad/vector-owner integration point in the portable tree before wiring the cursor-relative block helpers. There is currently no outer Game suspend vector owner or native Scene::Game::suspendLoad implementation in this repository; do not add a synthetic global parser or fixed payload offset.


**CI correction note — run #1400:** native compilation stopped at the pre-existing ArmyArrival test immediately after the four new suspend-adapter groups because its opening brace was lost at the insertion boundary. Restored that brace; no StateDataSuspendRecord or StateDataRuntime code changes are required for this syntax correction. CI #1400 Python job passed; rerun native validation on the corrected commit.


## Implementation checkpoint — lossless STATE_DATA suspend adapter CI — 2026-12-10

CI #1401 passed both Python and native jobs for `4ef752c521df7d8a34531eb839090e3c00e79b19`. Native output: 84 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. The four new StateDataSuspendRecord tests pass. CI #1400 had only a syntax failure in the following ArmyArrival fixture boundary; the opening brace was restored in 4ef752c.

**Active bounded task:** verify the outer suspend payload cursor around the four STATE_DATA records in both ARMv6 and ARMv7. Confirm that the loader consumes exactly 160 words in record order before continuing to the next payload section, and determine whether an unambiguous start offset/length exists for a block-level helper. Keep the currently verified per-record adapter as the boundary; do not infer a vector offset from a C++ object address.


## Implementation checkpoint — outer STATE_DATA suspend cursor — 2026-12-10

Compared the enclosing save/load loop boundaries in both architectures. Save appends 40 words per state to the current vector back-insert iterator; load begins with the current vector cursor and consumes the same packed order. The source/destination state pointer advances by 0xAC and the loop covers Game +0x5450 through +0x5700 (four records). After the fourth row both slices fall through directly to the next payload section; there is no length marker or fixed absolute vector offset for this segment.

Exact boundaries: ARMv7 save 0x2C094 setup / 0x2C190 stride / 0x2C1D4 exit; load 0x38D64 loop / 0x38EB8 stride / 0x38ECC exit. ARMv6 save 0x2CFD4 setup / 0x2D0D0 stride / 0x2D114 exit; load 0x39F34 loop / 0x3A088 stride / 0x3A09C exit. CI #1401 remains green for the per-record adapter.


## Implementation checkpoint — cursor-relative four-state suspend block — 2026-12-10

Added `restoreSuspendBlockFromWords` / `exportSuspendBlockToWords` for exactly 160 contiguous int32 words at the caller's current suspend cursor. Restore uses a staged StateDataRuntime copy and is atomic across four state records. Export preflights all four retained raw snapshots, stages the full 160 words, overlays each row's words 0/1/4/20 only, then writes to the caller. No fixed absolute offset or payload parser was introduced.

Two new test groups cover four-row cursor ordering, per-state projection, opaque words across state boundaries, and atomic failure for null/truncated or incomplete blocks. CI verification is pending.


## Implementation checkpoint — four-state suspend block adapter CI — 2026-12-10

CI #1404 passed both Python and native jobs for `f0136d248a3882afae28635f91c63e2d56da9a30`. Native output: 86 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters test groups. Both per-record and four-state block adapters are verified; the 160-word block remains cursor-relative with no invented absolute offset.


## Implementation checkpoint — suspendLoad overwrites GameStart map seeds — 2026-12-10

Directly compared the paired call sequences. ARMv7 suspendLoad sets r1=1 and calls GameStart(true) at 0x38AE0; ARMv6 does the same at 0x39CB0. In both, GameStart calls initState then LoadMapData(true), before suspendLoad reaches its packed STATE_DATA loop (ARMv7 0x38D64; ARMv6 0x39F34).

Added `testSuspendLoadRestoredStateDataOverridesGameStartMapSeeds`. It seeds all four states from MapState (team/head), leaves Field-HQ unknown, restores four packed records with different values, verifies saved +0x00/+0x04/+0x10/+0x3C[8] win for all states, and confirms exact block re-export. Native test count is now 87; CI verification pending.


## Implementation checkpoint — StateDataRuntime status/handoff audit — 2026-12-10

Reviewed the current Project Status, Research Status and compatibility README against the verified serializer and restore order. No current summary was materially wrong. PROJECT_STATUS already stated that full suspend preserves STATE_DATA; older notes saying +0x10/+0x3C[8] have no MapState seed remain valid seed-provenance statements, not claims that suspend omits the fields. Historical checkpoints were retained.

CI #1406 passed both Python and native jobs for `fe27cafd9074d38a712a6eea295ba73942bf8855`; native output: 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## Latest verification — GitHub Actions #1407 — 2026-12-10

Verified `main` at `f343826a773899dc03fa0240d0f6bd7cc8171433`. Run #1407 is a push run for that exact SHA and completed with conclusion `success`:
- `python-tests`: completed / success.
- `native-progression-tests`: completed / success.
- Native output: 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters test groups passed.

The run verifies the already-implemented StateDataRuntime/suspend adapter code; commit `f343826a773899dc03fa0240d0f6bd7cc8171433` itself changes only the three status/handoff documents, not runtime source.

**Next bounded action remains gated:** do not wire a global parser or fixed offset. Resume this integration only after the portable tree gains the real suspend-vector owner / caller that supplies the current cursor and exact 160-word extent.


## Latest verification — GitHub Actions #1408 — 2026-12-10

Verified `main` at `13876872febaa68147fea63b5b578fd6c11e264e`. Run #1408 completed with conclusion `success` for that exact SHA:
- `python-tests`: completed / success.
- `native-progression-tests`: completed / success.
- Native suite includes 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters test groups.

This is a documentation-only checkpoint; the runtime adapter remains implemented and unchanged. **Next bounded action remains gated:** integrate only when the portable tree contains the real outer suspend-vector owner / caller that supplies the current cursor and exact 160-word extent. Do not invent a parser, fixed offset or synthetic owner.


## Latest verification — GitHub Actions #1409 — 2026-12-10

Verified `main` at `93938449226170f78f71deda4143b45cbf7f953e`. Run #1409 completed successfully for that exact SHA:
- `python-tests`: completed / success.
- `native-progression-tests`: completed / success.
- Native job passed 227 test groups overall, including 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. This includes the 40-word record / 160-word block suspend regression coverage.

Repository-tree check: the portable source tree still contains no outer suspend-vector owner or `Scene::Game::suspendLoad` implementation. The only active integration action remains gated on a real caller that supplies its actual current cursor and exact 160-word extent. Do not invent a parser, fixed offset or synthetic owner.


## Latest verification — GitHub Actions #1410 — 2026-12-10

Verified `main` at `0a154c2fbaec381e46243edb0089d08f97ba4ec0`. Run #1410 completed successfully for that exact SHA:
- `python-tests`: completed / success.
- `native-progression-tests`: completed / success.

This was a documentation-only checkpoint. The last native job (#1409) passed 227 test groups, including the 40-word STATE_DATA record and 160-word four-state block regression coverage. The portable tree still has no outer suspend-vector owner or `Scene::Game::suspendLoad` implementation. The only active integration action remains gated on a real caller that supplies its actual cursor and exact 160-word extent; do not introduce a synthetic owner, parser or fixed offset.

## Latest verification — GitHub Actions #1411 — 2026-12-10

Verified `main` at `cc982cc5b4f36d660f80fb198e041d93544356ee`. Push run #1411 completed successfully for that exact SHA:
- `python-tests`: completed / success; 52 tests ran.
- `native-progression-tests`: completed / success; 227 test groups passed, including 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.

The verified tree has 133 entries; `core/game` contains the existing 14 runtime headers, including `state_data_runtime.hpp` and `state_data_suspend_record.hpp`, but no outer suspend-vector owner, `Scene::Game::suspendLoad`, GameState or save-manager implementation. There are no open issues or pull requests and `main` is the only branch. The current integration boundary is unchanged: connect the 160-word cursor-relative adapter only when a real caller supplies the current cursor and exact extent. Do not add a synthetic owner, parser or fixed offset.

This checkpoint did not change runtime source. The approximately 70% research baseline remains frozen; the CI result validates the existing isolated modules/tests, not an integrated or playable port.

## Implementation checkpoint — base-local battle casualty adapter selected — 2026-12-10

Confirmed existing boundary: `battle_math.hpp` already implements casualty coalition selection and stateful soldier/dispatch loss application, including the minimum-one fallback. `MapRouteRuntime` owns the corresponding BaseRuntimeState, BaseDispatchRuntime and StateDataRuntime projections and exposes soldier, dispatch, pending-send and team-index accessors. Its current `handoffArmyToBattle` is only the SetBattle handoff; it does not apply DamageCalculate casualties to the base. The dedicated implementation note is `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`.

Next action: implement and test the caller-driven base-local adapter described above. Keep the suspend integration boundary deferred until a real owner appears.

## Implementation checkpoint — two-sided DamageCalculate arithmetic and RNG composition — 2026-12-10

Added calculateBattleRound to core/game/battle_runtime.hpp. It composes the existing battle math kernels for one battle base: five-slot shared N (with caller-supplied optional Sally temporary bonus), attacker/defender coalition totals and caps, slice-specific GetUnionParam coefficients, side-local Battle/Offense/Defense counters, integer casualty chances, and the native attacker-trials-before-defender-trials RNG order. The caller supplies ruined flags, entered mask, item counters, executable slice and engine. The function returns all intermediate values and both casualty counts without mutating MapRouteRuntime.

Four more BattleRuntime integration groups cover ARMv6/ARMv7 coefficient differences, shared N and both side totals, Sally bonus boundaries, RNG call ordering, invalid type/team rejection before RNG, and read-only calculation behavior. CI #1418 passed for 92951d59b1f2cfa8c10af59a79c97fbd14e10716: 52 Python tests and 236 native test groups, including 9 BattleRuntime integration groups. CI #1417 caught ignored nodiscard results in the test fixture; the setup was corrected in 92951d59b1f2cfa8c10af59a79c97fbd14e10716 before #1418 passed.

The next bounded increment is an atomic two-side casualty transaction from a verified pre-round snapshot; the explicit design and non-goals are at the active task above.

## Implementation checkpoint — atomic application of both battle sides — 2026-12-10

Added applyBattleRoundCasualties to core/game/battle_runtime.hpp. BattleRoundCalculationResult now retains the exact input snapshot required for later application: all 100 base type/owner pairs used by GetUpParam, four team indices, and all five soldier plus four dispatch/pending-send values for the target base.

The transaction checks that this input snapshot is still current, rejects overlapping attacker/defender faction slot sets, runs both coalition-loss kernels independently against the same pre-round state, merges only disjoint changed slots, then commits soldier and dispatch values together. The neutral fifth soldier slot, minimum-one fallback and pending-send preservation are retained. The API does not claim a native write order for overlapping same-team sides; it rejects them before mutation.

Three more BattleRuntime integration groups cover dual-side application from one snapshot, stale-snapshot rejection, and overlapping-coalition rejection. CI #1421 passed both jobs for eb99aedc01c93fe6cc28da4d6abf2cf81f019d9a: 52 Python tests and 239 native test groups, including 12 BattleRuntime integration groups. CI #1420 caught two explicit-bool conversions in test assertions; these were corrected in eb99aedc01c93fe6cc28da4d6abf2cf81f019d9a before #1421 succeeded.

Next: classify post-casualty outcome using the already documented GetTotalSoldier and DamageCalculate branch conditions. Keep lifecycle side effects external.

## Implementation checkpoint — read-only post-casualty outcome classifier — 2026-12-10

Added evaluateBattleRoundOutcome to core/game/battle_runtime.hpp. It requires a real active SetBattle attacker marker and valid current owner, reads the five soldier slots and known STATE_DATA team indices, and calculates each GetTotalSoldier side total as the anchor plus every direct same-team member. It does not apply the entered-state or ruined-state gates to these totals. The native branch precedence is preserved: attacker total == 0 → attacker eliminated; otherwise defender total > 0 → battle continues; otherwise defender eliminated / settlement required.

The classifier is read-only and rejects absent marker, unknown team identities, invalid owner/state and negative/overflowing soldier totals. It supports the neutral fifth soldier slot. It does not mutate +0x1C/+0x20, decide Sally vs ordinary capture, or invoke ItemDrop/EventCheck/SetBaseUser/ArmyInit. Three integration groups cover branch precedence, defender settlement-required, neutral defender and invalid/missing input cases.

CI #1423 passed for ed51c34eeca59002eed3164e6de0d5d73cbeeb46: 52 Python tests and 242 native test groups, including 15 BattleRuntime integration groups. The next step is limited to the native +0x1C/-1 and +0x20/0 base-field writes for attacker-eliminated and continue branches; defender-eliminated remains an explicit settlement boundary.

## Implementation checkpoint — non-settlement battle outcome flag transition — 2026-12-10

Added explicit BaseRuntimeState/MapRouteRuntime setters for the projected battle fields and applyBattleRoundOutcomeBaseFlags in core/game/battle_runtime.hpp. The transition re-evaluates the supplied read-only outcome and compares base, attacker/defender identities and both coalition totals before any write.

- Attacker eliminated: writes only BASE_DATA +0x1C = -1.
- Battle continues: writes only BASE_DATA +0x20 = 0 and retains the attacker +0x1C marker.
- Defender eliminated: returns settlement_required without changing either field.

Four additional integration groups verify both writes, settlement non-mutation and stale outcome rejection. CI #1425 passed for c83ac25cf36f48828d255d5e86fc2d999b356e5e: 52 Python tests and 246 native test groups, including 19 BattleRuntime integration groups. This does not implement the rest of DamageCalculate cleanup or any Sally/capture sequence.

Next: create an ordered read-only plan for the exact non-Sally and Sally defender-settlement branches; preserve raw pending-send != 0 semantics and all native callback order.

## Implementation checkpoint — ordered Sally / ordinary settlement request planner — 2026-12-10

Added buildBattleSettlementPlan to core/game/battle_runtime.hpp. The planner accepts a validated defender-eliminated outcome plus explicit first/second IsSallyBase results, active state, raw pending-send word, current provisional army index and attacker head-base value. It revalidates the outcome against current MapRouteRuntime before producing actions.

It returns the exact ordered request sequence without executing callbacks or mutating state:
- non-Sally ordinary capture (sound 4, ItemDrop, EventCheck(2,4), clear +0x1C, SetBaseUser(attacker), EventCheck(2,6), optional head assignment/EventCheck(2,5));
- Sally nonzero pending (including negative nonzero): optional SetBaseUser(active), raw pending→soldier, direct soldier→dispatch overwrite, pending=-1, ArmyInit, raw Game resets +0xA698/+0xA61C/+0xA6C8=0 and +0xA6AC=-1, +0x20=0; ordinary capture events are bypassed;
- Sally zero pending with successful second Sally recheck: optional SetBaseUser(active), ArmyInit, same transient resets and +0x20=0, then ordinary capture;
- Sally zero pending with failed second recheck: direct ordinary capture.

Five integration groups cover branch ordering, negative nonzero pending, zero recheck behavior, head-base conditional and stale/invalid input rejection. CI #1427 passed for 2bdcde30ca3d5517f28876d73cf75e83ff1d7e2b: 52 Python tests and 251 native test groups; test_battle_runtime reports 24 groups.

Next: apply only the Sally nonzero-pending internal soldier/dispatch/pending/ArmyInit/mode fields after caller-owned SetBaseUser, preserving +0xABB8 and returning unknown Game raw writes to the caller.


## Implementation checkpoint — Sally settlement runtime branches — 2026-12-10

Added \`applySallyNonzeroPendingSettlementTransfer\` and \`applySallyZeroPendingSettlementCleanup\` to \`core/game/battle_runtime.hpp\`.

- Nonzero pending (including a negative raw word) is copied verbatim to the active soldier slot, overwrites the matching dispatch pool, clears pending to -1, performs the documented partial ArmyInit, clears the Sally mode and battle +0x20 fields, and retains the provisional +0xABB8 value. The caller must complete the optional \`SetBaseUser(active)\` owner transition first.
- Zero pending performs only the internal cleanup: it preserves soldier, dispatch and zero pending slots; performs partial ArmyInit and the same confirmed Sally/Game raw field projections and +0x20 clear; then returns to the caller for ordinary capture.
- Both helpers validate the settlement plan against current owner, active battle marker, Sally base/active/provisional-army identity and current pending state before mutation. Unknown raw Game fields remain named by offset; callback dispatch is external.
- Four new zero-pending groups cover success, owner-transition gating, stale pending and mismatched Sally army. The BattleRuntime test target now has 32 groups.

Source implementation commit: \`163d9af2ac5a5c5a75060b9854fcaf9df72edf65\`. The first CI attempts #1431/#1432 found that the new tests used a nonexistent default MapRouteRuntime constructor. The test fixtures were corrected in \`96f1d3b55115d8d89b2d0726c749d61e32779056\`.

CI #1433 passed on that tested source SHA: both \`python-tests\` and \`native-progression-tests\` succeeded; 52 Python tests and 259 native test groups passed, including 32 BattleRuntime integration groups. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48612924973

**Next bounded task:** connect the ordinary-capture branch of \`BattleSettlementPlan\` to the existing two-phase SetBaseUser request/apply/continuation API. Keep the preceding Sound/ItemDrop/EventCheck(2,4) barrier explicit, clear the battle marker only at its recorded point, then preserve SetBaseUser's own EventCheck/PopupSetIn barrier and post-owner continuation. Do not execute callbacks from the portable core.


## Implementation checkpoint — ordinary capture connected to SetBaseUser phase one — 2026-12-10

Added \`prepareBattleCaptureSetBaseUserTransition\` and extended \`BattleSettlementPlan\` with its base-type, five-soldier and four-team-index snapshot. The adapter links the planner to the existing MapRouteRuntime SetBaseUser phase-one request, without executing native callbacks.

The adapter accepts only ordinary capture or the Sally zero-pending cleanup-then-capture branch. It validates the exact planned prefix and ordinary-capture action order, requires explicit acknowledgement that Sound(4), ItemDrop and EventCheck(2,4) ran, checks all current runtime identity/snapshot fields, and for Sally-zero verifies mode/transient cleanup, pending=0 and partial ArmyInit completion. It prepares SetBaseUser(attacker), clears BASE_DATA +0x1C only after successful preparation, and returns SetBaseUser EventCheck/PopupSetIn requests to the external caller. No callback or owner transition is implicitly executed.

Five new integration groups bring BattleRuntime to 37 groups. Source commit: \`1cf77ac546d3de7811ffa65797187081c1139f52\`. CI verification is pending at this checkpoint.

Next: connect the returned SetBaseUser phase-one token to existing phase two after caller-owned EventCheck(4,5)/PopupSetIn dispatch, then preserve phase-three SetNewHead/Field-HQ/ArmySpeed/BGM/sorted refresh and battle EventCheck(2,6)/head-base continuation order.


CI #1435 passed on source commit \`1cf77ac546d3de7811ffa65797187081c1139f52\`: 264 native test groups, including 37 BattleRuntime integration groups, and 52 Python tests; both jobs succeeded. The implementation is now verified. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48614122783


## Implementation checkpoint — battle capture through SetBaseUser completion — 2026-12-10

Added three adapters:
- \`applyBattleCaptureSetBaseUserAfterNotifications\`: validates the marker-cleared preparation token and enters existing SetBaseUser phase two only after caller acknowledgement of EventCheck(4,5)/PopupSetIn.
- \`completeBattleCaptureAfterSetBaseUser\`: requires successful phase two/three, BGM acknowledgement when a track was requested, applies the pending SortedBaseData refresh, then exposes EventCheck(2,6).
- \`applyBattleCaptureAttackerHeadBaseAfterEventCheck26\`: only after EventCheck(2,6), revalidates the planned attacker main-head snapshot, writes STATE_DATA +0x04 when it was -1, and returns EventCheck(2,5).

The adapters preserve the existing SetBaseUser SetNewHead/Field-HQ/ArmySpeed/BGM order; native callbacks remain caller-owned. Three new integration groups bring BattleRuntime to 40. Source commit: \`f05c99b4f1e59fe5079a704cdb50a294271b2206\`. Verified on descendant test run CI #1446: 267 native groups (40 BattleRuntime) and 52 Python tests; both jobs succeeded.

Next: exercise Sally zero-pending through the same full phase-two/three chain, then identify the game-loop callback owner for end-to-end event dispatch.


## Passing checkpoint — battle capture through SetBaseUser phase two/three — 2026-12-10

CI #1446 passed for source/test commit \`247e81fa528e018ea36da9ca8ace11cb9c79f756\`: 267 native test groups (40 BattleRuntime integration groups) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48616153389

The two preceding failures were test fixture inputs: Sally modeFlag was unknown rather than explicitly inactive; then team IDs 9/7 were outside SetBaseUser's valid faction-index range 0..3. Tests now seed modeFlag=0 and team indices 0/1. No production validation was relaxed.

Next bounded task: test the full Sally zero-pending prefix into the now-tested ordinary capture chain, including the first owner transition and its type counters/notifications; avoid raw owner mutation as a shortcut.


## Passing Sally mode-order checkpoint — 2026-12-10

CI #1453 passed at source/test SHA \`d34977981c2a77bece15fdc61791304b213d3908\`: 268 native test groups, including 41 BattleRuntime integration groups, and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48618389323

The Sally mode flag is now checked against the actual SetBaseUser order: a planned SetBaseUser(active) must already have cleared +0xA698 before internal settlement; when no owner transition is in the plan, the mode must still be active until cleanup clears it. Tests call the real \`setBaseUserOwnerTransitionWithSally\` path rather than faking the owner write. Pre-transition negative tests preserve modeFlag=1; stale-pending tests after that transition preserve modeFlag=0.

Next: add one end-to-end Sally zero-pending capture test with a different Sally active state and attacker state, proving the two owner/counter changes and then the full existing SetBaseUser completion chain.


## Passing checkpoint — full Sally zero-pending capture — 2026-12-10

CI #1456 passed on test commit \`0d9e49542f80f1dde709afc00d97e053a198cf25\`: 269 native test groups, including 42 BattleRuntime integration groups, and 52 Python tests; both GitHub Actions jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48619603204

The new full Sally zero-pending scenario runs the first real SetBaseUser owner transition 0→1 with the Sally handoff returning same-owner/no-battle and clearing +0xA698; applies the zero pending ArmyInit cleanup; then completes ordinary capture SetBaseUser 1→2 through phase one/two/three, counter updates, sorted refresh, EventCheck(2,6), attacker main-head assignment and EventCheck(2,5).

Native sound/UI/EventCheck callbacks remain caller-owned. Repository inspection is complete: no production engine/game-loop or Objective-C implementation is present; only tests/cpp translation units exist. The disassembly call graph is documented, but a live callback integration requires the external Scene::Game/Manager source or binding layer. Continue portable contract/test work without fabricating a callback owner.


## Callback-owner boundary — 2026-12-10

Repository inspection at complete recursive tree SHA \`2fe5718c0f7cb9f8fe822a2c1a08ea98c3eeaf3a\` found 136 entries and 20 C++ translation units, all of which are \`tests/cpp/*.cpp\`. There is no production C++/Objective-C game loop, engine source or callback-dispatch implementation in this repository. \`GAME_UPDATE_DISPATCH_NOTES.md\`, \`MAP_EVENT_NOTES.md\` and \`INPUT_DISPATCH_NOTES.md\` document the native call graph from the retained ARM binaries, but they are analysis notes, not patchable callsites.

Consequently, do not claim that the portable adapters execute real Sound/ItemDrop/EventCheck/PopupSetIn/BGM callbacks. They return ordered requests and require explicit caller acknowledgements. A live integration needs the actual Scene::Game/Manager source or the external engine binding layer that owns those callbacks.

## Sally nonzero-pending full handoff test — 2026-12-10

Added \`testSallyNonzeroPendingCompletesHandoffAndBypassesCapture\`: real SetBaseUser phase-two Sally handoff (including same-owner/no-battle + mode clear), phase-three/sorted refresh, then the nonzero raw pending transfer and partial ArmyInit. It also checks that nonzero Sally settlement has no ordinary Sound/ItemDrop/EventCheck or second capture action. BattleRuntime now reports 43 groups. Final tested source/test commit \`1e476fd32aaf68023a100b7e96aafcac4774f0e2\`. CI #1470 passed: 270 native groups and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48621603156.

The previous full Sally zero-pending chain remains verified by CI #1456 (269 native groups, 42 BattleRuntime groups, 52 Python tests): https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48619603204


## Current implementation checkpoint — both Sally settlement branches verified — 2026-12-10

CI #1470 passed on commit \`1e476fd32aaf68023a100b7e96aafcac4774f0e2\`: 270 native test groups (43 BattleRuntime integration groups) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48621603156.

The zero-pending Sally branch is tested through 0→active→attacker owner/counter changes and the full capture continuation. The nonzero-pending Sally branch is tested through the first SetBaseUser/Sally handoff, sorted refresh, raw pending→soldier/dispatch transfer and partial ArmyInit, while proving ordinary capture callbacks and the second SetBaseUser are not scheduled.

Callback owner finding: the complete repository tree has 136 entries; all 20 C++ translation units are under \`tests/cpp/\`. No patchable engine/game-loop or Scene::Game implementation is present. The native call graph is documented in \`GAME_UPDATE_DISPATCH_NOTES.md\`, \`MAP_EVENT_NOTES.md\` and \`INPUT_DISPATCH_NOTES.md\`; actual live integration needs the external engine source/binding layer. Portable callback booleans remain caller-provided acknowledgements.


## Engine runtime kickoff — CRO-U architecture reference — 2026-12-10

The user supplied metastigma-translations/CRO-U-metastigma-0.7.4 as an architectural example. Inspected its README, GPL-2.0 license, engine layout, SDL3 application callbacks, lifecycle/input-cancel components, RenderDevice interface and EventRunner/EventHost boundary. Use the separation pattern only; CRO-U's game-specific logic and fixed 20 Hz game clock do not apply here, and no CRO-U source code was copied.

The first platform-neutral engine slice is now authored in core/engine/game_engine_runtime.hpp. It owns MapRouteRuntime, provides a GameEngineHost adapter boundary, reproduces the verified Game::update/GameScene guards and process dispatch range, and makes missing process handlers explicit. runFrame keeps native update-before-draw order. Nine native test groups cover the exact gates/order and MapRouteRuntime access. CI #1475 passed on main SHA 0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab: 279 native test groups total (including 9 GameEngineRuntime groups) and 52 Python tests; both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920.

**Next bounded task:** add the SDL3 platform application shell (event/lifecycle/input boundary) without importing any CRO-U game code or imposing a 20 Hz tick. Keep rendering behind a separate interface; first inspect the original PVR/textures and draw primitives before choosing GL/GLES versus Vulkan.


## Engine runtime CI correction — 2026-12-10

CI #1473 reached the new GameEngineRuntime test build and correctly rejected ignored nodiscard statuses in the test code under -Werror. The engine header compiled; the failure was limited to unchecked test calls to setProcessSelector/registerProcessHandler. The test now asserts each registration/selection result before checking behavior. Re-run the full workflow on the correction commit; no runtime validation was weakened.


CI #1474 passed Python and all pre-existing native suites, then caught one remaining ignored nodiscard result in the mode-five dialog-exception test's process-0 registration. This is the same test-only issue as #1473; the final registration is now explicitly checked. Re-run the workflow after this correction.


## GameEngineRuntime CI verified — 2026-12-10

CI #1475 passed for main SHA 0ff4be715b8fed4d1eaa9dcf20f1549c5978a2ab. Native output: 279 test groups, including the 9 new GameEngineRuntime groups; Python output: 52 tests. Both jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48626025920.

The #1473/#1474 failures were limited to ignored nodiscard results in the new test file under -Werror. Every affected registration/selector result is now asserted. No engine validation was weakened. Main points to the tested SHA.

**Next:** add the SDL3 platform application/lifecycle/input adapter as a separate layer. Do not select a fixed simulation tick and do not implement a blank-window pseudo-game; rendering must remain an injected service until the actual PVR and logical draw contract are ready.


## SDL3 platform shell implementation checkpoint — 2026-12-10

Added the first SDL3 application adapter under platform/sdl3: SDL initialization, window ownership, event-watch registration and shutdown; typed forwarding for keyboard, mouse, touch, gamepad, resize and focus events; lifecycle background/foreground state and game-thread delivery of transient-input cancellation; minimized/focus-lost/finger-cancelled interruption handling; surface-restored callback before resuming frames; one host frame per SDL iteration, without a synthetic fixed timestep.

Added an optional CMake SDL3 build (system package or pinned release-3.4.20 FetchContent) and eight headless SDL event translation tests. CI now has a dedicated SDL3 platform build job. The renderer is still injected by the host; this is not yet a playable windowed game. CI pending.


## SDL3 CI Linux dependency correction — 2026-12-10

CI #1477 passed Python and the existing native job, but the new SDL3 configure job stopped before compiling project sources: the Ubuntu runner lacked X11/Wayland development packages, and SDL3 correctly refused to configure a normal window-capable build. This is an environment dependency, not an SDL adapter compile result. The workflow now installs the Linux development libraries listed by the official SDL3 README before configuration; it deliberately does not enable SDL_UNIX_CONSOLE_BUILD or disable window support. Re-run the SDL3 job on the new commit.


## SDL3 platform shell — CI verified — 2026-12-10

CI #1478 passed for main SHA `dcbc5da957d34493e6c05976192c7803d41bef84`. All three jobs succeeded: 52 Python tests, 279 native test groups, and the SDL3 CMake build job. SDL3 was built with normal Linux window support; `hnr_sdl3_platform` and `test_sdl3_platform_events` compiled, and CTest passed `sdl3-platform-events` (1/1). Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48628286230.

The first SDL3 configure failure was only the Ubuntu runner's missing X11/Wayland build dependencies; the workflow now installs the official SDL3 Linux prerequisites. No headless-console workaround was used. This verifies build/link/event translation, not a live window/device session.

**Next bounded implementation:** define the renderer-facing host contract and connect it only after the native logical draw/PVR path is grounded. Do not use a generic blank SDL_Renderer scene as evidence of game rendering.


## Native PVR format recovered and parser implemented — 2026-12-10

Inspected the Library app ZIP and both executable slices. The separate reduced Library app ZIP examined for this 2026-12-10 checkpoint contained no .pvr files, but the Mach-O retains the PVR resource-name templates and loader. This does not describe the full companion source repository: it stores pvr.zip.001..004, and the full extracted catalogue records 683 .pvr files. ARMv6/ARMv7 agree on the 52-byte PVR v2 header: PVR! magic at +0x2C, format byte 24/25 at +0x10, width/height +0x08/+0x04, data bytes +0x14, alpha-mask word +0x28, payload at +0x34. Format 24 maps to RGBA PVRTC 2bpp / GL 0x8C03; format 25 maps to RGBA PVRTC 4bpp / GL 0x8C02. Native derives up to 16 mip records from compressed byte count and uploads them with glCompressedTexImage2D. Texture::draw is a 4-vertex textured triangle fan. Exact addresses/formulas are documented in docs/PVR_TEXTURE_FORMAT_NOTES.md.

Added core/resources/pvr_texture.hpp and seven synthetic parser test groups. The parser is bounded and non-owning; it does not decode pixels. It explicitly rejects truncated pointers/payloads, zero dimensions/payload and level counts exceeding its 16-entry table. Local strict C++17 and ASan/UBSan builds passed. CI pending.

**Next:** continue reconstructing the PNG/CoreGraphics upload and texture state contract plus draw-state setup (projection/blend/scissor) before fixing RenderDevice. A real PVR fixture is still needed before claiming production-file validation.


## PVR parser CI test-fixture correction — 2026-12-10

CI #1480 ran Python tests successfully and completed the existing native suites through the event flags. The new PVR test translation unit exposed two test-only C++ strict-build issues: a misleading-indentation warning in the compact expect helper, and passing the parse result directly to a bool parameter despite its deliberate explicit bool conversion. The test now uses braces and explicit bool conversion. The parser validation and -Werror flags are unchanged.


## PVR parser CI verified — 2026-12-10

CI #1481 passed for main SHA `43f2769e30db9c193a81ed99c72dd51cb28c5dae`: 286 native test groups total (including 7 PVR parser groups), 52 Python tests, and the SDL3 platform build/CTest job. All three jobs succeeded. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48631433959.

The PVR test fixture is synthetic because the separate reduced Library app ZIP used at that historical checkpoint lacked PVR payload files. The full companion source repository now confirms the split PVR archives and 683 extracted PVR paths, but this parser checkpoint still did not test original PVR bytes. No claim of production payload validation or GPU upload is made. The parser is the resource-side prerequisite only.

**Next:** recover the UIImage/PNG upload and global GL render-state setup (projection/blend/scissor/draw order) before defining RenderDevice. A real PVR fixture remains necessary for production-file verification.


## Renderer reverse-engineering checkpoint — actual disassembly pass — 2026-12-10

This checkpoint records the methods actually disassembled in this session, rather than a list of symbols or a visual scan of files.

**Input artifact verified:** Library ZIP SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62, 337 non-directory members, 8,741,356 uncompressed bytes, zero .pvr/.pvrtc members. The Mach-O extracted from Payload/国破れて山河.app/国破れて山河 is 4,047,536 bytes, SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de; its FAT header lists ARMv6 and ARMv7 slices.

**Methods disassembled and compared in both slices:**
- PVRLoader::LoadFromMemory: ARMv7 0xDBCD0, ARMv6 0xDDA68.
- PVRLoader::Submit: ARMv7 0xDBE34, ARMv6 0xDDBD4.
- Texture::loadPvr: ARMv7 0x58CEC, ARMv6 0x5A278.
- Texture::getCoord: ARMv7 0x58858, ARMv6 0x59DCC.
- Texture::filter: ARMv7 0x58964, ARMv6 0x59ED8.
- Texture::draw(float,float,float,float): ARMv7 0x589A0, ARMv6 0x59F1C.
- createTextureFromImage: ARMv7 0x0B528, ARMv6 0x0BE38.

**Concrete findings saved:** PVR v2 header offsets/signature and accepted byte codes 24/25; RGBA PVRTC GL constants; native min-2-block mip-size formulas, 16-entry table and pointer/byte-count entries; per-level glCompressedTexImage2D upload; PVR and UIImage path wrap S/T = CLAMP_TO_EDGE; separate filter helper writes MAG/MIN; CoreGraphics creates width×height×4 RGBA byte storage and uses glTexImage2D; Texture draws a four-index GL_TRIANGLE_FAN using 2D float UV/vertex arrays and two UV permutation flags. The complete evidence/address table and disassembly boundaries are now in docs/RENDERER_NATIVE_PATH_AUDIT.md.

**Important boundary:** no original PVR payload exists in the trimmed ZIP, so no production fixture or GPU upload was tested. The portable PVR parser is a bounded metadata/mip view, not a PVRTC decoder/backend. The bitmap-info argument in the CoreGraphics path is observed as literal 8 but is not assigned a symbolic meaning. Projection, viewport, global blending/scissor/culling, render targets, clear behavior and complete scene draw ordering remain open. Existing IntroductionText line-texture and whole-Mach-O sampler research is already documented in docs/STORY_INTRO_EVENT_ORDER_NOTES.md; this checkpoint links it and does not re-claim it as newly completed.


## Renderer frame lifecycle and gameplay draw order — verified disassembly checkpoint — 2026-12-10

This checkpoint is based on paired ARMv6/ARMv7 disassembly, with function entry addresses and the calls read through their return paths.

**Functions disassembled:**
- EAGLView::createFramebuffer — ARMv7 0x3F64 / ARMv6 0x47E4.
- EAGLView::drawView — ARMv7 0x3C90 / ARMv6 0x4500.
- Manager::Manager — ARMv7 0xDFC20 / ARMv6 0xE1A10.
- Manager::~Manager — ARMv7 0xDF9FC / ARMv6 0xE17DC.
- Manager::draw — ARMv7 0xDF3CC / ARMv6 0xE11A8.
- Scene::Game::draw — ARMv7 0x3E658 / ARMv6 0x3F980.
- Scene::Game::GameSceneDraw — ARMv7 0x3E3F4 / ARMv6 0x3F708.
- Scene::Game::DrawGamePlay — ARMv7 0x3DE00 / ARMv6 0x3F0EC.

**Confirmed and written in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 10–15:**
- Framebuffer creation: one color renderbuffer attachment; completeness check; fixed glOrthof(0,480,320,0,-1,1) on successful creation.
- Per drawView callback: drawable bind, glViewport(0,0,backingWidth,backingHeight), glClear(GL_COLOR_BUFFER_BIT), Manager::update, Manager::draw, bind color renderbuffer, presentRenderbuffer.
- Manager global GL baseline: premultiplied-alpha blend factors ONE / ONE_MINUS_SRC_ALPHA; TEXTURE_2D and BLEND on; VERTEX_ARRAY and TEXTURE_COORD_ARRAY enabled; opaque-black clear color. Destructor disables the matching capabilities/client arrays.
- Manager scene draw gates and one-active-scene virtual draw dispatch.
- Game draw resets the projection matrix to identity and gates GameSceneDraw on Game +0xABC0 > 15.
- GameSceneDraw's selector 0..22 table and the shared Script::DrawEventCtrl/dialog/special-fade tail where applicable.
- DrawGamePlay's map/army/animation/UI helper order, transform input offsets, three conditional animation flags, and script/ChangeBaseUser tail.

The work is not a full renderer: helper-level state mutations, all blend/array changes, scissor/viewport overrides, fade rendering, non-Game scene draw order and physical GPU comparison are still open. The next task is a full GL-state call-site census and bounded disassembly of the state-mutating draw helpers. CI #1483 passed for the preceding code/docs SHA 309069b974bf9ea0abc4492681e643f2175a1da3; this checkpoint is documentation-only.


## Whole-binary GL census and clip-plane trace — verified disassembly checkpoint — 2026-12-10

A paired full-text disassembly pass covered both ARMv7 and ARMv6 slices and assigned every direct GL symbol-stub call to its containing function label.

**Confirmed census:** 264 direct GL call sites and 37 distinct imported GL functions in each slice. All (API, containing function) call frequencies match between ARMv6 and ARMv7. The complete exact count table is in docs/RENDERER_NATIVE_PATH_AUDIT.md section 16. There is no direct glScissor import in either slice; there are 13 glClipPlanef calls.

**Functions disassembled through their call/return paths:**
- ipl::pushClip(CGRect const&) ARMv7 0xAE048 / ARMv6 0xAFA7C.
- ipl::popClip() ARMv7 0xAE02C / ARMv6 0xAFA5C.
- ipl::Graphic::drawLine ARMv7 0x6B0C0 / ARMv6 0x6C850.
- ipl::Graphic::fillRect ARMv7 0x6B1E0 / ARMv6 0x6C980.
- Scene::WarInfo::draw ARMv7 0x8E93C / ARMv6 0x902AC.
- Scene::ChangeBaseUser::pushClip ARMv7 0x9CA3C / ARMv6 0x9E470; its draw cleanup paths also checked.
- Scene::TitlePicker::draw ARMv7 0xBA960 / ARMv6 0xBC3EC.
- Control::NumberPicker::draw ARMv7 0xD64C0 / ARMv6 0xD81E0.
- Control::LargePicker::draw ARMv7 0xEABF0 / ARMv6 0xECAA0.
- Scene::Game::drawMap ARMv7 0x29D8C / ARMv6 0x2AC70.

**Concrete findings:** generic ipl clip helper defines/enables planes 0 and 1, generic pop disables both; several UI helpers use plane 0 only. Graphic::drawLine and fillRect temporarily disable texturing and enable the color client array, then restore texturing and disable the color array. Game::drawMap disables blending for the tile draw pass and enables it before override-map work. WarInfo toggles GL_BLEND around its state rows.

No direct imports for glScissor, blend equation/color, depth, culling, alpha test, polygon offset or stencil APIs were found. This is a direct-import statement only, not a claim that no equivalent behavior can exist indirectly. Full enum/restore audit for every enable/disable and exact clip-plane geometry remain open.

All findings are now in docs/RENDERER_NATIVE_PATH_AUDIT.md sections 16–19. The next bounded task is to decode the remaining GL_ENABLE/GL_DISABLE caller arguments in groups. No graphics backend has been selected.


## All direct GL enable/disable enum arguments — verified checkpoint — 2026-12-10

After the 264-call whole-binary census, every direct glEnable/glDisable argument was traced to its caller in both ARM slices. All 18 glEnable and 18 glDisable sites resolve into three state groups: six GL_TEXTURE_2D, four GL_BLEND and eight GL_CLIP_PLANE0/1 operations on each side. The detailed function grouping is in docs/RENDERER_NATIVE_PATH_AUDIT.md section 20.

All 27 glEnableClientState and 27 glDisableClientState call arguments were also decoded: Manager constructor/destructor supply GL_VERTEX_ARRAY and GL_TEXTURE_COORD_ARRAY; the remaining 25 sites on each side supply GL_COLOR_ARRAY. The 25 caller functions are enumerated in section 20.

Important path details retained:
- NumberPicker has two clip-plane-0 enable sites but one disable site.
- ChangeBaseUser::draw has two separate clip-plane-0 cleanup sites.
- ReplaceItem::draw has a conditional GL_COLOR_ARRAY disable branch; don't assume unconditional state restoration.
- Product::drawProductIcon uses GL_LINES with glLineWidth(1.0), float vertex and float color arrays; this differs from Graphic::drawLine's unsigned-byte color array path.

This closes direct enum arguments, not all state lifetime/early-return behavior or visual parity. The next step is to audit restore paths and condition boundaries in the remaining color-array callers, then finish the clip-plane geometry. Findings are saved in audit section 20.


## Generic clip geometry — verified instruction-level fact — 2026-12-10

Inspected the full ARMv7 ipl::pushClip body at 0xAE048 and ARMv6 body at 0xAFA7C, plus both popClip bodies (0xAE02C / 0xAFA5C). Both agree on the consumed CGRect fields and equations.

pushClip reads CGRect +0x04 (origin.y) and +0x0C (height), computes y+height, and submits:
- GL_CLIP_PLANE0: (0,+1,0,-y)
- GL_CLIP_PLANE1: (0,-1,0,y+height)

It then enables both planes. CGRect +0x00 (x) and +0x08 (width) are not read. Therefore this helper is a vertical y-band clip in its input coordinate space, not a complete rectangle clip. The model-view transform active at each call still affects the resulting eye-space planes.

popClip only disables planes 0 and 1; it does not restore prior plane equations/enable bits and does not maintain a nested stack.

Direct callers in both slices: EventText::drawRight and EventText::drawLeft. Exact addresses and instruction-derived equations are saved in docs/RENDERER_NATIVE_PATH_AUDIT.md section 21. Next: trace normal and unwind pop pairing in those two caller methods, then continue with caller-specific planes. No broader clip rectangle claim is made.


## EventText clip caller bounds and unwind cleanup — verified — 2026-12-10

Inspected both EventText::drawRight and EventText::drawLeft in ARMv6/ARMv7 from GL_COLOR_ARRAY enable through normal return and SjLj unwind landing pad.

Normal path in both methods: popClip disables CLIP_PLANE0/1, then glDisableClientState(GL_COLOR_ARRAY), then frame unregister/return.

Unwind path: the landing pad calls popClip and then __Unwind_SjLj_Resume. There is no GL_COLOR_ARRAY disable between those two operations in these methods. This is only an exception-unwind state-leak possibility; the ordinary path restores the color array. No claim is made about outer catch/cleanup.

The actual caller CGRects are now decoded:
- drawRight: x=20, y=77, width=472, height=90.
- drawLeft: x=148, y=228 - signed32(EventText + 0x20), width=472, height=90.
Since the generic pushClip ignores x/width, these become y-bands 77..167 and dynamic y..y+90 respectively. ARMv6 and ARMv7 values/dataflow match; ARMv6 VFP instructions are retained as raw words where the disassembler does not decode them.

Exact function/call/cleanup addresses and literal-pool derivation are in docs/RENDERER_NATIVE_PATH_AUDIT.md section 22. Next: trace the other direct glClipPlanef callers' exact equations and their cleanup branches; do not assume they use the generic CGRect semantics.


## Full SDL-to-Manager-to-GameEngine composition — implementation checkpoint — 2026-12-10

Refactored `platform/sdl3/game_application_host.hpp`: it now dispatches through `ManagerRuntime::runFrame()`, not directly to `GameEngineRuntime`. The registered `GameEngineScene` owns the inner boundary and keeps GameEngineRuntime update and draw separate under Manager control. Four headless tests now cover platform forwarding/lifecycle plus the end-to-end Manager → GameEngineScene → GameEngineRuntime frame route and explicit missing scene. Verification pending on the current commit.


## Full SDL-to-Manager-to-GameEngine composition — CI verified — 2026-12-10

CI #1493 passed for main code SHA `5ed2c56ba4dfd12b0f26a74162829894922f82ec`. All three jobs succeeded: 286 native test groups (including 9 GameEngineRuntime and 7 ManagerRuntime groups), 52 Python tests, and SDL3 CTest 2/2. The end-to-end application-host test confirms the sequence SDL host callback → ManagerRuntime update → GameEngineScene → GameEngineRuntime update → Manager FPS → Manager draw → GameEngineRuntime draw, with explicit missing-scene reporting. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48643588411.

Next bounded implementation: a top-level GameApplication owner that composes runtime, scene, manager, host bridge and SDL application while keeping game/platform services injected.


## GameApplication top-level owner — implementation checkpoint — 2026-12-10

Added platform/sdl3/game_application.hpp/.cpp. The object owns the GameEngineRuntime, shared GameEngineScene, ManagerRuntime, GameApplicationHost and SDL3 Application in lifetime-safe member order. It registers/selects the configured initial Game scene and exposes start, iterate, run, shutdown, window/error state, manager/runtime access and last-frame diagnostics. GameEngineHost, ManagerRuntimeHost and GamePlatformServices remain required injected dependencies. Three headless tests cover scene registration, end-to-end Manager/Game execution and explicit missing-scene handling. CI pending.


## GameApplication CMake configure correction — 2026-12-10

CI #1495 passed the Python/native jobs but the SDL3 configure step failed before project source compilation. The new hnr_sdl3_platform add_library call contained literal backslash-n text separators, causing CMake to parse STATIC as a source file. The call is now a normal multi-line add_library declaration with both SDL application sources. No C++ test or validation was weakened; CI must rerun from the corrected CMake file.


## GameApplication freemap.dat bootstrap — implementation checkpoint — 2026-12-10

Added `GameApplication::createFromFreeMapFile`: it loads the original 40-section indexed DAT through `FreeMapScenario`, selects an actual map ID, creates an owned `MapState` via `copyMapState`, then constructs/registers the initial Game scene. The scenario/file buffer is temporary; the copied `MapState` retains its opaque spans in owning vectors. The returned factory result carries the top-level, resource-loader and map-copy errors separately. Five bootstrap groups now cover normal actual-ID loading, BASE_DATA/neutral soldier projection, four state head-base seeds, opaque span/tail survival after deleting the source file, invalid IDs and missing-file errors. CI pending.


## Session recovery checkpoint — 2026-12-11 00:08 Europe/Stockholm

**Authoritative implementation baseline**
- Repository: metastigma-translations/HillsAndRiversRemain
- Latest code-bearing commit: `4caa050474179c0b2d5e65555a3b79a20361e443` — `Load actual Free Map scenario into GameApplication bootstrap`.
- Parent of that implementation commit: `d17c949a3d145aeebc11554dd0b2e4e7a9c81215`.
- Successful CI for that exact code state: #1497, run `48645579097`: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48645579097.
- This recovery checkpoint is documentation-only and descends from that implementation baseline; no source files were changed after `4caa050` in the recovery step. On resumption, read the live `main` ref first rather than assuming this code-bearing SHA is still the branch HEAD.

**Recent implementation preserved**
1. `core/engine/game_engine_runtime.hpp`: platform-neutral GameScene update/draw gates and explicit process-handler registry.
2. `core/engine/manager_runtime.hpp`: shared scene registry, active/pending scene IDs, pause, transition callback, FPS update and separate update/draw gates.
3. `core/engine/game_engine_scene.hpp`: adapts GameEngineRuntime to ManagedScene and keeps update/draw separated.
4. `platform/sdl3/game_application_host.hpp`: forwards neutral platform events/lifecycle to injected GamePlatformServices and sends each host frame through ManagerRuntime.
5. `platform/sdl3/game_application.hpp/.cpp`: owns GameEngineRuntime, GameEngineScene, ManagerRuntime, GameApplicationHost and SDL3 Application; registers/selects the initial scene; exposes start/iterate/run/shutdown and frame diagnostics.
6. `GameApplication::createFromFreeMapFile()`: loads an indexed 40-section file via FreeMapScenario, selects the requested actual map ID, uses copyMapState() to create an owned MapState, then creates/registers the initial Game scene. Opaque spans and trailing bytes are copied into owned vectors before the temporary resource loader is destroyed.

**What CI #1497 actually built/tested**
- Python: 52 tests, successful.
- Native C++: 293 test groups, successful. The latest output includes 9 GameEngineRuntime, 7 ManagerRuntime, 4 GameApplicationHost and 5 GameApplication bootstrap groups.
- SDL3 CMake job: built the SDL3 static dependency, `libhnr_sdl3_platform.a`, and three test executables: `test_sdl3_platform_events`, `test_game_application_host`, `test_game_application`.
- CTest: 3/3 passed.
- The CMake build command is explicitly for `hnr_sdl3_platform` and the three tests. It does **not** build a `game_app` executable.

**Important distinction / unfinished application work**
- `platform/sdl3/` contains the SDL application adapter and GameApplication composition, but no `main.cpp` or other production entry point.
- Root `CMakeLists.txt` currently adds the static target `hnr_sdl3_platform` and three test executables. It contains no `add_executable(game_app ...)`.
- GameEngineHost, ManagerRuntimeHost and GamePlatformServices are abstract injected services. No concrete production implementations have been added.
- The GameEngineRuntime process registry is not populated by GameApplication; missing process handlers are intentionally explicit.
- No renderer/device backend is connected. Window creation alone is not playable rendering.
- The five new bootstrap tests construct a temporary **synthetic** 40-section freemap.dat. They verify actual-ID selection logic, a decoded MapState/BaseRuntimeState projection, neutral soldier slot, four STATE_DATA head-base seeds, opaque span/tail ownership after the temporary file is deleted, and invalid-ID/missing-file errors. These five tests do not load a checked-in original freemap.dat or exercise a full game scene on device.
- The separate FreeMapResource implementation had previously been compiled/run against the original freemap.dat; do not conflate that earlier resource validation with the new GameApplication factory tests.

**Failed attempts and corrections retained**
- CI #1495 failed at CMake generation because the GameApplication source-list declaration contained literal backslash-n text. Commit `d17c949a3d145aeebc11554dd0b2e4e7a9c81215` corrected the source list; #1497 later built the library and tests successfully.
- CI #1497 is the latest full verification. Do not restart from the earlier renderer work or repeat the already-verified bridge/Manager/bootstrap implementation.

**Next implementation boundary**
1. Decide and implement a truthful production host/entry point, not empty-success stubs.
2. Keep the executable target separate from the test harness and link it to `hnr_sdl3_platform`.
3. Before claiming a playable app, supply concrete ManagerRuntimeHost and GamePlatformServices implementations, a renderer, and only the native GameEngineHost operations/process handlers already reconstructed. Unsupported processes must remain visibly unsupported.
4. Add a smoke test that uses a real original freemap.dat only when that source asset is made available to the build/test environment; otherwise keep synthetic-fixture tests clearly labelled as such.
5. Record the first concrete game frame and renderer work in this handoff immediately after each successful checkpoint.

This checkpoint supersedes older handoff paragraphs that say GameApplication bootstrap or SDL-to-Manager composition is still pending.


## GameApplication → MapRouteRuntime initialization audit — 2026-12-11

Confirmed from source: createFromFreeMapFile() copies the selected actual Free Map section into an owned MapState. GameEngineRuntime moves that state into MapRouteRuntime, whose constructor initializes StateDataRuntime, BaseRuntimeState, StateBaseTypeCounters and the initial SortedBaseData cache.

The expanded GameApplication test reads those values from the actual application-owned runtime. It asserts the four unconditional STATE_DATA +0x04 head-base seeds; +0x00 team seeds from unsigned prefix bytes 7..10 only when control-flags bit 0x04 is set; unknown Field HQ +0x10/+0x3C[8]; decoded BASE_DATA owner/type/neutral slot; valid owner/type counters; and initialized sorted-base indices. A second factory fixture removes bit 0x04 and checks that all team indices remain unknown. These assertions test wiring already present in the constructors; no second initialization code was added.

Verified code/test commit: `a2b2e1c2654513d032b955d5363c3514edae3748`. CI #1500 passed on the exact SHA: 293 native groups, 52 Python tests and SDL3 CTest 3/3.


## GameApplication runtime initialization test — CI #1500 — passed — 2026-12-11

CI run `48657242673` completed successfully for code/test SHA `a2b2e1c2654513d032b955d5363c3514edae3748`. Native output: 293 groups passed, including 87 MapRouteRuntime, 5 StateBaseTypeCounters, 9 GameEngineRuntime, 7 ManagerRuntime and all existing resource/battle suites. Python: 52 tests passed. SDL3 build: static platform library and three test executables compiled; CTest `sdl3-platform-events`, `game-application-host`, and `game-application-bootstrap` all passed (3/3). The expanded factory test verifies all four STATE_DATA +0x04 seeds, conditional +0x00 team seeds, deliberately unknown Field-HQ values, BASE_DATA owner/type counters, initial sorted cache, and the no-override negative case. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48657242673.


## Production host / process-handler source audit — 2026-12-11

The production-executable boundary was checked against the complete recursive repository tree and the actual host interfaces:

- The repository contains no production C++ translation units or Objective-C/Objective-C++ game-loop source. The `.cpp` files are test programs under `tests/cpp/`; engine and runtime code in `core/` is portable header implementation. Disassembly notes document native behavior but are not source files or callable functions.
- `GameEngineHost` has seven mandatory pure virtual operations: `updateFlagAnimation`, `updateDialog`, `loadMapTexture`, `updateStartAnimation`, `eventCtrl`, `scriptIsRunning`, and `drawCurrentScene`. There is no production implementation in the tree.
- `ManagerRuntimeHost` requires real `startChangeScene` and `updateFps` operations. `GamePlatformServices` requires event, interrupted-input and surface-restored services. GameApplication injects all three service objects; it does not implement them.
- GameEngineRuntime's process-handler table starts empty. GameApplication registers no handlers for native process IDs 0..22. Process 8 is a special host callback; ordinary dispatch returns `process_handler_missing` when no implementation is registered.
- Existing MapRouteRuntime and BattleRuntime code comprises tested portable projections/calculation/application boundaries. Battle-round operations still accept caller-owned native state, callback acknowledgements and RNG; they are not a complete `Scene::Game` process body. `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md` records that live Sound, ItemDrop, EventCheck, PopupSetIn and BGM dispatch need the real callback owner/binding layer.

**Conclusion:** do not add `main.cpp` with empty-success services, an empty process registry disguised as a working game, or guessed UI/render operations. It would produce a windowed shell, not a functioning game. The next required integration input is the source/binding layer that owns `Scene::Game`, Manager scene transitions and the native callback functions; alternatively, the next engineering work must remain a narrowly testable portable contract until those dependencies are available. The previously verified shell/build status remains true; this audit does not claim production-app progress.

CI #1500 verified the preceding code/test commit `a2b2e1c2654513d032b955d5363c3514edae3748` (293 native groups, 52 Python tests, SDL3 CTest 3/3): https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48657242673.


## Process-9 substep — Game +0xA744 TurnEndFunc countdown — implemented, CI pending — 2026-12-11

Added core/game/game_turn_countdown.hpp as a narrow portable projection of the proven countdown portion of TurnEndFunc(). This is a reusable sub-operation for a future process-9 handler, not a claim that updateGamePlay() or the complete TurnEndFunc() is implemented.

It preserves the exact native gates: network clients return before mutation; all other eligible calls decrement the signed 32-bit counter once; logical turnEnd is requested only when the post-decrement value is exactly zero; values <= -7 roll over to 400 at the method tail; network servers request sendTurnEnd only on the exact zero pass. GameStart seeding and suspend raw-value overwrite are separate explicit operations. The helper does not execute turnEnd actions, item timers, AI, Script/EventCheck, sound, or network transport.

Six strict C++ test groups cover the 407-pass fresh and repeated local interval, client/server behavior, suspend restore precedence, negative rollover and machine-width wrap. CI #1512 passed on exact code SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf`: 299 native groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48658850856.

The next process-9 work is not to claim the whole updateGamePlay body. Inventory every ordered callsite in its native body and connect existing battle/army/item/timer kernels only where the complete inputs, gates and callback owner are available. Live Scene::Game callback dispatch remains blocked by the missing production source/binding layer.


## GameTurnCountdownRuntime — CI #1512 verified — 2026-12-11

Code/test SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf` passed all required jobs. Native C++ output: 299 groups, including the new six GameTurnCountdownRuntime groups. Python: 52 tests. SDL3: application static library and its test executables built; CTest `sdl3-platform-events`, `game-application-host`, and `game-application-bootstrap` passed 3/3. The new native target compiled under `-Wall -Wextra -Werror -pedantic`. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48658850856.


## Process-9 substep — generic effect timer pass — implemented, CI pending — 2026-12-11

Added core/game/game_turn_effect_timers.hpp as a pure value transition over explicit caller-supplied raw timer snapshots. It decrements positive STATE_DATA +0x3C slots 0..4 for all four states and positive BASE_DATA +0x30 Shield values across all 100 rows. It preserves Bomb [7], Field HQ [8] and unused slots [5]/[6]/[9]. It returns the exact states whose Speed-up counter reaches zero so a future caller can perform SetArmySpeed(false) for their moving armies; it does not perform that callback or touch ARMY_DATA.

Six strict C++ test groups and a required native CI workflow step were added. CI #1514 passed on exact code/test SHA `6ac88463e7b89185d5b3cf7acb683a34a81b3e06`: 305 native groups, 52 Python tests and SDL3 CTest 3/3. This is a second isolated TurnEndFunc sub-operation, not a complete process-9 handler. It must be composed after the network-client gate and any zero-boundary turnEnd request.


## Process-9 substep — Script timer pass — implemented, CI pending — 2026-12-11

Added core/game/game_script_timer_pass.hpp for the tail Script timer operation in TurnEndFunc(). The caller supplies raw Script +0x0C flags, the aliased Game +0x14 value and the getTimerMax result. The helper applies count-up/count-down signed integer arithmetic and clamps, then returns whether EventCheck(5,0,0,0) must be dispatched. Timer-off leaves the value untouched and skips the event request. It does not own Script, mutate an event descriptor, reserve an event or run EventCtrl.

Six native test groups and a required CI step were added. CI #1515 passed on exact code/test SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`: 311 native groups, 52 Python tests and SDL3 CTest 3/3. This is a third isolated TurnEndFunc sub-operation; process 9 and the live Script callback owner remain unimplemented.


## TurnEndFunc isolated sub-operations — CI #1512–#1515 verified — 2026-12-11

Three independent TurnEndFunc primitives are now represented by strict portable helpers:
1. `GameTurnCountdownRuntime`: +0xA744 client/server gate, exact-zero turnEnd request, <= -7 to 400 rollover, GameStart seed and suspend override. Six tests; CI #1512 passed (299 native groups).
2. `GameTurnEffectTimerPass`: positive STATE_DATA +0x3C[0..4] and BASE_DATA +0x30 decrement, preserving logical-turn/unused slots and returning Speed-up expiry. Six tests; CI #1514 passed (305 native groups).
3. `GameScriptTimerPass`: Script +0x0C flags, aliased Game +0x14 update, count-up/count-down clamp and type-5 EventCheck request. Six tests; CI #1515 passed (311 native groups).

CI #1515 passed for the exact combined code/test SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`: 311 native C++ groups, 52 Python tests, SDL3 application library build and CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48659989721.

These are three sub-operations of TurnEndFunc(), not a full TurnEndFunc implementation, not a process-9 handler and not a playable application. Speed-up expiry now has a separate MapRouteRuntime method that applies the native 30-row owner/progress scan and calls the existing SetArmySpeed(false) calculation in row order; the caller must invoke it from the per-state expiry flags. Remaining composition work includes sourcing/committing the actual STATE_DATA/BASE_DATA timer snapshots, executing logical `turnEnd()` actions, dispatching EventCheck/Script and preserving the full TurnEndFunc order.


## Speed-up expiry → moving army recalculation — implemented and CI #1520 verified — 2026-12-11

`MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(stateIndex)` connects the already implemented native `SetArmySpeed(index,false)` formula to the confirmed TurnEndFunc Speed-up expiry scan. The caller invokes it only when `GameTurnEffectTimerPass.speedUpExpired[stateIndex]` is true (the STATE_DATA +0x3C[0] transition 1→0).

The runtime scans at most native ARMY_DATA rows 0..29 in ascending slot order, selecting only configured rows with owner +0x00 equal to the expired state and signed progress +0x1C >= 0. For each candidate it calls `updateArmySpeed(slot, 0, false)`, which uses current owned raw-type-2 base counts for `GetUpParam(owner,2)`, removes the +200 Speed-up contribution, scales progress proportionally and recalculates +0x20/+0x24. It does not restart the route. The result reports candidate/applied counts and the first failed slot; earlier successful per-army updates remain applied, matching the native sequence of individual calls.

Four native tests cover: exact owner/moving filters and the changed speed threshold; the 30-record scan bound; invalid owner/no-candidate behavior; and sequential partial completion when a later army row has an invalid chain selector. CI #1520 passed on exact source/test SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4`: 315 native groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48661141426.

This method is not automatically called by GameTurnEffectTimerPass or process 9. The actual STATE_DATA/BASE_DATA timer snapshot owner and TurnEndFunc caller still need to supply the per-state expiry flags and invoke the method at the native point.


## Logical turn-end Bomb / Field-HQ timer loop — implemented, CI pending — 2026-12-11

Added core/game/game_logical_turn_timed_effects.hpp as a pure caller-driven transition for the Bomb slot 7 and Field-HQ slot 8 block inside `turnEnd()`. It preserves the `Game +0xA850 == -1` gate and entered-state mask, processes states in native 0..3 order, returns BombAnimation target IDs when the Bomb timer expires with a non-minus-one target, and returns AddSoldier requests for each positive Field-HQ duration before decrement/target-clear. The primary-HQ reinforcement amount is supplied by the caller; no formula, target index or callback is guessed.

Six strict tests and a required native CI workflow step were added. CI #1522 passed on exact code/test SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native groups, 52 Python tests and SDL3 CTest 3/3. This helper is a logical-turn operation; it is deliberately not folded into the per-TurnEndFunc-pass countdown/timer helpers. It does not execute EventCheck, sound, AddSoldier, BombAnimation, Bomb resolution or the later Bombard/Fort/Gold-Mine calls.


## Logical turn-end Bomb / Field-HQ timer substep — CI #1522 verified — 2026-12-11

`LogicalTurnTimedBaseEffects` passed six strict native test groups in CI #1522 on exact code/test SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native C++ groups, 52 Python tests and SDL3 CTest 3/3. It represents the `Game +0xA850 == -1` and entered-state gates, Bomb slot-7 decrement/expiry sentinel/target collection, and Field-HQ slot-8 AddSoldier request/decrement/target clear. It does not execute the logical turn-end callback sequence or the Bombard/Fort/Gold-Mine processors. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48662007797.


## Logical turn-end reinforcement calculation — implemented and CI #1525 verified — 2026-12-11

Added `core/game/turn_end_reinforcement.hpp` and `MapRouteRuntime::calculateTurnEndReinforcement(stateIndex, slice)`. The runtime adapter snapshots the current 100 BASE_DATA type/owner pairs from mutable `BaseRuntimeState`, reads STATE_DATA base-type counter `[6]` from `StateBaseTypeCounters`, and calls the existing architecture-specific `battle::getUpParamForState(slice,state,0,records)` aggregator.

The native integer operation order is retained exactly:

`baseAmount = trunc_toward_zero(GetUpParam(state,0) / 100) + 3`

`reinforcementAmount = trunc_toward_zero(baseAmount * (goldMineCount + 2) / 2)`

ARMv6 and ARMv7 GetUpParam selector-0 tables are intentionally distinct. The regression fixture with two type-0 bases, one type-2 base and two type-6 Gold Mines produces ARMv6 GetUpParam 250 → base amount 5 → reinforcement 10; the ARMv7 table produces GetUpParam 3 → base amount 3 → reinforcement 6. The four test groups also cover the Gold Mine 0/1/2/3 multiplier sequence, updated aggregation after a Gold Mine changes owner, and safe rejection of invalid state/base type inputs.

CI #1525 passed on exact source/test SHA `e83cd96386b116cd219995f1e4a4c04990abff7a`: 325 native groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48680566137.

Scope boundary: this helper calculates and returns the reinforcement amount only. It does not write the primary HQ soldier slot, apply AddSoldier's 999 cap/Sally Base adjustment, update dispatch-pool +0x8C through the AddSoldier call, or commit a Field-HQ request. `LogicalTurnTimedBaseEffects` can carry the calculated amount in its Field-HQ request, but the live `turnEnd()` caller and native AddSoldier adapter remain separate integration work.


## Native AddSoldier algorithm and MapRouteRuntime adapter — implemented and CI #1527 verified — 2026-12-11

The supplied original universal Mach-O was rechecked from `Hills and Rivers Remain.zip` (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`). ARMv6 and ARMv7 bodies agree: `Scene::Game::AddSoldier(int,int,int)` at ARMv6 `0x13E9C–0x14080`, ARMv7 `0x13454–0x13638`; `GetSoldier(int) const` at ARMv6 `0x13B24–0x13E98`, ARMv7 `0x130DC–0x13450`.

Added `core/game/add_soldier_runtime.hpp`, the pure `calculateNativeAddSoldier(...)` transition, and `MapRouteRuntime::applyNativeAddSoldier(...)`. It preserves native operation order: owner-dependent floor (1 on the state's own base, otherwise 0), per-base cap 999, faction-wide `GetSoldier(state)` cap 999 using every occupied BASE_DATA row's matching soldier slot plus all 30 owner-matching ARMY_DATA +0x08 values, followed in Game mode selector 2 by the combined base+Sally-army cap of 100. A nonzero Game +0xA698 flag adds the provisional row at Game +0xABB8; a zero flag contributes no army soldiers. Finally, the same delta applied to BASE_DATA +0x08+4*state is added to +0x8C. Pending-send +0xA0 is unchanged. State -1 returns before mutation.

The runtime deliberately requires all 30 ARMY_DATA rows as an explicit caller snapshot; an unknown row is an error, never assumed empty. It reads the Sally flag and provisional index from `SallyModeRuntimeState`, stages the calculator result, then commits the already-calculated final slot/pool through the existing state writer. It does not silently treat the partially configured route vector as a complete native ARMY_DATA table.

Nine native test groups cover the owner floor, neutral no-op, per-base cap, faction-wide GetSoldier 999 cap, Sally selector/flag behavior and cap ordering, incomplete snapshot rejection, final BASE_DATA/+0x8C commit, preserved +0xA0, and signed 32-bit arithmetic. CI #1527 passed on exact source/test SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native C++ groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48682145591.

Remaining integration boundary: the live logical `turnEnd()` caller must supply the complete ARMY_DATA snapshot and call this API for a valid primary HQ and any active Field-HQ request at the native point. The portable engine still does not claim a complete process-9/turnEnd dispatcher or playable game.


## Fort / Gold Mine logical-turn processors — implemented and CI #1537 verified — 2026-12-11

Paired ARMv6/ARMv7 `BASE_DATA::BASE_DATA()` instructions confirm `BASE_DATA +0x24=0` and `+0x30=0` at construction (ARMv6 `0x6CE78` / `0x6CE84`; ARMv7 `0x6B6C4` / `0x6B6D0`). `BaseRuntimeState` now retains the generic optional `turnEndCounter24` with constructor seed zero and Shield duration `+0x30` with constructor seed zero; explicit setters remain available for raw suspend/runtime overlays.

Added `MapRouteRuntime::applyTurnEndFortAndGoldMine()`. It preflights eligible rows/counters, runs the native Fort scan before the Gold Mine scan, increments `+0x24` with native signed 32-bit word semantics, converts owned type-5 rows to type 1 only when the incremented value is >4 (five turns), and type-6 rows to type 7 only when it is >2 (three turns). It transfers the matching STATE_DATA type counters and returns `PopupSetIn(1,-1,-1)` / sound-15 request counts for Fort; the helper does not execute UI/audio. It does not invoke Bombard or the full logical turnEnd call sequence.

Five new test groups cover constructor zeros, exact Fort and Gold Mine thresholds, ownership/type filtering, type-counter transfers, and atomic invalid-owner rejection. CI #1537 passed exact SHA `478ed1c02b62453a3dfa5c516c5432e357737af6`: 339 native C++ groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48683606989.

Live `turnEnd()` still needs to invoke the helper at the unconditional post-state point, execute Bombard before it, dispatch returned PopupSetIn/sound requests, and refresh SortedBaseData in native order.

## Entered-state turnEnd reinforcement orchestration — implemented and CI #1553 verified — 2026-12-11

Added `MapRouteRuntime::applyTurnEndReinforcementPass(slice, gameA850, enteredStateMask, gameModeSelector, sallyMode, armySnapshot)`. It composes the previously isolated pieces into the gated four-state portion of `Scene::Game::turnEnd()`: reads the live `StateDataRuntime` fields, calculates exactly one architecture-specific reinforcement amount per entered state, decrements/marks Bomb slot 7, applies the amount to the primary +0x04 HQ via native `AddSoldier`, applies that same amount to an active Field-HQ +0x10 target after the primary HQ, then decrements Field-HQ slot 8 and clears its target at zero. The same full 30-row ARMY_DATA snapshot and raw Game/Sally inputs are passed to both AddSoldier calls. Runtime changes are staged on a copy and committed only when all required calculations/writes succeed.

Bomb expiry returns target-index requests for the later BombAnimation position collection; it does not play animation. The helper does not execute `turnEnd()` entry sound/EventCheck/turn counter, Bombard, Fort/Gold-Mine post-processors, PopupSetIn/sound, or SortedBaseData refresh. The live process-9 handler/caller is still not connected, so this is the entered-state orchestration boundary, not a complete `turnEnd()` dispatcher.

Four new strict native groups cover primary plus Field-HQ application with one shared amount, final Field-HQ turn before clear, Game gate/entered-state mask behavior, and atomic failure on incomplete ARMY_DATA. CI #1553 passed exact SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native C++ groups, 52 Python tests and SDL3 CTest 3/3. `MapRouteRuntime` suite: 97 groups. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48691914790.


## BASE_DATA native world positions and BombAnimation target resolution — implemented and CI #1560 verified — 2026-12-11

Direct ARMv6/ARMv7 disassembly closes the missing coordinate source. `MapData::indexToMatrix(index)` returns `column=index%10`, `row=index/10` for the native 100-entry array (ARMv7 `0x6B7FC`, ARMv6 `0x6CFC0`; reciprocal-division constant `0x66666667`). `MapData::LoadMapData` stores these matrix coordinates into BASE_DATA +0x7C/+0x80 and derives world floats: `+0x84 = float(column*160+240)`, `+0x88 = float(row*144+160)`. It assigns all 100 records, including unoccupied slots.

`BaseRuntimeState` now retains the exact matrix/world position in `BaseNativePosition`; `MapRouteRuntime::baseNativePosition(index)` exposes it. On Bomb slot-7 expiry, `applyTurnEndReinforcementPass` resolves each non--1 target index to the native +0x84/+0x88 world point and returns `bombAnimationPositions` in state/target order. Invalid target indices fail before the staged runtime is committed. It still does not call `BombAnimation::play()` or load textures; those are presentation callbacks.

Three strict tests cover grid corners (0, 9, 10, 99), a real Bomb target resolution (index 23 → `(720,448)`), and atomic rejection of an invalid Bomb index. CI #1560 passed exact SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests and SDL3 CTest 3/3; MapRouteRuntime has 100 groups. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48693014353.

The position and timer outputs are ready for a host-side BombAnimation operation. The live process-9/turnEnd owner, BombAnimation resource/setup/play, turnEnd entry callbacks, Bombard and Fort/Gold-Mine dispatch remain separate integration work.


## Current implementation checkpoint — Bomb item resolver — CI verified — 2026-12-11

**Source/test baseline:** `6b0173ce05e8044a082efdf592d32b3f8ba3e8a2`. Current branch: `main`.

**Verified CI:** run [48739795849](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48739795849), conclusion success. Python 52/52; native C++ 352 checks across the executable suites; MapRouteRuntime 105 groups; SDL3 CTest 3/3.

**What is now implemented**
- `StateDataRuntime` preserves Bomb variant STATE_DATA +0x0C through suspend restore/export; target +0x08 and timer slot 7 remain distinct.
- `BombItemRuntimeState` explicitly carries Game +0xA806, raw +0xA808/+0xA80C counters and ArmyInit's Game +0xA800 match field.
- `MapRouteRuntime::applyBombItemUpdateAfterAnimation()` implements the ordered four-state/five-slot update from paired ARMv6/ARMv7 disassembly: tier arithmetic, Sally temporary-army input, shared reduction/owner clamp, counters, ordinary direct slot/pool subtraction, the special active Sally slot, ArmyInit cleanup, the BASE_DATA +0x1C attacker-slot check, Bomb target/timer clearing and final A806 reset.
- The BASE_DATA +0x1C cleanup reads that base's soldier slot at +0x08 + 4*attackerState. It does not inspect ARMY_DATA. Do not regress this distinction.
- Ordinary slots have no universal zero floor; Sally garrison branches alone have their two native lower-bound rules. Tests cover both the allied-owner zero floor and active-owner minimum-one case, plus saturation of both raw counters at 99999.

**Host/integration boundary — still open**
- The method does not call `BombAnimation::update()`, load resources or play the animation. The caller must update BombAnimation and supply the native queue/list gate.
- No live `Scene::Game::update()` callback is connected to this new resolver yet; Game globals and the provisional ARMY_DATA row must be supplied by the host.
- The existing `turnEnd()` runtime remains separate: timer expiry and target-position collection are implemented, but they are not the subsequent Bomb five-slot resolution.

**Completed in the next checkpoint below:** the post-lava stage now executes Lava → BombAnimation update/list gate → portable Bomb resolver → WarInfo in native order. The current process-9 handler and live host/snapshot adapter remain open.


## GamePlay post-lava Bomb stage — implemented and CI verified — 2026-12-11

Added `GamePlayPostLavaHost` and `GameEngineRuntime::runGamePlayPostLavaStage()`. The stage's host boundary preserves the confirmed native ordering at the exact updateGamePlay insertion point: `updateLavaAnimation()`; inspect Game +0xA806; if active, call `BombAnimation::update()`, inspect the animation list and resolve through `MapRouteRuntime::applyBombItemUpdateAfterAnimation()`; then always call `WarInfo::update()`. Zero +0xA806 skips the Bomb animation call; an empty list leaves +0xA806 and STATE_DATA pending.

`GameEngineRuntime` now owns the raw Bomb counter/flag projection and the Sally global projection and exposes them for the live adapter to hydrate/commit. Four strict GameEngineRuntime test groups cover inactive flag, empty queue, successful mutation/order and unknown flag.

GitHub Actions run [48770765235](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48770765235) passed on source/test SHA `8fb4271aef247f5acc197e564bdf78b552fc74c7`: native 356 groups total, including GameEngineRuntime 13 and MapRouteRuntime 105; Python 52/52; SDL3 CTest 3/3.

**Still open:** this stage is callable by a future process-9 handler but is not itself registered as a complete process 9. There is no concrete GamePlayPostLavaHost for the live Game/BombAnimation objects and no live snapshot/commit path yet. The broader updateGamePlay body and preceding TurnEndFunc/SetGameEnd/Bombard sequence are not claimed implemented.

**Next:** attach `TurnEndFuncRuntime` to `GameEngineRuntime` as the engine-owned countdown/pass state, then compose it with the post-lava Bomb stage inside a process-9 owner shell without registering a false-success partial handler. Keep `turnEnd()`'s host callback, the complete 30-row ARMY_DATA Speed-up refresh, full network sorted base/army refresh and send, preceding SetGameEnd/Bombard calls, and live Game/BombAnimation snapshot/commit as explicit open host boundaries.

## TurnEndFunc process-pass timer snapshot — implemented and CI verified — 2026-12-11

`StateDataRuntime` projects and suspend-restores/exports STATE_DATA +0x3C[0..4]; `BaseRuntimeState` exposes BASE_DATA Shield +0x30. `MapRouteRuntime` now provides `captureProcessPassTimerSnapshot()` and an atomic `commitProcessPassTimerSnapshot()` over all 20 state counters and 100 base Shield words. Bomb/Field-HQ logical-turn slots 7/8 remain independent and untouched.

Two strict MapRouteRuntime groups verify signed restore/export, slot bounds, full snapshot capture, pure decrement, Shield expiry outputs and commit isolation. CI run [48774645630](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48774645630) passed exact source/test SHA `32bff1652638c2072b6f7c75c210e5438da042da`: 358 native groups total, including MapRouteRuntime 107; Python 52/52; SDL3 CTest 3/3.

**Still open:** the bridge only returns Speed-up expiry and Shield expiry information from the pure transition. It does not invoke SetArmySpeed. The route projection can have unconfigured ARMY_DATA rows, so it is not a complete 30-row snapshot.

**Next:** implement the ordered TurnEndFunc coordinator around GameTurnCountdownRuntime, process-pass timer capture/commit, GameScriptTimerPass and explicit host callbacks. Keep the missing complete ARMY_DATA adapter and live turnEnd/Bombard callbacks visible; do not imply process 9 is complete.

## TurnEndFunc pass coordinator — implemented and CI verified — 2026-12-11

Added `core/game/turn_end_func_runtime.hpp::runTurnEndFuncPass()` and split `GameTurnCountdownRuntime` into native-order `beginPass()` / `finishPass()` phases. The coordinator handles Network-client early return, exact-zero logical-turn callback, complete per-pass state/Shield timer snapshot commit, ordered Speed-up expiry host requests, Script timer write followed by EventCheck(5), tail rollover and Network-server zero-boundary SortedBaseData/send callbacks.

Five new groups passed CI [48775465701](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48775465701) on exact source/test SHA `1dc71d8cfd508678e3d6b847ea0e1c45cf3e0073`: 363 native groups total (MapRouteRuntime 107; TurnEndFunc/countdown 11), Python 52/52, SDL3 CTest 3/3.

**Still open:** coordinator callbacks are injected, not live-bound. The logical `turnEnd()` owner, complete 30-row ARMY_DATA SetArmySpeed refresh, full native sorted base/army network tail, actual sendTurnEnd host, and full process-9 body are not yet connected. The previously implemented post-lava Bomb stage remains a separate callable operation.

**Next:** implement fixed-size 30-row ARMY_DATA raw import/export in `MapRouteRuntime`, including owner -1/empty rows; make `refreshArmiesAfterSpeedUpExpires()` reject any route vector that is shorter than 30 or has an unconfigured row instead of skipping it. Add strict tests for complete round-trip, neutral records, short table, and one missing row. Then wire the coordinator's Speed-up expiry to this complete runtime path rather than an injectable no-op callback. Preserve all fourteen raw words per row.

## Native-order process-9 shell — implemented and CI verified — 2026-12-11

Added `GamePlayProcess9Host`, `GamePlayProcess9Result` and `GameEngineRuntime::runGamePlayProcess9()`. It sequences `updateCharacter()` → conditional `updateComputer()` (skipped for selector 5) → engine-owned TurnEndFunc coordinator → `SetGameEnd()` → per-update `BombardFunc()` → post-lava Lava/Bomb/WarInfo stage. A Network client whose TurnEndFunc returns at its native entry guard continues through the enclosing GamePlay tail. Unknown required TurnEnd inputs and unknown/incomplete Bomb inputs are explicit failures; the Bomb method's following WarInfo update still executes.

Four new GameEngineRuntime groups cover local operation order, Network-client continuation, TurnEnd input failure without later callbacks, and Bomb input failure without false success. CI run [48778371256](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778371256) passed exact source/test SHA `4a82088766eec0f1fda92dc87cfef78323471e70`: native 368 groups total (GameEngineRuntime 18; MapRouteRuntime 107; TurnEndFunc/countdown 11), Python 52/52, SDL3 CTest 3/3.

**Not complete:** the shell is not registered in the GameScene process table. `GamePlayProcess9Host` implementations are still injected, not live-bound. `updateCharacter`/BattleFunc, AI, logical `turnEnd`, full 30-row ARMY_DATA speed refresh, full network sorted base+army/send tail, `SetGameEnd`, `BombardFunc`, BombAnimation resource/playback and live Game snapshot/commit remain open.

**Next:** move the process-pass timer snapshot read to after the exact-zero logical `turnEnd()` callback (retaining a read-only preflight before countdown mutation), and test that timer/Shield changes produced by `turnEnd()` feed the immediately following process-pass timer loop.

## TurnEndFunc post-turnEnd timer snapshot ordering — implemented and CI verified — 2026-12-11

Corrected `runTurnEndFuncPass()` so the pre-countdown snapshot is read-only preflight only. On the exact-zero countdown path, the host logical `turnEnd()` runs first; then the coordinator captures fresh STATE_DATA `+0x3C[0..4]` and Shield `+0x30` values for the per-pass timer loop. The regression mutates Speed-up 1→5 and Shield 1→3 inside the turnEnd callback and proves the following pass stores 4 and 2, rather than decrementing the stale pre-turnEnd values.

CI run [48778833142](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778833142) passed exact SHA `1786fc2c9dc01bf1cf14a0b47c79b9d5c6a66ca2`: 368 native groups, Python 52/52, SDL3 CTest 3/3.

**Next:** map the existing engine/platform host service ownership and design the minimal live process-9 snapshot/commit adapter. Keep process 9 unregistered until each required callback and complete 30-row ARMY_DATA snapshot has a real implementation.

## Live GamePlay host ownership boundary — confirmed — 2026-12-11

Inspected the actual SDL and engine interfaces. `GamePlatformServices` only handles platform events, transient input cancellation and surface restoration. `GameApplicationHost` forwards those calls and runs ManagerRuntime. `GameApplication` owns the portable runtime/scene/manager/application but receives GameEngineHost and platform services by reference; it does not own a native Game model. `GameEngineScene` merely forwards update/draw.

`GameEngineHost` only exposes flag animation, dialog, map texture, start animation, EventCtrl, Script-running state and scene draw. No live process-9 state snapshot or GamePlay callbacks are available. The previously added `GamePlayProcess9Host` therefore remains an injection contract, not a concrete SDL/Game host; process 9 must remain unregistered.

**Next:** audit the portable MapState/BaseRuntimeState/StateDataRuntime/ArmyRouteState/SallyModeRuntimeState import/export APIs and identify what a complete lossless GamePlay snapshot requires, especially full ARMY_DATA[0..29] and opaque data preservation. Then define the separate Game-world bridge without expanding the SDL event-service interface.

## Complete ARMY_DATA image requirement for TurnEndFunc Speed-up refresh — confirmed — 2026-12-11

`ArmyRouteState::RawWords` is already a full native 14-word row. The problem is import coverage: `configureArmySlot()` rejects owner -1, `restoreArmyRecordRawWords()` only works on configured rows, and `refreshArmiesAfterSpeedUpExpires()` truncates to `min(slotCount,30)` and skips missing rows while returning success. It can silently treat an incomplete route vector as if no additional active ARMY_DATA rows exist.

**Completed:** `MapRouteRuntime` now imports/exports the complete 30×14-word native ARMY_DATA image, including neutral rows, and TurnEnd Speed-up expiry rejects incomplete/wrong-sized tables before scanning. CI [48780786172](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48780786172) passed exact SHA `ff57371641d6e6bd5d684a519350a6d43a01cd5d`: 371 native groups, Python 52/52, SDL3 CTest 3/3.

**Completed:** `runTurnEndFuncPass()` now calls `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires()` directly for each expired state in ascending order, stores all per-state results, and preflights a complete 30-row image before countdown mutation when required. Missing Army data or a native SetArmySpeed row failure returns `army_speed_refresh_failed`; there is no injectable Speed-up callback.

**Next:** define the lossless live Game-world snapshot bridge for the full native BASE_DATA and STATE_DATA arrays. Current `BaseRuntimeState` / `StateDataRuntime` are field projections, not complete raw records; preserve unmodeled words during import/commit. Map the exact ownership boundary into a separate GameWorld host rather than the SDL platform event service. Keep process 9 unregistered until live Battle/AI/turnEnd/SetGameEnd/Bombard/BombAnimation/WarInfo owners and raw Game/Script/Army/Base/State data can be supplied and committed.

## Complete native ARMY_DATA import/export and strict Speed-up refresh — implemented and CI verified — 2026-12-11

Added fixed `NativeArmyDataSnapshot` (`30 × 14` signed words) import/export to `MapRouteRuntime`. The import accepts owner -1 empty records; export and `hasCompleteNativeArmyDataSnapshot()` require all thirty known rows. `refreshArmiesAfterSpeedUpExpires()` now rejects short, oversized or partially unknown tables before scanning, and processes exact native rows 0..29 in order. The separate SetBaseUser raw-type-2 collector was kept on its existing contract to avoid changing that separate path.

Three MapRouteRuntime groups verify full raw round-trip, incomplete/wrong-sized image rejection, and sequential matching-moving-row refresh. The SpeedUpExpiryArmyRefresh suite now uses complete native snapshots. CI run [48780786172](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48780786172) passed on exact SHA `ff57371641d6e6bd5d684a519350a6d43a01cd5d`: 371 native groups, Python 52/52, SDL3 CTest 3/3.

**Completed:** `runTurnEndFuncPass()` now calls `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires()` directly for each expired state in ascending order, stores all per-state results, and preflights a complete 30-row image before countdown mutation when required. Missing Army data or a native SetArmySpeed row failure returns `army_speed_refresh_failed`; there is no injectable Speed-up callback.

**Next:** define the lossless live Game-world snapshot bridge for the full native BASE_DATA and STATE_DATA arrays. Current `BaseRuntimeState` / `StateDataRuntime` are field projections, not complete raw records; preserve unmodeled words during import/commit. Map the exact ownership boundary into a separate GameWorld host rather than the SDL platform event service. Keep process 9 unregistered until live Battle/AI/turnEnd/SetGameEnd/Bombard/BombAnimation/WarInfo owners and raw Game/Script/Army/Base/State data can be supplied and committed.

## Direct TurnEnd Speed-up Army refresh — implemented and CI verified — 2026-12-11

Removed `TurnEndFuncHost::refreshArmySpeedAfterExpiry()`. `runTurnEndFuncPass()` calls `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(state)` directly in ascending state order, storing the full `SpeedUpExpiryArmyRefreshResult` per state. It preflights complete 30-row raw ARMY_DATA whenever a Speed-up may expire or the current pass enters logical `turnEnd()`. An incomplete image returns `army_speed_refresh_failed` before countdown mutation or turnEnd; any native row-level SetArmySpeed failure also returns that status with exact result/failed row.

The coordinator fixture proves a matching moving Army row's progress threshold is changed; engine and process-9 fixtures prove no Speed-up host callback is used; another test proves incomplete Army input is rejected before countdown/timer writes. CI [48781646168](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48781646168) passed exact SHA `a090ba8b414fc583923ab094ba34853c60189468`: 372 native groups (GameEngineRuntime 18; MapRouteRuntime 110; TurnEnd/countdown 12; SpeedUpExpiryArmyRefresh 4), Python 52/52, SDL3 CTest 3/3.

**Still open:** this only updates the portable `ArmyRouteState` image. A live Game owner must still import the actual 30 native ARMY_DATA rows. Likewise full native BASE_DATA/STATE_DATA raw records are not yet owned by the portable runtime, and the complete GamePlay host remains injected/unregistered.

**Next:** implement the lossless live Game-world snapshot bridge for full BASE_DATA and STATE_DATA raw records while preserving opaque words; then connect actual Game/Script/Army/Base/State import and commit to the caller-driven process-9 shell without moving game logic into SDL platform services.

## Complete BASE_DATA native raw snapshot — implemented and CI verified — 2026-12-11

Added `NativeBaseDataRecord` / `NativeBaseDataSnapshot` for exactly 100 × `0xB4` bytes and explicit little-endian byte/word/float helpers. `MapRouteRuntime` stages a full import, validates narrowed fields, restores existing mutable/base/map/reservation/dispatch projections and refreshes owner type counts/sorted-base data. Export begins with the original raw image and overlays known runtime-owned fields; opaque/padding bytes remain untouched.

Three regression groups cover byte-for-byte 100-record round-trip, projection overlays with opaque-byte preservation, and atomic invalid-link rejection. CI run [48783782464](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48783782464) passed exact source/test SHA `acb530e957ae758d3aacde485efa17f64aee51e7`: 375 native groups (MapRouteRuntime 113), Python 52/52, SDL3 CTest 3/3. Technical record: `docs/BASE_DATA_NATIVE_SNAPSHOT.md`.

**Still open:** the raw image is externally supplied; no concrete Game-world owner commits it to live native memory. Full STATE_DATA in-memory raw images and the live Game host remain incomplete.

**Next:** implement fixed four-record STATE_DATA backing at `0xAC` bytes per record. Keep it separate from `StateDataSuspendRecord` (40 words) and overlay only the known team/head/Bomb/Field-HQ/process-pass/base-type-counter fields while preserving all other STATE_DATA words.

## AddSoldier Army input is now derived from owned ARMY_DATA — implemented and CI verified — 2026-12-11

`MapRouteRuntime::copyAddSoldierArmySnapshot()` derives all 30 AddSoldier owner/+0x08 rows from its owned `ArmyRouteState` table, including known empty owner -1 records. It rejects a table with any unconfigured row and leaves caller output unchanged. `applyTurnEndReinforcementPass()` no longer accepts an externally supplied second army list; it captures the AddSoldier view only when the current state mask and HEAD/Field-HQ data show an AddSoldier operation will run.

The new regression proves exact active/empty row projection and failure on unknown data. Existing entered-state fixtures now import their complete raw ARMY_DATA image. CI #1655 passed exact SHA `0f639ef8265417385069ff59e15c51e1dd4c4b1d`: 379 native groups, Python 52/52, SDL3 CTest 3/3.

**Next:** compose logical `turnEnd()` in a separate caller-driven coordinator, including entry sound/EventCheck/turn counter, entered-state reinforcement and BombAnimation request, then unconditional Bombard/Fort/Gold-Mine operations. Preserve the native interleaving of Fort popup/sound before the Gold Mine scan.

## Caller-driven logical turnEnd coordinator — implemented and CI verified — 2026-12-11

Added `core/game/logical_turn_end_runtime.hpp::runLogicalTurnEnd()` and `GameEngineRuntime::runLogicalTurnEnd()`. The coordinator takes raw Game +A7F8/+A850/+A7EC/+A7E4 values explicitly, stages the entered-state reinforcement/Bomb/Field-HQ operation, validates Fort/Gold-Mine prerequisites and then preserves the recovered call order: SE3 → EventCheck(4,1,0,0) → +A7F8 increment → entered-state commit → conditional BombAnimation texture/positions/play and +A806=1 → unconditional Bombard → Fort conversion with per-Fort PopupSetIn/sound15 → Gold Mine conversion.

All external sound, EventCheck, BombAnimation, Bombard and PopupSetIn actions are pure virtual `LogicalTurnEndHost` operations. The coordinator rejects unknown Game globals, incomplete AddSoldier ARMY_DATA, invalid Bomb targets or invalid Fort/Gold Mine inputs before entry side effects. Three new GameEngineRuntime groups test the full sequence, the closed entered-state gate with unconditional tail, and no-side-effect rejection on incomplete Army input.

CI #1658 [48789346378](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48789346378) passed exact implementation SHA `68b4e5226f287aef00cb4664dfc7bc5dd86fb2a9`: 383 native groups, Python 52/52, SDL3 CTest 3/3.

**Not complete:** the coordinator is caller-driven and not attached to a live Game/Script owner or registered in process 9. Native sound playback, real EventCheck/Script queue, BombAnimation resource/object, Bombard implementation and PopupSetIn service remain external. The full process-9 owner also still requires real BattleFunc, updateComputer, SetGameEnd and WarInfo implementations.

## Engine-owned selected Game globals — implemented and CI verified — 2026-12-11

`GameEngineState` now stores the selected logical-turn fields Game +0xA7F8, +0xA850 and +0xA7EC as optional values (unknown remains unknown). Existing `dialogExceptionValue` is the single source for Game +0xA7E4, shared by the outer dialog exception gate and logical-turn AddSoldier selector; no duplicate mode field was added.

`GameEngineGlobalsSnapshot` captures/restores that GameEngineState together with Game +0xA744, the BombItem raw projection (+0xA806/+0xA808/+0xA80C/+0xA800) and the Sally raw projection. `GameEngineRuntime::runLogicalTurnEnd(slice,host)` now builds `LogicalTurnEndGameFields` internally from its owned values and persists the +0xA7F8 increment back to engine state.

A new GameEngineRuntime regression verifies the selected Game fields, countdown, Bomb and Sally optionals round-trip exactly. The three logical-turn tests now invoke the engine-owned overload and assert its persisted +0xA7F8 write. CI run [48792149649](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48792149649) passed exact source/test SHA `8061ae74381c1f8e5cb9d5c1f9000d19a085325e`: 384 native groups, Python 52/52, SDL3 CTest 3/3.

**Boundary:** this is a selected-field projection and import/export API, not a byte image of the full Game object and not a concrete native Game/Script owner. `NativeMapWorldSnapshot` remains separate for BASE_DATA/STATE_DATA/ARMY_DATA; Script and presentation state remain external.

## Process-9 exact-zero logical turnEnd composition — CI verified — 2026-12-11

`GamePlayProcess9Host` now requires the existing `LogicalTurnEndHost` services in addition to the per-update GamePlay/Bomb services and TurnEndFunc Script/network tail callbacks. `GameEngineRuntime::runGamePlayProcess9(slice,...)` constructs a private `TurnEndBridge` implementing `TurnEndFuncHost`; on the exact-zero countdown callback it calls the engine-owned `runLogicalTurnEnd(slice, processHost)` and returns that logical result to the enclosing `GamePlayProcess9Result`.

The successful native order is now composed in one engine-owned path: updateCharacter → updateComputer except selector 5 → TurnEndFunc decrement → logical turnEnd entry (SE3/EventCheck(4), +0xA7F8 increment, entered-state reinforcement/BombAnimation, turnEndBombard, Fort popup/SE15, Gold Mine) → process-pass timers and direct Speed-up SetArmySpeed → Script timer write/EventCheck(5) → countdown rollover / Network-server sorted refresh and send → SetGameEnd → per-update BombardFunc → Lava/BombAnimation/list/resolver → WarInfo.

If logical turnEnd preflight fails, the bridge returns false. TurnEndFunc reports `logical_turn_end_failed` and stops before process-pass timers, Script/EventCheck(5), countdown tail/network send; process 9 also stops before SetGameEnd/Bombard/Lava. Network clients retain the early TurnEndFunc return while the enclosing GamePlay tail continues.

One new GameEngineRuntime group covers logical-turn failure at the zero boundary; the 23 engine groups also cover successful full composition and Network-client continuation. CI run [48793335732](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48793335732) passed exact source/test SHA `a97deca5db88a24a14f28b4638388890b74b679b`: 385 native groups total, Python 52/52, SDL3 CTest 3/3.

**Still open:** all logical-turn sound/Script/BombAnimation/turnEndBombard/PopupSetIn and outer Battle/AI/SetGameEnd/BombardFunc/WarInfo services remain injected pure virtuals. No native Game/Script object or production host is connected, and process 9 remains unregistered.

## Engine-owned Script timer fields and guarded maximum lookup — CI verified — 2026-12-11

`GameEngineState` now owns optional Game +0x10 (embedded Script +0x0C timer flags) and Game +0x14 (Script +0x10 timer value). They are part of the existing `GameEngineGlobalsSnapshot` because the GameEngineState is copied as one selected-field image. Unknown flags/value remain optional and survive round-trip.

`runGamePlayProcess9(slice,networkIsServer,host)` no longer receives `TurnEndFuncScriptRawFields` as a temporary argument. It forms that input from engine-owned flags/value and queries `GamePlayProcess9Host::scriptTimerMaximum()` only when timer-on and count-up bits are both set. Timer-off does not require +0x14 or the maximum; count-up without the native `Script::getTimerMax()` result is rejected before countdown mutation. Network clients return before querying the maximum.

When the Script timer requests EventCheck(5), the TurnEndBridge writes the new Game +0x14 value into engine state first, calls the required host write operation, then the coordinator calls EventCheck(5,0,0,0). The native maximum calculation remains external and optional; no default value is invented.

Two new GameEngineRuntime groups cover timer-off unknown value/no maximum and count-up rejection when `getTimerMax()` is unknown. The globals round-trip test now includes +0x10/+0x14. CI run [48794965566](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48794965566) passed exact source/test SHA `20594733b4d1d68607c30402cc1779be05779755`: 387 native groups, Python 52/52, SDL3 CTest 3/3.

**Still open:** the real Script object/owner is not connected. `Script::getTimerMax()` remains an injected optional value; Script event queue and EventCtrl scheduling are outside this selected timer field projection.

## Script::getTimerMax — exact native constant recovered — 2026-12-11

Extracted the original universal Mach-O from the existing Library archive and resolved `Script::getTimerMax() const` in both slices. ARMv7 getter `0x6DA50` loads literal `0x6DA58`; ARMv6 getter `0x6F24C` loads literal `0x6F254`. Both are the same unconditional `ldr r0,[pc]; bx lr` body and both literal pools contain `CA 40 13 00` = `0x001340CA` = 1,261,770. No `this` field is read and there is no dynamic input.

The caller sites use the getter only after the count-up `+1` and before the signed maximum comparison (ARMv7 `0x2591C`, ARMv6 `0x26770`). The count-down branch bypasses it. This closes the missing formula/input question; next remove the host maximum callback and use the exact constant in the process-9 timer path with boundary/parity tests.

## Script EventCheck and 16-slot queue projection — native/Python verified — 2026-12-11

Added `core/script/script_event_runtime.hpp` and eleven new native test cases. The projection preserves Script active event +0x108, the sixteen pending indices +0xC8..+0x104, the confirmed ReserveScript idle/first-free branches, and ScriptFuncEnd queue-head promotion. EventCheck starts at descriptor index zero, applies injected IsEventAppear, matches signed +1/+18, executes the implemented type-4 selectors and type-5 timer descriptor logic, then gates reservation on injected hasWinner. Types 2/3 stay injected; EventCtrl does not execute here.

The full native Script test target passed 18 groups. Workflow [48802413009](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48802413009) passed all jobs on exact source/test SHA `bee1b6f631d228a0c0f1ff4301743f97f7509bc8`: 399 native groups, Python 52/52, SDL3 CTest 3/3.

**Still open:** the module is not yet in GameEngineRuntime's owned Script snapshot. The descriptor list/raw backing is injected, as are IsEventAppear, type-2/3 predicates, hasWinner and EventCtrl/ScriptFunc. Queue-full fallback remains unimplemented and explicit.

**Next:** add the loaded Script descriptor list and mutable timer-event fields to a bounded GameEngine-owned Script snapshot/commit layer, keeping unimplemented predicates and EventCtrl as injected services.

- **Congraturation touchBegin/touchEnd BLX receiver and slot targets fully resolved:** selector field `Congraturation+0x890`; selectors 0–4 select RankList (+0x04), TotalRank (+0x5E8), AddScenario (+0x688), AddEpilogue (+0x6E0) and AllSRankClear (+0x734). All five constructors' vptr stores and ten raw +0x14/+0x1C slot words identify exact targets in ARMv6/ARMv7. Selector -1 returns early; >4 is the zero-receiver invalid fallback. Evidence: `docs/FUNCTION_CONGRATURATION_TOUCH_BLX_TARGET_NOTES.md`.


## Story view-transform follow-up — Matrix[0] and initial scale

GameSceneInit stores binary32 0.5f at Game+42564 in both ARM slices. All six stage geometry/scroll getters read the selector at Game+0xA7E0, index the same 40-entry Scene::Matrix array, and select one of two pointer fields to access 11-element integer or float arrays. Matrix[0] runtime pointers and table contents remain to be recovered; ARMv6 VFP words also need explicit decoding before the final transform comparison. Evidence: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.


## Matrix table correction and full index-pair recovery

Correction to the immediately preceding Matrix note: `Scene::Matrix` entries are **two 32-bit integer indices**, not pointers. The global initializer writes all 40 pairs to the Matrix array in both slices; the full arrays match. Story selects Matrix[0]=(5,5). The six getters use the selected x/y index to address two 11-element integer arrays and four 11-element float arrays. Their contents remain the next bounded task. Full raw PCs, all 40 pairs and evidence: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.


## Story Matrix table values closed

All six 11-element arrays used by the stage getters are now extracted from the exact Mach-O addresses; all raw 44-byte V6/V7 spans are byte-identical. Story Matrix[0]=(5,5) selects width=1247, height=1023, scroll max X/Y=(-3.2,4.48), offset X/Y=(4.2,5.6). Next step is the exact VFP formula, not further data-table discovery. Evidence: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.


## Story worldToViewPos transform algebra closed

ARMv6 VFPv2 decode and ARMv7 packed VFP dataflow yield the same formula. All six tables and Matrix[0]=(5,5) are matched. At initial scale 0.5, the V7 extra +64 pre-call anchor changes the final view target by (-0.0256616,+0.0738221). Section-9 pack-specific targets are recorded, with explicit qualification that event-time scale is dynamic. Evidence: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md` and `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.


## Story map-view scale runtime bound — section-9 reachability correction

The GameSceneInit scale is 0.5f and Game::updateZoom clamps Game+42564 to [0.5,1.0]. GameScene processes EventCtrl/MapScrollFunc before the active-script gate and ordinary process update. A running script skips the normal updateZoom tick. The general direct pinch bypass is restricted to child processes 6/16, not process 1.

For the diagnostic intended section-9 event, event index 1 is type 1 and would be deferred through Script+0x118 / RunStartScript after process 3 sets process 1 **only if** a compatible loader supplied the reconstructed event directory. Under that conditional process-1 route, childTouchMove returns immediately and does not call pinch. However, the supplied stock mode-3/control-0x0B section stalls its native progress counter at 3 and its byte cursor passes the end of the section; no valid in-bounds parser path reaches LoadMapEvent. Consequently there is no native command-90 execution window and no observed event-time scale.

LoadMapData resets Game+0xABC0 to zero; each completed loadMapTexture increments it, and Game::update enters GameScene when the value is >15. GameSceneInit calls setDialogMode(0), setting Game+0xA87C to zero, but later setDialogMode calls can change it. These are initialization/gate semantics, not captures at an unreachable command. Exact paired PCs and qualifications: `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`, section 6.

## Event-time scale — execution order confirmed, input gate remains

GameScene calls EventCtrl (ScriptFunc then MapScrollFunc) before checking Script::isRun and before normal process update. updateZoom is later in updateGamePlay; a running script normally returns early before that tick. However direct pinch/double-tap paths can call zoom, so inspect the selector 6/16 touch routing and Script::isRun gates before claiming scale is frozen. See `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.


## Script-time direct zoom gate narrowed — not applicable to section 9 process 1

Selectors 6 and 16 route touchMove into pinch-capable helpers without the selector-9/15 Script::isRun guard when Game+0xABC0>15 and Game+0xA87C==0. Selector 4 MapView::touchMove is empty. The conditional section-9 type-1 route, if supplied by a compatible loader, starts under process 1; childTouchMove process 1 returns without calling pinch. More importantly, stock section 9's native mode-3 parser has no valid in-bounds exit, so the diagnostic command is not proven to execute. Do not claim an actual section-9 EventCheck caller or event-time zoom value. The section9 static string-allocation, COW and scalable-zone class analysis is now complete (sections12–14 of docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md). Only a live LLDB heap capture remains; do not make a compatibility change or infer runtime bytes from static evidence. The current runtime-evidence prerequisite is recorded at the top of this handoff. See `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md` and `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


## Section-9 native parser and physical-read boundary

The first beyond-end cursor is 0x2EEB (section size0x2ED6), iteration193 / third entry. The app calls mutable `__ZNSsixEm`, not `at()`: ARMv7 call0x6D37C / immediate LDRB0x6D384; ARMv6 call0x6EB60 / LDRB0x6EB68. The exact iPhoneOS4.3 SDK dylib matches the app import tuple (current7.9.0 / compatibility7.0.0); both mutable operator[] bodies perform only COW handling and return data+index without a length check or exception.

The parser's working C++ allocation request is0x2EE3. Default scalable-zone malloc rounds it to physical class0x3000. Thus the first LDRB address data+0x2EEB is inside the physical class, not beyond its allocator extent. Section14 proves the scalar new→malloc path sets clear=0; the byte is not guaranteed zero. The first arbitrary length byte places the next cursor between0x2EEC and0x2FEB, also within the class. The second arbitrary byte may move a subsequent read beyond the class. The mode3 counter remains3 against bound11 regardless. Full evidence: sections11–14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.
## Apple libstdc++ exact SDK binary — resolved

The full iPhoneOS4.3 SDK `libstdc++.6.0.9.dylib` contains ARMv7/ARMv6 slices whose LC_ID_DYLIB install name/current/compat tuple exactly matches the app's imported `/usr/lib/libstdc++.6.dylib` (7.9.0 / 7.0.0). Mutable `__ZNSsixEm` V7 0x2F964 / V6 0x45910 performs COW only and returns `data+index`; it does not check the logical string length or throw. Exact code and file identity: section11 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.
## Mode-3 counter and SDK-era source evidence

The mode3 progress counter is independent of every returned length byte: increment after entry1, overwrite with2 after entry2, increment to3 after entry3. Bound11 is never reached. Apple OSS libstdcxx-52/53.4/56 source snapshots share the unchecked mutable basic_string operator[] body, corroborated by the full matching iPhoneOS4.3 SDK binary. The exact call/allocator chain and first physical read are documented in sections11–14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.
## Exact iPhoneOS 4.3 SDK allocation and read boundary

The full iPhoneOS4.3 SDK `libstdc++.6.0.9.dylib` matches the app's current7.9.0 / compatibility7.0.0 import tuple. The app's mutable `__ZNSsixEm` returns `data+index` unchecked; it does not throw. The parser's working string has capacity0x2ED6 and C++ allocation request0x2EE3. Its scalar new→malloc path reaches the default scalable-zone small allocator, which uses class0x3000 and clear=0. The first invalid LDRB is within the physical block, but its byte is not zero-guaranteed; after that byte the next length-byte read also stays within the class. A subsequent cursor may leave the class depending on the next arbitrary byte. Exact ARMv6/ARMv7 callsites and arithmetic: section14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.

**Deferred runtime-evidence follow-up (parked; not the active workstream):** use tools/lldb_capture_section9_heap.py to stop immediately before the first invalid LDRB and capture the parser's complete 0x3000-byte allocator class; the helper also replays every subsequent length-byte read within that captured block and reports the first next candidate outside it. The helper and synthetic-memory tests are committed; no live iOS 4.3 process/LLDB session is attached here, so no live byte value or post-block behavior is claimed. Do not invent either.



## AI Teleporter target selection — native writer connected (2026-12-31)

The missing destination writer was found in the overloaded `Scene::Game::ComputerUseItem(int,int)`, called once per entered computer state by `ComputerFunc`; the no-argument `ComputerUseItem()` remains the later candidate/cooldown pass. The original ARMv7 stores slot/source/destination at `0x1B530`, `0x1B554`, `0x1B564`; ARMv6 stores them at `0x1C1B4`, `0x1C1D8`, `0x1C1E8`. Target scoring follows the native base-row scan, `IsTeleport`, neutral source-power-minus-population score with `Random(2)` ties, and own-base attacker/defender `GetUnionParam × GetTotalSoldier` score with the source-power-half cap.

The runtime has a typed live-session owner for STATE_DATA +0x20, mirroring to raw STATE_DATA when a raw record exists. It intentionally does not synthesize the full 0xAC record or persist the gap into the 40-word suspend payload. Category6 writes +0x18 inventory slot, +0x1C source, +0x20 destination only after `IsItemUse` succeeds, then the existing AI +0xABBC temporary-army path, ItemUsed/process13 and process14 arrival remain in use. Manual Sally +0xABB8 is unchanged.

Regression now starts STATE_DATA +0x20 at -1, runs the parameterless pass first (no candidate), invokes category6 target preparation (source0/destination1/slot0), then confirms the later pass starts the existing temporary-army/process13/process14 path. Mixed-inventory regressions cover category8 overriding category9 and blocking later Shield/Bomb/Teleporter, Shield winning before Bomb, and Bomb's directional target. A further regression covers accelerated Hold: 20 active owner-matched armies count, a stopped owner-matched row and a foreign-owner row do not, and a positive +0x4C timer prevents the RNG draw. Category9/8 writes the selected owned candidate itself, and Bomb follows the native global max-power/direction3 fallback algorithm.

CI run `52972499265` for the preceding code/test checkpoint passed all four jobs: Python, native progression, Windows Win32 x86 and Windows x64. A fresh run is required for the latest cadence/test-order correction and documentation checkpoint.

Native YAS Teleporter playback is now connected to process 14: the host loads the three supplied clips, advances inbound/move/outbound with native update-tick durations, uses the /10.0f movement vector and 1.2 arrival threshold, and calls teleportArmyArrival() only after outbound completion. Focused C++ regressions cover the YAS parser/cursor and the three-phase sequence; the Windows workflow builds and runs both new targets.

Native BombAnimation loads c_hit_001.yas and advances its one-shot child for 19 process-9 update ticks; updateBombItem resolves losses only after its final frame. Cannon mode0 uses the separate 15/7/19-frame target→shot→hit sequence and applies sampled casualties after 41 ticks. Process15 now preserves the post-prompt deferred map tap and forwards it once through ordinary SDL map selection without invoking IsTeleport; only the original adaptive tap-counter threshold and complete singleTapEnd side effects remain unmodeled. Bomb, Cannon and Lava Cannon now submit original cannon_001.png YAS frames through SDL_RenderGeometry; Teleporter submits effect_001.png/effect_003.png frames at its phase-owned animation position. Geometry markers remain only as a rendering fallback. Original assets are sourced from HillsAndRiversRemainFiles, not inferred from the reduced code archive. Bomb target-expiry is already connected to the live process-9 owner: TurnEnd produces ordered BombAnimation positions, the owner advances c_hit_001.yas on each process-9 tick, and the five-slot loss pass runs only after the animation queue is empty. Before the atlas import, SDL projected the current Bomb YAS frame's texture-record destination rectangles as frame-by-frame geometry only. That geometry-only checkpoint was superseded when cannon_001.png was recovered from the companion png.zip and embedded into the SDL viewer. Cannon mode0 now uses the confirmed owner vectors from `YAS_FORMAT_NOTES.md`: target/hit YAS frames expand at the ordered BASE_DATA target positions (+0x268), shot frames at the paired source positions (+0x25C), retaining turnEndBombard insertion order. This was the geometry-only pre-atlas checkpoint. The later YAS atlas integration checkpoint below supersedes it: Bomb, Cannon, Teleporter and Lava Cannon now use the original atlas pixels with source crops, UV flips and modulation through SDL_RenderGeometry. The remaining gap is live Windows visual placement/parity, not source-atlas absence. Historical archive boundary (superseded for the full source corpus): the earlier reduced research/code archive did not include cannon_001.png, effect_001.png or effect_003.png. They were subsequently found in the companion repository's png.zip, imported byte-for-byte and embedded by the SDL build. Keep geometry fallback only for runtime upload/validation failure, not because the original atlases are missing. Keep the typed STATE_DATA ownership narrow and fail closed for raw words that remain unknown.


## YAS atlas integration checkpoint

Original `cannon_001.png`, `effect_001.png` and `effect_003.png` have been copied byte-for-byte from `HillsAndRiversRemainFiles` into `resources/sdl3/yas_atlases/`. The build-time generator embeds their premultiplied RGBA pixels; SDL uploads them with `SDL_BLENDMODE_BLEND_PREMULTIPLIED` and submits YAS source crops/UV flips/modulation through `SDL_RenderGeometry`. Bomb, Cannon and Teleporter use textured frames first and retain geometry fallback. Next gameplay task: run the Windows viewer against the actual map/resources, verify visual placement and frame timing for all three effects, then integrate additional YAS atlas families (including Lava Cannon) using their confirmed animation origins. Keep `main` untouched.


The expanded app contains four additional loose root PNGs: `sound_seekbar.png` (64×64), `effect_002.png`, `effect_004.png` and `base_flash.png` (the three effect atlases are 512×256). Their GitHub companion-repo ZIP representation is storage-only; the Windows EXE reads none of those ZIPs. All four original CgBI byte streams are embedded by the SDL build-time generator. The sound seekbar is used by the volume panel, and the native base-cursor draw path now selects exact 128×128 cells from `base_flash.png`. The remaining two particle atlases are embedded but are not attached to effects without a verified caller/source rectangle.


Lava Cannon mode 1 is now also routed through the shared SDL textured YAS renderer: `c_sho_001.yas` (7 frames) and `c_hit_002.yas` (29 frames) both reference the embedded original `cannon_001.png` atlas. Zero-area records are skipped like empty native draw entries rather than forcing an entire frame to geometry fallback. Next gameplay task: run the current Windows viewer with the original `freemap.dat` and sibling YAS files, verify native shot/hit/Bomb/Cannon/Teleporter placements and frame cadence, then correct only caller-specific coordinate transforms exposed by that playtest. `base_flash.png` and `sound_seekbar.png` are present in the companion repo but their native crop/placement mapping remains open. Keep `main` untouched.

## Native WAV SoundEffect playback — 2027-01-01

Connected Script opcode32 (sePlayScript) to the native selector jump table
and Manager::playSe index. The index-to-file order is recovered from the
original ARMv7 Manager::loadSe: 30 loose WAV entries, indexes0..20 =
se_01.wav..se_21.wav, 21/22 = se_22_1.wav/se_22_2.wav,
23..28 = se_23.wav..se_28.wav, index29 = se_picker.wav.
The independent 35-selector mapping is tested, including aliases and
unsupported negative/out-of-range selectors.

The SDL3 Free Map host now opens an optional default playback device, loads
and caches requested WAV PCM with SDL_LoadWAV, and binds independent
one-shot streams for overlapping effects. Runtime lookup is exactly
<freemap.dat directory>/<native filename>; this is the same game root as
the EXE by default. It reads only loose files and has no ZIP/archive path.
A missing device or WAV does not block Script progression or base capture.

Capture's native Sound(4) request now plays Manager index4 (se_05.wav)
instead of the temporary Windows MessageBeep. Native ItemDrop's returned
SoundEffect request is also played.

The native CommonConfig shared gain (0.5 default) is applied to active and
new SDL3 streams for both WAV effects and looping M4A music. Windows
Media Foundation decoding and SDL3 streaming compile for both architectures.
The real original WAV/M4A decoder smoke test is present in CI but is skipped
until the read-only companion-repository token is configured; audible device
output and loop-boundary parity still need a Windows run with the complete
original loose game directory.

## Native background music index table — 2027-01-01

Recovered the ten-track array in original ARMv7 Manager::playBgm (0xE0434):
0 title.m4a, 1 menu.m4a, 2 scenario.m4a, 3 game.m4a, 4 chance.m4a,
5 pinch.m4a, 6 sorrow.m4a, 7 boss.m4a, 8 new_game.m4a, 9 add_scenario.m4a.
The native code passes the selected basename and ".m4a" suffix to
ipl::BackGroundMusic. The ordered basename table is available in
core/resources/native_background_music_catalog.hpp, with bounds checked and
tested. Streaming/decoding remains open.

## Native M4A background music playback — 2027-01-01

Windows BGM decoding now uses Media Foundation Source Reader on the loose
<game-resource-root>/<native-track>.m4a path, converts the decoded samples to
16-bit PCM, and feeds a dedicated SDL3 stream in four-second queue windows.
The viewer replenishes the stream on each game iteration, looping from the
cached PCM buffer. Script opcode31 starts BGM, opcode30 preserves the native
byte+1==1 guard (without claiming a fade envelope), and opcode33 stops BGM.
All ten track basenames are covered by the native sound/BGM catalog test.

MF and COM resources are shut down after decoding; the decoded audio is
retained for the playback lifetime. Remaining audio fidelity work is to apply
CommonConfig BGM/SE volume, verify the OS AAC decoder with original assets,
and compare native loop timing. This path reads only loose files from the
game root; the executable has no ZIP dependency or resource-container lookup.

## CommonConfig shared audio volume — 2027-01-01

Recovered CommonConfig ARMv7 constructor default 0.5f at +0 (IEEE-754
0x3F000000); the next three bytes +4..+6 are the enabled boolean settings.
Both Manager::playSe and Manager::playBgm pass this shared volume value to
their respective sound objects. SDL3 audio streams now receive the same
native 0.5 default gain for one-shot effects and looping music. The host
exposes setNativeAudioVolume() so a future Windows settings control can
apply a changed preference live; updating the value changes existing streams
as well as future streams. A Windows persistence/UI path for the native
NSUserDefaults "volume" preference is not part of this checkpoint.

## Original loose audio added to the Windows playtest bundle — 2027-01-01

The companion repository tree confirms two repository-only storage inputs,
m4a.zip and wav.zip. These containers are not present in the expanded game
filesystem; their contents are the forty ordinary root files listed in
file_catalog.csv and used by Manager::playBgm / Manager::loadSe. The staging
tool now validates that exact 10-M4A/30-WAV catalogue, checks M4A ftyp and
RIFF/WAVE signatures, then either copies the forty loose files from an
already-expanded app directory or expands the two storage containers to
those loose root paths. No container reaches the EXE's runtime directory.

The Windows workflow sparse-checks out m4a.zip and wav.zip only when the
read-only companion token is configured. The runtime package asserts all
forty loose audio files exist and contains no ZIP/7z/rar files. A separate
Windows smoke target runs SDL_LoadWAV on all thirty effects and decodes all
ten M4A tracks through WindowsM4aDecoder without opening an output device.
This checks actual source-file compatibility rather than only testing the
static filename tables.

## Audio follow-up correction — 2027-01-01

The earlier active-checkpoint line saying MessageBeep remained in use and
BGM was queued only is superseded: Sound(4) now plays se_05.wav, opcode32
plays the native WAV selector map, and opcodes30/31/33 drive native M4A
play/switch/stop through Media Foundation and SDL3. The common 0.5 native
CommonConfig gain is applied to SFX and BGM streams. The current CI run
builds the smoke-test target but does not execute it until the optional
read-only companion repository token is configured.

## Native root PNG playtest assets — 2027-01-01

The actual expanded app catalog lists base_flash.png, effect_002.png,
effect_004.png and sound_seekbar.png as standalone files directly under
Payload/<app>.app. The companion repository stores these PNG bytes in
png.zip only as a repository file-count workaround. sound_seekbar.png is
confirmed in ARMv7 code at Boot::loadCommonTexture, EventText::createTexture
and Config::createTexture; Config::createSlider attaches the loaded texture
to its native slider control. The Free Map playtest preparation now stages
all seven required PNGs as loose root files (including the existing cannon
and effect sheets), verifies them against file_catalog.csv and checks the
PNG signature. Both repository-storage expansion and already-expanded app
copy output the same loose files; no ZIP is copied to or used by the EXE.

## Free Map shared audio volume control — 2027-01-01

Added a viewer volume panel toggled with V. It captures keyboard and pointer
input while open, preventing map/base selection from receiving those events.
Left/Down and Right/Up adjust the shared native CommonConfig volume in 0.05
steps, Home/End set 0/1, and the slider can be clicked or dragged. The panel
uses the confirmed Config::createSlider geometry 225,39,238x16 in the native
480x320 coordinate space, scales it into the SDL output while preserving the
native aspect ratio, and applies changes immediately to active and future
SDL3 SFX/BGM streams. Escape or V closes the panel. This UI value is not yet
persisted across application restarts.

The visible bar and knob are currently SDL primitive shapes. The original
sound_seekbar.png remains staged as a loose root asset; exact atlas UV/slice
drawing is still separate from this functional control and is not claimed to
match native Config texture rendering.

## Persisted native audio volume preference — 2027-01-01

The Free Map viewer now loads the shared audio volume from SDL's per-user
preference directory (`SDL_GetPrefPath("metastigma-translations",
"HillsAndRiversRemain")`) at window/renderer attachment. Changes through
V-panel arrow keys, Home/End or mouse/touch slider are saved to
`audio-volume.ini` in that user settings directory. Pointer drags are
written once on release (or input cancellation), not on every motion event.
The small versioned file is written through a temporary file and atomic
replace; values outside 0..1, NaN and malformed preference contents are
ignored, leaving the recovered native 0.5 constructor default.

This preference is user configuration, not a game resource: it is not placed
beside the EXE, does not alter the original game directory, and does not
introduce archive/resource-container access. The store is covered by the
GameApplication tests for round-trip, clamping, malformed input and cleanup.

## Original sound seekbar CgBI atlas — 2027-01-01

Added the exact root-level sound_seekbar.png bytes (SHA-256
ed7bd421d47451ea643d8ac44afef92390c40c83e75b94ddd6f4c580f5b87e64) to
resources/sdl3/yas_atlases and the existing build-time CgBI atlas generator.
The generator embeds premultiplied RGBA; SDL uploads it with the same
premultiplied blend mode as the other original atlases.

The V-panel slider now draws its inactive capsule, active fill and circular
thumb from source rectangles (0,25,24,13), (0,37,24,12) and (0,0,26,26)
respectively. The control still uses Config::createSlider's confirmed
225,39,238x16 logical bounds and the same volume pointer/keyboard behavior.
The old geometry remains as a safe fallback if the atlas cannot be embedded.
This connects the image to the visible volume control without changing the
runtime resource root: the game EXE does not read PNG ZIPs.

## Remaining original root CgBI atlases imported — 2027-01-01

The validated loose root files are now checked into
resources/sdl3/yas_atlases as their original CgBI PNG bytes:
base_flash.png (512x256), effect_002.png (512x256), effect_004.png
(512x256), and sound_seekbar.png (64x64). The build-time generator embeds
all seven atlases into premultiplied RGBA and SDL uploads them with the
existing premultiplied blend mode. Regression tests verify dimensions and
SHA-256 for the four newly recovered files.

The sound volume panel now uses the original seekbar capsule/thumb regions
instead of the old primitive track and knob. The eight base_flash sprites
and the effect_002/effect_004 particle atlases are embedded but are not yet
connected to a guessed selector/crop: their native source/destination mapping
remains tied to the relevant draw callers and must not be inferred solely
from the artwork. main and the runtime loose-resource contract are unchanged.

## Native base-cursor effect uses the original base_flash atlas — 2027-01-01

Script::effectScript(mode0) resolves selectors18..23 to a BASE_DATA row by
the command's matrix pair and appends the raw BASE_DATA +0x84/+0x88 cell
origin to Script+0x76C. Script::drawBaseCursorEffect (ARMv7 0x719A0) uses
subtype selector-17, chooses column=(subtype & 3), row=(subtype >> 2),
and submits a 128x128 texture crop at that raw point. The exact mapping is:
18→(128,0), 19→(256,0), 20→(384,0), 21→(0,128), 22→(128,128),
23→(256,128). The code uses nearest filtering and draws only while
Script+0x110==18, Script+0x75C==1 and Script+0x764==0.

The SDL host now uses that source-cell table and the original embedded
base_flash.png texture. Destination rectangles start at the raw BASE_DATA
cell origin; no +32 base-center offset is added. A 128x128 geometry outline
remains only if the texture is unavailable. The native blink toggles when
Game+0xA690 is divisible by ten; because this SDL port does not yet expose the
native absolute Game frame counter, the host preserves the ten-EventCtrl-
update blink interval with a local phase. The 61-update wait/release condition
remains the already implemented native threshold.

## Native ItemEffect YAS and atlas selector mapping — 2027-01-01

Recovered the ARMv7 ItemEffect selector table from the original Mach-O and cross-checked the native YAS texture-name tables. The first argument to ItemEffect::play(selector, mode) selects both the YAS clip and its PNG atlas; the second argument selects playback mode. The confirmed table is recorded in docs/NATIVE_ITEM_EFFECT_ASSET_SELECTOR_CATALOG.md and implemented in core/resources/native_item_effect_asset_catalog.hpp with regression coverage.

This exposed and corrected a real SDL Teleporter resource mismatch: native playTeleportIn uses selector 6 (e_jiin_001.yas / effect_003.png), while the host had loaded e_sodo_001.yas (selector 8 / effect_001.png). Move and outbound remain selectors 12 and 13 (e_jiwa_001.yas and e_jien_001.yas). The host now resolves all three through the selector catalog. The generic YAS draw plan already consumes the exact source/destination rectangles, signed flips and modulation from each YAS record; no hand-authored UV table was added.

The new test target is included in CMake and the Windows SDL3 workflow. No main changes were made. PR #1 remains the active implementation branch. The catalog and inbound selector correction are committed on implementation/battlefunc-movement-pass; the corresponding GitHub Actions run was not yet visible when this handoff was updated.

Superseded by the completed Hold/Shield presentation integration recorded below; the remaining selector-specific item visuals are outside the current connected set.

## Native Hold and Shield ItemEffect presentation — 2027-01-01

Supersedes the previous open-item note: the original Hold and Shield position lists and looping ItemEffect visuals are now connected to the SDL Free Map renderer. ARMv7 `playHold()` uses selector 10 (`e_stco_001.yas`, `effect_002.png`) and `playShield()` uses selector 11 (`e_bloc_002.yas`, `effect_003.png`), both with loop mode 2. `Game::getHoldPositions()` is projected from the four STATE_DATA Hold timers and every owned ARMY_DATA row via native GetArmyPoint; the native scan also includes stationary rows with negative progress and no destination/chain fields; `Game::getShieldPositions()` scans all 100 BASE_DATA rows and projects raw `+0x84/+0x88` origins whenever `+0x30` is positive; its native scan does not gate on the `+0x00` occupied marker.

`GameEngineRuntime::update()` now calls the platform ItemEffect presentation seam once per Game update. `FreeMapViewHost` loads and validates the two YAS assets, maintains one looping cursor per effect, refreshes the native position vectors and expands each current frame through the existing YAS frame draw plan. If required live source fields are unavailable, the corresponding origin list is cleared so a stale visual cannot remain. Tests cover multi-position cursor lifetime, Hold route point selection, Shield raw base origins and fail-closed missing army data.

The loose-resource staging and Windows runtime manifest now include `e_jiin_001.yas`, `e_stco_001.yas`, `e_bloc_002.yas`, and `effect_003.png`. These are staged as ordinary files beside the EXE; no runtime archive access was introduced. CMake and the Windows x86/x64 workflow build/run the new position and animation tests. The latest run for this branch was queued at the time of this handoff update; do not treat it as passed until a completed Windows result is available.

## Generic native one-shot ItemEffect presentation — 2027-01-01

Connected all confirmed generic `Game::UseItem` one-shot selector visuals to the SDL Free Map renderer. ARMv7 passes the normalized item category (`itemId % 10`) through `ItemEffect::play(int)`, which uses mode1 (`play_once_and_hide`). Selectors0–4 use `setPositions` and every BASE_DATA origin whose owner `+0x04` matches the acting state: 0 e_hors/effect002, 1 e_cast/effect004, 2 e_atta/effect001, 3 e_defe/effect002, 4 e_stin/effect002. Selectors8 and 9 use `setPosition` for the selected base: 8 e_sodo/effect001 and 9 e_merc/effect003.

After the 31st ItemUsed pass, `GameEngineRuntime` publishes a generation-tagged presentation request carrying the category selector and, only for selectors8/9, the selected base index. `FreeMapViewHost` consumes it, loads/validates the matching original YAS and selector atlas, projects the exact native position list and renders one shared one-shot cursor; unsupported selectors are not replaced with another clip. Completion hides and releases the positions. Regression tests cover the request and both owned-base-list and single-base positioning. The Windows loose-resource staging and checks include all seven YAS files; the EXE continues to access only loose files beside itself.

## Generic Game::UseItem ItemEffect selectors 0–4, 8 and 9 — 2027-01-01

Extended the live one-shot ItemEffect presentation to every confirmed generic one-shot branch. ARMv7 passes the normalized item category (`itemId % 10`) to `ItemEffect::play(int)`, not the original tiered inventory ID. Categories0–4 use `setPositions` and every BASE_DATA origin owned by the acting state; categories8/9 use `setPosition` and only the selected BASE_DATA row. The confirmed clips are selector0 e_hors/effect002, selector1 e_cast/effect004, selector2 e_atta/effect001, selector3 e_defe/effect002, selector4 e_stin/effect002, selector8 e_sodo/effect001 and selector9 e_merc/effect003. The generation-tagged request preserves the normalized selector and carries the selected base index only for selectors8/9. The SDL adapter resolves only loaded catalog entries and draws one shared one-shot cursor at each native position.

The Windows loose-resource bundle now stages all seven one-shot YAS files alongside the dedicated Teleporter inbound/move/outbound and Hold/Shield clips. Hold selector10 and Shield selector11 remain separate looping position owners. All visuals use the exact YAS frame geometry and the embedded original effect_001–effect_004 atlases. No main changes or runtime ZIP access.

## Native BASE_DATA and four-arrow pointer selection — 2027-01-01

Replaced the SDL viewer's arbitrary 18-pixel nearest-base selector with the ARMv7 `BASE_DATA::contain` geometry: the raw `+0x84/+0x88` cell origin and a 128×128 rectangle, after rejecting `baseTypeIndex == -1`. Pointer coordinates are converted back through the inverse of the same SDL map projection used for rendering. The ordinary map selector and Teleporter destination selector now use this shared hit test.

Added the four native 64×64 direction-arrow regions around the selected BASE_DATA origin. Their native direction-slot order is Up=0, Down=1, Left=2, Right=3. Taps are checked before ordinary destination-base selection, resolve against the existing four neighbor links, and feed the same manual Sally send commit. The viewer now draws enabled/muted arrows around the selected source and its input hint describes tapping arrows. Regression tests are registered in CMake and the Windows x86/x64 workflow.

Source evidence and the remaining `isSelectDestBase` boundary are recorded in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`. No ZIP/resource lookup was added and no main changes were made. The Windows Actions runs for the newest branch commits were queued at the time of this checkpoint; only mark the change green after the x86 and x64 jobs complete.

## Remaining native ItemEffect category routes — 2027-01-01

Connected the remaining confirmed one-shot Game::UseItem routes to the existing SDL ItemEffect presenter. Categories 0–4 use selectors 0–4 and the native owned-BASE_DATA setPositions vector; categories 8 and 9 use selectors 8 and 9 with the single selected BASE_DATA setPosition origin. These are one-shot mode-1 YAS cursors. The separate looping Hold selector10 and Shield selector11 presenters remain independent and continue to refresh from their native live position lists.

The selector-indexed resource table has ten slots, with only native selectors 0–4 and 8–9 populated. Its validation checks only those seven slots; missing selectors 5–7 are not treated as load failures. Loose-resource staging and the Windows runtime manifest now include e_hors_001.yas, e_merc_001.yas and the effect_001.png atlas needed by selectors 0, 2 and 8. The runtime EXE still reads loose files from its resource root; ZIPs are only used by CI tooling to stage source files, never by the game.

Regression checks cover the category8 Field HQ and category9 Draft presentation requests, including their selected base indices, and the raw single-base origin helper. Windows x86/x64 Actions were triggered for the latest branch commits but were still queued at this checkpoint; no green result is claimed yet. PR #1 remains on implementation/battlefunc-movement-pass; main was not changed.


## Script opcode 36 interactive branch choice — 2027-01-01

Connected the previously blocking Script yes/no wait to the SDL Free Map input
and presentation path. The original `yesNoScript` command supplies two signed
BE16 nested-command targets: bytes +1..+2 are stored at Script +0x73C and
bytes +3..+4 at +0x740. Native `SelectFunc` reads +0x740 for numeric choice 0
and +0x73C for choice 1, writes that target to Script +0x10C, then clears
operation state +0x110. The new portable helper preserves that mapping,
validates the selected branch against the active event's loaded command vector,
and fails closed on malformed or out-of-range data.

The SDL host now presents two neutral `Choice 1` / `Choice 2` buttons. The
player can choose by clicking/tapping a button, pressing 1/2, or moving with
the arrow keys and confirming with Enter/Space. It does not invent localized
Yes/No captions: opcode 36 carries branch indices, not button text. The
selection is committed through the EventCtrl SelectFunc phase, so the script
remains blocked until actual user input and then resumes from the native
branch target.

Nine regression groups cover signed target decoding, the selection/target
mapping, commit and state clearing, invalid input, missing data, range checks
and the end-of-event boundary. The test is registered in CMake, native
progression CI, and both Windows x86/x64 builds. These changes remain on
`implementation/battlefunc-movement-pass`; no main changes or runtime ZIP
access were introduced. The latest Windows checks must finish before this
checkpoint is marked CI-verified.


## Free Map WarInfo lookup and win-requirements overlay — 2027-01-01

The no-op `GamePlayPostLavaHost::updateWarInfo()` is now connected to the confirmed native message lookup. Fresh Free Map attaches with Game +0xA7F4 selector100, matching GameStart(false). `Script::winInfoScript` opcode14 stores its unsigned byte into the same selector projection and triggers a refresh. The host resolves `(Game+0xA7E4, Game+0xA7E0, Game+0xA7F4)` through `resolveEventTextMessage()` and the existing Event::Data vector / English localization catalog; the initial Map32 tuple is `(1,32,100) -> (tableSelector=0, resourceKey=70)`. The visible overlay uses the loaded `Game.strings` value instead of inventing a requirement caption. It intentionally does not claim native WarInfo texture geometry or `WarInfo::getText` formatting. Unknown vectors, empty rows and missing localization remain hidden/fail-closed.

The Event name/message lookup test now also covers the exact Map32 initial selector, empty-vector behavior and unsupported map/mode cases. It is registered in CMake/CTest and included in Windows x86/x64 builds. The work remains on `implementation/battlefunc-movement-pass`; no main changes or runtime archive access were introduced. Verify Actions for the latest commit before treating this slice as passing.



## Free Map StageConfig before participant setup — 2027-01-01

The standalone Windows SDL viewer now opts into a StageConfig screen before
participant/General setup. The host does not run SetFreeItem or queue the
startup script while this screen is visible. Confirming the selection commits
Game +0xA7F0 (difficulty index) and Game +0xA82C (initial item count), then
continues through the existing participant/General selection and native
inventory/start-script path. Embedding hosts and tests keep the previous
direct-start behavior unless they explicitly call
`enableStageConfigScreen()`.

The controls use only grounded native bounds: difficulty index 0–4 (fresh
default 1), and starting items 0–5 (the five native STATE_DATA inventory
slots). Initial item defaults remain map-specific: ordinary maps 2, map IDs
11/31 zero, map ID18 three. The panel supports Left/Right for difficulty,
Up/Down for item count, Enter/Space to continue, and mouse/touch on the
`-`/`+` controls and the continuation row. It displays numeric difficulty
indices rather than inventing difficulty names.

Added `core/game/native_free_map_stage_config.hpp` and five regression groups
for fresh-map defaults, difficulty boundaries, inventory-slot bounds,
invalid-value rejection and zero-delta behavior. The test is registered in
CMake/CTest and included in native progression plus Windows x86/x64 builds.
The current CI run must pass before this checkpoint is considered verified.
The runtime still loads loose files from the resource root and does not open
ZIP archives.


## Native ItemDrop full-inventory flow — 2027-01-01

Connected the ItemDrop result to the battle capture host. After the capture-side transaction succeeds, the host consumes `capture.itemDrop` only when `activeOwnerPresentationRequested` is set and presents the native ItemGet request. For a full inventory, dismissing ItemGet advances to FullItemMessage and then ReplaceItem. The replacement list comes from the active player's five raw STATE_DATA slots; localized names are shown when loaded, with stable item-ID fallbacks. Keyboard, mouse and touch controls select the raw slot. Confirm uses `replaceNativeItemDropInventorySlot()`; cancel never invokes the write helper.

Added five pure replacement-helper regression groups and Windows host coverage. The Map32 base11 capture test now forces a reward while the active inventory is full and exercises the real capture→ItemGet→FullItemMessage→ReplaceItem→raw-slot commit path. Another host test covers cancellation without mutation. The UI does not claim native GL layout parity, and `sendStateData()` networking remains an explicit offline-viewer limitation. CI for the latest branch SHA must pass before this checkpoint is considered verified.


The generic `initializeFreeMapScriptEvents` projection accepts the caller's Game +0xA7E4 mode and passes it through to the same `ReserveScript` queue owner, including the Tutorial +0xB44 write on queue saturation. The SDL Free Map factory initializes its mode selector to 1 **before** EventDataInit and supplies that exact value; it does not pretend the standalone viewer is in mode 2. A mode-2 regression checks the +0xB44 result for the 18th immediate event and confirms the sixteen pending words remain unchanged.


## ReserveScript Tutorial callback integration — engine EventCheck verification

The queue-full Tutorial path is now covered end-to-end through `GameEngineRuntime::runScriptEventCheck`, not only at the queue primitive: a mode-2 type-5 EventCheck with all sixteen pending words occupied dispatches the exact message number (4) to the injected const Tutorial host before activating event 0. The deferred `RunStartScript` path has a separate callback-order regression, and the SDL Free Map owner resolves callback numbers through the loaded `Tutorial.strings` table before displaying the localized text. This closes the callback wiring for both runtime reservation entry points. The previous branch HEAD `268e5caddf9ca285d5cad48a0cf9e40f6559a9d1` had a fully green Actions run (native progression, Python, Windows x86 and Windows x64); this additional assertion needs its own exact-SHA CI result.


## Free Map original base and infantry presentation — 2027-01-01

The Windows Free Map viewer no longer has to represent every occupied base as a 12×12 debug square. The resource-preparation tool now stages the original root-level base.png, base_r.png, base_b.png, base_y.png, base_p.png and four matching medium infantry PNGs (heisi_m_r/b/y/p.png) from the expanded game filesystem. At preparation time it decodes the PNG/CgBI pixels and writes 32-bit alpha BMP companions; the executable loads those loose BMP files with SDL's built-in BMP loader, so SDL_image and runtime archive/PNG access are not required.

FreeMapViewHost::drawMap() now draws owner-coloured base sprites at occupied BASE_DATA nodes, keeps a visible marker fallback for older/incomplete resource folders, adds a small infantry marker plus garrison total label only when a positive soldier count is present in the owned BASE_DATA snapshot (neutral garrisons use a grey-tinted generic infantry silhouette), and uses the matching medium infantry sprite for an army whose native route geometry is valid. The existing army loop still does not invent stationary or moving armies where ARMY_DATA has no configured active route. The selected owner sprite palette follows the viewer's existing State0 red / State1 blue / State2 yellow / State3 purple presentation mapping; native GL pixel/layout parity and exact scale remain unverified.

**Important for the next Windows playtest:** regenerate the loose runtime resource folder with the updated tools/prepare_free_map_resources.py from this branch, using the existing expanded app filesystem or the companion repository storage checkout and file_catalog.csv. This creates the new base*.bmp and heisi_m_*.bmp files beside the loose game assets. Copy the new x86 or x64 EXE beside that resource folder. An old resource folder made by the previous helper does not contain these BMPs and will intentionally show the debug fallback.

The user screenshot exposed the remaining gap: the previous build was a terrain/road viewer with tiny debug base/army markers, not an acceptable gameplay presentation. This checkpoint corrects that renderer path, but it does not claim that a complete live playthrough has been run or that every base has a visible garrison: the StageConfig and participant setup screens still precede RunStartScript, and moving infantry is only shown when an actual configured ARMY_DATA route is active. The exact descendant Windows x86/x64 CI result is required before distributing the refreshed executables.


## Primary Windows Story executable and first-stage bootstrap — implementation in progress — 2027-01-01

The primary Windows entrypoint is a separate CMake target, `hnr_sdl3_game.exe`; the old `hnr_sdl3_free_map_viewer.exe` remains a separate diagnostic/post-story executable. The previous generic four-button menu (New Story / Continue / Free Map / Exit) was not the native title screen and is superseded by the partial Boot/Title port below. Free Map remains a separate branch, not the default start path.

Story startup uses `createFromStoryFiles(map.dat, stage.dat, stageIndex=0, playerGeneralId, ...)`, never `freemap.dat`. `StoryMapResource` accepts exactly the original thirteen `map.dat` sections; the independent Free Map loader retains its forty-section contract. `StoryStageData` reads the ten 18-byte native rows and preserves the opaque tail. The first Story factory now applies the selected player's General, the three stage-file General selectors, and the three corresponding five-slot item arrays to both its EventDataInit inputs and persistent StateData inventory projection. The player's five item slots are left at the native empty sentinel until player item selection is implemented; Free Map's random SetFreeItem path is not borrowed.

The stage-zero Windows bundle includes the original `map_st00` 4×4 PVR terrain, `Introduction.strings`, `StoryTxt00.strings`, title art, `stage01.yas`/atlas, and `b_start_001.yas`/atlas. Story localization is checked before launch. The host sequence is process 0 Introduction → process 2 FadeIn → process 4 MapView → process 3 stage animation → native deferred RunStartScript/type-1 opening event in process 1 → `b_start_001` process 8 → gameplay process 9. The Story factory has a C++ regression fixture checking the thirteen-section map, selected General, stage.dat General/item rows, immediate type-0 reservation, deferred type-1 slot, and rejection of a forty-section Free Map DAT.

**Verification status:** all four GitHub Actions groups passed on exact HEAD `10e37f10828022742f9c4a76184e0c199c6d998a`: Python tests, native progression tests, Windows Win32/x86 MSVC build/runtime tests, and Windows x64 MSVC build/runtime tests. The run produced `hnr_sdl3_game.exe` artifacts for both architectures (`hnr-sdl3-game-exe-windows-x86`, `hnr-sdl3-game-exe-windows-x64`). These are executable-only artifacts: the original resources are not bundled. The binaries were independently checked as PE x86 machine `0x014c` and PE x64 machine `0x8664`. PR #1 remains on `implementation/battlefunc-movement-pass`; base/`main` is unchanged. CI success verifies compilation and automated tests, not a GUI smoke test or full campaign playthrough.

**GameStart(false) reset coverage:** Story calls the shared owned-runtime reset, now modelling the confirmed false-start writes to A7F4/A7F8/A7FC/A800/A744/A808/A810/A814/A828/A850 and the raw AC3C/AC40 words. A C++ Story factory test asserts those fields, the A744 countdown and Bomb loss/match fields. The Story path deliberately does not inherit Free Map's A7EC participant mask; its Story-specific initialization remains an open point rather than assigning a guessed mask.

**Known scope still open:** only Story stage index 0 is bootstrapped and its `map_st00` tiles are staged. The runtime does not yet replace its owned MapState/StateData from later `map.dat` sections after a Story victory; Continue/save restoration is not exposed by the current Story menu; and no full first-stage playthrough has yet verified every original opening-event command against the SDL host. A real Windows smoke test of New Story through process 9 is still required. After the first stage is playable, connect the native next-stage map-load transition and its matching `map_st01..` resources rather than assuming the map index alone is sufficient. The separate `HRR_Story_Game_Windows_10e37f10.zip` contains the x86/x64 EXEs only; each matching EXE must be copied beside the original fully extracted loose resource tree before launch.

## Native Boot / Title resource and TitlePicker port — implementation checkpoint — 2027-01-01

The primary entrypoint no longer draws the former four fixed SDL buttons as its title screen. The original Mach-O exposes separate `Scene::Boot`, `Scene::Title`, `Scene::TitlePicker`, `Scene::StoryMenu` and `Scene::FreeMenu` classes. `Manager::sceneFactory` creates Boot as scene 0 and Title as scene 1; Boot's fade path requests the Title transition. The SDL entry now renders the original root `logo.png` and `copyright.png` assets in a separate Boot phase, then opens the 480×320 title canvas.

The original root `title_mov.yas` is loaded through the existing YAS parser/cursor/texture renderer. The file has 101 frames and references six non-empty atlas slots: root `title_back_001.png`, `title_cha_001.png`, `title_black_white.png`, `title_black_bg.png`, `title_fog.png`, and `English.lproj/title_name_001.png`. The empty first name slot is a reserved sentinel and must be skipped. YAS atlas lookup now tries `English.lproj` first and the app root second because the native title movie mixes both locations. The renderer uses direct 480×320 canvas coordinates for this title animation, rather than the Free Map world projection. The title movie must play once and hold its final frame; its playback mode is `hold_last_frame` (native mode 0), not the looping mode 2.

The original mode-label atlases were decoded and inspected rather than treated as generic buttons:
- `title_mode_select_001.png` is 256×256 and contains six 40-pixel rows: Story Mode (ID 0), Free Mode (ID 1), Epilogue (ID 2), Resume artwork (ID 3), Network Play (ID 4) and Tutorial (ID 5).
- `title_mode_select_002.png` is 256×128 and contains Description (ID 6) and Options (ID 7) in the same 40-pixel row layout.
- `title_mode_select_004.png` is 256×64 and contains the Start Game artwork.
- Alpha bounds were measured from the original CgBI PNG pixels. SDL renders individual 225×40 atlas crops, not the complete stretched sheet or debug-font labels.
- **Resume is not a TitlePicker list entry.** Native `TitlePicker::createList` orders the potential entries Story, Free, Tutorial, Epilogue, Network, Description, Options; it includes Story, Free, Epilogue, Network, Description and Options only when their respective saved `SaveData::Mode` flags are set, while Tutorial is unconditional. The Resume art is consumed by the Story save/resume path, not by this mode vector.
- Native `TitlePicker::createSequence` forms five circular rows around the selected entry. SDL now mirrors this five-row sequence for its unfiltered seven-mode development list, and a row tap changes selection while Start Game is a separate action. The list is **not yet filtered from the original persisted Mode flags** because the Windows entrypoint does not yet bridge the iOS `NSUserDefaults` store or a compatible Windows persistence record.
- When the native mode list contains only one entry, `TitlePicker::draw` draws Start Game without the normal list/cursor/help layers. This single-entry branch and the full native drawMenu clipping/animation are not yet ported.
- Native `TitlePicker::getTouchRect` returns {10,60,470,260}. Native `TitlePicker::drawGameStart` uses the 256×64 Start Game image at (221,187); those values are retained in the SDL logical canvas. The cursor currently uses the recovered anchor/size but not its native dynamic movement calculation.

**This remains a partial port, not native scene parity.** The Boot fade duration and composition are an SDL approximation; the actual Manager scene object/state machine is not yet ported. The full TitlePicker clipping, per-row UV animation, cursor movement, help-text animation and draw order are not reproduced. StoryMenu and FreeMenu are still partial SDL handoffs, not native child scenes. The original Mach-O's `StoryMenu::createButton` loads `English.lproj/load_button.png` (256×512), whose first three 256×64 normal/selected row pairs are labelled Load data, New and Resume. SDL now loads that atlas and draws those actual row crops. New routes into the existing stage-zero Story bootstrap through the interim General picker; Load data and Resume deliberately fail closed because Windows Story save/load persistence is not connected. Back remains an interim SDL hit target, and the button positions, conditional visibility, selected-state animation and callback field mapping are not yet a pixel/behavior-exact port. Free still routes to the separate Free Map viewer and does not reproduce its native three-button child scene. Tutorial/Epilogue/Network Manager paths, saved Mode filtering, Story suspend detection, and native child-menu scene transitions remain open. No interactive Windows GUI smoke test or complete Story playthrough is claimed.

The Windows resource preparation tool stages the original loose Boot/title PNG resources without creating BMP companions; its fixture verifies root `title_mov.yas`, all six movie atlases, and the StoryMenu button atlas. The original Mach-O directly references `load_button.png` from `StoryMenu::createButton`; the 256×512 image contains Load data/New/Resume rows in normal and selected states. SDL uses the corresponding 256×64 crops. The separate English-locale `freemap_back_button.png`, `freemap_no_button.png`, `freemap_ok_button.png`, and `freemap_yes_button.png` are 256×64 CgBI controls staged for the later FreeMenu/control port; they are not the StoryMenu atlas. The executable still reads ordinary loose files and does not open or extract repository-storage ZIPs.

**Verification discipline:** exact HEAD `7e176d2e28029c175aee27b42294c3f04139108b` passed Python, native progression, Windows x86 and Windows x64 jobs. The subsequent StoryMenu `load_button.png` integration and its resource-count fixture correction are on descendants of that commit; an exact-SHA CI result for the latest branch HEAD is still required. CI success verifies compilation and automated tests, not GUI appearance, native button geometry, or a full campaign playthrough. PR #1 still targets `main`; no change to `main` is part of this checkpoint.



### TitlePicker composition correction — 2027-01-02

Compared the SDL title screen with the original MobyGames title-screen capture (960x640; added 2011-11-26) and re-read the original ARMv7 TitlePicker implementation. The menu labels are on the right, with the original selected Story description inside the lower frame; the old SDL port incorrectly placed five fixed labels on the left, showed all seven modes unconditionally, drew Start Game every frame, and painted the help text with SDL debug-font text.

The native \`createList()\` flags/order are: Story (SaveData::Mode byte 0), Free (byte 1), Tutorial (unconditional), Epilogue (byte 2), Network (byte 5), Description (byte 3), Options (byte 4). Resume is a StoryMenu row, not a TitlePicker list entry. \`createSequence()\` wraps five neighbors around selected index. The recovered row Y values are 117, 141, 165, 205 and 245; the native row scales are 0.6, 0.8, 1.0, 0.8 and 0.6. Windows still has no NSUserDefaults bridge; its boot defaults expose Story, Free, Tutorial and Options to reproduce the public title-screen state, and are not represented as a port of user save preferences.

The one-item branch of \`TitlePicker::draw()\` draws only the Start Game atlas at (221,187), 256x64. Multi-item menus do not draw Start Game. Native help frame geometry is (214,240), 244x64; native help-text texture position is (224,246). \`createHelpText()\` uses the iOS system font at size 14, so Windows now uses the existing GDI system-font rasterizer to create actual SDL textures instead of using \`SDL_RenderDebugText\`. The draw order is menu rows, help frame, separate help-text texture.

**Still open:** the Windows SaveData::Mode persistence bridge, exact reproduction of both native GL clip-plane passes and their easing/alpha interpolation, and the per-mode \`drawNewStage()\` badge state/animation using \`English.lproj/freemap_new.png\`. The current row clip matches the three visible central entries in the public title-screen reference; it is not claimed to be a byte-exact translation of the original clip-plane math. No Windows GUI screenshot is claimed until the next exact-HEAD CI build can be launched with the original loose resource tree.


### TitlePicker clip-plane and menu-X correction — 2027-01-02

A re-read of `docs/RENDERER_NATIVE_PATH_AUDIT.md` section 17 and the original ARMv7 instructions confirms that `Scene::TitlePicker::draw()` makes three direct plane-0 definitions at 0xBA9B8, 0xBA9E4 and 0xBAA0C, with the corresponding `drawMenu(true)`, `drawNewStage(true)`, `drawMenu(false)` and `drawNewStage(false)` calls. These are vertical half-space planes, not a generic two-axis CGRect clip. The relevant caller constants include y boundaries 142, 125 and 230; the model-view transform still affects their final screen-space location. SDL therefore no longer imposes an invented x=214 clipping edge: its current screenshot-guided approximation spans the full 480-wide canvas and uses the visible central band 142..230. It does not claim to reproduce the three native plane updates or the two menu passes pixel-for-pixel.

The native `drawMenu` literal pool also contains the 226.0 x-anchor separately from the Start Game x=221.0 anchor; the atlas row helper now uses x=226.0. The native Y table/scales remain 117/141/165/205/245 and 0.6/0.8/1.0/0.8/0.6.


### Title copyright placement correction — 2027-01-02

The earlier SDL port incorrectly rendered `copyright.png` under the publisher logo during the Boot splash. The original Mach-O separates these responsibilities: `Scene::Boot::drawLogo()` at ARMv7 0xE0E4 draws the logo texture; `Scene::Title::drawCopyright()` at 0x55578 is a distinct title-scene method. `Scene::Title::drawPicker()` (0x555A4) calls `TitlePicker::draw()` and then `drawCopyright()` at 0x55628. The copyright draw uses `Texture::drawEff(0.0F, 302.875F)`, with the image's intrinsic dimensions. The SDL port now omits copyright from the Boot loop and draws the loaded `copyright.png` at that exact logical position after the TitlePicker content, matching the original bottom-of-menu placement. Resource staging keeps the image at the app root; the preparation-script comment was corrected accordingly.


### Windows Boot logo centering and title BGM connection — 2027-01-02

- The Boot logo was horizontally centered but used the hard-coded vertical anchor `y=112`. Replaced that placement with a tested 480×320 center-fit geometry helper. The previous 340×170 maximum fit bounds and aspect ratio are preserved; the complete rendered logo rectangle is now centered at (240,160).
- Connected the existing native BGM catalog and SDL3 playback path to the title scene: after the Boot splash, catalog track 0 (`title.m4a`) starts and its stream is serviced during the title loop. Missing audio hardware/decoder is non-fatal and does not prevent entering Story or Free Map. Playback is stopped before SDL shutdown.
- Regression coverage checks the exact centered rectangle, fit bounds, and invalid-dimension behavior.
- Next implementation target remains gameplay progression: replace the stage-zero-only Story runner with the confirmed native next-stage map/resource transition, keeping stage state and stage-specific animations in the same live application. The current patch does not claim that stage 1→2 progression is already connected.


### Story Result acknowledgement and per-stage Windows handoff — 2027-01-02

- Fixed a live input dead-end: the Result/GameOver overlay previously returned early whenever \`gameEndTransitionActive_\` was set, so Enter/Space/click/tap could never acknowledge it. Result acknowledgement is now handled before the transition input lock.
- Added an explicit Story result action decision with regression coverage: ordinary victory requests the next Story section; GameOver exits the current Story session; the final stage / process-21 Congraturation exits as campaign complete; invalid stage indexes are rejected.
- Registered the Story process-21 Congraturation presentation, and the result overlay now shows the relevant acknowledgement instruction.
- The Windows campaign runner now recreates its GameApplication for the next \`map.dat\` section after Result acknowledgement. Each stage loads its own \`stageNN.yas\` and stage-indexed \`map_stNN_*.pvr\` set; the ten-entry result-tier history is carried forward between those stage sessions.
- This is an explicit application-level stage handoff, not yet the native in-place \`GameStart(false) → LoadMapData(true)\` implementation. It intentionally preserves only the confirmed result-tier history across application instances; full SaveData/NSUserDefaults campaign persistence and exact same-instance Game object reset remain open.
- At the time this Story handoff was first added, \`map.dat\` sections 6–9 (zero-based indexes 5–8) were still blocked by the mode-3/control-7-or-11 loader path. The bounded Story-only recovery described in the following checkpoint supersedes that parser limitation; later script-command/runtime coverage remains a separate requirement.


### Story map.dat mode-3 bounded compatibility recovery — 2027-01-02

- The Story factory now opts into a separate parser policy for zero-based Story section indexes 5–7 / control 7 and index 8 / control 11. These are the four map.dat sections for which the stock ARM mode-3 prefix counter never reaches its bound.
- The compatibility path consumes exactly the control-byte number of length-prefixed name entries, then applies the existing checked 256 chained signed-BE16 cursor reads and existing descriptor/nested-command parser. It does not use hardcoded event-directory offsets from the manifest.
- Default parser calls and Free Map remain strict and continue returning `native_nonadvancing_mode3_prefix` for unsupported controls. The Story factory exposes a provenance boolean when this recovery was used.
- Synthetic tests cover control 7 and 11, exact prefix counts and cursor offsets, successful bounded event parsing, and rejection of the same inputs through the default/Free Map policy or mismatched Story section indexes.
- This is a Windows Story compatibility recovery based on the saved three-pack-identical layout manifest, not a claim that the original ARM loader's counter bug is fixed or that live campaign play has been visually verified. Nested gameplay command handlers remain subject to their own implementation coverage.


### Per-stage Story event text tables — 2027-01-02

- Corrected the Story campaign loop to pass the active zero-based stage index into `loadEnglishLocalization()`. The previous fixed index 0 kept requesting `StoryTxt00.strings` after the map and `stageNN.yas` had advanced.
- The event-text catalog formats selector 2 as `StoryTxt%02d.strings`; Story stages now request their matching `StoryTxt00` through `StoryTxt09` table.


### Original publisher logo bounds verified — 2027-01-02

- Inspected the original `logo.png` inside the companion resource archive. It is a 512×64 CgBI PNG; the nontransparent alpha bounds cover the complete 512×64 image, so transparent padding does not shift the visible artwork.
- With the current native-fit limit, the logical SDL rectangle is exactly (x=70, y=138.75, width=340, height=42.5), centered at (240,160) on the 480×320 canvas.
- Added a regression assertion for these exact original-resource dimensions and geometry. A live Windows screenshot is still needed to verify the complete scene scaling on the target display.


### TitlePicker wheel/swipe scrolling and tap confirmation — 2027-01-02

- Removed click-on-neighbor-row selection. The title menu selection now changes through wheel, vertical pointer drag, touch swipe, or keyboard arrows; tapping the visible title-list band confirms only the currently centered item.
- Added a shared scroll state for wheel and touch. Finger movement tracks the list continuously; release snaps to the nearest row. Wheel steps and keyboard navigation ease the menu textures through the five native Y/scale slots rather than replacing the selected atlas row in one frame.
- SDL3 touch events are handled directly, and virtual mouse events tagged `SDL_TOUCH_MOUSEID` are ignored so a single touch is never delivered twice.
- The existing textured mode-select atlases and source rectangles are retained. The renderer interpolates the row positions/scales and introduces the incoming sixth row below the clip as the list wraps.
- Regression tests cover wheel selection, swipe-vs-tap threshold, easing/settling, and texture positions at 0%, 50%, and 100% of a menu transition.
- Controller/joystick navigation is intentionally unchanged and not connected in this pass.
- Next: connect the confirmed `SaveData::Stage`, `NewStage`, first-clear and FreeMap purchase entitlement records to persistent Windows state and map selection; keep those stores distinct.
