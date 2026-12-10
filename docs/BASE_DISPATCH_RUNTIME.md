# BASE_DATA dispatch pool and pending-send runtime

Last updated: 2026-12-10

## Native record fields

The BASE_DATA record has two five-element signed 32-bit arrays:

| Word range | Runtime field | Native role |
|---|---|---|
| +0x8C..+0x9C | `dispatchPool[5]` | Per-state amount available to the troop-send flow |
| +0xA0..+0xB0 | `pendingSendAmount[5]` | Per-state amount selected for the pending army send/gauge |

The BASE_DATA constructor zeroes both complete arrays. The 14-byte map input record does not populate them. The normal send/army path uses faction/state indices 0..3. The fifth word exists and is retained, but this implementation does not invent a neutral send UI or commit behavior for it.

## Implemented value projection

`BaseDispatchRuntime` owns one `BaseDispatchAmounts` record for each of the 100 base indices. Each record retains all five values in each array. Values can be read and updated by checked base/state index; a newly constructed runtime starts all ten words at zero.

`commitArmyDispatchAccounting(dispatch, army)` implements the documented post-branch writes for `SetArmyMove(..., reserve=true)`:
1. Read source base +0x0C and army owner +0x00.
2. Subtract army soldier amount +0x08 from dispatch pool +0x8C+4*owner using 32-bit word subtraction.
3. Set pending-send word +0xA0+4*owner to zero.

Only source indices 0..99 and faction owners 0..3 are accepted. Soldier count and pool values are used as supplied; there is no invented lower-bound clamp or availability check. The word subtraction is explicitly performed with 32-bit unsigned arithmetic and bit-preserving copy so C++ signed overflow is not invoked.

`MapRouteRuntime` owns this projection and exposes checked pool/pending read-write methods plus the explicit `commitArmyDispatch(slot)` operation. It is not automatically executed by `issueRouteSegment` or `startUnreservedRouteSegment`; the caller selects the reserve=true commit path.

## Boundaries

This projection does not own the ordinary BASE_DATA soldier/garrison words +0x08..+0x18. It does not implement `touchGauge`, `longTapGauge`, `cancelArmy`, `AddSoldier`, ArmyArrival merge, SetBattle, or battle-loss pool updates. Those methods have distinct lifecycle effects and must be integrated separately rather than folded into route setup.


## Garrison slot synchronization

`BaseRuntimeState` separately owns the five ordinary soldier slots at BASE_DATA +0x08..+0x18. Map load initializes slots 0..3 to zero and seeds slot 4 from input byte 2. `MapRouteRuntime::applyAddSoldierFinalCount(base,state,final)` is a post-cap projection: for state 0..3 it writes the supplied final garrison count and changes the matching dispatch pool by the same `final - previous` delta. It does not modify the pending-send array.

State -1 is the native AddSoldier no-op and does not change neutral slot 4. The method intentionally accepts the already-computed final count; it does not implement AddSoldier's 999 cap or Sally Base adjustment.


## ArmyArrival merge accounting

The explicit `mergeArmyIntoTargetBase(slot)` operation adds the arriving army's +0x08 amount to the specified target base's matching owner soldier slot and +0x8C dispatch-pool word. It does not alter pending-send +0xA0, and it does not select merge versus battle/relay automatically. The caller performs the preceding release-only `completeRouteSegment(slot)` and chooses this merge path only when the native ArmyArrival branch calls for it.


## SetBattle dispatch handoff

The battle handoff debits the destination base's +0x8C dispatch-pool word for the attacking state by the committed army amount. This differs from merge/stop, where the destination pool increases by the arriving force. Pending-send +0xA0 is not changed by the SetBattle projection.


## cancelArmy rollback

The explicit `cancelPendingArmySend` operation restores the selected base's active faction soldier slot from its +0x8C dispatch pool, sets the matching +0xA0 pending selection to zero, then applies partial ArmyInit to the supplied provisional army row. The dispatch pool is not changed. Other owner slots remain untouched.


## touchGauge pending selection

The core selection partition is explicit in `applyTouchGaugeSelection`: selection is clamped into [0,pool], or [0,pool-1] when the base belongs to the active state and pool is nonzero. The pending amount at +0xA0 receives the selected count; +0x8C is left unchanged during selection. Invalid negative pool values are rejected rather than being treated as an available amount.


## Manual troop send commit composition

`commitSelectedArmySend` requires caller authorization and a positive pending +0xA0 amount. After a successful reserve=true route setup, it subtracts army +0x08 from the source +0x8C pool and clears +0xA0. Route failure does not debit the pool. This composition does not execute EventCheck and does not clear Game +0xA698; the Sally-mode Game state remains external.
