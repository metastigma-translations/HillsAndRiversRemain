# Item timer classes and native effect dispatch

This note consolidates the item categories, their native duration fields, affected side/target, expiry behavior and clock domains. It compares ARMv7 and ARMv6; the branch layout and integer operations agree.

## 1. Two different clocks

The game uses two distinct item-duration clocks:

1. **Eligible `TurnEndFunc()` invocations.** `TurnEndFunc()` decrements positive temporary-effect counters when reached from an admitted `updateGamePlay()` route. The ordinary route is process 9; in selector 5, item-screen processes 12–16 can also reach GamePlay (see `GAME_UPDATE_DISPATCH_NOTES.md`, section 12). Network clients return before the decrement, so this clock advances only on eligible TurnEndFunc calls. These values are not seconds and are not logical turns.
2. **Logical turn ends.** Bomb and Field HQ counters are deliberately skipped by the generic `TurnEndFunc()` per-pass loop. They are advanced by `turnEnd()`, i.e. at the logical turn boundary described in `GAME_TURN_STATE_NOTES.md` and `GAME_TURN_END_ACTIONS_NOTES.md`.

The generic `STATE_DATA +0x3C[0..9]` array therefore does not have one universal unit.

## 2. Category table

For item IDs, the category is `itemId % 10`; tier is `floor(itemId / 10)` (base, A, S variants are tiers 0, 1, 2).

| Category / item | Application target | Duration / amount | Clock and storage |
|---:|---|---|---|
| 0 Speed-up | The faction using the item | Adds `600 + 300*tier`, capped at 1800 | Eligible TurnEndFunc invocations; `STATE_DATA +0x3C[0]` |
| 1 Battle | The faction using the item | Adds `600 + 300*tier`, capped at 1800 | Eligible TurnEndFunc invocations; `STATE_DATA +0x3C[1]` |
| 2 Offense | The faction using the item | Adds `600 + 300*tier`, capped at 1800 | Eligible TurnEndFunc invocations; `STATE_DATA +0x3C[2]` |
| 3 Defense | The faction using the item | Adds `600 + 300*tier`, capped at 1800 | Eligible TurnEndFunc invocations; `STATE_DATA +0x3C[3]` |
| 4 Hold | Every faction other than the selected faction and its union allies | Adds `450 + 150*tier`, capped at 900 per affected faction | Eligible TurnEndFunc invocations; `STATE_DATA +0x3C[4]` |
| 5 Shield | The selected base (`Game +0xA888`) | Adds `900 + 300*tier`, capped at 1800 | Eligible TurnEndFunc invocations; `BASE_DATA +0x30` |
| 6 Teleporter | Selected faction/source/destination flow | Immediate army relocation; no persistent timer | Temporary `ARMY_DATA` context and arrival resolution |
| 7 Bomb | Selected target base | Three logical turns; variant is stored separately | Logical turns; target `STATE_DATA +0x08`, variant `+0x0C`, timer `+0x3C[7]` |
| 8 Field HQ | Selected secondary HQ base | 3/4/5 logical turns for tiers 0/1/2 | Logical turns; target `STATE_DATA +0x10`, timer `+0x3C[8]` |
| 9 Draft | Selected base of the item-using faction | Immediately adds 10/15/20 soldiers for tiers 0/1/2 | Immediate `AddSoldier()`; no persistent timer |

Every accepted item use increments the per-faction use counter at `STATE_DATA +0x84 + 4*(itemId % 10)`. These usage counters are separate from active-effect durations.

The slots `STATE_DATA +0x3C[5]`, `[6]` and `[9]` are not used as active duration fields by the current native item-application paths: Shield stores its duration in BASE_DATA, Teleporter is immediate, and Draft immediately adds soldiers. Do not invent timer semantics for those three state-array positions.

## 3. Speed-up: movement recalculation, not direct progress injection

When category 0 is applied, `UseItem()` extends the using faction's Speed-up counter and scans the 30 `ARMY_DATA` records. It calls `SetArmySpeed(index,false)` for records whose owner is that faction and whose progress at `+0x1C` is nonnegative.

`SetArmySpeed(index,false)`:
- obtains the ordinary movement parameter through `GetUpParam(owner,2)`;
- if the owner's `STATE_DATA +0x3C[0]` is positive, adds exactly 200 to that parameter;
- recalculates the route timing thresholds `ARMY_DATA +0x20` and `+0x24`;
- scales the current progress `+0x1C` to preserve proportional progress under the new threshold, instead of restarting the army from its source.

When the Speed-up counter reaches zero, `TurnEndFunc()` performs another pass over moving army records for that faction and calls `SetArmySpeed(index,false)` again. This removes the +200 contribution and recalculates the thresholds without resetting the route. The +200 is an additive movement-parameter adjustment, not a proven percentage.

`SetArmySpeed(index,true)` is a distinct route-start path: it resets progress to zero and computes route thresholds. Do not use the `true` behavior to model applying or expiring Speed-up to an army already en route.

## 4. Battle, Offense and Defense

`DamageCalculate()` reads the three active counters from each side's own `STATE_DATA +0x3C`:
- Battle [1] adds 100 to both offense and defense ratings.
- Offense [2] multiplies the offense rating by 3.
- Defense [3] multiplies the defense rating by 3.

The attacking side is selected from the attacker state at `BASE_DATA +0x1C`; the defending side uses the current base owner at `BASE_DATA +0x04`. A neutral defender (-1) has no state modifier lookup. The order and exact integer arithmetic are documented in section 4 of `BATTLE_RESOLUTION_NOTES.md`.

## 5. Shield, Bomb and Field HQ

Shield's native timer is stored per base at `BASE_DATA +0x30`, not in `STATE_DATA +0x3C[5]`. The per-pass updater decrements it across the 100 base records. `SetBaseUser()` clears it on ownership change. `BattleFunc()` uses a positive timer as an entry barrier: a hostile non-union army still before `progressLimit - segmentSpan` is capped at `progressLimit - segmentSpan - 1`, just before the protected base's final entry segment. Same-owner/union armies pass; an army already at/beyond that boundary is not rewound. See `GAME_SHIELD_ENTRY_BARRIER_NOTES.md`.

Bomb and Field HQ deliberately skip the process-pass decrement. Their logical-turn behavior is documented in `GAME_TURN_END_ACTIONS_NOTES.md`: Bomb's three-turn counter triggers the later bomb-resolution sequence; Field HQ reinforces both its target base and the faction's main HQ at logical turn boundaries, with item tier determining 3/4/5 turns.

Teleporter and Draft are immediate effects, not active clocks. Their application/arrival and soldier-addition paths are documented in `ITEM_APPLICATION_NOTES.md`.

## 6. Binary anchors

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::UseItem(int,int)` | `0x21BBC` | `0x229B0` |
| shared category 0–3 timer branch | `0x21CD4` | `0x22AC8` |
| Hold branch | `0x21EA4` | `0x22C98` |
| Shield branch | `0x2221C` | `0x23010` |
| Teleporter branch | `0x22340` | `0x23134` |
| Bomb branch | `0x223E0` | `0x231D4` |
| Field HQ branch | `0x22454` | `0x23248` |
| Draft branch | `0x22500` | `0x232F4` |
| `Game::SetArmySpeed(int,bool)` | `0x21964` | `0x2275C` |
| `Game::TurnEndFunc()` | `0x25658` | `0x264AC` |
| `Game::DamageCalculate(int)` | `0x2DEFC` | `0x2EEA8` |

## 7. Displayed seconds and nominal update conversion

The macro trace is now complete; see `docs/ITEM_MACRO_EXPANSION_NOTES.md`. `Object::Item::getMacro()` selects `[sec]`, `[rate]` or `[num]`; `getAfter()` supplies static values by itemID; `replaceMacro()` performs the NSString replacement. The durations displayed by the English help are:

- Speed-up / Battle / Offense / Defense: 20/30/40 seconds for base/A/S.
- Hold: 15/20/25 seconds.
- Shield: 30/40/50 seconds.

These values match the native per-pass counter additions and the UI conversion of 30 counter units per displayed second. The multiple-use text also inserts 30 seconds as the Hold maximum and 60 seconds for the other categories handled by the helper, matching the native caps of 900 and 1800 updates. The counted unit is an eligible TurnEndFunc invocation, not a process-9 frame.

This resolves the nominal UI conversion: `displayedSeconds = effectCounter / 30`. It does **not** prove that the original device always delivers exactly 30 eligible TurnEndFunc invocations per wall-clock second. The normal GamePlay route is process 9, but selector 5 adds item-screen callers in processes 12–16; an active Script can block both routes, and Network clients return from TurnEndFunc before mutating these counters. Runtime frame pacing and mode gates therefore affect wall-clock duration. Do not describe the nominal help value as a guaranteed real-time duration.


## EAGLView configured timer rate

`docs/EAGLVIEW_UPDATE_CADENCE_NOTES.md` now proves the app-level source of the nominal 30-update/second scale in both slices: `shogunAppDelegate::startGame()` passes the exact IEEE-754 double `1/30` (`0x3FA1111111111111`) to `EAGLView::setAnimationInterval()`, then calls `startAnimation()`. The latter creates a repeating NSTimer whose callback is `updateView`; `updateView` calls `drawView` when the timer exists; `drawView` calls `Manager::update()` once. Actual callback delivery can still be delayed by run-loop stalls and game process/script gates. The remaining open point is live timing under the original runtime, not the configured interval.


## 8. Portable generic process-pass timer transition

The new core helper in core/game/game_turn_effect_timers.hpp operates on an explicit caller-owned snapshot of all four STATE_DATA +0x3C[0..9] arrays and all 100 BASE_DATA +0x30 Shield words. It decrements only positive state counters in slots 0..4, leaves Bomb [7] and Field HQ [8] untouched because they use logical turns, and leaves unused slots [5], [6] and [9] unchanged. It decrements each positive Shield word across the full 100-row BASE_DATA table.

The result returns a per-state Speed-up-expired flag only for a [0] transition from 1 to 0; the caller must perform the native SetArmySpeed(army,false) recalculation for moving armies. Shield rows that transition to zero are listed by base index. The helper is an atomic value projection: it never mutates the input snapshot and does not invent unknown timer values.

The caller must skip this kernel when TurnEndFunc took the network-client early return. The helper does not read or update GameTurnCountdownRuntime, StateDataRuntime, BaseRuntimeState or ARMY_DATA itself, and does not execute SetArmySpeed. Those ownership/dispatch operations remain explicit integration work. Six native test groups cover positive decrement, logical/unused slot preservation, Speed-up expiry signalling, all 100 Shield rows, nonpositive raw values and input immutability.


## 9. Generic timer and Script timer portable implementation verification

`GameTurnEffectTimerPass` was CI-verified in #1514 (305 native C++ groups, 52 Python tests, SDL3 CTest 3/3). `GameScriptTimerPass` was CI-verified in #1515 on code/test SHA `033d8a11ded6f737b54deb851e4937d2b71f6e26` (311 native C++ groups, 52 Python tests, SDL3 CTest 3/3). The Speed-up expiry callback and native EventCheck dispatch remain returned caller requests, not executed host operations.


## 10. Speed-up expiry army refresh

The pure `GameTurnEffectTimerPass` returns `speedUpExpired[state]` when a positive STATE_DATA +0x3C[0] value reaches zero. The separate `MapRouteRuntime::refreshArmiesAfterSpeedUpExpires(state)` method performs the native follow-up scan: ARMY_DATA rows 0..29, same owner state, progress +0x1C >=0, then `SetArmySpeed(row,false)` in native row order with timer value zero. That reuses the already implemented GetUpParam/route geometry/proportional-progress code.

The caller still owns the composition point between the timer pass and this refresh. The two helpers do not silently read/commit raw timer snapshots or update each other. Four new tests cover the scan and application path; CI #1520 passed on SHA `f21708400bd0c27c4c62b5e2d227fa469f2ba3d4` with 315 native groups, 52 Python tests and SDL3 CTest 3/3.


## BASE_DATA constructor seeds for timed fields

Both universal-binary constructors seed the two per-base timed fields to zero: ARMv7 `BASE_DATA::BASE_DATA()` stores zero to `+0x24` at `0x6B6C4` and Shield `+0x30` at `0x6B6D0`; ARMv6 stores zero to `+0x24` at `0x6CE78` and Shield `+0x30` at `0x6CE84`. `BaseRuntimeState` therefore models both constructor values as known zero. Suspend/raw restoration may overwrite them later.

The shared +0x24 word is type-specific: Fort uses it as its five-logical-turn counter, Gold Mine as its three-logical-turn counter, and other callsites may use it for separate base-type effects. Do not mix it with `Game +0xA744` process-pass countdown or STATE_DATA item timers.