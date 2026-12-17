# Research status

## Current cross-stage status — 2026-12-17

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Current verified native RE checkpoint before this update:** `78964985a550de69284c6894010559e7f6a21112`; main was verified at this SHA. No CI success is asserted for this documentation/analysis checkpoint.
- **Latest fully green code SHA:** `e57360d59519b776e5118fc77bda961e32c34e36`; exact-SHA Actions #49818233333 passed Apple Foundation, native progression, Python, and SDL3.
- **Research Stage 0–3:** 65.4% (17/26 weighted points), using the existing formal crosswalk in `docs/ROADMAP.md`. This score is not increased by documentation commits.
- **Stage 4 portable simulation core:** 50.0% (6/12 provisional implementation points).
- **Stage 5 resource/presentation runtime:** 8.3% (0.5/6).
- **Stage 6 desktop ports:** 6.25% (0.5/8; SDL3 shell only).
- **Stage 7 Android:** 0%; **Stage 8 optional systems/parity:** 0%.
- **Production GamePlay host / real GameStart + map-loader integration:** 0%; **playable-port readiness:** 0%.
- Keep research, implementation and playable readiness separate. Do not average unlike measures.

## Confirmed native RE results

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:

- Direct BL callers per architecture: GameSceneInit 11; GameStart 11; createTexture 4; Game::LoadMapData 1. Two additional tail-B transfers to createTexture come from startEpilogue and startFreeGame.
- Manager sceneFactory key 4 constructs a fresh Game then calls Manager::startGame at V7 `0xDF368` / V6 `0xE1134`; this is the only direct callsite to that helper in each slice.
- Manager::startGame dispatch table: 0 Story, 1 Free, 2 Tutorial, 3 Epilogue, 4 no-op, 5 Network; Manager+0x41 nonzero selects startResumeGame(Manager+0x44).
- GameStart always executes initState then LoadMapData(true). False executes the subsequent reset block; true skips it after a successful map load.
- Normal Story/Free/Tutorial/Epilogue pass false. Network passes an address-valued nonzero bool representation; its native source-level provenance remains Open.

## Confirmed Resume lifecycle and saved-process gates

Saved in docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md:

- Manager::startResumeGame stores mode in Manager+0x44, sets Manager+0x41=1 and requests scene 4.
- Game::startResumeGame accepts modes 0/1, stores Game+0xA7E4 and orders GameSceneInit → createTexture → suspendLoad → clearSuspendSaveData.
- A non-null preference NSData path restores +0xA7E0 and +0xA844 before GameStart(true). The remainder of the payload is restored after map load.
- Saved process selector 1, 3–5, and conditionally 2 trigger a secondary GameStart(false) + GameSceneInit. Selector 2’s gate is exact: Free mode only, map index outside 29–36 or a clear bit in mask 0xBF (map index 35 is the sole clear-bit member in that range).
- ARMv6/ARMv7 call PCs and branch conditions match; key tables and all exact PCs are in the technical note.

## Confirmed process-2 / Free-map route

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:
- Game process handlers are confirmed: 1=updatePreEvent, 2=updateFadeIn, 3=updateStageAnimation, 4=updateMapView, 5=updateBaseSelectInfo (paired entry addresses in the note).
- The same Free-map mask 0xBF is used in saved-process-2 Resume, updateMapView and updatePreEvent.
- Free Map IDs 29–34 and 36 take process1 → Script → toStartAnimation. Map ID35 is excluded from 0xBF; updateMapView still enters process1 through secondary mask 0x2A06FFC3 and BGM3, but updatePreEvent then selects process5 / BaseSelectInfo instead of the YAS animation.
- Resume therefore re-enters GameStart(false) + GameSceneInit + process2 for map35 and IDs outside 29–36, rebuilding FadeIn/MapView and the correct map-specific continuation; IDs29–34/36 preserve the restored continuation.
- freemap.dat section36/mapID35 contains 8 events (one type1, seven type4). This is only a correlation; native routing does not branch on event-type counts.

## Confirmed BaseSelectInfo dismissal and neutral-base candidate state

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:

- `Game+0x3818` is the mirrored touch-end latch `TextWindow+0x54` inside embedded BaseSelectInfo. show() resets it, touchEnd sets it, BaseSelectInfo::update mirrors it, and Game process 5 consumes it, clears A7DC and advances to process 6.
- `kSelectHeadBase` is localized as “Choose your headquarters. (From among the neutral bases.)”.
- `Game+0xA7DC` is the pending neutral-base candidate index used by drawUseBase and singleTapEndSelectHeadBase. A neutral row can become the candidate; matching selection calls selectPlayerHeadBase → SetBaseUser.
- No explicit constructor initialization for A7DC was found in the examined ARMv6/ARMv7 constructors; A7DC is absent from the mapped Game suspend prefix and BASE_DATA/ARMY_DATA copy spans. Its initial value and any indirect writes remain Open.

## Confirmed process-6 neutral-head selection and commit

Saved in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md:
- Process-6 touch end stores the point at Game+A628/+A62C and starts pending tap A6A8. Process-6 update increments it and, only when strictly greater than the adaptive threshold, resets it to -1 and invokes singleTapEndSelectHeadBase.
- A quick second release before the threshold is doubleTapEnd/zoom. A7DC candidate creation and confirmation are two separate deferred single-tap expirations.
- selectPlayerHeadBase copies neutral soldier slot +0x18 into the active state's soldier slot, mirrors the active soldier amount into its dispatch pool slot, clears +0x18, then calls SetBaseUser(baseIndex,activeState).
- It stores the base index in active STATE_DATA +0x04 and Game+A624. Free Map enters toStartAnimation; Network calls sendHeadBase, shows WaitBaseSelect and enters process 7. Actual network packet semantics remain Open.

## Confirmed Game+A624 architecture-specific initialization

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`: ARMv7 Game C2 stores -1 into Game+A624 at 0x339D4. No corresponding direct store or identified overlapping fill is present in the inspected ARMv6 C2 constructor; its pre-GameSceneInit value remains Open. Both slices then overwrite A624 in GameSceneInit from STATE_DATA[0]+0x04 before `setProcess(2)` (V7 0x38124; V6 0x39290). Do not transfer the ARMv7 sentinel claim to ARMv6 or to A7DC.

## Confirmed Free Map start YAS and process-8 → process-9 gate

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`: both slices resolve `toStartAnimation()` to `b_start_001.yas` (V7 0xF6A48; V6 0xF8A48), then call open → loadTexture(nullptr) → setVisible(true) → play(1) → process8. The archive YAS validates to 39 frames with `b_start_001.png`, 58 texture records and all durations 1.

Free Map mode first invokes RunStartScript, which reserves Script+0x118 and sets Script+0xB48. Process8 bypasses EventCtrl/isRun; updateStartAnimation advances the YAS until isPlayEnd, disposes its texture, sets process9, clears A6A8 and plays BGM3. EventCtrl gets its next chance on the following GameScene invocation, and process9 is gated by Script::isRun.

## Confirmed Free Map type-0/type-1 Script ordering

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:
- Free Map IDs 29–34/36 each have one immediate type0 and one deferred type1 descriptor; the per-map indices, counts and first opcodes are tabulated. updateMapView directly calls RunStartScript before toStartAnimation; it appends the deferred type1 behind the already-active type0, so both execute before the YAS start animation.
- Map ID35/section36 has no type0; its only type1 is event index5. It takes BaseSelectInfo first, then toStartAnimation is the first RunStartScript caller. Process8 bypasses EventCtrl until the YAS ends; event5 gets its first EventCtrl opportunity afterwards.
- Map35 event5's first nested command is opcode37 ifScript(category5,target7), testing isEntryState(0)==0. Raw payload and branch semantics are recorded.
- Previous generalization corrected: post-YAS script eligibility is map35-specific, not common to every Free Map ID29–36.

## Completed Free Map startup Script event traces — map IDs 35 and 29

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`: map35 event5 (section36, type1, 27 commands) has a complete command-by-command decode and CFG. It checks isEntryState(0..3), and for each entered state converts every exact inventory item 0 to item 1 using paired itemScript(-1/+1) loops. It then waits 10, emits EventText numeric tuple (2,217,0,0), waits 10 and reaches the command-list boundary.

Map29 event1 (section30, type0, 6 commands) checks EventFlag group2 bit43 (read-only operation3). Clear → branch over skipGoto; set → configure Script+0x11C target5. It requests BGM selector2. sentenceScript in Free Map skips Story-only logic and double-increments the command cursor, bypassing the present waitScript(15), then ScriptFuncEnd closes the event. The immediate type0 event is reserved before deferred type1 event0.

## Completed map-29 startup Script event pair

Saved in `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`: the 38-command deferred type-1 event index0 is fully decoded, with all ifScript/goto/skip edges, waits, effectScript and mapScroll parameters, nine EventText tuples, disabled bgmFadeScript gate, final EventFlag mutation and ScriptFuncEnd.

Map29 EventDataInit immediately queues type-0 event index1. updateMapView RunStartScript releases deferred type-1 index0 behind it. Both events test group2 bit43; the deferred event finally sets the bit via opcode4. That mutation saves the 16-word group-2 flag array into SaveData::Skip/direct_flag.dat. The bit's repeat-visit/skip-enable role is **Inferred**, not a proven player-facing label.

Map35 event5 (type1, 27 commands) is also fully decoded in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md: four state-gated inventory loops, exact item0→item1 conversion, then wait/EventText/wait.

## Active native reverse-engineering task

Trace the remaining map32 event types 2 and 4 (event indexes 2,3,4,7,10,11) from their native EventCheck callers to the exact descriptor predicate. Establish which records can actually match which call arguments and runtime phase, then decode their nested command lists and cross-reference state mutations with startup/type3 effects. Keep event types numeric; do not infer player-facing names from descriptor byte values. No implementation.

## Map ID 30 / section 31 — structural checkpoint (2026-12-17)

- **Confirmed:** original `freemap.dat` section 31 bounds are `[0x3DBAC,0x3F4FF)`, size `0x1953`. Native mode-0 prefix and all 256 chained signed-BE16 cursor reads lead to event-count offset `0x15EE` (file offset `0x3F19A`), count 6; the event parser consumes exactly through section end with zero trailing bytes.
- **Confirmed:** event index 1 is type 0 with six nested commands; event index 2 is type 1 with 31 nested commands. Their descriptor offsets are `0x1637` and `0x1680` section-relative.
- **Confirmed:** command 0 in both records is `25 01 00 02 00 2D 02`: category-1 ifScript to command 2, checking EventFlag group 2 bit 45 for clear. Immediate/deferred skipGoto configurations are raw targets 5 and 30.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`, section 3; original asset SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Open:** bit 45 player-facing meaning and whether its role parallels map29 bit43. No semantics are transferred between maps.
- Research Stage 0–3 remains **65.4% (17/26 weighted points)**; this structural documentation checkpoint does not change the score.


## Map ID 30 / section 31 — full startup Script trace (2026-12-17)

- **Confirmed:** type-0 event index 1 runs before deferred type-1 event index 2 on the mask-selected Free Map startup route. The immediate event checks group2 bit45; clear branches over skipGoto, set configures target5; BGM selector2 is requested; sentenceScript's native double cursor advance bypasses the following wait15.
- **Confirmed:** deferred event index2 has all 31 commands decoded, including waits, all nine EventText tuples, selector11/mode2 state-0 base-point effect, selector18/mode0 at matrix coordinate (2,0), disabled BGM-fade gate, terminal ScriptFuncEnd, and the final flag writer.
- **Confirmed:** both startup events check EventFlag(group2,bit45,operation3); deferred command29 sets the same bit with operation1. Group2 mutation follows the native SaveData::Skip persistence tail.
- **Confirmed:** selector18 enters the generic base-cursor effect path, subtype1, using `base_flash.png` and Script control state18; completion is update-call-driven. The resource is absent from the reduced archive, so the visual name is Open.
- **Inferred:** bit45 is a persistent completion/skip-enable marker for map30's event pair. Its player-facing name and whether a live skip request is made remain Open.
- **Open:** localized text/speaker meaning of the nine EventText tuples; base_flash atlas visual; live timing/presentation.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 3; `docs/MAP_EVENT_NOTES.md` opcode 0/18/30/35/37/flagScript/ EventFlag sections.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**; this RE note does not change the measure.


## Map ID 31 / section 32 — structural checkpoint (2026-12-17)

- **Confirmed:** section bounds `[0x3F4FF,0x416F1)`, size `0x21F2`; mode-1 control byte `0x0D` at offset `0x13AB`; thirteen prefix entries; all 256 signed-BE16 cursor reads end at event-count offset `0x1EAF` (file offset `0x413AE`).
- **Confirmed:** six event records parse exactly to section end with zero trailing bytes. Event0 is type2/38 commands; event1 is type1/42 commands; event2 is type0/6 commands; events3–5 are type4 (7/10/10 commands).
- **Open:** whether type2/type4 records participate in any startup path; do not assume event-index order is execution order.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 4; same verified original `freemap.dat` SHA.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**.


## Map ID 31 / section 32 — full startup Script trace (2026-12-17)

- **Confirmed source/container:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; section bounds `[0x3F4FF,0x416F1)`, size `0x21F2`; native mode1 and all 256 signed-BE16 cursor reads reach six records, with zero trailing bytes.
- **Confirmed event directory:** event0 type2 / 38 commands; event1 type1 / 42 commands; event2 type0 / 6 commands; events3–5 type4 / 7, 10, 10 commands. The startup pair is type0 index2 and deferred type1 index1, not event-index order. Event types2/4 are separate EventCheck-triggered paths.
- **Confirmed startup queue:** mapID31 is in the set-bit branch of FreeMap mask 0xBF (offset2). EventDataInit reserves type0 event index2 immediately and stores type1 index1 as pending Script+0x118; RunStartScript releases the type1 event later. Type0 therefore executes first despite its larger descriptor index.
- **Confirmed native itemScript semantics in both slices:** ARMv7 entry 0x6EB8C / ARMv6 0x70390 (same body shape, paired PCs +0x804). Positive control inserts item values into first free slots of STATE_DATA+0x28; negative control removes exact-value matches; zero is a no-op; special value90 has its own branch. The first five type1 commands add +1 of values 0, 2, 3, 7 and 5, in order, to STATE_DATA[0], without overwriting occupied slots. Pre-event inventory contents remain Open.
- **Confirmed immediate event:** checks EventFlag(group2,bit47,operation3/check) expected clear. Clear branches over skipGoto; set configures skip target5. Marker41 is a no-op; Free-mode sentenceScript double-advances the command cursor and bypasses waitScript(15); there is no BGM command.
- **Confirmed deferred event:** the five item insertions happen before its bit47 check. It then uses skip target41 when bit47 is set, runs state-0 base-point YAS effect (wait flag1), emits eleven numeric EventText tuples, scrolls to matrix(8,0), runs the corresponding base-point YAS animation with wait flag1, then scrolls to STATE_DATA[0]'s current head-base. The final flagScript sets EventFlag(group2,bit47,operation1/set) and terminates the script.
- **Confirmed persistence:** group2 mutations use the native SaveData::Skip persistence tail, copying all 16 group2 words and invoking SaveData::Skip::save().
- **Inferred:** bit47 is a persistent map31 startup completion/skip-enable marker. It does not automatically branch to the skip target; opcode35 only configures Script+0x11C and Script::skip() performs the jump after a separate skip request.
- **Open:** pre-event STATE_DATA[0] inventory contents; localized names for item values 0,2,3,7,5 and the eleven EventText tuples; live timing/presentation. No semantics are transferred from map29 bit43 or map30 bit45.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 4; `docs/MAP_EVENT_NOTES.md` opcode7 / EventFlag / opcode35 / opcode37 sections.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**; this RE note does not change the measure.


## Map ID 32 / section 33 — structural checkpoint (2026-12-17)

- **Confirmed:** original freemap.dat section bounds `[0x416F1,0x438F2)`, size `0x2201`; 21×21 dimension factors; mode-0 control byte `0x0C` at section offset `0x0C7F`; 12 prefix entries; all 256 signed-BE16 cursor reads end at event-count offset `0x1624` (file offset `0x42D15`), count 16.
- **Confirmed:** all 16 event records parse exactly to section end with zero trailing bytes. Event0 type0/12 commands; event1 type1/29; events2–4 type4/16,23,51; events5,6 type3/28 each; event7 type4/9; events8,9 type3/28 each; events10,11 type2/9 each; events12–15 type3/28 each.
- **Open:** native execution role of events2–15; the initial event index does not by itself establish order.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 5; source asset SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**.


## Map ID 32 / section 33 — full startup and area-event gate trace (2026-12-17)

- **Confirmed source/container:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; section bounds `[0x416F1,0x438F2)`, size `0x2201`; 21×21 dimensions; mode0 control `0x0C`; twelve prefix entries; all 256 signed-BE16 cursor reads reach event count 16 at section offset `0x1624`; all event records parse to section end with zero trailing bytes.
- **Confirmed directory:** event0 type0/12 commands; event1 type1/29; event2 type4/16; event3 type4/23; event4 type4/51; event5,6,8,9,12,13,14,15 type3/28 each; event7 type4/9; event10,11 type2/9 each.
- **Confirmed startup scheduling:** EventDataInit immediately reserves type0 event0; defers type1 event1 through Script+0x118; RunStartScript releases it after event0. MapID32 follows the set-bit branch of FreeMap mask0xBF.
- **Confirmed startup script:** type0 sets EventFlag group0 bits1–4, checks group2 bit49 for clear, requests BGM selector2; Free-mode sentenceScript double-advances over waitScript(15). Deferred type1 checks group2 bit49 and, after its EventText/effect/mapScroll sequence, sets that bit. Group2 mutation follows SaveData::Skip/direct_flag.dat persistence.
- **Inferred:** group2 bit49 is a map32 startup completion/skip-enable marker. Opcode35 only configures skip target; Script::skip() consumes it after a separate skip request. Do not copy bit43/45/47 labels from other maps.
- **Confirmed startup-to-trigger link:** the four group0 bits set by event0 are read by IsEventAppear condition-category-1 predicates in eight type3 descriptors (indexes5,6,8,9,12,13,14,15). Bit→records: 1→5/8; 2→6/9; 3→12/13; 4→14/15. Each pair uses one identical 1×1 chip-area descriptor and complementary owner filters +19=0/1. All have +18=0,+20=0.
- **Confirmed runtime caller:** BattleFunc checks EventCheck(3,0,armyIndex,0) for its 30 ARMY_DATA indexes (ARMv7 0x2F174 / ARMv6 0x30130). CheckAreaEvent resolves the descriptor anchor, tests the army's interpolated point inside the one-chip rectangle, filters by army owner, and records army/event attribution on a qualified match.
- **Boundary:** static eligibility and native trigger logic are proved; a live army entering one of the map regions and the subsequent visible script are not asserted. The eight nested type3 bodies are the next task.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` sections 5.1–5.4; `docs/MAP_EVENT_NOTES.md` ConditionCheck/EventDataInit/EventCheck/CheckAreaEvent.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**.


## Map ID 32 / section 33 — common type-3 area script decoded (2026-12-17)

- **Confirmed:** eight type-3 lists (event indexes 5,6,8,9,12,13,14,15) are 28 commands each. Raw comparison shows only four command positions differ: 9,17,26 select STATE_DATA row 0/1 to match the descriptor owner filter; 27 clears the same group0 bit that gated appearance.
- **Confirmed:** each list starts by assigning Random(101) to Script+0x78[11], then conditionally branches to command27 when the value is >75. Remaining values pass through randomGoto's six target entries [3,3,3,11,11,20], giving encoded branch multiplicities 3:2:1, not measured frequencies.
- **Confirmed:** the three branches queue EventText tuples (2,135,0,0), (2,136,0,0), or (2,137,0,0), then modify the current event army via Game+0xA800 / ARMY_DATA+0x08 by +3, +5 or +7 respectively, subject to the native 999 per-owner total cap. GeneralMessage uses the matched owner state and its runtime STATE_DATA[owner].+0x14 general ID.
- **Confirmed:** all paths clear the matching group0 bit at command27; the >75 branch clears it without EventText/troop change. The lists have no opcode42; ScriptFunc ends them when cursor reaches list length. They contain no opcodes18/22/24/25/26.
- **Inferred:** each bit gates a one-shot spatial opportunity shared by the owner0/owner1 descriptor pair; a completed script makes both descriptor variants fail IsEventAppear until a later writer sets the bit again.
- **Open:** actual RNG outcomes, live army movement/visible UI, runtime general IDs and localized dialogue text.
- Evidence: `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md` section 5.5; `docs/MAP_EVENT_NOTES.md` expressionScript outer selector5/6, ConditionCheck, opcode0/1/37/38/39.
- **Next:** map32 event types 2/4 and their native EventCheck caller matching.
- Stage 0–3 research remains **65.4% (17/26 weighted points)**.
