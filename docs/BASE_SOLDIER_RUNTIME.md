# BASE_DATA soldier-slot runtime projection

Last updated: 2026-12-11

## Five native slots

The contiguous five-int range at BASE_DATA +0x08..+0x18 is retained as five signed 32-bit values:

| Offset | Slot | Initialization |
|---:|---:|---|
| +0x08 | 0 | constructor zero |
| +0x0C | 1 | constructor zero |
| +0x10 | 2 | constructor zero |
| +0x14 | 3 | constructor zero |
| +0x18 | 4 | input record byte 2 (unsigned neutral soldier seed) |

`BaseRuntimeState` owns this runtime array. Its constructor initializes slots 0..3 to zero and copies `BaseDataSeed::neutralSoldierCount` into slot 4. All five slots remain readable/writable independently; slot 4 is not discarded when the base owner is -1.

## AddSoldier post-cap state update

The documented AddSoldier writer computes the slot at +0x08+4*state and updates the faction count, while the dispatch pool changes by the same soldier-count delta:

`newDispatchPool = oldDispatchPool + finalSoldierCount - oldSoldierCount`.

`MapRouteRuntime::applyAddSoldierFinalCount(base,state,final)` models exactly that post-cap state transition for faction indices 0..3. It reads the previous soldier slot and +0x8C pool value, stores the caller-supplied final soldier count, and applies the delta to the pool using explicit 32-bit word arithmetic. The pending-send +0xA0 value is unchanged.

An owner/state index of -1 returns `ignored_neutral_slot` without modifying slot 4 or the dispatch pool. Slot 4 remains available through the raw soldier-slot getter/setter for the other native paths that write neutral counts directly.

## Full native AddSoldier algorithm — implemented

`core/game/add_soldier_runtime.hpp` now implements the cap and mode-specific calculation in `calculateNativeAddSoldier(...)`; `MapRouteRuntime::applyNativeAddSoldier(...)` connects it to the owned BASE_DATA soldier slots and dispatch pools. The earlier `applyAddSoldierFinalCount(base,state,final)` remains the lower-level post-cap writer and is still useful when another caller already supplies the native final count.

Native order:
1. A state index of -1 returns without changing neutral slot 4 or the dispatch pool.
2. Add the amount to the requested faction slot. If the base owner equals that state, enforce a minimum of 1; otherwise enforce a minimum of 0. Then cap this base's slot at 999.
3. Evaluate `GetSoldier(state)` after the initial write. It sums the requested faction soldier slot from every occupied BASE_DATA row, irrespective of base owner, and adds +0x08 from every ARMY_DATA row whose +0x00 owner matches the state. If the result is greater than 999, subtract the excess from the current base slot.
4. If Game +0xA7E4 equals 2, read Game +0xA698. When nonzero, include the provisional army's +0x08 count selected by Game +0xABB8; otherwise its contribution is zero. If current base soldiers plus this army count exceeds 100, replace the current base slot with `100 - armySoldiers`. This 100 cap is after the faction-wide 999 cap and is applied in selector-2 mode even when the Sally flag is zero.
5. Update the dispatch pool by the same delta applied to the soldier slot. Do not modify pending-send +0xA0.

The portable calculator requires a complete 30-row ARMY_DATA snapshot and explicit Sally inputs; unknown army rows are rejected rather than treated as empty. `MapRouteRuntime::applyNativeAddSoldier` commits only after calculation succeeds. Nine strict native test groups passed CI #1527 on code/test SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`: 334 native groups, 52 Python tests and SDL3 CTest 3/3. Run: https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48682145591.

Still separate: cancel/gauge selection, ArmyArrival merge, SetBattle and battle casualty updates keep their own native call paths and are not folded into AddSoldier.


## ArmyArrival merge/stop data write

`MapRouteRuntime::mergeArmyIntoTargetBase(slot)` represents only the caller-selected ArmyArrival merge outcome. The caller first invokes the release-only `completeRouteSegment(slot)`; after selecting merge rather than relay or battle, it invokes this operation. The method adds ARMY_DATA +0x08 to the target (+0x14) soldier slot selected by army owner (+0x00) and adds the same amount to that target/owner's +0x8C dispatch pool.

The pending-send +0xA0 value is unchanged. The method does not choose the ArmyArrival branch, alter the source/direction/target fields, release reservations, or run the partial ArmyInit reset. Those are separate lifecycle decisions. Invalid target or faction owner rejects the merge without modifying counts.


## SetBattle attacker-state write

`MapRouteRuntime::handoffArmyToBattle(slot)` is an explicit caller-selected battle handoff. After the caller separately releases the incoming route, it validates the target and army owner. If the destination owner equals the army owner, it returns `same_owner_no_battle` without writes. Otherwise it writes the army owner into the target's battle-attacker marker (+0x1C), writes the army's +0x08 quantity into that owner's soldier slot (replacement, not addition), and subtracts the same quantity from the target's +0x8C dispatch pool.

The handoff clears target +0x20 to zero. That word's broader meaning remains unresolved. It leaves pending-send +0xA0 and the ARMY_DATA record untouched. The animation setup and subsequent ArmyInit call remain separate.


## cancelArmy pending-send rollback

`MapRouteRuntime::cancelPendingArmySend(selectedBase,state,armySlot)` is an explicit rollback projection for native `cancelArmy()`. It restores the selected faction soldier slot (+0x08+4*state) from the matching dispatch pool (+0x8C+4*state), clears the matching pending-send word (+0xA0+4*state), then applies partial ArmyInit to the caller-supplied provisional army row.

The selected base/state and army slot are explicit parameters because the original path obtains them from Game/UI globals not owned by MapRouteRuntime. The function does not infer a base from a possibly stale ARMY_DATA +0x0C value. Invalid inputs are rejected before writes.


## touchGauge partition

`MapRouteRuntime::applyTouchGaugeSelection(base,activeState,armySlot,requested)` models the integer partition after the UI has selected a quantity. It clamps the request to zero or above and to the dispatch pool. When the selected base owner equals the active state, the maximum is pool minus one (except an empty pool, which selects zero); otherwise the full pool is selectable.

The resulting selected amount is written to ARMY_DATA +0x08 and the matching BASE_DATA +0xA0 pending amount. The soldier slot receives pool minus selection. The +0x8C dispatch pool itself is unchanged. CGPoint hit testing, slider geometry and display rendering remain outside this method.


## AddSoldier disassembly checkpoint — ARMv6/ARMv7 parity

| Routine | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::Game::AddSoldier(int,int,int)` | `0x13E9C–0x14080` | `0x13454–0x13638` |
| `Scene::Game::GetSoldier(int) const` | `0x13B24–0x13E98` | `0x130DC–0x13450` |

Both universal-binary slices agree on the operation order described above. `GetSoldier` scans 100 BASE_DATA rows and skips only +0x00 == -1; for each remaining row it reads the requested state's slot even when the base belongs to a different owner. It then scans all 30 ARMY_DATA rows and adds +0x08 whenever +0x00 matches the requested state. It does not filter army rows by movement progress. The selector-2 branch uses Game +0xA7E4, Sally flag +0xA698 and provisional army index +0xABB8; this is not the separate `IsSallyBase` team/selected-base predicate.

The complete portable transition is tested by `tests/cpp/test_add_soldier_runtime.cpp`; CI #1527 passed with nine new test groups on exact SHA `77ea73b3abcba6736cdcfe925a117b0c1783210f`.
