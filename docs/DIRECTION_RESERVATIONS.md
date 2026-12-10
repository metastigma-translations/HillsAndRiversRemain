# Directional outgoing-army reservation masks

Last updated: 2026-12-10

## Native contract already documented

Each BASE_DATA runtime record has four independent 32-bit outgoing-direction reservation words:

| Numeric slot | Runtime field |
|---:|---:|
| 0 | +0x54 |
| 1 | +0x58 |
| 2 | +0x5C |
| 3 | +0x60 |

Each owner uses bit `1 << stateIndex`. A set bit marks a route segment reserved by an army of that STATE_DATA owner from this base through that numeric direction slot.

The 14-byte Free Map input record does not contain these values. `MapData::LoadMapData(bool)` explicitly initializes all four words to zero. The full suspend snapshot preserves the words as part of the 100 × 0xB4 BASE_DATA copy.

Source: `docs/MAP_RECORD_NOTES.md`, section “BASE_DATA +0x54..+0x60 — four directional outgoing-army reservation masks”. The note records the paired ARMv6/ARMv7 addresses for initialization, SetArmyMove, ArmyArrival and ArmyCarry.

## Implemented runtime value type

`core/game/directional_reservations.hpp` adds `DirectionReservationMasks`, deliberately separate from `MapState` and the static Free Map parser:

- `reserve(direction, ownerState)` sets one owner bit in one direction word, matching the true/reserving SetArmyMove path.
- `release(direction, ownerState)` clears only that owner's bit, matching ArmyArrival.
- `clearDirection(direction)` zeros the entire selected word, matching the whole-word ArmyCarry cleanup branches.
- `clearAll()` resets all four words, matching map-load initialization.
- `rawMasks()`, the raw constructor and `restoreRawMasks()` preserve/restore the complete 32-bit words for runtime snapshot use. Bits beyond the four named state slots are not normalized or discarded.
- Invalid numeric direction or owner indices are rejected; they are never clamped or used as shift counts.

The class models one BASE_DATA record's four words. It does not merge them into the 14-byte input seed or imply that ordinary StorySlot saves include them.

## Tests

`tests/cpp/test_directional_reservations.cpp` adds six test groups covering zero initialization, direction/owner bit isolation, per-owner arrival release, whole-word carry cleanup, invalid index rejection, and exact raw snapshot restoration including unknown high bits.

The target is built with the same C++17 warning-as-error settings as the rest of the native progression suite.

## Open integration step

The next implementation step is to connect these per-base masks to the army route lifecycle: reserve when a route segment is issued, release on segment arrival, and apply the documented whole-direction cleanup on carry/merge. Do not copy the full GetBasePath algorithm into this helper.
