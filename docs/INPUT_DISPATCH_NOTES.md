# Native touch, selection, and army-send input path

This note records the UIKit → EAGLView → Manager → Scene::Game input path and the manual army-send decision points. ARMv6 and ARMv7 were compared directly. Keep system touch cancellation separate from the game's explicit provisional-army cancellation routine.

## 1. UIKit callbacks in EAGLView

| Objective-C method | ARMv7 VA | ARMv6 VA | Forwarded Manager method |
|---|---:|---:|---|
| `touchesBegan:withEvent:` | `0x416C` | `0x4A04` | `touchBegin` |
| `touchesEnded:withEvent:` | `0x4264` | `0x4AFC` | `touchEnd` |
| `touchesCancelled:withEvent:` | `0x4350` | `0x4BE8` | `touchCancel` |
| `touchesMoved:withEvent:` | `0x49E8` | `0x53B0` | `touchMove` |

The exact VA for ARMv6 `touchesMoved` is the function start at `0x53B0`; its Manager call is at `0x54CC`.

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
- process 9: `updateGamePlay()`;
- processes 15 and 16: `updateSelectItemBase()`.

The fact that the same touch methods admit process 15 does not make process 15 ordinary troop movement. The process-specific update and the current interaction flags decide which selection operation is active.

The Game gesture methods also honor the Script running guard. Their dialog/script handling is not equivalent to disabling all scene input: the exact process-specific preconditions are checked in the native methods.

## 4. Press and drag behavior

### Begin

In a normal map process, `touchBegin` stores both incoming points in Game touch state and converts a point through `toWorldPoint` for the map-space consumer. If the Sally/manual-send mode and the corresponding gauge-state flags allow it, the method checks whether the touch lies in `touchGaugeRect()`. A hit initializes the gauge interaction state and calls into `touchGauge`.

This is a press/gauge setup. It does not yet commit a route segment or set the outgoing reservation mask; that happens only after a direction is accepted and `SetArmyMove` runs.

### Move

`touchMove` receives the vector of point pairs constructed by EAGLView. In process 9 or 15 it:
- updates the retained touch points;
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

**Important distinction:** UIKit `touchesCancelled` → Manager `touchCancel` → Game `touchCancel` releases Control buttons, clears touch/input flags and calls `childTouchCancel` for processes 9/15. That callback path does not itself call `cancelArmy()`. A system gesture cancellation must not be silently equated with the explicit rollback of the provisional army-send gauge.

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
