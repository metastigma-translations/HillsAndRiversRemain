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

`setScrollLimit(scale)` computes the four fields consumed by `limitScroll()` from the selected StageMatrix indices and the stage-specific scroll tables. With (q=1-scale), the native ARMv6/ARMv7 expressions are:

```text
Game +0xA668 = -1.2 * q
Game +0xA66C = q
Game +0xA670 = getStageScrollMaxX() + getStageScrollOffsetMaxX() * q
Game +0xA674 = getStageScrollMaxY() - getStageScrollOffsetMaxY() * q
```

The SDL/native projection now implements these exact clamp bounds in `nativeMapViewScrollLimits()`; `nativeClampMapViewScroll()` applies the independent X/Y clamps. `NativeMapViewZoomCursor` performs focus anchoring first and then clamps the resulting normalized scroll on every update, matching the `Game::zoom → setScrollLimit → limitScroll` order. The auxiliary normalization fields in `+0xA658..+0xA664` are not currently exposed as a complete Game state projection; the four values consumed by `limitScroll()` are implemented and tested.

`Game::scroll(current,previous)` applies the pair's point difference scaled by the native divisor `200.0` to `Game +0xA648/+0xA64C`, then calls `limitScroll()`. Its return value reports whether either resulting coordinate actually changed after clamping. This is the ordinary one-touch pan path, not pinch scaling.

Function entries:

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::zoom(float)` | `0xF3B4` | `0xFD60` |
| `Game::setScrollLimit(float)` | `0xF1B0` | `0xFB5C` |
| `Game::limitScroll()` | `0xE8A4` | `0xF220` |
| `Game::scroll(CGPoint const&, CGPoint const&)` | `0xE9B4` | `0xF330` |
| `Game::worldToViewPos(float, Vector2 const&) const` | `0xF2C0` | `0xFC74` |


## 4.1 Native scroll bounds connected to the SDL zoom owner — 2026-12-31

Both slices agree on the four clamp stores. ARMv7 `Game::setScrollLimit(float)` starts at `0xF1B0`; ARMv6 starts at `0xFB5C`. The current runtime owns the stage matrix index plus the `StageScrollMaxX/Y` and `StageScrollOffsetMaxX/Y` values. Those existing tables supply all four operands without deriving a generic centered-camera rectangle.

The portable helper now exposes `NativeMapScrollLimits`, `nativeMapViewScrollLimits(mapIndex,scale)` and `nativeClampMapViewScroll(mapIndex,scale,scroll)`. The process15 double-tap cursor computes the anchored `worldToViewPos` pair and applies the exact `limitScroll()` clamp at the new scale before returning `A648/A64C`. Focused tests assert map31's scale-0.5 bounds, invalid-input rejection, both-axis clamping and the order of focus anchor followed by clamp.

The SDL renderer still projects the native normalized scroll to its own Free Map graph rectangle. This checkpoint does not claim that the full EAGL point-to-screen transform or all auxiliary Game fields `+0xA658..+0xA664` are fully ported.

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

## 6. Coordinate transforms — paired ARM formulas confirmed

**Status: mathematical behavior confirmed in both ARMv6 and ARMv7.** `getScrollQuantity()`, `getLeftTopPos()`, `worldToViewPos()`, `toLocalPoint()`, and `toWorldPoint()` have now been reduced to explicit equations below. This closes the coordinate-formula part of the camera task. The actual 40-entry `Scene::Matrix` table contents and the code/data source that populates that table remain open and are the next task.

### 6.1 Normalized camera scroll position

`getScrollQuantity()` reads the camera position and four normalization endpoints:

| Game field | Use |
|---|---|
| `+0xA648` | current scroll X |
| `+0xA64C` | current scroll Y |
| `+0xA658` / `+0xA660` | X normalization endpoints |
| `+0xA65C` / `+0xA664` | Y normalization endpoints |

Its component-wise result is:

```text
qx = 0, if abs(A660) == abs(A658)
qx = (abs(A648) - abs(A658)) / (abs(A660) - abs(A658)), otherwise

qy = 0, if A664 == A65C
qy = (A64C - A65C) / (A664 - A65C), otherwise
```

There is **no clamp to [0,1]** in this helper. Equal endpoints explicitly produce zero for that component. The routine checks for NaN and follows native diagnostic/assert paths when its inputs or results are invalid. `ipl::operator/(Vector2 const&,Vector2 const&)` used by the camera code performs component-wise division.

| Function/helper | ARMv7 | ARMv6 |
|---|---:|---:|
| `getScrollQuantity()` | `0x12DA8` | `0x137EC` |
| `ipl::operator/(Vector2 const&,Vector2 const&)` | `0x3E68C` | `0x3F9BC` |

### 6.2 `getLeftTopPos()`

Let `s = Game +0xA644` and `f = 3 - 2*s`. Using `(qx,qy)` from `getScrollQuantity()`, the native result is:

```text
leftTop.x = (2048 - 480*f) * qx
leftTop.y = (2048 - 320*f) * qy
```

The constants are native float literals; do not exchange the X and Y coefficients. Function entries: ARMv7 `0x12FA4`, ARMv6 `0x139E8`.

### 6.3 `worldToViewPos(scale, world)`

Let `s` be the scale argument and `f = 1 - s`. The function obtains the stage-dependent maximum and offset values through the current `Scene::Matrix` record (see section 7), then forms:

```text
xMin = -1.2 * f
yMin = f
xMax = getStageScrollMaxX() + getStageScrollOffsetMaxX() * f
yMax = getStageScrollMaxY() - getStageScrollOffsetMaxY() * f
u = world.x / getStageWidth()
v = world.y / getStageHeight()

view.x = xMin + (xMax - xMin) * u
view.y = yMin + (yMax - yMin) * v
```

The division of the input vector by `(stageWidth,stageHeight)` is component-wise. No additional clamp is applied by `worldToViewPos()` itself; the camera bounds are enforced later by `limitScroll()`.

Function entries: ARMv7 `0xF2C0`, ARMv6 `0xFC74`.

### 6.4 Local and world point transforms are deliberately different

Both helpers read current scale `s = Game +0xA644`, compute `theta = pi * (2*s - 1)`, and use `getLeftTopPos()`. However, their coefficients are not the same.

For `toLocalPoint(input)`, define:

```text
cInput  = s * (1 - 0.02 * sin(theta))
cOffset = s * (1 + 0.03 * sin(theta))

local.x = cInput * input.x - cOffset * leftTop.x
local.y = cInput * input.y - cOffset * leftTop.y
```

Function entries: ARMv7 `0x13824`, ARMv6 `0x1427C`.

For `toWorldPoint(input)`, define `f = 3 - 2*s` and:

```text
cWorld = f * (1 - 0.02 * sin(theta))

world.x = leftTop.x + cWorld * input.x
world.y = leftTop.y + cWorld * input.y
```

Function entries: ARMv7 `0x13980`, ARMv6 `0x143E0`.

**Important:** these are not mutual inverses and are not one shared affine transform written in opposite directions. `toLocalPoint()` has an input coefficient `s*(1-0.02*sin(theta))` and a separate camera-offset coefficient `s*(1+0.03*sin(theta))`; `toWorldPoint()` uses `(3-2*s)*(1-0.02*sin(theta))` and adds the camera origin. Keep the two formulas separate in any port.

### 6.5 Pan and camera-bound application

`Game::scroll(current,previous)` updates the stored camera scroll by the per-callback screen delta divided by the native constant 200, then invokes `limitScroll()`:

```text
scrollX += (current.x - previous.x) / 200
scrollY += (current.y - previous.y) / 200
limitScroll()
```

The return value reports whether either coordinate actually changed after clamping. `nativeApplyMapScrollDelta()` now implements the same `delta/200` update and applies `nativeClampMapViewScroll()`; the SDL host commits normalized `A648/A64C` and updates the graph camera from the inverse StageMatrix transform on each mouse/touch move. Mouse window coordinates are mapped to the native 480×320 view-point coordinate system; normalized finger coordinates map directly into that space. A release without movement remains a tap, while a moved gesture pans and cannot accidentally select a base. The current SDL path does not claim UIKit long-press/touchGauge or pinch behavior. `limitScroll()` applies these bounds:

| Camera coordinate | Lower bound | Upper bound |
|---|---|---|
| X (`Game +0xA648`) | `Game +0xA670` | `Game +0xA668` |
| Y (`Game +0xA64C`) | `Game +0xA66C` | `Game +0xA674` |

`setScrollLimit(scale)` recomputes the normalization endpoints `+0xA658..+0xA664` and the four clamp fields `+0xA668..+0xA674` from the selected stage and scale. The full set of bound-generation expressions remains in the helper; do not substitute a generic centered-camera rectangle. Function entries: `scroll` ARMv7 `0xE9B4` / ARMv6 `0xF330`; `limitScroll` `0xE8A4` / `0xF220`; `setScrollLimit` `0xF1B0` / `0xFB5C`.

## 7. `Scene::Matrix` table — record shape known, population still open

The stage-dependent getters all index the 40-element `boost::array<Scene::Matrix,40>` using `Game +0xA7E0`. The observed getter accesses establish a two-word record:

| Record offset | Consumed as | Getter consumers |
|---|---|---|
| `+0x00` | width index | `getStageWidth`, `getStageScrollMaxX`, `getStageScrollOffsetMaxX` |
| `+0x04` | height index | `getStageHeight`, `getStageScrollMaxY`, `getStageScrollOffsetMaxY` |

The selected index is not itself a width/height. Each word indexes a separate 11-element table: integer stage width/height tables and floating scroll-max/scroll-offset tables. The X getters use the width index; the Y getters use the height index. `getMobileStageWidth()` and `getMobileStageHeight()` separately derive an integer multiple of 192 from their respective stage index; that calculation is not the camera's world-to-view interpolation.

| Getter | ARMv7 | ARMv6 | Matrix word |
|---|---:|---:|---|
| `getStageHeight()` | `0xEF90` | `0xF924` | `+0x04` |
| `getStageWidth()` | `0xF028` | `0xF9C0` | `+0x00` |
| `getStageScrollOffsetMaxY()` | `0xF0C0` | `0xFA5C` | `+0x04` |
| `getStageScrollOffsetMaxX()` | `0xF0FC` | `0xFA9C` | `+0x00` |
| `getStageScrollMaxY()` | `0xF138` | `0xFADC` | `+0x04` |
| `getStageScrollMaxX()` | `0xF174` | `0xFB1C` | `+0x00` |

The global `Scene::StageMatrix` object resides in BSS at ARMv7 `0x001062A8` / ARMv6 `0x001082A8`. Its type is `boost::array<Scene::Matrix,40>`. The `operator[]` body checks index `<=39` and computes the element address as `base + index*8` (`LSL #3`), confirming a 40-record table of 8-byte records. The getter call sites read the two 32-bit words at record offsets `+0x00` and `+0x04`. Because this object is in BSS, its image-file bytes are not the runtime record values. The code path that populates those 40 records and the full runtime record contents remain **Open**; do not treat the loader's zero-fill as the intended gameplay matrix values.

The six backing arrays indexed by the two matrix words have now been extracted from the original Mach-O. They are static image data, not BSS. All six arrays compare byte-for-byte identically between ARMv6 and ARMv7. Exact addresses and values are in section 7.1. The `Game +0xA7E0` value is passed directly to `StageMatrix.operator[]`; no conversion from Story stage or map ID has been established by these getters alone.

### 7.3 Global initializer and complete 40-record StageMatrix contents

**Status: direct global initialization confirmed in both ARM slices; all 40 pairs recovered.** `Scene::StageMatrix` is not populated from `stage.dat`, a runtime map loader, or a GameScene initializer. It is filled by the program's global C++ initializer through the Mach-O `__mod_init_func` list.

| Initialization step | ARMv7 | ARMv6 |
|---|---:|---:|
| `__static_initialization_and_destruction_0(int,int)` entry | `0x4FAF4` | `0x50E18` |
| Address materialization for `Scene::StageMatrix` | `0x4FECC–0x4FED8` | `0x511F0–0x511FC` |
| First / last of the 80 sequential stores | `0x4FEEC` / `0x50028` | `0x51210` / `0x5134C` |
| Global-init thunk `__GLOBAL__I__ZN12_GLOBAL__N_12_1E` | `0x50158` | `0x51480` |
| `__mod_init_func` entry that contains the thunk pointer | `0xFF49C` | `0x10149C` |

The global-init thunk passes `(1, 0xFFFF)` to `__static_initialization_and_destruction_0`; the body runs the initialization branch only for those values. It materializes the BSS base once and performs 80 consecutive `STR` instructions to offsets `0x00,0x04,...,0x13C`. There is no loop and no resource read in this store sequence. Each pair of adjacent words is one `Scene::Matrix` record: `+0x00 = width-table index`, `+0x04 = height-table index`.

Complete contents, indexed by the value passed to `StageMatrix::operator[]` (the current `Game +0xA7E0` selector):

| `Game +0xA7E0` index | Width index | Height index |
|---:|---:|---:|
| 0 | 5 | 5 |
| 1 | 7 | 7 |
| 2 | 5 | 5 |
| 3 | 7 | 7 |
| 4 | 7 | 7 |
| 5 | 7 | 7 |
| 6 | 7 | 7 |
| 7 | 10 | 10 |
| 8 | 10 | 10 |
| 9 | 10 | 10 |
| 10 | 7 | 7 |
| 11 | 10 | 10 |
| 12 | 10 | 10 |
| 13 | 7 | 7 |
| 14 | 7 | 7 |
| 15 | 10 | 10 |
| 16 | 7 | 7 |
| 17 | 7 | 7 |
| 18 | 10 | 10 |
| 19 | 7 | 10 |
| 20 | 5 | 5 |
| 21 | 10 | 10 |
| 22 | 10 | 10 |
| 23 | 6 | 6 |
| 24 | 10 | 7 |
| 25 | 9 | 9 |
| 26 | 7 | 7 |
| 27 | 8 | 6 |
| 28 | 10 | 10 |
| 29 | 7 | 9 |
| 30 | 5 | 9 |
| 31 | 10 | 10 |
| 32 | 7 | 7 |
| 33 | 9 | 7 |
| 34 | 7 | 10 |
| 35 | 9 | 7 |
| 36 | 5 | 10 |
| 37 | 8 | 8 |
| 38 | 9 | 10 |
| 39 | 7 | 5 |

The table is written as two 32-bit words per record. The ARMv6 and ARMv7 instruction sequences use the same register values and store offsets and therefore produce identical 40-pair tables.

### 7.4 Direct reference/writer census

A whole-text PC-relative materialized-address scan found exactly nine direct references to the `StageMatrix` BSS address in each slice:

- eight readers: `getMobileStageHeight`, `getMobileStageWidth`, `getStageHeight`, `getStageWidth`, `getStageScrollOffsetMaxY`, `getStageScrollOffsetMaxX`, `getStageScrollMaxY`, and `getStageScrollMaxX`;
- one global initializer: `__static_initialization_and_destruction_0`.

No additional direct StageMatrix address materialization or second direct writer was found. The eight readers pass `Game +0xA7E0` directly to `boost::array<Scene::Matrix,40>::operator[]`; the resulting pair then indexes the six static 11-element backing arrays in section 7.1. Indirect aliasing through an unobserved pointer is not asserted impossible, but no such additional path is evidenced by the retained executable. This closes the direct StageMatrix initialization and contents audit.

### Next bounded reverse-engineering task — StorySlot `+1` progression encoding

The StorySlot `+1` persistence timing is now resolved in section 9: it stores the next-stage cursor before the live Game cursor advances. No open StorySlot `+1` question remains.

Original executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. All findings above are static ARMv6/ARMv7 evidence, not live-device coordinate captures.

### 7.1 Static backing arrays — full 11-entry contents

The getter functions and `boost::array` symbols confirm all six arrays have 11 elements. Their element types and addresses are:

| Array | Type | ARMv7 address | ARMv6 address |
|---|---|---:|---:|
| `Scene::StageSizeX` | `int[11]` | `0x00101250` (`__DATA,__data`) | `0x00103250` (`__DATA,__data`) |
| `Scene::StageSizeY` | `int[11]` | `0x000FDBE0` (`__TEXT,__const`) | `0x000FFBE0` (`__TEXT,__const`) |
| `Scene::StageScrollOffsetHeight` | `float[11]` | `0x000FDC0C` (`__TEXT,__const`) | `0x000FFC0C` (`__TEXT,__const`) |
| `Scene::StageScrollOffsetWidth` | `float[11]` | `0x000FDC38` (`__TEXT,__const`) | `0x000FFC38` (`__TEXT,__const`) |
| `Scene::StageScrollMaxY` | `float[11]` | `0x000FDC64` (`__TEXT,__const`) | `0x000FFC64` (`__TEXT,__const`) |
| `Scene::StageScrollMaxX` | `float[11]` | `0x0010127C` (`__DATA,__data`) | `0x0010327C` (`__DATA,__data`) |

Extracted contents (index 0 through 10):

| Index | StageSizeX | StageSizeY | ScrollOffsetWidth | ScrollOffsetHeight | ScrollMaxX | ScrollMaxY |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 1 | 0 | 0 | 0 | 0 | 0 | 0 |
| 2 | 0 | 0 | 0 | 0 | 0 | 0 |
| 3 | 0 | 0 | 0 | 0 | 0 | 0 |
| 4 | 0 | 0 | 0 | 0 | 0 | 0 |
| 5 | 1247 | 1023 | 4.2 | 5.6 | -3.2 | 4.48 |
| 6 | 1407 | 1215 | 4.84 | 6.6 | -3.85 | 5.6 |
| 7 | 1567 | 1311 | 5.5 | 7.2 | -4.5 | 6.2 |
| 8 | 1727 | 1471 | 6.21 | 8.2 | -5.2 | 7.2 |
| 9 | 1877 | 1599 | 7.0 | 9.0 | -5.86 | 7.94 |
| 10 | 2047 | 1759 | 7.53 | 10.0 | -6.53 | 9.0 |

The floating values above are the decoded IEEE-754 binary32 values, displayed in decimal for readability. The exact words, in array order, are:

```text
StageScrollOffsetHeight: 00000000 00000000 00000000 00000000 00000000 40B33333 40D33333 40E66666 41033333 41100000 41200000
StageScrollOffsetWidth:  00000000 00000000 00000000 00000000 00000000 40866666 409AE148 40B00000 40C6B852 40E00000 40F0F5C3
StageScrollMaxY:         00000000 00000000 00000000 00000000 00000000 408F5C29 40B33333 40C66666 40E66666 40FE147B 41100000
StageScrollMaxX:         00000000 00000000 00000000 00000000 00000000 C04CCCCD C0766666 C0900000 C0A66666 C0BB851F C0D0F5C3
```

The two integer arrays are exactly `[0,0,0,0,0,1247,1407,1567,1727,1877,2047]` and `[0,0,0,0,0,1023,1215,1311,1471,1599,1759]`. No interpretation has been assigned to table index 0–4 beyond their literal zero contents; do not substitute a default stage or map ID for those entries.

### 7.2 StageMatrix record access and remaining population gap

ARMv7 `boost::array<Scene::Matrix,40>::operator[]` is at `0x449C0`; ARMv6 is at `0x45CE0`. Both compare the requested index with 39, take the assertion path for an out-of-range value, and calculate the element address by shifting the index left three bits. Each record is therefore 8 bytes. The symbol-table address of the BSS object is ARMv7 `0x1062A8` and ARMv6 `0x1082A8`; the object occupies `40*8 = 0x140` bytes.

The six read-only/value tables above are present as static image data. This does **not** prove the origin of the BSS StageMatrix pairs. Their population function and all 40 runtime pairs must still be traced separately. The getter contract only proves that a selected pair supplies a width index and a height index into the six static tables.

## 8. `Game +0xA7E0` — map/stage index, distinct from the `+0xA7E4` mode selector

**Status: launch-path value domains confirmed in ARMv6 and ARMv7.** `Game +0xA7E0` is the current map/stage index consumed by `Scene::StageMatrix::operator[]` and copied to `MapData +0x04`. The adjacent `Game +0xA7E4` is a different field: it selects the game-content mode and the `MapData::readPackData()` resource path. Do not name `+0xA7E0` as a universal resource selector.

### 8.1 Producer and resource domains

| `Game +0xA7E4` | Entry path | `Game +0xA7E0` assignment | Pack selection / meaning |
|---:|---|---|---|
| 0 | `startStoryGame()` | Initializes to 0; if an active StorySlot exists, `loadSaveData()` replaces it with StorySlot `+0x364` | `map.dat`, variable section index. Fresh Story uses zero-based stages 0–9 (resource sections 1–10). |
| 1 | `startFreeGame(FreeModeData const&)` | Copies `FreeModeData +0x00`, then checks `<=39` | `freemap.dat`, variable section index; this value is the selected Free Map map ID/section index, 0–39. |
| 2 | `startTutorial()` | Explicitly writes 0 | `map.dat`, fixed pack index 10. `+0xA7E0` remains the StageMatrix index, not the fixed resource index. |
| 3 | `startEpilogue()` | Explicitly writes 0 | no-extension `MapInfo`, fixed pack index 11. `+0xA7E0` remains 0 for StageMatrix selection. |
| 4 | No named launch writer found | No normal assignment source established | `MapData::readPackData()` retains a fixed `map.dat` pack index 12 branch, but no normal mode-entry path that writes selector 4 is established. Keep this branch unnamed/dormant. |
| 5 | `startNetworkGame(FreeModeData const&)` | Copies `FreeModeData +0x00`, then checks `<=39` | `freemap.dat`, variable section index; network map selection uses the same 0–39 map-ID domain as Free Map. |

The selector-to-resource mapping above is the `MapData::readPackData()` switch: selectors 0, 2 and 4 use `map.dat`; selectors 1 and 5 use `freemap.dat`; selector 3 uses `MapInfo`. Selectors 2–4 use fixed pack indexes 10, 11 and 12 respectively; selectors 0, 1 and 5 pass the current `MapData +0x04` value to the indexed pack reader. This separates the game mode (`+0xA7E4`) from the index stored in `+0xA7E0`.

### 8.2 Paired writer and restore addresses

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `startStoryGame()` fresh `+0xA7E0=0` | `0x3A444` | `0x3B68C` |
| `startTutorial()` `+0xA7E0=0` | `0x39C4C` | `0x3AE54` |
| `startEpilogue()` `+0xA7E0=0` | `0x382D8` | `0x39478` |
| `startFreeGame()` copies FreeModeData `+0x00` | `0x3A10C` | `0x3B334` |
| `startNetworkGame()` copies FreeModeData `+0x00` | `0x39CA8` | `0x3AEB8` |
| `loadSaveData()` StorySlot `+0x364` → `+0xA7E0` | `0x14AEC` | `0x1559C` |
| Story `updateResult()` increments `+0xA7E0` | `0x38748` | `0x398F8` |
| `suspendLoad()` restores from suspend bytes `+0x08` | `0x38AB4` | `0x39C84` |
| `LoadMapData()` copies `+0xA7E0` to `MapData +0x04` | `0x37B60–0x37B7C` | `0x38C??` (field-copy path; see paired function trace) |

`startFreeGame()` and `startNetworkGame()` both validate the map ID against 39 before proceeding. The same 40-entry limit matches the index range enforced by `Scene::StageMatrix::operator[]` (`index <= 39`). `startStoryGame()` initializes the map index to zero before the optional StorySlot restore. `startTutorial()` and `startEpilogue()` set the map index to zero independently of their nonzero `+0xA7E4` mode selectors.

### 8.3 Story progress and save/load distinction

Story mode uses `+0xA7E0` as the zero-based stage cursor. `updateResult()` checks for final stage index 9; when not final, it increments the field by one and calls `GameStart(false)`, which loads the next map. At index 9 it switches to the congratulation process instead of incrementing.

`createSaveData()` writes `Game +0xA7E0 + 1` into the StorySlot projection at `+0x04` (ARMv7 `0x14A40–0x14A48`; ARMv6 `0x154E0–0x154F0`). `loadSaveData()` copies StorySlot `+0x364` directly into `Game +0xA7E0` (V7 store `0x14AEC`, V6 `0x1559C`). The apparent asymmetry is explained by call order: the normal Story `Result::show()` path saves while `Game +0xA7E0` still identifies the completed stage, thereby persisting the **next-stage cursor**. Only after the Result fade finishes does `Game::updateResult()` increment the live field and load the next map. Resume correctly restores that already-incremented cursor verbatim; it must not subtract one.

`startResumeGame(int)` accepts only `+0xA7E4` selector arguments 0 or 1. It sets that mode selector and calls `suspendLoad()`. The outer suspend vector stores the current `Game +0xA7E0` directly as element 2 / NSData byte offset `+0x08`; `suspendLoad()` restores it directly before `GameStart(true)`. Exact save/load instruction addresses and the first two prefix elements are recorded in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section “Outer Game scalar prefix”. This is distinct from compact StorySlot persistence, which stores the next-stage cursor as `currentStage + 1`.

### 8.4 Consumers and special values

- `Scene::StageMatrix::operator[]` receives `Game +0xA7E0` directly, without adding or subtracting one, and uses it as the 0–39 record index.
- `LoadMapData()` copies `Game +0xA7E0` to temporary `MapData +0x04`; the subsequent `readPackData()` branch uses `Game +0xA7E4` to decide whether that index selects a variable pack section or whether a fixed pack entry is used.
- For Story selector 0, `loadStageTexture()` indexes the ten-name `stage01.yas`…`stage10.yas` table directly with the stage cursor 0–9.
- Script and map-presentation code contains direct equality/range tests against particular `+0xA7E0` values (including scenario-specific values such as 23 and 29–36). These are predicates on the same map/stage index, not a second hidden mode selector. Keep each special case attached to its proven consumer; do not infer a human-facing scenario name from the numeric ID alone.

`Game +0xA7E8` is the active STATE_DATA index (0–3), not part of the map-ID domain. `Game +0xA7E4` is the mode/resource selector. These three neighboring words must remain distinct in the runtime model.


## 9. StorySlot `+1` — confirmed next-stage cursor, not an off-by-one error

**Status: Confirmed in both ARMv6 and ARMv7 by the complete caller lifecycle.** `Game::createSaveData()` serializes `Game +0xA7E0 + 1` because its ordinary Story Result caller runs before the live Game stage cursor is advanced. The compact StorySlot therefore stores the stage to resume/play next. `loadSaveData()` correctly restores that value directly, without subtracting one.

### 9.1 The save helper and final-stage guard

`Scene::Game::createSaveData()` first reads `Game +0xA7E0` and returns immediately when the current index equals 9. Otherwise it constructs a local 72-byte `SaveData::StorySlot`, writes `currentStage + 1` to its word at projection offset `+0x04`, copies the selected active `STATE_DATA` subset, then copies the 72-byte projection into `SaveData::Story::instance() +0x360`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::createSaveData()` entry | `0x14A0C` | `0x154B8` |
| Read current `+0xA7E0` | `0x14A1C` | `0x154CC` |
| Compare to final index 9 / return branch | `0x14A24–0x14A28` | `0x154D0–0x154D4` |
| Add one to current cursor | `0x14A40` | `0x154EC` |
| Store local StorySlot word `+0x04` | `0x14A48` | `0x154F0` |
| Copy projection into Story singleton `+0x360` | `0x14AA8–0x14AB8` | `0x15554–0x15564` |

The projection's `+0x04` word becomes `SaveData::Story +0x364`. The helper's own `currentStage == 9` guard means it never writes a next-stage cursor of 10.

### 9.2 Result entry saves before the stage transition

The ordinary Story route is:

1. `Game::toResultScene()` calls `Scene::Result::show()` (ARMv7 call `0x34D58`; ARMv6 `0x35E38`). The Game cursor has not yet been incremented.
2. `Result::show()` checks the Game mode selector `+0xA7E4 == 0`, then checks `Game +0xA7E0 <= 8`. When its Story item/save path is eligible, it prepares the result item text and calls `Game::createSaveData()`.
3. `Result::toNextStage()` sets the Result fade-out latch but does not increment `Game +0xA7E0`.
4. After the Result fade is complete, `Game::updateResult()` observes the embedded Result completion byte. It checks Story mode, handles final stage index 9 separately, otherwise increments the live cursor and calls `GameStart(false)` to load the next stage.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Result::show()` entry | `0x538F8` | `0x54C70` |
| Story mode test (`+0xA7E4 == 0`) | `0x53AE4–0x53AEC` | `0x54E5C–0x54E64` |
| Story save branch check (`+0xA7E0 <= 8`) | `0x53AF0–0x53AFC` | `0x54E68–0x54E74` |
| `Result::show()` calls `createSaveData()` | `0x53B4C` | `0x54EC4` |
| `Result::toNextStage()` entry | `0x53B80` | `0x54F00` |
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| `updateResult()` checks final index 9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| `updateResult()` increments `+0xA7E0` | `0x38744–0x38748` | `0x398F0–0x398FC` |
| `updateResult()` calls `GameStart(false)` | `0x38758` | `0x39908` |

The Story path therefore saves `(i + 1)` while the current Result screen still belongs to stage `i`, then advances the live Game cursor to `i + 1` only after Result transition completion. On resume, the saved value is already exactly the next stage's zero-based cursor.

### 9.3 All direct callers of `createSaveData()`

A whole-slice disassembly search found exactly two direct calls in each architecture:

| Caller / condition | ARMv7 | ARMv6 | Role |
|---|---:|---:|---|
| `Result::show()` | `0x53B4C` | `0x54EC4` | Normal Story Result save; gated by Story selector 0 and stage index <=8. |
| `Result::updateReplaceItemScene()` | `0x5225C` | `0x535C0` | After a successful item replacement, refreshes the compact StorySlot snapshot after `Game::replaceItem()`. |

`Result::show()` is reached from `Game::toResultScene()`; the Result screen is prepared before the later `Game::updateResult()` stage increment. The replace-item path is a subsequent save refresh of the same selected-state projection. The helper itself has no mode-selector test, so preserve the exact caller gates rather than adding a guessed `+0xA7E4` check to `createSaveData()`.

### 9.4 Direct restore and Story start

`startStoryGame()` first sets `Game +0xA7E0 = 0`, then checks whether a StorySlot is active. When present it calls `loadSaveData()` before `GameStart(false)`, `GameSceneInit()`, and `loadStageTexture()`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `startStoryGame()` entry | `0x3A420` | `0x3B664` |
| Fresh cursor zero store | `0x3A444` | `0x3B68C` |
| Optional `loadSaveData()` call | `0x3A468` | `0x3B6AC` |
| `loadSaveData()` entry | `0x14AC4` | `0x15578` |
| Direct StorySlot `+0x364` read | `0x14ADC` | `0x15590` |
| Direct write to `Game +0xA7E0` | `0x14AEC` | `0x1559C` |

After the restore, `GameStart(false)` loads the map section selected by the zero-based cursor, and `loadStageTexture()` indexes the `stage01.yas`…`stage10.yas` table with that same cursor. This is why the StorySlot value is restored without a decrement: it already points at the next stage.

**Porting rule:** model StorySlot `+0x04` as the next-stage cursor in this path. Preserve the native `currentStage + 1` save expression, final-stage guard, and direct load restore. Do not subtract one on load or increment again before the first resumed `LoadMapData()` / stage-YAS selection.



## 8.5 Story MapData byte +0x10 is not the mode-3 prefix selector

Game +0xA828 is copied as one byte to temporary MapData +0x10 by Game::LoadMapData(bool). That byte gates the separate optional section scan beginning at offset 31 and ending before 0x589. Game::initState sets Game +0xA828 to zero when Game +0xA7E4 is neither 1 nor 5; Story selector 0 therefore clears it before LoadMapData. The section header byte +0x0B can independently clear MapData +0x10 when bit 0 is set.

The parser prefix mode is selected later from the distinct final control byte at section[dataEnd]. Sections 6–9 carry 0x07/0x07/0x07/0x0B there, all low-two-bit mode 3. Thus Story skips the optional +0x10 scan but still enters the independent mode-3 prefix loop. Paired field/branch evidence is in docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md.

## SDL process9 pointer pan — 2026-12-31

The host now owns a single pointer gesture for left mouse and one touch contact. Pointer down stores the start/last point in native view points; each move sends the delta through nativeApplyMapScrollDelta(). That helper applies Game::scroll(current,previous): add screen delta / 200 to A648/A64C, then clamp X and Y through the four stage-specific limitScroll bounds. The host writes the normalized camera state and uses nativeMapViewToWorldPosition() to move the rendered Free Map graph center immediately.

A release that did not move enters the adaptive tap path; a moved gesture suppresses base selection. Normal process9 single tap is deferred by the Manager-FPS counter, double tap enters NativeMapViewZoomCursor, and an active Sally send bypasses the delay so a connected destination tap commits on release. Process15 uses the same pointer pan but retains its own deferred tap owner after the prompt. Game::touchCancel resets the transient pointer/tap state and does not roll back Sally or its provisional ARMY_DATA row.

This is single-pointer pan/tap only. Native long-press, touchGauge, pinch, full UIKit toWorldPoint conversion and exact four-arrow/WarInfo hit regions remain outside this SDL input path.
