# ConditionCheck category 0 — expression-variable owner audit

Last updated: 2026-12-12

## Confirmed native layout

The source evidence is recorded in `docs/MAP_EVENT_NOTES.md`, under “ConditionCheck — numeric condition-type dispatch” and “Command argument layout — opcode 3 (expressionScript)”.

When `IsEventAppear` dispatches ConditionCheck category 0, the condition payload begins at descriptor +8:

| Descriptor offset | Native type | Use |
|---:|---|---|
| +8 | signed 8-bit | first GetExpressionVariable type |
| +9..+10 | signed BE16 | first resolver argument |
| +11 | signed 8-bit | comparison: 0 ==, 1 !=, 2 <, 3 >, 4 <=, 5 >= |
| +12 | signed 8-bit | a second resolver is selected only when this equals 1 |
| +13 | signed 8-bit | second GetExpressionVariable type when +12 == 1 |
| +14..+17 | signed BE32 | second resolver argument when +12 == 1; otherwise the immediate second value |

The comparison uses signed integer operands. The exact +12 test is equality with 1; do not treat every nonzero byte as enabling the second lookup.

## Confirmed GetExpressionVariable dispatch

`Script::GetExpressionVariable(char type, int argument)` is documented at ARMv7 0x70240 and has the same selector layout in the inspected ARM slices:

| Signed type | Accepted argument | Native source |
|---:|---|---|
| 0 | 0 | `Game::getAliveStateCount()` |
| 0 | 1 | `Game::getTurnCount()` |
| 0 | 2 | `Game +0x10 / 30`, using native integer arithmetic |
| 1 | 0 | `Game::getNeutralBaseCount()` |
| 1 | 1..4 | `Game::getBaseCount(argument - 1)` |
| 2 | 0..4 | `Game::getSoldierCount(argument - 1)`; argument 0 selects neutral |
| 3 | passed through | `Game::getTeam(argument)` |
| 4 | passed through | `Game::getGeneral(argument)` |
| 5 | 0..2 | event army user, soldier, or destination base; returns 0 when no event army exists |
| 6 | 0..19 | Script-owned integer array at Script +0x78 |

Unsupported type/argument combinations return native zero. This is different from a missing *owner snapshot*: the portable integration must not silently map unavailable source data to zero unless that exact native branch is established for the input.

## Confirmed Script +0x78 producer/consumer relationship

The Script integer array at +0x78 is not hypothetical:

- Opcode 5 `substituteScript` stores its computed signed integer at the destination index in Script +0x78.
- Opcode 3 `expressionScript`, action selector 6, can assign/add/subtract an entry in the same 20-element array.
- `GetExpressionVariable(type=6, argument)` reads this array at indices 0..19.

This proves a concrete Script-owned expression-variable source for type 6 and an existing producer/consumer relationship. It does not supply the other type domains or justify assigning story meanings to the array slots.

## Current implementation boundary

No category-0 evaluator is added by this checkpoint. The next audit checks whether current `GameEngineRuntime` / `MapRouteRuntime` state contains sufficient, authoritative providers for types 0–5, and whether event-army getters can be backed without fabricating state.

The eventual portable resolver should be an explicit optional query for each source. A source may return:
- a proven numeric value;
- native zero for a confirmed native no-object/default branch;
- unavailable when the required Game-owned data is not present.

Do not infer `getTeam` or `getGeneral` from similarly named UI mappings, and do not infer alive-state count from ownership counts without tracing the native callee. Do not equate Script timer/field aliases until their width and call path are checked.



## Confirmed Game/MapRoute providers found in the repository

The owner search established these additional source-to-runtime correspondences:

- **Expression type 0, argument 1 — turn count:** the native table maps this to `Game::getTurnCount()`. The existing `GameEngineState::turnCountA7F8` field is already the optional projection of the native Game +0xA7F8 turn counter. This source can be read when that field is populated.
- **Expression type 1, argument 0 — neutral base count:** `getNeutralBaseCount()` is total occupied BASE_DATA records minus the sum of the four player-state base totals.
- **Expression type 1, arguments 1..4 — per-state base count:** `GetBaseNum(state)` sums the eight signed counters at each STATE_DATA +0x64..+0x83. `MapRouteRuntime` already owns the corresponding `StateBaseTypeCounters` object, initialized by the native MapData-load scan and updated by the confirmed SetBaseUser transition.
- **Expression type 3 — team ID:** the paired map-record note confirms `Game::getTeam(stateIndex)` reads that state's STATE_DATA +0x00 team index. `StateDataRuntime::teamIndex(state)` is the current optional read-only projection.
- **Expression type 4 — general ID:** the same note confirms `Game::getGeneral(stateIndex)` returns that state's STATE_DATA +0x14 word. `GameEngineState::stateGeneralIdsA14` is already optionally populated by the Free Map section regulation bit 0x02; complete imported STATE_DATA raw records also retain +0x14 and can back a raw accessor.
- **Expression type 2 — soldier count:** paired AddSoldier/GetSoldier notes establish that `GetSoldier(state)` scans all 100 BASE_DATA rows, skips only empty +0x00 == -1, adds the requested base soldier slot, and then scans all 30 ARMY_DATA rows adding +0x08 whenever ARMY_DATA +0x00 matches the requested state. `MapRouteRuntime::copyAddSoldierArmySnapshot()` already returns these owner/count pairs only when all 30 army rows are present. The expression dispatch maps argument 0 to state -1 (the native neutral soldier-count case) and arguments 1..4 to states 0..3. The five BASE_DATA slots are already retained by `BaseRuntimeState`.
- **Expression type 5 and type 6:** type 5 reads properties of the current event army, a Game-owned object not yet projected in `GameEngineState`. Type 6 reads Script +0x78; the native opcode-5 and expressionScript action-6 producers are known, but this array and those producer paths are not yet represented in the current Script runtime.

This means category 0 need not be all-or-nothing. The owner model can safely resolve types 0/1/2/3/4 only where the corresponding source inputs are present, and leave the remaining type0 selectors plus types 5/6 explicitly unavailable for the existing injected whole-predicate fallback. However, the Game +0x10 / 30 value (type0 argument 2) is not yet mapped to a distinct typed engine field; do not alias it to Script timer flags merely because of the embedded Script offset.



## Important non-equivalence: Game::getSoldierCount vs GetSoldier/GetBaseSoldier

The source notes establish three separately named methods and their currently proven consumers:

- Expression selector type 2 calls `Scene::Game::getSoldierCount(stateIndex)`; its expression argument 0 maps to state -1, described by the GetExpressionVariable table as the neutral soldier count.
- AddSoldier's global cap calls `Scene::Game::GetSoldier(state)`, which for states 0..3 sums that state's garrison slot across every occupied BASE_DATA row plus all ARMY_DATA +0x08 rows owned by that state. Its current disassembly note describes only indices 0..3 and does not establish a state -1 behavior.
- `Scene::Game::GetBaseSoldier(baseIndex)` is a different per-base getter. Its state selector comes from BASE_DATA owner +0x04; owner -1 maps to BASE_DATA soldier slot 4 (+0x18), while owners 0..3 select slots 0..3. The neutral slot is seeded from the map record input byte 2.

This does **not** prove that Game::getSoldierCount is implemented by either GetSoldier or GetBaseSoldier, nor does it prove that its global count aggregates the same army records. Therefore ConditionCheck category0 expression type2 remains delegated until the exact Game::getSoldierCount body/call semantics are traced. The current MapRoute raw BASE_DATA/ARMY_DATA snapshots are not sufficient evidence to substitute a similarly named routine.

Other remaining owner gaps stay explicit:
- type0 argument 0: exact `getAliveStateCount()` population rule not recovered; do not infer it from entered/non-ruined or alive flags without a traced body.
- type0 argument 2: reads Game +0x10 and divides by 30; do not alias it to any Script +0x0C byte/flags merely because the Script subobject begins at Game +0x04.
- type5: event-army accessors not projected in GameEngineState.
- type6: Script +0x78 values not yet owned/projected by ScriptEventRuntime; producers are known but not wired.



## ConditionCheck category 0 — partial runtime implementation — 2026-12-12

The earlier statement above that no category-0 evaluator was added is superseded by the implementation now present on main.

### Runtime projection

`core/script/script_event_runtime.hpp` now defines `ScriptExpressionVariableInputs`, `resolveScriptExpressionVariable()`, and `evaluateConditionCheckType0()`.

The evaluator preserves the confirmed wire layout:
- signed +8 selector and signed BE16 +9..+10 first argument;
- signed +11 operator, with all six signed comparisons (0 ==, 1 !=, 2 <, 3 >, 4 <=, 5 >=);
- signed +12 enables the second lookup only when exactly 1;
- signed +13 second selector and signed BE32 +14..+17 second argument, or +14..+17 as immediate signed BE32 otherwise.

The same resolver is applied to both the left and optional right operands. Missing runtime owner data returns unavailable and continues to the injected whole-predicate host. Confirmed unsupported selector/type combinations return the native zero default only where that behavior is established.

### Wired owners

The current engine-owned input builder in `GameEngineRuntime::runScriptEventCheck()` and the matching Free Map EventDataInit bootstrap path supply these concrete providers:

| GetExpressionVariable selector | Current runtime source |
|---|---|
| type 0, argument 1 | optional `GameEngineState::turnCountA7F8` |
| type 1, argument 0 | `MapRouteRuntime::neutralBaseCount()` |
| type 1, arguments 1..4 | four `MapRouteRuntime::baseCountForState()` values |
| type 3, valid state index | `StateDataRuntime::teamIndex()` |
| type 4, valid state index | regulation-seeded `stateGeneralIdsA14`, otherwise raw `StateDataRuntime::generalIndex()` |

Both paths evaluate the native category-0 result before trying the injected predicate. A native false is final and cannot be overridden by host true. The same applies to the host fallback when a valid source is not owned.

### Still unavailable — do not alias similarly named APIs

- type 0, argument 0: `Game::getAliveStateCount()`; its precise population rule is not yet owned by the runtime.
- type 0, argument 2: `(Game +0x10) / 30`; this Game field is not represented by a confirmed distinct engine input.
- type 2, arguments 0..4: `Game::getSoldierCount(argument - 1)`. Existing `GetSoldier` and `GetBaseSoldier` projections are distinct native methods; the exact `getSoldierCount` body has not yet been shown equivalent to either.
- type 5, arguments 0..2: current event-army user/soldier/destination getters; the event-army owner is not yet projected in `GameEngineState`.
- type 6, arguments 0..19: Script +0x78 array. Its opcode-5 and expressionScript action-6 producers are documented, but the array and those producer commands are not yet owned by the current Script runtime.

These cases remain injected-host fallback. Do not substitute MapRoute soldier counters for type 2, derive alive-state count from ownership, alias Game +0x10 to a Script timer, invent an event army, or default Script +0x78 entries to zero.

### Test and CI correction history

The category-0 EventDataInit false fixture originally wrote its immediate value 4 at descriptor +14 (the most significant byte of the BE32), unintentionally testing `0x04000000`. It now writes at +17. The same test also had an early return that made the unknown-source host-fallback assertions unreachable; the test was split into reachable assertions and now encodes unowned type-0/argument-0 GetAliveStateCount input.

The following GameEngine test compile failure was independent: the new `makeEngineCategoryZeroEvent()` fixture called `makeNativeTimerEventDescriptor()` before its definition. A matching forward declaration was added before the helper.

Fix commits:
- `dbf88c716fb87f67fbc709a4e1e7981c33a14e32` — correct BE32 fixture offset and restore reachable fallback assertions.
- `34fc1d3aeb6fd50463cd7f53420efe0366f6e26d` — forward-declare the shared timer descriptor fixture.

Workflow #2166 failed at the incorrect Free Map fixture assertion. #2167 then passed the Free Map Script test step but failed to compile GameEngineRuntime tests due the helper declaration order. Workflow #2168 is the exact-SHA validation for the declaration fix; do not mark this checkpoint CI-green until #2168 completes all three jobs.


## Resolved native owner: Game::getSoldierCount(int) is a tail-call to GetSoldier(int) — 2026-12-12

The original universal Mach-O was retrieved from the existing project Library, not re-uploaded by the user. Source provenance:

- ZIP `Hills and Rivers Remain.zip`, size 4,672,642 bytes, SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Main executable, size 4,047,536 bytes, SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Universal Mach-O contains ARMv6 and ARMv7 slices. The symbol table retains the method names and function addresses.

### Exact call relationship in both slices

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::GetSoldier(int) const` | `0x13B24` | `0x130DC` |
| `Scene::Game::getSoldierCount(int) const` | `0x13E98` | `0x13450` |
| `Scene::Game::GetBaseSoldier(int) const` | `0x11FC8` | `0x115D4` |

Both `getSoldierCount(int) const` bodies consist of a single unconditional branch to `GetSoldier(int) const`. This directly resolves the earlier non-equivalence concern: Expression selector type 2 uses the exact `GetSoldier` aggregate, not `GetBaseSoldier`.

The `GetExpressionVariable(char,int)` caller maps type-2 argument 0..4 to `GetSoldier(argument - 1)`:
- ARMv6 `0x71B2C..0x71B3C` performs the subtract-one and call;
- ARMv7 `0x702F4..0x70304` does the same.
Arguments greater than 4 take the native zero-return path.

### Exact GetSoldier aggregation

Both ARM bodies implement the same order and signed 32-bit accumulation:

1. Valid state index is -1 through 3. Values outside this range return native zero.
2. State -1 maps to BASE_DATA soldier slot 4 (+0x18). States 0..3 select slots 0..3 (+0x08..+0x14).
3. Iterate BASE_DATA rows in ascending index order, 0..99. Skip a row only when BASE_DATA +0x00 (base type) equals -1. Add the signed 32-bit word at +0x08 + 4*slotIndex for every remaining occupied base. Owner state is not tested; this is a slot-index sum across all occupied bases.
4. If the selected slot is 4 (state -1), return immediately after the BASE_DATA pass. The neutral count does **not** scan ARMY_DATA.
5. For states 0..3, iterate every ARMY_DATA row, 0..29, in order. When ARMY_DATA +0x00 equals the requested state, add signed +0x08 (soldier count). No route-progress filter is applied.
6. Accumulation uses native 32-bit ADD semantics (low 32-bit wrap); preserve the signed bit pattern for subsequent comparisons.

This is different from `GetBaseSoldier(baseIndex)`, which selects a single base's soldier slot by that BASE_DATA record's owner. It is also different from other callers of `GetSoldier` that may impose additional game-specific caps after obtaining its raw aggregate.

### Direct implementation consequence

`MapRouteRuntime` already owns all 100 decoded BaseRuntimeRecord soldier-slot arrays and, when fully restored, all 30 ARMY_DATA records with owner/+0x08 count. It can therefore implement the exact projection without accepting a duplicate caller-supplied snapshot:
- neutral expression argument 0 maps to state -1 and requires only the 100 BASE_DATA rows;
- expression arguments 1..4 map to states 0..3 and additionally require a complete 30-row ARMY_DATA snapshot;
- unavailable/incomplete rows must remain `nullopt` so category 0 uses the injected predicate fallback, rather than treating missing army rows as empty.

The earlier “Game::getSoldierCount body unavailable / do not alias GetSoldier” warning above is superseded by this verified symbol+instruction-level call trace.


## ConditionCheck type 2 — GetSoldierCount implemented and CI verified — 2026-12-12

The method identity and aggregation described above are now implemented in `MapRouteRuntime::nativeGetSoldierCount(stateIndex)`.

- The method scans all 100 owned `BaseRuntimeRecord` rows in ascending index order, skipping only rows whose native base type is -1. It adds the selected signed slot using native 32-bit wrapping arithmetic.
- Input state -1 selects base soldier slot 4 and returns immediately after the BASE_DATA pass. It never requires or scans ARMY_DATA.
- Input states 0..3 select slots 0..3, then use the existing `copyAddSoldierArmySnapshot()` owner projection. This requires all 30 ARMY_DATA rows. It adds +0x08 only for rows whose +0x00 owner matches the requested state, preserving row order and signed word values.
- Invalid GetSoldier state selectors return native zero. A valid state with incomplete ARMY_DATA remains unavailable (`nullopt`); partial sums are not exposed as valid results.

`ScriptExpressionVariableInputs::soldierCountByExpressionArgument[0..4]` now maps type-2 arguments directly to `nativeGetSoldierCount(-1..3)`. The expression resolver preserves native zero for out-of-range arguments and unknown for a valid but unowned aggregate.

Both consumers are connected:
- `GameEngineRuntime::runScriptEventCheck()` builds all five values from its current `MapRouteRuntime`.
- `GameApplication::createFromFreeMapFile()` computes the initial neutral value from BASE_DATA and can restore an optional complete image from `GameEngineHost::scriptInitialArmyDataSnapshot()` before EventDataInit. The same image is imported into the long-lived runtime. When no army image is supplied, arguments 1..4 remain unavailable and use the injected appearance host rather than empty armies.

Strict regression coverage:
- `tests/cpp/test_map_route_runtime.cpp`: 123 groups, including neutral-without-army, all faction owner matching, slot sums across occupied bases irrespective of owner, signed negative army counts, native 32-bit wrap and incomplete-table behavior.
- `tests/cpp/test_game_engine_runtime.cpp`: 56 groups, including type-2 expression mapping, live engine EventCheck true/false, neutral early-return and injected fallback when ARMY_DATA is incomplete.
- `tests/cpp/test_game_application.cpp`: 15 groups, including Free Map EventDataInit neutral and faction resolution from the optional initial army image, plus host fallback when it is absent.

GitHub Actions [#2189](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48928132090) passed exact main SHA `7f33e0067ff4970559fb08040851c0c21207b399`. All three jobs succeeded: `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. Native logs confirm `[PASS] 123 MapRouteRuntime test groups` and `[PASS] 56 GameEngineRuntime test groups`.



## Resolved native owner: Game::getAliveStateCount() — four selected states minus ruin flags — 2026-12-12

The original universal Mach-O was retrieved from the existing project Library and both ARM slices were compared. The executable provenance is unchanged:
- ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- main executable SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

### Exact count function

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::getAliveStateCount() const` | `0x1029C` | `0xF8C8` |
| `Scene::Game::isRuinState(int) const` | corresponding paired symbol | `0xF7D0` |
| `Scene::Game::getAliveState() const` | corresponding paired symbol | `0xF7EC` |
| `Scene::Game::SetGameEnd()` | `0x167B8` | `0x15CA4` |

Both `getAliveStateCount()` bodies are the same four-state loop. For i=0..3:
1. Test bit i in Game +0xA7EC.
2. If the bit is clear, skip the state.
3. Otherwise read `boost::array<bool,4>[i]` at Game +0xA810+i.
4. Increment the result only when that bool byte equals zero.

Therefore the exact calculation is:

`aliveCount = count(i in 0..3 where (Game+0xA7EC & (1<<i)) != 0 && ruinState[i] == false)`.

This is not a base count or army count. It uses only the Game entry-state mask and four Game-owned ruin booleans. Mask bits above bit 3 are not read by this function.

The type-0/argument-0 GetExpressionVariable branch calls this method directly:
- ARMv6 caller: 0x71ACC..0x71AD4.
- ARMv7 caller: 0x70294..0x7029C.
That establishes the ConditionCheck category-0 source without deriving it from unrelated counters.

### Ruin-state writer and new-game/resume initialization

`Game::SetGameEnd()` is called from the main Game update immediately after `TurnEndFunc` and before the subsequent Bombard tail:
- ARMv7 Game update call site: 0x30DD4 to `SetGameEnd()`.
- ARMv6 paired call site is in the corresponding Game update body.

For each selected state i=0..3:
- if ruinState[i] is already nonzero, no new work is performed;
- otherwise call `GetSoldier(i)`;
- if the result is nonzero, keep ruinState[i] false;
- if the result is zero, write ruinState[i]=true and then issue the two native Script EventCheck calls present at the SetGameEnd callsite.

This is a one-way runtime transition in SetGameEnd; the function does not clear a ruin flag.

`Game::GameStart(bool)`:
- ARMv7 entry 0x37F10; ARMv6 entry 0x39064.
- When the bool parameter is false, calls `std::fill<bool*>` on exactly [Game +0xA810, Game +0xA814), resetting all four ruin bytes to false.
- When the parameter is true, the conditional branch skips this four-byte fill.

Suspend persistence:
- `Game::suspendSave(bool)` ARMv7 0x2BBAC serializes the four-element `boost::array<bool,4>` beginning at Game +0xA810 with `ipl::copy<array<bool,4>, back_insert_iterator<vector<int>>>` (call at 0x2BFD8).
- `Game::suspendLoad()` ARMv7 0x389E8 calls `GameStart(true)` at 0x38AE0, then copies the four saved integer values back into the four bool slots at Game +0xA810 (copy at 0x38C28). The paired ARMv6 suspend path uses the same order and storage.
- Resume entry `startResumeGame(int)` invokes `suspendLoad()` after GameScene initialization, then clears the suspend source. The four saved ruin states therefore survive resume.

### Runtime modelling constraint

The mask source is already represented by `GameEngineState::enteredStateMaskA7EC`. The four ruin booleans are not yet owned by the portable engine. Implement them as one optional complete `std::array<bool,4>` (or an equivalent four-option state only if partial validity is needed) in `GameEngineState`, so the existing `GameEngineGlobalsSnapshot` copies/restores them automatically.

Do not initialize these flags to four false values merely because a MapState or new GameEngineRuntime is constructed. A concrete owner must distinguish:
- fresh `GameStart(false)`: known array of four false values;
- resume `GameStart(true)` followed by suspendLoad: restored four saved booleans;
- no Game/save snapshot: unknown, so ExpressionVariable type0/argument0 stays host-fallback.

For runtime progression, SetGameEnd or the live Game owner can update the owned four bytes; no portable default may revive a ruin state. The SDL/platform repository currently has no concrete native GameStart/suspend loader, so supply this array through an explicit GameEngineHost state seam until that integration exists.



## Implementation superseding earlier boundary text — GetAliveStateCount now owned — 2026-12-12

The earlier `Current implementation boundary`, `Still unavailable` list, and final `Runtime modelling constraint` above are historical for type-0/argument-0 and must be read with this update.

**Now implemented and CI-verified:**
- `ScriptExpressionVariableInputs::aliveStateCount` is populated by `evaluateGetAliveStateCount(mask, ruinFlags)`.
- The exact source is Game +0xA7EC low four selected bits and Game +0xA810..+0xA813 ruin booleans. Return the number of selected states with ruin flag false.
- If the mask is absent, return unavailable. If the low-four-bit mask is zero, return native zero even without a ruin image. If at least one state is selected but ruin flags are absent, remain unavailable.
- `GameEngineState::ruinStateFlagsA810` owns the optional complete four-boolean value and is captured/restored through `GameEngineGlobalsSnapshot::game`.
- `GameEngineHost::scriptRuinStateFlagsA810()` is the import seam. It must return four false values for a confirmed fresh `GameStart(false)`, or the exact four persisted bools following `GameStart(true)` + `suspendLoad()`. No automatic default is added.
- Both GameApplication bootstrap EventDataInit and GameEngine runtime EventCheck populate the same expression input. A native false comparison is final; injected host true cannot replace it.

Tests cover exact selected-state counting, zero mask, missing mask/ruin image, fresh/resume-known values, runtime native false and host fallback. GitHub Actions [#2210](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48963808926) passed exact main SHA `df96908a3eaee7d29948baa3b79f63f2bb4f276a`: 41 Free Map Script groups, 27 ConditionCheck groups, 59 GameEngineRuntime groups; Python and SDL3 jobs passed; SDL3 CTest 3/3.

**Remaining unavailable sources** stay limited to type-0/argument-2 (Game +0x10 / 30, source/lifecycle needs an independent audit), type-5 current event-army getters, and type-6 Script +0x78 array. Type-0/argument-0 must be removed from any remaining-open checklist. The native body/writer/persistence findings remain in the preceding original-binary section above.

## Implementation superseding earlier type-0 argument-2 boundary — 2026-12-12

The selector table's earlier “Game +0x10” label was incorrect and is corrected in `docs/MAP_EVENT_NOTES.md`. Both ARM slices show `Script::GetExpressionVariable` type 0 / argument 2 reading `[Script*,#0x10]) and signed-dividing by 30. The exact original executable SHA and instruction sites are recorded in the native note.

**Now implemented and CI-verified:**
- `ScriptExpressionVariableInputs::scriptTimerValueA714` receives the optional owned Script +0x10 word.
- `resolveScriptExpressionVariable(0,2)` returns signed `scriptTimerValueA714 / 30), matching truncation toward zero; absent source remains unavailable.
- Live GameEngine EventCheck passes `GameEngineState::scriptTimerValueA714`.
- Free Map GameApplication bootstrap obtains the initial optional value from `GameEngineHost::scriptInitialTimerValueA714()`, uses it for EventDataInit and retains it in the long-lived engine state.
- Timer flag byte Script +0x0C is not used as the expression value.

CI [#2221](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48964949222) passed exact SHA `488d308212d50de6632c1ea9c8bab5ee91729087): 41 Free Map Script groups, 27 ConditionCheck groups, 61 GameEngineRuntime groups; Python and SDL3 successful; SDL3 CTest 3/3.

Remaining unavailable: type 5 event-army getters and type 6 Script +0x78 array (pending initialization/save lifecycle audit). Type 0 / argument 2 is no longer an open boundary.


## Type 6 Script +0x78 — lifecycle audit result — 2026-12-12

The type-6 reader and both known writers are fully mapped in the new `docs/MAP_EVENT_NOTES.md` section “Script +0x78 substitution array — reader, writers, and fresh/suspend lifecycle”.

The earlier statement that type 6 was still waiting for its lifecycle audit is superseded. The result is **not** that the array starts at zero:
- fresh Game allocation uses operator new without whole-object zero-fill;
- Base constructor sets only its vptr;
- Script constructor and ScriptInit do not write the twenty words;
- fresh GameStart(false) leaves untouched words indeterminate;
- getSuspendSaveData/setSuspendSaveData serialize/restore all twenty words on resume;
- opcode 5 (substituteScript) writes one indexed soldier count;
- expressionScript action selector 6 writes one indexed value via assign/add/subtract; operation 3 first applies Common::Random(rhs+1).

Portable rule: represent each slot as an optional signed 32-bit value. Fresh slots start unavailable. A successful writer establishes the selected slot only. Resume may establish all twenty from the saved vector. The reader returns zero for an out-of-range index as native code does, but a valid in-range slot that has never been initialized/written must remain unavailable in the portable model; do not substitute zero for undefined native memory.

Randomized expression-action-6 operation 3 requires a native-compatible injected RNG. The type-6 writer must remain explicitly unavailable for that branch until such RNG is supplied; operations 0..2 can be modelled independently when RHS inputs and old slot state are known.



## Script GetExpressionVariable type 6 — portable ownership and reader — CI #2237 — 2026-12-12

The lifecycle audit above is now implemented in the portable Script runtime.

- `ScriptEventRuntimeSnapshot` owns twenty `std::optional<int32_t>` slots for native Script `+0x78..+0xC4`. Default construction leaves every slot unavailable, because neither fresh Game/Script construction nor ScriptInit writes this range.
- `ScriptExpressionVariableInputs` carries the same optional 20-slot projection. `resolveScriptExpressionVariable(6, argument)` returns the known signed word for indexes 0..19, leaves an untouched in-range slot unavailable, and returns native zero for indexes below 0 or above 19.
- Free Map `EventDataInit` overlays type-6 inputs from its candidate Script snapshot while retaining other Game/Map expression owners. Runtime EventCheck copies the current engine-owned Script slots into the same resolver inputs. A known value is authoritative; an unknown value remains eligible for the injected predicate fallback.
- `GameEngineGlobalsSnapshot` already copies the complete optional Script snapshot, so it now preserves the values and the per-slot known/unavailable mask without a second serialization layout.
- The typed suspend restore helper accepts only the confirmed complete 72-word Script vector and restores local vector words 31..50 into the 20 Script slots. A 71-word partial or an oversized vector is rejected without changing any slot. Those indices correspond to Script `+0x78..+0xC4`; each word is signed int32.

Strict tests: 7 `Script type-6 substitution reader/suspend` groups, covering fresh unknown slots, native invalid-index zero, signed values, exact 31..50 suspend extraction, wrong-size failure atomicity, partial-known snapshot copy, and ConditionCheck category-0 use as either operand. Integration tests exercise Free Map EventDataInit host bypass/fallback and GameEngine EventCheck host bypass/fallback.

GitHub Actions [#2237](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966363263) passed exact main SHA `b54b6fa40b7349c9c347519a6b2884d1eb7fcb6a`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs report 43 Free Map Script test groups, 7 type-6 reader/suspend groups, and 63 GameEngineRuntime groups.

This checkpoint implements the type-6 reader and restore projection only. Neither expressionScript action-6 writes nor opcode-5 substituteScript writes are connected yet. Fresh untouched slots remain unknown, and the concrete opcode-5 BASE_DATA/Sally/ARMY_DATA producer still requires an authoritative Game owner.


## expressionScript action selector 6 — writer implementation — 2026-12-12

The native Script +0x78 writer is now connected for expressionScript outer action selector 6. Its command host resolves the immediate or variable RHS using the shared GetExpressionVariable resolver, refreshes type-6 inputs from the current Script snapshot, and applies the native operation to one optional slot. Add/subtract preserve 32-bit wrap and require a known prior value; assignment can establish an unknown slot. Operation 3 requires a dedicated Script-local raw MT host for positive bounds and uses the exact Common::Random shift/modulo transform.

See `docs/SCRIPT_EXPRESSION_ACTION6_RUNTIME_NOTES.md` for the full command/RNG contract and CI evidence. Opcode 5 remains a separate unimplemented writer.
