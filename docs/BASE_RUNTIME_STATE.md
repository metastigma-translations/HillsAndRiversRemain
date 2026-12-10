undefined

## SetBaseUser difference-only notification requests

The MapRouteRuntime projection exposes the pre-owner callbacks as data through `prepareSetBaseUserNotificationRequests`. It returns EventCheck arguments (4,5,newOwner,0) for a real owner change, then an optional PopupSetIn request for raw base types 1..6. Equal owners skip both. The method never invokes UI/event engine functions and never changes the owner; the external integration layer executes EventCheck followed by PopupSetIn before the Cannon cleanup and owner/counter transition.
