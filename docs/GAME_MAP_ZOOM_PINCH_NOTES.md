# Native map zoom and two-finger pinch

Last updated: 2026-12-11

## Evidence and scope

ARMv6 and ARMv7 code from the supplied universal Mach-O was compared directly. This note covers the two-finger pinch scale calculation, its immediate camera-anchor update, the distinct double-tap zoom animation, and the camera-scroll state that both paths share. It does not duplicate the UIKit current/previous CGPoint construction documented in `INPUT_DISPATCH_NOTES.md`.

**Confirmed in both slices:** `pinchZoom`, `Game::pinch`, `doubleTapEnd`, `startZoom`, `updateZoom`, `zoom`, `scroll`, `limitScroll`, and `GameSceneInit` behavior below. The exact world/map/view coordinate transform assembled by `worldToViewPos`, `toWorldPoint`, and `toLocalPoint` is only partially decoded; it is the next research boundary.

## 1. Two-finger admission and pinch scale

`Game::touchMove()` enters the pinch path only when the incoming vector contains exactly two `pair<CGPoint,CGPoint>` entries and the pinch gate byte `Game +0xA683` is zero. This condition is in addition to the shared process/dialog/Script gates in `INPUT_DISPATCH_NOTES.md`. The two pair entries are passed to `Game::pinch()` without being flattened into a single position.

`Scene::pinchZoom(oldScale, pair1, pair2)` first determines a movement quadrant independently for each touch. For each pair it computes the movement vector `delta = current - previous` and maps its signs as follows:

| `delta.x` | `delta.y` | Quadrant id |
|---|---|---:|
| positive | zero or negative | 0 |
| positive | positive | 1 |
| zero or negative | positive | 2 |
| zero or negative | zero or negative | 3 |

If both touches map to the same quadrant, the function returns `oldScale` unchanged. The native pinch-scale calculation is only performed when the two movement-quadrant IDs differ.

For the calculation branch, define the separation between the two fingers at the current and previous sample:

```text
currentDistance = sqrt((p1.current.x - p2.current.x)^2
                     + (p1.current.y - p2.current.y)^2)
previousDistance = sqrt((p1.previous.x - p2.previous.x)^2
                      + (p1.previous.y - p2.previous.y)^2)
candidate = oldScale + (currentDistance - previousDistance) / 500.0
newScale = clamp(candidate, 0.5, 1.0)
```

This is a **change in inter-finger separation**, not the absolute finger distance divided by 500. Positive separation change increases scale; negative change decreases it. Both slices use the same divisor `500.0` and the same inclusive scale limits `0.5` and `1.0`.

Paired addresses:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::pinchZoom()` | `0x13F0C–0x1406C` | `0x14990–0x14ADC` |
| First-touch movement-quadrant selection | `0x13F4C–0x13F98` | `0x149C0–0x14A18` |
| Second-touch movement-quadrant selection and equality gate | `0x13FA0–0x13FF0` | `0x14A28–0x14A70` |
| Current/previous separation, square roots, delta, `/500`, add, clamp | `0x13FF4–0x14058` | `0x14A74–0x14ACC` |
| Divisor literal `500.0` | `0x1406C` | `0x14ADC` |
| Clamp constants `0.5` / `1.0` | VFP immediates | `0x14AE0` / `0x14AE4` |

## 2. `Game::pinch()` applies the scale immediately and keeps the midpoint anchored

`Game::pinch(pair1,pair2)` reads the current scale from `Game +0xA644` and passes it with both pairs to `Scene::pinchZoom()`.

It then performs touch-state cleanup: `Game +0xA6A4 = -1` (cancel the hold counter) and byte `Game +0xA6B4 = 0` (clear the long-tap marker).

When byte `Game +0xA638` is nonzero, the function clears that byte and calculates a world-space midpoint from the **current** point in each pair:

```text
w1 = toWorldPoint(pair1.current)
w2 = toWorldPoint(pair2.current)
focus = (w1 + w2) / 2
Game +0xA63C = focus
```

It calls `worldToViewPos(newScale, focus)`, then stores the difference between the current scroll position and that focus's view position in the two camera-anchor words:

```text
Game +0xAB84 = Game +0xA648 - focusView.x
Game +0xAB88 = Game +0xA64C - focusView.y
```

The offset pair is `+0xAB84/+0xAB88` (not `+0xABC4/+0xABC8`). The paired ARM address calculations resolve to `Game +0xAAC0 + 0xC4` and `Game +0xAAC0 + 0xC8` respectively. The same fields are consumed by `Game::zoom()` and `startZoom()`.

Finally, pinch calls `Game::zoom(newScale)` immediately and writes byte `Game +0xA681 = 1`. There is no `startZoom()` interpolation on this two-finger path: scale changes in this call. When `+0xA638` is zero, the midpoint/anchor setup is skipped, but `zoom(newScale)` and the final `+0xA681` store still occur.

Paired entries: `Game::pinch()` ARMv7 `0x14070–0x141AC`; ARMv6 `0x14AE8–0x14C24`. The `touchMove()` exact-two-pair dispatch is ARMv7 `0x141B0–0x141E8` and ARMv6 `0x14C34–0x14C6C`.

## 3. Double-tap starts a separate zoom animation

`doubleTapEnd(point)` converts the EAGLView-local point with `toWorldPoint()` and passes that world focus to `startZoom()`. The double-tap path is distinct from the two-finger scale calculation.

`startZoom(focus)`:

1. Returns without starting another zoom if byte `Game +0xA682` is already nonzero.
2. Sets `Game +0xA682 = 1`.
3. Reads the current scale `Game +0xA644`. If the scale is greater than `0.75`, stores direction `Game +0xA68C = -1`; otherwise it stores `+1`.
4. Copies the supplied world point to `Game +0xA63C`.
5. Calls `worldToViewPos(currentScale, focus)` and sets `+0xAB84/+0xAB88` to current scroll minus that focus's view position.

The threshold `0.75` chooses the target direction: zoom down toward `0.5` when already above the threshold, otherwise zoom up toward `1.0`.

`updateZoom()` runs only while `Game +0xA682` is nonzero. On each call it computes:

```text
candidate = currentScale + direction * 0.1
scale = clamp(candidate, 0.5, 1.0)
```

It calls `zoom(scale)`. At the lower endpoint, direction `-1` stores exactly `0.5` and writes `Game +0xA688 = 1`; at the upper endpoint, direction `+1` stores exactly `1.0` and writes `Game +0xA688 = 0`. On either endpoint it clears byte `Game +0xA682 = 0`. Non-terminal calls leave the animation active.

`updateZoom()` is reached from three independent Game process routines:

| Caller context | ARMv7 call | ARMv6 call |
|---|---:|---:|
| `updateBaseSelect()` after deferred head-base action | `0x2DEE8` | `0x2EE8C` |
| `updateGamePlay()` | `0x30C00` | `0x31C30` |
| `updateSelectItemBase()` after its deferred selection action | `0x30FA0` | `0x32010` |

Thus this animation advances on the appropriate Game process-update passes; the binary does not establish a wall-clock duration for each `0.1` step.

Paired entries: `doubleTapEnd()` ARMv7 `0x13A54–0x13A84`, ARMv6 `0x144B8–0x144E8`; `startZoom()` ARMv7 `0xF540–0xF604`, ARMv6 `0xFF00–0xFFC4`; `updateZoom()` ARMv7 `0xF44C–0xF534`, ARMv6 `0xFDF8–0xFEE0`.

## 4. Shared camera application and scroll limits

`Game::zoom(scale)` calls `worldToViewPos(scale, Game +0xA63C)`, adds the result to the stored anchor pair `+0xAB84/+0xAB88`, and writes the new camera scroll position to `Game +0xA648/+0xA64C`. It then calls `setScrollLimit(scale)`, calls `limitScroll()`, and finally stores the new scale in `Game +0xA644`.

`limitScroll()` clamps the two scroll coordinates independently:

- X: `Game +0xA648` between `Game +0xA668` and `Game +0xA670`;
- Y: `Game +0xA64C` between `Game +0xA66C` and `Game +0xA674`.

`setScrollLimit(scale)` recomputes the bound fields in `Game +0xA658..+0xA674` from the current stage/map and scale. The full projection formula is not inferred from the bounds alone.

`Game::scroll(current,previous)` applies the pair's point difference scaled by the native divisor `200.0` to `Game +0xA648/+0xA64C`, then calls `limitScroll()`. Its return value reports whether either resulting coordinate actually changed after clamping. This is the ordinary one-touch pan path, not pinch scaling.

Function entries:

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::zoom(float)` | `0xF3B4` | `0xFD60` |
| `Game::setScrollLimit(float)` | `0xF1B0` | `0xFB5C` |
| `Game::limitScroll()` | `0xE8A4` | `0xF220` |
| `Game::scroll(CGPoint const&, CGPoint const&)` | `0xE9B4` | `0xF330` |
| `Game::worldToViewPos(float, Vector2 const&) const` | `0xF2C0` | `0xFC74` |

## 5. Initial camera and zoom state

`GameSceneInit()` initializes the native gameplay camera in both slices:

- `Game +0xA644 = 0.5`;
- `Game +0xA688 = 1`;
- byte `Game +0xA698 = 0`;
- `Game +0xA68C = 0`;
- calls `setScrollLimit(0.5)`;
- calls `getInitCameraPos()` and stores the result into `Game +0xA648/+0xA64C`.

This routine is not evidence that every zoom-related byte has the same constructor default. In particular, preserve the raw value/provenance of other fields until their own writer/initialization census is completed.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `GameSceneInit()` | `0x38034` | `0x391A0` |
| Initial scale store | `0x38078` | `0x391E0` |
| `setScrollLimit(0.5)` call | `0x38088` | `0x391F4` |
| `getInitCameraPos()` call | `0x38098` | `0x39204` |
| Initial scroll pair store | `0x380B0` | `0x3921C` |

## 6. Coordinate-transform boundary — still open

The following consumers are now mapped, but their complete mathematical transform has not yet been reduced to a tested formula:

| Helper | ARMv7 | ARMv6 |
|---|---:|---:|
| `toLocalPoint(CGPoint const&) const` | `0x13824` | `0x1427C` |
| `toWorldPoint(CGPoint const&) const` | `0x13980` | `0x143E0` |
| `getLeftTopPos() const` | `0x12FA4` | `0x139E8` |
| `getScrollQuantity() const` | `0x12DA8` | `0x137EC` |
| `getStageWidth() const` | `0xF028` | `0xF9C0` |
| `getStageHeight() const` | `0xEF90` | `0xF924` |
| `getStageScrollMaxX() const` | `0xF174` | `0xFB1C` |
| `getStageScrollMaxY() const` | `0xF138` | `0xFADC` |
| `getStageScrollOffsetMaxX() const` | `0xF0FC` | `0xFA9C` |
| `getStageScrollOffsetMaxY() const` | `0xF0C0` | `0xFA5C` |

`worldToViewPos()` consults these map-dependent stage dimensions and scroll-bound helpers. The current matrix selector is `Game +0xA7E0`; the selected `Scene::Matrix` supplies distinct X and Y lookup indices. The exact matrix-to-rotation/coordinate formula, its relationship to `getLeftTopPos()`, and an inverse-equivalence proof for `toLocalPoint()`/`toWorldPoint()` are not yet claimed. This is the next bounded reverse-engineering task.

Original executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. All formulas and paired addresses above are static ARMv6/ARMv7 evidence, not live-device timing measurements.
