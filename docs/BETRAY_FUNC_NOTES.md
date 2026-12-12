# Scene::Game::BetrayFunc — paired ARMv6/ARMv7 behavior

Last updated: 2026-12-12

## Evidence identity

The inspected source is the supplied universal Mach-O recorded in `docs/SOURCE_MATERIALS.md`:

- Archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Main executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Both ARMv6 and ARMv7 slices were inspected.

Entry points:

| Function | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::BetrayFunc(int,int)` | `0x2C3F4` | `0x2B4C8` |
| Loop-tail / epilogue-return range | loop tail `0x2C9BC`; epilogue/return `0x2C9E4–0x2C9EC` | function end `0x2BAC0` |
| Outer `expressionScript` selector-3 BetrayFunc call | `0x71D60` | `0x70530` |

The two slices have the same control-flow and data effects for the paths described below; the address differences are compiler/layout differences, not alternate gameplay behavior.

## Selector-3 caller contract

The common `Script::expressionScript` parser runs before selector dispatch. It resolves immediate or expression-variable RHS, and its operation-3 Script-local RNG prelude occurs before the outer action selector is tested.

The selector-3 branch is:

| Effect | ARMv6 | ARMv7 |
|---|---:|---:|
| unsigned RHS upper-bound test (`RHS <= 3`) | `0x71D28–0x71D30` | `0x704F8–0x70500` |
| read old `STATE_DATA[index] +0x00` and compare | `0x71D34–0x71D54` | `0x70504–0x70524` |
| conditional call to BetrayFunc | `0x71D58–0x71D60` | `0x70528–0x70530` |
| select the same STATE_DATA row and reach common store | `0x71D64–0x71D78` | `0x70534–0x70548` |
| final common `str RHS,[STATE_DATA row]` | `0x71FDC` | `0x707EC` |

Confirmed behavior:

1. The resolved RHS is compared unsigned against 3. Values outside 0..3 return through the common synchronous exit without calling BetrayFunc or writing STATE_DATA.
2. The BE16 operand at command +2 selects the STATE_DATA row. Native code indexes the four-row array directly; it does not add a separate portable bounds guard. A safe implementation must reject indexes outside 0..3 rather than emulate an out-of-bounds access.
3. If the selected row's old +0x00 value equals RHS, BetrayFunc is skipped.
4. If the values differ, the caller invokes `BetrayFunc(stateIndex,RHS)` exactly once.
5. In both the equal and changed cases, the caller then reaches the shared store which writes RHS to selected `STATE_DATA +0x00`. The persistent team write belongs to the caller, not to BetrayFunc.

Selector 4 is a separate already-integrated path on current `main`: it validates RHS 0..11 and writes selected `STATE_DATA +0x14`. Its implementation and tests are covered by CI #2305; do not reopen it as an active task.

## BetrayFunc state and loop

At entry, the function receives the Game pointer, target state index and new team value. It saves the selected state's old `STATE_DATA +0x00` value, then loops BASE_DATA indexes 0 through 99. The loop skips rows whose BASE_DATA type word (+0x00) is -1.

The array bases visible in both slices are:

- `STATE_DATA`: Game +`0x5450`.
- `BASE_DATA`: Game +`0x5700`.
- `ARMY_DATA`: Game +`0x9D50`.

Before the BASE_DATA loop, the function resolves `BASE_DATA[0]`, rejects the Sally prelude when its owner is -1, and makes one `IsSallyBase(0)` call (ARMv7 `0x2B52C`; ARMv6 `0x2C458`). This check is not repeated for each later base row. If the predicate succeeds, the dedicated base-0 Sally merge described below runs first; only after it restores the temporary STATE_DATA team word does the independent BASE_DATA 0..99 loop begin.

## Sally-selected base side effect

When the one pre-loop `IsSallyBase(0)` check is true:

1. Temporarily write the requested new team value to `STATE_DATA[stateIndex] +0x00` (ARMv7 `0x2B54C`; ARMv6 `0x2C478`), preserving its entry value on the stack.
2. Read active state from Game +`0xA7E8` and compare the active state's team with the owner state's team for `BASE_DATA[0]` (ARMv7 `0x2B560–0x2B570`; ARMv6 `0x2C488–0x2C49C`).
3. Only when those team indexes differ, read the provisional Sally army index from Game +`0xABB8`, add its `ARMY_DATA +0x08` count to `BASE_DATA[0]`'s soldier slot for the active state, and store the sum.
4. On that differing-team path only, call `ArmyInit(Game +0xABB8)` and clear byte Game +`0xA698` (ARMv7 `0x2B5B0/0x2B5BC`; ARMv6 `0x2C4DC/0x2C4E8`).
5. Restore the original `STATE_DATA[stateIndex] +0x00` on both the equal- and differing-team outcomes (ARMv7 `0x2B5D0`; ARMv6 `0x2C4FC`).

This is a distinct provisional-army transfer. It is not the same as the garrison conversions below, and it must use the existing Sally owner rather than a second army index.

## Branch A — BASE_DATA +0x1C has an existing attacker

When BASE_DATA +`0x1C` is not -1, BetrayFunc follows the garrison-conversion path.

Before the garrison scan, the ARM code checks the army source-affiliation snapshot at ARMY_DATA +`0x04`, the current attacker marker at BASE_DATA +`0x1C`, and the involved STATE_DATA team values. When the matching cleanup predicate succeeds, it:

- writes -1 to BASE_DATA +`0x1C`;
- checks the Game-owned `AttackAnimationList` for the current base index;
- erases the matching animation-map key when present.

The exact animation-list storage/renderer adapter is a separate presentation owner; clearing the raw BASE_DATA marker alone is not equivalent to erasing that list entry.

The function then temporarily writes the requested team into the selected STATE_DATA row and scans the four BASE_DATA garrison slots in state order 0, 1, 2, 3. For each slot:

1. Require a positive soldier count.
2. Compare that state's STATE_DATA team with the BASE_DATA owner's STATE_DATA team. Equal teams are left in the garrison.
3. Call `GetFreeArmy()`. If no free ARMY_DATA row exists, this candidate is left unchanged.
4. Allocate the free row and write:
   - ARMY_DATA +`0x00` = garrison state index;
   - ARMY_DATA +`0x04` = -1;
   - ARMY_DATA +`0x08` = the garrison soldier count.
5. Set the corresponding BASE_DATA soldier slot to zero and the matching dispatch-pool word at BASE_DATA +`0x8C + 4*state` to zero. The sequence does not clear the pending-send word at +0xA0.
6. Search the current base's four neighbor links in numeric direction order. The first link whose neighbor BASE_DATA row is occupied is selected.
7. For that selected neighbor, call `GetChain(neighborBase,currentBase)`, then `SetArmyMove(freeArmyIndex,returnedDirection,false)`. This is a non-reserving route setup. The army's source (+0x0C) is therefore the neighboring base, and the route target (+0x14) is the current base.
8. After SetArmyMove has calculated route thresholds, overwrite progress +0x1C with progress limit +0x20 minus one.

Important negative branch: when no occupied neighbor is found, the army row remains allocated after the owner/source-affiliation/soldier writes and the garrison/dispatch debit; no route setup or progress rewrite occurs. Do not undo the allocation or fabricate a neighbor.

After the scan, the selected STATE_DATA +0x00 is restored to its entry value.

## Branch B — BASE_DATA +0x1C equals -1 (no current attacker)

When the current attack marker is -1, the function follows a distinct SetBattle path; it does not execute Branch A's four-slot route-conversion loop.

### Base owner equals the state being changed

The function reads Game +`0xA7EC` and considers entered states from 0 to 3, excluding the state being changed. For each candidate state:

- its entered-state bit must be set;
- its STATE_DATA team must differ from the requested new team;
- its garrison at the current base must be positive;
- a free ARMY_DATA row must be available.

For each eligible candidate, it writes ARMY_DATA +`0x00` = candidate state, +`0x08` = garrison soldiers, and +`0x14` = current base index. The function zeros that BASE_DATA soldier slot and matching +0x8C dispatch-pool word, temporarily writes the new team into the changed STATE_DATA row, calls `SetBattle(base,armyIndex)`, then restores the old team value. The observed stores in this branch do not write ARMY_DATA +0x04; preserve the free row's existing raw word rather than synthesizing -1.

### Base owner differs from the state being changed

The function checks only the changed state's own positive garrison at the base and requires a free ARMY_DATA row. It writes ARMY_DATA +`0x00` = changed state, +`0x08` = garrison soldiers, and +`0x14` = current base index; zeros the corresponding BASE_DATA soldier and +0x8C dispatch-pool words; temporarily writes the requested team to the changed STATE_DATA row; calls `SetBattle(base,armyIndex)`; and restores the old team value. This branch likewise does not explicitly write ARMY_DATA +0x04.

A missing free army row skips that candidate. The entered-state mask is a real Game input, not a default-false field: if it is unavailable in the portable Game owner, this branch must remain unavailable rather than assuming no other states are entered.

## Implementation state and remaining presentation boundary

The selector-3 data projection and command-to-GameEngine integration are now implemented on `main`.

- `MapRouteRuntime::applyExpressionSelector3` stages STATE_DATA, BASE_DATA, ARMY_DATA, dispatch and Sally changes atomically. It keeps the native split between existing-marker Branch A and no-marker Branch B; the helper restores the temporary STATE_DATA team before the outer selector performs its final team write.
- `ScriptExpressionAction3CommandHost` implements the outer selector's resolved-RHS/Script-local-RNG prelude, validates the state/team range, skips BetrayFunc when old and new teams match, and keeps the final team write on the command path.
- `EngineExpressionAction3RuntimeHost` connects the command to the existing GameEngine owners. It passes optional Game +`0xA7EC` unchanged, retains the complete result projection, commits Game +`0xA800` through `BombItemRuntimeState`, and refreshes expression inputs after successful changes.
- `GameEngineRuntime` retains **all** `BetrayFuncResult` objects from one synchronous EventCtrl pass in order. A single optional result was insufficient: a later selector-3 command overwrote earlier animation/battle requests. The vector is reserved before the noexcept command path; the latest-result accessor is a pointer view into it.

Exact-SHA CI [#2321](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48998255974) passed all jobs on `ec0e6ad81a9b5dbefe66be93103ef91d078125a5`: native progression, Python and SDL3. The native log reports 129 MapRouteRuntime, 28 expressionScript command and 79 GameEngineRuntime groups.

### Sequential-command regression observation (portable runtime)

The live GameEngine test executes two selector-3 commands in one synchronous EventCtrl pass. The first sets the existing attack marker at base 20. During the second call, Branch A processes base 20 first. With no occupied neighbor, its garrison conversion still allocates ARMY_DATA row 0 but produces no route-animation request; the later no-marker SetBattle path at base 21 then allocates row 1. The retained requests are `{army 0, base 20, state 2, soldiers 33}` followed by `{army 1, base 21, state 3, soldiers 24}`. This is confirmed behavior of the tested portable runtime fixture and protects command-order/result-retention semantics; it is not a claim that the external presentation calls have executed.

### Implemented regression coverage

- MapRoute: Branch A first occupied-neighbor selection and source-to-current-base routing; no-neighbor army allocation; Branch B with owner equal to and different from the changed state; entered-state mask dependency; Sally provisional ArmyInit; failure atomicity.
- expressionScript command/router: changed/equal team, invalid state and team bounds, expression-variable RHS, operation-3 Script-local RNG draw order, and selector routing.
- GameEngine EventCtrl: changed team with RHS/RNG; equal team; missing +0xA7EC failure atomicity; two selector-3 commands with ordered retained battle requests.

### Still open — actual presentation consumers

The current portable result is a data projection. It does **not** by itself execute every native presentation call:

- `AttackAnimationList::contain/erase_key` is distinct from BASE_DATA +`0x1C`; marker cleanup alone is not animation-list removal.
- Branch-A `SetArmyMove(...,false)` data setup is represented, but its `SetArmyAnim` presentation operation is not executed by the current GameEngine host.
- Branch-B `SetBattle` is represented by a data handoff request/projection; the real battle/presentation owner is not yet connected here.
- The returned `routeAnimationRequests`, `battleHandoffRequests`, and `attackAnimationEraseRequests` must remain explicit until a concrete host consumes them in native order.

Do not claim full animation or battle presentation parity from BASE_DATA/ARMY_DATA writes. The next bounded investigation is only the existing GameEngine/GamePlay host and platform adapter for concrete owners of those effects; do not invent callback signatures or add a second runtime store.


## Production presentation-owner boundary — confirmed Open — 2026-12-12

Current `GameEngineHost` (`core/engine/game_engine_runtime.hpp`) is an abstract dependency for EventCtrl/script services, optional initial Game snapshots and scene drawing. `GamePlayProcess9Host` is also abstract; `updateCharacter()` is a single opaque service described as including the native BattleFunc/AttackAnimation work. There is no separate API for `AttackAnimationList::contain/erase_key`, `SetArmyAnim`, or `SetBattle`.

`GameEngineScene` only forwards update/draw. `GameApplication` receives a GameEngineHost and platform services by reference. SDL3 services handle platform events, transient input cancellation and surface restoration, not native Game presentation. Concrete derived hosts currently exist only as recording fakes under `tests/cpp`; no production Game/Scene implementation or binding layer exists in the tree. Therefore the returned route/battle/erase requests cannot be executed here. BASE_DATA +0x1C marker cleanup is not an AttackAnimationList erase.

Do not add speculative callbacks. The external integration input needed is the actual Game/Scene source or a binding layer that owns the Game object and presentation lists.

### Next portable regression coverage — GetFreeArmy exhaustion

The production-independent next step is to exercise the already-implemented `GetFreeArmy() == -1` branches directly:
- Branch A `createRouteArmy`: with all 30 ARMY_DATA rows occupied, preserve the positive foreign BASE_DATA garrison and dispatch pool; return success with no allocated row or route-animation request.
- Branch B `createBattleArmy`: with all 30 rows occupied, preserve the entered foreign garrison and dispatch pool; return success with no battle handoff or ArmyInit.
- In both paths, the selector's final STATE_DATA team write remains part of the outer caller contract.

These are untested branch fallbacks in the current portable projection and do not claim anything about native presentation execution.


## GetFreeArmy exhaustion — implemented and CI verified — 2026-12-12

Two direct MapRouteRuntime::applyExpressionSelector3 regressions now cover the explicit no-free-row fallbacks in both Betray branches. Each fixture supplies a complete 30-row ARMY_DATA snapshot with all rows occupied.

- Branch A existing-marker path: a foreign positive garrison remains in BASE_DATA and its dispatch pool remains unchanged; no ARMY row is allocated and no route, battle or erase request is fabricated. The outer selector's final STATE_DATA team write still completes.
- Branch B no-marker path with owner equal to changed state: an entered foreign garrison and dispatch pool remain unchanged; no SetBattle handoff or ArmyInit is fabricated. The final selector team write still completes.
- Both tests compare the exported full ARMY_DATA and BASE_DATA raw images byte-for-byte against their input fixtures.

Exact-SHA workflow [#2325](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48999149699) passed on da2604b45d3436ee1f26afe119a99c3ceaf99364. Native logs report 131 MapRouteRuntime groups, alongside 28 expressionScript command and 79 GameEngineRuntime groups; Python and SDL3 also passed.

Next portable regression: Branch B with two entered foreign candidates on one base, verifying state-index order, two ARMY row allocations, sequential SetBattle projections and final state/team/base/dispatch values. Actual presentation remains Open because no production Game/Scene binding owner is present.


## Multiple entered Branch-B candidates — implemented and CI verified — 2026-12-12

A direct MapRoute regression sets Game +0xA7EC bits for states 2 and 3 on one base, with positive garrisons 33 and 24. The Branch-B loop visits candidates in ascending STATE_DATA index and returns two SetBattle projections in that order:
- {army row 0, base 20, state 2, 33}
- {army row 0, base 20, state 3, 24}

The same ARMY_DATA row is reused because each successful SetBattle path invokes ArmyInit before the next candidate. Both original BASE_DATA garrisons remain 33 and 24; dispatch pools become -33 and -24; final attacker marker is state 3; outer selector updates the changed state's team. The test verifies both projection vectors, ArmyInit indices and final state.

Exact-SHA workflow [#2328](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48999578970) passed on d4ca65c8fdeafda59c1e24255a9de6a8855a2fed. Native logs report 132 MapRouteRuntime groups, alongside 28 expressionScript command and 79 GameEngineRuntime groups; Python and SDL3 also passed.

Next portable regression: combine candidate filters on one Branch-B base (exclude changed state even if its mask bit is set, exclude same-team candidate, exclude zero-garrison candidate, and include only an entered hostile candidate with positive garrison). Actual presentation remains Open because no production Game/Scene binding owner is present.


## Branch-B candidate filtering — implemented and CI verified — 2026-12-12

The direct regression enables all four bits of Game +0xA7EC and verifies the loop's remaining candidate filters on one base:
- changed state 1 is skipped even when its bit is set;
- state 0 is skipped because its team already equals newTeam;
- hostile state 2 is skipped because its garrison is zero;
- only hostile state 3 with a positive garrison produces SetBattle/ArmyInit.

The resulting handoff is exactly {army row 0, base 20, state 3, 24}. Dispatch for state 3 is debited; the other candidate dispatch pools and garrisons remain unchanged. The final selector team write affects only changed state 1, and skipped STATE_DATA/unused ARMY_DATA rows are unchanged.

Exact-SHA workflow [#2331](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49000030888) passed on f0b678a164accdc90d485dd37da601a7e299b43e. Native logs report 133 MapRouteRuntime groups, alongside 28 expressionScript command and 79 GameEngineRuntime groups; Python and SDL3 also passed.

Next portable regression: a hostile positive-garrison candidate whose bit is **clear** in +0xA7EC must be skipped when another hostile positive candidate has its bit set. Actual presentation remains Open because no production Game/Scene binding owner is present.


## Branch-B candidate filters including positive-but-unentered garrison — implemented and CI verified — 2026-12-12

Exact-SHA workflow [#2333](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49000269123) passed on c24648bcf55085cae566c6b10a2b887f124b6f70. Native logs report 134 MapRouteRuntime groups, alongside 28 expressionScript command and 79 GameEngineRuntime groups; Python and SDL3 also passed.

Coverage:
- Changed state is skipped even when its bit is set.
- A candidate already on newTeam is skipped.
- A hostile candidate with zero soldiers is skipped.
- A hostile positive-garrison candidate with its +0xA7EC bit clear is skipped while another entered positive candidate is selected.
- The selected positive entered candidate alone creates SetBattle/ArmyInit; the unentered positive garrison/dispatch remain unchanged.

The actual presentation owner is still external to this repository. No production Scene::Game/AttackAnimationList/SetArmyAnim/SetBattle implementation or binding layer is present, so returned requests remain explicit outputs rather than executed presentation effects.


### Sally offset xref addendum — paired exact locations

The single pre-loop `IsSallyBase(0)` is called at ARMv7 `0x2B52C` / ARMv6 `0x2C458`. `BetrayFunc` then temporarily stores the requested team into `STATE_DATA[stateIndex] +0x00` and restores the original value at ARMv7 `0x2B54C` / `0x2B5D0`, ARMv6 `0x2C478` / `0x2C4FC`.

The provisional row is read from `Game +0xABB8` at ARMv7 `0x2B590` and reloaded for `ArmyInit` at `0x2B5AC`; the `ARMY_DATA +0x08` count is read at `0x2B59C`. ARMv6 uses literal-pool word `0x2C9F4 = 0x0000ABB8`, with index loads at `0x2C4C0` and `0x2C4D8`, and count read at `0x2C4C8`. The active state's BASE_DATA soldier slot is updated at ARMv7 `0x2B594/0x2B5A8` and ARMv6 `0x2C4BC/0x2C4D4`.

`ArmyInit` is called at ARMv7 `0x2B5B0` / ARMv6 `0x2C4DC`; the subsequent direct A698 zero stores are ARMv7 `0x2B5BC` and ARMv6 `0x2C4E8` (pool word `0x2C9F8 = 0x0000A698`). There is no direct A698 read and no ABB8 scalar write in BetrayFunc. Outer selector-3's persistent STATE_DATA write remains at ARMv7 `0x707EC` / ARMv6 `0x71FDC`, outside the function.

### Function-end address correction

The earlier evidence table labelled ARMv6 `0x2C9BC` as the function end/return. That address is the common BASE_DATA loop-tail (increment/compare/back-edge), not the epilogue. The ARMv6 epilogue begins at `0x2C9E4`, restores the stack/registers, and returns at `0x2C9EC`; the function range recorded in the Sally lifecycle audit is therefore `0x2C3F4–0x2C9EC`. ARMv7 returns at `0x2BAC0`.
