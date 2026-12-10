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
