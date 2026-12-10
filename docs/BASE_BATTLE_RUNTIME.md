# BASE_DATA battle handoff projection

Last updated: 2026-12-10

## Implemented SetBattle writes

`MapRouteRuntime::handoffArmyToBattle(slot)` is a caller-selected data handoff, not a battle simulator. The caller first releases the incoming route with `completeRouteSegment(slot)`, then selects the battle branch rather than merge/relay.

For a valid target (+0x14) and faction owner (+0x00):
1. If target owner (+0x04) equals army owner, return `same_owner_no_battle` without writes.
2. Store the army owner in the target battle-attacker marker at BASE_DATA +0x1C.
3. Replace target soldier slot +0x08+4*owner with ARMY_DATA +0x08.
4. Clear target BASE_DATA +0x20 to zero. This word remains semantically unidentified.
5. Subtract ARMY_DATA +0x08 from target dispatch pool +0x8C+4*owner.

The subtraction is explicit 32-bit word arithmetic. Pending-send +0xA0 is untouched.

## Deliberate limits

- The operation does not choose battle versus merge/relay. The caller selects the branch after the surrounding ArmyArrival conditions.
- It does not release the source reservation; call `completeRouteSegment` separately first.
- It does not create/start AttackAnimation, execute DamageCalculate, or invoke ArmyInit. Those remain separate post-handoff lifecycle steps.
- It does not evaluate alliance/union or hostile predicates. The caller owns that branch decision; the only additional native guard represented here is the direct SetBattle same-owner comparison.


## Separate ArmyInit step

The battle handoff does not reset or free the army record. After the native caller has completed the required animation-start step, it can call `MapRouteRuntime::applyArmyInitPartialReset(slot)` to apply only the proven +0x00/+0x04/+0x08 writes. The remaining ARMY_DATA words are preserved. Game +0xA800 match-clear remains outside this runtime projection.


## Sally-specific SetBaseUser handoff

The separate `MapRouteRuntime::handoffSallySelectedBaseToBattle` entry models the Sally branch that native `SetBaseUser` invokes after writing the new base owner. It runs only when the pre-transition owner is not -1 and the selected-base `IsSallyBase` predicate passes using the post-write base owner's teamIndex and active state's teamIndex.

The wrapper takes the provisional army slot from Game `+0xABB8`, writes the changed base index to ARMY_DATA `+0x14`, and reuses the SetBattle data projection above. It clears Game `+0xA698` after both a successful battle handoff and SetBattle's same-owner/no-battle return; it does not clear the stale `+0xABB8` scalar. Failed guard/validation paths leave the mode active.

This SetBaseUser branch is distinct from ArmyArrival: it does not release a directional route reservation before SetBattle. It does not implement the common SetBaseUser owner/count/side-effect path, and it does not alter ordinary non-Sally SetBattle callers.


## SetBaseUser ordering relative to owner counters

For a complete transition, call `MapRouteRuntime::setBaseUserOwnerTransitionWithSally`. It places the Sally-specific ARMY_DATA +0x14 / SetBattle / Game +0xA698 sequence after the BASE_DATA owner write and before the previous owner's STATE_DATA type counter decrement. The earlier helper `setBaseUserOwnerTransition` remains the no-Sally form; do not call it and then invoke the Sally handoff if native operation ordering is required.


## Previous owner's Field HQ cleanup

After the ownership/SetBattle path, the caller can apply `clearPreviousOwnerFieldHqIfTargeted` with the previous owner's STATE_DATA +0x10 and +0x3C[8] fields. It clears the target to -1 and duration to 0 only when +0x10 equals the changed base. The helper accepts explicit references and does not access other STATE_DATA slots.
