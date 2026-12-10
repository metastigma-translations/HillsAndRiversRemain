undefined

## SetBaseUser difference-only notification requests

The MapRouteRuntime projection exposes the pre-owner callbacks as data through `prepareSetBaseUserNotificationRequests`. It returns EventCheck arguments (4,5,newOwner,0) for a real owner change, then an optional PopupSetIn request for raw base types 1..6. Equal owners skip both. The method never invokes UI/event engine functions and never changes the owner; the external integration layer executes EventCheck followed by PopupSetIn before the Cannon cleanup and owner/counter transition.


## SetBaseUser pre-owner notification preparation

The runtime exposes the confirmed difference-only callbacks as `SetBaseUserNotificationRequests`. It validates the current occupied base, raw type and old/new state indices; same-owner calls return success with no callbacks. Changed-owner calls request EventCheck(4,5,newOwner,0), followed by PopupSetIn only for raw type 1..6. These are data requests for an external engine integration, not calls into an event system.


## Two-phase SetBaseUser integration boundary

`prepareSetBaseUserTransition` captures the occupied base's raw type and previous owner alongside its EventCheck/PopupSetIn request. The external layer executes those requests in order. `applySetBaseUserTransitionAfterNotifications` then requires that acknowledgement, verifies the base has not changed since preparation, preflights owner counters, applies Cannon target cleanup, and performs the common Fort/Shield/counter/owner/Sally core.

Its result returns the native continuation without pretending external engine calls occurred: SetNewHead request, Field HQ clear values, raw-type-2 ArmySpeed candidate list, BGM selection request, and a pending sorted-base refresh. The caller executes these in order, applying ArmySpeed with the explicit per-state +0x3C[0] timer array and updating Game +0xA408 only after the BGM request is handled.


The two-phase SetBaseUser composition passed CI #1381. Phase one produces the external notifications; phase two applies Cannon cleanup and the common owner/Sally core only after dispatch acknowledgement and stale-snapshot validation. Its continuation contains SetNewHead, Field HQ, ArmySpeed, BGM and sorted-data steps in native order. The SetNewHead candidate-selection algorithm remains external/unimplemented.
