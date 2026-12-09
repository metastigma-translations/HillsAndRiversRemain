# Hold item: enemy army march progression

This note isolates the native effect of the Hold family (item IDs 4, 14, 24). It distinguishes march progression from the visual walking animation.

## Confirmed result

A positive Hold timer prevents the affected army's route-progress counter from advancing. The army's walking animation is not stopped by this check and can continue stepping while its map position remains unchanged.

The decisive check is in `Scene::Game::BattleFunc()`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Read current army record's route progress (`ARMY_DATA +0x1C`) | `0x2EF70` | `0x2FF2C` |
| Read faction's Hold timer (`STATE_DATA +0x3C[4]`) | `0x2EF7C–0x2EF98` | `0x2FF38–0x2FF54` |
| Branch around route-progress increment when timer is positive | `0x2EFA0 → 0x2F0AC` | `0x2FF5C → 0x30068` |
| Normal route-progress increment path | `0x2F074–0x2F0A8` | `0x30014–0x30064` |

The normal path calculates the next progress value from the current `ARMY_DATA +0x1C`, clamps it against the route range derived from `ARMY_DATA +0x20` and `+0x24`, and writes the result back to `+0x1C`. When the Hold timer is positive, execution jumps past that increment block. Later processing still runs; this is not a pause of the whole game update.

## What this proves

- Hold acts on the march-progress counter, not by freezing the army's step animation.
- The timer check is part of the per-army processing in `BattleFunc()`.
- The same control flow and offsets are present in ARMv6 and ARMv7.
- The already-traced `getHoldPositions()` separately gathers map positions for armies whose faction has a positive Hold timer; that feeds the Hold visual effect and is not the movement-blocking mechanism itself.

## Boundaries / still to verify

- The `STATE_DATA` lookup index is the current army record's first 32-bit field (`ARMY_DATA +0x00`): `BattleFunc()` loads it from `[ARMY_DATA]`, rejects `-1` as an unused army slot, then passes that same value to `boost::array<STATE_DATA,4>::operator[]`. In this path it is the army's faction/owner index.
- This note does not establish wall-clock duration. Hold counters are managed elsewhere and are decremented on logical turn-end processing, as documented in the item/timer notes.
- No claim is made here about whether all non-player army categories share this exact path; the traced loop is the `BattleFunc()` army-processing path.

## Reverse-engineering anchors

- ARMv7 `Scene::Game::BattleFunc()`: `0x2EEE0`
- ARMv6 `Scene::Game::BattleFunc()`: `0x2FE9C`
- ARMv7 Hold visual-position collector: `Scene::Game::getHoldPositions()`, `0x1C9B4`
- ARMv7 Hold animation updater: `ItemEffect::updateHold()`, `0x9AF2C`; it calls `yas::Animation::update()` when the Hold visual is active.
