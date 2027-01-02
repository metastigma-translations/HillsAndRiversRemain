# Native touch, selection, and army-send input path

This note records the UIKit → EAGLView → Manager → Scene::Game input path and the manual army-send decision points. ARMv6 and ARMv7 were compared directly. Keep system touch cancellation separate from the game's explicit provisional-army cancellation routine.

## 1. UIKit callbacks in EAGLView

| Objective-C method | ARMv7 VA | ARMv6 VA | Forwarded Manager method |
|---|---:|---:|---|
| `touchesBegan:withEvent:` | `0x416C` | `0x4A04` | `touchBegin` |
| `touchesEnded:withEvent:` | `0x4264` | `0x4AFC` | `touchEnd` |
| `touchesCancelled:withEvent:` | `0x4350` | `0x4BE8` | `touchCancel` |
| `touchesMoved:withEvent:` | `0x49E8` | `0x53B0` | `touchMove` |

The exact VA for ARMv6 `touchesMoved` is the function start at `0x5280`; its Manager call is at `0x54CC`.

- `touchesBegan` obtains two `CGPoint` values via Objective-C message sends, updates its view-side touch bookkeeping, and calls `Manager::touchBegin(pointA, pointB, int)`.
- `touchesEnded` obtains the corresponding point pair, calls `Manager::touchEnd(pointA, pointB, int)`, and updates the view-side touch bookkeeping afterwards.
- `touchesMoved` enumerates touch objects, builds a `std::vector<std::pair<CGPoint,CGPoint>>`, and calls `Manager::touchMove(vector const&)`. The Game code consumes the pair elements as two distinct points. Preserve both; do not collapse them to one coordinate.
- `touchesCancelled` calls `Manager::touchCancel()` and then clears the view's touch bookkeeping.

The point-pair values are passed intact through the Manager interface. This trace does not assign a screen/world semantic name to each point beyond what the Game consumers explicitly establish.

## 2. Manager forwards to the current scene

| Method | ARMv7 VA | ARMv6 VA | Scene virtual slot |
|---|---:|---:|---:|
| `Manager::touchBegin` | `0xDF640` | `0xE141C` | vtable +`0x14` |
| `Manager::touchMove` | `0xDF5F0` | `0xE13CC` | vtable +`0x18` |
| `Manager::touchEnd` | `0xDF570` | `0xE134C` | vtable +`0x1C` |
| `Manager::touchCancel` | `0xDF534` | `0xE1310` | vtable +`0x20` |

For begin, move, and end, Manager returns without forwarding when either:
- Manager byte `+0x40` is nonzero (the Manager suspend flag); or
- pending scene-change ID at `Manager +0x11C` is not `-1`.

Otherwise Manager looks up the current scene in its scene map and calls the corresponding virtual slot. The callback arguments are forwarded unchanged.

The cancel method checks the pending scene-change ID at `+0x11C`, but unlike begin/move/end it does **not** test Manager byte `+0x40` before dispatching the current scene's cancel virtual.

## 3. Game accepts map gestures in processes 9 and 15

| Game method | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::touchBegin` | `0x21010` | `0x21DC0` |
| `Scene::Game::touchMove` | `0x20878` | `0x215D8` |
| `Scene::Game::touchEnd` | `0x30564` | `0x3154C` |
| `Scene::Game::touchCancel` | `0x13C10` | `0x14678` |
| `Scene::Game::singleTapEnd` | `0x2FE30` | `0x30DF8` |

For the ordinary map interaction path, the Game methods first require the resource/scene gate `Game +0xABC0 > 15`. When the dialog-touch flag at `Game +0xA87C` is active, begin/move/end are sent to the dialog handlers. Otherwise the map gesture handlers process the gameplay interaction only when the process selector at `Game +0xA844` is 9 or 15; other process values are forwarded to `childTouchBegin/Move/End`.

The process table in [GAME_UPDATE_DISPATCH_NOTES.md](GAME_UPDATE_DISPATCH_NOTES.md) identifies:
- process 9: ordinary `updateGamePlay()` route;
- processes 12–14: `updateItemSelect()`, `updateItemUsed()`, and `updateItemEffect()`; selector 5 calls `updateGamePlay()` before the local item update;
- processes 15 and 16: `updateSelectItemBase()`; selector 5 calls `updateGamePlay()` before the local base-selection update.

The fact that the same touch methods admit process 15 does not make process 15 ordinary troop movement. The process-specific update and the current interaction flags decide which selection operation is active.

The Game gesture methods also honor the Script running guard. Their dialog/script handling is not equivalent to disabling all scene input: the exact process-specific preconditions are checked in the native methods.

## 4. Press and drag behavior

### Begin

In a normal map process, `touchBegin` stores both incoming points in Game touch state and converts a point through `toWorldPoint` for the map-space consumer. When the base-range test succeeds, it initializes the hold-mode selector `Game +0xA6A0 = 0` and hold counter `Game +0xA6A4 = 0`, and saves the press point at `Game +0xA6B8/+0xA6BC`. When manual Sally/send mode and the gauge-state flags allow a press inside `touchGaugeRect()`, it instead sets `Game +0xA6A0 = 1`, also initializes `Game +0xA6A4 = 0`, and saves the gauge point. These are the two starting conditions for the later longTap branch.

This is a press/gauge setup. It does not yet commit a route segment or set the outgoing reservation mask; that happens only after a direction is accepted and `SetArmyMove` runs.

### Move

`touchMove` receives the vector of point pairs constructed by EAGLView. In process 9 or 15, after the dialog/script guards pass, it updates the retained touch points and **unconditionally writes -1 to `Game +0xA6A4` before the normal gesture branches**. Therefore any accepted movement callback cancels the long-press timer; the press must remain stationary for the longTap threshold to expire. This is true in both ARMv6 and ARMv7 (ARMv7 store at `0x20960`; ARMv6 equivalent at `0x216C0`).

After this hold cancellation, the method:
- routes an active send-gauge drag through `touchGauge` when the point is within the native gauge rectangle;
- checks active control buttons and calls `Control::Button::cancel()` if the dragged point leaves the button's range;
- when exactly two point pairs are present and the pinch gate byte `Game +0xA683` is clear, calls the map `pinch` path;
- otherwise reaches the `scroll` path when its map/button/process gates pass.

The vector cardinality is tested as exactly two for that pinch branch. Do not generalize this to an arbitrary multi-touch gesture recognizer.

## 5. Release: arrow direction or destination-base selection

`singleTapEnd(CGPoint const&)` contains the direct manual-send decision when the Sally/manual-send byte `Game +0xA698` is active.

It first lets the WarInfo overlay consume the point when `WarInfo::inTouchRange()` succeeds. Otherwise it resolves the currently selected base from `Game +0xA620` and tests the four native arrow hit regions in this order:

| Arrow test | Direction passed to `troop(int)` |
|---|---:|
| `isTapUpArrow` | 0 |
| `isTapDownArrow` | 1 |
| `isTapLeftArrow` | 2 |
| `isTapRightArrow` | 3 |

The first matching arrow calls `troop(direction)` and returns. These values are the numeric direction slots used by BASE_DATA neighbor links and ARMY_DATA +0x10; they are not compass values inferred from screen orientation.

If no arrow matches, the code checks the base-selection range. While Sally mode remains active it calls `isSelectDestBase(startPoint,endPoint)`, which returns an optional tuple `(Vector2, int, int)`. When the native optional/result gates succeed, the integer at tuple offset +8 is passed to `troop(direction)`. When no valid destination result is available, this branch calls `cancelArmy()`.

This route-selection branch is distinct from the direct four-arrow hit tests. Keep the optional result and the tuple's direction field; do not infer a direction by comparing base indices.

When Sally mode is not active, `singleTapEnd` continues through the normal base-selection/send setup. The manual path obtains `GetFreeArmy()`, tests the `-1` sentinel, and only for a valid slot initializes the provisional ARMY_DATA row and enables the Sally byte. The full row initialization and `IsSallyBase` requirements are in [ARMY_DATA_NOTES.md](ARMY_DATA_NOTES.md).

## 6. troop(direction): the final pre-commit gate

| Method | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::troop(int)` | `0x22E80` | `0x23C84` |
| `Scene::Game::SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` |

`troop(direction)` does not trust the earlier hit test alone. It performs two final gates:

1. Calls `IsTroops(sourceBase = Game +0xA620, activeState = Game +0xA7E8, direction, 0)`.
2. Reads the pending send amount at `BASE_DATA[source] +0xA0 + 4*activeState` and requires it to be strictly positive.

If either gate fails, it plays sound effect 12 and returns without committing a movement segment.

On success:
- For source base type 5, it first calls the separate tutorial helper `sendStartArmyMove`.
- It calls `SetArmyMove(Game +0xABB8, direction, true)`.
- It clears `Game +0xA698` after the move setup.
- A later type-2 tutorial-status check is separate from route creation.

`SetArmyMove(..., true)` stores the numeric direction and neighbor destination in ARMY_DATA, initializes route progress, sets the owner bit in the source direction reservation mask, performs the associated EventCheck, subtracts the committed amount from the source dispatch pool, and clears the pending-send gauge. Full segment layout and movement lifecycle are in [ARMY_DATA_NOTES.md](ARMY_DATA_NOTES.md).

## 7. cancelArmy() is a game-level rollback, not a UIKit cancel callback

| Method | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::cancelArmy()` | `0x1850C` | `0x19114` |

The explicit `cancelArmy()` routine performs a rollback of the currently prepared send:

1. Uses `Game +0xA620` for the selected base and `Game +0xA7E8` for the active state.
2. Copies the dispatch-pool integer `BASE_DATA +0x8C + 4*state` back into the corresponding soldier-count slot `BASE_DATA +0x08 + 4*state`.
3. Sets the corresponding pending-send amount at `BASE_DATA +0xA0 + 4*state` to zero.
4. Calls `ArmyInit(Game +0xABB8)` to free/reset the provisional army's active fields.
5. Clears the Sally/manual-send byte `Game +0xA698`.
6. Calls `updateSortedArmyData()`.

For game mode 5 it also calls `sendDisposeArmy`; mode 2 has additional mode-specific cleanup. The main soldier/dispatch/gauge/ArmyInit/Sally sequence is the same in ARMv6 and ARMv7.

`ArmyInit` is a partial reset and does not clear the scalar `Game +0xABB8`; the index can remain stale after the Sally byte is cleared. This does not leave Sally mode active, because `IsSallyBase` also requires the mode byte and selected-base/team conditions.

**Important distinction:** UIKit `touchesCancelled` → Manager `touchCancel` → Game `touchCancel` releases the two top-level Control buttons and clears transient touch/pinch/hold/tap flags. It then reads `Game +0xA844`: for process 9 or 15 it returns immediately; for every other process it dispatches to `childTouchCancel()`. Thus the child-cancel virtual is **not** called for the two direct map processes. In particular, this handler does not clear the Sally/manual-send flag `Game +0xA698`, does not free the provisional army at `Game +0xABB8`, and does not restore the dispatch pool or zero the pending-send gauge. It does not call `cancelArmy()`. A system gesture cancellation must not be silently equated with the explicit rollback of the provisional army-send gauge; the Sally/manual-send state can remain active after the UI touch stream is canceled.

## 8. Confirmed cross-slice invariants and remaining limits

ARMv6 and ARMv7 agree on:
- Manager vtable slots +0x14/+0x18/+0x1C/+0x20 and the pending-scene/suspend forwarding guards;
- accepted Game processes 9 and 15 for this map-touch path;
- Sally flag `+0xA698`, selected source `+0xA620`, active state `+0xA7E8`, arrow order/direction values, optional destination tuple direction, and `troop` rechecks;
- `troop`'s positive pending-gauge check and its `SetArmyMove(..., true)` handoff;
- `cancelArmy` soldier restoration, pending-gauge reset, ArmyInit, Sally-byte clear, and sorted-army refresh.

Not yet established by this trace:
- the complete semantic meaning and coordinate-space orientation of both CGPoint values at every UIKit callback;
- exact touch event ordering/frequency on-device;
- all process-specific UI targets handled through `childTouchBegin/Move/End/Cancel`;
- the full tap/long-tap/double-tap timing semantics and all alternate route-selection cases.

Keep those as open questions rather than filling them with generic touch-control assumptions.

## 9. Tap, double-tap, and long-press counters

The Game does not use a fixed “eight frames” double-tap constant. It measures the current Manager update rate and derives the threshold from that measurement.

### Manager::updateFps() and getDoubleTapDuration()

| Method | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Manager::updateFps()` | `0xDEC9C` | `0xE0A64` |
| `Scene::Game::getDoubleTapDuration() const` | `0x13E1C` | `0x14888` |

`Manager::updateFps()` calls `CFAbsoluteTimeGetCurrent()` and increments `Manager +0x134` once per call. It compares current time with the prior timestamp at `Manager +0x12C/+0x130`. The elapsed interval in seconds is stored as float at `Manager +0x13C`.

- While elapsed time is less than 1.0 second, it returns and keeps accumulating update calls.
- At or beyond 1.0 second, it saves the new timestamp, resets the call counter at +0x134, divides the accumulated call count by elapsed seconds, clamps the result to at least 1.0, and stores the measured updates-per-second value at `Manager +0x138`.

`getDoubleTapDuration()` loads that float and computes:

```
doubleTapDuration = Manager[+0x138] * 8 / 30
```

The VFP operations in ARMv7 implement division by 30 followed by multiplication by 8. ARMv6 contains the equivalent VFP instruction words and the same constants. Therefore the threshold is scaled to the measured Manager update rate. It is not a fixed count of eight callbacks and it is not itself a wall-clock timer. Callback scheduling can vary, and the Manager FPS estimate is refreshed on an elapsed-time window; do not state an exact real-time delay from this formula alone.

### Process 9: deferred single tap, double tap, and long press

In `updateGamePlay()` (ARMv7 `0x30B2C`, ARMv6 `0x31B5C`), two separate counters are advanced:

- `Game +0xA6A4`: long-press counter. If nonnegative, it increments on each reached GamePlay update. The threshold is 2 when `Game +0xA6A0 != 0`, otherwise 5. The comparison is strict: the counter must become **greater** than the threshold. On reaching it, the code sets +0xA6A4 to -1, sets byte `Game +0xA6B4 = 1`, and calls `longTap()`. The relevant `touchBegin` branches initialize +0xA6A4 to zero. Starting from that value, the trigger occurs on the third qualifying update when +0xA6A0 is nonzero, or the sixth when it is zero—but only while no accepted `touchMove` has reset the counter to -1. A moving finger therefore cancels the long-press trigger even if the drag is still within the gauge rectangle; the drag may continue through `touchGauge` separately.
- `Game +0xA6A8`: pending-tap counter. If nonnegative, it increments each GamePlay update and is compared as a float with `getDoubleTapDuration()`. When it becomes strictly greater than the threshold, the code resets it to -1 and calls `singleTapEnd(storedPoint)` with the saved point at `Game +0xA628/+0xA62C`.

On release in `touchEnd()`:

1. `Game +0xA6A4` is set to -1, ending the hold-counter path.
2. If the long-tap marker byte `Game +0xA6B4` is set, the touch-end path clears/suppresses that marker and does not enqueue a normal tap.
3. If manual Sally/send mode `Game +0xA698` is active, it cancels the pending tap counter and calls `singleTapEnd(point)` immediately. The arrow/destination routing described in section 5 therefore does not wait for the double-tap timeout.
4. Otherwise, when there is no pending tap (`Game +0xA6A8 < 0`), release starts one by setting the counter to zero. If a pending tap already exists and its counter is still strictly below the adaptive threshold, the second release resets the counter to -1 and calls `doubleTapEnd(point)`.
5. `doubleTapEnd()` converts the tapped point through `toWorldPoint()` and passes it to `startZoom()`. This is the double-tap map-zoom path, not army dispatch.

A normal single tap is intentionally deferred until the pending counter expires in the process update. A second release before expiration takes the double-tap path. Do not equate this timeout with long-press: they use separate Game fields and separate handlers.

### What longTap() actually does

`longTap()` (ARMv7 `0x2A610`, ARMv6 `0x2B514`) has two native branches selected by `Game +0xA6A0`:

- When +0xA6A0 is zero, it converts the stored point at `Game +0xA6B8` to a BASE_DATA candidate via `getBaseIndex()`, then scans the 100 base records. A candidate must be occupied, match the stored base-grid X/Y coordinates at BASE_DATA +0x7C/+0x80, and have owner state equal to the current active state at `Game +0xA7E8`. It selects the matching owned base as the state's `headBaseIndex` (STATE_DATA +0x04), except when the same base is already the head or Field HQ target; those already-selected cases play the rejection sound. The successful path calls `sendHeadBase()`; mode 2 additionally checks the corresponding tutorial status.
- When +0xA6A0 is 1, it is the gauge/manual-send long-hold branch. The method clears the long-press counter and calls `touchGauge(storedPoint)`; it does not run the head-base selection loop.

The +0xA6B4 marker set by updateGamePlay is the reason release after an already-triggered longTap does not also submit an ordinary single tap.

### The same adaptive pending-tap counter is reused by other processes

The +0xA6A8 counter and `getDoubleTapDuration()` are also used outside process 9:

| Update routine | ARMv7 VA | ARMv6 VA | Action when counter exceeds the threshold |
|---|---:|---:|---|
| `updateBaseSelect()` — process 6 | `0x2DE50` | `0x2EDF4` | Reset +0xA6A8, call `singleTapEndSelectHeadBase(storedPoint)`, then update zoom |
| `updateSelectItemBase()` — processes 15/16 | `0x30EC0` | `0x31F30` | If process is 16, call `singleTapEndSelectItemBase(storedPoint)`; otherwise call `singleTapEnd(storedPoint)`; then update zoom |

In process 6, the deferred single action is selection/confirmation of a head base, not the GamePlay single-tap handler. In process 16, the deferred action selects an item target. The process selector therefore determines what the same stored point and timeout mean.

### Cross-slice agreement and limits

ARMv6 and ARMv7 agree on:
- Manager +0x134 call accumulation, timestamp at +0x12C/+0x130, elapsed-time gate, and measured-rate output at +0x138;
- the `FPS * 8 / 30` double-tap duration formula;
- distinct long-hold (+0xA6A4) and pending tap (+0xA6A8) counters;
- the strict greater-than comparisons and process-specific expiry handlers;
- longTap's head-base and gauge branches, and doubleTapEnd's `toWorldPoint → startZoom` path.

The exact UIKit cadence, the point-pair meanings, and timing under application suspension/background transitions are not established by this code trace. Treat the counters as process-update state and the Manager value as a measured rate, not as a guaranteed device refresh rate.

## 10. Process-specific child-control dispatch

The four `childTouch*` methods are separate switch dispatchers over `Game +0xA844`. They share the same process selector but **not** one common process-to-control table. ARMv6 and ARMv7 have the same routes.

| Child method | ARMv7 VA | ARMv6 VA | Generic child virtual slot |
|---|---:|---:|---:|
| `childTouchBegin(CGPoint,CGPoint,int)` | `0x14484` | `0x14F1C` | +`0x14` |
| `childTouchMove(vector<pair<CGPoint,CGPoint>> const&)` | `0x142EC` | `0x14D80` | +`0x18` |
| `childTouchEnd(CGPoint,CGPoint,int)` | `0x15540` | `0x16034` | +`0x1C` |
| `childTouchCancel()` | `0x13AF0` | `0x14554` | +`0x20` |

For begin, move, and end, the parent `Game::touch*` methods route process 9/15 through the direct map interaction path and all other process values through the corresponding `childTouch*` method. Cancel is distinct: `Game::touchCancel` returns after transient cleanup for 9/15 and invokes `childTouchCancel` only for other process values.

### The raw child offsets now have constructor-confirmed types

The `Scene::Game::Game()` constructor builds these subobjects at the exact offsets used by the child dispatchers. The constructor call addresses below are ARMv7:

| Game-relative subobject | Native class | Constructor call |
|---:|---|---:|
| +`0x0B50` | `Scene::IntroductionText` | `0x324A0` |
| +`0x0F38` | `Scene::ItemSelect` | `0x32530` |
| +`0x10E0` | `Scene::ItemUsed` | `0x32554` |
| +`0x1700` | `Scene::Menu` | `0x325D8` |
| +`0x24DC` | `Scene::Result` | `0x325FC` |
| +`0x3184` | `Scene::GameOver` | `0x3261C` |
| +`0x37BC` | `Scene::BaseSelectInfo` | `0x3263C` |
| +`0x3878` | `Scene::Ending` | `0x3267C` |
| +`0x3B2C` | `Scene::Congraturation` | `0x3269C` |
| +`0x4370` | `MapView` | `0x326F4` |

These are constructor-confirmed subobject addresses, not labels inferred from nearby process numbers. The previous raw-offset list's `Game +0x390C` was not supported by the constructor or by the four child switch bodies and is removed. The actual congratulation object is at `Game +0x3B2C`, not +0x390C.

### Per-phase process routes

The tables below list only cases with a concrete child target/action. An unlisted case either returns without a child call or takes the switch's null-target/assertion path; it must not be assigned a guessed control.

| Process | Begin | Move | End | Cancel |
|---:|---|---|---|---|
| 0 | `IntroductionText` (+`0x0B50`) | `IntroductionText` (+`0x0B50`) | `IntroductionText` (+`0x0B50`) | `IntroductionText` (+`0x0B50`) |
| 4 | `MapView::touchBegin` (+`0x4370`) | `MapView::touchMove` (+`0x4370`) | `MapView::touchEnd` (+`0x4370`) | `MapView::touchCancel` (+`0x4370`) |
| 5 | `BaseSelectInfo` (+`0x37BC`) | `BaseSelectInfo` (+`0x37BC`) | `BaseSelectInfo` (+`0x37BC`) | `BaseSelectInfo` (+`0x37BC`) |
| 6 | Stores the two points in `Game +0xA628/+0xA62C` | `touchMoveSelectHeadBase` | `touchEndSelectHeadBase` | no child route |
| 12 | `ItemSelect` (+`0x0F38`) | `ItemSelect` (+`0x0F38`) | `ItemSelect` (+`0x0F38`) | `ItemSelect` (+`0x0F38`) |
| 13 | `ItemUsed` (+`0x10E0`) | `ItemUsed` (+`0x10E0`) | `ItemUsed` (+`0x10E0`) | `ItemUsed` (+`0x10E0`) |
| 16 | `touchBeginSelectItemBase` | `touchMoveSelectItemBase` | `touchEndSelectItemBase` | no child route |
| 17 | `Menu` (+`0x1700`) | `Menu` (+`0x1700`) | `Menu` (+`0x1700`) | `Menu` (+`0x1700`) |
| 18 | `Result` (+`0x24DC`) | `Result` (+`0x24DC`) | `Result` (+`0x24DC`) | `Result` (+`0x24DC`) |
| 19 | `GameOver` (+`0x3184`) | `GameOver` (+`0x3184`) | `GameOver` (+`0x3184`) | `GameOver` (+`0x3184`) |
| 20 | `Ending` (+`0x3878`) | `Ending` (+`0x3878`) | `Ending` (+`0x3878`) | `Ending` (+`0x3878`) |
| 21 | `Congraturation` (+`0x3B2C`) | `Congraturation` (+`0x3B2C`) | `Congraturation` (+`0x3B2C`) | `Congraturation` (+`0x3B2C`) |

The generic-object cases invoke the event-phase virtual slot shown in the first table. The special cases are direct method calls or point stores, not generic virtual dispatch.

### Consequences for processes 6, 9, 15, and 16

- **Process 6 (head-base selection):** Begin records the point pair at +0xA628/+0xA62C; Move and End use dedicated head-base handlers; Cancel has no child route. This aligns with `updateBaseSelect()` and the separate deferred head-base action.
- **Process 9 (GamePlay):** the parent handles map gestures directly. It does not enter the child dispatch path for the normal callback route.
- **Process 15 (item-base selection):** the parent normally handles the map gesture directly; it has no special child target in these switches.
- **Process 16 (item-base selection):** Begin/Move/End each use their dedicated `touch*SelectItemBase` handler; Cancel has no child route.

The child-cancel switch has null-target cases for processes 9, 10 and 15. The parent `Game::touchCancel` filters 9/15 before entering the child switch, so those two null cases are not reached through the ordinary UIKit cancellation route. The separate process-10 null case is not explained by this call-path trace; do not invent a control object for it.

The raw-object identities and phase routes are now resolved for these constructor-created children. The exact visual contents and all internal behavior of each child class remain the responsibility of those classes' own update/draw/input methods; do not infer them from the dispatch table alone.

## 11. What the two CGPoint values actually are

The selector references in the executable resolve the point pair; this is no longer an assumption based on the UIKit API names.

| Selector | ARMv7 objc_selrefs | ARMv6 objc_selrefs |
|---|---:|---:|
| locationInView: | 0x1004A0 | 0x1024A0 |
| previousLocationInView: | 0x10049C | 0x10249C |
| anyObject | 0x1004A4 | 0x1024A4 |
| allTouches | 0x1004A8 | 0x1024A8 |

Both coordinate selectors are sent with the EAGLView object as their inView: argument, so the raw values are **EAGLView-local coordinates**. They have not yet been converted to the map/world coordinate system. Scene consumers may later call toWorldPoint(); do not interpret the raw UIKit points as world coordinates or apply a second view transform.

### Began

touchesBegan:withEvent: calls allTouches on the event, then anyObject on that collection to obtain one UITouch. It queries both:

1. locationInView:self — current point;
2. previousLocationInView:self — previous point.

It forwards the pair to Manager::touchBegin in that order: first current, second previous. The point pair is passed along with the EAGLView's associated integer bookkeeping value. ARMv6 and ARMv7 use the same selector order and the same outgoing argument order.

### Moved

touchesMoved:withEvent: obtains allTouches and enumerates the set. For each enumerated UITouch it queries the same two selectors in the same order:

- first selector: locationInView:self;
- second selector: previousLocationInView:self.

It constructs one std::pair<CGPoint,CGPoint> per touch, with:
- pair.first = current location;
- pair.second = previous location.

The vector therefore carries per-touch current/previous pairs. Its size is the number of enumerated touches; the Game's pinch branch separately tests for exactly two pairs. Manager::touchMove forwards the vector reference to the current scene without reordering or converting its point values.

The Game consumer confirms the ordering: Game::touchMove reads the first pair's first CGPoint for the immediate gauge/button hit tests. In the one-touch scroll branch it passes the first pair's first and second CGPoint addresses, in that order, to Game::scroll. That routine subtracts the two point values to derive a map-scroll delta. In the two-pair pinch branch, Game::pinch receives the two complete pairs; it transforms each pair's first (current position) to world coordinates and passes both pairs to pinchZoom. This is consistent with the UIKit selector order and proves that pair.first is not the previous point.

### Ended

touchesEnded:withEvent: also obtains one UITouch from allTouches via anyObject. It queries locationInView:self and then previousLocationInView:self. However, the call-argument setup for Manager::touchEnd(CGPoint,CGPoint,int) forwards the **current location in both CGPoint argument slots**. The second UIKit result (previous location) is written to a separate local result buffer but is not read by the outgoing argument setup in the retained method body.

This is an observed difference from Began and Moved. Do not silently document Ended as forwarding the current/previous pair: the inspected native caller duplicates the current point in the two Manager CGPoint arguments. Both ARM slices use this same outgoing value arrangement.

### Cancelled

touchesCancelled:withEvent: sends no CGPoint values. It calls Manager::touchCancel() and clears the view's active touch bookkeeping.

### Architecture comparison and limits

ARMv6 and ARMv7 agree on the four selector references (the ARMv6 addresses are the corresponding ARMv7 addresses +0x2000), Began's current/previous ordering, Moved's per-touch pair ordering, and Ended's duplicate-current Manager arguments.

This resolves the semantic identity and ordering of the two CGPoint values. It does not establish a universal top-left/bottom-left origin convention, device pixel scaling, or a fixed callback interval. Those depend on the view/device coordinate conventions and runtime callback behavior, which are outside this binary-only argument trace.


## Sally lifecycle cross-reference

The complete ARMv6/ARMv7 lifecycle audit is in [GAME_SALLY_MODE_LIFECYCLE_AUDIT.md](GAME_SALLY_MODE_LIFECYCLE_AUDIT.md). In particular, do not treat UIKit `touchCancel` as the explicit game-level `cancelArmy()` rollback: map processes 9 and 15 return without restoring the dispatch pool, zeroing the pending send, freeing the provisional army or clearing `Game +0xA698`.


## Touch-gauge state cross-reference

The gauge drag / longTapGauge routing state is now separately documented in [GAME_TOUCH_GAUGE_STATE_NOTES.md](GAME_TOUCH_GAUGE_STATE_NOTES.md). Keep this note's UIKit point-pair and process-dispatch findings separate from the Game-local `+0xA61C/+0xA6AC/+0xA6C8` state machine; do not re-derive those fields from the UIKit forwarding layer.


## Gauge animation state cross-reference

`Game +0xA6CC/+0xA6D0` are documented in [GAME_TOUCH_GAUGE_STATE_NOTES.md](GAME_TOUCH_GAUGE_STATE_NOTES.md), section 8. The fields drive a paired gauge-frame / active-Sally character-count animation; they are not UIKit touch coordinates or input-state flags. Preserve the separation between UIKit forwarding and the Game-local animation phase.


## Repeat multiplier state cross-reference

`Game +0xA6B0` is consumed by `Scene::Game::longTapGauge()` as the raw multiplier in the repeat troop increment formula. The two architecture-specific reads and the exact formula/provenance gap are in [GAME_TOUCH_GAUGE_STATE_NOTES.md](GAME_TOUCH_GAUGE_STATE_NOTES.md), section 9. The UIKit forwarding layer does not supply or derive this value.


## Map zoom and pinch cross-reference

The exact two-touch pinch gate, quadrant test, scale formula, midpoint anchor, double-tap zoom animation, camera-anchor fields and scroll bounds are documented in [GAME_MAP_ZOOM_PINCH_NOTES.md](GAME_MAP_ZOOM_PINCH_NOTES.md). This supplements the UIKit point-pair evidence above; it does not duplicate or replace that input-path trace.


## Camera coordinate transform cross-reference

The exact camera mapping from EAGLView-local points through `toWorldPoint()` / `toLocalPoint()`, pinch focus, `worldToViewPos()`, normalized scroll, and scroll bounds is documented in [GAME_MAP_ZOOM_PINCH_NOTES.md](GAME_MAP_ZOOM_PINCH_NOTES.md), sections 6–7. The two point transforms are intentionally not treated as algebraic inverses. The remaining unknown is the BSS-backed `Scene::Matrix` record population and its four backing tables.

## Input callbacks are not GamePlay pulses — some actions commit synchronously — 2026-12-13

The UIKit → EAGLView → Manager → active-scene route is distinct from the EAGLView timer/update route. The four UIKit touch wrappers forward to Manager's scene virtual slots, then to the current process-specific Game/child handlers. **No direct call to `Game::updateGamePlay()` or `TurnEndFunc()` is present in the mapped UIKit wrappers, Manager touch-forwarders, or the Game `touchBegin/Move/End/Cancel` dispatch path.** That negative direct-call census does not mean every input effect is deferred.

In particular, when a `touchEnd` callback reaches Game process 9 or 15 and the Sally/manual-send byte `Game +0xA698` is active, `Game::touchEnd()` synchronously:
1. sets the long-press counter `Game +0xA6A4` to -1 (ARMv7 `0x309EC`; ARMv6 `0x319D4`);
2. clears the pending-tap counter `Game +0xA6A8` to -1 (ARMv7 `0x30A20`; ARMv6 `0x31A08`);
3. calls `singleTapEnd(point)` directly before returning (ARMv7 call `0x30A34`; ARMv6 `0x31A1C`).

`singleTapEnd()` then performs the Sally arrow/destination selection synchronously. An accepted arrow hit or valid destination tuple calls `troop(direction)` (arrow-route call ARMv7 `0x30040` / ARMv6 `0x31008`; destination-tuple call ARMv7 `0x30104` / ARMv6 `0x310CC`). `troop()` rechecks `IsTroops(source=A620, active=A7E8, direction, 0)` and requires a strictly positive `BASE_DATA +0xA0 + 4*activeState` pending amount. Only when both gates pass does it commit the route immediately via `SetArmyMove(Game +0xABB8, direction, true)` (ARMv7 call `0x22F30`; ARMv6 `0x23D34`) and clear byte `Game +0xA698` after the call (ARMv7 store `0x22F3C`; ARMv6 `0x23D44`). An invalid destination result instead calls `cancelArmy()` in the same input callback. These are synchronous gameplay commands/state commits; they are **not** a `GamePlay` or `TurnEndFunc` invocation and do not advance `Game +0xA744` through that method.

The ordinary non-Sally tap path is different: `touchEnd()` starts or updates the pending tap counter `+0xA6A8`; a normal single tap is later delivered as `singleTapEnd(storedPoint)` when an admitted update expires that counter (ARMv7 call `0x30BF4`; ARMv6 `0x31C24`). A second release before the adaptive threshold takes the `doubleTapEnd()` / zoom path instead. Long-press also uses `+0xA6A4` and is advanced from GamePlay updates; an accepted touchMove can reset that counter synchronously. The detailed counter/gesture rules remain in sections 4–5 and 9 above.

Thus the correct boundary is: **touch callbacks do not directly pulse GamePlay/TurnEndFunc, but may synchronously perform input-driven gameplay actions such as committing a Sally army; other tap/long-press work may be deferred to a later admitted GamePlay update.** Manager's `+0x40`/pending-scene guards and GameScene's process/dialog/Script gates still govern the independent timer callback path. No deterministic ordering between OS touch delivery and timer callbacks, and no on-device touch frequency/interleaving, is established by this static disassembly. See `GAME_UPDATE_DISPATCH_NOTES.md`, sections 11–13.

## Game-local RNG consequence of synchronous Sally input — 2026-12-13

The synchronous manual-send path is now cross-checked against the 20 Game-local RNG call sites in \`BATTLE_RNG_STREAM_NOTES.md\`, section 12. ARMv6 and ARMv7 both follow \`touchEnd → singleTapEnd → troop → IsTroops → SetArmyMove\` for an accepted Sally route, or \`singleTapEnd → cancelArmy\` for an invalid destination. Neither action path nor its inspected direct callees reaches a Game-local \`Common::Random::operator()(int)\` call site.

\`SetArmyMove\` does call \`Game::EventCheck\`, but the wrapper delegates to \`Script::EventCheck\`; a matched event tail-branches to \`ReserveScript\` and is queued. It does not call \`ScriptFunc/EventCtrl\` synchronously. Later Script processing is on the separate update path and uses the Script-owned RNG object, not the Game-local object.

This is a static direct-call/direct-callee result, not a runtime timing result. It closes the current input-to-Game-RNG census; it does not establish subsequent update draws, device touch/timer interleaving, callback frequency, or native RNG seed/state.

## SDL process15 adaptive deferred-tap checkpoint — 2026-12-31

The host now represents the native Game +0xA6A8 counter using the preceding Manager +0x138 FPS sample. NativeDeferredMapTap::updateOneNativeTick() increments exactly once per admitted process15 update and dispatches the stored point only when the incremented counter is strictly greater than FPS * 8 / 30. A second release is classified as a double tap only while the existing counter is strictly below that threshold; equality is not a double tap. Both comparison boundaries and 60/30/1 FPS examples are covered by native regression tests.

The process15 acknowledgement mouse_button_up / touch_up is consumed by the still-visible TextWindow branch and never reaches the newly armed map-tap collector. Only a later, separate release is considered. A double tap starts the native zoom cursor: direction is -1 when scale >0.75, otherwise +1; each eligible process update changes scale by 0.1 and clamps at 0.5/1.0. NativeMapViewZoomCursor uses the exact StageMatrix/StageSize-backed nativeWorldToMapViewPosition() transform, stores the current-scroll-minus-focus-view anchor equivalent to Game +0xAB84/+0xAB88, recalculates normalized Game +0xA648/+0xA64C on every zoom step, and applies the four native setScrollLimit()/limitScroll() outputs (A668/A66C/A670/A674) after the anchor operation. The inverse native transform then updates the SDL graph camera center. The auxiliary +0xA658..+0xA664 Game fields are not yet exposed as a complete state projection.

When the adaptive single tap expires, process15 returns to process9 and sends the stored point through ordinary source selection: an accepted owned source calls beginManualArmySend(); while Sally is active, tapping a connected destination base immediately commits the native troop(direction) runtime operation, and an invalid destination rolls back through cancelManualArmySend(). Enter remains available as a keyboard playtest fallback. This is not yet a full implementation of WarInfo::inTouchRange(), the four native arrow hit regions, or isSelectDestBase()'s optional direction tuple.

A lost-focus/touch-cancel event re-arms the process15 deferred-tap window and discards only the transient point/counter. It does not call cancelManualArmySend(), clear the Sally flag, or free the provisional army. This matches the documented Game::touchCancel distinction from explicit cancelArmy().

Ordinary process9 map taps now use the same release-to-pointer gesture owner and the Manager-FPS adaptive counter. A tap without movement is dispatched only after expiry; a second release below threshold starts the zoom cursor. Mouse/touch movement instead updates native normalized scroll by delta/200 and applies the same StageMatrix scroll clamp before the SDL camera is moved. Once Sally is active, release is synchronous and connected destination taps commit troop(direction) immediately. A drag suppresses tap dispatch. This path remains single-pointer; long-press/touchGauge and pinch are still not ported.
