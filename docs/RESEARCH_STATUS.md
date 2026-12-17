# Research status

## Current cross-stage status — 2026-12-17

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 game. The project owner explicitly superseded the previous implementation-first queue on 2026-12-17. See `docs/WORKING_RULES.md` and `docs/HANDOFF.md`.
- **Current main documentation checkpoint:** `1fd55c38b50bd1f2eed40a2427a95778a04ccf31` before the priority update. The new priority checkpoint will be recorded in the next commit.
- **Latest fully green code SHA:** `e57360d59519b776e5118fc77bda961e32c34e36`; exact-SHA Actions #49818233333 passed Apple Foundation, native progression, Python, and SDL3.
- **Latest docs-only SHA:** `1fd55c38b50bd1f2eed40a2427a95778a04ccf31`; Actions #49818700277 passed Python/native/SDL3, while Apple was cancelled. This run did not test a different code tree.
- **Research Stage 0–3:** 65.4% (17.0/26 weighted points), using the existing formal crosswalk in `docs/ROADMAP.md`. This is reverse-engineering coverage, not port readiness.
- **Stage 4 portable simulation core:** 50.0% (6.0/12 provisional implementation points).
- **Stage 5 resource/presentation runtime:** 8.3% (0.5/6).
- **Stage 6 desktop ports:** 6.25% (0.5/8; SDL3 shell only).
- **Stage 7 Android:** 0%; **Stage 8 optional systems/parity:** 0%.
- **Production GamePlay host / real GameStart + map-loader integration:** 0%; **playable-port readiness:** 0%.
- Do not average these separate measures or imply that passing CI proves a live game loop.

## Active native reverse-engineering task

Reconstruct the original Game-scene creation/startup call chain and the complete direct-caller/argument/order census for `GameSceneInit()`, `createTexture()`, `GameStart(bool)`, and `LoadMapData(bool)` in both ARMv6 and ARMv7. This targets the missing native lifecycle contract between Manager scene creation and actual Game initialization. Reuse existing Manager vtable, Game +0xA82C initialization, Game update-dispatch, and suspend/resume notes; investigate only unclosed callsites and ordering. The active task and exact deliverable are in `docs/HANDOFF.md`.

## Current Stage 4 implementation checkpoint — 2026-12-16

- **Latest fully CI-verified section-9 capture-helper checkpoint:** `8433c5d012aa9a351e6d6d3d60ae35e2d48a884a`. Exact-SHA GitHub Actions [#2814](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49588294752) completed **success** for `sdl3-platform-build`, `native-progression-tests`, and `python-tests`.
- **Section-9 runtime heap capture preparation:** tools/lldb_capture_section9_heap.py stops before the first invalid length-byte load (ARMv7 0x6D384, ARMv6 0x6EB68), reads the parser-local string at SP+0x1C0, validates _Rep length/capacity 0x2ED6, snapshots the 0x3000-byte allocator class and replays all length-byte cursor reads within that captured class, stopping before the first candidate outside it. Tests include a zero-filled 0x109-byte tail boundary; a live iOS 4.3 LLDB attachment remains required.
- **CI #2816 replay-test correction:** the first full-cursor replay run showed the nonzero-byte fixture may overshoot the allocator-class end (observed class-relative candidate offset 0x3049); the test incorrectly required exactly 0x3000. The correction tests any offset beyond the last byte, while the separate all-zero-tail test checks exact one-past offset 0x3000.
- **Apple NSUserDefaults backend and lifetime-safe application ownership are implemented:** the Objective-C++ Foundation provider was compiled and tested on macOS at #49802599549. The new `shared_ptr<GameSuspendPreferenceDataStore>` GameApplication overloads keep the provider alive across pending-plan retries and release it only after successful key clearing; tests now report 33 GameApplication groups. For latest code commit `bfe666549c1a6477b976caefcb61f770b8ffcc5f`, native progression, Python and SDL3 jobs have passed in Actions #49803213737, but its Apple job is still queued; do not mark the new overloads fully four-job verified yet. Details: `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, sections 11.26–11.34.
- **Previous Stage 4 ~44% number withdrawn:** it was a rough unweighted estimate, not a measured completion metric. Keep portable implementation scope, production integration, and playable readiness separate. Stage 0–3 research remains 65.4% (17.0/26 weighted points) as calculated in `docs/ROADMAP.md`; this does not measure port readiness.
- **Story mapScrollScript/view transform:** all selectors and BASE_DATA targets for sections 6–9 are resolved. Story selects Scene::Matrix[0]=(5,5); GameSceneInit sets Game+42564 to binary32 0.5f on both slices. Scene::Matrix is a pair of 32-bit integer indices; all 40 pairs match across both slices. All six stage getters use the selected x/y index to access two 11-element integer arrays and four 11-element float arrays. mapScrollScript adds its pre-transform anchor, writes the returned target to Script+0x744/+0x748 and schedules 24 frames. V6 anchor `(304s,224s)`; V7 `(64+304s,64+224s)`. all six numeric tables are now recovered and byte-identical across slices; the VFP formula is now reconstructed and is algebraically identical across slices; the V7 +64 pre-call anchor therefore creates a proven final target delta at initial scale 0.5. Event-time scale remains dynamic. Evidence: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md` and `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`. Evidence: `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.
- **Section-9 native reachability correction:** intended/diagnostic parsing identifies event index 1 / nested command 90 / opcode 24, but stock map.dat section 9 is mode-3/control-0x0B: the native progress counter stalls at 3 while the byte cursor reaches 0x2EEB beyond the 0x2ED6 section string. No valid in-bounds parse reaches the event directory or proves EventDataInit/EventCtrl/mapScrollScript execution. The EventDataInit → RunStartScript → process-1 route is documented only as conditional on a compatible loader supplying the reconstructed directory. Exact evidence and field/touch gates: `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`, section 6 and `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.

- **BX target follow-up closed for all four Boost `_mfi` groups:** Game cmf1 resolves to `Scene::Game::GetColIdx`; Config mf1 has the three exact bound targets `changeBgmSwitch` / `changeSeSwitch` / `changeRotateSwitch`; mutable Animation mf0 resolves to `yas::Animation::update()`; const Animation cmf0 resolves to `yas::Animation::draw() const`. Their member-pointer adjustment words are zero; source tables, symbol-pointer slots and paired callsites are in `docs/FUNCTION_MFI_BX_TARGET_NOTES.md`. This is distinct from the already-resolved `cmf0<bool>` isPlayEnd predicate.
- **GameEngineRuntime-owned Script timer descriptor commit is now regression-covered:** a type-5 repeating count-down timer at threshold zero with interval +2 commits target -2 and fired byte +0x24 into the raw descriptor table; the test proves only descriptor bytes +0x22/+0x23/+0x24 change, opaque descriptor bytes remain lossless, and the mutated table plus active queue survive Game globals copy/restore. The native suite reports 93 GameEngineRuntime groups.
- **Game +0xA808 battle-result counters implemented in the atomic round applier:** normal and Sally paths now reproduce the native opposing-loss credit/active-loss formulas, use post-round BASE_DATA values, subtract the surviving Sally army row, and commit with soldier/dispatch losses. GameEngineRuntime binds Game +0xA7E8 and its BombItem/Sally owners; GameStart(false) zeroes the pair while GameStart(true) preserves suspend-restored counters. The existing outer Game suspend prefix already maps A808 words 16/17 into BombItemRuntimeState. 47 BattleRuntime and 82 GameEngineRuntime groups passed at #2722. The Game-local MT stream is now engine-owned for portable process continuation: native seed/raw-state import, the nonpositive/positive Common::Random bound contract, the engine-owned battle-round facade and process snapshot restore are covered. Exact replay of an original battle remains blocked by the missing live LLDB seed/state capture and pre-boundary process/update/input history.
- **Stage 1 machine-readable function inventory complete:** see `docs/FUNCTION_CATALOG_NOTES.md` and `docs/FUNCTION_CATALOG_MANIFEST.json`.
- **Stage 1 direct-call graph, BX and BLX census:** ARMv6/ARMv7 each have 24,869 resolved direct-call sites, 8,857 unique internal edges and 4,438 external-stub edges; all 24,935 BL/BLX instruction PCs match LLVM 17.0.0. The single raw branch-shaped word per slice is confirmed VFP literal-pool data, leaving zero genuine unresolved direct-BL candidates. The full BX census is 814/802 total BX instructions, 781/769 BX LR returns and 33 non-LR transfers per slice; the latter comprise 23 object-vtable, five Boost.Function manager, four Boost `_mfi`, and one startup `_exit` path. All 23 object-vtable BX sites are receiver- and target-resolved (`Scene::Free::restoreTransaction`, both Game dialog sites, both Game child-touch sites, both Menu child-touch sites, both Explain child-touch sites, `Scene::Congraturation::touchMove`, both `Scene::Explain::update/draw`, all eight Manager scene-map BX methods and the three Boost shared-count/deleter paths); zero remain for per-class audit; both Game dialog methods have all selectors 3–9 mapped, with selector 3 resolving through `Game+0xE90 +0x0C` to `Scene::ItemGet` at `Game+0xE9C`. The four `_mfi` and five Boost.Function manager BX groups have exact target provenance; the startup BX resolves through `__nl_symbol_ptr`/`LC_DYSYMTAB` to `_exit`. Separately, all 65 BLX-register sites per slice are classified: 19 object-vtable, 15 TeamConfig callback, 18 Boost.Function/member-pointer, eight shared-count/error-info, one deleting-destructor, two ALUT, one animation predicate and one startup `_main`. For Game dialog BLX `touchBegin/touchEnd`, selector 3 resolves to ItemGet slots `+0x14/+0x1C`; other receiver-specific slot words remain bounded rather than guessed. Detailed paired evidence is in `FUNCTION_CALLGRAPH_NOTES.md`, `FUNCTION_BX_TAIL_TRANSFER_NOTES.md`, `FUNCTION_VTABLE_CALL_NOTES.md` and their manifests. The Game child-touch BX pair is mapped against selector Game+0xA844: nine constructor-owned embedded receivers have exact +0x18/+0x20 vtable targets in both slices; direct MapView/helper routes, early returns and null-sentinel branches are distinguished in FUNCTION_GAME_CHILD_TOUCH_BX_TARGET_NOTES.md.
- **Indirect BLX target provenance — TeamConfig callback group:** ARMv6 `0xB98E8` and ARMv7 `0xB7E84` are paired 616-byte implementations of `Scene::TeamConfig::getTeamParameter<int (*)(int)>`. Their 15 `BLX r10` sites have identical function-relative offsets. r2 is saved to r10 as the caller-provided function pointer; the method loops over 20-byte `Scene::Piece` records at `TeamConfig+0x204`, compares `Piece+0x0C` to the requested team index, passes `Piece+0x08` to the callback, and sums the returned integers. Five direct callsites in each slice supply three verified callback targets: `GeneralParameter::active(int)`, `escape(int)`, and `item(int)`. Exact callsite→pointer-slot→function mappings and paired addresses are in `docs/FUNCTION_INDIRECT_CALL_NOTES.md` and `docs/FUNCTION_INDIRECT_CALL_MANIFEST.json`.
- **Boost `error_info_container` BLX protocol mapped:** six dynamic callsites resolve to `add_ref() const` at +0x0C, `bool release() const` at +0x10, and `clone() const` at +0x14 (hidden return buffer; `r2=2` in `copy_boost_exception` is SjLj cleanup state, not an argument). The two in-image exception-value constructors initialize `data_` to null; injector copies only preserve and refcount an existing pointer. No concrete implementation vtable or in-image non-null producer was found, so the interface operation is named but the concrete dynamic target remains unknown. The global BLX instruction census stays 65/65 with zero unclassified. Evidence: `docs/FUNCTION_REFCOUNT_INDIRECT_CALL_NOTES.md` / manifest.
- **Vtable-based BLX dispatch mapped:** all 19 sites per architecture have an explicit object-pointer → vptr → fixed-slot → BLX sequence. Game dialog `touchBegin/touchEnd` selector 3 is constructor/vtable-resolved to `Scene::ItemGet` at `Game+0xE9C` after the intermediate `+0xE90` and adjustment `+0x0C`; slots `+0x14/+0x1C` contain the exact `ItemGet::touchBegin/touchEnd` entries. Congraturation's five child routes, Menu's three child routes and Game's nine child routes now have exact begin/end slot words; Game, Menu, Explain and Congraturation child begin/end sites now have exact receiver and slot targets; Explain::changePage +0x40 is now resolved to five exact show() targets; Free's four +0x38/+0x3C calls are now resolved to dispType() const and setDispType(int); Manager's four slots are now fully resolved across all five sceneFactory classes; all six Game dialog begin/end selector branches now have exact raw +0x14/+0x1C targets; the complete 65-site BLX census has zero unclassified instructions. Exact evidence: `docs/FUNCTION_VTABLE_CALL_NOTES.md` and `docs/FUNCTION_VTABLE_CALL_MANIFEST.json`. The Congraturation pair resolves five child receivers; Menu childTouchBegin/End resolves MessageWindow/Config/Explain; Game childTouchBegin/End resolves nine embedded classes; Explain childTouchBegin/End resolves Overview/Rule/Control/Mode/SpecialBase. The Explain pair reads selector Explain+0x8E4; selectors 0/1/>5 fall back to ExplainOverview, 2–5 select the other four classes. Twenty raw +0x14/+0x1C words match exact STABS methods in ARMv6/ARMv7. Explain::changePage +0x40 now resolves to Overview/Rule/Control/Mode/SpecialBase show() methods. Its six-button Boost.Array operator[] asserts on index >5 (array.hpp line 121); the earlier default receiver does not clamp the selector. The Free vtable is constructor-backed at 0x105C38/0x103C38; +0x38 is dispType() const and +0x3C is setDispType(int), resolving both update() queries and both setters. The four Manager slots (+0x08/+0x0C/+0x14/+0x1C) are now resolved for Boot, Title, Free, NetworkMenu and Game using the only two sceneFactory map-insertion paths. Boot inherits Base touchBegin/touchEnd. Game dialog selectors 3–9 are now fully resolved: 3 ItemGet, 4 FullItemMessage, 5 ReplaceItem, 6 EventMessageWindow, 7 EventText at Game+0xBCC, 8/9 TextWindow. The earlier class labels for selectors 4–7 are corrected in both the prior BX note and the new BLX note. The remaining receiver-dependent work is the fourteen object-vtable BX tail sites. Details: `FUNCTION_EXPLAIN_CHILD_TOUCH_BLX_TARGET_NOTES.md` plus the Game/Menu/Congraturation notes.
- **Boost function1 and bound member pointers now traced:** the five two-word descriptor tables per architecture resolve to exact manager/invoker functions. The 15 wrapper BLX sites split into `operator()`, `clear()` and `move_assign()`; ten `boost::bind` callsites identify the concrete Game/Config method targets. All 12 unique member-pointer table locations read directly from `__DATA,__const` contain the method address in word 0 and zero in word 1. Three inner `_mfi` BLX sites call the Game member-function pointers. Paired mapping: `docs/BOOST_FUNCTION_INDIRECT_CALL_NOTES.md` / manifest.
- **Boost shared-count/refcount/exception paths partially classified:** `sp_counted_base::release` slot +0x08 resolves to derived `dispose`, `weak_release` slot +0x0C resolves to base `destroy`, and six actual derived vtables were read from Mach-O in both architectures. One `shared_count<Scene::Base>` exception-cleanup site resolves to the object's deleting destructor at vptr+0x04. Six `error_info_container` virtual sites map to observed copy/retain/release slots (+0x14/+0x0C/+0x10); dynamic target names remain open. Details: `docs/FUNCTION_REFCOUNT_INDIRECT_CALL_NOTES.md` and `docs/FUNCTION_REFCOUNT_INDIRECT_CALL_MANIFEST.json`.
- **Full static BLX-register census closed:** 65/65 sites are classified in both architectures. Final four additions are the two ALUT WAVE/AU codec dispatches, SplashAnimationList's cmf0 → yas::Animation::isPlayEnd() const, and Mach-O start → _main. The last site was previously mislabelled as an unattributed dyld helper; its __nl_symbol_ptr contents resolve to _main, while dyld_stub_binding_helper begins after start. Exact paired addresses: docs/FUNCTION_INDIRECT_FINAL_REMAINDER_NOTES.md / manifest. See ALUT_LOADFILE_DISPATCH_NOTES.md for codec-switch details. Scope is BLX-register instructions only.

- **Remaining outer-suspend production integration boundary:** `ManagerRuntime` now models scene 4 and carries the native resume mode into the transition callback; the callback/scene factory still needs to call the preference reader, construct/initialize the Game scene and run the actual map/GameStart lifecycle. A concrete platform implementation returning NSUserDefaults-equivalent NSData bytes is also absent. The initialized post-map BASE_DATA import must still surround the two-phase restore. No filesystem path or SDL foreground hook is inferred.
- **Stage 0–3 research coverage:** 65.4% (17.0/26) after closing the Stage 1 catalogue point. Stage 4 implementation and playable readiness remain separate.
- **Host/application suspend API boundary rechecked at current main:** `GameApplication` exposes already-read-byte and injected `GameSuspendPreferenceDataStore` prepare entry points; `ManagerRuntime` exposes the scene-4 request and typed mode callback; the concrete Apple provider now implements preference reads/removal. `GameEngineHost` and `GameApplicationHost` still do not provide the absent original Game scene factory or map loader. The callback-to-GameApplication test remains a fixture, not a production host. Do not attach the request to SDL foreground restoration or fabricate a scene/map owner.
- **Selector 23's four-argument overload is fully implemented, including unknown static keys.** Horizontal mapKind 3 uses the 25-record table and first vector Game `+0xA3E0`; vertical mapKind 1 uses the 22-record table and second vector Game `+0xA3EC`. False-mode lookup is by caller pair then insert-if-missing; true mode erases only a found caller-pair match. Unknown keys use the parity-confirmed all-zero 40-byte default chip.
- **Outer-suspend OverrideMap replay has two GameEngine entry forms:** `restoreSuspendOverrideMapFromPayload(payload)` uses the engine-owned sorted-base refresh, while `(payload, host)` retains the explicit injected callback seam. Both derive saved `Game +0xA7E0` from payload word 2; no separate selector argument is needed. Process 18 and invalid payloads return before vector mutation or callback. The native replay-executor suite has **8 test groups**, including the engine-owned stale-cache → replay → sorted-refresh regression.
- **Sorted-base replay refresh is engine-owned and CI-verified:** `GameEngineRuntime::restoreSuspendOverrideMapFromPayload(payload)` binds the executor callback to `MapRouteRuntime::updateSortedBaseData()` after replay and returns its optional status. CI #2691 passed all three jobs, including the new ordering regression. The only remaining production integration blocker is the outer suspend blob/load owner and Game resume dispatcher. The six platform files remain SDL3-only; the current SDL file store persists only SaveData::Skip.
- **Remaining production Game resume blocker is external:** the 73-file production source scan finds no concrete `GameEngineHost` subclass, no call to `GameSuspendPayload::decodeLittleEndianBytes()` and no coordinator composing the Game-prefix/world-table/Script/EventText/Result/OverrideMap restore adapters. The connected GitHub installation exposes no companion source repository. `GameApplication` still receives an abstract host by injection, and SDL surface restoration is not game-state import. Sections 11.12–11.19 contain the exact interface, codec and callsite evidence; the separate SaveData::Skip decoder is unrelated.
- **Next bounded implementation task:** inspect the real archive's Manager scene-factory construction path only to establish whether a production Game-scene factory can be represented in this portable SDL host. The original source/binding layer is absent; do not synthesize a `GameStart` or map loader. Implement only a concrete platform/application composition point that can own the Foundation store and provide it to a real future scene factory, with lifetime-safe pending-session ownership. Keep actual GameSceneInit/createTexture/GameStart/map-load and BASE_DATA import Open until a genuine owner is available.
- Stage 0–3 research score remains the independently frozen 61.5% (16/26); Stage 4 implementation and playable readiness remain separate.

## Current research checkpoint — 2026-12-13

- Last verified implementation baseline: `4be1ab31ac7ed61719193ab719d8ad9ebe08fb79`; exact-SHA GitHub Actions run [#2582](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49152253538) passed native C++, Python and SDL3, including 7+4 mapFill tests and 81 GameEngineRuntime test groups.
- Documentation reconciliation: `docs/ROADMAP.md` now contains the frozen Stage 0–3 point-by-point scoring crosswalk.
- Implementation integration status: native `direct_flag.dat` codec, portable host, SDL3 file store and GameApplication-owned load/bind before Script EventDataInit are implemented and exact-SHA CI-verified. The remaining SaveData::Skip boundary is the absent production IntroductionText presentation owner that would call the tested marker API on natural completion.
- Stage 4 mapFill implementation: `OverrideMapRuntime` and the opcode-25 EventCtrl host are implemented, included in GameEngine snapshot copy/restore and exact-SHA CI #2582 verified. The next bounded task is outer OverrideMap suspend replay: reconcile the documented 8-byte coordinate streams and selector-dependent mapFill/mapReWrite replay with the live 40-byte mapFill chip owner. The 61.5% research score remains measured against the 26 roadmap control points and is not changed by implementation tests.
- **Stage 0–3 research coverage: 61.5% (16.0 weighted points / 26 roadmap control points).** The frozen control-point split is Stage 0: 4/4 complete; Stage 1: 1 complete, 3 partial, 1 open; Stage 2: 3 complete, 4 partial, 1 open; Stage 3: 9 partial. Scoring is complete = 1, partial = 0.5, open = 0: (4 + 2.5 + 5 + 4.5) / 26 = 16/26 = 61.538…%, rounded to 61.5%. The historical ~70% and ~75% headlines were rough estimates without this frozen denominator, so they are not earlier measurements on the same scale and do not show that completed work was lost. This percentage measures only Stage 0–3 research, not implementation or release readiness. See the frozen point-by-point crosswalk in `docs/ROADMAP.md`.
- **Save keys 0–4 are closed at the direct-caller/control-flow level:** all seven `Text::getSaveText` callsites are mapped. Keys 1/2/3 have their Save button/slot/MessageWindow guards; key 0 has Result completion/touch/free-mode and replace-item completion routes. Exact paired predicates, addresses and sinks: `docs/SAVE_ITEMS_ACQUIRED_MACRO_AUDIT.md`.
- **Next bounded research task:** continue the Stage 2 placeholder reconciliation by enumerating the 77 source occurrences against per-token notes; choose the first exact source occurrence that is not already statically mapped or bounded-negative. Do not reopen already-closed Save keys 0–4, Game 35/57, [enemy], Achievement Silver/Bronze/Gold fallback, Item macros, Result time/name, Network, Lite, RankList/MapDetail or Settings evidence.

## Latest verified Sally row / process-9 moving-army exclusion checkpoint — 2026-12-13

Starting main: `b4b2a4df64f54d013f5f8d3579ec9a8175d9eaf5`; exact-SHA CI #2398 completed successfully for native C++, Python and SDL3.

Paired ARMv6/ARMv7 disassembly confirms that `singleTapEnd()` explicitly writes Sally provisional ARMY_DATA +0x1C=-1 (V7 0x303A4, V6 0x3136C), overwriting stale progress left by partial ArmyInit. BattleFunc skips all negative-progress rows (V7 0x2EF70–0x2EF78, V6 0x2FF2C–0x2FF34). TurnEndFunc actually contains five SetArmySpeed sites per slice (V7 0x257E0/0x25E3C/0x25E98/0x25EF4/0x25F50; V6 0x26634/0x26C8C/0x26CE8/0x26D44/0x26DA0), each gated by owner equality and progress >=0. SetArmySpeed itself only updates +0x1C/+0x20/+0x24. See lifecycle section 47 and ARMY_DATA_NOTES “Sally provisional row progress sentinel”.

`updateComputer()` A850 guard skips only no-arg ComputerUseItem; per-state AI continues for other entered, non-ruined states, but skips the active state A7E8. The no-arg/per-state item routines and per-state AI helpers have no direct A698/ABB8, ArmyInit or cancelArmy path; AI Teleporter uses ABBC. This closes the mandatory AI/TurnEnd reset hypothesis. **Remaining conditional edge:** an ordinary incoming moving army can still reach the selected Sally base and trigger the Sally-specific DamageCalculate settlement/clear branch inside BattleFunc. Thus the opcode-40 → final A850 gate can retain A698 when no such battle resolves and the Sally provisional amount remains positive; this is static conditional reachability, not a live-device capture.


## Latest verified TurnEndFunc timer poll / turnEnd helper checkpoint — 2026-12-13

Starting main: `2877b930e9c66ade14d92004339447c7f05a397c`; exact-SHA CI #2397 passed all three jobs (native C++, Python, SDL3).

Paired ARMv6/ARMv7 disassembly confirms that TurnEndFunc updates Script +0x14, then calls `EventCheck(5,0,0,0)` before updateGamePlay's final A850 gate (V7: timer store 0x25968, EventCheck 0x25980; V6: 0x267BC, 0x267D4). The same inspection bounds `turnEnd()` and its final helper calls: turnEndBombard → turnEndFort → turnEndGoldMine; none contains an ArmyInit/cancelArmy call. This corrects the false lead about turnEndFort: 0x1C1F4 is BombardFunc, not Fort. Details in lifecycle section 46 and GAME_UPDATE_DISPATCH_NOTES section 10.

Still Open: TurnEndFunc calls SetArmySpeed four times in its army scans; whether any scan processes the active Sally provisional row and whether SetArmySpeed changes a Sally-relevant field remains to be checked. updateComputer's helper path is also Open. No final overlap conclusion yet.


## Latest verified category-5 Shield use / active-Sally boundary checkpoint — 2026-12-13

Starting main: `6c85d638a44f1805afd2729aa0007c92e6dbfcfa`; exact-SHA CI #2396 was queued and is being polled separately.

Paired ARMv6/ARMv7 traces confirm category-5 Shield uses the normal ItemSelect → process 13 / ItemUsed path, then `UseItem` first calls `EventCheck(4,0,itemId,0)` before category dispatch. Its Shield branch configures BASE_DATA effect/Shield animation positions, with no A698/ABB8 access, ArmyInit or cancelArmy. The A698-aware Teleporter cancellation is category 6 only. Addresses: lifecycle section45, ITEM_SELECTION_NOTES section10, ITEM_APPLICATION_NOTES section10 and MAP_EVENT_NOTES “Shield raw item 5 EventCheck call order”.

Thus Shield itself does not immediately cancel an active Sally and can attempt to reserve the section-11 timer event while Sally remains active. **Open:** whether updateComputer or TurnEndFunc/turnEnd clears Sally before the timer's type-5 EventCheck and opcode40. Next bounded audit is restricted to that process-9 call chain.

## Latest verified Tutorial Shield item provenance checkpoint — 2026-12-13

Starting main: `e03b76d09a75cee73d4a0aaced47b0542dcc47f7`; exact-SHA CI #2395 passed all three jobs (native C++, Python and SDL3).

Tutorial sets A7E4=2 and A7E8=0. Paired ARMv6/ARMv7 `initState(int)` selector-2 branches fill all five item slots in every STATE_DATA record with -1, so Shield raw ID 5 is not a starting item. However, the supplied Tutorial section-11 event index 3 contains opcode 7 payload `00 05 01`, which grants value 5 to state 0. Its CheckBaseEvent descriptor is a 1×1 rectangle at grid (10,4), matching base index 13. The caller is the Sally-specific DamageCalculate branch: it calls EventCheck(2,4,baseIndex,BASE_DATA[baseIndex].+0x1C) after ArmyInit(ABB8) and A698=0. Details/paired VAs/bytes: lifecycle section 44, ITEM_SELECTION_NOTES section 9 and MAP_EVENT_NOTES section 11 event 3.

This confirms a conditional post-Sally-settlement Shield reward, not a starting item and not an active-A698 itemScript call. Still Open: whether using this Shield during a later active Sally preparation leaves A698 intact through the item-use and type-5 timer path. Next: category-5 UseItem/ItemUsed tail plus only the process-9 AI/TurnEnd cleanup paths before the timer EventCheck.

## Latest verified Tutorial ItemSelect / Sally access boundary — 2026-12-13

Starting main: `332b02ef5d31e31bf25cdb857ae86f1849e81635`; exact-SHA CI #2394 completed successfully for native C++, Python and SDL3.

Paired ARMv6/ARMv7 traces confirm `startTutorial()` selects A7E4=2 and its GameStart/LoadMapData path selects map.dat fixed index 10 (section 11). The Sally setup writes A698=1 even in this selector-2 path; the post-store mode-2 branch does not reject or undo activation. In process 9, `touchEnd()` opens ItemSelect from its item button before the later Sally map-touch A698 branch; Shield raw ID 5 is subject only to the occupied/own-base predicate, while the separate category-6 Teleporter branch owns the Sally-aware `cancelArmy()` behavior. Details and paired VAs: `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md` section 43 and `ITEM_SELECTION_NOTES.md` section 8.

The section-11 Shield-triggered type-4 timer setup and type-5 opcode-40 event are now tied to the actual Tutorial resource path. **Open:** the fresh Tutorial STATE_DATA inventory has not yet been proven to contain raw item ID 5; do not claim a guaranteed complete item-5 → timer → opcode-40 Sally overlap until the starting inventory and same-pass clear edges are confirmed. Next bounded task: verify Tutorial inventory seed for item ID 5 and selected own-base eligibility from the source initialization/data path; then inspect only any required downstream A698 clear callbacks.


Last updated: 2026-12-13

## Latest verified AddSoldier / Sally-row non-mutation checkpoint — 2026-12-13

Starting main: `a98d6424a3606bf9a222a768076868f81110ce42`; exact-SHA CI #2393 was running at this checkpoint.

Paired ARMv6/ARMv7 AddSoldier disassembly confirms that its selector-2 Sally cap branch reads `ARMY_DATA[ABB8].+0x08` when A698 is active, but only uses the value in the cap calculation. It writes the resulting count to the selected BASE_DATA soldier slot and updates BASE_DATA +0x8C; it does not write the provisional army row, call ArmyInit or clear A698. Exact paired offsets are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 42.

This closes AddSoldier as an indirect Sally clear path from turnEnd. The rest of the bounded TurnEndFunc/AI callgraph and the other opcode-40 event selectors remain under review.

## Latest verified GetSoldier / provisional-Sally overlap constraint — 2026-12-13

Starting main: `9a376164f7fba07701bf43be20a134cf28412d13`; exact-SHA CI #2392 was queued at the last verification and is being checked separately.

Paired ARMv6/ARMv7 GetSoldier disassembly confirms that the method sums each nonempty BASE_DATA record's requested state soldier slot and then sums +0x08 from every ARMY_DATA row whose +0x00 owner equals that state. It does not filter ARMY_DATA by route/movement status. Since Sally activation assigns the provisional row to the active state and longTapGauge writes the pending amount there, positive Sally troops are included in GetSoldier(activeState). Exact offsets and the consequence for the bundled state-0 event are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 41.

Therefore the section-40 `SetGameEnd` event predicate `GetSoldier(0)==0` cannot pass while a positive provisional Sally row owned by state 0 exists. It remains possible for a different state to be in Sally mode while state 0 is eliminated; the zero-count Sally-selection case is also not excluded by this arithmetic alone. Do not claim general overlap or general exclusion. Next: finish the bounded AI/TurnEnd indirect-clear audit and map any other opcode-40 EventCheck matches against their state selectors.

## Latest verified bundled SetGameEnd → opcode-40 event path checkpoint — 2026-12-13

Starting main: `8fbb278a66181a762afefe0d63844ab2b050d560`; exact-SHA CI #2391 completed successfully for native C++, Python and SDL3.

The original `map.dat` first Story section contains event index 4: type 4, immediate appearance (+6=0), EventCheck selector +18=4, state selector +19=0, and nested Script opcode 40 with operand 3 after wait/message/opcode30. In paired ARMv6/ARMv7, SetGameEnd calls EventCheck(4,4,0,0) when state 0 is entered, not yet marked ruined and GetSoldier(0)==0; EventCheck reserves the matching event while A850==-1. This is a concrete supplied event path to gameEndScript, not only an opcode-table possibility. Exact bytes, offsets and paired branch addresses are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 40, and `MAP_EVENT_NOTES.md`.

The state-0 event is now constrained: positive provisional Sally troops are included by GetSoldier(0), so this event cannot be admitted while Sally is active for state 0 with a positive row. Cross-state coexistence and zero-count Sally remain open. AddSoldier is now closed as a reset path: its Sally-aware branch reads the provisional amount but writes only BASE_DATA soldier and dispatch-pool fields. The remaining bounded audit is ComputerUseItem/ComputerFunc/SetArmyMove and other pre-SetGameEnd indirect-clear edges. Next bounded audit is restricted to those indirect clear edges. No live-device occurrence is claimed.

## Latest verified same-pass Sally cleanup boundary checkpoint — 2026-12-13

Starting main: `61854c65edbc5c27fbee1925874254f9842632f7`; exact-SHA CI #2390 completed successfully for native C++, Python and SDL3.

In paired ARMv6/ARMv7 control flow, SetGameEnd and ChangeBaseUser::update/clearQueue do not write A698. BombardFunc and updateBombItem reset A698 only under their respective Bombard/Bomb gates and only if the Sally provisional row's +0x08 troop count is zero; positive count skips the reset. longTapGauge reads active A698 and writes its calculated pending troop amount into ARMY_DATA[ABB8].+0x08. Exact paired offsets and branch paths are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 39.

This proves there is no unconditional Sally reset in the four targeted same-pass tail helpers, and positive provisional troops are a native state with A698 active. **Open:** prove the event-data/condition path can admit opcode 40 during that Sally interval, and finish the bounded indirect-edge check for updateComputer/TurnEndFunc. No live-device timing claim.

## Latest verified process-9 EventCtrl opcode-40 timing checkpoint — 2026-12-13

Starting main: `87cb0efbfa89cbb1a994c4afe2b76bbab4e469b6`; exact-SHA CI #2389 passed native C++, Python and SDL3 for this exact SHA.

Paired ARMv6/ARMv7 disassembly proves that GameScene process 9 calls EventCtrl before its process switch; EventCtrl calls ScriptFunc first; process 9 is not excluded by ScriptFunc; opcode 40 dispatches gameEndScript; gameEndScript writes signed command byte +1 to A850 and clears the Script stack; isRun then returns false and GameScene dispatches updateGamePlay in that same call. Exact addresses are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 38, and `GAME_UPDATE_DISPATCH_NOTES.md`, section 8.

There is no A698 guard in this GameScene/EventCtrl/Script path. Still Open: whether one of updateGamePlay's same-pass callers necessarily clears Sally before the final A850 gate. Next bounded task: check only Sally resets in SetGameEnd, BombardFunc, updateBombItem and ChangeBaseUser::update/clearQueue, in native call order.

## Latest verified A850 writer/meaning checkpoint — 2026-12-13

Starting main: `6fd84109fac057d4889107819fd8595722f49977`; exact-SHA CI #2388 completed successfully for native C++, Python and SDL3.

Paired ARMv6/ARMv7 reference analysis confirms `Game +0xA850` as the winner-state selector: `Game::hasWinner()` treats -1 as no winner; `GameStart(bool)` writes -1 on every successful load path regardless of its bool argument; and `Script::gameEndScript()` sign-extends command operand byte +1 into A850. `updateFadeOut()` compares A850 to the active state index at +0xA7E8 to choose result versus GameOver routing. Direct addresses and the access census are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 37.

Thus the process-9 gate A850 != -1 is driven by the game-end script command after GameStart's reset; however, whether that command can execute while A698 is nonzero remains Open. Next bounded task: verify the GameScene process-9 EventCtrl → Script opcode-40 dispatch path and only the same-pass Sally cleanup branches that could invalidate A698 before the A850 test. Do not claim concurrency until the full ordered path proves it.

## Latest verified process-9 → process-10 → process-11 transition checkpoint — 2026-12-13

Starting main: `1c605efa3ed0ec4d43a9a583d574e1cc35be8809`; the preceding exact-SHA CI #2387 passed native C++, Python and SDL3 for this exact SHA.

The original universal Mach-O was compared in ARMv6 and ARMv7 (binary SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). The confirmed chain is: process 9 `updateGamePlay()` selects process 10 when `Game +0xA850 != -1`; process 10 dispatches to `updateGameEnd()`; that routine bulk-resets 30 army rows and selects process 11; process 11 dispatches to `updateFadeOut()`. Exact paired addresses are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 36, and `GAME_UPDATE_DISPATCH_NOTES.md`, section 7.

The process-9 → 10 branch tests A850, not A698; updateGameEnd's 10 → 11 tail also does not test or clear A698/ABB8. **Open:** this does not prove A850 can be non--1 while Sally is active. The next bounded task is the A850 writer/clearer and lifecycle cross-reference, including only the same-pass callers that can alter that relationship. No reachability or exclusion claim is made.

## Latest verified Sally invalidation cross-reference checkpoint — 2026-12-13

Current main before this checkpoint: `8fef7099a2c30ae2aae3813ff1ce2477d2423582`; exact-SHA CI [#2386](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49040768709) completed successfully for native C++, Python and SDL3.

The synchronous input-to-Game-RNG call-edge census remains closed in BATTLE_RNG_STREAM_NOTES.md, section 12. New lifecycle section 35 now closes the direct A698 byte-store inventory (12 stores, one activation and eleven resets) and classifies all 24 direct ArmyInit BL sites in each ARM slice. The non-Sally callers are Game end bulk reset, route-scanned ArmyVanish, Teleporter ABBC, ordinary ArmyArrival, and Script A800 row cleanup. No unexplained direct ArmyInit call site remains.

This does not establish real OS touch/timer interleaving, timer delivery cadence, later admitted GamePlay/AI/item draws, or a live native seed/state. The remaining static Sally lifecycle question is whether the process-9 A850 != -1 gate can be reached while A698 is active; updateGameEnd then resets all rows and selects process 11 without clearing A698 or ABB8. The A850/Sally overlap remains Open.

The paired direct-store census for Game +0xA698 is complete: 12 byte-store instructions across ARMv6/ARMv7, one activation and eleven zero/reset stores; both DamageCalculate branch stores are now listed separately in lifecycle section 6. The exhaustive direct BL census contains 24 ArmyInit call instruction sites per slice and is classified in section 35. The non-Sally callers use all-row Game end cleanup, a route-scanned ArmyVanish row, the separate Teleporter ABBC index, the ordinary ArmyArrival argument, or Script's separate A800 row. No unexplained direct ArmyInit call site remains.

One static guard question is still open: GameScene process 11 dispatches to updateGameEnd (V7 0x38920 / V6 0x39AE4), whose bulk reset clears all thirty ARMY_DATA rows but does not clear A698 or ABB8. Prove which transition first enters process 11 and whether it is guarded against active Sally mode; do not infer reachability from the reset itself.

## Current research coverage — re-evaluated 2026-12-12

**No aggregate research percentage is published at this checkpoint.** The previous approximately 75% headline was not calculated against an enumerated, repeatable milestone denominator and must not be carried forward as a measured result. Reintroduce a percentage only after the finite ROADMAP stages 0–3 milestone set has been counted consistently as complete / partial / open. Never combine research coverage with runtime implementation or playable-port readiness.

**Portable runtime / playable build:** no single overall percentage is assigned. The repository contains tested C++ reference/resource/progression/runtime projections and an SDL3 application shell, but the full game-state simulation, production Game/Scene presentation owner, full rendering/UI, save manager and release-grade Windows/Linux/Android builds are not integrated. Research coverage must not be presented as port readiness.

## Latest verified Sally lifecycle checkpoint — constructors and ArmyInit partial reset — 2026-12-12

Current main before this checkpoint: `a79702210d79d0b4dbac4dd8adb8f5c128d3ece6`; exact-SHA CI #2370 is running for this SHA. The preceding test run exposed one stale `clear_pending_send` planner assertion (`-1`); the follow-up commit corrected it to zero and the complete rerun passed.

`SetBaseUser()` has one Sally predicate/call route in the core routine in each slice. ARMv7: old-owner guard `0x2D124–0x2D12C`, `IsSallyBase` call `0x2D138`, `Game +0xABB8` reads `0x2D150/0x2D168`, provisional row destination write `ARMY_DATA +0x14` at `0x2D15C`, `SetBattle` call `0x2D174`, and `Game +0xA698=0` at `0x2D180`. ARMv6: old-owner guard `0x2E09C–0x2E0A4`, `IsSallyBase` call `0x2E0B0`, literal-pool word `0x2E808=0xABB8` read at `0x2E0C8/0x2E0E0`, row destination write at `0x2E0D4`, `SetBattle` call `0x2E0EC`, and A698 zero store at `0x2E0F8` using pool word `0x2E80C=0xA698`. `SetBattle` calls `ArmyInit(armyIndex)` internally at ARMv7 `0x2B43C` / ARMv6 `0x2C364`, before returning; the caller clears A698 only after that return. The scalar ABB8 itself can remain stale. Full xref table and evidence source are in `GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 27; the earlier imprecise ownership-note wording is corrected.

Sections 28–34 close the Sally handlers, constructor defaults and ArmyInit partial reset. RNG section 10 now states the exact reproducibility boundary: the model can resume from a valid complete `0x1384` native dump, but no live runtime dump exists and therefore no exact original battle replay is claimed. Next bounded audit: Game process/input gates controlling `updateGamePlay()`.


## Confirmed

- Source archive identity and hashes are recorded in `docs/SOURCE_MATERIALS.md`; the supplied universal executable has ARMv6 and ARMv7 slices.
- YAS, indexed DAT containers, Free Map records, event-section framing, and the Script command dispatch table are documented. The event corpus currently has 66 terminating sections, 548 descriptors, and 12,955 nested command records; twelve mode-3/control-7-or-11 sections remain in the native non-advancing prefix loop.
- Native event handlers, condition categories, event scheduling, timer events, EventFlag storage/operations, and Script suspend serialization/replay behavior have dedicated technical notes.
- The complete Script-owned suspend vector is now mapped as a fixed 72-word block, not only its four-word active/pending-event prefix. Both ARM slices append it at outer elements 4132–4203 and restore it through the paired 72-word setter; element 4204 is the next component boundary. The 19-word `+0x120..+0x168`, eight-word `+0x14..+0x30`, and 20-word `+0x78..+0xC4` groups are preserved as raw words until independently decoded. All 16 queue slots are serialized. See `SCRIPT_SUSPEND_RESTORE_NOTES.md` and `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 9.
- The outer suspend tail after Script is now decoded in both slices. Saved process 18 uses a fixed four-word Result block only; all non-18 branches instead use a variable EventText block (`[4N, four raw int32 words per 16-byte EventData]`) followed by two count-prefixed OverrideMap coordinate streams. Result and EventText/OverrideMap are mutually exclusive. Exact branch addresses, component lengths, outer cursor formulas, setter side effects and the OverrideMap selector-23/29 replay branches are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10.
- Story Result → next-map → type-0 initialization → Introduction → stage animation → deferred type-1 release ordering is documented in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. This was previously written into the repository by the assistant in commit `6569d48`; it is assistant-authored research, not a user-provided finding.
- ARMv6/ARMv7 process-18 Result restore and Script scheduling are documented. The earlier claims that process18 suppresses EventCtrl and that Script overlays draw over Result were corrected: GameScene calls EventCtrl in process18, while Game::draw's process18 branch bypasses Script::DrawEventCtrl.
- The former unknown `Game +0xA808` two-int accumulator is decoded in both ARM slices: element `[0]` accumulates opposing-loss credit limited by the active state's proportional casualty share; element `[1]` accumulates active-state battle losses. `calcSoldierPoint()`, `toResultScene()`, `sendTurnEnd()`, `GameStart(false)` reset and both per-round saturation paths are mapped in `docs/BATTLE_RESOLUTION_NOTES.md`, section 18.
- The Sally lifecycle audit's remaining direct-call temporal question is now closed: `SetBaseUser()` passes +0xABB8 to `SetBattle()`, which transfers the row's owner/troops into BASE_DATA and calls `ArmyInit()` before returning; the caller then clears +0xA698. The complete direct `ArmyInit` call census also classifies game-end reset, ArmyVanish/ArmyArrival, SetBattle, and Script's separate +0xA800 path. See `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 8.
- The three previously unclassified touch-gauge fields are now traced in both ARM slices: `Game +0xA61C` blocks map-scroll routing after a gauge drag; signed `+0xA6AC` is the updateGamePlay repeat counter/sentinel, with `longTapGauge()` called on even post-increment values; `+0xA6C8` is a rebase latch set when the selected gauge amount equals `dispatchPool - 1` and cleared on the ordinary touch-end branch. Exact branch nuances, paired addresses and remaining reset gaps are in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`.
- The adjacent gauge animation fields `Game +0xA6CC/+0xA6D0` are now closed: `+0xA6CC` is a 0..4 phase, `+0xA6D0` is its ±1 direction; the phase advances only on the `+0xA690 & 3 == 0` update gate and cycles `0,1,2,3,4,4,3,2,1,0,0`. `drawGaugeFrame()` uses 30-unit texture strips, while `drawCharacterCount()` feeds the phase into the numeric draw scale. Constructor and retry reset stores now match in both ARM slices. Exact details are in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 8.
- `Game +0xA6B0` is now decoded as the raw 32-bit multiplier used twice by `longTapGauge()`: `q=trunc_s32(dispatchPool/5)`, `delta=low32(M*q)`, pending candidate `low32(oldPending+delta)`, owner-specific pending clamp, then garrison subtraction by the same `delta` with active-owner floor 1 / non-active floor 0. ARMv6 and ARMv7 use equivalent arithmetic. A direct writer/default seed was not found in either slice; the Game constructor and retry/GameSceneInit leave it untouched, adjacent fill ranges do not cover it, and the explicit suspend save/load path does not serialize it. The formula is closed; the actual raw value provenance/range remains Open. See `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 9.
- Two-touch pinch and map zoom are now traced in both ARM slices: the Game only enters pinch for exactly two point-pairs with the `+0xA683` gate clear; `pinchZoom()` compares movement quadrants, then applies `oldScale + (currentFingerSeparation - previousFingerSeparation)/500`, clamped to 0.5–1.0. `Game::pinch()` anchors the world midpoint and applies the new scale immediately. Double-tap uses a separate `startZoom()`/`updateZoom()` animation in 0.1 scale steps toward 0.5 or 1.0, with focus-preserving camera offsets at `Game +0xAB84/+0xAB88`. The formula, exact call sites, reset state and remaining transform helpers are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`; do not replace the relative separation delta with absolute finger distance.
- The remaining camera coordinate formulas are now reduced in both slices: `getScrollQuantity()` produces unclamped normalized scroll ratios; `getLeftTopPos()` applies `(2048-480*(3-2s))*qx` and `(2048-320*(3-2s))*qy`; `worldToViewPos()` interpolates normalized world coordinates between scale-dependent min/max extents; `toLocalPoint()` and `toWorldPoint()` use distinct sinusoidal coefficients and are not mutual inverses. `Game::scroll()` divides point delta by 200 before the native per-axis bound clamp. The 40-entry `Scene::Matrix` getter layout (width-index at +0, height-index at +4) is confirmed, but actual table contents and population source remain open. See `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, sections 6–7.
- The six `Scene` camera backing arrays are now extracted from the original Mach-O and confirmed byte-identical across ARMv6/ARMv7: `StageSizeX/Y` (11 signed ints each), `StageScrollOffsetWidth/Height` and `StageScrollMaxX/Y` (11 binary32 values each). Their exact addresses, every index 0–10 value, and raw float words are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 7.1. `Scene::StageMatrix` is a 40×8-byte BSS object (ARMv7 `0x1062A8`, ARMv6 `0x1082A8`); its global initializer, startup registration, all 80 stores and all 40 width/height index pairs are now confirmed in both slices in sections 7.3–7.4. The table is statically initialized before scene use, not loaded from stage.dat. Eight getters consume `Game +0xA7E0` directly as the StageMatrix index. The remaining work is semantic classification of that selector's 0–39 producer domains.
- `Game +0xA7E0` producer domains are now cross-referenced against the separate mode/resource selector `+0xA7E4`: Story 0–9; Free Map and Network IDs 0–39 from `FreeModeData +0`; Tutorial and Epilogue reset the field to 0 and use fixed resource entries; selector 4 has no established launcher. `LoadMapData` copies `+0xA7E0` to `MapData +0x04`, while `MapData::readPackData` selects the pack from `+0xA7E4`. StorySlot `+0x04 = current + 1` is confirmed as the **next-stage cursor**, not an off-by-one error: Result::show saves before `Game::updateResult()` increments the live cursor, and load restores it directly; final stage 9 is not saved. The two direct `createSaveData()` callers and exact paired addresses are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 9. `suspendLoad` separately restores the cursor from the outer suspend record.
- The outer suspend vector saves the current `Game +0xA7E0` directly as integer element 2 (NSData byte offset `+0x08`); `suspendLoad()` restores that word unchanged before calling `GameStart(true)`. The preceding vector elements are literal 1 and 0. ARMv6/ARMv7 source stores, `push_back` calls and restore addresses are documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.


- Current source/test baseline `edc87f6531b031bf906022fbb5edbcf1dc8eb424` passed GitHub Actions run [#1776](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48804635827): 404 native test groups, Python 52/52, and SDL3 CTest 3/3. These isolated/runtime components are not a complete game simulation.

## Current narrow checkpoint — Free Map general-choice list (2026-12-12)

- `TeamConfig::createGenerals()` builds the available-general candidate list from StorySave eligibility: IDs `0` and `1` are unconditional; IDs `2, 9, 3, 10, 4, 5, 6` are appended only when `SaveData::Stage::isUsableCharacter(id)` is true. This is the available list only, not proof of the four selected IDs stored at `FreeModeData +0x10`. See [FREE_MODE_GENERAL_SELECTION_NOTES.md](FREE_MODE_GENERAL_SELECTION_NOTES.md).
- Free Map general selection and Network selector-5 EventText reachability were subsequently closed as static ARMv6/ARMv7 research checkpoints on 2026-12-12; see `FREE_MODE_GENERAL_SELECTION_NOTES.md`, `EVENT_NAME_ID_MAPPING_NOTES.md` section 7, and `EVENT_TEXT_DATA_LIFECYCLE_NOTES.md` section 11. Only live Network triggering/runtime capture and the conditional Piece guard/UI mutation questions remain Open and parked; they are not the active implementation workstream.
- The approximately 70% estimate cited at this dated checkpoint was an unapproved historical snapshot. A later approximately 75% headline was also not calculated against a repeatable milestone denominator and has been withdrawn; see the current no-aggregate-percentage policy at the top of this file.

## Completed: Story IntroductionText and Story transition research

The IntroductionText lifecycle, localized table lookup, Foundation line extraction, UIKit text rasterization, RGBA upload, touch/skip/integrator, constructor/destructor, gradation texture and process-0/2/4/3/1 handoff are documented in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. These are static ARMv6/ARMv7 findings. Target-iOS line-range behavior, missing gradation pixels and exact glyph raster output remain open where listed below.

The Story stage01–stage10 YAS census and the stage01/04/08 geometry comparison are in `docs/YAS_FORMAT_NOTES.md`. All 10 clips parse to exact file end (1,190 frames, 8,791 texture records, 51,170 references). Stage01/04/08 share exact frame-reference topology; their common 330 changed records have draw dimensions equal to positive signed source dimensions and per-file drawY-sourceY offsets -51/-45/-46. The remaining 460 records carry the observed negative signed source-size cases and draw/source size exceptions. Stages with map.dat sections 6–9 remain statically valid resources but unreachable through the known sequential Story prefix-loop stall.

## Completed research checkpoint — native YAS Animation / Texture draw and producer fields (research parked)

**Confirmed:**
- `yas::Animation::draw() const`: ARMv7 0x7932C / ARMv6 0x7AB80. Current frame's ordered u32 reference list provides a texture-record index; native code multiplies by 32 and adds Animation +0x58. The first u32 record field is the key into Animation +0x68's integer→shared Texture map when no direct Texture is set at +0x64.
- Record byte +31 is copied into 16 color bytes and passed to `glColorPointer(4, GL_UNSIGNED_BYTE, 0, ...)`. The visual role (tint/opacity) remains open.
- Signed source fields +16/+18/+20/+22 become normalized UV coordinates using the selected Texture backing dimensions +0x2C/+0x30. Negative source width/height set Texture +0x44/+0x45; these flags are confirmed to swap U/V entries in the four-corner UV array, not negate destination geometry.
- Signed destination fields +4/+6/+12/+14 form CGRects. Empty Animation +0xA8 vector uses drawX/+0x18 and drawY/+0x1C; nonempty vector replaces those scalar offsets and uses each Vector2 directly. The old additive interpretation was corrected.
- Animation +0xB8 is a `boost::function<bool(CGRect const&)>`: empty means draw; a nonempty predicate's true return draws; false skips that candidate.
- Texture::draw(CGRect) only forwards to Texture::draw(float,float,float,float), which emits the four-vertex quad in top-left, bottom-left, bottom-right, top-right order and six GL_TRIANGLES indices.
- Stage/start YAS draws occur after the relevant map matrix pop; GamePlay YAS draw occurs before its map matrix pop. Thus caller matrix context differs by process.
- Animation/Texture draw do not set GL_BLEND or glBlendFunc; they inherit caller state. Manager's constructor establishes glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA) and enables texture/blend/client arrays. Do not assume those states remain enabled across every scene draw path.
- Exact paired addresses, setter locations, constructor defaults and negative results are in `docs/YAS_FORMAT_NOTES.md`.

**Confirmed callback construction and targets:** Scene::Game constructor (ARMv7 0x32400 / ARMv6 0x334D0) creates five Boost binds and writes five owner fields directly. Four target Scene::Game::inViewRect(CGRect const&) const: ItemEffect +0x38 (Game +0x4750), first CannonAnimation +0x27C (Game +0x4B50), BombAnimation +0xD8 (Game +0x4ED4), SplashAnimationList +0x54 (Game +0x4F3C). Paired method targets are ARMv7 0x4B1AC / ARMv6 0x4C4CC. `inViewRange` transforms with `toLocalPoint`, creates CGRect(origin=(-w,-h), size=(480+2w,320+2h)), then uses CGRectContainsPoint.

**Confirmed ARMv7 / Open ARMv6:** AttackAnimationList +0x1C (Game +0x46C0) receives {0xD2E4,0xD2E8} from ARMv7 constant data 0x103BC0; Boost applies +0x6974 this-adjustment and calls Scene::Base::connected() at 0xD2E4 (bx lr), so it returns truthy in r0 without reading CGRect. In ARMv6, __DATA,__const at 0x105BC0 independently contains {0xDC1C,0xDC20}, following four {0x4C4CC,0} inViewRect pairs. These words map to Scene::Base::connected()/connectFailed(), but the constructor's actual code operand does not resolve to this pair: LDR at 0x33FA4 reads 0x343A4=0x0AFFFF1D; the following ADD/LDM does not directly reach 0x105BC0.

**Confirmed negative loader-fixup audit:** extracted ARMv6 thin Mach-O has no LC_DYLD_INFO rebase stream; LC_ENCRYPTION_INFO cryptid=0; __TEXT,__text nreloc=0; LC_DYSYMTAB locreloff=0/nlocrel=0, and none of its 692 external relocation entries address the 0x32000–0x35000 constructor code range. Ordinary rebasing, encryption placeholders and relocations therefore do not explain the mismatch. Full raw/metadata evidence is in docs/YAS_FORMAT_NOTES.md, checkpoint 92364710ab8dc06ffb6d13307ab9172a112377e0. Keep ARMv6 runtime behavior Open.

**Confirmed ItemEffect child propagation:** ItemEffect::play(int,int) reads owner +0x38, and when nonempty copies the bound function into the selected Animation +0xB8 before setVisible(true)/play(). ARMv7 entry 0x9B228; callback read/copy/setRange 0x9B334/0x9B36C/0x9B384. ARMv6 entry 0x9CC58; corresponding 0x9CD64/0x9CD9C/0x9CDB4. playShield uses map key11/play mode2 (V7 0x9B5C8→0x9B5F4; V6 0x9CFF8→0x9D024) after checking +0x60 vector nonempty. playHold uses key10/mode2 (V7 0x9B5F8→0x9B624; V6 0x9D028→0x9D054) after checking +0x54 vector nonempty. The same generic callback path serves explicit TeleportOut key13, TeleportMove key12, and TeleportIn key6 wrappers in both slices. Technical note docs/YAS_FORMAT_NOTES.md commit 938804db019a5d0e982f0bd809960483e5faad2f.

**Confirmed Cannon target/hit vector:** CannonAnimation::playTargetAnimation is ARMv7 0xD7760 / ARMv6 0xD94AC. It reads the Vector2 list at CannonAnimation +0x268 (V7 0xD77B4–0xD77C0; V6 0xD9500–0xD950C), installs the owner +0x27C callback on first embedded Animation +0x04 (V7 setRange 0xD7850; V6 0xD959C), then calls setPositions from +0x268 (V7 0xD78DC; V6 0xD9628) and play(1). playHitAnimation uses that same +0x268 list on the third embedded Animation +0x194/+404; playShotAnimation uses the distinct list +0x25C on middle child +0xCC/+204. Constructor initializes two vector triples at +0x25C/+0x260/+0x264 and +0x268/+0x26C/+0x270. Technical note docs/YAS_FORMAT_NOTES.md commit 05432538194cf89cb570a7e176699f67eb7fec80.

**Research is parked:** the latest YAS/TutorialStatus findings remain documented in their technical notes. They are not the active workstream; reopen only for a concrete implementation blocker.
## Open / not yet proven

- Story map.dat sections 6–9 mode-3 progress counter is paired-confirmed to stall at 3, but its byte cursor advances across three length-prefixed entries and reaches beyond the section string before the control bound 7/11 can be met. This is a static invalid-cursor boundary; no crash/exception value is inferred. Game+A828 → MapData+0x10 is a separate optional-scan flag, cleared by Story selector-0 initState; it is not the final parser mode byte. Full PCs and per-pack byte trace: docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.
- A live original-process Game-local MT19937 seed/state/output capture is still required for exact battle replay.
- Exact drawView callback frequency and wall-clock meaning of update-pass counters are not established globally.
- Full-state captured battle fixtures, exhaustive Sally invalidation proof, remaining turn/event paths, and portions of child-control visual behavior remain open.
- No integrated full-game runtime, desktop build, Android build, or playable parity release exists.

## Navigation

- Mandatory workflow: `docs/WORKING_RULES.md`
- Single next action: `docs/HANDOFF.md`
- Detailed evidence: `docs/PROJECT_STATUS.md`, `docs/ROADMAP.md`, and the subsystem notes linked there
- Session entry: `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md`


## IntroductionText update integrator checkpoint — 2026-12-09

Technical analysis: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`, commits `d4b24eb6ed0de8df7db40be449f69cf6ec45158a` and correction `d451129d233801973adfb16a3db237710d510036`. ARMv7/ARMv6 update entries are 0x7CDD0/0x7E640. The `+0x78` correction is explicit: the VFP condition flags from candidate-vs-edge are overwritten by the following compare of old +0x60 against zero; the conditional store therefore sets +0x78 only for a negative step. The new technical note contains equations, strict/equal comparisons and paired instruction intervals. Next: IntroductionText constructor/destructor member ownership and gradation texture cleanup.


## IntroductionText constructor/destructor checkpoint — 2026-12-09

Technical note commits: `78091ac26ec3e54e4d3eb3ce830a3870752b8fa2` and ARMv6 address correction `04f939a591303a9e8ba0bbc22c302de073062848`. Confirmed constructor at ARMv7 0x7D254 / ARMv6 0x7EADC. It initializes the empty per-line shared_ptr vector at +0x04, constructs an embedded Texture at +0x10, initializes selected index/counters, offset +0x5C=320, step +0x60=1.0, and all touch/latch bytes to zero. Destructor D2 normal order: embedded Texture(+0x10), vector(+0x04), Base; D0 additionally operator-deletes the object. Texture::dispose deletes one GL name only when Texture +0 is nonzero and then clears it. Vector shared_ptr destruction releases owners; final GL deletion depends on last strong reference. Exception landing paths are recorded as state-controlled cleanup and rethrow, without over-interpreting their internal state numbers.

**Next:** trace IntroductionText's embedded gradation Texture load/creation and drawing consumers in both slices; identify the asset name from code/resource references and determine whether any extra shared owner exists. Then revisit text baseline/wrap S/T with native call sites and available assets.


## IntroductionText gradation texture checkpoint — 2026-12-09

Technical note commit: `d1163754e40d5f64bb2ce0d3ba2141793486b196`. Confirmed resource `gradationboard.png` via CFString objects at ARMv7 0x10248C and ARMv6 0x10448C, each pointing to a 18-byte cstring in the corresponding __cstring section. `loadGradationBoard` is lazy on GL id zero; `show()` calls it after `loadText`. Bundle load goes through File::readAllFileBundle; UIImage upload sets CLAMP_TO_EDGE on S/T; `drawGradationBoard` sets min/mag GL_LINEAR and draws 320×480. The PNG is absent from both supplied 348-member reduced ZIPs, so visual/alpha details remain Open. The UIImage upload parameter passed as 0x2601 is not consumed by createTextureFromImage; min/mag here are applied by the draw call, not by guessing from that argument.


## IntroductionText text raster pass and GL state checkpoint — 2026-12-09

Technical note commit: `7eef80a1974a0241415b72a4f9f481039a46b22b`. The technical note records paired pass-1/pass-2 NSString callsites, lineAdvance formula, logical-vs-bucket dimensions and the explicit negative result that no wrap S/T parameters are set by the separate text-raster path. UIImage/PVR loader clamp settings are separate. Next: verify no texture-parameter mutator is called indirectly by the NSString drawing/Texture draw path; then close actual font baseline/line-height limits and remaining lifecycle details.

## IntroductionText CGSize conversion and Texture dimension checkpoint — 2026-12-09

Technical note: docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 7fc52af416e4b8152ed5088d03b64925766a3c90 and  a586fb18661bf73d0fe448587ede3092affa1790.

Confirmed:
- NSString.sizeWithFont CGSize width/height are converted to unsigned integers using ARM VCVT.U32.F32, i.e. truncation toward zero, not rounding to nearest. ARMv7 conversion sites: 0xBA54–0xBA68 (width) and 0xBA8C–0xBAA8 (height). ARMv6 matching VFP instructions remain raw words around 0xC384–0xC390 and 0xC3B4–0xC3F4; the surrounding data flow matches.
- maxLineWidth and maxLineHeight are independent; logical measured width is maxLineWidth, logical measured height is lineCount × maxLineHeight. lineCount initializes to 1 before the first NSString line-range iteration and is incremented only when the consumed NSRange end is still less than NSString.length.
- Texture fields are not interchangeable: +0x2C/+0x30 are allocated POT backing width/height; +0x34 is lineCount converted to float; +0x38 is logical measured height (float); +0x40 is logical measured width (unsigned integer).
- Texture::draw(float,float) draws the backing bucket size from +0x2C/+0x30; IntroductionText centers the backing at 240 − +0x2C/2. Mode 1 separately centers each measured NSString line within that backing width. Earlier claims that +0x2C/+0x30 were logical dimensions are corrected and withdrawn.
- For a non-null empty NSString, there is no pre-loop zero-length exit and lineCount begins at one; exact empty-substring CGSize values remain UIKit-dependent. Zero-valued dimensions fall through the native bucket comparisons and select 32.

This remains reverse-engineering evidence, not a measured UIKit raster fixture. UIFont's actual glyph baseline/ascent/descent, Foundation's exact empty-string CGSize, and pathological negative/NaN values remain open.


## IntroductionText UIFont metric selector audit — 2026-12-09

Confirmed whole-Mach-O scan across both universal ARM slices: the text path uses systemFontOfSize: (ARMv6 absolute file offset 0xFBE54 / ARMv7 0x2E8E54), sizeWithFont: (0xFBE46 / 0x2E8E46), and drawAtPoint:withFont: (0xF8299 / 0x2E5299). No selector strings occur for ascender, descender, leading, lineHeight, capHeight, xHeight, baseline, fontDescriptor, or pointSize. The game obtains CGSize, converts it as documented, and supplies a CGPoint to drawAtPoint:withFont:; it does not read a numeric UIKit font metric. Native baseline derivation is closed as Open/owned by UIKit, not as a guessed constant. See docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit f7aa103f8e00bee155ce4abfdc0b2f5d98417814.

## Introduction.strings source structure — 2026-12-09

The actual plist was parsed from the materialized supplied resource. SHA-256 4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183; 5,915 bytes; 17 numeric keys. Every value contains CRLF only (no bare LF): 169 CRLF delimiters yield 186 delimiter-separated fragments, with 22 empty fragments and 11 fragments consisting of exactly two spaces. Per-key counts and evidence classification are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 67f850278be9aced115be045871c10c430da8293.

This describes source plist bytes only. The native loader splits through NSString lineRangeForRange:/substringWithRange:. Whether target iOS Foundation enumerates every CRLF/empty fragment exactly as a simple split is the next bounded question; do not convert the delimiter census directly into a claimed texture count or rendered-line count.

## IntroductionText Foundation line-range checkpoint — 2026-12-09

Apple's NSString documentation says lineRangeForRange: returns complete line ranges including line-termination characters, with CRLF preferred as a single longest terminator (Apple docs URLs and Corelibs comparison are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md). The actual plist's 17 strings contain only CRLF; a Swift Foundation 6.2 probe gives exactly 186 ranges, including 22 CRLF-only blank paragraph ranges and 11 two-space-only ranges, and consumes every string exactly.

Native loadText calls lineRangeForRange: at V7 0x7D5F8 / V6 0x7EE80, substringWithRange: at 0x7D624 / 0x7EEAC, and vector push at 0x7D644 / 0x7EECC. Cursor advances to range end and is compared to NSString.length only after the first extraction (V7 0x7D668–0x7D66C; V6 0x7EEF0–0x7EEF4). The next per-line createTextPtr is V7 0x7D768 / V6 0x7EFF0. Inference: the supplied 17 keys should generate 186 per-line Texture creation attempts in target iOS Foundation; this has not been captured on a device.

Important edge correction: a blank paragraph is returned as a CRLF-only substring, not an empty NSString. A truly empty localized string would still cause one initial range call/push because the loop compares cursor and length afterwards; the cursor remains zero and the loop terminates. The actual 17 plist values are nonempty.

## IntroductionText per-key scroll bounds — 2026-12-09

Each show(index) resets scroll offset +0x5C to 320 and step +0x60 to 1.0; the natural completion test uses current vector size N and strict offset < -21×(N+1), then latches +0x79 and commits isEnd/+0x7A on the next update. Using the source's per-key Foundation range counts, the expected line/texture count spans 5–19 per individual introduction. The longest is key8 (19 lines): threshold -420, 741 movement updates, 742 total calls including completion latch. The 186 total ranges belong to all 17 keys combined, not a single displayed introduction. See docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 8f3681095999c09db62d429526ad491700a35b51. The target-iOS 186 range count and per-key values remain inferred from Apple's NSString contract + Corelibs comparison rather than a live device capture.

## IntroductionText line extraction and scroll-cadence checkpoint — 2026-12-09

Apple's NSString contract includes line terminators in lineRangeForRange: and prefers CRLF as a single delimiter. Swift Foundation 6.2 enumeration of the actual 17-key Introduction.strings plist gives 186 ranges, 22 CRLF-only blank lines and 11 two-space-only lines; a nested pass over each outer substring returns exactly one inner range. Native loadText advances by range.location + range.length and compares cursor with NSString.length only after the first extraction. The target-iOS 186 count and Texture +0x34=1.0 per fragment remain inference (not device capture). Technical addresses/tables are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 031275170e5d7a8620fd0c1e6ac2cb26fa3063dd and a3e98f8703b7c66a474e4363e5d29dd53b2b204b.

Each individual show(index) loads only that key. The natural scroll bound is strict offset < -21×(N+1); show resets offset=320 and step=1. For the longest key8 (N=19), 741 movement updates cross the boundary and one further update commits +0x7A/isEnd; shortest key36 (N=5) takes 447+1. These are native update calls, not elapsed seconds. Per-key table: technical note commit 8f3681095999c09db62d429526ad491700a35b51.

## Native YAS Animation playback-mode checkpoint — 2026-12-09

Both ARM slices agree. Animation::play(int) (V7 0x78538 / V6 0x79D9C) returns if state +0x08==0; otherwise it stores mode at +0x10, sets playing +0x0C=1, resets current frame +0x48 and elapsed ticks +0x4C to zero, and sets state +0x08=3. isPlayEnd (V7 0x785B4 / V6 0x79E18) returns true exactly for state +0x08==5. stop() only clears playing +0x0C and does not create terminal state5. toEndFrame() sets current frame to frameCount-1, mode0, elapsed0 and state5.

Animation::update() (V7 0x786E8 / V6 0x79F4C) requires playing +0x0C and visible +0x14, returns if state5, increments elapsed +0x4C once per call, compares with current frame duration at the 12-byte descriptor array +0x5C, and advances/reset ticks when duration is reached. At end of frame list: mode0 sets last frame and state5; mode1 hides (+0x14=0), resets frame index0 and sets state5; mode2 resets frame index0 and remains active (loop). Thus stage caller's play(1) is one-shot/hide-at-end, not loop. All 5,269 supplied YAS frame records have duration1, so a reached Animation::update advances one frame in this corpus. Technical evidence: docs/YAS_FORMAT_NOTES.md, commit af4d14db7247d5d70369e5e2bba77248bea73567.

Next: verify process-3 first-frame visibility. updateStageAnimation calls play(1) on reaching phase4, then unconditionally calls Animation::update at its tail in the same process-3 update. The stage renderer later calls Animation::draw; inspect whether draw reads +0x48 current frame directly and whether any pre-update draw exists. Keep possible frame-0 skip as Open until proven.

## Process-3 stage YAS receiver and first-frame checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `e8326715ffc9d631ab7c99e21941f3e9e0ff3732`.

**Confirmed in ARMv7 and ARMv6:** the Game constructor creates the stage YAS `Animation` at `Game +0x4514` (constructor call V7 `0x32764`, V6 `0x33834`). `updateStageAnimation` and `drawStageAnimation` both pass this same receiver to Animation methods. Update receiver computation is V7 `0x170C8–0x170CC`, V6 `0x17C70–0x17C74`; draw receiver computation is V7 `0x3E180–0x3E184`, V6 `0x3F480–0x3F484`. The draw call is V7 `0x3E188`, V6 `0x3F488`. The previous `Game +0xA614` draw-receiver statement was an address error and is explicitly withdrawn. `+0xA614` is separately accessed as a scalar in `updateSelectableBase` (V7 entry/load/store `0xE5A8/0xE5BC/0xE630`; V6 `0xEEF4/0xEF08/0xEF7C`); its higher-level name remains unknown.

Because `play(1)` is followed by `Animation::update()` in the same process-3 method call, the all-duration-1 supplied YAS corpus consumes frame 0 before the same callback's subsequent draw. `Animation::draw` reads current +0x48 directly. Thus clips with F>1 first draw frame index 1 and expose F−1 frames; an F=1 clip is hidden by the mode-1 terminal branch before its first draw. This is a static render-path conclusion, not a target-device capture. The existing six-process-3-update A890 terminal delay and process1/RunStartScript release path are also confirmed; details remain in the YAS note.

**Active:** pair the actual Story map/stage index selection with the exact YAS resource loaded by the process-3 path, then extract each selected clip's frame count and texture references. Keep map section index, Story stage index, and selector/mode distinct.

**Open:** target-device visual confirmation, exact global drawView frequency, and any resource selection path not represented in the reduced archive.


## Story stage → YAS filename mapping checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b5d547751fe2fb6382d384457cc1175f27bc3fe6`.

**Confirmed in ARMv6 and ARMv7:** Story `startStoryGame` stores zero to Game +0xA7E0 (V7 0x3A444; V6 0x3B68C). Process-4 `updateMapView` loads that field, multiplies it by four, selects the same-index pointer from a ten-entry static filename table, then calls `yas::Animation::open(filename)` and `loadTexture`. ARMv7 table base 0x103968; ARMv6 base 0x105968. The entries are stage01.yas through stage10.yas in order, so zero-based Story stage index 0 → stage01.yas, index 1 → stage02.yas, … index9 → stage10.yas. For Story selector0 the corresponding map.dat section is one-based stage index + 1 (sections1–10); this must not be generalized to Free Map/special selector paths.

**Active:** parse the actual ten stageNN.yas members from the supplied archive and record each clip's frame count and texture references. Use the already-confirmed all-duration-1 corpus fact to calculate visible-frame counts after the immediate process-3 update. Keep one-frame clips explicitly separate (they are hidden before the first draw).

**Open:** target-device visual capture and actual per-clip runtime reachability for the Story stages blocked by map.dat mode3/control7-or11. This filename mapping is static binary/data evidence, not proof that the synchronous Story loader successfully reaches all ten sections.


## Story stage01 YAS clip census — first per-stage checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b888a50c6a87cd8e193f57c44d6dc434b5bb39bb`.

The exact ARM table maps Story stage index0 / map.dat section1 to `stage01.yas`. The English bundle member is 44,892 bytes, SHA-256 `60ee00a671dfd8f608f70730cda6740912457332b109500f5fe193aca166fb3d`. Its YAS header declares 119 frames, name table 64 bytes / 2 slots, texture table 25,280 bytes / 790 records, and frame data 19,516 bytes. The entire parser cursor ends exactly at file end `0xAF5C`.

Name slot0 is empty; slot1 is `stage01_01.png`. All 790 texture records use slot1, every record is referenced, and all 119 frames have duration1 and 39 ordered texture references each (4,641 total). Frame0 refs begin `[0, 1×38]`; frame1 begins `[2,3,4,5,6,0,1×33]`. With the native immediate process-3 update after play(1), the first rendered frame is index1; this stage can show at most 118 frames on that static path.

**Active:** parse stage02.yas (Story stage index1 / map.dat section2) and checkpoint its frame/texture census separately, then proceed one file at a time through stage10.yas.

**Open:** live device playback capture; Story stages whose map.dat sections hit the mode3/control7-or11 loader stall are not proven runtime reachable.


## Story stage02 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `7755ad9ca53fa3866abe3947dca5a651ae6c1d56`.

Story stage index1 / map.dat section2 maps to `stage02.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage02.yas`; size 59,244 bytes; SHA-256 `4f0df5ab810991a076d08d1710ada475d774ca0bb0cbcbd58f496cf3f1bef696`. Parser cursor ends exactly at `0xE76C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table33,920 bytes / 1,060 records; frame data25,228 bytes. Name slot0 empty, slot1 `stage02_01.png`; all texture records reference slot1. Each frame has duration1 and exactly51 refs (6,069 total); every record0..1059 is referenced. Frame0 ordered refs `[0,1×50]`; frame1 `[2,3,4,5,6,0,1×45]`. The immediate process-3 update consumes frame0, so first draw sees frame1 and this static path exposes118 frames.

**Active:** stage03.yas / Story index2 / map.dat section3. Continue one resource at a time and checkpoint each clip before proceeding.


## Story stage03 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b32e581b2ed07eaff68e75537f0bc18e7744fb3d`.

Story stage index2 / map.dat section3 selects `stage03.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage03.yas`; size42,500 bytes; SHA-256 `7cce8df5df0d459168df6cbc471056d607b9c1928e0baad969273e65f026cc33`. Parser cursor ends exactly at `0xA604`.

Header: 119 frames; name table64 bytes / 2 slots; texture table23,840 bytes / 745 records; frame data18,564 bytes. Name slot0 empty, slot1 `stage03_01.png`; all texture records reference slot1. Each frame has duration1 and exactly37 refs (4,403 total); all indices0..744 are used. Frame0 `[0,1×36]`; frame1 `[2,3,4,5,6,0,1×31]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** stage04.yas / Story index3 / map.dat section4. Continue one file at a time.


## Story stage04 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `53aafdb7e35b692b904643705209ef57a8d78dc1`.

Story stage index3 / map.dat section4 selects `stage04.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage04.yas`; size44,892 bytes; SHA-256 `e8bdc62b343818322097b4e9b5ae26235fbadd6838c957be6cc3312193777986`. Parser cursor ends exactly at `0xAF5C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table25,280 bytes / 790 records; frame data19,516 bytes. Name slot0 empty, slot1 `stage04_01.png`; all texture records reference slot1. Each frame has duration1 and exactly39 refs (4,641 total); every record0..789 is used. Frame0 `[0,1×38]`; frame1 `[2,3,4,5,6,0,1×33]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** compare stage04's complete ordered frame-reference stream and texture-record geometry with stage01 (same size/frame/ref counts). Do not infer identity from counts alone; if equivalence is confirmed, save that relation and then continue to stage05.


## Stage01 / stage04 YAS frame-topology comparison — 2026-12-09

Technical note: docs/YAS_FORMAT_NOTES.md, commit 55fd2e7111b3f61f54361c9375e84f9b9b8a97df.

Full record comparison confirms that stage01.yas and stage04.yas have identical 119-frame ordered reference streams: every corresponding frame has the same duration1 and exactly the same ordered 39 texture indices. All 790 record indices are referenced by both clips. This is stronger than matching counts; it is exact frame-reference topology equality.

The 790 32-byte texture records are not all identical: 330 differ and 460 are byte-identical. All record name-slot words +0..+3 match (slot1); bytes +24..+31 match in every record, including both unknown halfwords, three opaque bytes and modulation byte. Differences are confined to geometry fields within +4..+23: draw X/Y differ in 330 records; draw width240, draw height210; source X300, source Y210, source width240, source height210. +8/+10 are unchanged. Slot1 points to different external files: stage01_01.png vs stage04_01.png.

Confirmed: identical animation reference topology with stage-specific record geometry and resource name. Not inferred: same pixels, same appearance/theme, or file identity.

Active: stage05.yas / Story index4 / map.dat section5. Continue the per-file census and checkpoint each clip before proceeding.

## Story stage05 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `f6cd430a1ccf7258436dadabe82da1d46cfc8b4f`.

Story stage index4 / map.dat section5 selects `stage05.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage05.yas`; size32,932 bytes; SHA-256 `98171629553e4fd7309288be6a1f1ea83cfc57d74157cfb4013c28e26fe0cfae`. Parser cursor ends exactly at `0x80A4`.

Header: 119 frames; name table64 bytes / 2 slots; texture table18,080 bytes / 565 records; frame data14,756 bytes. Name slot0 empty, slot1 `stage05_01.png`; all texture records reference slot1. Each frame has duration1 and exactly29 refs (3,451 total); every record0..564 is used. Frame0 `[0,1×28]`; frame1 `[2,3,4,5,6,0,1×23]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** stage06.yas / Story index5 / map.dat section6. Continue the static byte census, but record separately that section6 is in the native sequential Story mode3/control7-or11 non-advancing loader loop. Successful YAS parsing does not prove process4 is reached at runtime.


## Story stage06 YAS clip census — static file only, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `db30df11e4486664596e0395e6f618507513759a`.

Story stage index5 / map.dat section6 statically selects `stage06.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage06.yas`; size52,068 bytes; SHA-256 `49375a01ef94349a168316f24137f93602f351b495e398e827aca10f59ec5e28`. Parser cursor ends exactly at `0xCB64`.

Header: 119 frames; name table64 bytes / 2 slots; texture table29,600 bytes / 925 records; frame data22,372 bytes. Name slot0 empty, slot1 `stage06_01.png`; all texture records reference slot1. Each frame has duration1 and exactly45 refs (5,355 total); every record0..924 is used. Frame0 `[0,1×44]`; frame1 `[2,3,4,5,6,0,1×39]`.

**Runtime remains blocked:** map.dat section6 belongs to the twelve sequential Story sections whose native mode3/control7-or11 prefix loop does not advance. stage06.yas parsing is confirmed static resource metadata only; it does not prove process4/process3 or any visible playback is reached. If reached, first draw would use frame1 and expose at most118 frames.

**Active:** stage07.yas / Story index6 / map.dat section7. Continue the static file census separately from runtime reachability.


## Story stage07 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `6ca2fae0387d71b61150bf117cb58094ef359272`.

Story stage index6 / map.dat section7 statically selects `stage07.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage07.yas`; size52,068 bytes; SHA-256 `473102498cdd09f90c9ea6a1e6b841736c66b28b7d79807546964787317e9929`. Parser cursor ends exactly at `0xCB64`.

Header: 119 frames; name table64 bytes / 2 slots; texture table29,600 bytes / 925 records; frame data22,372 bytes. Name slot0 empty, slot1 `stage07_01.png`; all texture records reference slot1. Each frame has duration1 and exactly45 refs (5,355 total); every record0..924 is used. Frame0 `[0,1×44]`; frame1 `[2,3,4,5,6,0,1×39]`.

**Runtime remains blocked:** map.dat section7 is in the native mode3/control7-or11 non-advancing sequential Story prefix loop. stage07.yas is parsed static metadata; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage08.yas / Story index7 / map.dat section8. Continue the static file census separately from runtime reachability.


## Story stage08 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b7b5c496fdf58129432b28bd3ce0b46992104d4b`.

Story stage index7 / map.dat section8 statically selects `stage08.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage08.yas`; size44,892 bytes; SHA-256 `e475609cd0ac1f0a1bd9349308626ed172220df1feb2f23270d692950f5f0e4d`. Parser cursor ends exactly at `0xAF5C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table25,280 bytes / 790 records; frame data19,516 bytes. Name slot0 empty, slot1 `stage08_01.png`; all texture records reference slot1. Each frame has duration1 and exactly39 refs (4,641 total); every record0..789 is used. Frame0 `[0,1×38]`; frame1 `[2,3,4,5,6,0,1×33]`.

**Runtime remains blocked:** map.dat section8 is within the native mode3/control7-or11 non-advancing sequential Story prefix loop. This is static YAS file metadata only; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage09.yas / Story index8 / map.dat section9. Continue the static file census separately from runtime reachability.


## Story stage09 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `ecb9120014c8e1086f47796dc9a6efe346064e11`.

Story stage index8 / map.dat section9 statically selects `stage09.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage09.yas`; size56,852 bytes; SHA-256 `3af20649b851cffbdeec88f8517440e541ae273af9d567a1b1018c7844cc89f3`. Parser cursor ends exactly at `0xDE14`.

Header: 119 frames; name table64 bytes / 2 slots; texture table32,480 bytes / 1,015 records; frame data24,276 bytes. Name slot0 empty, slot1 `stage09_01.png`; all texture records reference slot1. Each frame has duration1 and exactly49 refs (5,831 total); every record0..1014 is used. Frame0 `[0,1×48]`; frame1 `[2,3,4,5,6,0,1×43]`.

**Runtime remains blocked:** map.dat section9 is within the native mode3/control7-or11 non-advancing sequential Story prefix loop. This is static resource metadata only; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage10.yas / Story index9 / map.dat section10. This is the final Story stage; its result transition goes to process21/Congraturation rather than incrementing to another Story section.


## Complete Story stage01–stage10 YAS census — 2026-12-09

All ten names in the native Story YAS pointer table have now been matched to archive members and parsed with the repository's bounded YAS layout (32-byte header, name slots, 32-byte texture records, variable per-frame reference lists). Every parser cursor reached its exact declared file end; all frame texture indices are in bounds; all texture records in each file are referenced; all 1,190 frame descriptors have duration1.

| Story index | map.dat section | YAS file | Size (bytes) | Frames | Texture records | Refs/frame | Total refs | Name slot1 |
|---:|---:|---|---:|---:|---:|---:|---:|---|
| 0 | 1 | stage01.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage01_01.png |
| 1 | 2 | stage02.yas | 59,244 | 119 | 1,060 | 51 | 6,069 | stage02_01.png |
| 2 | 3 | stage03.yas | 42,500 | 119 | 745 | 37 | 4,403 | stage03_01.png |
| 3 | 4 | stage04.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage04_01.png |
| 4 | 5 | stage05.yas | 32,932 | 119 | 565 | 29 | 3,451 | stage05_01.png |
| 5 | 6 | stage06.yas | 52,068 | 119 | 925 | 45 | 5,355 | stage06_01.png |
| 6 | 7 | stage07.yas | 52,068 | 119 | 925 | 45 | 5,355 | stage07_01.png |
| 7 | 8 | stage08.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage08_01.png |
| 8 | 9 | stage09.yas | 56,852 | 119 | 1,015 | 49 | 5,831 | stage09_01.png |
| 9 | 10 | stage10.yas | 66,132 | 119 | 1,186 | 57 | 6,783 | stage10_01.png |
| **Total** | **1–10** | **10 files** | **496,472** | **1,190** | **8,791** | — | **51,170** | — |

The ten individual file SHA-256 values, parser section boundaries, first-frame reference lists and exact member paths are recorded in docs/YAS_FORMAT_NOTES.md. This table is the native filename-table order (zero-based Game +0xA7E0); section numbers are one-based map.dat positions.

**Runtime reachability is separate:** the native sequential Story map loader still stalls for map.dat sections6–9 (zero-based stage indices5–8) in its mode3/control7-or11 prefix loop. Thus stage06.yas–stage09.yas are confirmed valid static archive resources, but the normal sequential Story flow is not proven to reach their process-4/process-3 animation. Stages0–4 and final stage9 (stage10.yas) are outside that specific stall; this is static path/data analysis, not a live playthrough.

The process-3 animation uses one Animation object at Game +0x4514 for update and draw in both ARM slices. All supplied frame durations are1; stage path calls play(1) then update before draw. Therefore every 119-frame Story clip has the same upper-bound render result on that path: first draw frame1, then indices1..118 (118 frames); frame0 is consumed before draw. This remains a static rendering consequence, not a device capture.

**Active follow-up:** compare full ordered frame-reference streams and the texture-record geometry between stage clips. Stage01 and stage04 are already confirmed to have identical frame-reference topology but 330/790 geometric record differences. Do not generalize that relation to the other clips solely from matching frame/ref counts.


## Complete Story YAS frame-reference topology comparison — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `3f2b997144d59539f248477998b575df928356f3`.

Canonical topology comparison used every frame's signed duration byte, u32 reference count, and complete ordered u32 texture-index list. Exactly one multi-file equivalence class exists: stage01.yas, stage04.yas and stage08.yas share the same 119-frame ordered reference stream (39 refs/frame), canonical topology SHA-256 `eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9`. The other seven files all have unique topology hashes; the exact per-file hashes are recorded in the technical note.

Important negative result: stage06 and stage07 both have45 references in every frame, but they do **not** share the same frame topology. 72/119 frames differ and 719 individual reference positions differ; only47 frames match. Their texture tables each contain925 records, with419 byte-identical corresponding records and506 different. Name-slot index matches for all; differences include draw/source geometry, +8 unknown field on172 records, and modulation byte +31 on156. Details and mismatch frame ranges are in docs/YAS_FORMAT_NOTES.md.

For the stage01/04/08 topology family, all three pairwise comparisons show330 differing texture records (indices within the range35..684), while all 119 ordered frame-reference lists match exactly. More precise changed-index-set and three-way field comparisons are the next task. This relation proves same frame-reference topology, not same image pixels, visible theme, or file identity.

**Active:** compare the exact set of 330 changed texture-record indices across stage01/04/08, and field-by-field whether each geometry record follows the same transform/selection relation in all three. Keep source geometry fields numeric; do not infer a stage theme from matching topology.


## Stage01 / stage04 / stage08 exact shared geometry-index set — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `e6e46cf75b6b09deb9aa4efb8619c9ba1581efce`.

The identical-topology trio has the **same exact set of 330 changed texture-record indices** in every pairwise comparison; the other460/790 records are byte-identical across all three. At each changed index, all three full records are pairwise distinct. The changed-index set spans35..684 and its ascending-u32-LE SHA-256 is `2befaae527b9386177d56a29a280fe73d88e57e3b8c832533b8b4cb6bcef20eb`.

Three-way field summary across all790 indices:
- name slot +0, unknown +8/+10, unknown +24/+26, opaque +28..+30 and modulation +31 are unchanged across all three;
- draw X/Y (+4/+6) differ at all330 changed indices, and all three stage values are pairwise distinct at each one;
- draw width/height (+12/+14), source X/Y (+16/+18), and signed source width/height (+20/+22) have the exact three-way difference counts recorded in the technical note; some indices reuse a value between two stages and others have three distinct values.
All fields remain numeric signed/unsigned as parsed. No translation/scale/atlas transform formula is yet asserted.

**Active:** compare the actual signed coordinate/size values at the common330 indices across all three variants; test candidate relations using exact integer arithmetic, and record negative results as well. Keep source-width/height signs intact because they control flip behavior.


## Stage01 / stage04 / stage08 numeric texture geometry relations — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b159e6c4d5bbc0cf30de01c4f7743dc0270b57eb`.

For the shared 330 record indices:
- all three clips have `draw_width(+12) == signed_source_width(+20)` and `draw_height(+14) == signed_source_height(+22)`; all these source sizes are positive;
- `draw_y(+6) - source_y(+18)` is constant over all330 records per file: -51 (stage01), -45 (stage04), -46 (stage08);
- `draw_x - source_x` is not constant: 9 distinct values in stage01, 9 in stage04, 8 in stage08. A single global affine relation does not fit the x/y/size mappings across all changed indices;
- between stage variants, draw-size deltas equal corresponding source-size deltas at all330 indices, but draw-coordinate deltas never equal source-coordinate deltas at the same indices.

The unchanged 460 texture records are byte-identical across the three files and contain all observed negative source-size flip records and draw/source size exceptions: 20 negative widths, 20 negative heights; 30 width-equality exceptions and38 height-equality exceptions. Exact common index sets are enumerated in the YAS note. The changed330 have no negative source-size entries.

**Active:** verify how Animation::draw consumes draw X/Y/size and signed source rect/flip fields in ARMv6/ARMv7. Trace from YAS record lookup through coordinate conversion/vertex/UV setup to the texture draw call. Use raw instructions; do not infer coordinate system or pivot from values alone.


## YAS callback binding checkpoint — Game constructor targets — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit c7e2fe6124ec63b410d6fff547d6aec56185433b.

The Game constructor assigns five CGRect callback members directly. Four use Game::inViewRect at V7 0x4B1AC / V6 0x4C4CC; the fifth (AttackAnimationList +0x1C) uses a distinct method pointer and is not yet resolved. Game::inViewRange builds the expanded 480×320 logical-view rectangle after toLocalPoint and calls CGRectContainsPoint. Exact destination offsets, paired assignment PCs, literal pointer tables and remaining unknowns are in docs/YAS_FORMAT_NOTES.md.

**Next:** resolve the different member function bound to AttackAnimationList +0x1C from its constructor constant-data pair (ARMv7 data VA 0x103BC0; cross-check corresponding ARMv6 data), then inspect the target predicate. Preserve the distinction from the four inViewRect callbacks.


## AttackAnimationList callback target checkpoint — 2026-12-10

ARMv7 confirms that the fifth Game-bound callback is not an in-view predicate. Its constructor member-pointer pair `{0xD2E4,0xD2E8}` resolves through the generic Boost member-call shim to `Scene::Base::connected()` (ARMv7 0xD2E4, `bx lr`) with a +0x6974 this-adjustment. The adjusted Game pointer remains in r0, so the `bool` callback returns truthy without reading its CGRect. The AttackAnimationList child animations therefore pass this callback's draw predicate in ARMv7.

ARMv6 has the same generic Boost member-call mechanics and a no-op `Scene::Base::connected()` stub at 0xDC1C, but the constructor's load at 0x33FA4 currently resolves to code address 0x343A4 rather than its apparent matching constant-data pair. ARMv6 target/result stays Open pending raw Mach-O/mapping-symbol reconciliation. Technical details are in docs/YAS_FORMAT_NOTES.md, commit dacd7f0db7776a0f389fe1122c1c70f2859c432b.

**Next:** resolve the ARMv6 constructor's bound member pointer and establish whether the AttackAnimationList callback is likewise truthy or differs. Do not infer it from the ARMv7 slice.

## ARMv6 candidate AttackAnimationList member-pointer pair — 2026-12-10

The extracted ARMv6 thin Mach-O has a static __DATA,__const pair {0xDC1C,0xDC20} at VA 0x105BC0. Its first word is the ARMv6 Scene::Base::connected() stub at 0xDC1C and its second word is Scene::Base::connectFailed() at 0xDC20; four preceding pairs at 0x1059A0..0x1059B8 are {0x4C4CC,0}. This makes 0x105BC0 a candidate fifth Game callback PMF table entry, not a proven constructor operand.

The actual constructor sequence remains contradictory: 0x33FA4 LDR literal reads VA 0x343A4, raw word 0x0AFFFF1D; 0x33FB0 adds PC and 0x33FB8 performs LDM before boost::bind at 0x33FC8. The calculated sequence does not point to 0x105BC0. The earlier direct inspection of FAT container offsets was corrected by extracting ARMv6 slice at file offset 0x1000; this corrected mapping still confirms the mismatch. Keep ARMv6 callback execution Open.

**Next:** inspect all load commands, symbol/relocation tables and any indirect writes/aliases to the constructor code slot; explain whether that bind path is conditionally skipped or uses a non-obvious target resolution. Preserve the ARMv7 proof separately.

## ARMv6 callback constructor metadata checkpoint — 2026-12-10

The candidate static AttackAnimationList member-pointer pair {0xDC1C,0xDC20} at __DATA,__const VA 0x105BC0 is confirmed, but no direct constructor xref is proven. The ARMv6 Game constructor's LDR at 0x33FA4 resolves to 0x343A4 (word 0x0AFFFF1D), so the following ADD/LDM does not point to the candidate pair. A complete Mach-O metadata check found no LC_DYLD_INFO rebase stream, no local relocations, no text-section relocations, cryptid=0, and no external relocation entry in the constructor code range. This excludes those ordinary fixup mechanisms as explanations; it does not explain the discrepancy. Keep ARMv6 behavior Open. See docs/YAS_FORMAT_NOTES.md, commit 92364710ab8dc06ffb6d13307ab9172a112377e0.

**Next:** trace ItemEffect +0x38 owner-to-child callback propagation, then Cannon target-vector member offset. Do not pause after the next checkpoint.

## ItemEffect range callback propagation checkpoint — 2026-12-10

The Game-bound ItemEffect callback at +0x38 is copied to the currently selected child YAS Animation's +0xB8 by ItemEffect::play(int,int), before setVisible(true) and play(). This is confirmed in ARMv7 (entry 0x9B228; read/copy/setRange 0x9B334/0x9B36C/0x9B384) and ARMv6 (entry 0x9CC58; 0x9CD64/0x9CD9C/0x9CDB4). The child is looked up in ItemEffect's map at +0x8C by the first argument and accessed at map value +4.

playShield() first requires ItemEffect +0x60 positions nonempty, then calls the generic routine with (key11,mode2): V7 0x9B5E4–0x9B5F4; V6 0x9D014–0x9D024. playHold() gates on +0x54 and passes (key10,mode2): V7 0x9B614–0x9B624; V6 0x9D044–0x9D054. Three more explicit wrappers share the callback path: TeleportOut (key13/mode1), TeleportMove (key12/mode2), TeleportIn (key6/mode1). Full details and paired callsites are in docs/YAS_FORMAT_NOTES.md, commit 938804db019a5d0e982f0bd809960483e5faad2f.

**Next:** resolve CannonAnimation::playTargetAnimation target-vector member offset in both ARM slices; then inventory any remaining generic ItemEffect map-key callers where they add a distinct producer/use case.


## CannonAnimation target/hit vector offset checkpoint — 2026-12-10

playTargetAnimation reads the CannonAnimation +0x268 Vector2 list in both ARM slices (V7 entry 0xD7760; V6 0xD94AC). It installs callback +0x27C on the first child Animation +0x04 and passes +0x268 to setPositions before play(1). playHitAnimation uses the same vector +0x268 on child +0x194/+404; shot uses the separate vector +0x25C on child +0xCC/+204. The constructor zeroes two vector triples at +0x25C/+0x260/+0x264 and +0x268/+0x26C/+0x270. The +0x268 producer is not yet located. Full paired addresses are in docs/YAS_FORMAT_NOTES.md, commit 05432538194cf89cb570a7e176699f67eb7fec80.

**Next:** trace writes/copy assignments to CannonAnimation +0x268 and +0x25C, identify their producers/callers, and compare target/hit vs shot data. Preserve coordinate values and ordering numerically.

## CannonAnimation vector producer checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, producer commit c795d846366a20263e7dac8612eebd438abab633 (verified as main HEAD at checkpoint time).

**Confirmed in ARMv7 and ARMv6:** Scene::Game::turnEndBombard() (V7 0x1D0A8 / V6 0x1DD3C) produces paired source/target coordinate lists for the first Game-owned CannonAnimation at Game +0x48D4. It scans the 100 BASE_DATA records. For type +0x00 == 4, the per-record +0x24 counter is incremented; when its incremented value is positive, it resets the counter, calls GetBombardTarget(baseIndex), stores the result in source BASE_DATA +0x28 and appends coordinates only if the target is not -1. Source and target positions are read from BASE_DATA +0x84 and appended to two local Vector2 vectors in matching order.

The local source vector is assigned to Game +0x4B30 = CannonAnimation +0x25C (V7 0x1D23C; V6 0x1DED0). The target vector is assigned to Game +0x4B3C = CannonAnimation +0x268 (V7 0x1D250; V6 0x1DEE4). The routine then calls CannonAnimation::play() (V7 0x1D258; V6 0x1DEEC) and sets Game +0xA804. Thus +0x25C is the ordered bombard-source position list and +0x268 is the paired selected-target position list for this producer. The same +0x268 consumer is already proven by playTargetAnimation/playHitAnimation; +0x25C feeds playShotAnimation. No coordinate-space transform is inferred yet.

**Open:** exhaustive writes/assignments to both vectors; whether other CannonAnimation instances receive their own vector pairs; the exact transform between BASE_DATA +0x84 and the child YAS screen positions; and the full producer/caller set beyond turnEndBombard.

This historical checkpoint quoted the then-current approximately 70% estimate; that unapproved snapshot is superseded by the current research-coverage assessment at the top of this file. This producer checkpoint does not indicate playable-port completion.


## CannonAnimation producer/owner map checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, latest producer commit d7a1fb937dbae35a79dcabbc10805d4600257d7c.

Three distinct CannonAnimation instances and their confirmed runtime producer families are now identified in ARMv6 and ARMv7:

1. First Game-owned instance at Game +0x48D4. Game::turnEndBombard (V7 0x1D0A8 / V6 0x1DD3C) provides paired source/target BASE_DATA +0x84 vectors at object +0x25C/+0x268, selects mode0, plays the animation, and sets Game +0xA804. It appends both entries only for a valid GetBombardTarget result, preserving paired order.
2. Second Game-owned instance at Game +0x4B68. Script::playLava (V7 0x728BC / V6 0x740E8) assigns two one-element calculated Vector2 lists to +0x25C/+0x268, selects mode1, calls CannonAnimation::play, and sets Game +0xA805. Shot consumes +0x25C and its completion chains to hit using +0x268. The vectors are calculated locally from command args; do not relabel them source/target.
3. Script-owned instance at Script +0x888 (absolute Game +0x88C when Script is embedded at Game +0x04). Script::playCannonEffect (V7 0x72460 / V6 0x73C88) finds a matching BASE_DATA matrix point from args minus one, reads its position +0x84/+0x88, assigns a one-element list only to +0x268, selects mode2 and calls CannonAnimation::play. The separate draw wrapper drawCannonEffect (V7 0x70EE4 / V6 0x72710) draws this object unless Script +0xB14 is nonzero.

CannonAnimation::play dispatcher (V7 0xD7AF4 / V6 0xD9840) confirms +0x278 mode0=target, 1=shot, 2=hit. Game-owned instance #2 is updated through Game::updateLavaAnimation, gated by Game +0xA805; its child-completion byte aliases Game +0x4DF4. The Game draw path has separate calls for the Game-owned animation instances, while Script's draw wrapper is independent.

**Open:** exhaustive owner-specific writer/copy census beyond these three confirmed producer families; exact coordinate conversions and selector-specific Vector2 formulas inside playLava; fallback-coordinate semantics in playCannonEffect; and all caller/resource cases that reach these functions. Matching raw +0x25C/+0x268 displacements in Event::Map, AttackAnimation or Scene::Config are other object types and are not CannonAnimation writes.

This historical checkpoint quoted the then-current approximately 70% estimate; that unapproved snapshot is superseded by the current research-coverage assessment at the top of this file. This is a YAS animation producer/owner clarification, not a playable-port milestone.


## CannonAnimation local coordinate input checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 8a6355b3df38d7e6a74ec085b14013ca4f211e6f.

**Confirmed, ARMv7/ARMv6:** Script::playLava(int,int) stores both arguments and scans the 100 BASE_DATA records in 0xB4-byte steps. Argument 1 minus one is compared with BASE_DATA +0x7C; argument 2 minus one with +0x80. On a match, it loads the record position at +0x84/+0x88. After the scan, the same arguments are also compared against numeric selectors 1,3,4,5,7 and select additional literal/local Vector2 components. Thus the inputs participate both in matrix-coordinate matching and in a later numeric point-construction branch. Their UI/coordinate-space labels are still Open.

Paired ARMv7/ARMv6 comparison addresses and the local vector stack fields are in docs/YAS_FORMAT_NOTES.md. ARMv6 VFP instructions are emitted as raw .long in the current llvm disassembly; the branch/compare/copy structure matches V7, but exact VFP arithmetic needs raw opcode decoding rather than assuming it.

**Next:** decode the VFP words in the ARMv6 playLava path and literal float constants in both slices, reconstruct exact first/second local Vector2 formulas for every branch (arg1==1 and arg2==1/3/4/5/7), then perform the same coordinate/fallback analysis for Script::playCannonEffect unmatched BASE_DATA inputs. Keep values raw until the coordinate transform is proven.


## CannonAnimation exact coordinate formula checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, latest fact commit dc50647703a4711f7dfa46f89c74399d46476bbb.

**Confirmed, ARMv7/ARMv6 — Script::playLava:**
- The first one-element vector (+0x25C) is BASE_DATA position (+0x84,+0x88) transformed to (x+80.0f,y+64.0f) when the matrix pair matches. If no BASE_DATA match is found, the VFP fallback inputs produce (160.0f,64.0f).
- The second one-element vector (+0x268) starts as (0,0). It is replaced only for exact argument pairs (1,1)→(344,264), (3,3)→(664,552), (5,4)→(984,696), (7,5)→(1304,840); every other pair leaves (0,0).
- ARMv7 float literal pool and VFP arithmetic PCs and ARMv6 matching literal values/raw VFP words are recorded in the YAS note. These results remain numeric vectors; no coordinate-frame or visual labels are assigned.

**Confirmed, ARMv7/ARMv6 — Script::playCannonEffect:**
- It initializes local point words at stack +0x50/+0x54 to zero.
- It searches BASE_DATA for (arg1-1,arg2-1) against +0x7C/+0x80. On a match, it copies the selected BASE_DATA +0x84/+0x88 into the local point.
- On no match the zero initialization is retained; the function still creates a one-element Vector2, assigns Script CannonAnimation +0x268, selects mode2 and calls CannonAnimation::play.
- Exact paired PCs are in docs/YAS_FORMAT_NOTES.md.

**Open:** screen/world/YAS coordinate conversion, meaning of the point tables beyond numeric behavior, and whether event callers always supply matching BASE_DATA points.

Next: map exact event-script call inputs and corpus uses for effect selectors10/16, then trace how the resulting Game-owned/Script-owned Cannon instances are updated and drawn, including gating bytes +0xA804/+0xA805/+0xB14.


## Event-command caller contract for CannonAnimation — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 0d3255465014a2fa0c28d3c7b9bf92df914c83ce.

**Confirmed, ARMv7/ARMv6:** opcode18 Script::effectScript reads selector as signed byte +2, placement mode as signed byte +4, and passes unsigned bytes +5/+6 as the two integer arguments for selector10 and selector16 only when mode +4 is exactly zero. Selector10 calls Script::playCannonEffect (V7 0x72F1C / V6 0x74758); selector16 calls Script::playLava (V7 0x72FE8 / V6 0x74824). The call setups reload the two bytes unchanged into r1/r2. Mode1 exits; mode2 has its separate selector-11 path.

The producer callees then independently compare those values minus one with BASE_DATA +0x7C/+0x80. Do not subtract one in the event parser/caller layer. The optional wait flag remains byte +10 and is evaluated after the effect-specific call.

**Next:** census actual opcode18 nested command strings for selector10 and selector16 from the 66 terminating DAT sections. Preserve per-pack/per-section counts, unique raw (+5,+6) pairs, and map each pair to the actual section's BASE_DATA matrix table to establish whether callee matching succeeds or takes its numeric fallback. Then trace the three owners' update/draw gates and flag writers/readers.


## Real Cannon event payload census and BASE_DATA match checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, producer/data commit 5ba438749a676100377442eee5d55fb8bfc3f02a (verified as main HEAD).

**Confirmed:** all 66 terminating sections across map.dat, trial_map.dat, tgs2009_map.dat and freemap.dat were scanned for opcode18 selector10/16, mode0 commands.
- selector10 / playCannonEffect: zero real commands in the supplied event corpus.
- selector16 / playLava: exactly four commands, all in freemap.dat section28, zero-based event descriptor5 (type4), nested command indices5,12,20,27.
- Raw byte pairs are (1,1), (3,3), (5,4), (7,5), exactly covering all four literal branches in the playLava +0x268 table. No other selector10/16 commands appear.
- The four lookups resolve to BASE_DATA indices 0,22,34,46 in section28. Their +0x84/+0x88 positions are (240,160), (560,448), (880,592), (1200,736). After playLava's (+80,+64) transform, +0x25C values are (320,224), (640,512), (960,656), (1280,800); the paired +0x268 literals are (344,264), (664,552), (984,696), (1304,840). Every pair differs by numeric delta (+24,+40).
- BASE_DATA index34 is empty (type -1), yet its matrix coordinates still match and playLava accepts its +0x84/+0x88. The native scan compares +0x7C/+0x80 but does not check the base-type word for occupancy. The port must not add such a filter.
- Therefore all four observed playLava strings take the matching BASE_DATA path; none takes its (160,64) first-vector no-match fallback. The playCannonEffect matched and zero-fallback paths are code-confirmed but have no actual nested event command example in this corpus.
- Four input pack SHA-256 values, raw command strings, full descriptor and matched 14-byte BASE_DATA rows are recorded in docs/YAS_FORMAT_NOTES.md.

**Next:** map exact update/draw paths for all three CannonAnimation owners and audit the writer/reader sites for Game +0xA804, Game +0xA805 and Script +0xB14. Preserve each owner and gating byte separately.


## CannonAnimation update/draw lifecycle checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 2e472b6ae555ecee25b1221ffaccc4960bc9298a.

**Confirmed, ARMv7/ARMv6 — first Game Cannon at Game +0x48D4:**
- Updated from Scene::Game::BombardFunc (V7 0x1BE44 / V6 0x1CABC), normal Cannon path calls update at V7 0x1BEE0 / V6 0x1CB58 when Game +0xA804 is set. A distinct stage-index-39 branch exists and must not be collapsed into the normal path.
- Drawn in Game::DrawGamePlay only when Game +0xA804 is nonzero (V7 draw 0x3DED8 / V6 0x3F1C4).
- BombardFunc checks first Cannon +0x28C at Game +0x4B60 and its cleanup path clears +0xA804 after clearing BASE_DATA +0x28 target markers.

**Confirmed — second Game Cannon at Game +0x4B68:**
- Updated by updateLavaAnimation (V7 entry 0x16364, call 0x16388; V6 0x16E98, call 0x16EBC) only when Game +0xA805 is nonzero.
- After update, checks second Cannon +0x28C at Game +0x4DF4 and clears +0xA805 when nonzero.
- Drawn in DrawGamePlay only when +0xA805 is nonzero (V7 draw 0x3DEF4 / V6 0x3F1E0).
- updateGamePlay calls BombardFunc then updateLavaAnimation (V7 0x30DDC/0x30DE4; V6 0x31E0C/0x31E14).

**Confirmed — Script Cannon at Script +0x888:**
- Script::EffectFunc (V7 0x733A8 / V6 0x74BF0) checks Script +0xB14 first. If zero, calls CannonAnimation::update at V7 0x733C8 / V6 0x74C10. This update occurs before EffectFunc tests Script +0x110 ==18 for its separate base/cursor effect handling.
- EventCtrl calls EffectFunc (V7 0x73C3C / V6 0x75480).
- drawCannonEffect (V7 0x70EE4 / V6 0x72710) uses the same +0xB14 gate and calls draw on Script +0x888 only when zero (V7 0x70F00 / V6 0x7272C). DrawGamePlay calls this wrapper (V7 0x3DF28 / V6 0x3F214).

The direct owner-specific update calls are exactly three, and direct draw calls exactly three, in the retained ARMv7/ARMv6 slices; their complete tables and paired addresses are in docs/YAS_FORMAT_NOTES.md. This keeps +0xA804, +0xA805 and +0xB14 separate.

**Open:** exhaustive initialization/write sites for these three flags, exact writers of each CannonAnimation +0x28C completion byte, and any exceptional path beyond the direct update/draw calls.


## CannonAnimation +0x28C completion lifecycle — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit ff07a40d39b50149e051026ec38ce4f317af00a6.

**Confirmed, ARMv7/ARMv6:**
- CannonAnimation constructor initializes object +0x28C to 1 (V7 0xD7724; V6 0xD9470).
- CannonAnimation::play clears +0x28C to 0 and resets +0x290 (V7 0xD7B30; V6 0xD987C), then dispatches the selected mode (target/shot/hit).
- Only final updateHitAnimation completion sets +0x28C back to 1 (V7 0xD7534; V6 0xD9280), after isPlayEnd() on the third child Animation at owner +0x194, before close().
- Target completion chains target→shot; shot completion chains shot→hit. These transitions do not themselves write +0x28C. The final hit child sets the completed byte for all modes.
- CannonAnimation::update short-circuits when +0x28C is nonzero (entry V7 0xD7BC0; V6 0xD990C). draw() const likewise short-circuits (V7 0xD75A4; V6 0xD92F0).
- Exhaustive direct access list in each slice is constructor store, play reset, final hit-completion store, update load, draw load; no other direct CannonAnimation +0x28C accesses found.

This confirms +0x28C is the common object-local completion/inactive byte, distinct from Game +0xA804/+0xA805 owner presentation/update flags and Script +0xB14 update/draw suppression. The same completion function runs against whichever CannonAnimation object instance is being updated.

**Next:** finish complete owner-gate provenance for Game +0xA804, Game +0xA805 and Script +0xB14. Preserve each pointer base; establish constructor/start/reload initialization, suspend-save persistence, writers/clearers and readers in both ARM slices. In particular determine whether Script +0xB14 has any writer or is only read.


## Script Cannon +0xB14 alias correction — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 9efc2182c6c10c847cf5065ce71e1137e99f5ff8.

**Confirmed:** Script::drawCannonEffect and Script::EffectFunc read Script +0xB14, but this is not a separate Script boolean. The Script-owned CannonAnimation begins at Script +0x888 and its own completion byte is +0x28C, so 0x888 + 0x28C = 0xB14 exactly. ARMv7 reads: EffectFunc 0x733B0, draw wrapper 0x70EEC. ARMv6 reads: EffectFunc 0x74BF8, draw wrapper 0x72718.

The alias has the already proven CannonAnimation lifecycle: its constructor stores +0x28C=1 (V7 0xD7724 / V6 0xD9470); CannonAnimation::play clears it to0 (V7 0xD7B30 / V6 0xD987C); final hit child completion sets it back to1 (V7 0xD7534 / V6 0xD9280). EffectFunc's pre-check and CannonAnimation::update's internal guard read the same storage; drawCannonEffect's wrapper and CannonAnimation::draw likewise read the same byte. There is no independent Script +0xB14 writer to find.

**Open:** owner-level Game +0xA804 and Game +0xA805 initialization, store, suspend persistence and restore. GameSceneInit has been found to clear both; +0xA804 is separately serialized/restored, while the +0xA805 save path still requires exact verification.

The handoff now removes +0xB14 from independent gate writer work and keeps the address alias as a layout invariant.


## Game Cannon owner-gate initialization and A804 suspend checkpoint — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 3952f95f42cf26b8c499abd0f3d09ecec1d6a31d.

**Confirmed, ARMv7/ARMv6:**
- Game::GameSceneInit (V7 entry 0x38034; V6 0x391A0) explicitly clears adjacent Game owner flags:
  - Game +0xA804: V7 0x380DC; V6 0x39250.
  - Game +0xA805: V7 0x380EC; V6 0x39244.
  V6 derives A805 as the A804 literal offset +1; these are separate stores.
- A804 is explicitly serialized by suspendSave: V7 reads at 0x2BF4C and pushes at 0x2BF60; V6 literal 0x2D848 resolves to 0xA804, read 0x2CE90 and push 0x2CEA0.
- suspendLoad restores A804 through a nonzero→1 / zero→0 normalization: V7 saved-value test at 0x38B88–0x38B90, byte store 0x38B94; V6 at 0x39D50–0x39D5C, byte store 0x39D64. This is the first Game Cannon owner gate, distinct from CannonAnimation +0x28C.
- A805 direct current paths: GameSceneInit clear above; Script::playLava sets1 (V7 0x72B78 / V6 0x743A4); updateLavaAnimation reads gate (V7 0x16370 / V6 0x16EA8), updates second Game Cannon, then clears it when second Cannon +0x28C/Game +0x4DF4 is nonzero (V7 0x1639C / V6 0x16ED0). DrawGamePlay gate reads at V7 0x3DEE0 / V6 0x3F1CC.

**Open:** no direct A805 push/load pair analogous to A804 was found in the scalar suspend sequence examined so far. This is not yet a proof of absence from a bulk-copied block or indirect snapshot. Continue reconciling full suspend payload ranges and Game constructor initialization before claiming A805 is not persisted.


## Game +0xA804 exact suspend-vector element index — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 09095c00e1f988cabbe2f90ef85e656479b28336.

**Confirmed, ARMv7/ARMv6:** the Game +0xA804 byte is suspend scalar-vector element 15 (zero-based), i.e. the 16th int at byte offset 0x3C.
- The stack-backed vector object is at sp +19712 +156 in both suspendSave slices. reserve occurs first (V7 0x2BD90, V6 0x2CCCC) and does not change size.
- ARMv7 has exactly 15 preceding push_back calls in order: 0x2BDB0, 0x2BDD0, 0x2BDE8, 0x2BE00, 0x2BE18, 0x2BE30, 0x2BE48, 0x2BE60, 0x2BE78, 0x2BE90, 0x2BEA8, 0x2BECC, 0x2BF0C, 0x2BF24, 0x2BF38. A804 byte is loaded at0x2BF4C and pushed at0x2BF60, element15.
- ARMv6 has exactly 15 preceding push_back calls: 0x2CCF0, 0x2CD10, 0x2CD28, 0x2CD40, 0x2CD58, 0x2CD70, 0x2CD88, 0x2CDA0, 0x2CDB8, 0x2CDD0, 0x2CDE8, 0x2CE0C, 0x2CE4C, 0x2CE64, 0x2CE78. A804 byte is loaded at0x2CE90 and pushed at0x2CEA0, element15.
- suspendLoad reads the corresponding saved word from its scalar-vector cursor at V7 0x38B80–0x38B88 / V6 0x39D48–0x39D50, normalizes nonzero to1, and restores A804 at V7 0x38B94 / V6 0x39D64.

The next audit is A805 persistence and process-specific GameSceneInit ordering after restore; do not assume A805 shares A804's vector element.


## A804 suspend restore versus GameSceneInit process branches — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 56de9a691ec920d3134647b17152e1d4218de851.

**Confirmed, ARMv7/ARMv6:** the saved Game +0xA804 byte is restored before the saved process switch. Within suspendLoad there are exactly three calls to GameSceneInit in each slice; all three occur after A804 is restored and reset both A804 and A805 to zero:
- Saved process0: GameStart(false) then GameSceneInit (V7 0x393D8/0x393E0; V6 0x3A5A8/0x3A5B0), then process0/IntroductionText.
- Saved process2,3,4: GameStart(false) then GameSceneInit (V7 0x39418/0x39420; V6 0x3A5E8/0x3A5F0), then process2.
- Saved process1 only when nonzero-selector stage-mask gate fails after RunStartScript: GameStart(false) then GameSceneInit (V7 0x394F8/0x39500; V6 0x3A6C8/0x3A6D0), then process2.

Branches without a later GameSceneInit preserve the restored A804: process1 selector0/pass-mask success; process5/6; generic process7–9/12–17; process18 Result special. Other result/end-game branches do not call GameSceneInit inside suspendLoad. This is post-restore behavior: the three GameSceneInit branches deliberately clear A804/A805 after the snapshot byte was restored.

**Next:** finish A805 suspend serialization/omission with all scalar push and bulk-copy source-range evidence; don't infer omission from missing direct push alone.


## Game +0xA805 — first suspend-save source-range exclusions — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit ce104f4bc7f36829f22d445d540e2ca056a285ee.

**Confirmed in ARMv7 and ARMv6:**
- The first Game suspend bulk copy is Game +0x5700 for 0x4650 bytes (exclusive end +0x9D50): calls V7 0x2BC64 / V6 0x2CBA4. V7 loads length 0x4650 directly; V6 reads the same literal value from 0x2D82C.
- The second bulk copy is Game +0x9D50 for 0x690 bytes (exclusive end +0xA3E0): V7 0x2BC8C / V6 0x2CBCC. Neither early bulk copy reaches Game +0xA805.
- The adjacent scalar vector pushes Game +0xA804 as element15, then reads the two words at +0xA808/+0xA80C. It does not read the intervening byte +0xA805.
- The next copied fields begin at +0xA810 (4 bools) and +0xA814 (5 ints); neither copy range includes +0xA805. Paired calls: bool copy V7 0x2BFD8/V6 0x2CF18; int[5] V7 0x2BFF0/V6 0x2CF30.

**Open:** these source ranges and the adjacent scalar block exclude A805, but the complete suspendSave vector/range inventory, other payload blocks, and Game constructor initialization still need proof before saying that A805 is not saved or that its pre-GameSceneInit initial value is unspecified.

### Additional A805 check — suspend override-map vector

Technical note: docs/YAS_FORMAT_NOTES.md, commit 6248110c10924b59fcbe14837e1a45b1d0a7b193.

**Confirmed, ARMv7/ARMv6:** the last Game-owned vector appended by suspendSave is returned by getSuspendOverrideMapData (V7 0x18884 / V6 0x194B4), called at V7 0x2C6EC / V6 0x2D62C and appended at V7 0x2C724 / V6 0x2D664. It iterates only the two OverrideMapChip vectors at Game +0xA3E0 and +0xA3EC. The matching setSuspendOverrideMapData (V7 0x36C2C / V6 0x37D40; suspendLoad callers V7 0x38350 / V6 0x3A4F0) restores those same two containers. This is not a copy of the Game +0xA800 flag region and does not include A805.

Other vectors appended in this part come from Script, Result and EventText getters; no direct Game +0xA805 source has appeared in those paths.

**Open:** final constructor/write-range proof and complete scalar/array cursor audit before concluding that A805 is omitted from the entire suspend payload.

### Game constructor omission of A804/A805 — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 9954a4bd16021b5ea3f85cfc1bfd0132c91ed5df.

**Confirmed in ARMv7 and ARMv6:** Game::GameC2 (V7 0x32400 / V6 0x334D0) has no direct reference to Game +0xA804 or +0xA805, no GameSceneInit call and no whole-object memset/memcpy covering that A800 area. Its two generic fills near the A800 region are exactly [Game+0xA830, Game+0xA844) filled with -1 (V7 0x33960 / V6 0x34A4C) and [Game+0xA854, Game+0xA87C) filled with 0 (V7 0x3393C / V6 0x34A28). Neither range includes A804/A805.

Therefore the Game constructor does not guarantee initial zero for either owner byte. The first explicit zero stores identified are in GameSceneInit: A804 V7 0x380DC / V6 0x39250; A805 V7 0x380EC / V6 0x39244. Do not initialize these bytes to zero in a constructor-only portable model unless the GameSceneInit phase has also occurred.

**Open:** final suspendLoad-side scalar/array cursor proof and global reconciliation of every outer payload block before declaring A805 omitted from suspend serialization.

## Game +0xA805 — complete suspend omission and constructor initialization result — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit f07954d66fdc9c872aa638f57f886f9559efa0f0.

**Confirmed in ARMv7 and ARMv6:**
- `suspendSave`'s only two early Game `_memcpy` ranges are +0x5700/0x4650 and +0x9D50/0x690; neither reaches +0xA805.
- The scalar/array sequence serializes +0xA800, +0xA804, the two-int array +0xA808/+0xA80C, then arrays at +0xA810 and +0xA814, plus other separately enumerated fields. No read/push covers +0xA805.
- Later Game-specific vector data comes from getSuspendOverrideMapData, which serializes only OverrideMapChip vectors +0xA3E0/+0xA3EC. Other component vectors come from Script, Result and EventText getters. No whole-Game-object copy follows the initial two bulk copies.
- `suspendLoad` normalizes/stores A804, then writes +A808/+A80C and copies arrays +A810/+A814; it contains no source read or destination write for A805. Component setters and the override-map setter do not restore A805 either.
- Game::GameC2 (V7 0x32400 / V6 0x334D0) has no direct A804/A805 access or object-wide clear. Its nearby fill ranges are [A830,A844)=-1 and [A854,A87C)=0; neither includes A804/A805.
- GameSceneInit explicitly clears A804/A805 (V7 0x380DC/0x380EC; V6 0x39250/0x39244). In suspendLoad it is called after restore only for saved process0, process2–4 and the failed nonzero-selector process1 stage-mask fallback. Those branches reset A805 to0. Successful process1, process5/6, generic7–9/12–17 and process18 do not invoke GameSceneInit inside suspendLoad.
- The identified non-GameSceneInit runtime A805 setter is Script::playLava (V7 0x72B78 / V6 0x743A4); updateLavaAnimation clears it after second Cannon completion (V7 0x1639C / V6 0x16ED0).

**Conclusion:** A805 is absent from the retained suspend-save payload and is not restored. Game::GameC2 does not initialize it either. Its post-resume value is reset by GameSceneInit only on the process branches listed above; on branches without that reset, neither constructor nor suspend vector defines it until an observed runtime writer changes it. Preserve this native initialization/persistence gap explicitly; do not silently force A805 to zero on every resume.

## yas::Animation constructor defaults — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 2e5851843cb79bc580f30c5c9dfb7c00e8d1d63c.

**Confirmed in ARMv7 and ARMv6:** `yas::Animation` C2 entries are V7 0x78CAC / V6 0x7A504. Constructor stores zero to byte +0xA0 (V7 0x78D8C / V6 0x7A5E4), initializes the +0xA8/+0xAC/+0xB0 `std::vector<ipl::Vector2>` begin/end/capacity pointers to zero (V7 0x78D70/0x78D78/0x78D7C; V6 0x7A5CC/0x7A5D0/0x7A5D4), and initializes +0xB8 callback storage empty (V7 0x78D80; V6 0x7A5D8). Scalar destination offsets +0x18/+0x1C also start at zero.

The constructor default explains the fresh-object behavior: Animation::draw follows the empty-position-vector scalar-offset branch until `setPositions` populates +0xA8, and skips the CGRect callback until a caller installs +0xB8. The +0xA0=0 default is used only as the nonnegative-source-width fallback for Texture +0x44; this does not establish that no later writer changes +0xA0.

**Next:** audit all non-constructor writes to Animation +0xA0 in both slices, then continue producer tracing for +0xA8 positions and +0xB8 callbacks. Keep the constructor's default separate from proof of whole-binary writer coverage.

## Animation +0xA0 direct writer inventory — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 94b4c6f435c3a17dc49515bdcca26de222407df2.

**Confirmed in ARMv7 and ARMv6:** the complete direct `strb [register,#0xA0]` inventory has exactly three stores per slice:
- default constructor: V7 0x78D8C / V6 0x7A5E4, constant zero;
- copy constructor: V7 0x81868 / V6 0x83128, copies source object's byte +0xA0 to destination +0xA0;
- copy assignment: V7 0xDD814 / V6 0xDF5B8, copies source object's byte +0xA0 to destination +0xA0.

Function entries: Animation C2 V7 0x78CAC / V6 0x7A504; copy C2 V7 0x81790 / V6 0x83050; operator= V7 0xDD6E0 / V6 0xDF484. The only other identified YAS draw access is a read at V7 0x79498 / V6 0x7ACF0, used as the nonnegative-source-width fallback for Texture +0x44.

No fourth direct byte store, independent setter or gameplay-calculated writer appears in the complete direct-store list. This bounded xref result does not mathematically exclude every computed alias; do not invent a gameplay setter. Preserve +0xA0 in the Animation layout and copy operations.

## ItemEffect producer into Animation +0xA8 — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit a68f4a76decf6f0cd626a9414fda96dfe1db3326.

**Confirmed in ARMv7 and ARMv6:** ItemEffect staging vector is +0x48/+0x4C/+0x50. `ItemEffect::setPositions` assigns a supplied Vector2 vector there (V7 0x9AD24 / V6 0x9C750); `setPosition(Vector2)` clears the vector's end back to begin and pushes one point (V7 0x9AD38 / V6 0x9C764).

`ItemEffect::play(int itemID)` (V7 0x9B628 / V6 0x9D058) validates itemID <=29, calculates signed itemID%10, stores it at +0x8C, selects the matching child Animation map entry, and calls `Animation::setPositions` from ItemEffect +0x48 (V7 0x9B6EC / V6 0x9D11C). It then tail-calls the common `play(int,int)` setup. The selected Animation's `setPositions` assignment writes its +0xA8 Vector2 array (V7 0x7879C / V6 0x79FF4).

`Game::UseItem` has three direct item-effect callers: two multi-position routes which call ItemEffect::setPositions then play(itemID) (V7 0x21E90→0x21E9C and 0x221F0→0x22200; V6 0x22C80→0x22C90 and 0x22FE8→0x22FF4), and one single-position route which calls setPosition(Vector2) then play(itemID) (V7 0x22590→0x2259C; V6 0x23384→0x23390). All use the Game-owned ItemEffect subobject at Game +0x4718, so its staging vector is at Game +0x4760.

**Next:** trace the predicate and source-record enumeration feeding each of those three UseItem vector builders; establish which BASE_DATA +0x84/+0x88 values are included, and whether either route can produce more than one point. Do not assign item/effect visual names from the numeric remainder alone.

## Game::UseItem Vector2 membership — categories 1–4 — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit ec8da1840c92ef890122d361410ffd3704b5e6dd.

**Confirmed in ARMv7 and ARMv6:**
- For itemID%10 categories 1,2,3, Game::UseItem iterates all 100 BASE_DATA records in ascending index order, stride 0xB4, over Game +0x5700..+0x9D50. It appends raw Vector2 at BASE_DATA +0x84/+0x88 only if +0x00 != -1 and owner +0x04 equals stateIndex. V7 scan/call path 0x21DD8→0x21E90/0x21E9C; V6 0x22BCC→0x22C80/0x22C90.
- For category4, the parallel scan includes a base when owner +0x04 is neither stateIndex nor -1 and Game::IsUnion(owner,stateIndex) returns false. It then appends the same raw +0x84/+0x88 Vector2. V7 list loop/setup and calls 0x22134/0x221F0/0x22200; V6 0x22F2C/0x22FE8/0x22FF4.
- IsUnion V7 0x10044 / V6 0x10A1C returns false for equal indexes or either -1; otherwise compares STATE_DATA[index].teamIndex (+0x00) and returns true for equal teams. Thus category4 selects occupied/non-neutral bases owned by different non-union players, and omits the selected state and allies.
- Both list producers preserve BASE_DATA index order; no sort, deduplication or coordinate transformation occurs before passing the vector to ItemEffect.

**Next:** trace category5 / Shield path from getShieldPositions through ItemEffect::setPositions and the later `playShield` activation. Establish its point membership/order, whether it calls the same child Animation +0xA8 path, and the exact caller/trigger. Then trace the remaining CGPoint setters for updateItemCursor, Script effectScript and TutorialStatus.

## Game::UseItem Shield category5 — two-stage YAS Animation +0xA8 pipeline — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 0872247f685020a6a360eb65d60328ff33f75de0.

**Confirmed in ARMv7 and ARMv6:**
- `Game::UseItem` category5 uses the selected BASE_DATA index from Game +0xA888 and updates that row's +0x30 counter as `min(old + 900 + 300*trunc_toward_zero(itemID/10), 1800)`. V7 branch 0x2221C; counter load/math/store 0x22264–0x222B8. V6 branch 0x23010; load/math/store 0x23054–0x230AC.
- It calls `getShieldPositions` and generic `ItemEffect::setPositions`, then common `ItemEffect::play(itemID)` (V7 0x222D8/0x222EC/0x2259C; V6 0x230CC/0x230E0/0x23390). The generic child Animation map key is itemID%10=5.
- `getShieldPositions` V7 0x1CCBC / V6 0x1D950 scans the 100 BASE_DATA records `[Game+0x5700, Game+0x9D50)` with 0xB4 stride. Its only predicate is signed BASE_DATA +0x30 >0; a pass adds the raw +0x84/+0x88 Vector2. No type, occupancy, owner, faction or union filter is used; ascending record order is preserved and the vector may grow beyond its initial reserve(10).
- When the initial map-key-14 effect completes, updateItemEffect V7 0x30FB4 / V6 0x32030 sees ItemEffect +0x8C==5, recomputes getShieldPositions, and calls `setShieldPositions` followed by `playShield` (V7 0x31170/0x31184/0x311CC; V6 0x321EC/0x32200/0x32248).
- `setShieldPositions` copies points into ItemEffect +0x60 and child Animation map key11's +0xA8 (V7 0x9AE24/0x9AE5C; V6 0x9C850/0x9C888). `playShield` only starts the overlay when +0x60 is nonempty; it calls shared `ItemEffect::play(11,2)` (V7 0x9B5C8 / V6 0x9CFF8). This second-stage shield overlay is distinct from initial generic map key5.
- `updateGamePlay` calls `ItemEffect::updateShield` (V7 0x30D80 / V6 0x31DB0); `TurnEndFunc` refreshes the +0x60 position set via getShieldPositions/setShieldPositions (V7 0x25880/0x25894; V6 0x266D4/0x266E8) without calling playShield.
- A suspendLoad restore branch reconstructs the overlay from restored BASE_DATA counters: getShieldPositions V7 0x39A24 / V6 0x3AC2C; if nonempty, setShieldPositions/playShield V7 0x39A58/0x39A60; V6 0x3AC60/0x3AC68. This is branch-conditional, not every saved-process path.

**Open:** exhaustive writers/decrementers of BASE_DATA +0x30 and any time-unit interpretation. This producer note does not call the counter seconds or assign display names to animation keys 5/11.

## Game::updateItemCursor scalar CGPoint producer — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 6ea45c74d51ccfd654ad327e49349fea68be5d87.

**Confirmed in ARMv7 and ARMv6:** Game owns a standalone `yas::Animation` at +0x444C. Game::GameC2 calls its constructor at V7 0x32744 / V6 0x33814. `Game::updateItemCursor` (V7 0x1FA04 / V6 0x2072C) reads Game +0xA624 as a signed BASE_DATA index (negative asserts), indexes BASE_DATA at Game +0x5700, copies the record's +0x84 to CGPoint X and +0x88 to CGPoint Y, then calls setPosition on Game +0x444C (V7 0x1FA68 / V6 0x20790) and immediately updates it (V7 0x1FA70 / V6 0x20798). No `toLocalPoint` conversion occurs in this producer.

`updateGamePlay` calls updateItemCursor after updateSelectableBase and before updateSeaRoute (V7 0x30D5C / V6 0x31D8C). `DrawGamePlay` draws the same Animation after drawSelectableBase and drawFlag, before drawShield (V7 0x3DE78; V6 0x3F164), inside the Game map matrix region. This is the scalar +0x18/+0x1C positioning path, not the nonempty +0xA8 vector path.

**Open:** Game +0xA624's full writer/range and the Animation's resource/open/play lifecycle. Do not assign a user-facing cursor name solely from updateItemCursor.

## Script::effectScript mode-2 selector-11 CGPoint formula — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit a37347cc6e7b2b22dbeaeaf525c8d406284b3769 (verified as main HEAD before this status update).

**Confirmed from ARMv7:** effectScript mode2 + selector11 uses signed command byte +5 as STATE_DATA index; that record's +0x04 headBase resolves BASE_DATA; raw +0x84/+0x88 becomes CGPoint, passed through Game::toLocalPoint. It then applies scale = 64*(1-Game+0xA644), and sends `{x=localX-scale+4, y=localY-scale-4}` to the Script-owned Animation at +0x7C0. Float32 literal 32.0 is at V7 0x73338; final calls: setPosition 0x73164, setVisible 0x73170, play(1) 0x7317C.

**ARMv6 confirmed call/data path:** effectScript entry 0x746A0; signed state index 0x74928; STATE_DATA[] 0x74934 / headBase +0x04 0x7493C; BASE_DATA[] 0x74944; coordinates +0x84/+0x88 at 0x74950/0x74954; toLocalPoint 0x74964; setPosition 0x749A0; setVisible 0x749AC; play 0x749B8. VFP instructions in the stored ARMv6 disassembly at 0x74910–0x7499C remain raw `.long`, so the mnemonic-level formula is independently decoded from V7, while V6 confirms the same operands/call path. Keep that evidence distinction.

**Open:** source/range of Game +0xA644 and visual label of selector11. The native arrays are fixed-size; portable implementation must validate signed STATE_DATA index 0..3 and BASE_DATA headBase 0..99, without accepting -1.

**Next:** trace TutorialStatus::updateWait, owner map +0x90, Texture member +0x48, and `Animation::setPosition` formula in ARMv6/ARMv7. Preserve its three timer slots and update-pass threshold separately from the Script effect producer.

## TutorialStatus delayed checkmark Animation producer — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit c48a1d1d24de00537acf58cb4f339d31207e5cb5.

**Confirmed ARMv7/ARMv6:** TutorialStatus is embedded at Game +0x41E0 (Game constructor calls TutorialStatus C1 at V7 0x326DC / V6 0x337AC). Member layout includes a Texture at +0x00, another shared Texture at +0x48, unordered_map<int,yas::Animation> at +0x90, Texture[3] at +0xAC, and int[3] wait counters at +0x184. Constructor initializes all three wait counters to -1 (V7 0xE653C–0xE6548; V6 0xE8380–0xE838C).

`check(int key)` (V7 0xE6204 / V6 0xE804C) looks in the Animation map; if the key already exists it does nothing, otherwise it sets waitCounter[key]=0. `updateWait()` (V7 0xE624C / V6 0xE8094) loops keys0..2, increments every nonnegative counter, and fires only when the incremented value is >30. From zero, this is the 31st updateWait call. It clears the counter to -1, plays Manager SE20, inserts/gets AnimationMap[key], opens `checkmark.yas`, supplies the shared Texture +0x48, sets visible, assigns position and plays mode0.

Coordinates are exact: `x=341.0f`, `y=71+26*key`. ARMv7 VFP sequence calculates 12*key + key, doubles, adds71 and converts to float; X literal at V7 0xE63A0 is 0x43AA8000=341.0f. The ARMv6 code uses the same integer expression around 0xE8170–0xE8188; its VFP words remain raw `.long`, but setPosition call at 0xE81A4 matches.

Animation path: ARMv7 open `checkmark.yas` at 0xE62E8 (string target VA 0xFA23C), loadTexture(shared this+0x48) 0xE6300, setVisible 0xE6318, setPosition 0xE6360, play(0) 0xE6378. ARMv6 corresponding target VA for the same string is 0xFC23C; open 0xE8130, loadTexture 0xE8148, visible 0xE8160, position 0xE81A4, play 0xE81BC.

`update()` calls updateWait then updates all Animation map entries (V7 0xE63B4; V6 0xE81F8). `draw()` draws window, three section Texture entries, then all map Animations (V7 0xE619C/0xE61A4/map draw 0xE61C8; V6 0xE7FE4/0xE7FEC/map draw 0xE8010). Section textures +0xAC use GL_LINEAR and draw at X364/Y74,100,126; window Texture +0x00 uses GL_NEAREST. Exact addresses and literals are in the technical note.

**Open:** caller conditions/actual keys passed to check(int), local labels for keys0..2, localization source keys/text for the section Textures, and resource path loaded into shared Texture +0x48.

**Current next task:** resolve the NSString resources consumed by TutorialStatus::createTexture: the two Texture::load literals (+0x00/+0x48) and three getText NSString keys. Resolve the constant-string objects/table lookup in ARMv6/ARMv7 and map them to exact resource/table names and keys. Do not infer the section text from slot index.

## TutorialStatus caller-slot mapping — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit 6da3b6bfe1713a9bfc645c3b7060bcad349c4ef2.

All three direct Game::TutorialStatus::check callers are now mapped to exact wait-slot keys in both ARM slices:
- key0: Game::troop(int), V7 entry 0x22E80 / V6 0x23C84, call V7 0x22F54 / V6 0x23D58. r10 is initialized to zero. Call is reached only after IsTroops succeeds, the selected BASE_DATA +0xA0 positive check passes, SetArmyMove runs, and Game +0xA7E4 == 2.
- key1: Game::longTap(), V7 entry 0x2A610 / V6 0x2B514, call V7 0x2A730 / V6 0x2B634. It passes literal 1 after sendHeadBase() and only when Game +0xA7E4 == 2.
- key2: Game::updateItemEffect(), V7 entry 0x30FB4 / V6 0x32030, call V7 0x311F8 / V6 0x32274. It occurs after ItemEffect::playShield() and only when Game +0xA7E4 == 2; r1 still contains selector value 2. A nearby -1 stack store is cleanup state, not the check key.

Thus the three delayed checkmark slots correspond to three concrete selector-2 TutorialStatus trigger paths (troop, long-tap/head-base, shield effect). UI-facing names and localized text remain unassigned.

**Next:** resolve the two NSString resource inputs to TutorialStatus::createTexture (+0x00/+0x48 Texture::load) and its three `getText` constants, including constant-string data layout and the actual localization table/key. Then continue the producer/resource audit; do not infer text labels from the numeric slots.

## TutorialStatus Objective-C resource and localization inputs — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit bc7346d9b7fb37798683755fcfbbed136fd908ba.

**Confirmed ARMv7/ARMv6:** TutorialStatus::createTexture loads Texture +0x00 from `window_tutorial_01.png` (V7 CFString 0x1033DC; V6 0x1053DC) and Texture +0x48 from `checkmark.png` (V7 0x1033EC; V6 0x1053EC). Both constant strings are 32-bit CFStrings with flags0x7C8; their lengths and referenced cstring bytes match exactly across slices.

The three `getText` inputs differ by architecture:
- V7 Texture[0..2]: `Troop` (CFString 0x1033FC), `MoveHead` (0x10340C), `Item` (0x102B9C).
- V6 Texture[0..2]: `CommonSentence` (0x1045FC), `MoveHead` (0x10540C), `40` (0x104A9C). The V6 code references these different objects even though its separate CFString pool also contains `Troop` at 0x1053FC and `Item` at 0x104B9C; those are not the constants selected by the createTexture pointer calculations.

`getText` V7 0xE5F30 / V6 0xE7D74 makes a second objc_msgSend using selector `localizedStringForKey:value:table:` (V7 selector cstring 0xF7D80, SELRef 0x1005E0, call 0xE5F74; V6 cstring 0xF9D80, SELRef 0x1025E0, call 0xE7DB8). At this call, r2 is the input key, r3 is fallback CFString `wholebody_damon.png` (V7 object 0x102EFC; V6 object 0x104EFC), and stack argument0 is the table-name CFString. The table object is V7 0x10262C = `Tutorial`; the computed V6 table object is 0x10452C = `o_`. `Texture::createText` receives the returned NSString with size12 and style integer0 plus shared Rgb const&.

**Open anomaly:** the first objc_msgSend that supplies the receiver has unexpected selector references: V7 call0xE5F50 uses `setFloat:forKey:` (SELRef0x100628, cstring0xF99E0); V6 call0xE7D94 uses `networkStatusNotificationsEnabled` (SELRef0x102228, cstring0xFCE48). Their associated on-disk classref cells (V7 0x100734, V6 0x102734) are zero. Do not describe this as a proven standard `[NSBundle mainBundle]` call. Runtime class-reference resolution and why these selector refs lead into the localized-string call remain under investigation.

**Next:** reconcile the first Objective-C message and classref/selector mapping in each slice; inspect the surrounding selector/classref pools, relocations, method metadata and other `getText` implementations/callers. Determine whether the differing table/keys are genuine ARM-slice data divergence or a reference/ABI misinterpretation. Do not normalize the two slices until explained.

## TutorialStatus V7 labels matched to bundled localization — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, commit ec4e5a62b9bd56f243024d7dbd8b1f0be0451037.

**Confirmed from the extracted English.lproj/Tutorial.strings binary plist (28 entries):** V7 TutorialStatus getText key `Troop` maps to `Move Troops`; `MoveHead` maps to `Relocate HQ`; `Item` maps to `Items`. These are exact plist key/value pairs, so the ARMv7 section labels are established from the supplied app resources.

**Confirmed V6 mismatch:** the V6 getText call supplies table `o_` and keys `CommonSentence`, `MoveHead`, `40`. The extracted .app has no `English.lproj/o_.strings`; `CommonSentence.strings` does contain key40 → `Woo hoo!\r\nNow we're cookin'!\r\n  `, but that does not match the table argument `o_`. Keep this as an architecture/data-path mismatch, not as a recovered V6 label.

**Next:** continue the Objective-C receiver/classref investigation for TutorialStatus::getText. Do not equate V6 `o_` with CommonSentence or substitute V7 keys.

## TutorialStatus getText receiver correction — NSBundle mainBundle in both slices — 2026-12-10

Technical note correction: docs/YAS_FORMAT_NOTES.md, commit eb9901af8af8753a8d7dcf0a3b154141dc6b2e8d.

The previous status statement that the first TutorialStatus::getText objc_msgSend used unexpected selectors `setFloat:forKey:` (V7) and `networkStatusNotificationsEnabled` (V6) was wrong. It came from a +0x100 effective-address arithmetic error and is withdrawn.

**Confirmed ARMv7:** first message call at 0xE5F50. Literal 0x1A5D8 at 0xE5F80 makes the indexed LDR at 0xE5F48 read selector-ref cell 0x100528, whose pointer is 0xF5C28 = `mainBundle`. Literal 0x1A7E0 at 0xE5F84 makes the indexed LDR at 0xE5F4C read classref 0x100734. Its file word is zero but LC_DYSYMTAB external relocation record10 (r_info0x0C00620E, symbol index25102, extern1, type0) binds it to `_OBJC_CLASS_$_NSBundle`.

**Confirmed ARMv6:** first call at 0xE7D94. Literal 0x1A794 at 0xE7DC4 leads to selector-ref 0x102528 → cstring0xF7C28 = `mainBundle`. Literal 0x1A99C at 0xE7DC8 leads to classref0x102734, externally relocated by the same record index/type/symbol to `_OBJC_CLASS_$_NSBundle`.

Both slices therefore call `[NSBundle mainBundle]`, then `[bundle localizedStringForKey:value:table:]`. The raw-zero classref is a normal external-relocation representation, not a missing bind. Prior claimed selector refs 0x100628/0x102228 were unrelated cells and are withdrawn.

**Still Open:** the V6 getText method truly passes table `o_` and keys `CommonSentence`, `MoveHead`, `40`; the extracted app has no o_.strings table. Its V6 data mismatch remains, but the receiver/bundle call itself is not anomalous. Next: prove which localization tables are present for both slices/resources and whether `o_` has an alias or alternate mapping in app metadata; keep CommonSentence.strings key40 separate unless V6's actual table selection resolves to it.

## TutorialStatus getText receiver proof and V6 `o_` resource gap — 2026-12-10

Technical note corrections/additions: docs/YAS_FORMAT_NOTES.md commits eb9901af8af8753a8d7dcf0a3b154141dc6b2e8d and 167fcb4edd9f802213aa1ee453c8f98060cd97f5.

**Receiver correction:** the previous status statement that TutorialStatus::getText's first objc_msgSend had mismatched selectors was wrong (effective address was calculated +0x100 off). ARMv7 0xE5F48 reads SELRef0x100528 → cstring0xF5C28 `mainBundle`; 0xE5F4C reads classref0x100734. ARMv6 0xE7D8C reads SELRef0x102528 → cstring0xF7C28 `mainBundle`; 0xE7D90 reads classref0x102734. Both classref slots have external relocation record10, r_info0x0C00620E, nlist symbol index25102 `_OBJC_CLASS_$_NSBundle`. Both therefore call `[NSBundle mainBundle]` before `localizedStringForKey:value:table:`. The selector refs 0x100628/0x102228 previously named were unrelated and are withdrawn.

**Confirmed bundle mismatch:** the exact V6 tableName CFString object at0x10452C has words isa0, flags0x7C8, cStringPointer0xFA210, length2; the cstring is `o_`. Extracted Info.plist SHA-256 `7a440225f43c837ffcdc17175ae5daa5545347c77a5ec14e6a07ae44179deb2b` states CFBundleDevelopmentRegion English and has no CFBundleLocalizations. The extracted app contains English.lproj and Settings.bundle language folders only; no `o_.strings` or `o_.lproj` exists in the bundle inventory.

V7 table Tutorial.strings is supplied (SHA-256 `c8691a3bdc1924bb5b1e48868c7fb37eb3bc2c23d9d4424982222bf83a47ce83`, 28 entries) and resolves Troop→Move Troops, MoveHead→Relocate HQ, Item→Items. CommonSentence.strings is also supplied (SHA-256 `04be52ac67c23ae0ce5f407cfcc8d332577910c7063534ba1fdf1c445f652a16`, 54 entries), and key40 is `Woo hoo!\r\nNow we're cookin'!\r\n  `, but V6 does not pass table name CommonSentence. Do not equate it with table `o_`.

**Evidence boundary:** no `o_.strings` exists in the supplied reduced bundle; the full/original app package may have omitted resources not represented in this archive. Runtime-generated or external localization remains Open. The mainBundle receiver call itself is confirmed and no longer an open anomaly.

**Next:** continue with the native effects of the localization miss/fallback and check whether any parallel path overrides these TutorialStatus labels/resources at runtime. Keep V6 `o_` and its values numeric/raw; do not normalize to V7.

## TutorialStatus V6 fallback text reaches all three section-label Textures — 2026-12-10

Technical evidence: docs/YAS_FORMAT_NOTES.md, V6 getText/createTexture cross-reference.

**Confirmed:** V6 `getText` passes table `o_`, keys `CommonSentence`, `MoveHead`, `40`, and fallback CFString `wholebody_damon.png` (19 bytes). In createTexture its three results are passed directly into `Texture::createText(NSString*,12,0,Rgb const&)` at ARMv6 callsites 0xE7E48, 0xE7E80 and 0xE7EB8, targeting the three Texture entries at TutorialStatus +0xAC[0..2]. They are not passed to Texture::load. The shared createText/createTextTexture path splits/measures NSString and draws it with UIFont into an RGBA GL texture.

**Inferred for the supplied reduced bundle:** no `o_.strings`/ `o_.lproj` exists, so ordinary NSBundle lookup returns the nonempty value fallback for all three missing key lookups. The three V6 section labels therefore all become text `wholebody_damon.png` under the documented API contract. Apple documents this fallback behavior and the NSShowNonLocalizedStrings exception; no device setting or live rendered output is captured. Apple API reference: https://developer.apple.com/documentation/foundation/bundle/localizedstring%28forkey%3Avalue%3Atable%3A%29.

The fallback is an NSString raster input, not a request to load a PNG. The reduced archive also lacks the PNG file named by the fallback, but that is irrelevant to this text path. Original/full-app resource presence, runtime table registration and actual device output remain Open.


## TutorialStatus selector-2 gates and complete direct-call census — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus initialization/update/draw are selector-2-only — complete direct-call census”.

**Confirmed ARMv7/ARMv6:**
- Game::createTexture contains the only direct TutorialStatus::createTexture call. It compares Game +0xA7E4 with 2 (V7 0x1667C, branch 0x16680; V6 0x171B8, branch 0x171BC); unequal selectors skip the call (V7 0x16750, V6 0x1728C).
- All six direct Game::createTexture callers in each slice converge through that gate: updateIntroduction, startEpilogue, startTutorial, startNetworkGame, startFreeGame, startResumeGame.
- TutorialStatus::update has one direct call from updateGamePlay, guarded by selector2 (V7 compare/branch/call 0x30DA0/0x30DA4/0x30DB0; V6 0x31DD0/0x31DD4/0x31DE0).
- TutorialStatus::draw has one direct call from DrawGamePlay, guarded by selector2 (V7 0x3DFE8/0x3DFEC/0x3DFF8; V6 0x3F2D4/0x3F2D8/0x3F2E4).
- The whole executable code-section direct-reference scan finds exactly three getText calls per slice, all inside TutorialStatus::createTexture. No other internal label producer/override callsite exists in the retained __TEXT,__text.

The shared Game::createTexture call from updateIntroduction does not bypass this selector gate; Story selector0 skips TutorialStatus setup. The V6 o_/CommonSentence/MoveHead/40 lookup and fallback behavior are therefore scoped to Tutorial selector2. External code/resource injection or resources absent from the reduced archive remain outside this static negative-callsite result.

## TutorialStatus Texture::load missing-resource behavior — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus image Texture::load failure path”.

Both TutorialStatus image resources use the normal Texture::load pipeline: ARMv7 entry 0x58BD8 / ARMv6 0x5A160. The loader calls Texture::dispose first (V7 0x58BEC / V6 0x5A174); dispose deletes a nonzero GL name and sets Texture +0 to zero. Only after ipl::createTexture returns does load store the replacement GL name/dimensions.

ipl::createTexture calls File::readAllFileBundle and File::readAllFile. If the ifstream state after open is nonzero, the code logs “File::readAllFile : invalid file(%s)” and calls __assert_rtn (ARMv7 check 0x57858–0x57860/assert 0x57898, line27; ARMv6 check 0x58D74–0x58D7C/assert 0x58ED4, line43). No empty Texture or previous-texture fallback is created. bundlePath also has no explicit nil guard between pathForResource:ofType:, UTF8String and std::string construction. The UIImage → CGImage path has no explicit nil guard either.

**Inferred conditionally:** if either PNG is missing from the actual runtime bundle, this code has no graceful placeholder/old-texture fallback; it reaches an unchecked nil-string path or invalid-file assertion depending on NSBundle's result. The supplied reduced archive omits both files, but may be incomplete relative to the original app. No live device failure was observed.

## checkmark.yas parse and shared-texture override — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus checkmark.yas — parsed resource and external Texture override”.

The supplied checkmark.yas is 928 bytes, SHA-256 c0760e64a719d686b2404d57afc077484d57463a9224c7a0c37124b94c7c846d. It parses with the existing YAS inspector layout to 15 frames, two name slots (empty slot0; slot1=`checkmark.png` at file offset0x40), 11 32-byte texture records (all slot1), and 480 bytes of frame data. Every frame has duration tick1 and six refs; all records 0..10 are used; parsing ends exactly at 0x3A0.

Animation::open reads the .yas through File::bundlePath/readAllFile on a cache miss (V7 0x78990/0x789A4; V6 0x7A1E8/0x7A1FC), so it shares the common invalid-file assertion if the YAS itself cannot be read. The supplied file is present in the archive.

TutorialStatus passes its already-loaded shared Texture +0x48 to Animation::loadTexture: V7 0xE62F8 sets r1=this+72 and calls at 0xE6300; V6 0xE8140 sets r1=this+72 and calls at 0xE8148. Animation::loadTexture V7 0x78EB8 / V6 0x7A710 tests the supplied pointer, stores it at Animation +0x64 when nonzero, and branches around `loadTexturePtr` (V7 0x79024→0x79170; V6 0x7A87C→0x7A9C8). Animation::draw V7 0x7932C / V6 0x7AB80 binds and filters +0x64 when nonzero; only the zero-override path resolves per-ID Texture objects from map +0x68.

Thus the YAS embedded checkmark.png name does not cause a second PNG load for this TutorialStatus override path; the common preloaded Texture +0x48 is bound for the frames. But +0x48 itself is loaded earlier by TutorialStatus::createTexture from `checkmark.png` using Texture::load. If the PNG is genuinely missing from the runtime bundle, that earlier fail-fast path still applies. The reduced archive omits the PNG only; original/full app presence and runtime display remain Open.

## TutorialStatus borrowed checkmark Texture lifetime — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus shared checkmark Texture ownership and Animation lifetime”.

Animation C2 initializes +0x64=0 (V7 0x78E80; V6 0x7A6D8). Animation::loadTexture stores TutorialStatus +0x48 directly at +0x64 (V7 0x79020; V6 0x7A878), and Animation::draw binds this raw pointer. No shared_ptr or retain/release is performed for +0x64.

Animation::close (V7 0x78614; V6 0x79E78) frees frame buffers and resets playback fields, but does not clear +0x64, internal shared_ptr map +0x68, or TextureInfo map +0x84. Animation::open calls close, then TutorialStatus calls loadTexture again with +0x48. Animation::disposeTexture (V7 0x787D4; V6 0x7A02C) clears only shared_ptr map +0x68 and leaves +0x64 untouched. Its only direct callsites are Game::updateStartAnimation (Game +0x45DC; V7 0x17060/V6 0x17C00) and Game::updateStageAnimation (Game +0x4514; V7 0x17154/V6 0x17CFC), not TutorialStatus's map Animations.

Animation destructor V7 0x78B30 / V6 0x7A388 destroys vector +0xA8, maps +0x84 and +0x68, string +0x60; it does not release/dereference +0x64. TutorialStatus destructor V7 0x467F0 / V6 0x47B0C destroys its +0xAC Texture array, then AnimationMap +0x90, then shared Texture +0x48, then window Texture +0x00. Thus the borrowed +0x48 object remains alive through AnimationMap destruction.

**Confirmed:** normal TutorialStatus teardown order is safe for the borrowed pointer; stage-animation disposeTexture calls do not clear TutorialStatus's +0x64 override. **Open:** full app PNG presence, live memory/runtime capture and repeated createTexture frequency remain unverified.

## Game/TutorialStatus owner lifetime and selector-2 setup order — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “Game/TutorialStatus owner lifetime and the selector-2 creation sequence”.

TutorialStatus is one embedded Game subobject at Game +0x41E0. Game::GameC2 calls TutorialStatus::TutorialStatus at ARMv7 0x326DC / ARMv6 0x337AC; Game::GameD2 destroys that same member in alternate SjLj cleanup paths (V7 0x31FA0/0x31FBC; V6 0x33070/0x3308C).

Normal selector2 Tutorial startup: startTutorial writes Game +0xA7E4=2 (V7 0x39C38; V6 0x3AE40), calls GameStart(false), then GameSceneInit (V7 0x39C60; V6 0x3AE68). GameSceneInit sets process2 (V7 0x38134; V6 0x392A0) and does not reconstruct TutorialStatus or clear its AnimationMap. startTutorial then calls Game::createTexture (V7 0x39C68; V6 0x3AE70) before loadStageTexture.

Game::updateIntroduction's separate call to Game::createTexture (V7 0x17614; V6 0x181E0) occurs in process0 after IntroductionText::isEnd. It is not the second invocation in normal startTutorial: that path's GameSceneInit has already set process2. Other known Game::createTexture callers are on selectors3,5,1 or Resume argument0/1 and fail its selector2 guard.

Game::createTexture's selector2 block loads member Texture +0x00/+0x48 and writes text Textures +0xAC[0..2]; it does not clear AnimationMap +0x90 or reset wait counters. If a later hypothetical re-entry on the same object occurred, +0x64 borrowed Animation pointers would still target the stable +0x48 object address as Texture::load disposes/reloads the GL name synchronously. No such later same-object re-entry is evidenced by the normal Tutorial startup path; no live capture was taken.

## Tutorial selector2 process path and first tutorial checks — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “Tutorial selector-2 start flow and first TutorialStatus check triggers”.

**Confirmed in ARMv7/ARMv6:** normal startTutorial selector2 flow after GameSceneInit is process2 fade-in → process1 pre-event → process8 start YAS → process9 gameplay. updateFadeIn increments Game +0xA890 and transitions only after the incremented value >37; for selector2 it sets process1 then calls RunStartScript (V7 0x173D8/0x173E4; V6 0x17F94/0x17FA0). updatePreEvent waits for EventText byte +0xBE0 and then selector2 tail-branches toStartAnimation (V7 0x175E0; V6 0x181A8). toStartAnimation invokes RunStartScript only for selector1, so skips it in selector2; it starts the YAS and sets process8 (V7 0x15210; V6 0x15CE8). updateStartAnimation on isPlayEnd sets process9 (V7 0x1706C; V6 0x17C0C).

Three direct TutorialStatus::check calls:
- slot0 after SetArmyMove in Game::troop, selector2; called from singleTapEnd right-arrow troop(3) or chosen destination route (V7 0x22F54; V6 0x23D58).
- slot1 in Game::longTap after sendHeadBase on the valid long-press head-base path, selector2 (V7 0x2A730; V6 0x2B634).
- slot2 at completion of process14 shield ItemEffect (effect selector +0x47A4 ==5), after setting process9, closing ItemEffect and checking selector2 (V7 0x311F8; V6 0x32274).

check() first looks for an existing key in AnimationMap +0x90; only when absent does it reset counter +0x184+4*slot to zero. updateWait increments each nonnegative counter, and when its incremented value is >30 (31st invocation after zero) it sets -1, plays SE20 and creates the checkmark Animation. TutorialStatus::update is called only from process9 updateGamePlay under selector2 (V7 0x30DA0/0x30DA4/0x30DB0; V6 0x31DD0/0x31DD4/0x31DE0). Slot0/1 may get their first increment in the same GamePlay pass as their action; slot2 only starts advancing when process9 resumes after the shield effect.

Names/user-visible wording for numeric slots remain Open; do not infer them from slot numbers.

## TutorialStatus trigger predicates and checkmark geometry — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus slot predicates and checkmark.yas geometry”.

**Slot0:** Game::troop (V7 0x22E80/V6 0x23C84) requires IsTroops and a positive source BASE_DATA +0xA0, then calls SetArmyMove; only afterward and under selector2 does it call check(0) (V7 0x22F54/V6 0x23D58). Its singleTapEnd callers are right-arrow troop(3) (V7 0x30040/V6 0x31008) and the resolved destination-base route (V7 0x30104/V6 0x310CC).

**Slot1:** Game::longTap (V7 0x2A610/V6 0x2B514) reaches the head-base send path after its base/position/owner validation, calls sendHeadBase, then mode2 check(1) (V7 0x2A730/V6 0x2B634). Native code does not branch on sendHeadBase's return before checking.

**Slot2:** Game::updateItemEffect (V7 0x30FB4/V6 0x32030) in process14 waits for ItemEffect completion, resets Game +0xA6A8, sets process9, closes ItemEffect; if effect selector +0x47A4==5 it applies the shield positions, calls playShield, and under mode2 checks slot2 (V7 0x311F8/V6 0x32274). This counter starts ticking on a later process9 pass.

check() first searches AnimationMap +0x90; existing key => no counter reset; missing key => +0x184+4*slot = 0. updateWait creates the map entry only after incremented count >30 (31 invocations after zero). Slot0/1 can count the same GamePlay pass; slot2 begins on the next process9 pass.

Exact checkmark animation position is x=71+26*slot, y=341.0 (V7 code 0xE6330–0xE6360; V6 0xE8170–0xE81A4): slots0/1/2 = (71,341)/(97,341)/(123,341). The supplied YAS has 15 tick1 frames, six texture references/frame, 11 texture records, all using name slot1 `checkmark.png`. Its source/draw patches are 8×8 at local cells (0,0),(0,8),(8,0),(8,8),(16,0), with source positions (8,8),(8,16),(16,8),(16,16),(24,8). PNG pixels are absent; no icon meaning inferred.

## TutorialStatus checkmarks are persistent visual acknowledgements, not gameplay gates — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus check is visual-only; checkmark animations persist after playback”.

**Confirmed in ARMv7/ARMv6:** `TutorialStatus::check(int)` is void and only finds key in AnimationMap +0x90 or zeroes its matching +0x184 counter (V7 0xE6204–0xE6248; V6 0xE804C–0xE8090). It has no Game/Script/EventCheck/process return or write. The three gameplay callsites do not branch on a result.

`updateWait()` increments counters, and on >30 sets counter -1, plays SE20, inserts/opens checkmark.yas, sets Texture +0x48 override, visible, position, and play(0) (V7 0xE624C–0xE6398; V6 0xE8094–0xE81DC). It does not call Game/process/script/progression logic.

`TutorialStatus::update()` runs updateWait then only iterates AnimationMap calling Animation::update (V7 0xE63A4–0xE6410; V6 0xE81E8–0xE8254); there is no isPlayEnd check, erase, map clear, or gameplay callback. TutorialStatus::draw() iterates the same map and calls Animation::draw (V7 0xE618C–0xE6200; V6 0xE7FD4–0xE8048).

YAS Animation play(0) sets active/visible and starts at frame0. At completion Animation::update sets current frame to frame_count-1 and state +0x08=5 (V7 0x78788–0x78794; V6 0x79FE0–0x79FEC), but leaves +0x0C active and +0x14 visible. Animation::draw tests +0x0C/+0x14 but not terminal state +0x08 (V7 0x79340–0x79358; V6 0x7AB94–0x7ABAC), so the final frame continues to draw. AnimationMap is not erased until TutorialStatus destruction.

**Conclusion:** check(slot) is a persistent one-shot visual acknowledgement plus SE20, not a gameplay progression gate. Duplicate calls do not replay an existing key. This is static code evidence, not a live screenshot; PNG pixel semantics remain unavailable.

## TutorialStatus marker lifetime across process, Retry and scene replacement — 2026-12-10

Technical note: docs/YAS_FORMAT_NOTES.md, section “TutorialStatus AnimationMap lifetime across Game process and scene transitions”.

**Internal transitions preserve markers:** selector2 Game::updateResult advances the stage on the same Game object: V7 0x38758 GameStart(false), 0x387A0 GameSceneInit, process0 0x387B4 and IntroductionText::show 0x387C0; V6 0x39908, 0x39950, 0x39964, 0x39970. Neither GameStart/GameSceneInit nor Game::createTexture clears TutorialStatus AnimationMap +0x90. GameOver result1/2 calls retryGameStart in place (V7 0x382B0; V6 0x39440), retaining the same object and marker map.

**Scene exit destroys the old Game owner:** GameOver result0 calls Manager::setNextScene(1) (V7 0x38288; V6 0x39418). Manager::update then calls startChangeScene (V7 0xE03CC; V6 0xE21CC); startChangeScene resets and erases old scene-map shared_ptr (V7 0xE02D0/0xE02DC; V6 0xE20D0/0xE20DC), then invokes sceneFactory for the new scene.

Manager::sceneFactory case4 allocates 0xAC44 and calls Game constructor (V7 0xDF2EC/0xDF2F8/0xDF308; V6 0xE10B8/0xE10C4/0xE10D4). Manager::startTutorial requests scene4 and sets selector2 (V7 0xE0038–0xE004C; V6 0xE1E38–0xE1E4C). A later Tutorial re-entry therefore receives a new Game/TutorialStatus at Game +0x41E0 with a fresh empty AnimationMap. The old TutorialStatus destructor runs with the old Game and clears its map before its shared Texture member.

**Result:** checkmarks are persistent per Game/TutorialStatus lifetime. They survive process9/14/18, selector2 stage advancement and in-place retry; they reset when the Game scene is actually replaced and a fresh Game is constructed. This is static manager/object ownership evidence; a hypothetical external extra shared_ptr owner/runtime injection is not demonstrated.

## TutorialStatus scene-exit caller census — 2026-12-10

Fresh symbolized disassembly of the supplied ARMv6 and ARMv7 Mach-O slices found 18 direct references to `Manager::setNextScene(int)` in each slice, with four callers inside `Scene::Game`. The newly confirmed selector-2 exit is `Game::updateFadeOut` (V7 0x34E24; V6 0x35F14): after `endEventScene`, equality of Game +0xA850 and +0xA7E8 is required; selector +0xA7E4==2 then updates SaveData::Mode bytes and requests Manager scene 1. The other Game callers are `toEndEpilogueMode` (selector3), `updateGameOver` (result0), and `updateResult` (selector1). Exact paired addresses and all branch gates are in `docs/YAS_FORMAT_NOTES.md`. This corrects the previous narrower handoff, which listed GameOver result0 as the only Tutorial exit. Menu/return destination paths remain Open. The documented reverse-engineering estimate remains approximately 70%; this is not a playable-port percentage.


## Implementation checkpoint — owned MapState projection — 2026-12-10

Added `core/game/map_state.hpp`, an owned platform-neutral snapshot copied from `FreeMapSectionData`. It retains the full 31-byte prefix, all 100 raw 14-byte BASE_DATA input records, decoded state seeds, extents/control metadata, and copies both opaque skipped spans plus bytes after the control byte. It does not keep ByteViews into the source file. It provides occupied-base count, per-state occupied-base count, and the native neutral-count arithmetic (occupied total minus counts for states 0..3). Invalid map IDs and malformed non-empty opaque views are rejected. Four C++ projection test groups were added to CI.

The next implementation step is the neighbor/passability query layer using the already documented four numeric neighbor slots and rule values 0–3. Reverse engineering remains paused unless a specific behavior blocks that code.


## Implementation checkpoint — MapState navigation — 2026-12-10

Added `core/game/map_navigation.hpp` over the owned `MapState`: checked resolution of the four numeric neighbor slots; GetChain's ordered first-match direction; rule values 0–3; and a one-edge traversal selector that preserves slot order and returns an explicit unresolved state when rule 1 needs its runtime STATE_DATA counter. The runtime counter is passed by the caller and is not fabricated from map-file seeds.

Six focused C++ test groups and a C++17 CI target cover link bounds/occupancy, all direction slots, passability rules, GetChain first-match behavior and slot-order traversal. Full GetBasePath local worklist/tie behavior remains Open and no BFS assumption has been added. See `docs/MAP_NAVIGATION.md`.


## Implementation checkpoint — directional reservation masks — 2026-12-10

Added `core/game/directional_reservations.hpp`, a runtime-only value type for the four 32-bit BASE_DATA outgoing-direction reservation words. It supports owner-bit reservation, per-owner arrival release, whole-word direction clear for carry cleanup, all-word map reset, and exact raw snapshot restore. The type preserves unknown bits and rejects invalid direction/owner indices. Six C++ test groups are part of CI. See `docs/DIRECTION_RESERVATIONS.md`.


## Implementation checkpoint — army route reservation lifecycle — 2026-12-10

Added `core/game/army_route_reservations.hpp`, a narrow projection of ARMY_DATA owner/source/direction/next-base fields with operations for the documented SetArmyMove reserve=true path, ArmyArrival per-owner bit release and ArmyCarry whole-direction cleanup. Invalid requests do not partially mutate route fields or reservation masks. Six test groups were added to CI. See `docs/ARMY_ROUTE_RESERVATIONS.md`.


## Implementation checkpoint — minimal MapRouteRuntime container — 2026-12-10

Added `core/game/map_route_runtime.hpp`, an owning runtime container connecting one decoded `MapState`, caller-sized army route slots, and a per-base direction-reservation table. It exposes route issue, arrival release, carry-direction cleanup and checked reservation queries through one object. Six focused C++ test groups are in CI. The type remains a route-reservation slice, not a complete simulation. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — mutable base type/owner runtime — 2026-12-10

Added `core/game/base_runtime_state.hpp` as a mutable projection of BASE_DATA base-type and owner fields initialized from MapState but stored independently from the immutable seed. Runtime counts, neighbor lookup and GetChain target occupancy now use current values. `MapRouteRuntime` owns the projection. Six focused state tests and a container integration test were added to CI. See `docs/BASE_RUNTIME_STATE.md`.


## Implementation checkpoint — STATE_DATA base-type counter input — 2026-12-10

Added `core/game/state_base_type_counters.hpp`, an independent 4 × 8 signed runtime counter projection initialized from the documented map-load scan of occupied BASE_DATA type/owner fields. `MapRouteRuntime` passes the raw owner counter at numeric index 3 to native rule-1 passability. The comparison remains strictly greater than zero; no gameplay label is assigned. Five counter test groups and two route-runtime integration groups were added to CI. See `docs/STATE_BASE_TYPE_COUNTERS.md`.


## Implementation checkpoint — ARMY_DATA movement progress and Hold — 2026-12-10

Added `core/game/army_movement_progress.hpp` for signed ARMY_DATA +0x1C progress. A new SetArmyMove route starts at zero; an inactive negative value is skipped; a positive raw STATE_DATA +0x3C[4] Hold timer leaves progress unchanged; otherwise a caller-computed candidate is stored. The projection deliberately contains no animation state and does not invent the native geometry/speed increment. Seven focused tests plus army-route/MapRouteRuntime integration assertions were added to CI. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


## Implementation checkpoint — ARMY_DATA route thresholds — 2026-12-10

Extended `ArmyMovementProgress` to preserve the raw ARMY_DATA +0x20 end threshold and +0x24 segment span, with constructor defaults 0 and 1. Added checked MapRouteRuntime setters and raw restore for +0x1C/+0x20/+0x24 together. The projection deliberately does not derive speed/geometry or choose GetArmyPath segment boundaries. Four additional direct threshold tests and one runtime integration test are included in CI. See `docs/ARMY_MOVEMENT_PROGRESS.md`.


## Implementation checkpoint — complete ARMY_DATA runtime record — 2026-12-10

The army runtime slot now preserves the full fourteen-word signed ARMY_DATA record with native constructor defaults, explicit ordered raw round-trip, and the documented partial ArmyInit reset. Route issue applies known SetArmyMove field resets and the initial visual selector state; +0x18 GetChain and dynamic +0x34 transitions remain explicit caller inputs. +0x2C/+0x30 remain opaque. This is an isolated tested record/runtime increment, not a complete movement simulation. See `docs/ARMY_DATA_RUNTIME.md`.


## Verified CI — complete ARMY_DATA runtime record — 2026-12-10

Implementation commit `8c49beb9044b72f43d3f6c2bbdac68a95e0bd80e`, test-only correction `42fc11185962bda79c35f61c1a3a92cfa0ba758d). CI run #1335 completed successfully in both `native-progression-tests` and `python-tests`. The current main checkpoint is the correction commit above. The next implementation step is a separate source-base advance after successful reservation release, only for the explicit continue/relay path.


## Implementation checkpoint — explicit army relay transition — 2026-12-10

The army route layer now separates generic segment release from the native continue/relay transition. Relay advances source to the stored target only after successful release of the original source/direction owner bit. Stop/merge/battle callers must not use this transition. The next bounded implementation task is the non-reserving SetArmyMove initialization path.


## Verified implementation checkpoint — explicit relay / idempotent release — 2026-12-10

Current main `19d58a472a53e59306190ee54662534a50627ab0`, CI #1339 success in both jobs. The relay transition remains distinct from generic release. Release is an idempotent owner-bit clear for valid indices; it does not require the bit to be set. Tests cover invalid-route rejection, target validation, valid relay, and the already-clear case.


## Implementation checkpoint — non-reserving SetArmyMove route setup — 2026-12-10

Added a separate `reserve=false` route-record setup API with the common ARMY_DATA route writes and no reservation-mask/EventCheck branch. The operation retains caller-provided geometry/chain words and validates route links atomically. Dispatch pool accounting (+0x8C/+0xA0) remains the next unimplemented bounded behavior. See `docs/ARMY_ROUTE_RESERVATIONS.md`.


## Implementation checkpoint — BASE_DATA dispatch runtime — 2026-12-10

The army send commit now has an isolated runtime projection for BASE_DATA +0x8C..+0xB0: five dispatch-pool words and five pending-send words per base, all zero-initialized. An explicit reserve=true commit subtracts the army quantity from the matching owner pool and clears the pending-send value; reserve=false route setup does not run this operation. The fifth word remains preserved. See `docs/BASE_DISPATCH_RUNTIME.md`.


## Implementation checkpoint — BASE_DATA soldier slots / AddSoldier post-cap update — 2026-12-10

The runtime now carries all five BASE_DATA soldier slots, seeded with faction slots 0..3 at zero and neutral slot 4 from the map input byte 2. A checked post-cap AddSoldier projection writes an explicit final faction count and adjusts +0x8C by the same final-minus-old delta. Neutral owner -1 remains a no-op; pending-send +0xA0 is untouched. Native 999 cap and Sally Base adjustment logic remain Open. See `docs/BASE_SOLDIER_RUNTIME.md`.


## Implementation checkpoint — ArmyArrival merge/stop data writes — 2026-12-10

Added a caller-selected merge projection: target owner soldier slot and dispatch pool each gain army +0x08 after the caller separately releases the old route. Pending-send state, route state, and army allocation remain unchanged. The method does not select merge versus battle/relay. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — SetBattle handoff — 2026-12-10

Added an explicit caller-selected SetBattle projection: target +0x1C attacker marker, attacker soldier-slot replacement, target +0x20 clear, and target +0x8C dispatch-pool debit. Same-owner is a no-op. Route release, battle animation, DamageCalculate, and ArmyInit remain separate. See `docs/BASE_BATTLE_RUNTIME.md`.


## Implementation checkpoint — ArmyInit partial reset — 2026-12-10

Exposed the three-word native ArmyInit reset through MapRouteRuntime. Only ARMY_DATA +0x00/+0x04/+0x08 change; trailing route/progress/event/visual words remain preserved. The external Game +0xA800 scalar is outside this runtime. See `docs/ARMY_DATA_RUNTIME.md`.


## Implementation checkpoint — cancelArmy pending-send rollback — 2026-12-10

Added caller-driven cancelArmy rollback: restore the active soldier slot from dispatch pool +0x8C, clear the matching pending amount +0xA0, and apply partial ArmyInit to an explicit army row. Pool values and unrelated slots remain unchanged; external Sally/Game globals are not modeled. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — touchGauge integer partition — 2026-12-10

Added a caller-driven core touchGauge operation: pending amount is clamped against the source dispatch pool, active-owned bases retain one soldier when possible, the garrison slot stores the remaining pool, and the provisional ARMY_DATA record stores the selected troop amount. Dispatch pool remains unchanged until SetArmyMove commit. UI geometry and Game globals are not modeled. See `docs/MAP_ROUTE_RUNTIME.md`.


## Implementation checkpoint — manual troop(direction) send commit — 2026-12-10

Added a caller-authorized manual send composition: positive pending amount is required, route reservation is performed, then dispatch pool +0x8C is debited by army +0x08 and pending +0xA0 is cleared. Blocked and failed route attempts do not consume pending state. IsTroops/union/passability, EventCheck and Sally-mode Game globals remain external. See `docs/MANUAL_TROOP_SEND_RUNTIME.md`.


## Implementation checkpoint — Sally Mode scalar projection — 2026-12-10

Added a separate optional-value projection for the five documented Game Sally/Teleporter scalars, including manual/cancel mode clear, provisional-to-Teleporter row transfer, and arrival cleanup. Unknown constructor values remain unknown; MapRouteRuntime does not own or infer these globals. See `docs/GAME_SALLY_MODE_RUNTIME.md`.


## Sally-mode send/cancel integration record — 2026-12-10

The separate SallyModeRuntimeState is now connected explicitly to manual send and cancel wrappers. Both require a known active +0xA698 byte and clear it only after successful operation, while preserving +0xABB8. Failed operations leave the flag unchanged; Teleporter transitions remain separate. See `docs/GAME_SALLY_MODE_RUNTIME.md`.


## Implementation checkpoint — IsSallyBase team predicate — 2026-12-10

Added the explicit IsSallyBase predicate: active Sally flag, non-neutral base owner, base-owner and active-state teamIndex equality, and selected-base index match. It consumes caller-supplied team indices rather than reading global STATE_DATA, and does not compare raw owner indices. See `docs/GAME_SALLY_MODE_RUNTIME.md`.


## Implementation checkpoint — Sally-selected SetBaseUser handoff — 2026-12-10

The runtime now has a focused Sally-only SetBaseUser post-owner-write path in `core/game/map_route_runtime.hpp`. It applies the existing `IsSallyBase` predicate with explicit post-write base-owner and active-state teamIndex inputs, requires a non-neutral previous owner, resolves the provisional army from +0xABB8, writes its +0x14 destination, reuses the existing SetBattle data projection, and clears only +0xA698 after the call (including the same-owner/no-battle return). Nonmatches and invalid provisional rows do not clear Sally mode.

Four integration test groups cover same-team/different-owner selection, guard rejection, same-owner cleanup, and invalid provisional indices. This is an implementation increment; the frozen reverse-engineering estimate remains approximately 70%, and no playable-port readiness is implied. See `docs/GAME_SALLY_MODE_RUNTIME.md`, `docs/BASE_BATTLE_RUNTIME.md` and `docs/HANDOFF.md`.


## Implementation checkpoint — common SetBaseUser owner/type-counter transition — 2026-12-10

`MapRouteRuntime::setBaseUserOwnerTransition` now models the confirmed native counter/owner sequence for a single occupied BASE_DATA row: increment new owner's counter for the raw type, write +0x04, then decrement the previous owner's counter unless it is -1. Same-owner ordered updates net to zero; invalid table indices are rejected before mutation. Three focused integration test groups were added. This remains a portable runtime projection, not a full SetBaseUser replacement. The reverse-engineering baseline remains frozen at approximately 70%. See `docs/BASE_RUNTIME_STATE.md`, `docs/STATE_BASE_TYPE_COUNTERS.md` and `docs/HANDOFF.md`.


## Implementation checkpoint — SetBaseUser Fort/Shield reset fields — 2026-12-10

`BaseRuntimeRecord` now carries optional raw runtime values for BASE_DATA +0x24 and +0x30. The common owner transition applies the confirmed pre-counter writes: +0x24=0 only for raw type 5 and +0x30=0 for each occupied record. Initial values remain unknown and are not inferred from MapState. One focused integration test group covers Fort and non-Fort behavior. The frozen reverse-engineering baseline remains approximately 70%; this is a runtime-model increment, not a complete SetBaseUser port.


## Ordered SetBaseUser Sally composition record — 2026-12-10

`MapRouteRuntime::setBaseUserOwnerTransitionWithSally` now composes the common per-base resets, new-owner counter increment, BASE_DATA owner write, Sally-selected SetBattle handoff and old-owner counter decrement in the confirmed native order. The API reports common transfer and optional Sally branch statuses separately; an inactive/mismatched guard does not block owner transfer. One focused integration group validates the successful ordering. This is an implementation projection only; the wider SetBaseUser side effects remain separate.


## Implementation checkpoint — previous-owner Field HQ cleanup — 2026-12-10

The SetBaseUser Field HQ side effect is now represented by `MapRouteRuntime::clearPreviousOwnerFieldHqIfTargeted`. It clears only previous-owner STATE_DATA +0x10 and +0x3C[8] on a matching changed-base target, using explicit caller references rather than inventing a full StateData model. One integration test group covers matching, nonmatching and invalid cases. The reverse-engineering baseline remains unchanged.


## Implementation checkpoint — previous-owner main head-base request — 2026-12-10

The documented SetBaseUser callsite is now represented by `makePreviousOwnerSetNewHeadRequest`. It returns a SetNewHead call request only when the previous owner's supplied STATE_DATA +0x04 equals the occupied changed base. The helper does not implement the replacement-selection algorithm or mutate STATE_DATA. One focused integration group covers the matching and rejected cases; the reverse-engineering baseline remains unchanged.


## Implementation checkpoint — raw-type-2 army-speed refresh candidates — 2026-12-10

The SetBaseUser raw-type-2 army-speed loop now has a read-only candidate projection. It scans no more than 30 ARMY_DATA rows and returns only configured/occupied records with +0x1C >= 0 and owner equal to new or previous owner, as explicit `SetArmySpeed(index,false)` requests. Two MapRouteRuntime integration groups verify selection and immutability. The actual threshold and proportional-progress formula remains separate and unimplemented; the reverse-engineering baseline remains unchanged.


## SetArmySpeed(false) formula checkpoint — 2026-12-10

The original reduced archive was retrieved from Library and its SHA-256 verified against `docs/SOURCE_MATERIALS.md`. ARMv7 `Scene::Game::SetArmySpeed(int,bool)` begins at `0x21964`; its geometry path reads ARMY_DATA +0x0C/+0x14 endpoints through `GetBasePoint(...,false)`, uses +0x10 and +0x18 route selectors, performs VFP distance operations, calls `GetUpParam(owner,2)`, and conditionally adds 200 when STATE_DATA +0x3C[0] is positive. Exact scaling, clamp, and ARMv6 parity remain open. No approximate formula has been added to the runtime.


## SetArmySpeed(false) integer formula — ARMv6/ARMv7 parity — 2026-12-10

The original binary comparison confirms the same integer-update path in ARMv6 `0x2275C–0x229A4` and ARMv7 `0x21964–0x21BB0`. With geometry distance `D` and speed value `V=GetUpParam(owner,2)+(STATE_DATA +0x3C[0]>0?200:0)`, the function computes `R=trunc((31200+400D)/192)`, `L=max(3,trunc(100R/V))`; false then stores `trunc(low32(old+0x1C * L)/old+0x20)` while true resets +0x1C to zero. Both branches set +0x24 to `max(1,trunc(39L/(D+78)))`. Signed division truncates toward zero and the progress product is 32-bit low-word `MUL`. Native code shows no guards for zero `V`, old +0x20 or `D+78`; the portable API must report such cases explicitly. Geometry-to-`D` and GetBasePoint/static-table mapping remain open. No runtime formula has been added yet.


## SetArmySpeed geometry and integer updates — implementation — 2026-12-10

The ARMv6/ARMv7 geometry and integer path are now implemented in `core/game/army_movement_speed.hpp`. It derives matrix coordinates from the base index, applies the proven four selector vectors, computes the exact integer distance, GetUpParam(owner,2) from current ownership, +200 timer adjustment, +0x20, proportional false-branch +0x1C and +0x24. `MapRouteRuntime::updateArmySpeed` uses current base ownership; the per-state +0x3C[0] timer remains explicit. Four additional MapRouteRuntime groups validate geometry, both bool branches, dynamic owner parameters and failure atomicity. CI #1366 passed with 48 MapRouteRuntime groups.

The native raw-type-2 SetBaseUser scan order is also confirmed on ARMv6/ARMv7: after owner/Sally, old-counter debit, SetNewHead and Field HQ cleanup, it scans 30 army rows and invokes SetArmySpeed(slot,false) for occupied, nonnegative-progress armies owned by new/previous state.


## SetBaseUser raw-type-2 ArmySpeed refresh fully applied — 2026-12-10

The runtime now applies the native 30-row raw-type-2 refresh loop in slot order via `applySetBaseUserArmySpeedRefreshes`, invoking `updateArmySpeed(slot,timer,false)` for eligible active moving armies of either old or new owner. Timers are explicit per-state inputs. Two integration groups cover per-owner updates and non-type-2 no-op. CI #1368 passed with 50 MapRouteRuntime groups; full SetBaseUser event and presentation side effects remain separate.


## SetBaseUser BGM branch — implemented — 2026-12-10

The native BGM selection path after the raw-type-2 ArmySpeed loop is now represented by `requestSetBaseUserBgm`. It reproduces the same-owner and Game +0xA7E4==2 skip guards, GetBaseNum's eight-counter wrapping sum, GetBaseTotal's occupied-base count, IsUnion's team comparison, entered-state mask logic, and strict thresholds selecting BGM 3/4/5. Four integration groups cover each branch. The portable core returns a track request only; it does not play audio.


## SetBaseUser BGM branch — CI verified — 2026-12-10

Commit `dd17e6cce241881da182c949a7c9f4b98325b6fb` passed CI #1373: Python and native jobs. Native test output includes 57 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. `requestSetBaseUserBgm` returns the exact native BGM 3/4/5 selection without playing audio. The remaining final SetBaseUser call boundary is `updateSortedBaseData`; sort keys and tie behavior are still to be verified before modeling it.


## updateSortedBaseData first pass — ARMv6/ARMv7 — 2026-12-10

Confirmed that the final SetBaseUser tail calls `updateSortedBaseData` at V7 0x2D458 / V6 0x2E3D0. The helper builds 100 8-byte `{owner,baseIndex}` records from each BASE_DATA +0x04, sorts by the signed owner field ascending only, then stores the sorted indices in Game +0xA408. It does not filter unoccupied records while building the input. Equal-owner tie order remains Open because native `std::sort` is unstable and has no secondary key. See `docs/GAME_BASE_OWNERSHIP_TRANSITION_NOTES.md`.


## updateSortedBaseData — exact sort/tie-order path and consumers — 2026-12-10

ARMv6/ARMv7 now have paired addresses for the complete `std::sort<BackupBaseData*>` path. It uses depth limit 12, median-of-three of first/middle/last-1, two-ended partition with full 8-byte swaps on equal keys, 16-record final insertion sort, strict-greater insertion shifts, and a partial_sort/make_heap/sort_heap fallback. All callers (TurnEndFunc, SetBaseUser, initBase and suspendLoad) and all readers (drawBase, drawGoldMineAnimation, drawBuildFort and drawBaseCount) are identified. Consumers preserve list order, so exact same-owner tie permutation matters. The next step is a fixed-size portable reproduction; no stable sort or secondary key may be substituted.


## Native sorted-base index list — portable implementation — 2026-12-10

Added `SortedBaseData` in `core/game/sorted_base_data.hpp` with a fixed 100-index result and the exact paired ARMv6/ARMv7 introsort/heap-fallback path. All 100 BASE_DATA +0x04 owner values are included, even for vacant records. `MapRouteRuntime` initializes the list at construction and refreshes it only through the explicit `updateSortedBaseData()` call. Four focused test groups cover duplicate-owner golden order, post-owner-write stale cache vs explicit refresh, vacant-row inclusion and heap-fallback ties. No rendering consumer has been changed in this step.


## Sorted-base consumer integration boundary — 2026-12-10

The four original consumers (drawBase, drawGoldMineAnimation, drawBuildFort and drawBaseCount) are not represented in the current portable source tree. No renderer or BaseUser UI is available to adapt. The exact Game +0xA408 order is exposed through `MapRouteRuntime::sortedBaseIndices()`; adding placeholder consumers would not validate native presentation parity. CI #1377 passed after the sorted-base implementation.


## SetBaseUser difference-only notifications — implementation — 2026-12-10

`prepareSetBaseUserNotificationRequests` now returns the native EventCheck(4,5,newOwner,0) request for owner changes and the raw-type-gated PopupSetIn request for types 1..6. It is read-only; external engine callbacks remain external. Three integration groups cover arguments/order, type filtering, same-owner skip and invalid inputs. CI #1379 passed both Python and native jobs with 64 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups.


## SetBaseUser phase composition — implementation checkpoint — 2026-12-10

Added a two-phase SetBaseUser boundary. Phase one captures the base/type/old-owner snapshot and EventCheck/PopupSetIn requests. Phase two requires external notification dispatch, rejects stale snapshots, applies Cannon cleanup and common owner/Sally core, then returns ordered SetNewHead, Field HQ, ArmySpeed, BGM and sorted-base continuation data. Three focused integration groups cover callback gating, successful continuation ordering and stale-token atomicity. The actual engine-owned callbacks remain external.


## Two-phase SetBaseUser composition — CI verified — 2026-12-10

CI #1381 passed both Python and native jobs for `f6694f35dc329cb6bf118226b0f21eb0dd46f3ee`. Native output: 67 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups. The phase-one notification gate, phase-two Cannon/owner/Sally composition and stale-token check are covered. The remaining unresolved SetNewHead call is now the next bounded native body to trace; current code still returns it as an external request.


## SetNewHead — candidate list construction — 2026-12-10

First paired ARMv6/ARMv7 fact saved: SetNewHead calls MakeBaseList(previousOwner). MakeBaseList scans BASE_DATA rows 0..99 in flat-index order, compares only owner +0x04, appends matching indices to Game +0xA898, and writes count to Game +0xA894. It does not filter by occupied/type +0x00. The same candidate order is built in both slices. Candidate scoring and selection remain Open.


## SetNewHead — ARMv6/ARMv7 body reconstructed — 2026-12-10

The paired selection body is now fully characterized. MakeBaseList collects old-owner indices in ascending order without a type filter. Per-candidate score is old-owner garrison soldiers, plus `trunc(GetSoldier(oldOwner)/10)+4` when GetChain(candidate,changedBase) finds an occupied linked target; a candidate equal to the old owner's Field-HQ target receives score zero. Empty candidate list writes STATE_DATA +0x04=-1 and returns without EventCheck. A sole candidate matching Field-HQ is promoted directly and clears +0x10/+0x3C[8]. Otherwise strict-greater max selection keeps the earliest/lower index on ties; EventCheck(2,5,currentHead,oldOwner) follows. Both slices use the same flow and signed /10 implementation. Next: portable request/result projection with explicit GetSoldier aggregate input.


## SetNewHead native selection projection — implementation — 2026-12-10

Added `selectPreviousOwnerSetNewHead` to MapRouteRuntime. The helper accepts explicit GetSoldier(oldOwner), builds old-owner candidates in ascending base index, reproduces base soldier scores, GetChain adjacency bonus, Field-HQ zero-score/single-candidate promotion, strict maximum/tie behavior and native empty/all-zero branches. It returns optional STATE_DATA writes, Field-HQ clear values and EventCheck data without mutating state or invoking callbacks. Seven focused MapRouteRuntime groups were added. The next step is wiring the projection into the existing two-phase SetBaseUser continuation using explicit GetSoldier inputs.


## SetNewHead / SetBaseUser phase-two integration — 2026-12-10

The two-phase SetBaseUser API now receives an explicit four-state GetSoldier aggregate array and exposes `PreviousOwnerSetNewHeadSelectionResult` in its phase-two result beside the legacy call request. This preserves the complete native SetNewHead score and write requests while keeping external EventCheck/STATE_DATA application caller-owned. Neutral previous owners do not index the aggregate array.


## SetNewHead linked candidate through phase-two composition — 2026-12-10

CI #1387 verifies the positive GetChain candidate path through the full SetBaseUser phase-two result. Candidate base 0 links direction 2 to captured base 8; garrison 1 plus GetSoldier total 11 gives score 6, selection writes head base 0 and returns EventCheck(2,5,0,0). The separate SetBaseUser Field-HQ request for base 8 is preserved. Next tests cover the sole-Field-HQ-target candidate special case and neutral previous owner.


## SetNewHead phase-two branch coverage and legacy result cleanup — 2026-12-10

CI #1390 passed the preceding HEAD: 76 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. Added phase-two checks for the sole Field-HQ candidate promotion/clear/EventCheck branch and for neutral previous owner without GetSoldier array indexing. The duplicate legacy SetNewHead call-request result was then removed from the phase-two API; the callsite predicate is now a status-only validation helper, while `selectPreviousOwnerSetNewHead` is the single complete result. Final CI for this cleanup is pending.


## SetBaseUser post-SetNewHead gate — implementation — 2026-12-10

Added a generation-checked phase-three continuation. It requires external acknowledgement of the optional SetNewHead state writes and EventCheck, rejects stale/replayed phase-two results, verifies the changed base and candidate list, rechecks the BGM calculation, preflights every ArmySpeed update before mutations, then applies the parent Field-HQ clear and commits movement changes in native slot order. It returns BGM and the final sorted-base refresh gate. Two new native groups cover stale phase-two state and all-candidate speed atomicity. Final CI is pending.


## STATE_DATA continuation projection contract — 2026-12-10

The next implementation is deliberately limited to STATE_DATA +0x00 teamIndex, +0x04 main-head base, +0x10 Field-HQ target and +0x3C[8] duration. Seed provenance is recorded: +0x04 from signed map bytes 25..28, +0x00 from unsigned bytes 7..10 only under SetRegulation bit 0x04, while +0x10 and +0x3C[8] have no modeled initial map source. All unknowns stay optional; other state words remain opaque.


## StateDataRuntime four-field seed projection — 2026-12-10

Added the narrow StateDataRuntime class. It seeds +0x04 from signed map bytes, conditionally seeds +0x00 from unsigned SetRegulation bytes only under bit 0x04, and preserves absent +0x10/+0x3C[8] as optional. Other STATE_DATA words/arrays remain opaque. One native test group verifies seeding, unsigned sentinel preservation, unknown fields and targeted Field-HQ clearing.


## StateDataRuntime wired into SetBaseUser phase continuation — 2026-12-10

Phase two now resolves teamIndex (+0x00), previous main-head (+0x04) and Field-HQ target (+0x10) through the owned StateDataRuntime. Missing values are rejected before mutations. `applySetNewHeadStateWrites` commits the optional +0x04 update and special +0x10/+0x3C[8] clear to the projection; phase three validates the stored state and applies the separate changed-base Field-HQ clear through it. The raw integer-reference parameters and state-write boolean acknowledgement are removed. A new test covers unknown-state-data atomic rejection. CI #1397 passed with 80 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## STATE_DATA suspend packed layout — ARMv6/ARMv7 verified — 2026-12-10

Directly compared the original archive's ARMv6 and ARMv7 suspendSave/suspendLoad loops. Each STATE_DATA contributes 40 signed 32-bit words (160 bytes): +0x00, +0x04, +0x08, +0x0C, +0x10, +0x14, +0x24, +0x28[5], +0x3C[10], +0x64[8], +0x84[10]. The in-memory record stride remains 0xAC; +0x18..+0x23 are omitted from the packed payload. All four records are saved/restored with the same order on both architectures. This corrects the earlier incomplete scalar list which omitted +0x00 and +0x24. Exact addresses and packed word indices are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`.

All StateDataRuntime fields (+0x00/+0x04/+0x10/+0x3C[8]) are included; +0x24 and all other non-projected words must be kept opaque. Next: implement a lossless 40-word record snapshot/overlay adapter, with no fabricated full record when no suspend snapshot was restored.


## Lossless StateDataRuntime suspend adapter — implemented — 2026-12-10

Added an exact 40-word `StateDataSuspendRecord` and per-state optional raw snapshot retention. The adapter maps only the fields and arrays present in the native packed record; +0x18..+0x23 remain unmapped. Restore seeds the four StateDataRuntime values from packed word indices 0, 1, 4 and 20. Export overlays only those four fields onto the original packed snapshot; all other words remain unchanged. Without a restored snapshot it returns unavailable instead of inventing opaque values. Four native test groups added; CI pending.


## StateDataSuspendRecord adapter — CI verified — 2026-12-10

CI #1401 passed both Python and native jobs for main SHA `4ef752c521df7d8a34531eb839090e3c00e79b19`. Native output: 84 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters test groups. Four new tests validate packed offset mapping, exact opaque-word preservation, no synthesized record from MapState-only input, and atomic invalid-length/state rejection. The next bounded check is the outer suspend payload cursor surrounding the 160-word four-state block.


## Outer STATE_DATA suspend cursor — ARMv6/ARMv7 — 2026-12-10

Confirmed the per-state records form an inline 160-word segment in the larger suspend vector. Save appends through the current vector back-insert iterator; load consumes from its current input cursor. There is no state-block length marker and no fixed absolute vector offset at the loop. Both architectures process four state records from Game +0x5450 to +0x5700 with +0xAC source/destination stride, then fall through to the next payload section. This supports a cursor-relative 160-word block adapter, not an outer absolute-offset parser.


## Four-state cursor-relative suspend block adapter — implemented — 2026-12-10

Added atomic StateDataRuntime block restore/export methods for the native inline 160-word segment. Restore stages all four records before mutation. Export requires four original snapshots and stages all output before writing. The API accepts the caller's current cursor, with no global payload offset assumption. Two integration tests cover row ordering, lossless field overlays and atomic invalid/incomplete cases; CI pending.


## Four-state suspend block adapter — CI verified — 2026-12-10

CI #1404 passed Python and native jobs for `f0136d248a3882afae28635f91c63e2d56da9a30`. Native output: 86 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. The cursor-relative 160-word four-state restore/export is atomic across all records and all output words. The remaining narrow check is restore-vs-map seed precedence in suspendLoad.


## suspendLoad map-seed precedence — ARMv6/ARMv7 and regression test — 2026-12-10

Both suspendLoad implementations call GameStart(true) before the STATE_DATA restore loop. GameStart calls initState() and LoadMapData(true) (V7 0x37F28/0x37F34; V6 0x3907C/0x39088); the packed record loop begins later (V7 0x38D64; V6 0x39F34). Thus suspend words 0/1/4/20 overwrite map seed values and restore the two previously unknown Field-HQ values. Added a four-state regression test that verifies this precedence and exact 160-word re-export. Native MapRouteRuntime suite grows to 87 groups; CI pending.


## StateDataRuntime / suspend state — current verified summary — 2026-12-10

The four projected fields have distinct provenance: MapState supplies +0x04 and conditionally +0x00, while +0x10 and +0x3C[8] have no MapState seed. This does not mean they are absent from suspend: both ARM architectures call GameStart(true) → initState → LoadMapData(true) before restoring the 40-word STATE_DATA records, which then overwrite +0x00/+0x04 and restore +0x10/+0x3C[8]. The portable adapter retains complete raw records and supports atomic cursor-relative 160-word four-state blocks. CI #1408 passed both `python-tests` and `native-progression-tests` for main SHA `13876872febaa68147fea63b5b578fd6c11e264e`; native output is 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. No outer suspend-vector owner is present in the portable tree, so the 160-word adapter remains a caller-cursor integration boundary.


## Latest implementation verification — 2026-12-10

CI #1409 passed both `python-tests` and `native-progression-tests` for main SHA `93938449226170f78f71deda4143b45cbf7f953e`. Native job: 227 test groups passed, including 87 MapRouteRuntime, 7 BaseRuntimeState and 5 StateBaseTypeCounters groups. The STATE_DATA suspend adapters remain verified as cursor-relative core helpers; the outer suspend-vector owner is absent, so integration remains blocked at that exact boundary. The frozen research-only estimate remains approximately 70%; this CI result does not change it or imply playable-port readiness.


## Latest documentation checkpoint — 2026-12-10

CI #1410 passed both `python-tests` and `native-progression-tests` for main SHA `0a154c2fbaec381e46243edb0089d08f97ba4ec0`. This documentation-only validation does not alter the frozen approximately 70% research baseline and does not change the playable-port status. Integration of the 160-word STATE_DATA block remains gated on the real outer suspend-vector owner.

## Latest documentation / CI checkpoint — 2026-12-10

GitHub Actions #1411 passed for main SHA `cc982cc5b4f36d660f80fb198e041d93544356ee`: 52 Python tests and 227 native test groups passed. The commit only changed documentation; the native runtime code and its integration boundary are unchanged. The portable tree still has no outer suspend-vector owner or `Scene::Game::suspendLoad` caller, and no open PR or issue supplies one. The research-only estimate remains frozen at approximately 70%; this CI result does not imply full simulation or playable-port readiness.

## Confirmed implementation boundary — battle casualty state application — 2026-12-10

The existing `battle::tryApplyCoalitionLosses` kernel and the `MapRouteRuntime` base/dispatch/state projections are separate components: the runtime currently projects SetBattle handoff but does not yet invoke the casualty kernel or commit its losses to BASE_DATA. The next implementation increment is the narrow caller-driven adapter in `docs/BATTLE_RUNTIME_INTEGRATION_NOTES.md`; no new reverse-engineering task is being opened. The frozen research-only estimate remains approximately 70%.

## Implementation checkpoint — BattleRuntime base-local casualty application — 2026-12-10

The tested `battle::tryApplyCoalitionLosses` kernel is now connected to `MapRouteRuntime` by `applyBattleCasualtiesAtBase`. The adapter uses live soldier/dispatch/team projections, keeps pending-send unchanged, preserves neutral slot behavior and stages updates before commit. CI #1415 passed 232 native test groups and 52 Python tests for main SHA `199211f352d43c5d0ab6219de75cbc1ee664db6a`. This is a bounded implementation increment; the frozen research estimate remains approximately 70%, and no full combat loop or playable port is claimed.

## Implementation checkpoint — two-sided battle-round calculation — 2026-12-10

calculateBattleRound now composes the documented arithmetic and random-trial kernels into a caller-driven, read-only two-sided pass. Both original GetUpParam slice profiles are kept distinct. The function accepts Game/STATE_DATA external state and a caller-owned engine rather than inventing missing state or a seed. CI #1418 passed 236 native test groups and 52 Python tests for main SHA 92951d59b1f2cfa8c10af59a79c97fbd14e10716. Research remains frozen at approximately 70%; this is implementation progress, not a full combat loop or playable port.

## Implementation checkpoint — atomic two-sided casualty application — 2026-12-10

applyBattleRoundCasualties connects the two-sided calculated round to live MapRouteRuntime state through a stale-snapshot-checked transaction. It computes both sides against the same pre-round values, rejects overlapping faction slot sets, and commits only after both loss kernels succeed. CI #1421 passed 239 native test groups and 52 Python tests for main SHA eb99aedc01c93fe6cc28da4d6abf2cf81f019d9a. This remains a partial battle runtime, not a complete battle lifecycle or playable port; the research estimate remains frozen at approximately 70%.

## Implementation checkpoint — post-casualty battle outcome classification — 2026-12-10

evaluateBattleRoundOutcome now provides the native GetTotalSoldier branch classification over MapRouteRuntime state without mutating it. It distinguishes attacker elimination, continued battle, and defender elimination requiring separate settlement. CI #1423 passed 242 native test groups and 52 Python tests for main SHA ed51c34eeca59002eed3164e6de0d5d73cbeeb46. This remains a partial battle runtime; the frozen research estimate remains approximately 70%.

## Implementation checkpoint — non-settlement battle outcome field transitions — 2026-12-10

applyBattleRoundOutcomeBaseFlags revalidates the read-only GetTotalSoldier outcome before writing the confirmed base-local +0x1C/-1 or +0x20/0 transition. It does not perform defender settlement. CI #1425 passed 246 native test groups and 52 Python tests for main SHA c83ac25cf36f48828d255d5e86fc2d999b356e5e. The research estimate remains frozen at approximately 70%.

## Implementation checkpoint — ordered defender settlement planning — 2026-12-10

buildBattleSettlementPlan now represents the verified ordinary-capture and Sally settlement request order without invoking engine callbacks or mutating runtime state. The planner preserves pending-send nonzero semantics and the two Sally branch gates as explicit inputs. CI #1427 passed 251 native test groups and 52 Python tests for main SHA 2bdcde30ca3d5517f28876d73cf75e83ff1d7e2b. Research baseline remains frozen at approximately 70%.


## Engine architecture reference checked — 2026-12-10

The supplied CRO-U 0.7.4 repository confirms a practical C++17 / SDL3 / platform-adapter architecture, including a renderer-device boundary, a script host interface, and isolated lifecycle/input cancellation. It is an architecture reference only: its GPL-2.0 source code was not copied and its game logic/timing are not applicable. Hills and Rivers Remain's confirmed update cadence remains one Game update per native drawView callback with no established fixed frequency. The frozen research-only estimate remains approximately 70%; this is implementation planning, not a change to the research denominator.


## PVR v2 binary loader path closed for the retained executable — 2026-12-10

ARMv6 and ARMv7 agree on the PVR v2 header offsets, accepted format bytes 24/25, RGBA PVRTC GL format mapping, mip-size arithmetic, mip-level table and compressed upload call. The executable retains map PVR filename templates, but the current Library bundle has no .pvr payloads. A bounded portable header/mip parser is implemented and seven synthetic test groups pass locally. Actual asset validation and the downstream PNG/GL state contract remain open. This is implementation progress; the frozen research-only estimate remains approximately 70%.


## Generic clip helper geometry — paired disassembly confirmation — 2026-12-10

The ARMv6 and ARMv7 implementations of ipl::pushClip/popClip were compared instruction-by-instruction. pushClip consumes only CGRect y and height, submits the two equations (0,+1,0,-y) and (0,-1,0,y+height), then enables CLIP_PLANE0/1. This is a y-band clip, not a full rectangle. popClip disables the two planes and stores/restores no prior clip state. Direct callers are EventText::drawRight and EventText::drawLeft. Caller cleanup pairing remains open. Research-only coverage baseline stays frozen at approximately 70%; this is a finite renderer subtask, not a new denominator.


## EventText clip caller follow-up — 2026-12-10

Both generic pushClip callers were verified through normal and SjLj unwind exits in both slices. Normal cleanup disables both clip planes and GL_COLOR_ARRAY. Unwind cleanup disables the clip planes, then resumes unwinding without a local GL_COLOR_ARRAY disable. The two caller CGRects are now known, including drawLeft's dynamic y = 228 - signed32(EventText+0x20). See RENDERER_NATIVE_PATH_AUDIT.md section 22. Research coverage baseline remains frozen at approximately 70%.


## Active workstream clarification — 2026-12-10

Reverse-engineering of the generic clip helper and EventText caller cleanup is recorded through docs/RENDERER_NATIVE_PATH_AUDIT.md section 22. This workstream is now paused as renderer backlog. The active queue returns to engine implementation: connect SDL3 ApplicationHost to GameEngineRuntime via a concrete GameApplicationHost, with neutral event/lifecycle forwarding and one native-derived engine frame per SDL iteration. The frozen research-only estimate remains approximately 70%; implementation readiness is tracked by shipped artifacts and CI, not by this percentage.


## Engine implementation checkpoint — outer ManagerRuntime — 2026-12-10

The portable outer scene owner is implemented and CI-verified. ManagerRuntime owns a shared-scene registry and reproduces the confirmed pause/pending-transition/active-scene/updateFps/draw order. GameEngineScene adapts the already-tested GameEngineRuntime. CI #1491 passed: 286 native groups, 52 Python tests and SDL3 CTest 2/2. The research-only coverage estimate remains frozen at approximately 70%; this is implementation progress, not an update to that metric.


## Engine integration checkpoint — GameApplication session projection — 2026-12-11

A source audit confirmed that no additional initializer is needed between Free Map loading and existing runtime projections: GameApplication owns the selected MapState; GameEngineRuntime constructs MapRouteRuntime; MapRouteRuntime constructs StateDataRuntime, BaseRuntimeState and StateBaseTypeCounters and updates SortedBaseData. The +0x04 head-base map seeds are unconditional; +0x00 team indices are conditional on SetRegulation control bit 0x04; Field HQ fields remain unknown without suspend/runtime input. BaseRuntimeState seeds only type, owner and neutral soldier slot. The constructor path was already present; the change adds end-to-end verification rather than a duplicate initializer. This is implementation integration progress, not new reverse-engineering coverage; the frozen research-only estimate remains approximately 70%. CI #1500 passed on code/test SHA `a2b2e1c2654513d032b955d5363c3514edae3748`: 293 native groups, 52 Python tests and SDL3 CTest 3/3.


## Portable process-9 sub-operation — TurnEndFunc countdown — 2026-12-11

Added GameTurnCountdownRuntime from the ARMv6/ARMv7-confirmed Game +0xA744 behavior. This is implementation of a previously researched primitive, not a new binary discovery. It preserves the exact network-client early return, zero-only logical turn-end request, <= -7 to 400 tail rollover, and suspend overwrite of GameStart seeding. The frozen research-only estimate remains approximately 70%. Six strict test groups and CI workflow integration are added; validation pending.


## Portable process-9 sub-operation — TurnEndFunc countdown — CI verified — 2026-12-11

GameTurnCountdownRuntime implements the already-researched Game +0xA744 countdown primitive. CI #1512 passed on exact SHA `0805826c0519ddb0465b56f3a903ec600d7d4ccf`: 299 native groups, 52 Python tests and SDL3 CTest 3/3. No new reverse-engineering percentage is claimed; the frozen research-only estimate remains approximately 70%. The complete process-9 handler and live native callback owner remain absent.


## Portable process-9 sub-operation — generic effect timer pass — 2026-12-11

Added GameTurnEffectTimerPass as an isolated implementation of previously researched TurnEndFunc timer behavior. It decrements only positive STATE_DATA +0x3C slots 0..4 and BASE_DATA +0x30, preserves logical-turn and unused timer slots, and returns Speed-up expiry state. This is not new research coverage; the frozen research-only estimate remains approximately 70%. Six strict test groups and a CI workflow step are added; validation pending.


## Portable process-9 sub-operation — Script timer update — 2026-12-11

Added GameScriptTimerPass from the ARMv6/ARMv7-confirmed TurnEndFunc tail. Timer-on gating, count direction, caller-supplied maximum, zero clamp and type-5 EventCheck request are implemented as a standalone projection. This is implementation of researched behavior, not new binary coverage; research estimate remains frozen at approximately 70%. Six strict test groups and CI integration are added; validation pending.


## Portable TurnEndFunc sub-operations — CI verified — 2026-12-11

The +0xA744 countdown, generic STATE_DATA/Shield timer decrement and Script timer tail now have separate portable helpers with six native test groups each. CI #1515 passed on exact SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26`: 311 native groups, 52 Python tests and SDL3 CTest 3/3. This is implementation of previously researched behavior, not new reverse-engineering coverage; the frozen research-only estimate remains approximately 70%. Process 9 and the live engine callback owner remain unimplemented.


## Portable Speed-up expiry army refresh — CI verified — 2026-12-11

The already-researched TurnEndFunc follow-up is now implemented as `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires`: fixed 30-row ARMY_DATA scan, matching owner, +0x1C >=0, and ordered SetArmySpeed(false) calls with timer zero. Four new native groups passed CI #1520 on exact SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4`: 315 native groups, 52 Python tests and SDL3 CTest 3/3. No new reverse-engineering coverage is claimed; the frozen research estimate remains approximately 70%. The caller still needs to connect the timer transition to this runtime method.


## Portable logical turn Bomb / Field-HQ timer transition — 2026-12-11

Added `LogicalTurnTimedBaseEffects` from previously documented ARMv6/ARMv7 `turnEnd()` behavior: +0xA850 gate, entered-state mask, Bomb slot-7 expiry and Field-HQ slot-8 AddSoldier request/decrement/clear. This is implementation of researched behavior, not new binary coverage; research baseline remains approximately 70%. Six strict test groups and CI integration are pending.


## Portable logical turn Bomb / Field-HQ timer transition — CI verified — 2026-12-11

Added a separate implementation of the ARMv6/ARMv7 `turnEnd()` Bomb/Field-HQ duration block. CI #1522 passed on exact SHA `5521894f7c4141826c3d345950d60c7ba7c2c3c4`: 321 native groups, 52 Python tests and SDL3 CTest 3/3. This is implementation of previously researched behavior, not new reverse-engineering coverage; the frozen research estimate remains approximately 70%. Actual event/audio/army/special-base callbacks and complete process 9 remain unimplemented.


## Portable native AddSoldier algorithm and commit — CI verified — 2026-12-11

Added the complete AddSoldier value transition from the original ARMv6/ARMv7 bodies. It reproduces owner-dependent minimum, per-base 999 cap, faction-wide GetSoldier total (all occupied BASE_DATA rows and all 30 owner-matching ARMY_DATA rows), then mode-2 100 combined Sally cap using Game +0xA698/+0xABB8, followed by the +0x8C delta write. Nine strict tests passed CI #1527 on exact SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native C++ groups, 52 Python tests and SDL3 CTest 3/3. This is implementation of already-researched behavior, not new binary coverage; research estimate remains frozen at approximately 70%. The live turnEnd caller remains unimplemented.


## Portable Fort / Gold Mine logical-turn runtime — CI verified — 2026-12-11

Direct constructor inspection confirmed BASE_DATA +0x24 and Shield +0x30 seed to zero in ARMv6 and ARMv7. The existing BaseRuntimeState unknown Fort-only +0x24 projection is now generalized to a raw type-specific turn-end counter, and `MapRouteRuntime::applyTurnEndFortAndGoldMine()` implements owned Fort 5→1 (>4 after increment) followed by Gold Mine 6→7 (>2 after increment), with state counter transfers. Five strict groups passed CI #1537 on exact SHA `478ed1c02b62453a3dfa5c516c5432e357737af6`: 339 native groups, 52 Python tests and SDL3 CTest 3/3. This is implementation of already researched behavior, not a new binary discovery; the frozen research estimate remains approximately 70%. The live turnEnd caller and PopupSetIn/sound dispatch remain open.


## Portable entered-state turnEnd reinforcement orchestration — CI verified — 2026-12-11

The already-researched entered-state portion of `turnEnd()` is now connected in a caller-driven runtime method: Bomb slot-7 timer, per-state reinforcement calculation, primary-HQ AddSoldier, active Field-HQ AddSoldier with the same amount, and Field-HQ expiry clear. It consumes explicit native slice/Game mode/entered-state/Sally inputs and a complete 30-row ARMY_DATA snapshot; it does not infer a complete Game owner from route-only projections. Four strict groups passed CI #1553 on exact SHA `99ac4a9e45bbda44d2f309f0325515b6e853d21b`: 344 native C++ groups, 52 Python tests, SDL3 CTest 3/3. This is implementation of already-researched behavior, not new binary coverage; research estimate remains frozen at approximately 70%. The live process-9/turnEnd caller and non-entered-state callbacks remain open.


## Portable STATE_DATA Bomb variant projection — implementation checkpoint — 2026-12-11

`StateDataRuntime` now projects Bomb variant `STATE_DATA +0x0C` alongside target `+0x08` and timer slot 7. The constructor default is zero; UseItem writes the item tier 0/1/2; Bomb resolution leaves the variant word intact after clearing target/timer. Suspend restore imports the raw variant and suspend export overlays the live projected value, preserving all other packed words. Strict native regression coverage includes default seeding, UseItem-style target/variant/duration update, arbitrary restored variant values and export overlay. This is a persistence/runtime projection fix based on existing ARMv6/ARMv7 research; the reverse-engineering estimate remains frozen around 70%.

## Portable BASE_DATA world-coordinate and Bomb point projection — CI verified — 2026-12-11

A direct ARMv6/ARMv7 disassembly comparison closed the source of BASE_DATA +0x84/+0x88: MapData::indexToMatrix maps index to a 10×10 column/row grid, and LoadMapData calculates the world floats from that grid. `BaseRuntimeState` retains those values for every record; Bomb expiry now resolves target indices to world-position requests. Three strict groups passed CI #1560 on exact SHA `a30506a189fea26118b1767dbd13244b65fdf66b`: 347 native groups, 52 Python tests and SDL3 CTest 3/3. This is implementation of already-researched behavior, not a new binary-coverage percentage change; reverse-engineering estimate remains frozen around 70%. BombAnimation playback remains open.


## Portable updateBombItem five-slot resolution — CI verified — 2026-12-11

Direct inspection of the original universal Mach-O closes `Scene::Game::updateBombItem()` for both ARMv6 and ARMv7. The two slices share the same state/slot order and behavior. The resolver is implemented in `MapRouteRuntime::applyBombItemUpdateAfterAnimation()`, with raw Game fields in `BombItemRuntimeState`.

The portable pass covers: Game +0xA806 / BombAnimation-list gate input; all four STATE_DATA rows in order; tier 0/1/2 arithmetic from +0x0C; Sally temporary-army addition only for active state 0; one shared removal value across physical soldier slots 0..4; owner-slot clamp to n-1 at the slot's position in the walk; raw +0xA808/+0xA80C counter additions and upper cap 99999; ordinary direct soldier/dispatch subtraction without a universal zero floor; the active Sally slot's owner-specific garrison clamp, provisional ARMY_DATA reduction and dispatch-pool recomposition; partial ArmyInit, conditional Game +0xA800 clear and +0xA698 clear; BASE_DATA +0x1C validation against the corresponding BASE_DATA soldier slot (not ARMY_DATA); STATE_DATA target/timer clear; retained Bomb variant and final +0xA806 clear.

Five strict MapRouteRuntime groups cover the three Bomb variants/slot order, the allied-owner Sally zero-floor branch, the active-owner Sally minimum-one branch, provisional ArmyInit/flag cleanup, the BASE_DATA attacker-marker check, and both counter accumulators' saturation. CI run [48739795849](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48739795849) passed on exact source/test SHA `6b0173ce05e8044a082efdf592d32b3f8ba3e8a2`: all 352 native checks reported across the native executables passed, including 105 MapRouteRuntime groups; Python 52/52; SDL3 CTest 3/3.

This completes the portable five-slot resolver and its regression coverage, not the live Game/update integration. The host must still call BombAnimation::update(), reproduce/supply its queue/list gate, map the live Game and ARMY_DATA values into the runtime state, then call the resolver. BombAnimation resource loading/playback and the actual Scene::Game::update callback remain outside this component. The separate turnEnd() timer/target-position producer also remains a distinct operation. The project-wide coarse reverse-engineering estimate is not recalculated by this isolated function trace.


## Process-9 Bomb resolver integration point — confirmed — 2026-12-11

Paired disassembly confirms the exact GamePlay insertion point for the portable Bomb resolver: `updateLavaAnimation()` → `updateBombItem()` → `WarInfo::update()` in both ARMv7 (`0x30DE4 / 0x30DEC / 0x30DF8`) and ARMv6 (`0x31E14 / 0x31E1C / 0x31E28`). Inside `updateBombItem()`, the native method checks Game +0xA806, calls `BombAnimation::update()`, then checks the animation collection/list before resolving STATE_DATA. An empty list returns while retaining +0xA806. The technical record is `docs/BOMB_ITEM_RUNTIME.md`.

This closes the native call-site placement only. The portable `GameEngineRuntime` still has no process-9 handler, and `GameEngineHost` has no BombAnimation update/list service or live Game snapshot contract. No live integration is claimed; implementation must place the operation inside the process-9 body at the sequence above. Research-only baseline remains frozen at approximately 70%.


## GamePlay post-lava Bomb stage — CI verified — 2026-12-11

`GameEngineRuntime::runGamePlayPostLavaStage()` now composes the paired-architecture-confirmed `updateLavaAnimation()` → conditional `BombAnimation::update()` / native queue gate → `MapRouteRuntime::applyBombItemUpdateAfterAnimation()` → `WarInfo::update()` sequence. `GameEngineRuntime` owns the explicit Bomb and Sally raw-state projections used by this stage. Four new test groups cover inactive flag, empty queue, successful resolution and unknown flag behavior.

GitHub Actions run [48770765235](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48770765235) passed on exact source/test SHA `8fb4271aef247f5acc197e564bdf78b552fc74c7`: 356 native C++ groups total (13 GameEngineRuntime; 105 MapRouteRuntime), Python 52/52 and SDL3 CTest 3/3.

This closes only the post-lava operation boundary. No complete process-9 handler is registered, and no concrete live BombAnimation/Game snapshot/commit host is connected. Research baseline remains frozen at approximately 70%.

## TurnEndFunc per-pass timer snapshot adapter — implemented and CI verified — 2026-12-11

Closed the runtime projection gap for the already-researched process-pass timers. `StateDataRuntime` now restores/exports STATE_DATA `+0x3C[0..4]`; `BaseRuntimeState` exposes BASE_DATA Shield `+0x30`; `MapRouteRuntime` captures the complete 4×5 timer and 100-base Shield snapshot and atomically commits the pure timer transition output. Two new groups passed CI run [48774645630](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48774645630) on SHA `32bff1652638c2072b6f7c75c210e5438da042da`: native 358 groups (MapRouteRuntime 107), Python 52/52, SDL3 CTest 3/3.

The operation returns Speed-up expiry requests and Shield expiry base indices, but does not execute the live SetArmySpeed callback or presentation effects. A complete 30-row ARMY_DATA snapshot remains required before Speed-up army refresh can be wired and claimed complete. This is implementation of existing research; the frozen research estimate remains approximately 70%.

## Portable TurnEndFunc pass coordinator with direct Speed-up refresh — CI verified — 2026-12-11

`GameTurnCountdownRuntime::beginPass()/finishPass()` preserves the native split between +0xA744 decrement and its tail-only -7→400 rollover. `runTurnEndFuncPass()` now composes the network-client guard, exact-zero logical-turn callback, post-turnEnd per-pass STATE_DATA/Shield timer snapshot, direct ARMY_DATA Speed-up refresh, Script timer write-before-EventCheck(5), rollover tail and Network-server zero-boundary SortedBaseData/send callback.

Speed-up expiry is applied directly through `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(state)` in ascending state order; full per-state `SpeedUpExpiryArmyRefreshResult` values are retained. The complete 30-row raw army image is preflighted before countdown mutation whenever a Speed-up may expire or the current invocation reaches logical turnEnd. Missing Army input yields `army_speed_refresh_failed` before +0xA744 decrement/turnEnd; a native row-level SetArmySpeed failure also returns this distinct status and preserves the exact failed-row result. The injected Speed-up host callback was removed.

CI run [48781646168](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48781646168) passed on exact source/test SHA `a090ba8b414fc583923ab094ba34853c60189468`: 372 native groups total (GameEngineRuntime 18; MapRouteRuntime 110; TurnEnd/countdown 12; SpeedUpExpiryArmyRefresh 4), Python 52/52, SDL3 CTest 3/3.

This is still a caller-driven portable coordinator and process-9 shell. The live logical `turnEnd()` callback, native Game/BASE_DATA/STATE_DATA snapshot commit, import of all 30 actual ARMY_DATA rows from the native owner, full native sorted base+army network tail, actual sendTurnEnd and GamePlay/Battle/AI/BombAnimation services are not connected. Research-only estimate remains frozen around 70%.
## Portable process-9 composition shell — CI verified — 2026-12-11

`GameEngineRuntime::runGamePlayProcess9()` now composes the paired-architecture-confirmed GamePlay operation order: updateCharacter → conditional updateComputer (not in mode 5) → TurnEndFunc coordinator → SetGameEnd → per-update BombardFunc → Lava/BombAnimation/list gate/portable resolver/WarInfo. `GamePlayProcess9Host` makes each remaining native owner an explicit callback. Network-client TurnEndFunc early return is handled without incorrectly aborting the surrounding process-9 GamePlay tail.

Three new GameEngineRuntime groups test native local callback order, Network-client continuation after its TurnEndFunc entry return, and explicit failure for unknown required TurnEnd inputs. A further group verifies that unknown Bomb state is not represented as overall process success while WarInfo still runs. CI run [48778371256](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778371256) passed on exact source/test SHA `4a82088766eec0f1fda92dc87cfef78323471e70`: 368 native groups total (GameEngineRuntime 18, MapRouteRuntime 107), Python 52/52, SDL3 CTest 3/3.

The process-9 shell remains caller-driven and is not registered in the GameScene process table. All host operations remain injected; the actual GamePlay/Battle/AI owners, logical `turnEnd()` body, 30-row ARMY_DATA Speed-up integration, SetGameEnd/BombardFunc, BombAnimation/WarInfo services and live native state snapshot/commit are still open. The research-only estimate remains frozen at approximately 70%.

## TurnEndFunc post-turnEnd timer snapshot ordering — CI verified — 2026-12-11

`runTurnEndFuncPass()` still preflights that the process-pass timer snapshot is available before mutating countdown, but it no longer applies that pre-turnEnd copy. After an exact-zero countdown invokes the logical `turnEnd()` host callback, it re-captures STATE_DATA `+0x3C[0..4]` and BASE_DATA Shield `+0x30`, then performs the process-pass timer transition. This preserves the native `turnEnd()`-before-per-pass-loop order when the logical turn-end callback itself changes those fields.

The regression test changes Speed-up slot `[0]` from 1 to 5 and Shield `+0x30` from 1 to 3 inside the logical turn-end callback; the subsequent timer pass commits 4 and 2, while independent state/base expiry requests still fire. CI run [48778833142](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48778833142) passed exact source/test SHA `1786fc2c9dc01bf1cf14a0b47c79b9d5c6a66ca2`: 368 native groups (GameEngineRuntime 18; TurnEndFunc/countdown 11; MapRouteRuntime 107), Python 52/52, SDL3 CTest 3/3.

This closes the timer-snapshot ordering correction only. Live `turnEnd()`/GamePlay callbacks, complete ARMY_DATA and native host integration remain open; the research estimate remains frozen around 70%.

## Live GamePlay host ownership boundary — confirmed by source inspection — 2026-12-11

`GamePlatformServices` is only an SDL event/input-cancellation/surface-restoration interface. `GameApplicationHost` forwards those operations and advances `ManagerRuntime`. `GameApplication` owns the portable `GameEngineRuntime` and scene/manager/SDL wrappers but accepts `GameEngineHost`, `ManagerRuntimeHost` and `GamePlatformServices` from outside; there is no owned native Game object.

`GameEngineHost` currently covers only flag animation, dialog, map texture, start animation, EventCtrl, Script-running state and current-scene draw. It cannot provide GamePlay/Battle/AI/turnEnd/SetGameEnd/Bombard/BombAnimation/WarInfo callbacks or a live Game/STATE_DATA/BASE_DATA/ARMY_DATA snapshot/commit. Thus `GamePlayProcess9Host` remains an injectable contract; no real implementation can be bound from the current SDL host layer. This is a confirmed architecture boundary, not a code/test failure. Do not move game rules into `GamePlatformServices`.

## Complete native ARMY_DATA image and strict Speed-up refresh — CI verified — 2026-12-11

`MapRouteRuntime` now bulk imports/exports exactly 30 native ARMY_DATA rows × 14 raw words, accepts owner -1 empty rows, and exposes a complete-image predicate. TurnEnd Speed-up expiry now rejects any size other than 30 and any unconfigured row before applying SetArmySpeed(false); it no longer truncates or skips unknown optionals. SetBaseUser's distinct raw-type-2 collector was left unchanged to avoid broadening this integration patch into its separate caller contract.

Three new MapRouteRuntime groups and updated SpeedUpExpiryArmyRefresh fixtures passed CI run [48780786172](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48780786172) on exact SHA `ff57371641d6e6bd5d684a519350a6d43a01cd5d`: 371 native groups total, Python 52/52, SDL3 CTest 3/3. This closes complete raw army image transport and the strict expiry primitive, not yet its TurnEnd coordinator connection. Research-only estimate remains frozen around 70%.

## Complete native BASE_DATA raw snapshot — CI verified — 2026-12-11

`core/game/base_data_native_snapshot.hpp` defines the full `NativeBaseDataSnapshot` as 100 records × `0xB4` bytes with explicit little-endian signed-byte/int32/uint32/float32 operations. `MapRouteRuntime::restoreNativeBaseDataSnapshot()` atomically imports the image and synchronizes current type/owner/soldier/position/counter, map-link/rule/item-drop, reservation-mask, dispatch-pool and pending-send projections. `copyNativeBaseDataSnapshot()` overlays known runtime-owned fields onto retained original bytes; unmodelled/padding bytes remain unchanged.

Three strict MapRouteRuntime groups verify full byte-for-byte import/export, overlays and opaque-byte preservation, and atomic rejection of invalid projection data. CI run [48783782464](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48783782464) passed exact source/test SHA `acb530e957ae758d3aacde485efa17f64aee51e7`: 375 native groups total (MapRouteRuntime 113), Python 52/52, SDL3 CTest 3/3. Full offsets and boundaries are documented in `docs/BASE_DATA_NATIVE_SNAPSHOT.md`.

This is a portable raw snapshot bridge, not a live Game-world adapter. The caller must still provide/commit actual Game-owned records. The next raw-state gap is the four in-memory STATE_DATA records (`0xAC` each); `StateDataSuspendRecord` remains a separate 40-word persistence projection and cannot substitute for them.

## Complete native STATE_DATA snapshot — implemented and CI verified — 2026-12-11

`MapRouteRuntime` now imports/exports all four in-memory STATE_DATA records as an exact 4 × 0xAC byte image. `StateDataRuntime` retains each complete raw record and overlays only the known team/head/Bomb/Field-HQ fields and selected effect-counter slots. `MapRouteRuntime` overlays the eight state base-type counters at +0x64; once imported from STATE_DATA, those counters remain authoritative if BASE_DATA is imported later. Unknown/unused words remain byte-identical.

This raw image is deliberately separate from the 40-word-per-state suspend codec: importing it does not manufacture a suspend record, and suspend export remains unavailable until the separate suspend input is restored. Three new MapRouteRuntime groups verify exact round-trip, overlay preservation and state-counter ownership across a later BASE_DATA import. CI #1652 passed exact SHA `0a3539182d76fcbd43d22448bc6b406bc386191e`: 375 native C++ groups, Python 52/52 and SDL3 CTest 3/3. Technical details: `docs/STATE_DATA_NATIVE_SNAPSHOT.md`.

The three raw data tables (BASE_DATA, STATE_DATA and ARMY_DATA) are still caller-supplied; this does not attach a live native Game object or complete process 9. The next bounded implementation is one atomic composite map-world snapshot import/export over those three existing raw images. The research-only estimate remains frozen at approximately 70%; this is implementation progress, not a change to the reverse-engineering denominator.

## Atomic composite BASE_DATA / STATE_DATA / ARMY_DATA snapshot — implemented and CI verified — 2026-12-11

`NativeMapWorldSnapshot` now bundles the complete native map-owned tables: 100 BASE_DATA records, four 0xAC STATE_DATA records and all 30 fourteen-word ARMY_DATA rows. `MapRouteRuntime::restoreNativeMapWorldSnapshot()` imports them as one staged transaction, preflights the exact 30-row army table and restores STATE_DATA before BASE_DATA so the imported +0x64 base-type counters remain authoritative. Any rejected component discards the staged copy. `copyNativeMapWorldSnapshot()` similarly writes caller output only after all three exports succeed.

Three new MapRouteRuntime groups verify composite byte round-trip, rollback after a BASE_DATA validation error, and strict army-row count/output-preservation behavior. CI #1653 passed exact SHA `c8a842625c58316d56b75fba21258433252b2d13`: 378 native groups total, Python 52/52 and SDL3 CTest 3/3.

This composes only the portable map-owned tables. Live Game globals, Script state, sound/EventCheck, BombAnimation/Bombard and other native host services remain external; process 9 is still unregistered. Next bounded implementation: compose the already-tested entered-state reinforcement/Bomb/Field-HQ work and Fort/Gold-Mine transitions into a caller-driven logical turnEnd() coordinator that preserves the confirmed native order.

## TurnEnd AddSoldier consumes the owned ARMY_DATA projection — CI verified — 2026-12-11

`MapRouteRuntime::copyAddSoldierArmySnapshot()` converts its complete owned 30-row ARMY_DATA table into the AddSoldier owner/+0x08 view. The conversion retains empty owner -1 rows, rejects any unconfigured slot, and only writes output on full success. `applyTurnEndReinforcementPass()` now builds this view internally when primary or Field-HQ AddSoldier will execute; the second caller-owned army list has been removed. Missing data fails as `incomplete_army_snapshot` before any pass mutation.

One new MapRouteRuntime group covers the exact projection/unknown-row behavior; all entered-state pass tests now import the 30×14 raw rows into the runtime rather than creating duplicate AddSoldier input. CI #1655 [48787519194](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48787519194) passed exact SHA `0f639ef8265417385069ff59e15c51e1dd4c4b1d`: 379 native groups, Python 52/52, SDL3 CTest 3/3.

The logical turnEnd() top-level coordinator is still open; entry sound/EventCheck, BombAnimation, Bombard and Fort popup/sound remain explicit host operations. Reverse-engineering estimate remains frozen around 70%.

## Logical turnEnd composition — caller-driven coordinator — CI #1658 verified — 2026-12-11

`core/game/logical_turn_end_runtime.hpp` and `GameEngineRuntime::runLogicalTurnEnd()` now compose the confirmed logical turn boundary over the owned portable map runtime. Game +0xA7F8/+0xA850/+0xA7EC/+0xA7E4 are explicit inputs. The coordinator preflights the entered-state pass and both special-base phases, then executes SE3 → EventCheck(4,1,0,0) → +A7F8 increment → staged Bomb/primary-HQ/Field-HQ updates → optional BombAnimation texture/positions/play and Game +0xA806 write → unconditional Bombard → Fort and per-Fort PopupSetIn/sound15 callbacks → Gold Mine.

The pure-virtual `LogicalTurnEndHost` keeps sound, Script/EventCheck, BombAnimation, Bombard and PopupSetIn as real required host services rather than silent defaults. Three integration tests verify the complete sequence, unconditional special-base tail when +0xA850 closes the entered-state loop, and atomic preflight rejection for incomplete Army data. CI #1658 [48789346378](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48789346378) passed exact SHA `68b4e5226f287aef00cb4664dfc7bc5dd86fb2a9`: 383 native groups, Python 52/52, SDL3 CTest 3/3.

This is a portable caller-driven logical turnEnd coordinator, not a live Game/Script/animation owner. It is not registered in process 9. Actual EventCheck/Script queue, audio, BombAnimation, Bombard and PopupSetIn services remain external; the rest of the process-9 path (BattleFunc, AI, SetGameEnd, WarInfo) is still open. Research-only estimate stays frozen around 70%.

## Engine-owned Game globals and logical turnEnd state — CI verified — 2026-12-11

`GameEngineState` now retains optional Game +0xA7F8 turn count, +0xA850 entered-state gate and +0xA7EC entered-state mask. Existing `dialogExceptionValue` remains the single canonical Game +0xA7E4 selector used by both the outer GameScene dialog gate and logical-turn AddSoldier path.

`GameEngineGlobalsSnapshot` round-trips the selected engine Game fields, Game +0xA744 countdown, BombItem raw fields and the Sally raw projection. `GameEngineRuntime::runLogicalTurnEnd(slice,host)` now reads those engine-owned values and persists the +0xA7F8 increment, rather than receiving a temporary raw Game-fields struct on each call. Unknown values remain optional/unknown.

CI run [48792149649](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48792149649) passed exact source/test SHA `8061ae74381c1f8e5cb9d5c1f9000d19a085325e`: 384 native groups (GameEngineRuntime 22; MapRouteRuntime 118; TurnEnd/countdown 12), Python 52/52 and SDL3 CTest 3/3.

This closes only engine ownership of the selected globals. It is not a complete Game-object byte snapshot or live Game/Script host. Logical-turn sound/EventCheck, BombAnimation, Bombard and PopupSetIn remain pure-virtual external services; process 9 remains unregistered.

## Logical turnEnd composed at TurnEndFunc zero boundary — CI verified — 2026-12-11

`GameEngineRuntime::runGamePlayProcess9(slice,...)` now internally bridges the exact-zero TurnEndFunc callback to its engine-owned `runLogicalTurnEnd(slice, LogicalTurnEndHost&)`. `executeLogicalTurnEnd()` returns bool; a rejected logical-turn preflight becomes `logical_turn_end_failed` before the post-turnEnd process timer pass, Speed-up refresh, Script timer/EventCheck(5), rollover or network send. Success allows the remaining native per-update GamePlay order to continue.

CI run [48793335732](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48793335732) passed exact SHA `a97deca5db88a24a14f28b4638388890b74b679b`: 385 native groups, Python 52/52, SDL3 CTest 3/3.

External audio, Script/EventCheck, BombAnimation texture/positions/play, turnEndBombard, PopupSetIn, Battle/AI, SetGameEnd, BombardFunc and WarInfo services remain explicit host contracts; process 9 is not registered. Research-only estimate stays frozen around 70%.

## Engine-owned Script timer fields — CI verified — 2026-12-11

`GameEngineState` now retains the optional timer flags at Game +0x10/Script +0x0C and timer value at Game +0x14/Script +0x10. The process-9 shell builds its timer input from these engine-owned raw values; `GamePlayProcess9Host::scriptTimerMaximum()` provides the native maximum only for active count-up mode. Missing maximum rejects before countdown mutation, timer-off preserves unknown +0x14 without querying the getter, and Network clients skip the getter before their native early return.

`TurnEndBridge::writeScriptTimerValue()` first commits Game +0x14 into engine state, then calls the required host write; EventCheck(5) follows. The existing globals round-trip includes both raw timer values. CI run [48794965566](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48794965566) passed exact SHA `20594733b4d1d68607c30402cc1779be05779755`: native 387 groups (GameEngineRuntime 25), Python 52/52, SDL3 CTest 3/3.

`Script::getTimerMax()` is no longer an external dependency: the paired-slice constant is implemented in the core timer helper and the Process9 host callback is removed. The live Script object/event queue and EventCtrl scheduling remain unowned. Research-only estimate stays frozen around 70%.

## Script::getTimerMax disassembly — paired slices confirmed — 2026-12-11

The original `Hills and Rivers Remain.zip` Library archive contains a universal ARMv6/ARMv7 Mach-O. The `Script::getTimerMax() const` symbol was resolved and disassembled in both slices. ARMv7 getter `0x6DA50` is `ldr r0,[pc]; bx lr`, reading literal `0x6DA58`; ARMv6 getter `0x6F24C` is the same two-instruction body, reading literal `0x6F254`. Both literal words are `CA 40 13 00` = little-endian signed `0x001340CA` = 1,261,770.

The native TurnEndFunc count-up callsites are ARMv7 `0x2591C` and ARMv6 `0x26770`; each follows the +1 increment and precedes the signed comparison with the returned maximum. The getter reads no instance fields and has no conditional branch or dynamic input. This removes the previously injected max-value dependency and gives an exact portable constant. No research percentage change is claimed.

## Script::getTimerMax constant integrated into portable TurnEnd — CI verified — 2026-12-11

The paired ARMv6/ARMv7 getter result `0x001340CA` is now implemented as `kNativeScriptTimerMaximum` in `core/game/game_script_timer_pass.hpp`. The portable helper no longer accepts an arbitrary maximum argument. `TurnEndFuncScriptRawFields` carries only flags and timer value; `unknown_script_timer_maximum` and the `GamePlayProcess9Host::scriptTimerMaximum()` pure-virtual callback have been removed.

Tests verify the shared literal and the strict count-up boundary at 1,261,770 in both slice-labelled Process9 paths. CI run [48800023379](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48800023379) passed exact source/test SHA `4da96e1ecdd136f24dcdb67fb0375424810c6c64`: 388 native groups (GameEngineRuntime 25; MapRouteRuntime 118; TurnEnd/countdown 12; GameScriptTimerPass 7), Python 52/52, SDL3 CTest 3/3.

The live Script event queue/EventCtrl and production GamePlay host remain open. No research percentage or playability claim changes.

## Portable Script EventCheck/queue owner — native and Python jobs verified — 2026-12-11

Added `core/script/script_event_runtime.hpp` as a small portable Script scheduling projection. It models the active-event field and 16-entry queue, idle ReserveScript activation, first-free insertion, queue[0] promotion/shift on active completion, and the confirmed ScriptStackClear field set. It also implements the EventCheck index-zero scan, injected IsEventAppear and hasWinner gates, type-4 selectors 0/1, and type-5 one-shot/interval timer descriptor mutation. Event types 2/3 remain explicit host predicates; EventCtrl and Script command/resource execution are not claimed.

Queue-full returns `queue_full_fallback_required` with no queue overwrite because the native Tutorial/fallback branch is not ported. Unknown appearance/predicate/winner/timer/descriptor inputs also return explicit statuses rather than being treated as false/empty.

Eleven new ScriptEventRuntime cases were added to the existing native Script timer target. The test binary passed 18 groups total. Workflow [48802413009](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48802413009) passed all three jobs on exact source/test SHA `bee1b6f631d228a0c0f1ff4301743f97f7509bc8`: native 399 groups, Python 52/52 and SDL3 CTest 3/3.

The module is not yet owned by GameEngineRuntime or included in the live Script/MapEvent snapshot. Process 9 remains unregistered; research-only progress remains frozen around 70%.
## Closed reverse-engineering item — Game +0xA808 result accumulators — 2026-12-11

Compared the original universal Mach-O's ARMv6 and ARMv7 code. `Game +0xA808` is `boost::array<int,2>`, not an opaque score word or a BASE_DATA soldier slot. `DamageCalculate()` accumulates (0) opposing-loss credit up to the active state's proportional battle-loss share and (1) the active state's own pre/post battle losses. Both counters saturate at 99,999; `GameStart(false)` resets both. The Sally branch subtracts surviving temporary `ARMY_DATA +0x08` soldiers from the post-round active-state total.

The native `calcSoldierPoint()` formula is:

```text
min(1 + trunc0(40 * A / max(10 * B, 10)), 10)
A = Game +0xA808[0]
B = Game +0xA808[1]
```

`toResultScene()` adds this value to the time score before deriving the result grade/medal. `sendTurnEnd()` serializes both values in index order. Full paired-slice addresses and limitations are in `docs/BATTLE_RESOLUTION_NOTES.md`, section 18.

This closes the field semantics and scoring use; it does not claim that portable BattleRuntime updates these Game-level counters or that the full DamageCalculate/Game loop is complete. The research-only baseline remains frozen at approximately 70%.

## Newly closed paired-slice check — Sally SetBattle ArmyInit ordering — 2026-12-11

ARMv6/ARMv7 disassembly confirms that the Sally `SetBaseUser()` branch passes `Game +0xABB8` as `SetBattle` argument 2. `SetBattle` commits the provisional row's owner/troop count into BASE_DATA battle state, starts the attack animation, and calls `ArmyInit(argument2)` before returning. `SetBaseUser()` clears `Game +0xA698` immediately after the call. Additional direct ArmyInit callers are classified in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 8; Script's expression path uses separate `Game +0xA800`, not +0xABB8.


## Closed reverse-engineering item — Game touch-gauge repeat state — 2026-12-11

Compared `touchMove`, `touchGauge`, `touchEnd`, `updateGamePlay`, and `longTapGauge` in the supplied ARMv6/ARMv7 slices. The `+0xA61C` latch prevents a gauge drag from also becoming map scroll; `+0xA6AC` is a signed per-`updateGamePlay()` repeat counter/sentinel; `+0xA6C8` rebases a negative counter when set. `longTapGauge()` mutates the selected base's pending-send/garrison values and the provisional Sally army's soldier count. A key correction: `touchGauge()` compares `+0xA6C8` against `dispatchPool - 1` in both ownership branches, even though the non-active-owner branch may clamp the amount to the full dispatch pool. `touchEnd()` does not copy `+0xA681` into `+0xA6C8`: on the `+0xA681 == 0` branch it writes zero; on the nonzero branch it clears `+0xA681` and exits before that write. ARMv7 constructor/retry/GameOver reset stores for `+0xA61C/+0xA6C8` are recorded; the equivalent ARMv6 reset-store census remains open. See `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`.


## Closed reverse-engineering item — gauge animation oscillator — 2026-12-11

ARMv6/ARMv7 `updateGamePlay()` traces confirm `Game +0xA6D0` is the ±1 direction for `Game +0xA6CC`. At the `(Game +0xA690 & 3)==0` gate, the phase increments to 4, holds at 4 while direction flips to -1, decrements to 0, then underflows and resets to 0 while direction flips to +1. The exact repeated-endpoint cycle is `0,1,2,3,4,4,3,2,1,0,0`. Rendering consumers are `drawGaugeFrame()` (phase selects 30-unit texture strips) and `drawCharacterCount()` (phase contributes `phase/10*6` to NumberTexture scale). Both slices' constructor and retry reset blocks initialize phase 0/direction +1; GameOver restart delegates to retry. See `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 8.


## Closed reverse-engineering item — `Game +0xA6B0` repeat multiplier consumer — 2026-12-11

Compared `Scene::Game::longTapGauge()` in ARMv6 and ARMv7. Both calculate `q=trunc_s32(dispatchPool/5)`, `delta=low32(M*q)` where `M` is read from Game `+0xA6B0`, add delta to pending-send, apply the active-owner (`dispatchPool-1`) / non-active-owner (`dispatchPool`) pending clamp, copy the result into provisional ARMY_DATA `+0x08`, then subtract the same delta from the selected BASE_DATA soldier count with floors 1 and 0 respectively. The two slices agree; ARMv7 uses `MLS`, ARMv6 uses `MUL+RSB`. The code has two loads of `+0xA6B0` and no direct store. Constructor, GameStart/retry/GameSceneInit, adjacent fill intervals and suspend scalar serialization do not initialize or persist the field. Thus the arithmetic role is confirmed, but its runtime/default value provenance remains Open; the port must not invent a default. See `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 9.


## Closed reverse-engineering item — map pinch and double-tap zoom — 2026-12-11

Paired ARMv6/ARMv7 bodies confirm that the pinch scale uses the *difference* between current and previous two-finger separation, divided by 500 and added to the prior scale, with a 0.5–1.0 clamp. A movement-quadrant equality gate can suppress the scale change. `Game::pinch()` uses the midpoint of the two current world points as the camera focus and updates scale immediately. Double tap is separate: `startZoom()` chooses direction around the 0.75 threshold, while `updateZoom()` moves by 0.1 per eligible process update until 0.5 or 1.0. The stable focus offsets are `Game +0xAB84/+0xAB88` (not +0xABC4/+0xABC8); `zoom()` combines these with the recomputed view-space focus and clamps the camera to current map bounds. Exact functions and addresses are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`. The full `toWorldPoint`/`toLocalPoint`/`worldToViewPos` coordinate-transform reduction remains open.


## Closed reverse-engineering item — map coordinate transform formulas — 2026-12-11

Paired ARMv6/ARMv7 disassembly now confirms the explicit equations for `getScrollQuantity`, `getLeftTopPos`, `worldToViewPos`, `toLocalPoint`, and `toWorldPoint`, plus the scroll delta divisor (200) and exact camera clamp fields. The two point transforms use distinct scale/sine coefficients and are not inverse functions. `Game +0xA7E0` indexes a 40-element `Scene::Matrix`; each record contains a width-table index at +0 and height-table index at +4, used by separate 11-entry integer/float tables. The record values and their BSS population source remain open. Full equations, ARMv6/ARMv7 addresses and next task are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, sections 6–7.


## Camera table extraction checkpoint — StageMatrix backing arrays — 2026-12-11

Extracted the six 11-entry static camera backing arrays directly from both thin Mach-O slices. ARMv6 and ARMv7 arrays are byte-identical. `StageSizeX=[0,0,0,0,0,1247,1407,1567,1727,1877,2047]`; `StageSizeY=[0,0,0,0,0,1023,1215,1311,1471,1599,1759]`. The four float arrays `StageScrollOffsetWidth/Height` and `StageScrollMaxX/Y` are preserved with all decimal values and raw IEEE-754 words in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 7.1. `Scene::StageMatrix` is a BSS `boost::array<Scene::Matrix,40>`: ARMv7 `0x1062A8`, ARMv6 `0x1082A8`; operator[] enforces index <=39 and scales by 8 bytes. Its runtime population function and all 40 record pairs have not yet been identified. Do not model BSS zero-fill as the intended table values.


## Closed reverse-engineering item — complete StageMatrix initializer and contents — 2026-12-11

The ARMv7 global-init thunk at `0x50158` and ARMv6 thunk at `0x51480` are registered in the respective Mach-O `__mod_init_func` sections (`0xFF49C` / `0x10149C`). They pass `(1,0xFFFF)` into `__static_initialization_and_destruction_0` (V7 entry `0x4FAF4`, V6 `0x50E18`). That initializer materializes `Scene::StageMatrix` (V7 `0x1062A8`, V6 `0x1082A8`) and writes all 80 32-bit words sequentially across offsets `0x00..0x13C`, yielding all 40 `(widthIndex,heightIndex)` records. The record pairs are preserved by selector index 0–39 in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 7.3. ARMv6/ARMv7 values and store offsets match exactly. A whole-slice PC-relative direct-reference scan finds exactly the eight stage getters plus this single initializer; no second direct writer was found. This closes the direct StageMatrix writer/content question. The producer semantics and scenario-domain map for `Game +0xA7E0` remain open.


## Closed reverse-engineering item — Game +0xA7E0 selector domains — 2026-12-11

Compared mode-entry writers, Story progression/save-load, suspend resume, LoadMapData, MapData::readPackData, and StageMatrix consumers in both ARM slices. `Game +0xA7E0` is the map/stage index; `Game +0xA7E4` is the separate mode/resource selector; `Game +0xA7E8` is the active STATE_DATA index. Story uses a zero-based 0–9 cursor. Free Map and Network copy a checked 0–39 map ID from FreeModeData. Tutorial and Epilogue set +A7E0=0 but select fixed resources through +A7E4. The mode-selector resource switch and all direct writer addresses are tabulated in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 8. `createSaveData` writes Story cursor+1 while `loadSaveData` restores the stored value without subtracting one; this persistence convention remains unexplained and is promoted as the next bounded task. `suspendLoad` restores +A7E0 from suspend bytes+8; the outbound serializer expression for that first word has not yet been individually paired in this checkpoint.


## Closed reverse-engineering item — StorySlot next-stage cursor — 2026-12-11

ARMv6/ARMv7 control flow confirms that `Game::createSaveData()` writes `Game +0xA7E0 + 1` to StorySlot projection `+0x04`, and returns without saving when current stage index is 9. `Result::show()` calls it in the Story-mode result-entry path while the live cursor still equals the completed stage (eligible index <=8); the later Result fade/next-stage transition does not increment the Game field. Only after the Result completion latch does `Game::updateResult()` increment A7E0 and call `GameStart(false)`. `startStoryGame()` resets A7E0 to zero, `loadSaveData()` restores StorySlot `+0x364` directly, and then `GameStart`/`loadStageTexture` use that value as the next zero-based cursor. The second direct caller, `Result::updateReplaceItemScene()`, refreshes the compact snapshot after a successful item replacement. Exactly two direct callers were found per slice. This resolves the apparent `+1` asymmetry: StorySlot persists the next-stage cursor; no subtraction belongs in load. Exact addresses are in `docs/GAME_MAP_ZOOM_PINCH_NOTES.md`, section 9.


## Closed reverse-engineering item — outer suspend map cursor word — 2026-12-11

`Game::suspendSave()` appends literal 1, literal 0, then a direct pointer to `Game +0xA7E0` as vector element 2 / NSData byte offset `+0x08`. `suspendLoad()` reads `bytes[+0x08]` and stores it unchanged into `Game +0xA7E0` before `GameStart(true)`, so the subsequent `LoadMapData(true)` sees the saved current map/stage cursor. Paired ARMv7/ARMv6 reserve/push/source/store sites are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, outer Game scalar prefix section. This is distinct from compact StorySlot, whose `+1` is the next-stage cursor.


## Outer suspend scalar prefix — elements 3–10 — 2026-12-11

Paired ARMv6/ARMv7 `suspendSave()` and `suspendLoad()` now map the eight words following the saved `Game +0xA7E0` cursor: element3 `A844` process selector; element4 `A7EC` entered-state mask; element5 `A7F0` Free Map difficulty; element6 raw `A7F4`; element7 `A7E8` active STATE_DATA index; element8 `A7F8` displayed/logical turn counter; element9 raw `A7FC`; element10 `A850` entered-state/turn gate. `A844` restores before `GameStart(true)`; elements4–10 after it. `A7E4` is supplied by the `startResumeGame(int)` argument, not serialized. Exact push/read/store addresses and unknown-field cautions are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section “Adjacent outer Game scalar block”.


## Closed reverse-engineering item — outer suspend scalar elements 11–17 — 2026-12-11

Compared the next seven `suspendSave()` pushes and `suspendLoad()` reads/stores in both ARM slices. Element 11 (payload +0x2C) is `Manager::instance()->+0x3C`; it is restored as a local BGM argument passed through `Game::playBgm(int)`, with process-8 (`A844==8`) override to literal 3. Element 12 (payload +0x30) is a projection of Game `+0xA87C`: exactly raw 4 or 5 becomes saved 4, otherwise 0; that normalized word is restored to A87C. Element 13 (+0x34) is raw Game +0xA884; element 14 (+0x38) raw Game +0xA800; element 15 (+0x3C) is a zero-extended LDRB of Game +0xA804 and restores by nonzero→1/zero→0 with STRB; elements 16/17 (+0x40/+0x44) are Game +0xA808[0]/[1]. Exact V7/V6 push, read, and restore addresses are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 3. This closes elements 11–17; continue at element 18.


## Closed reverse-engineering item — outer suspend elements 18–206 — 2026-12-11

Paired ARMv6/ARMv7 traces now map elements 18–46 and the four packed STATE_DATA records at elements 47–206. Elements 18–46 are Game A624; bool[4] A810; int[5] A814; A744; A82C; byte A828; A84C; int[5] A830; int[10] A854. Restore converts the A810 int words to bools and canonicalizes A828 to 0/1. Elements 47–206 contain four 40-word STATE_DATA projections at Game +0x5450/+0x54FC/+0x55A8/+0x5654, advancing by 0xAC. Exact source/push/copy/read/store addresses and payload byte ranges are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, sections 4–5. The next unexamined payload begins at element 207 / byte +0x33C with the per-record BASE_DATA snapshot.

## Closed reverse-engineering item — outer suspend BASE_DATA projection — 2026-12-11

Paired ARMv6/ARMv7 code maps elements 207–3706 as 100 BASE_DATA rows × 35 words (140 bytes) per row, from payload byte +0x33C through +0x39EB. The projection preserves +0x00/+0x04, +0x08[5], +0x8C[5], +0xA0[5], +0x1C..+0x30 (six scalars), and +0x34[4]/+0x44[4]/+0x54[4]. A 100×0xB4 memcpy from Game+0x5700 is only intermediate stack staging; the payload omits ten row words +0x64..+0x88. `suspendLoad()` restores the same 35-word projection to 100 destinations with 0xB4 stride. The critical correction discovered in the paired audit is the third five-word array at +0xA0 (pending-send); it is present in both slices. Exact save/restore addresses and vector indexes are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 6. Next payload begins at element 3707 with the separate ARMY_DATA block.


## Closed reverse-engineering item — outer ARMY_DATA suspend block — 2026-12-11

Paired ARMv6/ARMv7 `suspendSave()` / `suspendLoad()` traces map all 30 ARMY_DATA records at `Game +0x9D50` as 14 consecutive 32-bit words per `0x38` row. The outer vector positions are elements 3707–4126 (bytes +0x39EC..+0x407B); total 420 words / `0x690` bytes. All offsets +0x00 through +0x34 are pushed and restored in order. Special save-only behavior: if byte `Game +0xA698` is nonzero, the staged copy of the provisional row selected by `Game +0xABB8` gets +0x00 and +0x04 set to -1; the live row remains unchanged, and restore writes these saved words without extra normalization. Exact staging, push, loop, and restore PCs are in `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 7. Next outer payload entry is 4127.

## Closed reverse-engineering item — outer camera/auxiliary payload elements 4127–4131 — 2026-12-11

Paired ARMv6/ARMv7 `suspendSave()` stores `Game +0xA644/+0xA648/+0xA64C` as signed integer hundredths (`VCVT.S32.F32(value*100.0f)`), followed by raw `Game +0xA688` and zero-extended byte `Game +0xA88C`. `suspendLoad()` converts the first three signed words to float and divides by 100, restores A688 raw, calls `setScrollLimit(restored A644)`, then normalizes A88C to 0/1 via STRB. Vector positions are E4127–E4131 (bytes +0x407C..+0x408C); Script component data begins E4132 / +0x4090. Exact save/restore ARM PCs are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 8.

## Closed reverse-engineering item — complete Script suspend component — 2026-12-12

Compared `Script::getSuspendSaveData()` and `Script::setSuspendSaveData(int*)` in the supplied ARMv6 and ARMv7 slices. Both produce/consume exactly 72 int32 words in the same order: words 0–3 active/pending prefix; 4–22 raw Script `+0x120..+0x168`; 23–30 raw `+0x14..+0x30`; 31–50 raw `+0x78..+0xC4`; 51–55 signed byte `+0x0C`, word `+0x10`, word `+0xB44`, and two float32 ×100 integer projections from `+0x754/+0x758`; 56–71 all 16 queue slots `+0xC8..+0x104`. Setter restores the same offsets, reversing the float scaling and byte sign-extension. `reserve(100)` is capacity only; it is not the vector size. In the outer Game suspend payload the component is elements 4132–4203 (byte range `0x4090..0x41AC`); next component begins at element 4204 / byte `0x41B0`. ARMv6/ARMv7 getter/setter and outer append/restore call sites are in the two technical notes. The older four-word-only description was an incomplete prefix and is superseded by this full mapping.


## Closed reverse-engineering item — branch-specific suspend tail — 2026-12-12

Paired ARMv6/ARMv7 `suspendSave`/`suspendLoad` control flow confirms the process-18 versus non-18 split after the 72-word Script block. Process 18 writes/reads four Result words at outer elements 4204–4207 and skips EventText and OverrideMap. Other handled processes write EventText (`1+4N` words) followed by OverrideMap (`2+W1+W2` words, each sub-block headed by its following-word count). EventData records are 16 bytes/four raw words; OverrideMapChip records in this path have 8-byte/two-int stride and are restored by replaying `mapReWrite` / `mapFill` according to `Game +0xA7E0` values 23 and 29. The full ARM address map and offset equations are in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10. Research baseline remains frozen at approximately 70%; this is a closed reverse-engineering item, not playability progress.


## Closed reverse-engineering item — Scene::EventText::EventData lifecycle — 2026-12-12

Compared the EventText owner, two Script producers, vector insertion/selection/update/end paths, and downstream message/name/portrait rendering in ARMv6 and ARMv7. `EventData` is a 16-byte four-int aggregate: field 0 is the left/right/message render route; field 1 is the message key and secondary map-specific name override selector; field 2 is the primary `getNameId` selector/cache key; field 3 feeds `getFaceCoord(field3,nameId)` for IDs <=6. `change()` calls `getName(field2,field1)`; reversing these parameters would change the name override behavior. Opcode 0 and opcode 1 are the only two direct `Game::addEventText` producer paths in both slices. `touchSeekBar` changes selection only; update/skip advance text pages, not EventData records; `end()` logically empties the vector by setting end=begin. Full field details, map overrides, signedness, and V6/V7 addresses are in `docs/EVENT_TEXT_DATA_LIFECYCLE_NOTES.md`. Outer suspend continues to preserve all four raw words per record unchanged (see `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md` section 10). The face-atlas table values and producer value domain for field 3 remain open.

## Closed reverse-engineering item — EventText face coordinates and corrected command-string census — 2026-12-12

The nested Script::LoadMapEvent builder forms each command string as marker + payload; the signed length byte is consumed as a size and is not included in the string. This corrects the earlier opcode-1 census that treated raw subrecord offsets as command-string offsets. All 605 supplied opcode-1 strings are length 13, not 14. Their actual byte+3 values are 0/1 (428/177); byte+4 state-index counts remain 221/137/125/122. generalMessageScript reads field3 using cmd[6+generalId] + generalOffset[generalId]. The 12-word generalOffset table is [0,5,10,15,24,29,34,20,21,22,23,22]. tgs2009_map.dat section 13 sets general IDs [0,10,9,8]; six opcode-1 records for state1–3 therefore index beyond the 13-byte command string (16/15/14) without a native local bounds check. This data/code mismatch is recorded rather than normalized.

For opcode0, the 1,550 real message commands emit EventData field3 directly from unsigned command byte +4; the complete observed domain/frequency is in MAP_EVENT_NOTES.md and EVENT_TEXT_DATA_LIFECYCLE_NOTES.md.

Both ARMv6 and ARMv7 getFaceCoord low-name branches use the same seven offsets [0,5,10,15,24,29,34] (V7 table 0xFE73C; V6 table 0x10073C, reached by PC-relative displacement 0x7CD20 from PC 0x83A1C). Both branches compute delta=field3-offset[nameId], signed x=delta%2 and truncating y=delta/2, then scale by binary32 width/height 0x3EFDFEFE and 0x3E940000. Both high-name branches use delta=nameId-7 and the same two-column grid formula; V7 range 0x820E8–0x82134, V6 0x839B8–0x839FC. The previously reported V6 __cfstring discrepancy was an arithmetic mistake and is withdrawn. Final nameId still comes from mode/map-specific Event::Map::getNameId, so the raw command census cannot prove which low/high entries each record actually selects.

## Correction — ARMv6 face-table PC-relative address — 2026-12-12

The earlier note incorrectly added the ARMv6 PC-relative displacement and reported 0x10493C. The ARM PC value at ADD 0x83A14 is 0x83A1C; adding literal 0x7CD20 gives 0x10073C. This is in ARMv6 __TEXT,__const and contains [0,5,10,15,24,29,34], matching ARMv7. The suspected cross-slice discrepancy did not exist. Rechecked the V6 high-name VFP sequence with an ARMv7-capable disassembler: it uses the same width/height and two-column grid math. The active handoff is corrected accordingly.


## Closed reverse-engineering item — Event::Map name-ID dictionary — 2026-12-12

Decoded `Event::Map::getNameId()` and all dictionary creators in ARMv6/ARMv7. The method uses `(mode,mapIndex)` to select a `vector<int>`: mode 0 has ten stage-specific Story vectors; mode 2 uses Tutorial `[-1,7]`; mode 3 forces Epilogue key `(3,0)` with `[-1,6]`; mode 1 shares a default vector for map indexes 0–8, uses a same-content entry for index 9, registers 19 dedicated map keys, and routes the remaining map indexes to fallback `(1,99)`. All vector values/lengths and the native bitmasks `0xBF` and `0x14007DE1` are recorded in `docs/EVENT_NAME_ID_MAPPING_NOTES.md`. Negative `field2` returns -1; nonnegative indexing has no native vector-length guard. The dictionary itself is closed and identical in both slices. Next is joining actual 66-section DAT EventData records with their runtime lookup tuple and validating field2 indexes, then applying the already-documented `getName` overrides.


## EventData DAT corpus join — 2026-12-12

Joined the real marker-0/marker-1 nested DAT commands to the native EventData producer formulas and complete `Event::Map::getNameId()` vectors. The 66 terminating sections contain 1,550 opcode-0 and 605 opcode-1 records. Of opcode-0, 839 records have proven current runtime resource domains (320 map.dat Story/Tutorial records + 519 freemap.dat Free Map records): 838 vector lookups succeed and one signed `field2=-1` returns the no-name sentinel; zero nonnegative indexes are out of range. Their post-`getName` results include 377 no-name, 356 low-atlas and 106 high-grid entries. Ten raw IDs are remapped by the mapIndex9 and mapIndex31 override paths, with exact counts in `EVENT_NAME_ID_CORPUS_AUDIT.md`. The other 711 opcode-0 records are held as archive-only/unmapped (34 map.dat sections12–13, 325 trial_map, 352 tgs2009_map).

Of 605 opcode-1 records, 597 are in runtime Free Map resource sections. Only Free Map ID32's section33 has SetRegulation bit0x02; it seeds general IDs `[6,4,2,3]`, and its 24 opcode-1 records select states0/1 only, resolving to name IDs6/4 with in-range 13-byte command accesses. The remaining 573 depend on the user-selected `FreeModeData +0x10` general IDs; their EventData argument formulas, possible getName overrides and exact bounds are preserved symbolically. Eight TGS section13 records are archive-only; its seeded general IDs `[0,10,9,8]` cause six dynamic cmd[6+g] accesses beyond the 13-byte string. Crucial mode correction: Network selector5 uses the same freemap.dat resource but is forwarded unchanged to getNameId; no mode5 dictionary exists, so Free Map mode1 tables are not assigned to Network. See `EVENT_NAME_ID_CORPUS_AUDIT.md`.


## Free Map general selection → runtime precedence — 2026-12-12

Closed the selection-to-runtime data flow in both ARMv6 and ARMv7. TeamConfig::gameStart() reads Scene::Piece records (Piece +0x08 general ID, Piece +0x0C slot) and writes the four slot-selected IDs to FreeModeData +0x10. FreeModeData initializes all four IDs to -1. FixCondition::getGenerals() supplies map-specific optional arrays for map IDs 29–36; initFixGenerals() inserts only indexes 1–3 as fixed Pieces (subject to its separate static-pointer guard), while getTeams() always returns [0,1,2,3]. Full table, per-architecture addresses and caveats are in FREE_MODE_GENERAL_SELECTION_NOTES.md.

The selected IDs pass through Scene::Game::startFreeGame() into Game::STATE_DATA[0..3] +0x14. Free-mode initState(int) preserves those words. Later Scene::Game::LoadMapData() copies STATE_DATA into temporary MapData state, calls MapData::LoadMapData(), then copies state back. If section byte 0 is ASCII '1', SetRegulation() is called; if the section flag byte +0x0B also has bit 0x02, its bytes +0x03..+0x06 overwrite all four runtime general IDs. This override changes Game STATE_DATA, not the original FreeModeData array. ARMv6/ARMv7 instruction spans and the special map-24 slot swap are recorded in the technical note.

Parked Open items: identify the initFixGenerals() static-pointer guard and verify Piece UI mutation/duplicate-slot behavior only if a concrete implementation dependency appears. Network selector-5 EventText reachability and both missing mode-5 dictionary keys are statically confirmed in both ARM slices; only live Network map/session triggering and runtime exception capture remain unverified. These are not active tasks. Do not redo the candidate list, Piece copy, SetRegulation dataflow, or Network EventText call graph.

## Network selector 5 — EventText reachability and missing lookup keys — 2026-12-12

Closed statically in ARMv6 and ARMv7: GameScene does not early-return for active dialogs in selector 5 and dispatches Script::EventCtrl() while process != 8. EventCtrl invokes ScriptFunc; opcodes 0/1 call Game::addEventText(). The adapter forwards selector/map unchanged to EventText. EventText::show() calls getMessage(100), and add()/change() resolve the message before name.

Event::Map constructs two independent pair-keyed tables (name vectors and Event::Data messages) and populates them only through Story 0–9, Free Map, Tutorial and Epilogue creators. There is no mode-5 creator. Both getMessageId() and getNameId() take generic direct key (5,mapId) for selector 5 and call unordered_map::at(); no Free Map mode-1 fallback applies. The negative field2 sentinel short-circuits name lookup only, not the earlier message lookup.

Evidence details and paired-slice addresses are in EVENT_NAME_ID_MAPPING_NOTES.md section 7 and EVENT_TEXT_DATA_LIFECYCLE_NOTES.md section 11. Live Network session, exact per-map event trigger, and an observed runtime exception remain unverified.

## Free Map Script event resource loader — implemented and CI verified — 2026-12-12

Added `core/script/free_map_event_loader.hpp`. It consumes the owned `MapState.bytesAfterControl`, applies the native low-two-bit prefix selector/full-byte count, retains each length-prefixed mode entry, performs exactly 256 chained signed-BE16 cursor reads, and parses the unsigned event count, raw 30-byte descriptors, signed BE16 nested-command counts and signed-length nested strings. It retains the full raw directory tail, prefix entries, descriptor bytes, command wire bytes and native marker+payload string bytes. Malformed/truncated input and the native mode-3/control>3 non-advancing branch return distinct errors.

`GameApplication::createFromFreeMapFile()` now loads this descriptor/command snapshot before returning a successful app and installs it into `GameEngineRuntime`. `tests/cpp/test_free_map_script_events.cpp` adds seven strict native test groups; the GameApplication bootstrap test exercises the full resource→MapState→Script snapshot path. The original source archive's 40 Free Map sections were checked: 350 descriptors, 7,971 nested commands, no unconsumed section bytes. Archive/resource hashes and exact parsing boundary are in `FREE_MAP_SCRIPT_EVENT_LOADER_NOTES.md`. GitHub Actions [#1916](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48911876629) passed source/test SHA `d923717aa33d8d35f7570a02c6b80fcf7da2af9c`: Python tests, native progression tests and SDL3 build/CTest.

Next implementation boundary: `EventDataInit` and `ScriptStackClear` semantics over this snapshot. EventCtrl, ScriptFunc, command execution and live Game/Script ownership remain unimplemented.


## Implementation audit correction — 2026-12-12

Source audit at parent HEAD `7a294d0bb0dfebd1aa11736c8a9c8a681dfdb3a3` confirmed that the portable Script work has advanced beyond the old loader-only status: EventDataInit's unconditional type-0/type-1 paths and type-3/type-5 mutations exist; GameEngineRuntime owns Script/EventText state and exposes the native EventCtrl coordinator; Script EventCheck is also projected. The earlier loader-only description is superseded by `docs/FREE_MAP_SCRIPT_EVENT_LOADER_NOTES.md`'s implementation audit section.

**Still open for the active implementation:** conditional EventDataInit appearance when a type-0/type-1 descriptor has nonzero +6. Preserve unknown predicate results as explicit errors and keep initialization failure-atomic. This is an implementation gap, not a reason to reopen broad native research. Research-only progress remains frozen at approximately 70%; implementation work does not change that percentage.


## Conditional EventDataInit appearance — implementation checkpoint — 2026-12-12

The nonzero descriptor +6 appearance seam for EventDataInit type 0/1 is implemented. initializeFreeMapScriptEvents() uses the tri-state ScriptEventPredicateHost for nonzero +6, bypasses the host for +6==0, skips false candidates, and distinguishes missing host from unknown predicate. Candidate snapshot staging keeps failures atomic. The Free Map GameApplication factory passes the optional service from GameEngineHost; end-to-end tests cover true and unknown outcomes.

CI [#2017](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48916538150) passed on exact main SHA 4d039c5aa828506db90d05ee28c0961c2d63efba: native progression, Python and SDL3 platform build all succeeded. This is a portable runtime integration checkpoint only; it does not change the frozen research-only estimate (~70%) or imply a playable port.

Next bounded implementation: make ScriptEventRuntime::eventCheck() honor the same native IsEventAppear fast path from its retained raw descriptor (+6 == 0 means true without calling the host). Preserve explicit host evaluation for nonzero or unavailable raw descriptor bytes.


## Script EventCheck appearance short circuit — implementation checkpoint — 2026-12-12

ScriptEventRuntime::eventCheck() now evaluates retained raw descriptor byte +6 before consulting the injected IsEventAppear host. A zero byte is unconditional true, matching the native short circuit; nonzero bytes still require the tri-state host, and synthetic projections without raw bytes retain host-driven behavior.

GitHub Actions [#2023](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917000522) passed exact main SHA b903d8250b6fd526bc0948bfaf9832f9c3cee17a. All native progression, Python and SDL3 jobs succeeded; native logs report 43 GameEngineRuntime groups. The frozen research-only estimate remains approximately 70%.

Next bounded implementation switches to EventText name-ID resolution over the already documented native lookup vectors/corpus join. Preserve selector and map-key routing exactly; selector 5 remains an unregistered Network path, not a Free Map alias.


## EventText numeric name-ID resolution — implementation checkpoint — 2026-12-12

The previously documented Story/Tutorial/Epilogue/Free Map `getNameId()` vectors and map-routing masks are now implemented in `core/events/event_name_id_lookup.hpp`. The lookup preserves distinct missing-key, invalid-key and out-of-range outcomes; negative field2 returns the native -1 no-name sentinel before key lookup. The separate EventText `getName(field2,field1)` map override branches are implemented without merging the two arguments.

`ScriptEventTextRuntime` now derives a raw and post-override numeric name ID for any owned record and for the current/seek-bar-selected record. Raw EventData storage and suspend snapshot layout are unchanged. Selector 5 stays an explicit unregistered key; the implementation does not invent a Network fallback.

GitHub Actions [#2033](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917654603) passed exact SHA `3b4b833659e71e77950473383daae93340b1ff93`: native progression, Python and SDL3 jobs all succeeded. Native output confirms 7 name-ID lookup groups, 13 Script EventText runtime tests and 43 GameEngineRuntime groups.

Research-only progress remains frozen at approximately 70%. This milestone is numeric name-ID integration only, not localized dialogue, message dictionary, face textures or rendering.


## EventText face-coordinate projection — implementation checkpoint — 2026-12-12

Implemented the native `getFaceCoord(field3,nameId)` numeric formula in `core/events/event_face_coordinates.hpp` and wired it to EventText record/current-selection resolution. Low IDs use the seven exact offsets, high IDs use the two-column grid, negative low-ID deltas preserve signed remainder and truncation-toward-zero, and rectangle dimensions are checked against exact binary32 constants. Name-ID overrides are applied before face selection. No-name and unregistered dictionary-key states remain distinct.

GitHub Actions [#2043](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918094252) passed exact main SHA `1ff62ed79abd58e7c75df78ea60be971101b38bc`. Native logs show 17 EventText runtime tests, 7 name-ID lookup groups, 4 face-coordinate groups and 43 GameEngineRuntime groups; Python and SDL3 jobs also passed.

The independent Event::Data/getMessageId table remains data-incomplete and is not aliased to the name-ID dictionary. The next implementation target is the already reconstructed EventFlag opcode-4 path. The frozen research-only estimate remains approximately 70%.


## Script EventFlag opcode 4 — implementation checkpoint — 2026-12-12

The portable Script opcode-4 path is implemented and CI-verified. It decodes the native five-byte command, owns all 25 EventFlag words in ScriptEventRuntimeSnapshot, routes through EventCtrl, and uses the existing native 8/1/16-word operation model. Group-2 non-check operations stage the new 16-word array and require a persistence callback before committing Script state; missing/failed service leaves the words and command cursor unchanged. The engine exposes the specific persistence error.

CI [#2058](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918799026) passed exact main SHA `fa9cb097274e8766f321141a2b19e0af6b80409b`; all native, Python and SDL3 jobs succeeded. Native logs confirm 11 new command groups and 45 GameEngineRuntime groups.

The concrete SaveData::Skip storage/save implementation is not present in this repository; durable group-2 persistence remains a supplied GameEngineHost responsibility. The next confirmed implementation step is ConditionCheck category 1, which uses the same engine-owned EventFlag groups. The research-only estimate remains frozen at approximately 70%.


## ConditionCheck category 1 — implementation checkpoint — 2026-12-12

The built-in ConditionCheck category-1 predicate is complete and verified. Script raw descriptor +8..+9 supplies a signed BE16 bit index; +10 low seven bits selects EventFlag group and high bit supplies expected state. EventFlag operation 3 is read-only. Invalid addresses retain native zero-return comparison semantics. The helper is integrated in EventDataInit and Script EventCheck, using owned Script EventFlagState; other categories stay host-provided.

CI [#2072](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919417787) passed exact SHA `12b82c9056ae7512adbf25fa41cbf3b7b0837088`; native, Python and SDL3 jobs all succeeded. New coverage includes all three EventFlag groups, upper valid boundaries, invalid addresses, and engine/EventDataInit paths.

Next bounded implementation is ConditionCheck category 5 using Game +0xA7EC, whose optional raw mask is already represented in GameEngineState. Categories 2 and 4 need separate inventory/STATE_DATA integration and are not assumed complete. Research-only estimate stays frozen around 70%.


## ConditionCheck category 5 — implementation checkpoint — 2026-12-12

The built-in ConditionCheck category-5 path now reads the optional Game +0xA7EC 32-bit entry mask for descriptor bit indexes 0..31 and compares the selected 0/1 bit with descriptor +9. It is wired to EventDataInit and runtime EventCheck through the optional GameEngineHost getter and GameEngineState. Missing masks and out-of-range indexes remain injected-host paths; no default mask or undefined shift behavior is assumed.

CI [#2084](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919907795) passed exact SHA `53e6754d9f564c63b22fb821f325ee6e9de887ba`: native, Python and SDL3 all success. New coverage includes category-5 helper, EventDataInit, GameApplication factory and GameEngineRuntime.

Next bounded implementation: ConditionCheck category 4 using the existing MapRouteRuntime-owned StateDataRuntime mainHeadBaseIndex field. Research-only estimate stays frozen around 70%.


## ConditionCheck category 4 — native branch ambiguity closed — 2026-12-12

ARMv6 and ARMv7 ConditionCheck category-4 control flow has been inspected directly. The true predicate is `expectedByte <= 1 && (mainHeadBaseIndex != -1) == (expectedByte == 1)`. The native instructions separately implement the two head-empty branches and clamp expected byte values above one to false. The earlier unguarded-inequality wording is corrected in MAP_EVENT_NOTES.md; exact addresses and truth table are in SCRIPT_EVENT_FLAG_RUNTIME_NOTES.md.

Next implementation uses MapRouteRuntime's existing four-state StateDataRuntime head-base values. Research-only estimate remains frozen around 70%.


## ConditionCheck category 4 — implementation checkpoint — 2026-12-12

Category 4 is integrated in EventDataInit and runtime EventCheck. It uses the four optional STATE_DATA mainHeadBaseIndex values from MapRouteRuntime; Free Map bootstrap builds a temporary StateDataRuntime from the same MapState for the initial EventDataInit pass. The exact predicate from paired ARMv6/ARMv7 is expected byte 0/1 matching `mainHeadBaseIndex != -1`, with expected 2..255 false. Unknown/out-of-range states retain the injected host path.

CI [#2102](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48920956274) passed exact SHA `d6548666e19ef7561797998933907a41319fb4fd`, all native/Python/SDL3 jobs successful. Research-only estimate stays frozen around 70%.


## ConditionCheck category 3 — implementation evidence complete — 2026-12-12

All category-3 native callee comparisons are confirmed in ARMv6/ARMv7. The existing BaseRuntimeState provides BASE_DATA type/owner fields and StateDataRuntime provides four main-head base indices. The default unrecognized subtype returns true (corrected in MAP_EVENT_NOTES.md). This removes the prior need for broad data research; implementation can proceed through the same narrow predicate input used by categories 1/4/5.


## ConditionCheck category 3 — implementation checkpoint — 2026-12-12

All three category-3 branches are now integrated in EventDataInit and runtime EventCheck. They use actual MapRouteRuntime BASE_DATA/STATE_DATA values through narrow typed inputs. Subtype 0 preserves the raw owner comparison even for unoccupied bases; subtype 1 uses the four STATE_DATA head indices; subtype 2 tests baseTypeIndex == -1 and only accepts expected bytes 0/1. Unknown subtypes return native true. Missing and out-of-range owner values stay host-delegated.

CI [#2120](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48921991492) passed exact SHA `380c7693108c0dc5d89cefeeb86297fca6977560`; native, Python and SDL3 jobs all succeeded. Native tests: 17 ConditionCheck groups, 35 Free Map Script groups, 51 GameEngineRuntime groups.

Next research/implementation boundary: locate a real owned STATE_DATA inventory source for ConditionCheck category 2. Research-only estimate stays frozen around 70%.


## ConditionCheck category 2 — implementation checkpoint — 2026-12-12

The repository-owned inventory source is confirmed and integrated. It is the five signed item words at STATE_DATA +0x28..+0x38 in each of four retained raw 0xAC records. The accessor is available only after complete NativeStateDataSnapshot restore; an unknown record is not silently interpreted as an empty inventory.

The category-2 evaluator now matches exact stored item IDs, supports selector -1 across all four inventories or selectors 0..3 individually, and applies the native strict greater-than threshold. It is wired to EventDataInit and runtime EventCheck. The Free Map factory accepts an optional raw STATE_DATA snapshot from GameEngineHost and installs that exact image into both the bootstrap owner and live MapRouteRuntime.

CI [#2146](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48924660371) passed exact SHA `ee5de4149af5d8f1db88275b1c4db9d40ac9d5e4`; native progression, Python, SDL3 build and SDL3 Application tests all succeeded. The research-only estimate remains frozen near 70%.


## ConditionCheck category 0 — partial implementation checkpoint — 2026-12-12

The category-0 descriptor evaluator is now present and wired into Free Map EventDataInit and runtime Script EventCheck. It reads signed selectors/operands, supports all six signed comparison operators, and enables the second GetExpressionVariable lookup only when descriptor +12 equals 1. Engine-owned providers currently cover turn count, neutral/per-state base counts, team index and general index. A native false is final; unavailable source owners use the injected host path.

Still unavailable: GetAliveStateCount, Game +0x10, GetExpressionVariable type-2 GetSoldierCount, current event-army getters (type 5), and Script +0x78 array (type 6). In particular, type 2 is not substituted with the similarly named GetSoldier/GetBaseSoldier APIs until the exact native getSoldierCount body is established.

The test fixture for signed BE32 immediate comparison and unknown-source fallback was corrected in `dbf88c716fb87f67fbc709a4e1e7981c33a14e32`; the GameEngine fixture forward declaration was corrected in `34fc1d3aeb6fd50463cd7f53420efe0366f6e26d`. CI #2166 failed on the bad fixture, #2167 passed Free Map tests but failed to compile GameEngine tests due the declaration order, and #2168 is running against the declaration fix. No green CI claim is made yet.


## ConditionCheck type-2 source — native call resolved — 2026-12-12

The original universal Mach-O was recovered from the project Library and both ARM slices inspected. `Game::getSoldierCount(int) const` is a one-instruction tail-call to `Game::GetSoldier(int) const` on ARMv6 (0x13E98 → 0x13B24) and ARMv7 (0x13450 → 0x130DC). The GetExpressionVariable type-2 caller passes `argument-1` to this method.

Exact aggregation:
- state -1: sum signed BASE_DATA slot 4 for all occupied base rows 0..99; return before ARMY_DATA;
- states 0..3: sum corresponding BASE_DATA slots across all occupied rows, then add +0x08 from each of all 30 ARMY_DATA rows whose +0x00 owner matches the state;
- native 32-bit accumulation wraps.

The earlier “not proven equivalent to GetSoldier” boundary is closed. Current task is to implement this exact calculation over MapRouteRuntime's already-owned records, retaining `nullopt` when the required 30-row army image is incomplete. Source and offsets are documented in MAP_EVENT_NOTES.md and CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md.


## ConditionCheck type 2 — GetSoldierCount implemented — CI #2189 — 2026-12-12

The exact native type-2 aggregate is now implemented and wired. `MapRouteRuntime::nativeGetSoldierCount()` sums the chosen BASE_DATA slot across all occupied bases, then (for states 0..3 only) all matching-owner ARMY_DATA soldier words. Neutral state -1 returns before ARMY_DATA. All arithmetic follows native 32-bit wrapping, and incomplete valid-state ARMY_DATA remains unavailable.

The five type-2 expression inputs map argument 0..4 to states -1..3. Engine EventCheck and Free Map EventDataInit both use the same MapRoute owner. The Free Map host may provide a complete initial 30-row ARMY_DATA image; without it, faction values remain host-fallback. CI [#2189](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48928132090) passed exact SHA `7f33e0067ff4970559fb08040851c0c21207b399`, all native/Python/SDL3 jobs.

The previously open GetSoldierCount source question is closed. Research-only estimate remains frozen around 70%.


## ConditionCheck type-0 argument 0 — native owner resolved — 2026-12-12

Original-binary analysis in both ARM slices confirms `Game::getAliveStateCount()` counts the selected state bits from Game +0xA7EC whose corresponding ruin-state bool at Game +0xA810+i is false. Category-0 GetExpressionVariable type0/argument0 calls it directly.

Ruin-flag lifecycle is also resolved: GameStart(false) clears exactly four bool bytes; GameStart(true) preserves them. suspendSave serializes all four; suspendLoad calls GameStart(true) then restores the four values. SetGameEnd changes a selected flag to true when GetSoldier(state)==0. The portable engine must preserve fresh-start vs resume distinction and leave alive-state count unknown when it has neither a fresh-start initialization nor a restored four-flag snapshot.

The body, ARM addresses and writer/persistence trace are recorded in `docs/CONDITION_CHECK_EXPRESSION_VARIABLE_RUNTIME_NOTES.md`. Next is the narrow runtime state/snapshot and type0 expression wiring, with explicit host fallback for unknown ruin flags.


## ConditionCheck type-0 GetAliveStateCount — runtime integration verified — 2026-12-12

The native four-state population formula is connected to owned engine state. The portable engine stores the optional four ruin flags, snapshots them with GameEngineState, and imports them through the explicit GameEngineHost state seam. Both EventDataInit and runtime EventCheck now use the same value calculation. A missing owner snapshot remains unknown; no false all-alive default is introduced.

GitHub Actions [#2210](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48963808926) passed exact SHA `df96908a3eaee7d29948baa3b79f63f2bb4f276a). Native logs: 41 Free Map Script groups, 27 ConditionCheck groups, 59 GameEngineRuntime groups. Python and SDL3 jobs passed; SDL3 CTest 3/3, including bootstrap.

The repeated #2206–#2209 bootstrap failures were traced to one synthetic test fixture, not FreeMapScenario or production EventData parsing. The factory reads one selected section; all forty descriptors now live in that selected section in the affected tests.


## GetExpressionVariable type 0 / argument 2 — implementation checkpoint — 2026-12-12

The original ARMv6/ARMv7 code confirms that the value is signed Script +0x10 divided by 30. The previous “Game +0x10” label is corrected in MAP_EVENT_NOTES.md. Portable resolution uses the existing optional GameEngineState::scriptTimerValueA714 field, both in initial EventDataInit and live EventCheck. Missing values remain unavailable; signed division truncates toward zero.

CI [#2221](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48964949222) passed exact SHA `488d308212d50de6632c1ea9c8bab5ee91729087`: native, Python, SDL3 jobs successful and CTest 3/3. Native logs: 41 Free Map, 27 ConditionCheck and 61 GameEngineRuntime groups.


## Script +0x78 type-6 array — native lifecycle verified — 2026-12-12

Type 6 reads a 20-word Script array. Opcode 5 and expressionScript action 6 are its two native writers; Script suspend save/load copies all twenty words. Fresh Game allocation is not zero-filled and Script constructor/ScriptInit do not initialize this range, so untouched fresh slots are indeterminate. Portable implementation must retain optional per-slot knowledge, not zero-initialize.

Detailed ARMv6/ARMv7 offsets and writer operations are documented in `docs/MAP_EVENT_NOTES.md`. The next implementation step is a 20-element optional slot projection and reader integration, followed by action-6 writes with a required injected Common::Random service for operation 3.


## Script substitution array type-6 reader — implementation checkpoint — 2026-12-12

The Script-owned twenty-word array at +0x78..+0xC4 is now projected as twenty optional signed int32 values. Fresh slots remain unknown; type-6 indexes 0..19 read only known words and invalid indexes return native zero. A complete 72-word suspend component restores local words 31..50; invalid vector lengths fail atomically. Free Map EventDataInit, live EventCheck, and GameEngine snapshot copy/restore all use the same owned optional model.

CI [#2237](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966363263) passed exact SHA `b54b6fa40b7349c9c347519a6b2884d1eb7fcb6a`: native, Python and SDL3 jobs all succeeded. Native logs confirm 7 new type-6 reader/suspend groups, 43 Free Map Script groups and 63 GameEngineRuntime groups.

The native writer paths are known but not yet connected: expressionScript action 6 is next; opcode 5 still needs the authoritative BASE_DATA/Sally/event-army producer inputs. Research-only percentage remains frozen around 70%.


## expressionScript action-6 writer — implementation checkpoint — 2026-12-12

Action selector 6 is implemented through Script EventCtrl with optional-slot semantics, signed immediate/variable RHS decoding, defined 32-bit add/subtract wrap, and native assign/add/subtract operations. Randomized operation 3 requires the dedicated Script-local Common::Rand host and matches its one-output `(output >> 4) % bound` transform; non-positive bounds consume no output. Positive-bound missing RNG does not mutate Script state/cursor. Other expressionScript action selectors remain on fallback.

CI [#2250](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966999354) passed exact SHA `6dbb079cddd060d96b72c385f1fe82e21c99477a`; native progression, Python, SDL3 jobs all succeeded. The native suite reports 14 command groups and 66 GameEngineRuntime groups.

Next implementation boundary is opcode5 BASE_DATA soldier-count read and Sally provisional-army addition, subject to owner completeness. Research-only estimate remains frozen around 70%.


## Script +0x78 native writers and opcode-5 owner integration — CI #2280 — 2026-12-12

The current `main` SHA `13c1ba56162c290602b5a39d7c3a8a7000b33b14` has a successful exact-SHA workflow: [GitHub Actions #2280](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48968721917). Native progression, Python and SDL3 platform jobs all passed; SDL3 CTest was 3/3.

The native logs confirm 7 type-6 reader/suspend groups, 14 expressionScript action-6 command groups, 17 opcode-5 `substituteScript` groups, 68 GameEngineRuntime groups and 43 Free Map Script groups.

Both writers of the Script +0x78 twenty-word signed array are now integrated: expressionScript outer action 6 and opcode 5. Opcode 5 is routed through `ScriptSubstituteCommandHost` and the GameEngine EventCtrl router. Its inputs are built from the current BASE_DATA, STATE_DATA team indexes, Game Sally raw fields and ARMY_DATA soldier-count owners. A complete raw BASE_DATA image is required for soldier slots 0..3; missing fields remain unavailable. Selector -1 reads neutral slot 4 without Sally; selectors 0..3 conditionally evaluate Sally for the active state; selector 4 sums all five slots and always checks Sally. When `IsSallyBase` is true, the provisional ARMY_DATA +0x08 value is added using native 32-bit wrapping. The successful write establishes only its selected Script slot.

The GameEngine EventCtrl integration test verifies a BASE_DATA slot value of 40 plus provisional ARMY_DATA soldier count 20 writes 60 to the selected Script slot. A missing BASE_DATA value leaves that slot unknown and does not advance the Script command cursor or end the active event. The command suite separately covers selectors, Sally gating, missing owners, overflow wrapping, bounds and fallback routing.

Detailed ARMv6/ARMv7 writer/reader offsets and the DAT corpus census remain in `docs/MAP_EVENT_NOTES.md`; the implementation is in `core/script/script_event_substitute_command.hpp` and `core/engine/game_engine_runtime.hpp`. The current integration does not claim that freemap.dat contains opcode-5 examples: the corpus census contains twelve map/trial/TGS examples, all selector 0/destination 0.

The next bounded implementation is the separate GetExpressionVariable type-5 current event-army owner: trace the three native getters and the Game::setEventArmy lifecycle before adding a distinct optional engine owner. Do not reuse the Sally provisional-army index. Research-only estimate stays frozen around 70%.


## GetExpressionVariable type 5 — Game +0xA800 owner traced — 2026-12-12

Paired ARMv6/ARMv7 disassembly closes the native type-5 source and lifecycle. The Game field is a signed scalar at +0xA800. `hasEventArmy()` is true exactly when it is not -1. For the absent sentinel -1, all type-5 arguments return zero; otherwise arguments 0/1/2 read the active ARMY_DATA row's +0x00 user, +0x08 soldier count and +0x14 destination base. Out-of-selector arguments take native zero. The getters use the 30-row table at Game +0x9D50 and have no explicit native bounds check; the portable implementation must guard row indexes and leave an active missing row unavailable.

Writer/lifecycle evidence:
- Successful Script::CheckAreaEvent writes the incoming army index through Game::setEventArmy before the later hasWinner/ReserveScript gate; a failed check clears that row's army event value but leaves Game +0xA800 unchanged.
- Fresh GameStart(false) writes -1; GameStart(true) preserves the saved scalar.
- ArmyInit(index) resets that row's +0x00/+0x04/+0x08 and clears Game +0xA800 only when it equals the initialized index.
- Both Game suspendSave implementations append +0xA800 to the signed integer vector; both suspendLoad implementations restore it.

Key addresses and instruction evidence are recorded in `docs/MAP_EVENT_NOTES.md`. This is a separate Game owner from Sally provisional army index +0xABB8 and teleporter index +0xABBC.

Current portable gap: ScriptExpressionVariableInputs::case 5 remains unavailable for valid arguments, GameEngineState has no +0xA800 projection, and runScriptEventCheck has not yet modeled CheckAreaEvent's successful event-army write. Next: add optional host/bootstrap state, resolve type-5 via the owned 30-row MapRouteRuntime ARMY_DATA row, commit the selector only on successful type-3 predicate match (before winner/queue result), mirror ArmyInit's matching-index clear, and test fresh -1/unknown/active/out-of-range/missing-row/save-restore behavior. Keep the research-only estimate frozen near 70%.


## GetExpressionVariable type 5 — portable Game +0xA800 integration verified — CI #2287 — 2026-12-12

The native type-5 expression is now integrated in `ScriptExpressionVariableInputs` and `GameEngineRuntime::currentScriptExpressionVariableInputs()`. The canonical Game +0xA800 owner is the existing `BombItemRuntimeState::matchArmyIndex`; there is deliberately no second `GameEngineState` scalar. Type 5 reads the selected MapRoute-owned ARMY_DATA row's +0x00/+0x08/+0x14 words. Known -1 returns native zero; unknown selector and missing active row remain unavailable; active unsupported argument numbers return native zero.

The type-3 EventCheck path commits `request.predicateValue` to the canonical BombItem match index only after a successful matched EventCheck result, before the later winner/queue reservation gate. Fresh GameStart(false) and the portable matching-index ArmyInit helper update the same owner. The Bomb post-lava path already resets the same `matchArmyIndex` as part of ArmyInit; this is not a parallel copy.

A cross-system GameEngine regression now reads type 5 from a selected Sally provisional row, runs the post-lava BombItem resolver to zero that row and execute ArmyInit, then reads type 5 again and observes the same canonical selector as -1. The native GameEngineRuntime target reports 71 passing groups. Exact current source SHA `57018eff6e72f7a372bc1480429281a62d8feac5` passed [GitHub Actions #2287](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48973755014): native progression, Python, and SDL3 platform jobs all succeeded.

The paired ARMv6/ARMv7 evidence for type 5 getters and the Game +0xA800 lifecycle remains above in this file. The next distinct native path is `Script::expressionScript` outer selector 5, documented in `docs/MAP_EVENT_NOTES.md`; it modifies the current army and can call ArmyInit, whereas outer selector 6 writes the Script +0x78 slots.


## Script::expressionScript outer selector 5 — current EventArmy mutation — paired ARMv6/ARMv7 trace — 2026-12-12

The outer `expressionScript` selector byte (+0x01) value 5 is a separate command family from selector 6 (the Script +0x78 twenty-word substitution array). It operates on the current Game event-army selected by `Game +0xA800`. It must not be conflated with `substituteScript` opcode 5, nor with Sally's provisional row selector at Game +0xABB8.

### Entry points and command fields

- `Script::expressionScript(std::string const&)`: ARMv7 entry `0x703A0`; ARMv6 entry `0x71BD8`.
- Outer selector 5 dispatch: ARMv7 `0x70578`; ARMv6 `0x71DA8`.
- The common parser reads the unsigned BE16 subselector from command bytes +0x02..+0x03, signed operation byte +0x04, signed RHS-mode byte +0x05, and when variable mode is one the signed expression type at +0x06 plus signed BE32 argument at +0x07..+0x0A. Otherwise RHS is the signed BE32 immediate at +0x07..+0x0A.
- The common operation-3 path calls Script-local `Common::Random(rhs + 1)` before outer-selector dispatch. Therefore a selector-5 route-reversal command still consumes the same RNG draw when its encoded operation is 3, even though its route branch does not use the resulting RHS.

### Current army gate and fixed native table

Selector 5 first checks `Game::hasEventArmy()`, which is true exactly when `Game +0xA800 != -1`. If the selector is -1, the branch returns without mutating an army. Otherwise it indexes the fixed 30-element `ARMY_DATA` table at `Game +0x9D50` using that signed current selector. The three selector-5 field operations target the row selected by this Game scalar.

The portable implementation must guard 0..29 rather than reproduce an unchecked native array access. Unknown current selector, an out-of-range active selector, or an unowned required row must remain unavailable; do not silently substitute row zero or a default army.

### Subselector 0 — ARMY_DATA +0x00 owner

The native branch changes the selected row's signed owner word (+0x00):
- operation 0 and operation 3: assign RHS, capped at an upper bound of 3;
- operation 1: add RHS to the current owner and cap the result at an upper bound of 3;
- operation 2: subtract RHS and clamp the result to a lower bound of 0.

The observed branches do not add a separate lower clamp to operations 0/1. This subselector does not call `ArmyInit`.

### Subselector 1 — ARMY_DATA +0x08 soldiers and 999 global cap

- operation 0 or 3 assigns RHS to the selected row's +0x08 soldier count;
- operation 1 adds RHS and caps this row's intermediate result at 999;
- operation 2 subtracts RHS using native 32-bit arithmetic.
- After storing the row's soldier count, native code calls `Game::GetSoldier(army.ownerStateIndex)`. This sums occupied BASE_DATA soldier slots for that state and all ARMY_DATA +0x08 values with the same owner. If the total is at least 1000, the selected row is reduced by the excess so the resulting total is 999. The implementation uses the equivalent native arithmetic `total - 999` (the disassembly sequence loads `GetSoldier()-996`, then subtracts three).
- If the final selected-row soldier count remains positive, the command ends without ArmyInit.
- If the final count is zero or negative, native code releases only this army owner's reservation bit from the source BASE_DATA direction word: `BASE_DATA[sourceBase +0x54 + 4*direction]`, mask `1 << ARMY_DATA.ownerStateIndex`. This is the same operation as releasing the selected army route segment's source/direction/owner reservation, not clearing the entire direction word.
- It then calls `Game::ArmyInit(Game +0xA800)`. ArmyInit partially resets the row (+0x00/+0x04 to -1, +0x08 to 0) and clears the Game current selector to -1 only when it matches the initialized row.

### Subselector 2 — reverse ARMY_DATA route

This branch reverses the selected route. The common expression parser and operation-3 RNG prelude have already run, but the route field transformation itself does not use the computed RHS:
- +0x04 is written to -1;
- +0x0C (source base) receives the previous +0x14 (next base);
- +0x10 (direction) receives the previous +0x18 (chain index);
- +0x14 (next base) receives the previous +0x0C (source base);
- +0x18 (chain index) receives the previous +0x10 (direction);
- +0x1C (movement progress) receives old +0x20 (progress limit) minus old +0x1C (progress);
- +0x20 and every other field not listed above remain unchanged.

Subselectors outside 0, 1, and 2 perform no selected-row mutation.

### Portable implementation boundary

The existing `ScriptExpressionAction6CommandHost` handles outer selector 6 only. Outer selector 5 is not the `substituteScript` opcode-5 command and currently falls through the generic Script command fallback; it remains a separate implementation task.

The available portable owners are:
- current EventArmy selector: `BombItemRuntimeState::matchArmyIndex`, the canonical owner of Game +0xA800 (do not create a duplicate `GameEngineState` member);
- selected row: `MapRouteRuntime::armyRoute(index)` / `armyRecordRawWords(index)`;
- native global soldier cap query: `MapRouteRuntime::nativeGetSoldierCount(ownerStateIndex)`, which mirrors Game::GetSoldier for a complete required projection;
- route reservation release: `MapRouteRuntime::completeRouteSegment(index)`, which clears the selected army owner's source/direction reservation bit;
- partial row reset and current selector clear: `GameEngineRuntime::applyNativeArmyInit(index)`.

The next implementation must preserve parser/RNG order, exact signed wrap/clamp behavior, use the canonical +0xA800 owner, and make the post-command type-5 expression read observe the changed row. The row mutation, reservation release and ArmyInit must not be partially committed when any required owner/input is unavailable.


## Script::expressionScript outer selector 5 — portable GameEngine implementation — CI #2301 — 2026-12-12

The previously open outer selector-5 current EventArmy branch is implemented and CI-verified. A dedicated opcode-3 host preserves the common parser and RNG prelude and implements:
- subselector 0: ARMY_DATA owner +0x00 assignment/add/subtract with native caps;
- subselector 1: ARMY_DATA soldier +0x08 update with the native 999 state-wide `Game::GetSoldier` limit, selective route reservation release and partial `ArmyInit` when final soldiers <=0;
- subselector 2: route reversal (+0x04=-1, +0x0C/+0x10/+0x14/+0x18 swap pattern and +0x1C=old +0x20-old +0x1C).

The Action5 host is routed separately from Action6. They share mutable expression inputs; after selector-5 row writes the host refreshes the same values so a subsequent selector-6 RHS can read the changed ARMY_DATA through GetExpressionVariable type 5. Game +0xA800 remains unified with `BombItemRuntimeState::matchArmyIndex`.

The GameEngine adapter commits against the MapRoute-owned 30-row projection and native GetSoldier calculation. On zero soldiers it clears only the selected owner's source/direction reservation bit, then applies the native partial ArmyInit. The mask-clear operation is idempotent for a known valid route key; the new test proves a previously clear owner bit does not block ArmyInit.

Tests:
- 20 expressionScript action-5/action-6 command groups.
- 74 GameEngineRuntime groups.
- Selective reservation release with a second owner preserved.
- Already-clear reservation bit still completes ArmyInit.
- Sequential selector 5 -> selector 6 with type-5 RHS observes the new owner.

Exact-SHA CI [#2301](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48976379968) passed `552f375220821f97806a9ac6a97dda83d49b6aad`: native progression, Python and SDL3 all succeeded.

Next bounded Script expression work: audit the remaining outer selectors 3 and 4. Native branch notes identify selector 3 as conditional `Game::BetrayFunc(stateIndex, value)` plus a STATE_DATA write, and selector 4 as a STATE_DATA +0x14 write. Confirm both exact ARMv6/ARMv7 field semantics and caller state owner before implementing.



## Script::expressionScript selector 3 — paired BetrayFunc trace — 2026-12-12

The current active implementation work is selector 3, not selector 4. The full paired-slice behavior is documented in `docs/BETRAY_FUNC_NOTES.md`.

Confirmed from the original universal Mach-O:
- `Scene::Game::BetrayFunc(int,int)` is ARMv7 `0x2B4C8–0x2BAC0` and ARMv6 `0x2C3F4–0x2C9BC`.
- The selector-3 caller accepts unsigned RHS 0..3, reads the selected STATE_DATA +0x00, calls BetrayFunc only when old value differs, and then always performs the caller's final +0x00 store. ARMv7 call `0x70530`, common final store `0x707EC); ARMv6 call `0x71D60`, common final store `0x71FDC`.
- BetrayFunc temporarily writes the requested team into the selected STATE_DATA row while processing occupied bases, then restores its entry value. The permanent store belongs to the outer selector-3 caller.
- BetrayFunc branches on BASE_DATA +0x1C. With an active attacker it may clear an attack marker/animation entry and convert hostile garrisons into unreserved armies routed from the first occupied neighboring base toward the current base. With no current attacker it uses Game +0xA7EC entered-state bits and invokes SetBattle for qualifying garrisons.
- The Sally-selected-base provisional-army transfer is a third side effect inside the per-base loop and uses existing Game +0xABB8/+0xA698 state.

Correction to previous shorthand: do not model BetrayFunc as only a STATE_DATA team setter or as one unconditional “send all foreign garrisons” loop. It has two different BASE_DATA +0x1C branches, temporary team writes, and distinct route versus SetBattle effects. Selector 4 is already implemented on main and covered by the exact-SHA #2305 run; no second selector-4 host is needed.

Open implementation edges: the complete AttackAnimationList erase adapter, SetArmyMove animation callback, and equivalence of the existing SetBattle data helper at this temporary-team callsite. Preserve the entered-state mask as optional and do not assume zero when absent.


## Documentation checkpoint — BetrayFunc paired-slice handoff — CI #2308 — 2026-12-12

The new `docs/BETRAY_FUNC_NOTES.md` and corrected selector-3 handoff/research status were committed to `main` at `1fad0e1f0f605fd833e5efd640a26af9de4a11ac`. Exact-SHA GitHub Actions [#2308](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48993617703) passed all three jobs: native progression, Python, and SDL3 platform build. This is documentation/CI verification only; selector 3 is still the active implementation task and no BetrayFunc runtime code is claimed by this checkpoint.


## BetrayFunc MapRoute implementation checkpoint — CI #2310 — 2026-12-12

Commit `d938bddb3abcad8c947f4e78d85b0d769b9a75d3` added the staged selector-3/Betray MapRoute implementation and six regression groups for Branch A routing, Branch A without a neighbor, both Branch B owner cases, Sally provisional transfer and missing entered-mask failure atomicity. Exact-SHA CI [#2310](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48994737360) failed at the new test translation unit for two C++17 test-only declaration/equality issues; these are being corrected immediately. Do not claim selector 3 integrated until the suite executes and exact-SHA CI passes. The MapRoute method still returns explicit host-side requests for AttackAnimationList erasure, route animation and battle presentation; those effects are not executed by this data-only layer.


## Selector-3 MapRoute runtime checkpoint — CI #2311 partial verification — 2026-12-12

Exact-SHA CI [#2311](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48994843218) on `main` verified native progression **success** and Python **success**. The native log reports `[PASS] 129 MapRouteRuntime test groups`; the previous 24 expression action-4/5/6 groups and 75 GameEngine groups also pass. SDL3 remains in progress at the time of this record.

`MapRouteRuntime::applyExpressionSelector3` and six focused tests are now implemented: changed-team Branch A neighbor route, no-neighbor allocation, entered-mask Branch B SetBattle data handoff, the alternate base-owner Branch B, Sally provisional merge/ArmyInit, and failure atomicity when Game +0xA7EC is unavailable. The raw runtime stages mutations and commits the selector's final STATE_DATA +0x00 store only after all required data operations succeed.

Open: outer selector-3 Script command host/router and live GameEngine EventCtrl integration. Presentation owners for AttackAnimationList erase, SetArmyAnim, and SetBattle animation/event callbacks are still represented as explicit outputs; they are not claimed as executed.


## Selector-3 command host checkpoint — CI #2313 test-fixture failure — 2026-12-12

Commit `258a9b971d4b8cd6a6585ae52836ac14e99742d9` added the dedicated `ScriptExpressionAction3CommandHost`, router dispatch and four command-level regressions. CI #2313 compiled the new command/router/test code; native failed one assertion in the type-6 expression RHS test because the test did not mirror the Script snapshot into `ScriptExpressionVariableInputs::scriptSubstitutionSlots`. The current GameEngine input builder already does this synchronization. The test fixture is corrected in the following checkpoint; runtime semantics are unchanged by this correction.

## Sally-mode offset audit — first additional reader confirmed — 2026-12-12

`Scene::Game::updateSelectableBase()` is an additional reader of `Game +0xA698` in both slices (ARMv7 `0x0E5A8`, ARMv6 `0x0EEF4`). It performs an unsigned-byte read and returns immediately when zero. When nonzero, it updates the adjacent `Game +0xA618` binary32 value in 0.1 steps and changes `Game +0xA614` at the endpoints. This call does not write the Sally byte or own/free the provisional ARMY_DATA row. Exact instruction evidence is in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 9.

Next bounded task: classify all direct xrefs to `Game +0xA698` and `Game +0xABB8` in both ARM slices, separating true field accesses from literal-pool uses; then follow each provisional-row read/write to ARMY_DATA members and its lifecycle owner. Already confirmed activation, direct Sally-byte stores, ArmyInit callers, stale-index behavior and suspend normalization must not be repeated.

## Sally-mode offset audit — touchGauge provisional-row writer confirmed — 2026-12-12

`Scene::Game::touchGauge(CGPoint)` reads the provisional row index from `Game +0xABB8` and stores the selected troop amount into its `ARMY_DATA +0x08` field in both slices: ARMv7 `0x20858` → `0x20860`; ARMv6 `0x2159C` → `0x215A4`. It also updates the selected BASE_DATA pending-send slot at `+0xA0 + 4*activeState` (ARMv7 `0x2082C`; ARMv6 `0x21570`). This mutates the active provisional row without clearing `Game +0xA698` or calling `ArmyInit`; it is not an exit path. See `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 10.

Next bounded task: classify `longTapGauge()`'s separate in-mode `ARMY_DATA +0x08` writer and continue the complete direct reader/writer inventory of `Game +0xA698/+0xABB8` across ARMv6/ARMv7. Do not repeat the activation, direct flag-store, ArmyInit, stale-index, or suspend findings.

## Sally-mode offset audit — longTapGauge provisional-row write classified — 2026-12-12

`Scene::Game::longTapGauge()` reads `Game +0xA698` and `Game +0xABB8` before its repeat-send update. ARMv7 uses the `+0xA698` byte gate at `0x11790`, loads the provisional index at `0x11840`, and copies the selected BASE_DATA pending `+0xA0` amount into `ARMY_DATA +0x08` at `0x11850`. ARMv6 pairs are `0x1219C`, `0x1224C`, and `0x1225C`. This mirrors the recalculated pending amount into the provisional row; it is not a teardown. The +0xA6B0 multiplier, pending clamp and garrison floor are already detailed in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 9.

Next bounded task: classify remaining direct reader/writer references to `Game +0xA698/+0xABB8` in both ARM slices, focusing on display/input consumers and separating actual fields from literal-pool references. Do not repeat the detailed +0xA6B0 arithmetic or already proven Sally activation/ArmyInit/suspend paths.

## Sally-mode offset audit — constructor sentinel defaults confirmed — 2026-12-12

The primary `Scene::Game::Game()` constructor explicitly initializes `Game +0xABB8` to signed `-1` in both slices (ARMv7 store `0x338FC`; ARMv6 store `0x349E8`, using literal `0x34368 = 0xABB8`). It independently initializes Teleporter-resolution `Game +0xABBC` to `-1` (ARMv7 `0x33904`; ARMv6 `0x349F0`). This is fresh-object constructor behavior only; retry, GameSceneInit and suspend reset/restore behavior are not inferred from it. See `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 12.

Next bounded task: classify remaining `+0xA698/+0xABB8` display and input consumers in both ARM slices, distinguishing byte-gate use from provisional-row `+0x08` reads.

## Sally-mode offset audit — drawGauge presentation gate confirmed — 2026-12-12

`Scene::Game::drawGauge() const` performs an unsigned-byte read of `Game +0xA698` before gauge rendering. ARMv7 `0x20B54` branches to the return at `0x20D1C` when zero; ARMv6 `0x218E0` branches to `0x21AA8`. When nonzero, the method computes `gaugeRect()`, binds the gauge texture, and emits the gauge frame/base and Sally gauge overlay. It performs no Sally/army/base state writes. Exact paired paths are in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 13.

Next bounded task: classify `drawStopIcon()` and `drawArrow()` display reads of `+0xA698/+0xABB8`, especially their use of the provisional army soldier count.

## Sally-mode offset audit — drawStopIcon display gates confirmed — 2026-12-12

`Scene::Game::drawStopIcon() const` reads `Game +0xA698` as a byte gate, then resolves `Game +0xABB8` into ARMY_DATA and requires `ARMY_DATA +0x08 > 0` before scanning directional BASE_DATA neighbors and emitting stop-marker icons. ARMv7 offsets: A698 byte read `0x25F98`, ABB8 index `0x25FB0`, army count `0x25FB8`; ARMv6: A698 read `0x26DF4` (literal `0x271C4`), ABB8 index `0x26E0C` (literal `0x271C8`), army count `0x26E14`. The wrapper is read-only. Exact branch/lifecycle classification is in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 14.

Next bounded task: classify `drawArrow()`'s paired Sally byte/index/count gates and continue with `drawCharacterCount()` / `drawSelectableBase()`.

## Sally-mode offset audit — drawArrow display gates and neighbor traversal confirmed — 2026-12-12

`Scene::Game::drawArrow() const` uses `Game +0xA698` as a byte gate, then reads `Game +0xABB8` and requires the selected provisional `ARMY_DATA +0x08` troop count to be positive. ARMv7 offsets: A698 byte read `0x2638C`, ABB8 index load `0x263A4`, army count `0x263AC`; ARMv6: A698 read `0x271F4` (literal `0x273F4`), ABB8 index load `0x2720C` (literal `0x273F8`), army count `0x27214`. With both gates true, it checks the four BASE_DATA neighbor fields and calls the direction-specific arrow helper for existing neighbors (V7 `0x2643C/0x264A8/0x26514/0x26580`; V6 `0x272A4/0x27310/0x2737C/0x273E8`). No Sally, army, base, or dispatch mutation occurs. See section 15 of `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`.

Next bounded task: classify `drawCharacterCount()` and `drawSelectableBase()` consumers of `+0xA698/+0xABB8`, then audit remaining touch and item-selection gates.

## Sally-mode offset audit — drawCharacterCount source storage distinguished — 2026-12-12

`Scene::Game::drawCharacterCount() const` reads `Game +0xA698` as its mode gate but has no direct `Game +0xABB8` or ARMY_DATA reference. It obtains selected base `Game +0xA620`, passes viewport checks, and reads the active state's pending-send amount from selected BASE_DATA `+0xA0 + 4*activeState` (ARMv7 load `0x26EC8`; ARMv6 load `0x27D54`). That value is drawn through `NumberTexture::draw` (ARMv7 `0x26F3C`; ARMv6 `0x27DC4`). This is not a direct display of `ARMY_DATA +0x08`; see `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 16.

Next bounded task: classify `drawSelectableBase()`'s `+0xA698/+0xABB8` gates and its use of the provisional row/selected base.

## Sally-mode offset audit — drawSelectableBase provisional-row gate and four direction passes confirmed — 2026-12-12

`Scene::Game::drawSelectableBase() const` reads `Game +0xA698` as a byte gate and then reads the provisional row index from `Game +0xABB8`; `ARMY_DATA +0x08` must be positive. It uses `ARMY_DATA +0x0C` as the source base and `Game +0xA7E8` as the active state for `GetColIdx`/selectable texture resolution. ARMv7 gate/index/count offsets are `0x270D8/0x270F0/0x270F8`; ARMv6 are `0x27F88/0x27FA0/0x27FA8`.

The method checks all four BASE_DATA neighbor fields (+0x34/+0x38/+0x3C/+0x40), verifies the neighbor link/occupied sentinel, calls `IsTroops` per direction, tests `inViewRange`, and draws the selected-base overlay when eligible. IsTroops calls: ARMv7 `0x27194/0x272D0/0x27414/0x2763C`; ARMv6 `0x28044/0x28180/0x282C0/0x284FC`. The method is read-only. See `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 17.

Next bounded task: classify the remaining direct readers in `touchBegin`, `touchEnd`, `updateItemSelect`, and selected-base/item-selection paths. Separate the byte-only Sally gate from code that actually dereferences the provisional ARMY_DATA row.

## Sally-mode offset audit — touchBegin/touchEnd/updateItemSelect input gates classified — 2026-12-12

`touchBegin()` reads `Game +0xA698` to decide whether to test `touchGaugeRect()`: ARMv7 byte read `0x211A8`, ARMv6 `0x21F5C` (pool word `0x221CC`). A successful hit updates adjacent gauge-touch fields but does not read `+0xABB8`. `touchEnd()` uses the same byte to route an active Sally release into `singleTapEnd()` (ARMv7 `0x30A0C`, ARMv6 `0x319F4`, pool `0x31B54`); its inactive path handles the ordinary double-tap timer. `updateItemSelect()` reads the Sally byte (ARMv7 `0x313BC`, ARMv6 `0x32468`, pool `0x325CC`), then reads the selected BASE_DATA pending-send word `+0xA0 + 4*activeState` (ARMv7 `0x313E8`, ARMv6 `0x32494`). Positive pending send opens process 16 item-base selection; non-positive calls `cancelArmy()` and opens process 15/dialog mode 8. The wrapper does not directly read `+0xABB8`; that access belongs to `cancelArmy()`.

Evidence is in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 18. Next bounded task: classify `singleTapEnd()` and `singleTapEndSelectItemBase()` direct uses of the provisional index and their ARMY_DATA handoffs, without repeating the already established lifecycle result.

## Sally-mode offset audit — singleTapEnd allocation order and Teleporter row transfer confirmed — 2026-12-12

`singleTapEnd()` uses three `Game +0xA698` byte reads in both slices (V7 `0x2FEC0/0x30084/0x304C8`; V6 `0x30E88/0x3104C/0x3148C`). It gets a free army row (V7 `GetFreeArmy` call `0x3052C`; V6 `0x314F4`), stores the result into `Game +0xABB8` first (V7 `0x302D8`; V6 `0x312A0`), then tests `-1` before dereferencing. For a valid row it initializes +00 owner, +04=-1, +08=0 and +0C selected base; initializes the selected BASE_DATA pending slot from row +08; and then sets +0xA698=1 (V7 `0x30420`; V6 `0x313E8`) and records selected source +0xA620. A later unsuccessful selection tests +0xA698 and calls `cancelArmy` if still active. Details in section 19 of `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`.

`singleTapEndSelectItemBase()` transfers the provisional row index from `Game +0xABB8` to separate Teleporter owner `Game +0xABBC`, then sets +0xABB8=-1 (V7 load/copy/reset `0x21568/0x21578/0x2157C`; V6 `0x22340/0x2234C/0x22350`). It later resolves the row through +0xABBC (V7 `0x215D4`, V6 `0x223A8`), reads its +0x08 soldiers (V7 `0x215DC`, V6 `0x223B0`), debits selected BASE_DATA dispatch +0x8C, clears pending +0xA0, and clears +0xA698 (V7 `0x21630`, V6 `0x22404`). It does not ArmyInit the row in this function; +0xABBC remains the owner until teleport arrival cleanup. See section 20.

Next bounded task: finish the ARMv7 direct-reference list for +0xA698/+0xABB8 and pair every instruction/effective address with ARMv6 or explicitly retain it as unresolved. Produce a final table separating direct readers, direct writers, call-through accesses, and unproven bulk aliases.

## Sally-mode offset audit — AddSoldier selector-2 provisional-count reader confirmed — 2026-12-12

`Scene::Game::AddSoldier()` reads the Game selector `+0xA7E4` and uses the Sally provisional count only when selector == 2 and `Game +0xA698` is nonzero. It loads the provisional index from `Game +0xABB8` and `ARMY_DATA +0x08`, adding that amount into the base's soldier-cap calculation. ARMv7: selector read `0x13568`, flag byte `0x13578`, provisional index `0x13590`, Army +08 `0x1359C`. ARMv6: selector literal/read `0x13FAC/0x13FB0` (pool `0x14088`), flag literal/read `0x13FBC/0x13FC0` (pool `0x1408C`), provisional index literal/load `0x13FD0/0x13FDC` (pool `0x14090`), Army +08 `0x13FE4`. The method does not change the Sally flag/index or free the row. Full paired sequence is in `docs/GAME_SALLY_MODE_LIFECYCLE_AUDIT.md`, section 21.

Next bounded task: classify the exact direct refs in `updateBombItem`, `cancelArmy`, `BombardFunc`, `troop`, `BetrayFunc`, `suspendSave`, `SetBaseUser`, and `DamageCalculate`, pairing all ARMv7 sites with the ARMv6 literal-pool targets.


Menu childTouchMove/Cancel also have complete selector-branch receiver and raw target maps: Menu+0xDC4 selectors 1/2/5→MessageWindow(+0xB80), 3→Config(+0x04), 4→Explain(+0x290); the vtable +0x18/+0x20 words are exact and paired. Invalid selector values use a null-sentinel path. See FUNCTION_MENU_CHILD_TOUCH_BX_TARGET_NOTES.md.

- **Story Matrix[0] geometry values recovered:** Matrix[0]=(5,5), width=1247, height=1023, scroll max X/Y=(-3.2,4.48), scroll offset X/Y=(4.2,5.6). All six 11-element tables are extracted from the exact getter-selected Mach-O addresses; each 44-byte ARMv6/ARMv7 span is byte-identical. Next decode the ARMv6 VFP instruction words and derive the exact worldToViewPos formula. See `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.

- **Story worldToViewPos formula resolved:** ARMv6 VFPv2 decode and ARMv7 packed VFP flow produce the same scalar transform. With Matrix[0]=(5,5) and initial scale 0.5, V7's extra +64 pre-call anchor shifts the final view target by (-0.0256616,+0.0738221). Section-9 map.dat and trial/tgs targets are evaluated in the transform note, conditional on scale remaining 0.5; Game+42564 can be changed by zoom. See `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.

- **Story map scale runtime range confirmed:** Game::updateZoom clamps Game+42564 to 0.5f–1.0f and calls Game::zoom(float); doubleTapEnd/startZoom and pinch are active scale-changing paths. The V7/V6 final target delta is scale-dependent, with endpoints (-0.0256616,+0.0738221) at 0.5 and (-0.1642342,+0.2802737) at 1.0. GameScene executes EventCtrl/MapScrollFunc before the normal updateZoom tick; a running script bypasses that tick, but direct pinch/double-tap handlers may still call zoom. Next audit their selector-specific Script::isRun gates.

- **Story event/zoom frame order confirmed:** GameScene runs EventCtrl (including ScriptFunc and MapScrollFunc) before Script::isRun gating and before the normal updateZoom call in updateGamePlay. Active scripts skip that normal zoom tick, but direct pinch/double-tap handlers can call zoom. Next audit selector 6/16 input gates to determine whether direct zoom remains possible during a script.

- **Direct zoom bypass path narrowed:** selectors 6 and 16 can route touchMove into pinch→zoom without the selector-9/15 Script::isRun guard when +0xABC0>15 and +0xA87C==0. This is a general path, not the conditional section-9 path: if a compatible loader supplied event index 1, its deferred Story transition starts it under process 1, and childTouchMove process 1 returns without pinch. Stock section 9 does not validly reach the event directory, so no event-time scale can be reported. See `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`, section 6.


- **Game input gate field semantics recovered (static):** LoadMapData resets Game+0xABC0=0; each completed loadMapTexture increments it; Game::update enters GameScene after it exceeds 15. GameSceneInit sets Game+0xA87C through setDialogMode(0) and initializes the camera scale to 0.5. setDialogMode may later change A87C, so 0 is only the initialization value. If the reconstructed section-9 type-1 record were supplied by a compatible loader, its RunStartScript route would use process 1, whose childTouchMove case returns without pinch. None of these conditional values constitute a live section-9 event-time capture.


- **Section-9 invalid cursor access and physical read path resolved:** app calls mutable `__ZNSsixEm` at V7 0x6D37C / V6 0x6EB60; the exact iPhoneOS4.3 SDK implementation returns `data+index` without a length check or `std::out_of_range`, then caller performs LDRB at V7 0x6D384 / V6 0x6EB68. The parser string requests 0x2EE3 bytes; scalable-zone small allocator rounds it to physical class0x3000. The first invalid character address is inside that class, not beyond the physical malloc block. See sections 11–14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


- **Exact iPhoneOS4.3 SDK libstdc++ binary:** ARMv6/ARMv7 slices match the app's `/usr/lib/libstdc++.6.dylib` current7.9.0 / compatibility7.0.0 import tuple. Mutable `__ZNSsixEm` is unchecked and returns `data+index`; the caller immediately LDRB-reads it. The exact adjacent byte is not determined by the static image. See section 11 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


- **Mode-3 continuation after invalid length-byte reads:** the progress counter changes 0→1 after entry1, is overwritten with2 after entry2, then returns to3 after entry3; bound11 is never met. The first invalid index0x2EEB and the next cursor after its arbitrary byte0..255 both remain inside the 0x3000 scalable-zone class, but their contents are not zero-guaranteed. The second arbitrary byte may move a subsequent read past the class end. None of these bytes can recover the mode3 counter or prove event-directory reachability. See sections 9,13,14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.
- **SDK-era corroboration:** supplied Info.plist says iphoneos4.3 / SDK build8F191m / DTCompiler4.2; Apple OSS libstdcxx-52/53.4/56 share the unchecked mutable `basic_string::operator[]` body, and the full iPhoneOS4.3 SDK dylib's two slices exactly match the app's import version tuple. The exact binary proof supersedes source-only inference; see sections8,10,11 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


- **Exact iPhoneOS4.3 SDK libstdc++ binary recovered:** full `iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib` (1,534,928 bytes; Git blob `d07a2c87ebf3df74016d4ec69b32afd74d0621b0`). ARMv6/ARMv7 import tuples match the app. `__ZNSsixEm` performs no bounds check; the following LDRB is at V7 0x6D384 / V6 0x6EB68. The parser's 0x2EE3 C++ allocation is physically rounded to size class0x3000; the first read is within that block. See sections11–14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


- **Historical SDK implementation checkpoint:** exact SDK implementation and paired app call-site proof were first committed at `70e3272fe04a18880658f24f6daf3ab8e8b60829`. This documentation does not establish a native event-directory or camera execution path for stock section 9.


- **Section-9 parser working-buffer capacity resolved (ARMv6/ARMv7):** ReadBuffPackData first creates a temporary size-0x2ED6 string with page-rounded capacity 0x2FE3 and allocation request 0x2FF0, then calls `_M_leak_hard` before directly copying section bytes; this marks the temporary representation leaked. MapData::LoadMapData assigns it into its parser-local string at `sp+448`; `_M_grab` therefore uses `_M_clone`, which requests capacity equal to logical length 0x2ED6 with old_capacity 0x2FE3. Since the new capacity is not greater than old capacity, page rounding is skipped. The parser's actual working allocation request is `0x2EE3` bytes (12-byte `_Rep` plus 0x2ED7 character bytes). Its first invalid LDRB address at data+0x2EEB is 0x14 past the one-past end of that request. Section 13 resolves the physical allocator class to 0x3000; the exact adjacent byte remains Open and no device fault is asserted. Full paired sequence, COW proof and arithmetic: section 12 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.


- **Current documentation checkpoint:** `8c3edcf0ff421f88b69078f95279d43c711cf7bc` records the exact iOS 4.3 scalar-new → malloc → scalable-zone path and `clear=0`; its exact-SHA GitHub Actions #2812 is currently in progress.


- **Section-9 physical allocator and clear behavior resolved (iPhoneOS4.3 SDK, ARMv6/ARMv7):** `_S_create` requests0x2EE3 via scalar `operator new`→`_malloc`; scalable-zone `_szone_malloc` passes clear=0. `_szone_malloc_should_clear` rounds the request into 24×512=0x3000. The first invalid LDRB at data+0x2EEB is within the physical class (0x109 bytes remain), and the next cursor after its arbitrary byte0..255 is also within the class. Neither byte is guaranteed zero; the exact byte depends on heap history. The second arbitrary byte may move a subsequent cursor past the class end. This remains an invalid std::string subscript/undefined behavior; mode3 counter remains3/11. Paired PCs and source/binary proof: sections13–14 of `docs/MAP_STORY_MODE3_PREFIX_PAYLOAD_NOTES.md`.
