# Minimal map route runtime

Last updated: 2026-12-10

## Purpose

`core/game/map_route_runtime.hpp` is the first owning runtime container that connects the static decoded map snapshot, partial army route fields, and per-base direction reservations. It intentionally models only this bounded route-reservation slice; it is not the full game simulation.

## Owned state

A `MapRouteRuntime` owns:

- one `MapState` snapshot, including the numeric neighbor links;
- one four-word `DirectionReservationMasks` value for each of the 100 BASE_DATA indices;
- a caller-sized vector of optional `ArmyRouteState` entries. The army-slot count is supplied by the caller because this slice does not assume a recovered global ARMY_DATA capacity.

The reservation table starts at zero when a new runtime is constructed. Static map links and runtime reservation words remain separate.

## Operations

- `configureArmySlot` imports the owner STATE_DATA index and current/source BASE_DATA index into an unused slot.
- `issueRouteSegment` invokes the reserve=true route operation: it resolves the source link, writes the numeric direction/next-base fields, and reserves the owner's bit at the source base.
- `completeRouteSegment` releases only that army's owner bit from its original source/direction word. It deliberately does not advance the current base; the caller must perform that transition explicitly.
- `clearCarryDirection` applies the whole-word cleanup to one source-base/direction word.
- `isDirectionReserved` exposes a checked read-only query.

An invalid or unconfigured army slot returns `nullopt`; otherwise the lower-level route status is preserved.

## Boundaries

This container has no dynamic base owner/type model, army movement interpolation, battle state, turn loop, event system, or complete save/suspend codec. It does not infer a maximum army-slot count. It also does not implement full GetBasePath. Those are separate integration boundaries and must not be implied by this narrow container.

## Tests

`tests/cpp/test_map_route_runtime.cpp` adds six test groups for snapshot ownership, initial zero reservation state, route issue, arrival release, invalid army slots, atomic route failure and carry cleanup. CI builds the target under C++17 with warning-as-error settings.
