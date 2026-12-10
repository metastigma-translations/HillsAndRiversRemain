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
