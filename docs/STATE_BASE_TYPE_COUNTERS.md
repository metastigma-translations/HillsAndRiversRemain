# STATE_DATA eight-element base-type counters

Last updated: 2026-12-10

## Confirmed data contract

The native map-record notes establish that each STATE_DATA record contains an eight-element base-type counter array. During MapData loading, each occupied BASE_DATA input row with owner state 0..3 selects its owner's STATE_DATA record and increments the element indexed by that row's base_type_index. Neutral owner -1 has no STATE_DATA counter link. `Scene::Game::GetBaseNum(state)` sums the eight elements.

The IsPassable rule table separately states that rule value 1 succeeds only when the requested owner's eight-element counter at numeric index 3 is greater than zero. The same current documentation does not assign that element a player-facing/gameplay label. This implementation keeps the index numeric.

See `docs/MAP_RECORD_NOTES.md`, especially “Confirmed base-type and owner semantics from gameplay consumers” and “Directional passability rules”.

## Implementation

`core/game/state_base_type_counters.hpp` stores the 4 × 8 signed counters as independent runtime values. Construction from a MapState snapshot reproduces the documented map-load initialization scan: occupied rows with valid owner 0..3 and type index 0..7 increment one counter. Neutral, unknown-owner and empty rows do not.

The raw `setValue(owner,index,value)` API preserves signed 32-bit values exactly and does not clamp. The passability comparison remains strictly `value > 0`.

`MapRouteRuntime` owns this counter state and exposes raw read/write methods. Its rule evaluator and ordered one-edge traversal pass counter index 3 into the existing rule-1 evaluator. No timer slot or inferred label is substituted.

## Deliberate boundary

The counters are separate from STATE_DATA +0x3C..+0x63, which the project documents as item/effect clocks. They are also separate from BASE_DATA soldier slots. Changing mutable base type/owner fields does not silently rewrite the counter array: the exact native update sequence for all ownership/type changes is not established by this task, so callers update the counter through the explicit raw interface until that lifecycle is independently integrated.

## Tests

`tests/cpp/test_state_base_type_counters.cpp` adds five test groups for load-time owner/type projection, neutral/empty exclusion, signed raw values, invalid indices and numeric index-3 identity. Two MapRouteRuntime integration groups verify rule-1 blocked/open behavior, linked one-edge traversal, and the raw greater-than-zero comparison.


## Common owner-change maintenance

The explicit `MapRouteRuntime::setBaseUserOwnerTransition` operation now applies the confirmed native SetBaseUser counter sequence for one occupied base: increment the new owner's counter at the raw base-type index, write BASE_DATA +0x04, then decrement the previous owner's counter unless it is -1. It preserves 32-bit wrap and the native same-owner increment/decrement net result.

This is a scoped owner transition, not a complete SetBaseUser replacement. Direct `setBaseOwnerStateIndex` and `setBaseTypeIndex` remain raw projection setters and do not silently adjust counters. Type changes, event/popup callbacks, and ownership-sensitive side effects remain separate.
