# Game Sally Mode scalar runtime projection

Last updated: 2026-12-10

## Modeled scalars

| Game offset | Field | Runtime representation |
|---:|---|---|
| +0xA620 | selected base index | optional signed 32-bit value |
| +0xA698 | Sally mode flag | optional unsigned byte |
| +0xA7E8 | active state index | optional signed 32-bit value |
| +0xABB8 | provisional army index | optional signed 32-bit value |
| +0xABBC | Teleporter temporary army index | optional signed 32-bit value |

These values live in a separate `SallyModeRuntimeState`, not MapRouteRuntime. Empty optionals mean the Game owner has not supplied a value; native constructor defaults are not inferred.

## Confirmed transitions

- Successful manual troop send clears only +0xA698. +0xABB8 may remain stale.
- `cancelArmy` clears +0xA698 after its garrison/pending rollback and ArmyInit; +0xABB8 may remain stale.
- Teleporter handoff copies +0xABB8 into +0xABBC, sets +0xABB8=-1, and clears +0xA698.
- Teleporter arrival clears +0xABBC to -1.

Unknown raw values remain unknown. Failed operations leave all optional fields unchanged.

## Boundaries

The component does not perform UI hit testing, selected-base lookup, active-state inference, free-army allocation, route checks, or Teleporter scene movement. Callers update these raw Game values as explicit inputs and invoke transitions only after the owning gameplay operation succeeds.


## Sally wrapper integration

MapRouteRuntime's explicit `commitSelectedSallyArmySend` and `cancelPendingSallyArmySend` wrappers accept a `SallyModeRuntimeState&`. Both require a known nonzero +0xA698 byte and clear it only after the underlying send/rollback succeeds. Failure preserves the flag. Neither wrapper resets +0xABB8; it remains a separate scalar that may be stale after manual send or cancel.

Teleporter transfer/arrival methods remain independent on `SallyModeRuntimeState`; they are not called by either manual wrapper.


## IsSallyBase predicate

`SallyModeRuntimeState::isSallyBase(candidateBase,baseOwnerState,baseOwnerTeam,activeStateTeam)` models the confirmed four-condition predicate:
1. Game +0xA698 is known and nonzero;
2. candidate BASE_DATA +0x04 owner is not -1;
3. the supplied base-owner teamIndex equals the supplied active-state teamIndex;
4. candidate base index equals Game +0xA620.

The saved active-state index +0xA7E8 must also be known/nonnegative so the caller can resolve the active state's team. The function deliberately compares team indices, not raw owner state indices. The caller resolves BASE_DATA and STATE_DATA values; this object does not access global arrays.
