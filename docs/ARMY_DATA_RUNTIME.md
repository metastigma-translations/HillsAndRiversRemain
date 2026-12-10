# ARMY_DATA runtime record projection

Last updated: 2026-12-10

## Implemented

`core/game/army_route_reservations.hpp` models all fourteen signed 32-bit words of one native ARMY_DATA record in `ArmyRouteState`. Typed fields retain documented offsets; the unresolved words at +0x2C and +0x30 remain raw.

`rawWords()` and `restoreRawWords()` use explicit native word order. They do not serialize compiler struct representation or assume host padding/byte order. All fourteen signed values, including inactive-slot trailing values, round-trip exactly.

The native constructor projection is:

| Offset | Default |
|---:|---:|
| +0x00 | -1 |
| +0x04 | -1 |
| +0x08 | 0 |
| +0x0C | -1 |
| +0x10 | -1 |
| +0x14 | -1 |
| +0x18 | -1 |
| +0x1C | -1 |
| +0x20 | 0 |
| +0x24 | 1 |
| +0x28 | -1 |
| +0x2C | -1 |
| +0x30 | 0 |
| +0x34 | 1 |

The record models the native partial `ArmyInit` write: +0x00=-1, +0x04=-1, +0x08=0. It deliberately leaves +0x0C..+0x34 untouched; cleanup of route reservations is a separate caller responsibility.

## Route-start writes

A successful reserve=true route setup projects the established `SetArmyMove` writes:
- +0x10 direction and +0x14 linked next-base index;
- +0x28=-1, +0x2C=-1, +0x30=0;
- +0x1C=0 through `ArmyMovementProgress::startNewRoute()`;
- +0x34 initially receives the validated owner state index.

The portable layer leaves +0x20/+0x24 caller-supplied. Native `SetArmySpeed` computes them from route geometry and speed, not yet implemented here.

The +0x18 chain slot is also caller-supplied. Native value comes from `GetChain(source,target)`; reservation code does not substitute a direction, target index or guessed value. `setChainIndex` preserves an explicitly supplied result.

The +0x28 `setArmyEvent/getArmyEvent` pair is represented as a signed accessor; event semantics remain unresolved. +0x34 is a 0..3 presentation selector and may change at route-segment boundaries. The setter validates its range, but no geometry-driven transition is invented.

## Boundaries

- +0x2C and +0x30 remain raw opaque words.
- +0x04 source-owner affiliation and +0x08 troop amount are preserved but not calculated by route reservation.
- This is a typed value projection and raw-state import/export boundary, not a byte-level suspend codec; framing and endian conversion belong to the caller.
- Exact `GetArmyPath` segment equality rules, `GetArmyPoint` interpolation, speed geometry, and the dynamic +0x34 geometry transition remain outside this increment. Existing notes record the thresholds but not exact segment-boundary inequalities; none are guessed.

## Tests

`tests/cpp/test_army_route_reservations.cpp` verifies constructor defaults, all-word round-trip, partial ArmyInit, +0x28 accessors, +0x34 validation, and route-start resets. `tests/cpp/test_map_route_runtime.cpp` verifies runtime raw restore/query and route-start changes.


## Explicit relay lifecycle

The route layer exposes a relay-only transition that releases the current source/direction reservation and promotes +0x14 to +0x0C only after successful release. It is not part of generic segment completion and must only be called for the native continue/relay outcome. It does not choose the next direction or calculate a new chain value.


## Non-reserving SetArmyMove

`startArmyRouteSegmentWithoutReservation` performs the common ARMY_DATA route initialization but omits only the reserve=true mask/EventCheck branch. It still stores direction/target, applies the common auxiliary resets, resets progress +0x1C, and initializes +0x34. It preserves the caller-provided +0x18 and +0x20/+0x24 values.

The later BASE_DATA dispatch accounting (+0x8C owner pool subtraction and +0xA0 pending amount clear) remains a separate unimplemented runtime layer. This helper does not claim to model all SetArmyMove side effects.


## BASE_DATA dispatch accounting projection

New `core/game/base_dispatch_runtime.hpp` models the fixed five-word arrays at BASE_DATA +0x8C..+0x9C and +0xA0..+0xB0. All ten values begin at zero and remain independently readable/writable; normal army commits use only faction indices 0..3 while the fifth word is kept intact.

`commitArmyDispatchAccounting` implements the documented SetArmyMove(true) post-branch writes: subtract ARMY_DATA +0x08 from the source base's +0x8C owner word and zero the same owner's +0xA0 pending amount. The subtraction is performed as explicit 32-bit word arithmetic to avoid C++ signed-overflow undefined behavior. It is an explicit operation, not an automatic side effect of route setup; the reserve=false path does not invoke it.

This layer does not own the ordinary soldier/garrison slots +0x08..+0x18, nor does it implement the touch-gauge partition, cancellation, AddSoldier, arrival merge, or battle accounting. Those remain separate operations.


## Partial ArmyInit exposure

`MapRouteRuntime::applyArmyInitPartialReset(slot)` exposes the already-modeled native partial `ArmyInit` write. It changes only ARMY_DATA +0x00=-1, +0x04=-1, and +0x08=0. It does not zero the trailing route/progress/event/visual words +0x0C..+0x34, clear reservation masks, mutate target battle markers, or clear the separate Game +0xA800 scalar (that scalar is not owned by this runtime).


## cancelArmy projection

The runtime exposes the confirmed gameplay rollback as `cancelPendingArmySend(selectedBase,state,armySlot)`: restore the selected soldier slot from dispatch pool +0x8C, clear the matching pending amount +0xA0, and apply the three-word ArmyInit reset to the explicit army slot.

The API requires selected base/state/army indices instead of reading Game +0xA620/+0xA698/+0xABB8. It does not clear Game +0xA698, and the original +0xABB8 scalar is not necessarily cleared by ArmyInit. Those globals remain external to the runtime projection.
