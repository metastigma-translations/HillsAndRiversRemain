# Game Sally Mode scalar runtime projection

Last updated: 2026-12-11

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


## Sally-specific SetBaseUser battle handoff

`MapRouteRuntime::handoffSallySelectedBaseToBattle` models only the Sally branch inside native `SetBaseUser`. Call it after the common owner write, passing the pre-transition owner and the teamIndex values for the base's post-write owner and the active state.

The branch requires a previous owner other than -1, an active known Sally flag, a valid active state and provisional `+0xABB8` army row, and a true `SallyModeRuntimeState::isSallyBase` result. The predicate uses the current BASE_DATA owner, selected-base index, and caller-supplied team equality; it does not compare raw owner indices or access STATE_DATA implicitly.

On a match, the runtime writes the changed base index to ARMY_DATA `+0x14`, applies the existing SetBattle target/soldier/dispatch writes, then clears only Game `+0xA698`. The provisional `+0xABB8` value remains unchanged. The mode byte is also cleared when SetBattle returns its direct same-owner/no-battle result, matching the native call order. A non-match or invalid input does not clear the flag or perform the handoff.

This is not the ordinary ArmyArrival route path: the provisional Sally record has not reserved a route in this branch, so the wrapper does not call `completeRouteSegment`. General SetBaseUser ownership updates and non-Sally SetBattle callers remain separate.


## Ordered SetBaseUser composition

Use `MapRouteRuntime::setBaseUserOwnerTransitionWithSally` to preserve the native placement of the Sally branch. It applies the common per-base resets, increments the new owner's raw-type counter, writes BASE_DATA +0x04, invokes `handoffSallySelectedBaseToBattle` when the previous owner is not -1, then decrements the previous owner's counter. The result reports the common ownership status and, separately, the Sally branch status. A declined Sally guard does not cancel the ownership transfer.


## AddSoldier mode-2 provisional-army cap

`Scene::Game::AddSoldier` has a separate selector-2 branch at Game +0xA7E4. It reads Game +0xA698; when nonzero it loads the provisional ARMY_DATA row selected by Game +0xABB8 and adds its +0x08 troop count to the current base's resulting garrison. If this combined amount exceeds 100, it replaces the base garrison with `100 - provisionalArmySoldiers`. When Game +0xA698 is zero, the provisional contribution is zero, but the selector-2 100 cap still runs.

This path is distinct from `SallyModeRuntimeState::isSallyBase`, which is a team/selected-base predicate used by SetBaseUser's Sally handoff. AddSoldier does not call that predicate in the observed mode-2 branch. The portable calculator therefore takes the raw mode selector, Sally byte and provisional army index explicitly; it requires those values only where the native branch reads them. See `docs/MAP_RECORD_NOTES.md` for paired ARMv6/ARMv7 routine ranges.
