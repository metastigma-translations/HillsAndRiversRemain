# Manual troop(direction) send commit projection

Last updated: 2026-12-10

## Implemented commit sequence

`MapRouteRuntime::commitSelectedArmySend(armySlot,direction,routeAuthorization)` composes already-modeled send operations:

1. Require caller authorization. The runtime does not compute `IsTroops`, alliance/union or full route passability; the caller supplies accepted/rejected.
2. Require a strictly positive BASE_DATA +0xA0 pending amount for the army's explicit source base and owner.
3. Issue the reserve=true route segment. This reserves the source/direction owner bit and applies the known common ARMY_DATA route-start writes.
4. Only after route setup succeeds, debit source BASE_DATA +0x8C+4*owner by ARMY_DATA +0x08 and clear matching BASE_DATA +0xA0+4*owner.

The result includes route setup status when that phase is attempted. Rejected authorization, no positive pending amount, or failed route setup leaves dispatch pool and pending amount unchanged. An unexpected accounting failure releases the newly reserved owner bit.

## Boundaries

- The caller's authorization is a supplied result; no IsTroops/union/route passability calculation is performed here.
- Native EventCheck callback behavior is not executed by this projection.
- Game +0xA698 Sally-mode clear is not owned by MapRouteRuntime and is not changed here.
- Game +0xABB8 can remain stale after a successful send; it is not cleared by this route/dispatch operation.
- The method uses ARMY_DATA +0x08 for the dispatch debit, matching SetArmyMove's committed army amount. It does not invent an equality guard against the pending amount; valid touchGauge flow writes the same amount to both.


## Explicit Sally-mode wrapper

`commitSelectedSallyArmySend(slot,direction,authorization,sallyMode)` composes the existing manual send commit with the owning Game Sally scalar. It requires a known nonzero +0xA698 flag, invokes the existing route/pool/pending commit, then clears +0xA698 only on success. A rejected authorization, absent pending amount or failed route leaves the Game flag set. The provisional +0xABB8 row index remains untouched and may be stale.

The original `commitSelectedArmySend` remains available for non-Sally/manual contexts that do not own this Game scalar.
