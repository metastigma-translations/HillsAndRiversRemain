undefined

## SetBaseUser difference-only notification requests

The MapRouteRuntime projection exposes the pre-owner callbacks as data through `prepareSetBaseUserNotificationRequests`. It returns EventCheck arguments (4,5,newOwner,0) for a real owner change, then an optional PopupSetIn request for raw base types 1..6. Equal owners skip both. The method never invokes UI/event engine functions and never changes the owner; the external integration layer executes EventCheck followed by PopupSetIn before the Cannon cleanup and owner/counter transition.


## SetBaseUser pre-owner notification preparation

The runtime exposes the confirmed difference-only callbacks as `SetBaseUserNotificationRequests`. It validates the current occupied base, raw type and old/new state indices; same-owner calls return success with no callbacks. Changed-owner calls request EventCheck(4,5,newOwner,0), followed by PopupSetIn only for raw type 1..6. These are data requests for an external engine integration, not calls into an event system.


## Two-phase SetBaseUser integration boundary

`prepareSetBaseUserTransition` captures the occupied base's raw type and previous owner alongside its EventCheck/PopupSetIn request. The external layer executes those requests in order. `applySetBaseUserTransitionAfterNotifications` then requires that acknowledgement, verifies the base has not changed since preparation, preflights owner counters, applies Cannon target cleanup, and performs the common Fort/Shield/counter/owner/Sally core.

Its result returns the native continuation without pretending external engine calls occurred: SetNewHead request, Field HQ clear values, raw-type-2 ArmySpeed candidate list, BGM selection request, and a pending sorted-base refresh. The caller executes these in order, applying ArmySpeed with the explicit per-state +0x3C[0] timer array and updating Game +0xA408 only after the BGM request is handled.


The two-phase SetBaseUser composition passed CI #1381. Phase one produces the external notifications; phase two applies Cannon cleanup and the common owner/Sally core only after dispatch acknowledgement and stale-snapshot validation. Its continuation contains SetNewHead, Field HQ, ArmySpeed, BGM and sorted-data steps in native order. The SetNewHead candidate-selection algorithm remains external/unimplemented.


## SetNewHead portable selection projection

`MapRouteRuntime::selectPreviousOwnerSetNewHead` reproduces the paired ARMv6/ARMv7 SetNewHead candidate and score logic but returns data requests only. The caller supplies the native `GetSoldier(previousOwner)` aggregate explicitly, since any unconfigured ARMY_DATA row would make a locally recomputed total incomplete.

The selector rebuilds MakeBaseList's owner-only candidates in ascending BASE_DATA index order, without filtering raw type/occupancy. Each ordinary candidate score starts from its previous-owner soldier slot; if GetChain(candidate,changedBase) finds an occupied linked target, it adds trunc(globalSoldierTotal/10)+4. The previous Field-HQ target receives score zero. Empty candidate lists return an explicit STATE_DATA +0x04 write of -1 without EventCheck. A sole candidate matching Field HQ is promoted directly and returns +0x10=-1/+0x3C[8]=0 clear values. Other nonempty lists use strict-greater max selection, preserving the lowest index on ties; a general EventCheck(2,5,currentHead,previousOwner) request is returned even if all scores are nonpositive and no head write occurs.

The output keeps STATE_DATA writes, Field-HQ clears and EventCheck requests separate. No state word or engine callback is mutated/executed in this projection.


## SetNewHead selection in the two-phase SetBaseUser result

Phase two now accepts an explicit four-state `getSoldierTotalByState` array alongside the existing ArmySpeed timer inputs. For a real previous owner, it passes that owner's supplied GetSoldier total to `selectPreviousOwnerSetNewHead` and returns the complete selection result in `SetBaseUserTransitionApplyResult::setNewHeadSelection`, while retaining the legacy SetNewHead call request for integration compatibility. A neutral previous owner does not index the array and produces the existing no-previous-owner result.

The external caller applies the optional main-head and special Field-HQ writes, then dispatches the returned SetNewHead EventCheck request. Only after this SetNewHead continuation does it apply the separate SetBaseUser Field-HQ cleanup for the changed base, followed by ArmySpeed, BGM and sorted-base refresh. No Game/UI callback is executed by phase two.
