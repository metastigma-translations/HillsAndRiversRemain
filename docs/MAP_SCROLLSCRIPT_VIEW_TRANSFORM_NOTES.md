# mapScrollScript → worldToViewPos → 24-frame scroll target

Date: 2026-12-15

## 1. Story selects Scene::Matrix[0]

`Scene::Game::startStoryGame()` writes zero to `Game+0xA7E0`, the matrix selector used by all stage-geometry getters:
- ARMv6 store: 0x3B67C.
- ARMv7 store: 0x3A444.

`worldToViewPos` then obtains its geometry from `Scene::Matrix[Game+0xA7E0]`, using:
- `getStageWidth()` and `getStageHeight()`;
- `getStageScrollMaxX()` and `getStageScrollMaxY()`;
- `getStageScrollOffsetMaxX()` and `getStageScrollOffsetMaxY()`.

It divides the input world vector by the selected stage width/height and applies the selected stage scroll maxima/offsets and scale. The exact numeric result is state-dependent; the current stage matrix and map-view scale must be resolved before claiming final view coordinates.

## 2. mapScrollScript constructs a scale-dependent anchor before the transform

The scale is read from the Game map-view object at `Game+42496+68` (absolute object offset +42564). The BASE_DATA world point is not passed directly to `worldToViewPos`; the caller adds a scale-dependent anchor:

| Slice | X input to worldToViewPos | Y input to worldToViewPos |
|---|---|---|
| ARMv6 | `worldX + 304 × scale` | `worldY + 224 × scale` |
| ARMv7 | `worldX + 64 + 304 × scale` | `worldY + 64 + 224 × scale` |

Raw VFP evidence:
- ARMv6: scale load 0x7359C; constants 64/160/240 at 0x73598/0x735A0/0x735A4; multiply and accumulate at 0x735AC, 0x735D4, 0x735D8; input vector stores 0x735DC/0x735E0; call 0x735E4.
- ARMv7: scale load 0x71D78; constants 64/160/240 at 0x71D74/0x71D98/0x71D9C; VMLA/VADD construction at 0x71D7C–0x71D8C; input vector stores 0x71D90/0x71D94; call 0x71DC0.

This is a confirmed pre-call difference: ARMv7 adds a further 64 world units on both axes relative to ARMv6. It is **not yet a proven final camera-target difference**, because the two `worldToViewPos` bodies also differ in their VFP implementation and may compensate. Compare the full transforms before assigning user-visible impact.

For the section-9 explicit command:
- map.dat BASE_DATA point: (1520,1024); pre-call input is (1520+304s, 1024+224s) on V6 and (1584+304s,1088+224s) on V7.
- trial/tgs no-match BASE_DATA point: (0,0); pre-call input is (304s,224s) on V6 and (64+304s,64+224s) on V7.

Thus the earlier shorthand "the fallback feeds (0,0) into worldToViewPos" is incomplete: (0,0) is the fallback BASE_DATA world point, after which the caller adds the scale-dependent anchor.

## 3. Returned view target and scroll animation

The returned `Vector2` is written into Script state:
- ARMv6: Script +0x744/+0x748 at 0x735F0/0x735F4.
- ARMv7: Script +0x744/+0x748 at 0x71DDC/0x71DE0.

The caller then compares the target with the current map-view position at Game map-view +0x48/+0x4C (absolute Game offsets +42568/+42572), computes and normalizes a direction vector, and stores the direction in Script +0x74C/+0x750. It advances the scroll counter at Script +0x10C and sets the duration at Script +0x110 to **24**.

Story matrix id 0 does not take the later special-case branch for matrix ids 32 or 34.

## 4. What is and is not closed

Closed:
- all BASE_DATA targets and state selectors for Story sections 6–9;
- the input world point and scale-dependent anchor construction on both slices;
- the returned target fields, normalized direction fields and 24-frame duration.

Still open:
- raw Scene::Matrix[0] entry and the corresponding 11-value geometry/scroll tables;
- actual Story map-view scale after GameSceneInit;
- complete algebraic equivalence or divergence of ARMv6 and ARMv7 `worldToViewPos`;
- final numeric view target after applying the stage transform.

Next bounded step: extract the static matrix/table values and the Story-initialized map-view scale, then evaluate the two architecture-specific transforms against the same BASE_DATA world points.


## 5. Matrix[0] and all six geometry tables recovered

Correction to the earlier tentative interpretation: `Scene::Matrix` is a pair of integer table indices, not pointers. Story selects Matrix[0]=(5,5), and the complete 40-entry index-pair array matches across ARMv6/ARMv7.

The six 11-element arrays have now been extracted from the exact addresses selected by the getter code. Their 44-byte raw spans are byte-identical across the two Mach-O slices. For Story index 5:
- width 1247; height 1023;
- scroll max X -3.2; scroll max Y 4.48;
- scroll offset max X 4.2; scroll offset max Y 5.6.

The full values, both slice addresses and per-table SHA-256 values are in `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`. This closes the matrix/index/table data recovery; it does not yet close the VFP formula or the final view target.


## 5. Full worldToViewPos formula decoded — ARMv6 and ARMv7

The ARMv6 VFP words are decoded with VFPv2 enabled; the ARMv7 packed D-register operations reduce to the same scalar algebra. Let `s` be the current map-view scale and `(x,y)` the caller's input world point:

```text
q = 1 - s
x0 = -1.2 * q
x1 = scrollMaxX + scrollOffsetMaxX * q - x0
y0 = q
y1 = (scrollMaxY - scrollOffsetMaxY * q) - q
viewX = x0 + x1 * (x / stageWidth)
viewY = y0 + y1 * (y / stageHeight)
```

For Story Matrix[0]=(5,5), the table values are W=1247, H=1023, Mx=-3.2, My=4.48, Ox=4.2, Oy=5.6. At initial scale 0.5, coefficients are approximately x0=-0.6, x1=-0.5, y0=0.5, y1=1.18.

Because the V6/V7 transform math and all six tables match, the extra V7 +64 world-unit anchor on both axes is a true final-target difference. At s=0.5 it yields delta view target (-0.0256616,+0.0738221). Section-9 map.dat view targets are V6 (-1.270409,1.810342) and V7 (-1.296071,1.884164), conditional on scale remaining 0.5. Trial/tgs no-match fallback world point (0,0) gives V6 (-0.660946,0.629189), V7 (-0.686608,0.703011), under the same condition.

Scale is read dynamically from Game+42564, and zoom can update it. These values therefore describe the initial-scale evaluation, not an unconditional event-time capture. Full raw tables, PCs and hashes: `docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md`.


## 6. Event-time scale is dynamic but bounded

GameSceneInit sets scale to 0.5f, but this field is updated by `Game::zoom(float)`. `Game::updateZoom()` clamps the live scale to [0.5,1.0] before calling zoom. Double-tap starts a zoom transition, pinch calls zoom, and touch/update processing calls updateZoom. Therefore an arbitrary later Story mapScrollScript command cannot be assumed to run at 0.5f.

For any current scale s in [0.5,1.0], V7's extra +64 pre-call anchor changes the final view target by:
```text
deltaX = [-3.2 + 5.4*(1-s)] * 64/1247
deltaY = [4.48 - 6.6*(1-s)] * 64/1023
```
The delta ranges from (-0.0256616,+0.0738221) at s=0.5 to (-0.1642342,+0.2802737) at s=1.0. The exact target for a particular event needs the live Game+42564 value at that event.


## 7. EventCtrl executes map-scroll before the gameplay zoom tick

`GameScene()` invokes `Script::EventCtrl()` before checking `Script::isRun()` and before dispatching the active process update. `EventCtrl()` calls `ScriptFunc()` then `MapScrollFunc()`; the normal gameplay branch invokes `updateZoom()` later. If the script remains active, GameScene returns before that normal updateZoom tick. Direct input handlers can still call `zoom(float)`, so this ordering alone does not establish a frozen scale during a running script.


## 8. Input-routing qualification for script-time scale

The touch handlers do not apply a blanket Script::isRun guard to all child selectors. For active child selectors 6 and 16, touchMove routes to their helpers without the selector-9/15 script guard; both helpers can call pinch on a two-touch vector, and pinch calls zoom(float). Selector 4's MapView::touchMove is empty. Thus the normal updateZoom tick is bypassed during an active script, but a direct pinch path may still change scale for selectors 6/16 when the Game+0xABC0 and Game+0xA87C gates allow it. Event-specific selector/gate state remains unknown.
