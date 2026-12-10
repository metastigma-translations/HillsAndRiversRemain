undefined

## SetBaseUser difference-only notification requests

The MapRouteRuntime projection exposes the pre-owner callbacks as data through `prepareSetBaseUserNotificationRequests`. It returns EventCheck arguments (4,5,newOwner,0) for a real owner change, then an optional PopupSetIn request for raw base types 1..6. Equal owners skip both. The method never invokes UI/event engine functions and never changes the owner; the external integration layer executes EventCheck followed by PopupSetIn before the Cannon cleanup and owner/counter transition.


## SetBaseUser pre-owner notification preparation

The runtime exposes the confirmed difference-only callbacks as `SetBaseUserNotificationRequests`. It validates the current occupied base, raw type and old/new state indices; same-owner calls return success with no callbacks. Changed-owner calls request EventCheck(4,5,newOwner,0), followed by PopupSetIn only for raw type 1..6. These are data requests for an external engine integration, not calls into an event system.
