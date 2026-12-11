undefined

## SetBaseUser difference-only notification requests

The MapRouteRuntime projection exposes the pre-owner callbacks as data through `prepareSetBaseUserNotificationRequests`. It returns EventCheck arguments (4,5,newOwner,0) for a real owner change, then an optional PopupSetIn request for raw base types 1..6. Equal owners skip both. The method never invokes UI/event engine functions and never changes the owner; the external integration layer executes EventCheck followed by PopupSetIn before the Cannon cleanup and owner/counter transition.


## SetBaseUser pre-owner notification preparation

The runtime exposes the confirmed difference-only callbacks as `SetBaseUserNotificationRequests`. It validates the current occupied base, raw type and old/new state indices; same-owner calls return success with no callbacks. Changed-owner calls request EventCheck(4,5,newOwner,0), followed by PopupSetIn only for raw type 1..6. These are data requests for an external engine integration, not calls into an event system.


## Two-phase SetBaseUser integration boundary

`prepareSetBaseUserTransition` captures the occupied base's raw type and previous owner alongside its EventCheck/PopupSetIn request. The external layer executes those requests in order. `applySetBaseUserTransitionAfterNotifications` then requires that acknowledgement, verifies the base has not changed since preparation, preflights owner counters, applies Cannon target cleanup, and performs the common Fort/Shield/counter/owner/Sally core.

Its result returns the native continuation without pretending external engine calls occurred: the SetNewHead candidate-selection result (including optional STATE_DATA +0x04 write, special Field-HQ clear values and EventCheck request), the separate changed-base Field-HQ clear values, raw-type-2 ArmySpeed candidates, BGM request and pending sorted-base refresh. The caller applies and dispatches the SetNewHead continuation first, then applies the changed-base Field-HQ clear, ArmySpeed, BGM and finally updates Game +0xA408.


The two-phase SetBaseUser composition passed CI #1381. Phase one produces the external notifications; phase two applies Cannon cleanup and the common owner/Sally core only after dispatch acknowledgement and stale-snapshot validation. Its continuation now includes the portable SetNewHead candidate-selection result, optional STATE_DATA/Field-HQ writes and EventCheck request, followed by the separate changed-base Field-HQ clear, ArmySpeed, BGM and sorted-data steps. All EventCheck execution and STATE_DATA writes remain caller-owned.


## SetNewHead portable selection projection

`MapRouteRuntime::selectPreviousOwnerSetNewHead` reproduces the paired ARMv6/ARMv7 SetNewHead candidate and score logic but returns data requests only. The caller supplies the native `GetSoldier(previousOwner)` aggregate explicitly, since any unconfigured ARMY_DATA row would make a locally recomputed total incomplete.

The selector rebuilds MakeBaseList's owner-only candidates in ascending BASE_DATA index order, without filtering raw type/occupancy. Each ordinary candidate score starts from its previous-owner soldier slot; if GetChain(candidate,changedBase) finds an occupied linked target, it adds trunc(globalSoldierTotal/10)+4. The previous Field-HQ target receives score zero. Empty candidate lists return an explicit STATE_DATA +0x04 write of -1 without EventCheck. A sole candidate matching Field HQ is promoted directly and returns +0x10=-1/+0x3C[8]=0 clear values. Other nonempty lists use strict-greater max selection, preserving the lowest index on ties; a general EventCheck(2,5,currentHead,previousOwner) request is returned even if all scores are nonpositive and no head write occurs.

The output keeps STATE_DATA writes, Field-HQ clears and EventCheck requests separate. No state word or engine callback is mutated/executed in this projection.


## SetNewHead selection in the two-phase SetBaseUser result

Phase two accepts an explicit four-state `getSoldierTotalByState` array alongside the existing ArmySpeed timer inputs. For a real previous owner, it passes that owner's supplied GetSoldier total to `selectPreviousOwnerSetNewHead` and returns the complete selection result in `SetBaseUserTransitionApplyResult::setNewHeadSelection`. This is the sole SetNewHead result; the former duplicate call-request field has been removed. A neutral previous owner does not index the array and produces the no-previous-owner status.

The external caller applies the optional main-head and special Field-HQ writes, then dispatches the returned SetNewHead EventCheck request. Only after this SetNewHead continuation does it apply the separate SetBaseUser Field-HQ cleanup for the changed base, followed by ArmySpeed, BGM and sorted-base refresh. No Game/UI callback is executed by phase two.


## Phase-two SetNewHead linked-candidate verification — CI #1387

The integrated `testSetBaseUserTwoPhaseCompositionReturnsOrderedPostOwnerRequests` fixture now includes the native GetChain branch. Previous-owner base 0 links in direction 2 to the changed occupied base 8. Its own garrison is 1 and the supplied old-owner GetSoldier total is 11, so the exact native score is `1 + trunc(11/10) + 4 = 6`. The phase-two result returns direction 2, selected head 0, STATE_DATA +0x04 write 0 and EventCheck(2,5,0,0). The parent SetBaseUser Field-HQ clear for changed base 8 is retained as a distinct subsequent request.

CI #1387 passed Python and native progression jobs for commit `d85a92d9d9e477f08a8e343828e03b3b21177174`; native test count remains 74 MapRouteRuntime groups, alongside 7 BaseRuntimeState and 5 StateBaseTypeCounters groups.


## SetBaseUser post-SetNewHead continuation gate

Phase two now returns a generation-tagged snapshot of the changed base, old/new owners, raw type, prior Field-HQ target and BGM inputs. It does not mark sorted-base refresh ready. The caller must first apply the optional SetNewHead STATE_DATA +0x04/special Field-HQ writes and dispatch EventCheck(2,5,head,owner) when the selection result contains one.

`continueSetBaseUserTransitionAfterSetNewHead` gates the subsequent native steps. It rejects missing acknowledgements, reused generations, changed base identity, changed ArmySpeed candidate lists, and changed BGM/counter results. It precomputes every SetArmySpeed(false) update before applying the parent changed-base Field-HQ clear or mutating any army row. On success it applies the Field-HQ clear, commits speed updates in native army-slot order, returns the BGM request, and only then marks sorted-base refresh pending. The caller dispatches BGM and calls `updateSortedBaseData()` last.


## StateDataRuntime four-field projection

Added `core/game/state_data_runtime.hpp` as a deliberately narrow four-state projection. Its constructor restores STATE_DATA +0x04 from the signed MapState `StateDataSeed` values and restores +0x00 only when raw SetRegulation control bit 0x04 is present, reading bytes 7..10 as unsigned values. It leaves +0x10 and +0x3C[8] absent until explicitly restored or written. Team values are not defaulted to the state index, and unknown Field-HQ values are not defaulted to zero.

The projection exposes optional getters and explicit setters, an all-or-nothing teamIndex array copy, and a targeted Field-HQ clear that writes +0x10=-1/+0x3C[8]=0 only when the old target matches the changed base. The other STATE_DATA words and remaining +0x3C elements remain opaque. MapRouteRuntime owns the projection and exposes it through `stateDataRuntime()`.


## Lossless STATE_DATA suspend adapter

`StateDataSuspendRecord` stores the native 40-word/160-byte packed record separately from the 0xAC in-memory stride. Its mapping includes +0x00, +0x04, +0x08, +0x0C, +0x10, +0x14, +0x24 and the four arrays +0x28[5], +0x3C[10], +0x64[8], +0x84[10]. The omitted +0x18..+0x23 gap has no packed index.

StateDataRuntime retains the full restored record for each state. Restoring seeds its four projected fields from packed words 0, 1, 4 and 20. Export copies the retained 40 words and overlays only those four current field values. It returns `suspend_record_unavailable` for a MapState-only state without a saved packed snapshot rather than fabricating the other words.


The four-state block helpers operate on the exact inline suspend segment: `restoreSuspendBlockFromWords(cursor,160)` and `exportSuspendBlockToWords(cursor,160)`. Restore is transactional across all four states; export is transactional across the complete 160-word output. The cursor is caller-supplied because the native format has no absolute STATE_DATA offset or separate length marker.


The 160-word four-state block adapter is CI-verified in #1404: it restores into a staged runtime copy and exports through a staged output array. Both paths reject null or incorrectly sized cursor regions without partial state/output changes.


### Map seed vs suspend restore precedence

On suspendLoad, both ARM slices call GameStart(true) first. GameStart invokes initState and LoadMapData(true); the packed STATE_DATA block is restored only afterward. Therefore StateDataRuntime must be constructed from MapState first, then have the saved 160-word block restored over it. Saved words 0/1/4/20 override any seeded team/head values and populate the previously unknown Field-HQ target/duration. The sequence is covered by `testSuspendLoadRestoredStateDataOverridesGameStartMapSeeds`.


## BASE_DATA +0x24 and +0x30 constructor seeds — confirmed

The ARMv6/ARMv7 `BASE_DATA::BASE_DATA()` bodies write zero to both `+0x24` and `+0x30` for every constructed row: ARMv6 `+0x24` at `0x6CE78`, `+0x30` at `0x6CE84`; ARMv7 `+0x24` at `0x6B6C4`, `+0x30` at `0x6B6D0`. The generic runtime field is therefore `BaseRuntimeRecord::turnEndCounter24` (constructor value 0), rather than a Fort-only unknown optional. The same +0x24 word is reused by multiple type-specific turn-end processors; do not call it a universal elapsed-time counter. `shieldDuration30` also starts at 0. Both fields remain settable from explicit raw/suspend restore inputs.

`MapRouteRuntime::applyTurnEndFortAndGoldMine()` consumes the generic +0x24 field for owned base types 5 and 6. It increments Forts and Gold Mines separately, in native Fort-then-Gold-Mine pass order, while other types and unowned rows are left unchanged.

## Native BASE_DATA matrix/world positions

`BaseRuntimeRecord::nativePosition84_88` is populated from the deterministic index-to-matrix result of `MapData::LoadMapData`, not from the 14-byte BASE_DATA input record. Every row 0..99 receives a position, including empty records:

- matrix column +0x7C = index % 10
- matrix row +0x80 = index / 10
- world X +0x84 = float(column × 160 + 240)
- world Y +0x88 = float(row × 144 + 160)

The exact ARMv6/ARMv7 `indexToMatrix` and store addresses are in `docs/MAP_RECORD_NOTES.md`. `BaseRuntimeState::nativePosition84_88()` and `MapRouteRuntime::baseNativePosition()` expose the value without reconstructing coordinates at the call site. Raw suspend restore still preserves the complete native BASE_DATA record separately; this projection is the confirmed LoadMapData seed.
