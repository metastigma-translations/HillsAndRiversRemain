# BASE_DATA soldier-slot runtime projection

Last updated: 2026-12-10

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

## Deliberate limits

This is not the complete native AddSoldier algorithm. The native 999 cap and Sally Base adjustment path determine the final count and are not implemented here; callers supply the already-computed final value. This projection does not add ownership checks or an availability clamp. It also does not model cancellation, gauge selection, ArmyArrival merge, SetBattle, or battle casualty updates.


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
