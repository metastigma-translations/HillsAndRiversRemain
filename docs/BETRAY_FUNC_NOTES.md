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
| Function end / return sequence | `0x2C9BC` | `0x2BAC0` |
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

For each occupied BASE_DATA row, the function first evaluates `IsSallyBase(baseIndex)`. It does not permanently change the selected team's STATE_DATA word during this work: temporary writes are restored before the base-loop proceeds.

## Sally-selected base side effect

When `IsSallyBase(baseIndex)` is true:

1. Temporarily write the requested new team value to the selected `STATE_DATA +0x00`.
2. Read active state from Game +`0xA7E8`, compare that state's team with the selected base owner's team, and continue only when they differ.
3. Read the provisional Sally army index from Game +`0xABB8`; add its `ARMY_DATA +0x08` soldier count to the selected base's soldier slot for the active state.
4. Call `ArmyInit(Game +0xABB8)` and clear byte Game +`0xA698`.
5. Restore the selected STATE_DATA +0x00 to its entry value.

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

## Implementation boundary and tests still required

The existing portable owners provide the right storage locations: `StateDataRuntime`, `BaseRuntimeState`, `BaseDispatchRuntime`, `MapRouteRuntime` and `ArmyRouteState`. Do not introduce a second snapshot or write STATE_DATA +0x00 permanently inside the BetrayFunc helper.

The current data-only runtime does not by itself own every Game-side presentation service used by the native function. In particular:

- `AttackAnimationList::contain/erase_key` is distinct from BASE_DATA +0x1C;
- `SetArmyMove(...,false)` includes an army-animation setup call after its data setup;
- `SetBattle` is a native call boundary; the existing generic `handoffArmyToBattle` helper must be checked against this temporary-team caller before reuse.

These must be explicit host effects or verified data-only projections. Do not claim full animation/battle parity from the army/base raw-record writes alone.

Regression coverage required before selector 3 can be called integrated:

- selector RHS values 0, 3 and unsigned out-of-range values; state-index bounds;
- equal old/new team (BetrayFunc not called, final identical store);
- changed team (one BetrayFunc call followed by one final team write);
- Branch A with each neighbor direction, multiple garrison slots, no occupied neighbor and no free ARMY_DATA row;
- Branch B with base owner equal/different to changed state, each entered-state bit and mask unavailable;
- Sally provisional merge/ArmyInit/Game +0xA698 clear and no-match path;
- marker cleanup with/without an AttackAnimationList entry;
- raw word preservation, dispatch-pool changes and failure atomicity;
- expression RHS and operation-3 RNG ordering through live GameEngine EventCtrl.

Research facts in this note are based on the paired executable slices and the original source archive identity above. Any not-yet-owned Game presentation behavior remains explicitly Open.
