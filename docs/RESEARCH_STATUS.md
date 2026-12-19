# Research status

## Current cross-stage status — 2026-12-19

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Latest verified native RE evidence checkpoint:** original freemap.dat section27 all-six caller routes and all-six event bodies are complete in docs/FREEMAP_SECTION27_NATIVE_CALLER_TRACE_NOTES.md. Its short-event streams total27 commands/203 wire bytes/176 native bytes; event0 tone/generalMessage sets group0 bit7, submits tuple(2,1,0,0), then writes Game+A850 result1; events2/3/4 set group0 bits9/8/10 after tone/generalMessage pairs; event5 uses selector7 anchor0, tuple(2,0,0,0), state0 generalMessage and wait0/end-of-list. Runtime values and event reachability remain Open.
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

## Map ID 32 / section 33 — all triggered-event records traced (2026-12-18)

This supersedes the earlier structural-only and type-3-only status entries above.

- **Confirmed source/container:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; section bounds `[0x416F1,0x438F2)`, size `0x2201`; 21×21; mode0/control `0x0C`; event-count offset `0x1624`; 16 descriptors parse to section end with zero trailing bytes.
- **Confirmed type-2 events 10/11:** `DamageCalculate` calls `EventCheck(2,4,oldBaseValue,0)` before resetting the old BASE_DATA+0x1C field. Their descriptors/rectangles select base11/base15, require the matching group0 bit clear, and each nine-command body performs its mapped base-chain/map-write/soldier-add/flag-set sequence. Both mapWrite calls resolve to distinct map32 mapReWrite branches and append OverrideMapChip records to Game+0xA3E0.
- **Confirmed type-4 events 2/3:** `SetGameEnd` issues `EventCheck(4,4,state,0)` for states0..3 (V7 calls `0x15D1C/0x15DA0/0x15E28/0x15EB0`; V6 `0x16830/0x168B4/0x1693C/0x169C4`). Exact selector4 comparison matches event2 filter0 to state0 and event3 filter1 to state1. Their 16/23-command bodies set group2 bits51/50 and call gameEndScript with numeric result1/0.
- **Confirmed type-4 event7:** selector1 uses the turn-end path; its nine-command body increments Script+0x78[4], tests equality with2, re-arms group0 bits1–4, then resets the counter. Initial counter value and first successful turn remain Open.
- **Confirmed type-4 event4 trigger:** original descriptor is section `0x1869` / file `0x42F5A`, selector +18=5, unconditional +6=0, signed +19=4 and +20=0. Selector5 reads only signed +19; 4 is wildcard. The caller is the owner-difference branch in `SetBaseUser`: V7 entry/compare/EventCheck PCs `0x2CE2C/0x2CF10/0x2CF38`; V6 `0x2DDA4/0x2DE88/0x2DEB0`; arguments are `EventCheck(4,5,newOwner,0)`.
- **Confirmed event4 command-flow defect/loop:** all 51 records parse exactly (341-byte raw stream, SHA-256 `4965cdd078d23a1c34bc3c2f06970a7db4bea9255cd0edfc660614e871701326`). Command0 opcode41 advances to command1. Command1 is opcode37 with category13 and target0. Both ConditionCheck implementations return1 for categories above5 (V7 `0x73420 → 0x73778`; V6 `0x74C68 → 0x74FC0`). ifScript stores target-1; ScriptFunc's common increment returns the cursor to0, then its in-function dispatch loop repeats (V7 fetch/advance/loop `0x73890/0x73BB8/0x73BD4`; V6 `0x750D8/0x753FC/0x75418`). The two-command cycle does not yield or reach commands2–50; their message/tone/flag payloads are structurally present but not runtime effects of this path.
- **Inferred:** when this event is actually reserved following a normal ownership transfer, the non-terminating ScriptFunc call likely stalls gameplay. The inspected native loop is Confirmed; the user-visible consequence and design intent are not.
- **Open:** semantic name of BASE_DATA+0x1C; exact visual meaning of OverrideMapChip records; initial Script+0x78[4] value; localized EventText text and result labels; live entry of a base into the type-2 regions; external teardown/watchdog behavior and the authored intent of event4's loop.
- Evidence: `docs/MAP32_TRIGGER_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`, `docs/FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`.

## Map ID 33 / section 34 — triggered and startup event streams closed (2026-12-18)

- **Confirmed source/container:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; section bounds `[0x438F2,0x45550)`, size `0x1C5E`; mode0/control `0x0C`, 12 prefix entries; all 256 signed-BE16 cursor reads end at `0x1866`; five records parse to section end with zero trailing bytes.
- **Confirmed event directory:** event0 type0/6 commands, event1 type1/36, event2 type4/7 (descriptor `0x1992`, selector4, +19=0), event3 type4/45 (descriptor `0x19E0`, selector4, +19=1), event4 type4/51 (descriptor `0x1AE9`, selector5, +19=4).
- **Confirmed trigger callers:** event2/event3 use SetGameEnd → EventCheck(4,4,state,0); selector4 exact signed-byte filters select state0/state1 respectively. Event4 uses SetBaseUser → EventCheck(4,5,newOwner,0); selector5 reads signed +19 only and treats value4 as wildcard. Same caller/selector semantics documented in paired-architecture Map32/SetBaseUser notes.
- **Confirmed event2:** seven commands; tone fade-in, EventText tuple `(0,30,5,26)`, tone fade-out, wait10, EventText `(2,1,0,0)`, gated bgmFadeScript with gate0 (no change), gameEndScript result1.
- **Confirmed event3:** 45 commands. It checks group2 bit53 for clear; when clear it bypasses skipGoto target configuration, when set it configures skip target43. It then plays BGM selector2, invokes two flash effects and mapped sound selectors24/14, submits 12 numeric EventText tuples with waits/fades, sets group2 bit53 (which invokes the group2 SaveData::Skip persistence tail) and ends through gameEndScript result0. Opcode40 exits ScriptFunc; trailing opcode42 is not reached.
- **Confirmed event4:** distinct 341-byte stream SHA-256 `21b670a8997bd18ee1b5633d67262c5177d39f46fd4aff4b3931cfd427d79311`. All 51 commands are decoded. Initial neutral-base count <=17 branches directly to command50 ScriptFuncEnd; otherwise predicates on group0 bits13/14, state0 base count <=27, bits10/17, state1 base count <=20, bits7/21, state0 base count >=4, bits10/24 and state1 base count >=4 select the four presentation branches. The graph is forward-only/acyclic; branches converge at command49→50 or direct command50. Group0 mutations are: set14/clear21; set17/clear24; clear14/set21; clear16/set24. No Map32 category13 loop or Map33 group2 bit53 write occurs in this script.
- **Confirmed startup order:** event0/type0 is reserved immediately during EventDataInit; event1/type1 is stored at Script+0x118. The Map ID33 updateMapView RunStartScript call (V7 `0x17288`, V6 `0x17E38`) reserves event1 after event0. Both run before the later toStartAnimation/YAS path for Map IDs29–34.
- **Confirmed event0 startup body:** EventFlag(group2,bit52,check) expected clear; if set, skipGoto configures target5. Requests BGM selector2. sentenceScript in Free Map doubles the command cursor increment and bypasses waitScript(15); command5 ScriptFuncEnd then closes the event.
- **Confirmed event1 startup body:** checks the same group2 bit52; if set configures skip target35. It emits 15 EventText records (the final tuple is `(2,125,0,30)`), then sets group2 bit52 and saves the group2 flag array through SaveData::Skip before ScriptFuncEnd. The bit52 write is the only direct mutation of this bit in the startup pair.
- **Inferred:** group2 bit52 is a persistent first-visit/revisit marker whose set state enables skip configuration. Native read/write and save behavior are Confirmed; the semantic label and original design intent remain Open.
- **Open:** localized text/player-facing meanings for numeric EventText/flags/result selectors; actual runtime state/counts and selected event4 branch; live UI timing/presentation. No further Map33 event payload remains open.
- Evidence: `docs/MAP33_TRIGGER_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, `docs/MAP32_TRIGGER_EVENT_TRACE_NOTES.md` §2.1/2.3/2.7, `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`, `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`.

## Map ID 34 / section 35 — all five event records traced (2026-12-18)

- **Confirmed section:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; bounds `[0x45550,0x4707B)`, size `0x1B2B`; mode0/control `0x0C`; 12 prefix entries; table begins `0x0FEC`, first BE16=26; 256 chained signed-BE16 cursor reads end at `0x17F0`; 5 records parse exactly to section end, no trailing bytes.
- **Confirmed event directory:** event0 type0/6 commands, event1 type1/45, event2 type4/7 selector4/+19=0, event3 type4/19 selector4/+19=1, event4 type4/51 selector5/+19=4. Native nested command strings are marker+payload; the signed-length header is excluded.
- **Confirmed startup scheduling:** event0/type0 ReserveScript occurs immediately in EventDataInit; event1/type1 is stored at Script+0x118 and later released by updateMapView's RunStartScript (V7 `0x17288`, V6 `0x17E38`), behind event0. Map34 belongs to the Map IDs29–34 route, so startup events run event0 then event1 before toStartAnimation/YAS.
- **Confirmed event0:** six commands. Condition checks group2 bit54 expected clear; when set, skipGoto configures target5. Requests BGM selector2. Free Map sentenceScript double-advances the command cursor and skips the present waitScript(15); opcode42 closes the event.
- **Confirmed event1:** 45 commands. It checks the same group2 bit54; when set it configures skip target44. It waits, runs effectScript selector11/mode2 on STATE_DATA[0]'s head base and waits for completion; emits EventText tuples (0,111,2,5), (1,112,9,21), (0,113,2,5), (0,114,2,5), (1,115,8,20), (0,116,2,5), (1,117,8,20), (0,118,2,5), (1,119,8,20), (0,120,2,5), (1,121,8,20), (0,122,9,21), (0,123,2,5), (1,124,8,20), and (2,125,0,30); uses tone in/out; map-scrolls to explicit matrix coordinate(3,7), then to STATE_DATA[0]'s head base; sets group2 bit54 and persists it through SaveData::Skip; ends opcode42.
- **Confirmed event2:** seven commands, SetGameEnd selector4 state0. Tone-in/out, EventText `(0,27,2,7)`, wait20, EventText `(2,1,0,0)`, disabled BGM gate, gameEndScript result1.
- **Confirmed event3:** 19 commands, selector4 state1. Tests group2 bit55 clear; on set configures skip target17. BGM selector2; EventText `(2,0,0,0)`, `(0,126,2,5)`, `(1,127,9,21)`, `(0,128,2,5)`, `(1,129,9,21)`; sets persistent group2 bit55 and ends gameEndScript result0. Opcode42 after opcode40 is not reached.
- **Confirmed event4:** selector5 owner-change event; 51 commands, native command-string SHA-256 `44e20b772c4b029391fa5e96466fa717c9f744424ec775487dfe7198871bfcdc`. First condition neutral-base count<=17 branches to command50 end; otherwise tests group0 bits7/14 and state0 base count<=26; later tests bits7/21 and state0 base count>=4. Its two possible effect branches set14/clear21 or clear14/set21; all other paths run opcode41 advances to end. Graph is forward-only and acyclic, not a Map32-style loop.
- **Inferred:** group2 bits54/55 are persistent first/revisit markers controlling skip-target setup. Native reads/writes and group2 persistence are Confirmed; player-facing labels and design intent are not.
- **Open:** localized text for numeric EventText tuples; exact appearance of the selector11 base-point YAS asset; live UI timing; runtime flag/base counts selecting branches. No Map34 event payload remains structurally or command-flow undecoded.
- Evidence: `docs/MAP34_TRIGGER_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, `docs/MAP32_TRIGGER_EVENT_TRACE_NOTES.md` §2.1/2.3/2.7, `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`, `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`.

## Map ID 35 / section 36 — all triggered-event bodies traced (2026-12-18)

- **Confirmed source/container:** original \`freemap.dat\` SHA-256 \`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089\`; section bounds \`[0x4707B,0x490FE)\`, size \`0x2083\`; mode0/control \`0x0C\`; twelve prefix entries; all 256 signed-BE16 cursor reads end at \`0x1A36\`; event count8; every descriptor and nested command consumes to section end with zero trailing bytes. No type0 record. Event5 is the separate type1/27-command startup script.
- **Confirmed selector/caller map:** events0/1/2/3 are selector4 values +19=\`0/2/1/3\` → SetGameEnd states \`0/2/1/3\`; event4 is selector1 turnEnd wildcard +19..+20=\`0x270F\`; event6 is selector5 SetBaseUser owner-change wildcard +19=4; event7 is selector7 reference state0 with entry/union/ruin relation predicate. Exact paired ARMv6/ARMv7 caller addresses and gates are in \`docs/MAP35_TRIGGER_EVENT_TRACE_NOTES.md\`.
- **Confirmed command bodies:** all seven type4 scripts are fully decoded in \`docs/MAP35_TRIGGER_EVENT_TRACE_NOTES.md\`: event7's five-command result script; event6's 99-command owner-change state/flag graph; event4's 33-command turn/counter/map-link graph; and selector4 events0–3 (7/5/5/5 commands). Event6 and event4 graphs are forward-only; no Map32-style command loop exists.
- **Confirmed map-specific effect:** event4's \`mapFill(1,3)\` / \`mapFill(4,5)\` paths are no-ops for Game+0xA7E0=36, while \`mapWrite(1,3)\` / \`mapWrite(4,5)\` use the scenario36 OverrideMapChip append path.
- **Inferred:** event6's paired group0 bits track two presentation phases per entry state; event4's Script+0x78 slots4/5 count two separate map-link transitions. The mutations/control flow are Confirmed; authored intent and actual turn schedule are not.
- **Open:** initial Script slots4/5, runtime state/count predicates and active armies at the affected links, runtime STATE_DATA generalId, localized message content and exact visual meaning of the overlay chips.
- Evidence: \`docs/MAP35_TRIGGER_EVENT_TRACE_NOTES.md\`, \`docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md\`, \`docs/MAP_EVENT_NOTES.md\`.




## Map ID 36 / section 37 — all native routes, startup ordering and bodies traced (2026-12-18)

- **Structure:** original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089; section37 [0x490FE,0x4AAAF), size 0x19B1, dimensions 15×30; mode0/control 0x0C; 12 prefix entries; all 256 chained BE16 cursor reads end at 0x15E4; five events; nested parse exact to end, zero trailing.
- **Directory:** event0 type0/6 commands, event1 type1/34, event2 type4/7, event3 type4/39, event4 type4/51.
- **Type4 callers/bodies:** event2 → selector4 SetGameEnd state0; event3 → selector4 state1; event4 → selector5 SetBaseUser only after BASE_DATA sentinel and owner-change gate. All three native command bodies closed in paired ARMv6/ARMv7 trace.
- **Startup scheduling:** event0/type0 +6=0 immediately reserves index0 during EventDataInit; event1/type1 +6=0 stores index1 in Script+0x118. Map ID36 sets bit7 of mask0xBF; updateMapView RunStartScript V7 0x17288 / V6 0x17E38 reserves event1 behind active event0 and clears +0x118. Event0 dispatches first, then event1; both before the later YAS transition.
- **Event0 body closed (6 commands):** category1 checks group2 bit56 clear; when already set, opcode35 configures skip target5; opcode31 requests BGM2; opcode2 is sentenceScript, not effectScript. In Free Map it ignores payload, self-increments Script+0x10C then returns0, so common ScriptFunc postamble increments again and skips command4 waitScript(15). Opcode42 ScriptFuncEnd then completes event0 and promotes event1. Event0 does not mutate bit56.
- **Event1 body closed (34 commands):** same group2 bit56 condition; optional skip target33; opcode41 shared advance; 12 numeric EventText submissions; 14 waitScript commands (190 Script/EventCtrl wait-update passes); opcode32 selector14 maps to Manager::playSe(10); opcode21 flash stores RGBA(101,0,0,128) for 8 EventCtrl update passes; opcode30 bgmFade gate0 is a no-op; opcode4 sets and saves group2 bit56; opcode42 ends the event. Exact EventText tuples and command strings are in the technical trace; their localized content is not inferred.
- **Type4 details:** Event3 uses group2 bit57 and sets/saves it on completion; Event4 is a forward-only four-branch graph with category0 operand order B op A. Branch D clears group0 bit16 (not bit17).
- **Shared correction:** category0 compares B op A; Map33/34/35 threshold prose corrected. Exact details and architecture PCs in docs/MAP_EVENT_NOTES.md and map trace files.
- **Open:** live runtime values of startup/caller gates and group2 bits; actual BGM/SE playback; localized messages/resource labels; authored narrative intent.
- **Evidence:** docs/MAP36_TRIGGER_EVENT_TRACE_NOTES.md, docs/MAP_EVENT_NOTES.md, docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md, corrected Map33–Map35 traces, original freemap.dat hash and paired ARMv6/ARMv7 Mach-O.

## Map ID 37 / section 38 — all callers and all seven event bodies traced (2026-12-18)

- **Structure:** original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089; section38 [0x4AAAF,0x4CA16), size 0x1F67, section SHA-256 545ac5077deeac30b5e001a8792b32210f62abe426fcf6f9f6629f878aec072f; dimensions24×24. Mode0/control0x0C; 12 prefix entries (4/4/4); all256 chained BE16 cursor reads end at0x1AB4; seven events; all nested bodies exact to section end, zero trailing.
- **Directory:** type4 event0/7, event1/5, event2/5, event3/5; type1 event4/3; type4 event5/99; type4 event6/5.
- **Type4 callers:** selector4 SetGameEnd events0,1,2,3 map to state slots0,2,1,3 respectively; each route requires Game+0xA7EC bit, unset completion bool and GetSoldier(state)==0. Selector5 event5 is SetBaseUser only after BASE_DATA sentinel passes and owner changes. Selector7 event6 is called after each selector4 state branch and tests reference state0's entry/ruin/union relations. Paired ARMv6/ARMv7 PCs and args are in docs/MAP37_TRIGGER_EVENT_TRACE_NOTES.md §4.
- **Type1 startup:** event4 +6=0 is stored in Script+0x118. No type0 record. MapID37 fails first mask0xBF, then after BGM3 request matches bit27 of second mask0x2A06FFC3; updateMapView selects process1 and RunStartScript (V7 0x17288 / V6 0x17E38) reserves event4 and clears +0x118. Actual live map-view gate values remain unknown.
- **Event4/type1 body closed (3):** waitScript10 → numeric EventText (2,218,0,0) → waitScript10; 20 update passes per wait; no explicit terminator.
- **Events0–3,6 short type4 bodies closed:** event0 uses tone/generalMessage/tone, sets group0 bit7, waits20, submits (2,1,0,0), gameEnd result1. Events1/2/3 are tone/generalMessage/tone plus set group0 bit9/10/8 and ScriptFuncEnd. Event6 waits20, submits (2,0,0,0), waits20, dynamic generalMessage for state0, gameEnd result0. generalMessageScript reads STATE_DATA[state]+0x14 dynamically; never hardcode a localized message from the unresolved generalId.
- **Event5/99-command body closed:** selector5 owner-change event; 33 ifScript, 15 gotoScript, 10 shared advances, 16 toneScript, 8 generalMessageScript, 16 group0 flagScript and one ScriptFuncEnd. Native graph has48 forward edges and no cycles. Global short-circuit ends at neutralBaseCount>=18; first pass selects the first entry state with count>=30; second pass selects the first entry state with count<=4. All eight action bodies are tone-in/general-message/tone-out plus two group0 marker writes. Dynamic generalMessage tuples depend on each selected STATE_DATA generalId.
- **Raw anomalies preserved:** event5 command39 checks isEntryState(2)==0 while its associated count/flag group is state1; the later low-count state1 check uses isEntryState(1)==0. The final low-count state1 action clears group0 bit16 (not bit17). Neither byte sequence is normalized or called an authored error.
- **Open:** live entry/base/neutral counts, SetGameEnd/SetBaseUser gates, repeated selector7 reservation behavior, runtime generalIds, audio playback, localized message content and authored flag/story meaning.
- Evidence: docs/MAP37_TRIGGER_EVENT_TRACE_NOTES.md; docs/MAP_EVENT_NOTES.md; docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md; source freemap.dat and paired ARMv6/ARMv7 disassembly.

## Map ID 38 / section 39 — caller routes and all five bodies traced (2026-12-18)

- Source freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089; section39 [0x4CA16,0x4ECAF), size0x2299, section SHA-256 78e25aff1c8ba71951853790bf8c3e10af117214c3b3c5989b197f10b558233f; dimensions27x30; mode0/control0x0C; 12 prefix entries; 256 chained BE16 reads end at0x1E5C; 5 events; zero trailing bytes.
- All five type4 callers are proven in paired ARMv6/ARMv7: event0 selector4 SetGameEnd state0; event1 selector4 state2; event2 selector4 state1; event3 selector5 guarded SetBaseUser owner change; event4 selector7 relation predicate with reference state0.
- Four short command streams are byte-identical to independently traced Map37 bodies; Map38 routes were separately verified. The 99-command event3 graph has 48 forward-only edges, neutral-count short circuit >=20, high state-count >=36, low state-count <=4, and eight mutually exclusive tone/generalMessage/flag branches.
- Raw anomalies preserved: event3 command39 checks isEntryState(2)==0 in state1's first phase; final low state1 action clears group0 bit16, not bit17.
- Open: live caller flags/counts, entry/ruin/union relations, runtime generalIds, audio/text outcomes and authored meaning.
- Evidence: docs/MAP38_TRIGGER_EVENT_TRACE_NOTES.md, docs/MAP37_TRIGGER_EVENT_TRACE_NOTES.md, docs/MAP_EVENT_NOTES.md, paired disassembly.

## Map ID 39 / section 40 — all nine event streams traced (2026-12-18)

- **Structure:** original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089; 40 sections total, section40 final; bounds [0x4ECAF,0x5090B), size0x1C5C, section SHA-256 c613a09e770678f1dedc41d28fe7d150982b51d296b3fb595f489fc6c03aabfe, dimensions21x15; mode0/control0x0C; 12 prefix entries; all256 chained BE16 cursor reads end at0x1702; count9; nested data exact to section end.
- **Routes and startup:** all seven type4 callers are mapped in paired ARMv6/ARMv7 (turnEnd selector1, four SetGameEnd selector4 state slots, guarded SetBaseUser selector5, and selector7 relation predicate). Type0 event1 immediately reserves; type1 event5 is deferred then submitted by updateMapView's second-mask bit29 path, behind event1.
- **All bodies traced:** type0 event1 explicit BASE_DATA[23] type cleanup; type1 event5 wait20/EventText(2,219,0,0)/wait20; short type4 events2/3/4/7/8; event0's 15-command two-threshold turnEnd graph; event6's 99-command SetBaseUser graph.
- **Event0 graph:** Script+0x78[4] increments. Count3 sets BASE_DATA[23] type4, waits6 and appends `(3,2)` overlay via opcode26 mapWriteScript. Count7 clears first OverrideMapChip vector via opcode25 mapFillScript, waits6, resets BASE_DATA[23] type−1 with cleanup and counter0; other values end.
- **Event6 graph:** command hash c792eb09c8fd3f88d2943a43b60c190e86c8e761c76a0630d01016e784a2db83; 48 forward-only edges, no cycles. NeutralBaseCount>=12 short-circuits. High phase thresholds state0>=16/state3>=22/state2>=16/state1>=16; low phase all states<=3. Eight mutually exclusive tone/generalMessage/flag bodies. Preserve high-state1 `isEntryState(2)` guard and low-state1 clear of bit16 rather than bit17.
- **Shared corrections:** mapWriteScript is opcode26, mapFillScript opcode25. ToneScript args +3..+5 RGB, +6 max alpha, +7 wait flag; affected Map35–Map39 traces now consistently decode RGB(0,0,0), max alpha128, wait1 for `00 00 00 80 01` payloads.
- **Open:** only runtime state/count/flag values and cadence, actual rendered/audio/text outcome, dynamic generalIds, localized names and authored meaning.
- Evidence: docs/MAP39_TRIGGER_EVENT_TRACE_NOTES.md, docs/MAP_EVENT_NOTES.md, docs/MAP35–MAP38 trigger traces, original freemap.dat and paired ARMv6/ARMv7 disassembly.

## map.dat section 1 — all six event bodies decoded; section2 structural checkpoint saved (2026-12-18)

- **Source/resource selection:** original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; map.dat size105397, SHA-256 b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177; version1, 13 sections, header0x3C. Fresh `startStoryGame()` sets A7E4/A7E8/A7E0=0, calls GameStart(false), whose native body calls LoadMapData(true); MapData selector0 selects map.dat, index0 selects section1.
- **Section1 structure:** file bounds [0x3C,0x1699), size0x165D (5725), section SHA-256 74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc, extents15x15. Control0x05 at section0x91F: mode1, five prefix records grouped one each; table0x94D, first signed BE16 +238, initial cursor0x0A3D; all256 reads end at event-count offset0x1237; event count6; exact nested parsing to section end, zero trailing.
- **Directory:** event0 type0/9; event1 type1/46; event2 type4/28 raw `03 01 04`; event3 type4/22 raw `04 03 00`; event4 type4/4 raw `04 00 00`; event5 type4/43 raw `05 04 00`.
- **All type4 caller routes closed in paired ARMv6/ARMv7:** event2 selector3 from `SetBattle(BASE_DATA&,armyIndex)`; arguments `EventCheck(4,3,armyOwner+1,baseOwner+1)`, pair values1/4 either order, `isBattled` false. Event3 selector4 SetGameEnd state3, A7EC bit3 enabled, completion false, GetSoldier(3)==0. Event4 selector4 SetGameEnd state0, equivalent bit0/completion/GetSoldier(0)==0 gates. Event5 selector5 SetBaseUser only after valid BASE_DATA sentinel and actual owner change; `EventCheck(4,5,newOwner,0)`, +19=4 wildcard, +20 ignored. Exact PCs and handler readers: technical trace §§5–6.
- **Story startup ordering closed:** event0/type0 immediately reserves index0; event1/type1 stores index1 in Script+0x118. Fresh Story runs process0 IntroductionText → process2 FadeIn → process4 MapView → process3 stage YAS. After that YAS completes, updateStageAnimation calls RunStartScript for selector0, which submits event1 behind event0 and clears +0x118. Event0 gets first Script opportunity; event1 gets its first ordinary EventCtrl opportunity on the GameScene update following YAS completion.
- **Event0/type0 body (9) closed:** group2 bit1 clear condition, optional skip target8 if set, BGM2, sentenceScript (at fresh section index0 its terminal check is bypassed; double cursor increment skips command4), shared advances, wait30 update passes and ScriptFuncEnd.
- **Event1/type1 body (46) closed:** stream 189 bytes, SHA-256 bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d. Entry gate checks group2 bit1 clear; if set, skip target45. Three selector11/mode2 effect waits target STATE_DATA0/3/0. Twelve numeric EventText tuples (1,1,1,20), (0,2,2,0), (1,3,1,20), (0,4,2,0), (1,5,1,20), (0,6,2,0), (0,7,3,5), (1,8,4,21), (0,9,3,5), (1,10,4,21), (0,11,3,5), (2,12,0,0). Sixteen waitScript commands (60,20,10,20,10,10,10,30,20,10,10,10,10,30,20,20 update passes). Opcode30 at command43 is no-op; command44 sets/saves group2 bit1; command45 ScriptFuncEnd.
- **Event2/type4 SetBattle body (28) closed:** SHA-256 8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2. Entry checks group2 bit2 clear; if set, skip target27. Three SE command selectors map to SoundEffect indices19/20/8. Two flash commands use RGB(127,127,127), alpha128, countdown4; draw only on odd countdown. Tone-in/out are black RGB, max alpha128, eight ToneFunc updates each. Six numeric EventText tuples `(0,13,3,5)`, `(1,14,2,3)`, `(0,15,3,5)`, `(1,16,2,2)`, `(0,17,3,5)`, `(1,18,2,2)`. Eleven waitScript commands total 14/20/20/20/30/10/10/10/10/10/20 update passes. Command26 sets/saves group2 bit2; command27 ScriptFuncEnd.
- **Event3/type4 SetGameEnd state3 body (22) closed:** SHA-256 185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2. Wait20, EventText(2,24,0,0), no-op bgmFade, group2 bit3 clear check; if set, skip target20 and BGM2. Then tone-in, five numeric EventText tuples `(0,19,2,0)`, `(1,20,1,20)`, `(0,21,2,0)`, `(1,22,1,20)`, `(0,23,2,0)` with waits, no-op bgmFade, tone-out, sets/saves group2 bit3 and runs gameEndScript(0). Opcode40 clears ScriptStack; trailing opcode42 command21 is unreachable.
- **Event4/type4 SetGameEnd state0 body (4) closed:** SHA-256 f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98. Wait20, EventText(2,25,0,0), no-op bgmFade, gameEndScript(3). Opcode40 writes Game+0xA850=3 and clears ScriptStack. It is a present numeric result, but no display label is assigned.
- **Event5/type4 SetBaseUser body (43) closed:** stream258 bytes, SHA-256 b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09. Global short-circuit: neutralBaseCount>=6 → ScriptFuncEnd. Otherwise four priority branches: if group0 bit0 clear and state3 base count>=15, body A; if bit1 clear and state0>=3, body B; if bit2 clear and state3<=3, body C; if bit3 clear and state0<=3, body D. Each selected body tone-in/message/tone-out (black RGB, max alpha128, six ToneFunc updates) plus two group0 flag writes. Numeric EventText tuples `(0,110,3,6)`, `(0,105,2,1)`, `(0,112,3,7)`, `(0,107,2,2)`. The graph has 16 strictly forward conditional/goto edges, no cycles; first qualifying body exits to common end. Preserve group0 set/clear transitions exactly. Group0 is not covered by EventFlag's special SaveData::Skip group2 save tail.
- **Flag dataflow:** event0/event1 use group2 bit1; event1 sets/saves bit1. Event2 uses group2 bit2 and sets/saves bit2. Event3 uses group2 bit3 and sets/saves bit3. Event5 manipulates group0 bits0–3; their persistence/other consumers remain Open.
- **Open for section1:** runtime caller owner/state/count/flag values; actual event reachability, audio/flash/tone/dialog presentation, localized text and authored meaning. All six native event bodies and all type4 selector routes are now traced.
- Evidence: docs/MAPDAT_SECTION1_EVENT_TRACE_NOTES.md; docs/MAP_EVENT_NOTES.md; docs/DAT_FORMAT_NOTES.md; docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md; docs/GAME_UPDATE_DISPATCH_NOTES.md; original archive resources and paired ARMv6/ARMv7 disassembly.

## map.dat section 2 — Story stage1: all structure, callers, startup and six bodies closed (2026-12-19)

- **Source/structure:** original `map.dat` SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections. Section2 `[0x1699,0x2E75)`, size`0x17DC`, SHA-256 `9627b42d2d2068a5d66d20740c9337a9280bfb76c10def6c48729a10398bc377`, dimensions15×15. Control`0x03` at section`0x91F`: terminating mode3/control3, one three-entry group; prefix offsets`0x920/0x921/0x928`, lengths0/6/12; BE16 table`0xC95`, first signed+290, initial cursor`0xDB9`; all256 reads end at event count`0x14A3`; six records; exact nested parse through`0x17DC`, zero trailing.
- **Directory:** event0 type0/6; event1 type1/37; event2 type4/20 raw`03 01 03`; event3 type4/20 raw`04 02 00`; event4 type4/4 raw`04 00 00`; event5 type4/23 raw`05 04 00`. Exact offsets, command hashes and strings are in `docs/MAPDAT_SECTION2_EVENT_TRACE_NOTES.md`.
- **Story progression/startup:** non-final `updateResult()` increments Game+0xA7E0 from0 to1 and calls `GameStart(false)` / `LoadMapData(true)`, selecting section2. `EventDataInit` immediately reserves type0 event0 and defers type1 event1 in Script+0x118; stage-YAS completion calls RunStartScript V7`0x17178` / V6`0x17D20`, queuing event1 behind event0.
- **All four type4 callers:** event2 selector3→SetBattle owner pair `(armyOwner+1,baseOwner+1)` with independent +19/+20 matching/wildcard5 and not-battled guard; event3 selector4→SetGameEnd state2 `(4,4,2,0)`; event4 selector4→state0 `(4,4,0,0)`; event5 selector5→guarded SetBaseUser `(4,5,newOwner,0)`. Paired ARMv6/ARMv7 PCs and guards are in technical §6.
- **All six bodies closed:** event0 type0/6; event1 type1/37; event2 selector3/20; event3 selector4 state2/20; event4 selector4 state0/4; event5 selector5/23. Full strings, hashes, numeric operands and native caller/handler addresses are in `docs/MAPDAT_SECTION2_EVENT_TRACE_NOTES.md` §§7–12.
- **Key body behavior:** event0 sentenceScript double-increment skips its encoded wait15. Event1 has ten EventText records,14 waits/230 update passes, two effect waits and two map-scroll transitions; sets/saves group2 bit4. Event2 checks/sets group2 bit5, sends three SE selector requests mapped to indices19/8/20, displays two white flashes, two EventText tuples and waits174 passes. Event3 checks/sets group2 bit6, requests BGM2, tone in/out, five EventText tuples, waits70 passes, gameEnd result0. Event4 sends one EventText and ends with numeric gameEnd result2. Event5 checks neutralBaseCount≥10, group0 bit0/bit1 markers and state0 base-count thresholds≥23/≤5; its high/low bodies toggle the group0 marker pair and submit different numeric EventText tuples.
- **Evidence boundary:** all six nested streams are decoded and all type4 caller/scheduling routes proven. Open items are live runtime gate/flag/count values, actual branch reachability/playback/effect rendering, localized content, and authored/player-facing meaning. Stage0–3 metric remains65.4% (17/26); no denominator/score change is implied by documentation closure.
- Evidence: `docs/MAPDAT_SECTION2_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, `docs/DAT_FORMAT_NOTES.md`, `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`, original archive and map.dat.

## map.dat section 3 — Story stage2 fully traced (2026-12-19)

- Source/map pack: original `map.dat` SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1/13 sections. Section3 `[0x2E75,0x4438)`, size`0x15C3`, SHA-256 `82a4b59bac23cade9dff269a75a8fed1260c5435b0c3b394d2641c0faac72eaa`, dimensions15×15; mode0/control`0x04`, four prefix entries, table`0x944`, first delta+358/initial cursor`0x0AAC`, all256 reads end at`0x129B`, count6; exact parse to end/zero trailing.
- Directory: event0 type0/6; event1 type1/26; event2 type4/24 raw`03 01 02`; event3 type4/23 raw`04 01 00`; event4 type4/4 raw`04 00 00`; event5 type4/23 raw`05 04 00`.
- Progression/startup: nonfinal updateResult increments Game+0xA7E0 1→2, GameStart(false) loads map.dat zero-based index2; event0/type0 immediately reserves, event1/type1 defers to Script+0x118 and stage2 YAS-completion RunStartScript queues it behind event0.
- Type4 callers: event2 selector3→SetBattle owner pair `{1,2}` with not-battled predicate; event3 selector4→SetGameEnd state1; event4 selector4→state0; event5 selector5→guarded SetBaseUser owner change. Paired V6/V7 sites and arguments in technical §§4–5.
- All six bodies decoded: event0 6 commands; event1 26; event2 24; event3 23; event4 4; event5 23. Event5's two state0 base-count branches use `>=15` and `<=3`, alternate group0 bits0/1; neutralBaseCount>=6 short-circuits. Full bytes/hashes in `docs/MAPDAT_SECTION3_EVENT_TRACE_NOTES.md` §§6–11.
- **Open:** live branch/gate values, owner pair, counts/flags, media/localization and player-facing meanings only.
- Evidence: `docs/MAPDAT_SECTION3_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, original archive/map.dat, paired ARMv6/ARMv7.

## map.dat section 4 — Story stage3 fully traced (2026-12-19)

- **Structure:** original map.dat SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; section4 `[0x4438,0x63CB)`, size`0x1F93`, SHA-256 `a4754531f04b29496a8f88c774e22f36a3e24cb502f88ec0181f08e1a231e9b0`, dimensions21×21; mode0/control`0x08`, eight prefix entries grouped4/4; table`0x0CD6`, first signed delta+246/initial cursor`0x0DCE`; all256 reads end at event-count`0x18F1`, count8, exact parse/zero trailing.
- **Directory:** event0 type0/6; event1 type1/37; event2 type4/25 raw`03 01 03`; event3 type4/41 raw`04 02 00`; event4 type4/31 raw`03 01 02`; event5 type4/4 raw`04 00 00`; event6 type4/65 raw`05 04 00`; event7 type4/41 raw`04 01 00`.
- **Story progression/startup:** paired updateResult stage index2→3 increments Game+0xA7E0, then GameStart(false)→LoadMapData(true) selects map.dat section index3. Event0/type0 immediately ReserveScript(0); event1/type1 defers index1 at Script+0x118; stage-YAS completion calls RunStartScript and reserves event1 behind event0.
- **All six type4 caller routes:** event2 selector3→SetBattle owner pair{1,3}/not-battled; event4 selector3→SetBattle pair{1,2}/not-battled; event3 selector4 SetGameEnd state2; event5 selector4 state0; event7 selector4 state1; event6 selector5 guarded SetBaseUser owner change. Paired ARMv6/ARMv7 PCs and guards are in technical §6.
- **Event0/type0 (6):** group2 bit10 condition; clear bit goes to BGM2, set bit configures skip5; sentenceScript ignores payload and synchronously double-increments cursor, skipping encoded wait15 at Story index3; ScriptFuncEnd.
- **Event1/type1 (37):** group2 bit10 condition/optional skip36; 14 waits=290 Script/EventCtrl passes; selector11/mode2 effectScript runs head-base YAS animations for STATE_DATA[2]/[0] with state18 completion waits; selector34→non-looping SE index22; nine numeric EventText records; inactive bgmFade gate; set/save bit10; ScriptFuncEnd.
- **Event2/type4 selector3 (25):** SetBattle owner pair{1,3}/actual IDs{0,2}, not-battled; group2 bit11/optional skip24; black tone-in/out; SE indices19/20/8; two flash commands store RGBA(127,127,127,128), each duration4 EventCtrl passes; four numeric EventText tuples; nine waits=194 passes; set/save group2 bit11; ScriptFuncEnd.
- **Event4/type4 selector3 (31):** SetBattle owner pair{1,2}/actual IDs{0,1}, not-battled; group2 bit12/optional skip30; black tone-in/out; SE indices19/8/8; two flash commands store RGBA(127,127,127,128), each duration4 EventCtrl passes; seven numeric EventText tuples; twelve waits=224 passes; set/save group2 bit12; ScriptFuncEnd.
- **Event3/type4 selector4/state2 (41):** group0 bit6 test; clear bit→short EventText(1,45,1,12), set group0 bit7 and ScriptFuncEnd; set bit→long branch with group2 bit13/optional skip39, BGM2 request, black tone-in/out, 13 numeric EventText submissions, twelve waits=200 passes, inactive BGM-fade gates, set/save bit13, then gameEnd result0 clears ScriptStack; trailing ScriptFuncEnd unreachable.
- **Event5/type4 selector4/state0 (4):** wait20; EventText(2,31,0,0); inactive bgmFade gate0; gameEnd result2 writes Game+0xA850=2 and clears ScriptStack/returns1.
- **Event7/type4 selector4/state1 (41):** short branch tests group0 bit7; clear→EventText(1,44,5,17), set group0 bit6 and ScriptFuncEnd; set→commands6–40 byte-identical to event3/state2's long branch, including group2 bit13/optional skip39, 13 EventText submissions, twelve waits=200 passes, BGM2/tone sequence, set/save bit13 and gameEnd result0.
- **Event6/type4 selector5/state owner change (65):** all65 native strings are decoded; concatenated length394 and SHA-256 `80964938d8ec6e02bf972d09d223c5f392174f113975bda7d1b267fdd7906a5f` match the event directory. Neutral-base count>=10 ends early. Otherwise six ordered state/count predicates (state2/1/0 high>=23, then state2/1/0 low<=5) select at most one tone/EventText/tone action; each action exchanges a group0 high/low marker pair. Graph has26 strictly forward branch edges, no cycles, and no wait/SE/BGM/flash/effect commands. Preserve cross-state guard: second high branch checks `isEntryState(2)` for state1; final low branch clears group0 bit16 rather than bit17.
- **SetGameEnd argument correction:** EventCheck fourth argument is retained GetSoldier(state); under zero guard the actual selector4/7 tuples are `(4,4,state,0)` / `(4,7,state,0)`, not duplicate state index.
- **Open:** only live runtime owner/state/flag/count values, actual branch reachability, audio/text/rendered output, localization and authored meanings.
- Evidence: `docs/MAPDAT_SECTION4_EVENT_TRACE_NOTES.md` §§1–14, `docs/MAP_EVENT_NOTES.md`, `docs/MAPDAT_SECTION3_EVENT_TRACE_NOTES.md`, original archive/map.dat and paired ARMv6/ARMv7.

## map.dat section 5 — Story section fully traced (2026-12-19)

- **Structure:** original map.dat SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; section5 `[0x63CB,0x8395)`, size`0x1FCA` (8138), section SHA-256 `1894b6a74ca1e656a1dff2c3c8cb4a85a14c53bc87382e95538d60c905c92073`, dimensions21×21; mode1/control`0x05`; five one-entry prefix groups; 256 chained BE16 reads end at`0x19DD`, count8; exact parse to end, zero trailing.
- **Story progression/startup:** prior Story selector0 index3 is non-final; updateResult increments Game+0xA7E0 to4 and GameStart(false)→LoadMapData(true) selects map.dat section5. Event0/type0 immediately reserves index0; event1/type1 defers index1 in Script+0x118 until Story stage-YAS completion calls RunStartScript and queues it behind event0.
- **All six type4 caller routes confirmed:** events2/4 selector3→SetBattle `EventCheck(4,3,armyOwner+1,baseOwner+1)` after actual owner inequality; descriptor +19/+20 independently match either owner+1 and `isBattled` must be false; required unordered pairs event2{1,3}, event4{1,2}. Events3/5/6 selector4→SetGameEnd states2/0/1 with `(4,4,state,0)` and A7EC/completion/GetSoldier gates. Event7 selector5→SetBaseUser `(4,5,newOwner,0)` after coordinate/range/sentinel/owner-change gates. Exact paired PCs in trace §6.
- **All eight command bodies closed:** event0 type0/6; event1 type1/67; events2/3/4/5/6/7 type4/21/26/22/4/3/65. All native stream lengths and hashes match the source directory. No event body remains undecoded.
- **Event0/type0 (6):** group2 bit14 condition/optional skip5; BGM2 request; Story index4 is not final9, so sentenceScript synchronously increments cursor twice, bypassing recorded waitScript15, then ScriptFuncEnd.
- **Event1/type1 (67):** group2 bit14 condition/optional skip66; two STATE_DATA action3 writes; four map-scroll commands; two selector11/mode2 head-base YAS state18 waits (states2 and0); one selector20 generic marker effect at grid(4,3); SE selector14→SoundEffect index10; 17 numeric EventText records; 24 waitScript sites totaling390 update passes; inactive bgmFade gate0; set/save bit14.
- **Event2/type4 selector3 (21), caller pair{1,3}:** bit15 condition/optional skip20; black tone-in/out; SE selector10→8 and selector28→20; two white-input flash commands store RGBA(127,127,127,128), each four EventCtrl passes; three numeric EventText tuples; seven waitScript sites=124 passes; set/save bit15; ScriptFuncEnd.
- **Event4/type4 selector3 (22), caller pair{1,2}:** bit16 condition/optional skip21; black tone-in/out; one SE selector28→20; one stored RGBA(127,127,127,128) flash/four EventCtrl passes; five numeric EventText tuples; eight waitScript sites=124 passes; set/save bit16; ScriptFuncEnd.
- **Event3/type4 selector4/state2 (26):** bit17 condition/optional skip24; BGM2 request; black tone-in/out; eight numeric EventText records; eight waitScript sites=140 passes; set/save bit17; terminal gameEnd result0 clears ScriptStack; trailing ScriptFuncEnd unreachable.
- **Event5/type4 selector4/state0 (4):** wait20; EventText `(2,31,0,0)`; inactive bgmFade gate0; gameEnd result2 writes Game+0xA850=2 and clears ScriptStack.
- **Event6/type4 selector4/state1 (3):** wait30; EventText `(1,44,2,17)`; set group0 bit6; no explicit terminator, ScriptFunc command-limit path invokes ScriptFuncEnd after the three-record vector.
- **Event7/type4 selector5 (65):** native length394 and SHA `4c028236e3e00e0784d2beb2d1a5f00c8fb72c29fa70dbe01ddf55888141fb94` match directory. Acyclic graph with26 forward edges; early exit neutralBaseCount>=10; high gates baseCount(state2/1/0)>=20; low gates baseCount(state2/1/0)<=4. Six mutually exclusive tone-in/EventText/tone-out/paired group0 flag bodies; pairs `(0,3)`, `(1,4)`, `(2,5)` toggle symmetrically. No waitScript, SE/BGM, flash, effect or map-scroll commands.
- **Open:** only live runtime caller/owner/state/count/flag values and actual route occurrence, map scale/head-base positions for startup, media audibility/visual output, localized EventText text and authored story meaning.
- Evidence: `docs/MAPDAT_SECTION5_EVENT_TRACE_NOTES.md` §§1–14, `docs/MAP_EVENT_NOTES.md`, `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`, original archive and paired ARMv6/ARMv7.

## map.dat sections 6–9 — mode3 prefix-loop blocker; no in-image bypass (2026-12-19)

- **Source/header:** original map.dat SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1,13 sections,header0x3C.
- **Sections:** section6 index5 bounds `[0x8395,0xA832)`, size0x249D, SHA `331ce123ab9574278836bfb67d41aa215011242beb27db0d96358c8479a08ae1`, control0x07; section7 `[0xA832,0xCE52)`, size0x2620, control0x07; section8 `[0xCE52,0xF891)`, size0x2A3F, control0x07; section9 `[0xF891,0x12767)`, size0x2ED6, control0x0B. All four use mode3; paired mode3 cursor/counter behavior is in `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.
- **Mode3 behavior:** progress counter starts through0→1→2→3 then each later completed three-entry group goes3→4→2→3. It remains3 while byte cursor advances; bounds7/7/7/11 cannot be reached on a valid completed group. The raw cursor eventually reaches section end and the first strictly out-of-range request; static calculation only, not a deterministic crash/runtime observation.
- **No in-image direct-call bypass confirmed:** full linked ARMv7 and ARMv6 callsite census saved in `docs/MAPDAT_SECTION6_MODE3_STALL_TRACE_NOTES.md` §7. Both slices have exactly one direct `MapData::readPackData` caller (`MapData::LoadMapData`), exactly one direct `Script::LoadMapEvent` caller (inside that loader), and five `ReadBuffPackData` sites all inside `readPackData`. `MapData::LoadMapData` has one `Scene::Game::LoadMapData` caller, itself called through GameStart. `StoryStageData::load` is a separate resource loader, not a map/event parser caller.
- **Consequence/evidence boundary:** there is no supported alternate direct caller or alternate section/control-buffer supplier in the supplied executable that bypasses the common mode3 prefix parser. Therefore no valid in-bounds route to the 256-cell cursor table, event-count byte or event directory is established for sections6–9. No descriptors or nested bodies are claimed. This does not prove a specific runtime exception/crash after an out-of-range `std::string` read, and does not exclude hypothetical code patching/indirect corruption/external replacement binary.
- Evidence: `docs/MAPDAT_SECTION6_MODE3_STALL_TRACE_NOTES.md` §§1–7, `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`, full universal Mach-O ARMv6/ARMv7 disassembly.

## map.dat section 10 — Story final-stage, trigger routing and event0–14 body coverage (2026-12-19)

- **Source/structure:** original archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; map.dat SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`. Section10 zero-based index9 / one-based section10, bounds `[0x12767,0x1622B)`, size`0x3AC4`, SHA `1cc6d90fae60f3dc63c4c93c8baa8bbd36c3f4c0481e808558a41d77bb155e15`; dimensions30×30, mode1/control`0x0D`, 13 prefix groups, 256 chained BE16 reads, event count15 and exact parse to section end.
- **Story caller/startup:** cursor8→9 reaches section10 statically through updateResult → GameStart(false) → LoadMapData(true); StorySlot also saves/restores9; cursor9 is final and routes to Congraturation. Event0/type0 reserves immediately; event1/type1 is deferred to Script`+0x118` and released by Story stage-animation completion / RunStartScript. Stock section9 (zero-based index8) remains blocked by mode3/control`0x0B`, so live reachability to section10 is not demonstrated.
- **Trigger routing:** type4 events2–4 → SetBattle selector3 owner pairs {0,1}/{0,2}/{0,3}; events5–8 → SetGameEnd selector4 states1/2/3/0; event14 → SetBaseUser selector5 after real owner change. Type2 events9–13 → DamageCalculate selector4 on ordinary capture, selecting BASE_DATA64/71/45/36/96 with group0 bits3–7 clear. These are static paired-architecture call/descriptor matches; runtime gates remain open.
- **Events2–4:** independent body parses of 16/12/12 commands; they test/set group2 bits36/37/38 and submit EventText tuples `(0,43,1,4)/(1,44,6,20)/(1,45,7,23)/(1,46,8,21)`, `(0,47,1,4)/(1,48,4,26)`, and `(0,50,1,4)/(1,51,5,31)` respectively.
- **Events5–7:** each has 89 commands. Event5 hash `6999dc4a...`, event6 `be4e71bb...`, event7 `b6203c38...`. Their seven-command group0 preambles differ: event5 checks bits0/1 and can set bit2; event6 sets bit1 then requires bits0/2; event7 sets bit0 then requires bits1/2. Their long suffixes are substantially byte-identical; event7 differs at index57 only by an unread opcode30 trailing byte. The shared suffix tests/sets group2 bit39 and contains an unresolved opcode18 selector13/mode0/wait1 dependency on residual Script+0x75C. Event5 also has final Story sentenceScript and gameEnd selector0.
- **Event8:** four commands, hash `e2f26cff...`; wait20, EventText tuple `(2,78,0,0)`, opcode30 gate0 no-op, then gameEndScript selector1 stores Game+0xA850=1 and clears ScriptStack. Caller: SetGameEnd/state0.
- **Events9–13:** type2/selector4 DamageCalculate ordinary capture records. Their one-cell rectangles target BASE_DATA64/71/45/36/96 respectively; appearance requires group0 bits3/4/5/6/7 clear, and each complete body sets its matching bit. Seven-command bodies for events10–13 write base_type_index6 to bases90/20/49/97 respectively, add directional links 90↔71, 10↔20, 39↔49 and 97↔96, request soldier value10 on target bases90/20/49/97, mapWrite scenario9 pairs (0,9)/(0,2)/(9,4)/(7,9), wait20 and submit EventText(2,91,0,0). Event9 is the distinct 12-command setup: it targets base64, writes type0 to bases71/96, creates links71↔51,71↔82,96↔76, requests five soldiers on71/96, mapWrites (1,7)/(6,9), sets bit3 and emits EventText(2,90,0,0).
- **Event14 body/branch graph confirmed:** type4 selector5, descriptor +19 wildcard4; it matches the SetBaseUser owner-change caller only after a valid non-empty BASE_DATA row and a changed owner. The 89-command stream `[0x384B,0x3AC4)` contains 544 native bytes, SHA `442113fe858def4783c4f85470ea60ae9956f3d6f38e0e4df4f4d52c32dd04ec`, and exactly consumes the remainder of section10. Its nine category0 predicates use GetExpressionVariable type1: neutral-base count >=20 (early exit), getBaseCount(2/1/3) >=35 and getBaseCount(0) >=20, followed by getBaseCount(2/1/3/0) <=4. Native comparison is B op A. Fourteen category1 predicates gate candidate blocks through group0 bits; 15 goto targets route between eight alternative message blocks and the final ScriptFuncEnd. All16 group0 flag writes, 16 tone commands (six-update black fade in/out), eight numeric EventText tuples and terminal command graph are documented. Numeric flags and EventText IDs are not given story labels.
- **Event0 body confirmed:** type0/immediate descriptor +6=0; 12 commands, stream `[0x2B66,0x2BAD)`, 59 native bytes, SHA `5804c374600211d8dcb88b62bee3c4535844a9fe64788ad3ce43ecac3f99dc7f`, exactly ends at event1 descriptor. The first six opcode9 commands set base_type_index=-1 on BASE_DATA[20,49,90,97,96,71], taking the native cleanup path (also resets +0x1C/+0x28/+0x30 and related STATE_DATA references). It tests EventFlag group2/bit35 clear; when already set, it configures skip target11. Otherwise it calls Manager::playBgm(2) and then sentenceScript. sentenceScript checks final Story cursor9 and isOwnOnlyAlive before toEndingProcess; its internal+common cursor increments skip command10 wait15 and reach ScriptFuncEnd. Event0 contains no effectScript and no direct write to Script+0x75C. ScriptInit writes +0x75C=-1; a consumed Script::skip calls ScriptInit again and also resets it to -1. Thus event0 does not supply the mode0/1 state needed to release the event5–7 selector13 effect wait.
- **Event1 structure and static command semantics closed:** deferred type1 descriptor at section offset `0x2BAD` / file `0x15314`; signed-BE16 count145; stream `[0x2BCD,0x2EE5)` / file `[0x15334,0x1564C)`, 792 wire bytes and 647 native bytes; SHA `0212a670be8c099e0a2a4b0ae2fe2985e05686ac71646a4071b1e025a24eb2ac`, exact to event2 descriptor. EventDataInit stores event1 in Script+0x118; RunStartScript releases it after Story stage-animation completion. All145 command handler/operand families and the complete static branch graph are decoded in `docs/MAPDAT_SECTION10_EVENT_TRACE_NOTES.md`; runtime values/resources/skip input and live execution remain Open.
- **SaveData::Skip group2 cross-map persistence confirmed:** `Manager::Manager` calls Skip::load in both slices; key is NSUserDefaults `direct_flag.dat` (not a bundle file). Save serializes 58 int words/232 bytes: header1,0; 40 bool entries; 16 group2 words. EventFlag(group2,operation!=3) copies Script+0x38 to Skip+0x28 and saves. Every Script::LoadMapEvent resets group0 and group1, copies all16 Skip group2 words back to Script+0x38, then calls ScriptStackClear/ScriptInit; those helpers do not clear EventFlag arrays. Thus group2 bits, including35, survive map reloads. Exact paired PCs and data offsets are in the technical trace; actual saved preference value and live event execution remain Open.
- **Event1 complete command census/semantics:** all145 marker bytes are classified with no unknown opcode; every operand/handler family is decoded and raw command indexes preserved. Frequencies: message49, wait54, expression3, flag2, setBaseSoldier2, effect2, shared opcode19=2, fade4, flash3, shared opcode27=1, BGM fade5, BGM play2, SE play4, skipGoto1, ifScript2, gotoScript1, shared opcode41=7, ScriptFuncEnd1. Static semantics are closed; localization, runtime gates, playback and live execution remain Open.
- **Event1 expression commands1–3 decoded:** each is opcode3 outer selector3 with literal RHS1 and BE16 STATE_DATA indices1,2,3. Paired ARMv6/ARMv7 selector3 validates RHS0..3, calls BetrayFunc(stateIndex,1) only when old STATE_DATA+0x00 differs, then always stores team index1 to the selected STATE_DATA+0x00. Full field/branch evidence is in `docs/MAPDAT_SECTION10_EVENT_TRACE_NOTES.md`; runtime starting teams and BetrayFunc rows/army/Sally outcomes remain Open.
- **Event1 command10 effect/state18 path decoded:** raw command selects effect11/mode2/STATE_DATA0/wait1. Both ARM slices resolve STATE_DATA[0].headBaseIndex, load BASE_DATA hit-test origin, play the Script-owned YAS animation, set Script+0x760=0 and +0x75C=0, then enter Script+0x110=18 and pre-increment the command cursor. EffectFunc mode0 runs updateBasePointEffect; Animation::isPlayEnd conditionally resets +0x110=-1. Exact paired PCs are recorded in the technical trace; runtime base/animation inputs and live completion remain Open.
- **Event1 command132 negative effect path confirmed:** opcode18 selector23/mode2/STATE_DATA-byte0/+6-byte4/wait0. In both ARM slices mode2 only handles selector11; selector23 branches to the shared wait-byte check and returns0. It performs no animation and writes none of Script+0x75C, +0x760 or +0x110; the mode0 value from command10 remains intact. Exact native branch/return sites are in the technical trace.
- **Event1 messageScript decoded:** all49 opcode0 records are mapped to the native tuple `(command[+3],command[+1],s8(command[+6]),command[+4])`, with raw bytes and command-index offsets in the technical trace. EventData field0 distribution is29×0,18×1,2×2. The EventText consumer is confirmed, but localized strings, name/speaker overrides and portraits remain Open.
- **Event1 waitScript commands decoded:** all54 opcode28 records have exact command indices, section offsets, arguments and stored counters in the technical trace. Byte arguments:5×25→10, 10×20→20, 15×3→30, 20×6→40. Both ARM slices confirm state28 wait decrements Script+0x114 per ScriptFunc call and clears +0x110 when decremented value<=0. This is separate from command10 state18/YAS completion; no real-time conversion is claimed.
- **Event1 fadeScript commands decoded:** indices90/91/113/115 set state20 with style0. Command90 forward RGB(203,0,0), duration1×2=2 update calls; 91 reverse same RGB, duration15×2=30; 113 forward black duration30;115 reverse black duration30. ScriptFunc can continue dispatching subsequent commands while FadeFunc increments progress. The fade releases state20 only if it remains20 at completion; no wall-clock/frame conversion or live visuals claimed.
- **Event1 flashScript decoded:** commands77/86/89 use input RGB (255,255,255)/(255,255,0)/(203,0,0), stored as (127,127,127)/(127,127,0)/(101,0,0), alpha128, +4=2 giving countdown8. EventCtrl decrements after ScriptFunc and the other effect functions; DrawEventCtrl draws only on odd countdown. State21 only clears at new count1 if still current; command77/86 are followed by wait28 and command89 by fade20, so those later states replace21 while flash countdown continues. Exact paired PCs are in the technical trace; no rendered-output claim.
- **Event1 BGM/SE commands decoded:** opcode30 commands58/101/104/114/138 use an exact gate byte==1; only command104 passes track6 to Manager::playBgm. Opcode31 commands71/119 directly request BGM tracks5/1. Opcode32 commands76/85/88/128 use native selector map27→20,24→17,14→10,25→18 for Manager::playSe. All calls are synchronous, no script wait is set, and no player-facing audio names or live playback are claimed.
- **Event1 setBaseSoldier commands129/142 decoded:** both raw records are `0A 00 00 00 0F 01`; STATE_DATA selector0 resolves the state0 head base and value15, +5=1 calls AddSoldier(baseIndex,currentOwner,15). AddSoldier updates the owner-specific garrison and dispatch slot, caps per-base and GetSoldier(owner) aggregate at999, returns for neutral owner -1; its Sally cap branch is only Game mode2 and is not taken in Story mode0. Command142 is only reachable by user skip target140 and checks group0/bit15 first, preventing repeat +15 on a completed path. Runtime head-base/owner/soldier values remain Open.
- **Event1 command141 wire/native correction:** wire record `25 06 01 00 8F 00 0F 80` contains length byte `06`; native Script string is `25 01 00 8F 00 0F 80`. Therefore opcode37 category1, target143, EventFlag group0/bit15 expected set. Set→143; clear→command142. The category6/default-true correction was a second parsing error and is withdrawn. Command142 is reachable only from actual skip target140 with bit15 clear.
- **Event1 terminal raw command table saved:** commands4/5/130/139–144 now list section/file offsets and both wire record and native marker+payload string. Command4 tests group2/bit35 expected clear and branches to6; command5 configures skip target140; command130 sets group0/bit15; command139 jumps to143; actual skip to140 advances through141, whose group0/bit15 expected-set test either bypasses142 or falls through to its conditional AddSoldier+15; command143 sets group2/bit35; command144 ends the event. Exact bytes in the technical trace.
- **Diagnostic section6 startup semantics decoded:** event0/type0 (7 commands) and event1/type1 (43 commands) are mapped to native handlers/operands in `MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`. Event0 removes base type from BASE_DATA55, tests persistent group2/bit18, optionally sets skip target6, requests BGM2, then sentenceScript double-advances over wait15. Event1 expression commands set team1 on STATE_DATA1/2; category1 checks group2/bit18; if set, skip target42 enables message skip; two selector11/mode2 state18 YAS effects target STATE_DATA0/2; mapScroll selector2/0 targets those head bases; nine numeric EventText tuples; BGM gate0 no-op; final flagScript sets group2/bit18 and persists it. All this is diagnostic/counterfactual, not stock execution.
- **Diagnostic section9 event directory decoded:** map.dat section9 file bounds `[0xF891,0x12767)`, size `0x2ED6`, section SHA `8dee6e11...a93907f`; control0x0B/11 CP932 names, table start `0x1409`, first delta+422, 256 chained deltas, event-count11 at `0x2505`, all11 30-byte descriptors/nested records and native hashes, exact end `0x2ED6`, trailing0. Event types:0,1, eight type4 and one type2; nested counts7,101,33,19,18,81,22,4,7,2,87. Existing event1 nested command90 opcode24 map-scroll is cross-referenced; no diagnostic event is treated as stock runtime execution.
- **Diagnostic section8 event directory decoded:** map.dat section8 file bounds `[0xCE52,0xF891)`, size `0x2A3F`, section SHA `275d7355...2d43af57`; control7/7 raw CP932 entries, table start `0x13DB`, first delta+180, 256 chained deltas, event-count9 at `0x209F`, all9 30-byte descriptors/nested records and native hashes, exact end `0x2A3F`, trailing0. Event types are0,4,4,4,4,4,4,1,4; nested counts8,20,131,32,32,4,3,32,96. Diagnostic intended-format only; stock mode3 progress remains3 against bound7.
- **Diagnostic section7 event directory decoded:** map.dat section7 file bounds `[0xA832,0xCE52)`, size `0x2620`, section SHA `a99c8b44...7c9c89f86`; control7/7 CP932 entries, table start `0xCC1`, 256 chained deltas, event-count7 at `0x1E9F`, all7 30-byte descriptors and nested records/hashes, exact end `0x2620`, trailing0. Event types are0,1, then five type4; nested counts6,64,95,16,4,4,90. Diagnostic event3/index3 has appearance byte1 as a raw gate only, not evidence of reservation or execution. Native mode3 remains non-terminating at bound7.
- **Diagnostic section6 event directory decoded:** map.dat section6 file bounds `[0x8395,0xA832)`, size `0x249D`, section SHA `331ce123...9a08ae1`; control7/7 CP932 entries, table start `0xCC3`, 256 chained deltas, event count10 at `0x1AE5`, all10 30-byte descriptors and signed nested records/hashes, exact end `0x249D`, no trailing bytes. Event types are 0,1, then eight type4; nested counts 7,43,70,16,66,4,3,3,90,68. This is diagnostic intended-format reconstruction only; the stock mode3 counter still stalls at3.
- **Mode3 native caller census confirmed:** in both slices the only direct loader chain is GameStart→Game::LoadMapData→MapData::LoadMapData→Script::LoadMapEvent (V7 BLs `0x37F34`, `0x37BDC`, `0x6D0F0`; V6 `0x39088`, `0x38D04`, `0x6E8B4`). Script::LoadMapEvent occurs only after prefix-loop exit and 256 BE16 reads; no second direct event-loader caller bypasses the common parser. Bounds7/11 keep the mode3 counter at3. The bounded 7/11-entry parse in MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES is diagnostic reconstruction only; it does not prove stock runtime reachability.
- **Event1 static skip/input path and archive-wide bit35 scan confirmed:** addEventText enables EventText+0x1B4 only when Script::isSkipable (+0x11C != -1); touchBegin/down + touchEnd/up in the skip-button rectangle calls EventText::skipEnd, which sets Game+0xBE3; updateDialog consumes it and calls Game::skip→Script::skip. Direct xref census: exactly one caller of Game::skip and one caller of EventText::skipEnd per slice. Therefore Event1 command142 is possible only when bit35 was set at entry (enabling target140/button), and an actual skip is requested before cmd130 sets group0/bit15; after cmd130, command141 expects the bit set and bypasses142. Whole DAT scan parsed 66/78 sections (548 events, 12,955 commands); only group2/bit35 mutator found is Event1 cmd143 in three Story map DAT copies; 12 mode3/control7-or11 sections remain blocked/unparsed.
- **Shared state caveats:** events9–13 set their own descriptor appearance bits group0/3–7 only on full body paths. BaseChain can act on pre-existing reciprocal links/active armies; setBaseSoldier's final owner slot and Sally arithmetic depend on runtime state. No live owner/army/soldier values are asserted. Event14 queue reservation is gated by hasWinner and queue availability.
- **Open:** actual NSUserDefaults contents/initial group2 bit35 and group0 bit15 for a device/session; whether a real EventText skip-button touch occurs and when relative to command130; runtime STATE_DATA[0] head-base/owner/garrison and conditional AddSoldier result; possible bit35 writers inside the12 unparsed mode3 sections or external preference edits; Event0 BGM/ending predicate; Event14 live owner/count/flag/winner/queue values; localized EventText/resources and audio/visual presentation; live execution and stock section9 reachability.

Evidence: `docs/MAPDAT_SECTION10_EVENT_TRACE_NOTES.md`, `docs/MAP_EVENT_NOTES.md`, `docs/MAPDAT_SECTION4_EVENT_TRACE_NOTES.md`, `docs/BATTLE_RESOLUTION_NOTES.md`, original archive and paired ARMv6/ARMv7 disassembly.

## Active native reverse-engineering task

Audit original freemap.dat section coverage against completed native event traces. Select one next structurally terminating section whose descriptor caller and nested command body are not already traced. Preserve exact section/file bounds, hashes, wire/native records and paired ARMv6/ARMv7 caller evidence. Do not infer a displayed Map ID from section-index arithmetic without loader/runtime proof. Section27 all six type4 caller routes and all six event bodies (including event1's91-command selector5 body) are complete in docs/FREEMAP_SECTION27_NATIVE_CALLER_TRACE_NOTES.md. Section9 static allocation is closed; only live heap bytes remain runtime-only. Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.

### Section9 static allocation audit and remaining live-evidence boundary — 2026-12-19

- **Closed statically:** MapData::LoadMapData destination string is at sp+0x1C0 in both slices; ReadBuffPackData temporary is at sp+0x1AC, marked leaked, then cloned and destroyed. The clone drops the temporary's page-rounded capacity 0x2FE3 and becomes the parser's working representation: length/capacity 0x2ED6, _Rep refcount -1, allocation request 0x2EE3.
- **Closed allocator geometry:** exact iPhoneOS4.3 SDK scalable-zone path maps request 0x2EE3 to physical class 0x3000; szone_malloc passes clear=0. First invalid std::string index 0x2EEB reads allocation-base +0x2EF7, 0x14 beyond the C++ request but within the malloc class, leaving 0x109 bytes from that byte to class end.
- **Cursor consequence:** any first byte 0..255 places the next candidate in 0x2EEC..0x2FEB, still inside the class; the second arbitrary byte can move a later read outside. The mode3 counter still remains3 against bound11 regardless. No deterministic byte or fault outcome is inferred.
- **Prepared capture:** tools/lldb_capture_section9_heap.py stops before ARMv7 0x6D384 / ARMv6 0x6EB68, validates the working _Rep, captures all 0x3000 bytes and replays length-byte reads to the first candidate outside the captured class. tests/test_lldb_capture_section9_heap.py covers pointer/layout, full capture, in-class replay, the all-zero tail case, representation mismatch and short reads.
- **CI:** exact pre-update main SHA beae13537a34e81d7dbe92408c7eeb436c614db5, Validate run #3279, completed success.
- **Open runtime-only evidence:** actual heap bytes/history, subsequent address behavior and whether an eventual LDRB faults. Requires the original iOS4.3 app process attached in LLDB and independently verified against the known Mach-O SHA. No live process is attached here; no runtime capture is claimed.
- **Next step:** perform the existing LLDB capture on the original device/process. Static allocation/class analysis is not the next task and must not be repeated. Research Stage0–3 stays65.4% (17/26 weighted points).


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


## Map.dat section10 — group2/bit35 and user-skip caller audit (2026-12-19)

- **Confirmed archive census:** 66 bounded/valid sections across `freemap.dat`, `map.dat`, `tgs2009_map.dat`, and `trial_map.dat`; 548 events and 12,955 commands. The only parsed group2/bit35 writer is section10 event1 command143, operation1/set. The only parsed checks are section10 event0 command6 and event1 command4, both expected-clear predicates. These three records are duplicated byte-for-byte in the three Story-oriented DAT variants.
- **Coverage limit:** map/tgs/trial sections6–9 (12 sections total) have native mode3 controls `0x07` / `0x0B` and are not included in the successful event-directory scan. Do not generalize the census to those sections; their event directories are diagnostic reconstructions only.
- **Confirmed paired native caller chain:** opcode35's `Script::skipGotoScript` only configures `Script+0x11C`. `EventText::touchEnd` calls `skipEnd` only when the enabled skip button remains down and release is in range; `skipEnd` sets `EventText+0x17`, which aliases `Game+0xBE3`. `Game::updateDialog` consumes that latch via `Game::skip`; `Game::skip` is the only direct caller of `Script::skip` in both ARMv6 and ARMv7. `Script::skip` returns immediately when `Script+0x11C == -1`, otherwise moves the target to the execution cursor, clears skip state and calls ScriptInit.
- **Open:** on-device `direct_flag.dat` value, actual player skip timing, live transition into section10, stock section9 reachability, and any additional bit35 records in the twelve excluded native mode3 sections.
- **Evidence:** `docs/SECTION10_BIT35_SKIP_PATH_AUDIT_NOTES.md`; `docs/MAPDAT_SECTION10_EVENT_TRACE_NOTES.md`; original archive and paired ARMv6/ARMv7 binary/callsite tables.
- **Next active task:** diagnostic/counterfactual map.dat section7 event0/type0 (6 commands) and event1/type1 (64 commands). Preserve exact wire/native records and paired handler evidence; do not claim stock execution while mode3/control07 stalls.
- Research Stage0–3 remains **65.4% (17/26 weighted points)**. The documentation checkpoint does not increase the score.


## Map.dat section7 — diagnostic startup event0/event1 decode (2026-12-19)

- **Scope:** diagnostic/counterfactual only. Native control byte at section offset `0xC7F` is `0x07`; the stock mode3 progress counter stalls at3. Do not claim native event reservation or execution.
- **Identity:** section bounds `[0xA832,0xCE52)`, size `0x2620`, SHA `a99c8b44a3ebb4859be2f5acd5c5cd76817273928bc3e73f77c617b6c9c89f86`. Same section bytes occur in `tgs2009_map.dat` and `trial_map.dat`.
- **Directory:** seven 30-byte descriptors, 256 chained signed-BE16 cursor reads, event count7 at `0x1E9F`; event0/type0 has 6 commands and event1/type1 has64. The directory/records consume exactly to section end.
- **Event0:** opcode13 sets `BASE_DATA[32]+0x2C` bit0x02 (ComputerInroad exclusion); command1 checks group2/bit22 clear; command2 configures skip target5 only when bit is set; command3 requests BGM2; command4 sentenceScript double-advances over command5 ScriptFuncEnd.
- **Event1:** action3 writes STATE_DATA first words [0,1,1,0] at indices0..3; command8 tests the same group2/bit22 clear and command9 configures skip target63 only when set. It contains 17 exact EventText tuples, three selector11/mode2 YAS effects (states0,2,0), two map-scroll targets (states2,0), BGM2, 22 opcode28 waits totaling390 update passes, and terminal flag set group2/bit22.
- **Inference only:** group2/bit22 can act as a persistent completion/skip-enable marker on subsequent traversals; its player-facing meaning remains unknown.
- **Full evidence:** `docs/MAPDAT_SECTION7_STARTUP_TRACE_NOTES.md`.


## Map.dat section8 — diagnostic startup event0/event7 decode (2026-12-19)

- **Scope:** diagnostic/counterfactual only. Native control byte at section offset `0x13AB` is `0x07`; the stock mode3 progress counter stalls at3. Do not claim native reservation or execution.
- **Identity:** section bounds `[0xCE52,0xF891)`, size `0x2A3F`, SHA `275d73552caa906fae57a37b4db0531a40c6f1ac87de8f7a40e5107b2d43af57`. Byte-identical section8 appears at other pack offsets in tgs2009_map.dat and trial_map.dat.
- **Directory:** seven CP932 prefix entries; 256 chained signed-BE16 cursor reads; event-count byte at `0x209F` is9. Nine descriptors and all nested records consume exact section end, no trailing bytes. Event0/type0 has8 commands; event7/type1 has32.
- **Event0:** opcode9 with explicit bases74/85 and type -1 clears their `base_type_index` and enters native removed-base cleanup. Group2/bit25 clear condition branches to command4; when set, opcode35 configures skip target7. BGM2 and sentenceScript follow. sentenceScript advances twice and skips wait15 at command6, then ScriptFuncEnd executes at command7.
- **Event7:** checks group2/bit25 clear and otherwise configures skip target31. Two mapScroll commands target STATE_DATA head-bases1 and0; two selector11/mode2 effects run YAS base-point animation for states1 and0 with completion waits; five EventText tuples are recorded in the full note. Terminal opcode4 sets group2/bit25.
- **Waits:** nine opcode28 records; configured values total90, doubled to **180 Script/EventCtrl wait-update passes**. Effect completion and map-scroll distance waits are additional and separate.
- **Inference only:** group2/bit25 may be a persistent completion/skip-enable marker; its player-facing meaning remains unknown.
- **Evidence:** `docs/MAPDAT_SECTION8_STARTUP_TRACE_NOTES.md`.


## Map.dat section9 — diagnostic event0/event1 command trace (2026-12-19)

- **Scope:** diagnostic/counterfactual only. Native mode3 control `0x0B` has bound11 but every three-entry pass leaves progress counter3. The byte cursor continues until its first invalid logical-string access; the native code does not perform a valid in-bounds exit into the reconstructed event directory.
- **Identity:** map.dat section9 `[0xF891,0x12767)`, size `0x2ED6`, SHA `8dee6e11cdfa21e32f93bb91c75916d32fa75bff53390cafdafddf719a93907f`. tgs/trial have matching size and section bytes, except event1 map-scroll command90 coordinate bytes.
- **Directory:** 11 CP932 prefix names; cursor table starts `0x1409`; after256 chained signed-BE16 deltas the diagnostic event-count byte at `0x2505` is11. Eleven descriptors and nested streams parse exact-end. event0/type0 has7 commands; event1/type1 has101. This intended-format parse does not override the stock reachability failure.
- **Event0:** opcode13 sets BASE_DATA[12]+0x2C bit0x02; command1 checks group2/bit29 expected clear, true target6; command2 configures skip target6 only on bit-set path; command3 requests BGM2; sentenceScript at command4 double-advances to ScriptFuncEnd, bypassing wait15 at command5.
- **Event1:** 19 EventText tuples; five YAS selector11/mode2 STATE_DATA targets [3,1,0,3,1]; one selector22/mode0 coordinate effect at(8,6); eight map-scroll commands; 33 opcode28 waits totaling620 Script/EventCtrl passes; one flash; two sequential fades; one SE selector24→SoundEffect index17; BGM track7; terminal opcode4 sets group2/bit29; ScriptFuncEnd follows.
- **Shared flag inference only:** both events test group2/bit29 and event1 sets it at the end. It may be a persistent completion/skip-enable marker, but its game-facing name is unknown.
- **Three-pack difference:** event0 body is byte-identical across map/tgs/trial. event1 differs in command90's +2/+3 bytes: map.dat (8,6) maps to BASE_DATA[68]/world(1520,1024); tgs/trial (25,19) has no 10×10 matrix match and opcode24 falls back to (0,0). Runtime pack choice is not established by this comparison.
- **Reachability:** first invalid length-byte index is0x2EEB, 21 bytes beyond logical string length0x2ED6, iteration193/entry3. The SDK mutable operator[] has no logical-length check; the following physical LDRB result/fault is unknown. No valid EventDataInit/ReserveScript/RunStartScript/EventCtrl path is established.
- **Evidence:** `docs/MAPDAT_SECTION9_STARTUP_TRACE_NOTES.md`; `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`; `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.


## freemap.dat section29 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat`, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Section:** one-based section29 / zero-based index28; file bounds `[0x39843,0x3BFAE)`, size `0x276B`, section SHA-256 `a4b2f57db41646b184124e48ba35aef454f668de7c8b8bc1371996436bac93b6`.
- **Native format:** dataEnd/control offset `0x13AB`, raw control `0x0C` (mode0, 12-entry prefix); grid area product900 = 30×30; 12 CP932 prefix strings; cursor table at `0x1424`, first signed-BE16 delta+26, then256 chained reads; event-count byte at `0x22B8` is7.
- **Event records:** descriptor offsets `0x22B9,0x230D,0x2355,0x239D,0x23E5,0x2413,0x272C`; event types `[4,4,4,4,1,4,4]`; nested counts `[7,5,5,5,3,99,5]`, total129. All descriptors/nested records consume exactly through `0x276B`, trailing0.
- **Boundary:** directory structure is Confirmed. Caller/selector mapping, immediate/deferred/trigger scheduling, command semantics, execution order, runtime state and presentation remain Open.
- **Next:** map each event descriptor to its real native caller/selector and trace all seven command bodies. Research Stage0–3 stays65.4% (17/26); the structural checkpoint does not change the score.


## freemap.dat section29 — native caller routing and short-event bodies (2026-12-19)

- **Shared dispatch:** Scene::Game::EventCheck forwards all four integer arguments to Script::EventCheck in both ARM slices; Script::EventCheck matches descriptor event type byte+1 and selector byte+18, calls CheckExtraEvent for type4 and applies hasWinner before ReserveScript.
- **Selector4 caller:** SetGameEnd checks each state i=0..3 only when Game+A7EC bit i is set, Game+A810[i] is not already processed, and GetSoldier(i)==0. It then sets A810[i] and calls EventCheck(4,4,i,0) followed by EventCheck(4,7,i,0). V7 selector4 call PCs 15D1C/15DA0/15E28/15EB0; V6 16830/168B4/1693C/169C4.
- **Selector5 caller:** SetBaseUser calls EventCheck(4,5,newOwner,0) on the real owner-change path (V7 2CF38; V6 2DEB0). CheckExtraEvent selector5 accepts descriptor+19==4 as wildcard, else compares with newOwner. Section29 event5 is this wildcard 99-command body.
- **Selector7 caller/predicate:** SetGameEnd's second call per eligible state (V7 15D34/15DB8/15E40/15EC8; V6 16848/168CC/16954/169DC). CheckExtraEvent selector7 ignores external state args and takes signed descriptor+19 as its anchor. For event6 anchor0, state0 must be entered and not ruined; every other entered state must be in state0's union or be marked ruined.
- **EventDataInit:** event4 is type1 with byte+6=0, so it passes IsEventAppear and stores its index in the single deferred Script+0x118 slot; it is not immediately reserved as a type0 script.
- **Short bodies:** event0 is tone-in/generalMessage(state0)/tone-out/set group0 bit7/wait10/message tuple(2,1,0,0)/gameEnd result1. Events1,2,3 use the same tone/general sequence for STATE_DATA[2],[1],[3], set group0 bits9,10,8 respectively, then ScriptFuncEnd. Event4 deferred body is wait10/message tuple(2,225,0,0)/wait10. Event6 is wait10/message tuple(2,0,0,0)/wait10/generalMessage(state0, base byte11)/gameEnd result0.
- **Dynamic fields:** opcode1 obtains generalId from selected STATE_DATA +0x14; EventData fields are (cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId]). Runtime generalIds remain Open. Opcode22 tone durations are eight ToneFunc passes and use wait state22; opcode28 wait10 is twenty Script/EventCtrl passes. No time conversion to seconds is made.
- **Evidence:** full 30 command records, offsets, handlers and branch evidence in `docs/FREEMAP_SECTION29_NATIVE_CALLER_TRACE_NOTES.md`; descriptor and full stream boundary in `docs/FREEMAP_SECTION29_STRUCTURAL_NOTES.md`.
- **Next:** decode all99 commands of event5 under the confirmed SetBaseUser/selector5 wildcard. Research Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section29 event5 — 99-command wire census and opening branch (2026-12-19)

- **Exact source:** original freemap.dat SHA `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; section29 SHA `a4b2f57db41646b184124e48ba35aef454f668de7c8b8bc1371996436bac93b6`; descriptor at section offset `0x2413`, type4, selector5, descriptor+19 wildcard4, count99.
- **Preserved records:** all99 commands now have section/file offsets and exact wire/native bytes in `docs/FREEMAP_SECTION29_NATIVE_CALLER_TRACE_NOTES.md` §6.
- **Opcode census:** opcode1=8, opcode4=16, opcode22=16, opcode37=33, opcode38=15, opcode41=10, opcode42=1; total99.
- **Opening predicate:** cmd1 category0 resolves first operand as GetExpressionVariable(type1,arg0)=GetNeutralBaseCount, second operand literal15, operator4 (= B<=A). Thus true when neutral base count>=15, branches to cmd98 ScriptFuncEnd; below15 continues.
- **First state0 block gates:** cmd3 category5 branches to cmd14 when entry-state0 predicate equals0; cmd4/5 category1 check group0 bits7/14 expected set and branch to14 if set; cmd6 category0 evaluates GetBaseCount(state0)>=25 and branches to8; cmd7 otherwise goto14.
- **Open within event5:** repeated blocks after command14, their exact selected STATE_DATA indices, group0 flag relationships, thresholds and general-message inputs. No player-facing semantics assigned yet.
- Research Stage0–3 remains65.4% (17/26); the raw command census and partial command analysis do not increase the weighted score.


## Section29 event5 — source-record correction and full-table validation (2026-12-19)

- **Correction:** eight opcode37 category0 rows at section offsets `0x245E`, `0x24BB`, `0x2518`, `0x2575`, `0x25D2`, `0x262F`, `0x268C`, and `0x26E9` were first transcribed with length byte `0x13` and one missing payload byte. The original records each have wire length `0x0D` and 13 payload bytes. Command42's operator byte was also corrected from `0x05` to `0x04`.
- **Validation:** all99 command rows pass wire-length, native-string and file-offset checks against the source parse. Concatenated native-command SHA-256 is `c157c0a1429872e8853dfcbd31594e1651db2c0cc17f011a500ff0b4d1cfd687`.
- **Next:** finish commands14–97 semantics. Research score remains65.4% (17/26); no percentage change from the correction.


## freemap.dat section29 event5 — complete native semantic trace (2026-12-19)

- **Caller:** SetBaseUser triggers EventCheck(4,5,newOwner,0) only for an existing base (`base_type_index != -1`) whose current owner differs from proposed newOwner. V7 EventCheck call0x2CF38 precedes the later BASE_DATA+4 owner store0x2D120; V6 call0x2DEB0 precedes store0x2E098. EventCheck reserves the Script; it does not execute the body inline.
- **Global gate:** GetNeutralBaseCount()>=15 branches to command98 ScriptFuncEnd; below15 enters the block scan.
- **High pass:** ordered state/count checks 0,3,2,1 for GetBaseCount>=25. Candidate flag gates are respectively group0 (7,14), (8,15), (9,16), (10,17); each requires both bits clear and the corresponding entry-state condition. Success runs a tone/general-message/tone sequence, sets bit14/15/16/17 and clears bit21/22/23/24 respectively, then jumps to shared command97/end.
- **Low pass:** ordered state/count checks 0,3,2,1 for GetBaseCount<=4. Gates respectively group0 (7,21), (8,22), (9,23), (10,24), each requiring both bits clear and the associated entry state. Success runs tone/general-message/tone and updates corresponding group0 flags. The final low state1 block clears bit16, not bit17.
- **Nonregularity:** High D checks isEntryState(2) but count and general message select state1. Low D clears bit16, not17. Both are exact source/native behavior and remain unnormalized.
- **At most one block:** every successful block jumps to common command97/98; no successful block falls through into a later candidate. Counts5..24 match neither high nor low threshold for a given state.
- **Presentation data:** eight dynamic generalMessage commands (base byte61 for high,75 for low) and eight tone in/out pairs (duration6 ToneFunc passes, black RGB, max alpha128, wait state22). Runtime generalIds/localized text and actual branch selection remain Open. Tone is a full 320×480 overlay; no time conversion is made.
- **Flags:** all group0, no group2 SaveData::Skip persistence tail. Numeric bits and authored meaning remain Open.
- **Evidence:** full command table, source corrections, native handlers, exact branches and open boundary in `docs/FREEMAP_SECTION29_NATIVE_CALLER_TRACE_NOTES.md`.
- Research Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section28 — structural checkpoint (2026-12-19)

- **Source:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Section:** one-based section28 / zero-based index27; file bounds `[0x379F3,0x39843)`, size `0x1E50`; section SHA-256 `741e77d6e4c9b9996588c7dbc6509a28d9bf4a3ba391dbc312c7dfa723b10341`.
- **Native format:** dimension factors24×18; dataEnd/control offset `0x0C5B`; control `0x0C` (mode0, 12-entry prefix); cursor table `0x0CD4`; 256 chained signed-BE16 reads; event-count offset `0x1886`, count8.
- **Descriptors:** event types `[4,4,4,4,4,4,1,4]`; type4 selectors at descriptor+18 are `[4,4,4,4,5,1,—,7]`; descriptor+19 values `[0,2,1,3,4,39,—,0]`; nested counts `[7,5,5,5,99,33,3,5]`, total162. All nested records consume exactly through section offset0x1E50; trailing0.
- **Boundary:** directory structure is Confirmed. Caller routes, event scheduling/order, command semantics, runtime gates and presentation remain Open.
- **Next:** trace type4 selector4/5/1/7 callers and decode short bodies before the two long event bodies. Stage0–3 remains65.4% (17/26); structural docs do not change score.


## freemap.dat section28 — native caller and short-event trace (2026-12-19)

- **Selector4:** SetGameEnd per-state EventCheck(4,4,i,0); section28 events0–3 match states0,2,1,3. Per-state gate includes Game+A7EC entry bit, unprocessed Game+A810 byte and GetSoldier(i)==0.
- **Selector5:** section28 event4 is SetBaseUser(4,5,newOwner,0), wildcard descriptor+19=4; caller only on a valid base owner change before the BASE_DATA+4 new-owner store.
- **Selector1:** section28 event5 descriptor+19..+20 is BE16 0x270F. Scene::Game::turnEnd calls EventCheck(4,1,0,0) before incrementing Game+A7F8 (V7 setup0x1D540–0x1D550; V6 0x1E1DC–0x1E1F0). CheckExtraEvent selector1 accepts sentinel0x270F unconditionally; the common hasWinner gate/reservation still applies.
- **Selector7:** section28 event7 anchor0 uses isEntryState(0), not isRuinState(0), and every other entered state must be allied with0 or ruined.
- **Type1:** event6 stores deferred index in Script+0x118, with body wait10 / EventData tuple(2,224,0,0) / wait10.
- **Short bodies:** event0–3 are tone/generalMessage/tone/group0 flag sequences for states0,2,1,3 and flags7,9,10,8. Event0 ends by writing Game+A850 result selector1; events1–3 ScriptFuncEnd. Event7 waits, emits tuple(2,0,0,0), waits, displays a state0 general message and writes result selector0 to Game+A850.
- **Comparison:** section28 event4 99-command native stream SHA `5bb6bef1a42dd2a17c7d2c230e7abe916f9ba8600131a9407ba134c3b4d432a8` differs from section29 event5 only at five thresholds: neutral14 vs15 (cmd1), high21 vs25 (cmd6,18,30,42). Preserve section-specific constants.
- **Evidence:** full short records, caller PCs and boundary notes in `docs/FREEMAP_SECTION28_NATIVE_CALLER_TRACE_NOTES.md`; structure in `docs/FREEMAP_SECTION28_STRUCTURAL_NOTES.md`.
- Research Stage0–3 remains65.4% (17/26); documentation does not increase score.


## freemap.dat section28 event5 — turnEnd/random-Lava/base-soldier script (2026-12-19)

- **Caller:** type4 selector1 descriptor sentinel `0x270F` matches `Scene::Game::turnEnd` EventCheck(4,1,0,0), before Game+A7F8 increment. The script is reserved subject to hasWinner, not executed inline.
- **Counter:** cmd0 increments Script integer array +0x78[4] by1 (opcode3 action6 add literal1). Cmd1 compares that slot with literal3 using category0 equality; only exact equality branches to cmd3. Otherwise cmd2 ScriptFuncEnd exits with the increment retained. Cmd9/17/24/31 reset that slot to0 before cmd10/18/25/32 end.
- **Random branches:** cmd3 opcode39 bound4 selects BE16 targets [4,11,19,26] with Common::Random; paired handler V7 0x6E0F0 / V6 0x6F8EC.
- **Effects:** branch commands5/12/20/27 are opcode18 selector16/mode0 and call Script::playLava at coords (1,1),(3,3),(5,4),(7,5). Their byte+10 wait flag is0, so no Script state18 wait. effectScript V7 0x72E64/V6 0x746A0; playLava call V7 0x72FE8/V6 0x74824.
- **Base records:** opcode10 commands are explicit BASE_DATA indexes [0,1,10], [22,23,32,33], [35,45,44], [46,47,57]. All request BE16 soldier value1 and byte+5=0 direct setter path. Handler V7 0x6F3B4/V6 0x70BC8; preserve Game+A7E4==2 early return and Sally provisional branch. Owner-specific/neutral storage follows the native base owner index; don't model as unconditional add-one.
- **Flow:** one four-way branch is selected only at the exact counter value3; each successful branch performs one playLava and the listed explicit base writes, then resets the cycle counter and ends. No EventText/flags/audio commands occur in this body.
- **Open:** initial Script+0x78[4], other writers, runtime RNG branch and BASE_DATA owner/type/Sally values; no playthrough cadence or author meaning assigned.
- **Evidence:** full33 wire/native command table and stream SHA `8967ec7300a38d3fd3561fb00d58b63680bedff418002eceedaebd4d0684774a` in `docs/FREEMAP_SECTION28_NATIVE_CALLER_TRACE_NOTES.md` §6.
- Research Stage0–3 remains65.4% (17/26); documentation does not increase score.


## Section29 event5 — command97/98 source-record correction (2026-12-19)

- **Correction:** command97 is `29 00` (opcode41 shared command advance), not the earlier table's `26 02 00 61` (opcode0 messageScript). Command98 is `2A 00` at section offset `0x272A` / file `0x3BF6D`, not offset `0x272C` / file `0x3BF6F`.
- **Source cursor:** replaying all99 nested wire records from `0x2433` ends at `0x272C`, precisely the next descriptor boundary. The last two records now align as cmd97 at `0x2728`, cmd98 at `0x272A`.
- **Impact:** the byte table is corrected to agree with the already-documented branch graph (shared advance then ScriptFuncEnd). Concatenated native stream SHA and earlier command bytes are unchanged.
- **Next:** finish the active section28 event4/type4/selector5 source-byte and branch trace.


## freemap.dat section28 event4 — complete 99-command selector5 trace (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section28 bounds `[0x379F3,0x39843)`, section SHA-256 `741e77d6e4c9b9996588c7dbc6509a28d9bf4a3ba391dbc312c7dfa723b10341`.
- **Descriptor:** event index4 at section offset `0x19B3` / file offset `0x393A6`; type4, selector5, descriptor+19 wildcard4; 99 nested commands.
- **Command stream:** section `[0x19D3,0x1CCC)`, file `[0x393C6,0x396BF)`, 761 wire bytes, 662 native bytes; concatenated native-string SHA-256 `5bb6bef1a42dd2a17c7d2c230e7abe916f9ba8600131a9407ba134c3b4d432a8`. Every wire-length field and marker+payload reconstruction validated against original ZIP source.
- **Caller:** SetBaseUser(4,5,newOwner,0), only for a valid BASE_DATA record with old owner != newOwner; EventCheck precedes BASE_DATA+0x04 owner store. Paired PCs V7 entry/call/store `0x2CE2C/0x2CF38/0x2D120`; V6 `0x2DDA4/0x2DEB0/0x2E098`.
- **Exact differences from section29:** only command1 (neutral threshold14 vs15) and commands6,18,30,42 (high base threshold21 vs25). The other94 native command strings are byte-identical by index; the complete section28 table is in `docs/FREEMAP_SECTION28_NATIVE_CALLER_TRACE_NOTES.md` §7.
- **Branch graph:** if neutral count>=14, command98 ends. Otherwise high-count candidates tested in state order0,3,2,1 at>=21, then low candidates in the same order at<=4. A candidate requires the entry state to be set and both listed group0 gate bits clear. A successful candidate branches through shared command97 to command98, so no later candidate is executed.
- **Candidate flags:** High A/B/C/D check group0 pairs(7,14)/(8,15)/(9,16)/(10,17), set14/15/16/17 and clear21/22/23/24. Low A/B/C/D check(7,21)/(8,22)/(9,23)/(10,24), clear14/15/16/**16** and set21/22/23/24. High D checks entry-state2 but uses base-count/message state1; Low D clears bit16. Preserve both source asymmetries.
- **Presentation:** 16 tone commands form eight black alpha128 fade-in/out pairs, duration6 ToneFunc passes and wait flag1. Eight dynamic generalMessage commands select states0,3,2,1 in each phase, high base byte61 and low base byte75; actual generalIds/localized strings remain open. Flags are group0 only; group2-specific SaveData::Skip persistence does not apply.
- Research Stage0–3 remains65.4% (17/26 weighted points); documentation does not increase score.


## freemap.dat section27 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section27 / zero-based index26; file bounds `[0x35A22,0x379F3)`, size `0x1FD1`; section SHA-256 `e2fb9e3dff76b82cd79c5250522231ee5ace00a0a47a5351ac09169e5c8cbdea`.
- **Directory:** 21×21; mode0/control0x0C; 12 CP932 prefix entries at `0x0C80..0x0CE9`; cursor table begins `0x0CF8`, first signed-BE16 delta+26; all256 chained reads end at event-count `0x1B8C` (file `0x375AE`), count6.
- **Events:** all six descriptors are type4 and appearance byte+6=0. Event0 selector4/+19=0/7 commands; event1 selector5/+19=4/91; event2 selector4/+19=2/5; event3 selector4/+19=3/5; event4 selector4/+19=1/5; event5 selector7/+19=0/5. Total118 nested commands /900 wire bytes /782 native bytes. Every event body consumes exactly to its descriptor boundary; the section ends at `0x1FD1` with zero trailing bytes.
- **Event1 stream:** section `[0x1C01,0x1EBA)`, file `[0x37623,0x378DC)`, wire697/native606; native SHA `0e1876636e54cd25b1b83dc7e9223345b0b83e0af96fa80212ad71704e7d0112`.
- **Evidence boundary:** directory structure is Confirmed. Selector4/5/7 callers, EventCheck argument tuples, queue reservation behavior, nested command meanings and runtime values remain Open. No player-facing Map ID is assigned by section-index arithmetic.
- **Next:** trace six descriptors against native callers and decode event1's91-command selector5/SetBaseUser body. Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## SetGameEnd EventCheck fourth-argument correction — 2026-12-19

Paired ARMv6/ARMv7 `Scene::Game::SetGameEnd()` call setup proves the exact selector4/selector7 tuples are `EventCheck(4,4,state,0)` / `EventCheck(4,7,state,0)`: argument3 is the state index compared with descriptor byte+19 for selector4; argument4 is the `GetSoldier(state)` return, which must be zero to pass the caller gate. The earlier duplicate-state argument text in this status file and the two Free Map long-event notes has been corrected. `CheckExtraEvent` selector7 takes its anchor from descriptor+19 and ignores the external state args.

## freemap.dat section27 — native caller and event1 trace (2026-12-19)

- **Caller routes:** selector4 events0/2/3/4 match SetGameEnd states0/2/3/1. SetGameEnd enters only when Game+A7EC entry bit is set, Game+A810 ruin byte is zero, and GetSoldier(i)==0; it sets A810[i]=1, then calls EventCheck(4,4,i,0) and EventCheck(4,7,i,0).
- **Selector5 event1:** SetBaseUser calls EventCheck(4,5,newOwner,0) only for a valid base whose owner really changes; EventCheck precedes BASE_DATA+4 new-owner store. Descriptor+19=4 is selector5 wildcard.
- **Selector7 event5:** descriptor+19=0 is the anchor state. It must be entered and non-ruined; all other entered states must be union members of anchor0 or be ruined. Because SetGameEnd sets the current A810 ruin byte before selector7 EventCheck, state0's own call cannot satisfy anchor0 non-ruined.
- **Event1 stream:** section `[0x35A22,0x379F3)`, event1 descriptor `0x1BE1`, body `[0x1C01,0x1EBA)`, file `[0x37623,0x378DC)`,91 commands, wire697/native606, SHA `0e1876636e54cd25b1b83dc7e9223345b0b83e0af96fa80212ad71704e7d0112`.
- **Command census:** opcode1=8, opcode4=16, opcode22=16, opcode37=25, opcode38=15, opcode41=10, opcode42=1 (91 total). All wire lengths and offset chaining validated against original DAT bytes.
- **Branch behavior:** neutral count>=12 terminates at cmd90. Otherwise high candidates state0,3,2,1 require two group0 bits clear and base count>=23; low candidates same order require two group0 bits clear and base count<=4. First successful candidate executes tone-in/generalMessage/tone-out, applies its two group0 writes and transfers to common cmd89/90. There are no category5/isEntryState gates in this event body.
- **Anomaly:** Low D clears bit16 rather than17 while setting bit24; source byte retained.
- **Next:** decode short event bodies0,2,3,4,5. Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section27 — short event bodies complete (2026-12-19)

- **Bodies:** all five short events0,2,3,4,5 are decoded with exact wire/native command bytes and section/file offsets in `docs/FREEMAP_SECTION27_NATIVE_CALLER_TRACE_NOTES.md` §3. They contain27 commands,203 wire bytes and176 native bytes; each event's chained wire lengths reach its next descriptor/body boundary exactly.
- **Event0 selector4/state0:** tone-in/generalMessage(state0,base26)/tone-out; set group0 bit7; wait10 (20 Script/EventCtrl passes); EventText tuple(2,1,0,0); opcode40 writes Game+A850 result1 and ScriptStackClear.
- **Events2/3/4 selector4 states2/3/1:** tone-in/generalMessage/tone-out, set group0 bits9/8/10, then opcode42 ScriptFuncEnd.
- **Event5 selector7 anchor0:** wait10, EventText tuple(2,0,0,0), wait10, dynamic generalMessage(state0,base11), then opcode28 wait0. It has no explicit opcode42 or opcode40; the next Script::wait call decrements its zero countdown to -1, then ordinary end-of-list handling closes it.
- **Evidence boundary:** caller routes are static and paired ARMv6/ARMv7; no runtime event reachability, branch values, general IDs, localized text, player-facing flag/result names or rendered/audio outcome are claimed.
- **Next:** audit original freemap.dat for the next untraced structurally terminating section. Research Stage0–3 remains65.4% (17/26); no percentage change from documentation.
