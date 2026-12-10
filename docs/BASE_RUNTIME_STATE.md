# Mutable BASE_DATA type/owner runtime projection

Last updated: 2026-12-10

## Implemented fields

`core/game/base_runtime_state.hpp` adds a mutable runtime projection for:

- BASE_DATA +0x00: base type index; `-1` means unoccupied.
- BASE_DATA +0x04: owner STATE_DATA index; `-1` is preserved as the neutral/unowned value.

Initial values are copied from the decoded `MapState` seed. Runtime writes update only this projection and never mutate the original map snapshot. Both signed values are retained without normalization; only owner-count queries are restricted to state slots 0..3.

The type exposes checked record access and setters, occupied-base counts, per-state counts, and the same residual neutral-count arithmetic already used by the MapState projection.

## Runtime graph queries

Link slots and passability-rule values remain immutable data in MapState. The new `lookupRuntimeNeighborBase` and `findRuntimeChainDirection` helpers combine those links with current runtime occupancy:

- neighbor lookup requires an occupied runtime source and occupied runtime target;
- GetChain-style lookup preserves the first matching numeric slot and applies the documented occupied-target gate without adding a source-occupancy gate.

`MapRouteRuntime` now owns this mutable base projection and exposes base setters plus runtime-aware neighbor/chain queries. Route reservation issue continues to validate the stored link index and does not add a target-occupied check that is not established by the SetArmyMove notes.

## Boundaries

This is not a full BASE_DATA runtime record. Position, flags, soldier arrays, transient counters, combat state and other documented fields are not added here. The section seed remains the source for neighbor links, passability rules and other static fields until their mutable behavior is integrated separately.

## Tests

`tests/cpp/test_base_runtime_state.cpp` adds six test groups for seed copy, independent writes, runtime counts, unknown owner preservation, invalid indices, dynamic neighbor occupancy and GetChain target gating. `tests/cpp/test_map_route_runtime.cpp` adds one integration group proving that the container reads the mutable projection while preserving its immutable MapState snapshot.


## Common SetBaseUser owner transition

`MapRouteRuntime::setBaseUserOwnerTransition(baseIndex,newOwner)` models only the common owner/counter portion of native SetBaseUser. It validates the occupied BASE_DATA row, raw base type 0..7, new owner 0..3, and previous owner (-1 or 0..3) before writing anything.

The operation preserves native order:
1. Increment `STATE_DATA[newOwner] +0x64 + 4*baseType`.
2. Write `BASE_DATA +0x04 = newOwner`.
3. If the previous owner was not -1, decrement that previous owner's counter for the same raw type.

The arithmetic uses explicit 32-bit wrapping. A neutral capture omits step 3. A same-owner call still performs increment, owner write and decrement, leaving the counter unchanged. The portable safety boundary rejects owner/type values that would index outside the documented four-state/eight-type tables.

This method deliberately does not run EventCheck/PopupSetIn or the Shield, Cannon, Fort, Field HQ, head-base, army-speed and BGM side effects. Direct field setters also remain raw setters; callers that mutate type/owner outside this explicit transition do not get implicit counter maintenance.


## SetBaseUser per-base reset fields

The mutable record now carries optional raw projections for BASE_DATA +0x24 (type-specific counter) and +0x30 (Shield duration). Their initial values are deliberately unknown because the owned MapState seed does not contain these runtime words.

The common `setBaseUserOwnerTransition` operation now applies the confirmed native reset order before counter/owner writes:
- raw base type 5: write +0x24 = 0;
- every occupied record on this path: write +0x30 = 0.

A non-type-5 base's +0x24 optional is left untouched. These fields are not assigned constructor defaults or copied from the 14-byte map seed. This increment does not model Bombard +0x24 behavior for raw type 4 or any other type-specific consumer.


## Ordered SetBaseUser + Sally composition

`setBaseUserOwnerTransitionWithSally` is the complete owner/counter sequence when Sally state is available. It shares the same validated begin/finish core as the no-Sally helper, but inserts the selected-base Sally guard and SetBattle handoff after BASE_DATA +0x04 is written and before the previous owner's type counter is decremented.

Use this combined entry point when modeling the native SetBaseUser call. The two-argument `setBaseUserOwnerTransition` remains a no-Sally projection for isolated non-Sally callers. The Sally result is returned separately; a declined/inactive guard does not prevent completion of the common owner transfer.


## Previous-owner Field HQ cleanup

`MapRouteRuntime::clearPreviousOwnerFieldHqIfTargeted` models the narrow SetBaseUser cleanup using caller-supplied references to the previous owner's STATE_DATA +0x10 target and +0x3C[8] duration. When the target equals the changed base, it writes target=-1 and duration=0. A nonmatch, neutral previous owner, or invalid index leaves both values unchanged.

The runtime does not own or synthesize STATE_DATA records. Only the two supplied fields are mutated; all other STATE_DATA values remain outside this projection.


## Previous-owner main head-base call boundary

`makePreviousOwnerSetNewHeadRequest` models only the confirmed SetBaseUser callsite condition: the previous owner must exist, the changed base must be occupied, and the previous owner's supplied STATE_DATA +0x04 main-head index must equal the changed base. It returns an explicit `SetNewHeadCallRequest{previousOwner,changedBase}`; it does not select or write the replacement base. The candidate-selection algorithm remains outside this projection.


## Raw-type-4 Cannon target +0x28

`BaseRuntimeRecord::cannonTargetIndex28` is optional because the MapState seed does not contain this runtime target word. The explicit setter stores known +0x28 values without inventing a default.

`MapRouteRuntime::applySetBaseUserCannonTargetCleanup` implements both native pre-owner-write friendly-target checks using caller-supplied STATE_DATA +0x00 team indices. It prevalidates relevant rows before mutation, then:
1. For a real new owner, scans all 100 bases and clears +0x28 to -1 for each occupied raw-type-4 Cannon targeting the changed base whose owner has the same teamIndex as the new owner.
2. If the changed base is itself raw type 4 and its +0x28 target exists, clears that target only if the target base has a real owner on the new owner's team.

Neutral new owner skips both checks. Other types, foreign teams, unknown target fields and unmatched targets remain unchanged. The helper is an explicit pre-owner-write stage; event/popup callbacks are not part of this projection.


## SetBaseUser BGM request calculation

`MapRouteRuntime::requestSetBaseUserBgm` models the native post-SetArmySpeed BGM branch. It returns a requested track index but does not play audio.

The caller supplies old/new owner indices, Game +0xA7E4, active state +0xA7E8, entered-state mask +0xA7EC and the four STATE_DATA +0x00 team indices. Same-owner transitions and mode flag 2 skip the branch.

The helper uses the wrapping sum of the eight STATE_DATA +0x64 counters for GetBaseNum(state), and counts every occupied BASE_DATA type word for GetBaseTotal(). The entered group sums states whose mask bit is set and which IsUnion(active,state) reports false (same indices are never considered a union).

Native thresholds:
- active state count > floor(2*total/3): request BGM 4;
- otherwise, entered non-union count <= floor(total/2): request BGM 3;
- otherwise, entered non-union count > 3*active state count: request BGM 5;
- otherwise: request BGM 3.

No call to the audio manager occurs in the portable core.


## Native sorted-base index projection

`SortedBaseData` owns the 100 indices written to Game +0xA408. Construction from MapState initializes it in native load order; `MapRouteRuntime::updateSortedBaseData()` explicitly rebuilds it from all 100 current BASE_DATA +0x04 owner words. It includes vacant rows and never derives a second key from base index.

The helper in `core/game/sorted_base_data.hpp` reproduces the paired ARMv6/ARMv7 introsort: depth 12, signed median-of-three, two-ended partition with whole-record equal-key swaps, a 16-record final insertion pass, and the native heap fallback with right-child-on-equal selection. It does not call host `std::sort`.

Owner mutations do not automatically refresh the cached index list. The runtime exposes the update explicitly because the native refresh occurs at distinct callsites (initBase, TurnEndFunc, suspendLoad, and the final SetBaseUser tail), not at the raw BASE_DATA owner store itself. Consumers use `sortedBaseIndices()` in the same traversal order as Game +0xA408.
