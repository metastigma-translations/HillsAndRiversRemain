# Army route reservation lifecycle

Last updated: 2026-12-10

## Native contract already documented

The route fields used by the reservation lifecycle are:

- ARMY_DATA +0x00: owner STATE_DATA index;
- ARMY_DATA +0x0C: current/source BASE_DATA index for the segment;
- ARMY_DATA +0x10: numeric direction slot 0..3;
- ARMY_DATA +0x14: linked next BASE_DATA index.

On the `SetArmyMove(..., reserve=true)` path, the native code validates the selected direction against the source base's link, writes the direction and linked next-base index into the army record, then sets bit `1 << ownerState` in the source base's matching reservation word.

`ArmyArrival` clears the same owner bit from that same source/direction word when the segment completes. The native caller can then advance the army and reserve the next segment. `ArmyCarry` has separate cleanup branches that zero the entire affected direction word.

The exact paired ARMv6/ARMv7 addresses and lifecycle are in `docs/MAP_RECORD_NOTES.md`, section “BASE_DATA +0x54..+0x60 — four directional outgoing-army reservation masks”.

## Implemented route projection

`core/game/army_route_reservations.hpp` adds a narrow `ArmyRouteState` containing only the four relevant ARMY_DATA fields and operations over a 100-entry `BaseDirectionReservationTable`:

- `reserveArmyRouteSegment` validates source/direction/owner and the signed neighbor index, stores direction/next base, and reserves the owner's bit on the source base.
- `releaseArmyRouteSegment` clears only the current army owner's bit from its original source/direction pair. It does not advance sourceBaseIndex; the caller performs that state transition after release.
- `clearArmyCarryDirection` clears the entire selected source-base direction word, matching the native whole-word cleanup.

These helpers are deliberately transactional: rejected inputs do not partially change route fields or masks.

## Boundaries and Open

- The helper models the documented reserve=true path only. It does not model the separate non-reserving `SetArmyMove(..., false)` path.
- It validates that the link value is not the -1 sentinel and lies in the 100-entry BASE_DATA range. It does not add a target-occupied check beyond the documented SetArmyMove link validation.
- It does not model army interpolation, march progress, arrival timing, merging, combat, or the complete ARMY_DATA record.
- It does not implement full GetBasePath; the path-search worklist/visited/tie behavior remains Open.
- The reservation table is separate runtime state. These four words are absent from the 14-byte map input record but are part of the full suspend BASE_DATA snapshot.

## Tests

`tests/cpp/test_army_route_reservations.cpp` adds six test groups covering the reserve/write path, no-link atomic rejection, invalid indices/link values, per-owner arrival release, whole-word carry cleanup, and invalid release/cleanup fields. CI builds the test with C++17 and warning-as-error settings.


## Movement progress handoff

The route state now also carries the signed ARMY_DATA +0x1C movement-progress projection. Successful segment setup resets it to zero through the documented SetArmySpeed(true) behavior. The separate Hold gate is defined in `docs/ARMY_MOVEMENT_PROGRESS.md`; it changes progress only and does not own walking-animation state.


## Complete ARMY_DATA record snapshot

`ArmyRouteState` preserves the full fourteen-word ARMY_DATA value record, not only reservation fields. Use `rawWords()` / `restoreRawWords()` for exact word-order import/export; +0x2C/+0x30 remain opaque. Partial ArmyInit resets only +0x00/+0x04/+0x08. Route setup applies the documented +0x28/+0x2C/+0x30 and initial +0x34 writes, while +0x18 remains caller-supplied GetChain output. See `docs/ARMY_DATA_RUNTIME.md`.


## Continue/relay outcome

`relayArmyRouteSegment` models only the native ArmyArrival continue/relay branch. It validates the saved target base, releases the current army owner's reservation bit from the original source/direction word, and promotes the saved target (+0x14) to the current source (+0x0C) only after release succeeds.

This is deliberately separate from `releaseArmyRouteSegment`: merge/stop/battle outcomes can release the completed segment without advancing the source. An invalid target or invalid source/direction/owner fields leave the current source unchanged. Clearing an already-clear owner bit is idempotent: the mask operation succeeds for valid indices because it applies an unconditional bit clear; it does not report whether the bit was previously set. The relay helper does not choose the next direction, compute a new chain slot, or create the next segment; the caller must select and set up that next route explicitly.


## Non-reserving SetArmyMove path

`startArmyRouteSegmentWithoutReservation` implements the documented common ARMY_DATA setup for `SetArmyMove(..., reserve=false)`. It validates the same source/direction/neighbor/owner inputs, stores +0x10/+0x14, resets +0x28/+0x2C/+0x30, starts progress at +0x1C=0 and initializes +0x34 from the owner. It preserves caller-supplied +0x18 and the +0x20/+0x24 geometry results.

Unlike `reserveArmyRouteSegment`, this operation does not mutate any directional reservation word and does not run the reserve-only `EventCheck(source,2,direction,0)` branch. Both operations share the same validation and common record writes. The later dispatch accounting at BASE_DATA +0x8C/+0xA0 is not part of this route-record helper.


## Dispatch pool commit

`BaseDispatchRuntime` retains all five words of BASE_DATA's +0x8C dispatch pool and +0xA0 pending-send arrays. `commitArmyDispatchAccounting` applies the documented reserve=true SetArmyMove writes for the army's source and owner: the 32-bit dispatch pool word is decremented by ARMY_DATA +0x08, and its matching pending-send word is set to zero. The five-word arrays default to zero and the fifth slot remains preserved, but army commit accepts only the native faction/state indices 0..3.

The operation is explicit and separate from route setup. Do not call it for the documented reserve=false path. It does not update the ordinary BASE_DATA garrison slots or reproduce touchGauge/longTapGauge.
