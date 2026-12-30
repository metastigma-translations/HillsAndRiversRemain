# Story world-to-view transform — Matrix index table and initial map scale

Date: 2026-12-15

## Source identity

- Universal Mach-O: `HillsAndRiversRemain_game`, extracted from project ZIP SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Paired disassemblies: `armv6.dis` and `armv7.dis` from that archive.
- Addresses are slice-relative Mach-O VM addresses, not file offsets.

## 1. Confirmed Story map-view scale at GameSceneInit

`Scene::Game::GameSceneInit()` stores IEEE-754 binary32 `0x3F000000` (0.5f) at Game offset +42564 (42496+68). This is the scale read by `Script::mapScrollScript`.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| GameSceneInit entry | 0x391A0 | 0x38034 |
| materialize 0.5f | 0x391DC | 0x38070 |
| Game+42496+68 address calculation | 0x391C8–0x391CC | 0x38054–0x38058 |
| scale store | 0x391E0 | 0x38078 |
| stored bits | `00 00 00 3F` | `00 00 00 3F` |

This proves the initial GameSceneInit scale, not that later zoom input cannot change it.

## 2. Correction: Scene::Matrix is a pair of integer table indices, not pointers

The six `Scene::Game` getters all read the selected entry from the same `boost::array<Scene::Matrix,40>` using `Game+0xA7E0`:

- `getStageWidth()` loads the first 32-bit field of Matrix[index] and uses it as an index into an 11-element integer array.
- `getStageHeight()` loads the second 32-bit field and uses it as an index into another 11-element integer array.
- `getStageScrollMaxX/Y()` use the first/second field as indices into the corresponding 11-element float arrays.
- `getStageScrollOffsetMaxX/Y()` use the first/second field as indices into a second pair of 11-element float arrays.

Thus `Scene::Matrix` is an 8-byte pair of integer indices `(xIndex,yIndex)`. It does not contain pointers to the tables. The earlier pointer-pair interpretation was incorrect and is superseded by this constructor/static-initializer-backed result.

## 3. All 40 Matrix index pairs recovered; ARMv6 and ARMv7 match

The anonymous-namespace static initializer writes the complete 0x140-byte array as 40 pairs of 32-bit integers. The array base is:

| Slice | Matrix[40] global base | initializer PC that forms base | first two stores |
|---|---:|---:|---|
| ARMv6 | 0x1082A8 | 0x511FC | 0x51210 / 0x51214 |
| ARMv7 | 0x1062A8 | 0x4FED8 | 0x4FEEC / 0x4FEF0 |

The initializer sets constants `r1=10`, `r2=7`, `lr=5`, `r0=9`, `r12=6`, `r9=8`, then stores both words for all 40 entries. The 40 pairs below were independently reconstructed from every store in each slice; the lists are identical.

| Matrix index | xIndex | yIndex |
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

**Story selects index 0**, because `startStoryGame()` writes zero to `Game+0xA7E0`. Therefore the Story matrix selector resolves to `Matrix[0]=(5,5)` on both architectures.

## 4. Getter evidence and table contract

| Getter | ARMv6 | ARMv7 | Selected Matrix field | Consumer table |
|---|---:|---:|---|---|
| `getStageWidth()` | 0xF9C0 | 0xF028 | +0x00 | `boost::array<int,11>` |
| `getStageHeight()` | 0xF924 | 0xEF90 | +0x04 | `boost::array<int,11>` |
| `getStageScrollMaxX()` | 0xFB1C | 0xF174 | +0x00 | `boost::array<float,11>` |
| `getStageScrollMaxY()` | 0xFADC | 0xF138 | +0x04 | `boost::array<float,11>` |
| `getStageScrollOffsetMaxX()` | 0xFA9C | 0xF0FC | +0x00 | `boost::array<float,11>` |
| `getStageScrollOffsetMaxY()` | 0xFA5C | 0xF0C0 | +0x04 | `boost::array<float,11>` |

The getters also prove that Matrix is indexed by the Game field at +0xA7E0. The width/height integer tables and four float tables are separate global arrays; their numeric contents still need to be recovered and compared.

## 5. All six 11-element table contents recovered; raw data identical in both slices

The table bases are resolved from the six getter literal-pool calculations. Each table contains exactly 11 32-bit entries (44 bytes). The raw 44-byte spans were extracted from the corresponding ARMv6 and ARMv7 Mach-O slices and compared byte-for-byte; each pair is identical.

| Table | ARMv6 base | ARMv7 base | Values at indices 0..10 | SHA-256 of raw 44 bytes |
|---|---:|---:|---|---|
| Stage width (int) | 0x103250 | 0x101250 | `0,0,0,0,0,1247,1407,1567,1727,1877,2047` | `448d73c33695e7e529de67b0630012df5d882decdb5556d6f8686815049f6d18` |
| Stage height (int) | 0xFFBE0 | 0xFDBE0 | `0,0,0,0,0,1023,1215,1311,1471,1599,1759` | `0fb4b0d9ad7f31452d0c2a68a0d7d823199cfc75445c021ee1934ab445dbf926` |
| Scroll max X (float) | 0x10327C | 0x10127C | `0,0,0,0,0,-3.2,-3.85,-4.5,-5.2,-5.86,-6.53` | `d928c491ccdfcd1c073026481093e57eccc9096b1adb888db193bf4433717b32` |
| Scroll max Y (float) | 0xFFC64 | 0xFDC64 | `0,0,0,0,0,4.48,5.6,6.2,7.2,7.94,9` | `44b0ffbc2e2e6c5d3690f5353c79a68325f5f8408556256f7cb82a0413122e2d` |
| Scroll offset max X (float) | 0xFFC38 | 0xFDC38 | `0,0,0,0,0,4.2,4.84,5.5,6.21,7,7.53` | `04e80c9e856f8b909dab9e83cc0b0563b5e0a56d821489345fe1972cbff2ee95` |
| Scroll offset max Y (float) | 0xFFC0C | 0xFDC0C | `0,0,0,0,0,5.6,6.6,7.2,8.2,9,10` | `eb48a744752c9eed1e13ff1cdf161b168983fc51a41efdd3cd267aa6f1052402` |

Since Story selects Matrix[0]=(5,5), its selected geometry is:

- Stage width = 1247
- Stage height = 1023
- Scroll max X = -3.2
- Scroll max Y = 4.48
- Scroll offset max X = 4.2
- Scroll offset max Y = 5.6

The zero entries at indices 0–4 are present in all six arrays and are not omitted. The values above are binary32 where the table type is float; decimal display is rounded, while the SHA-256 values preserve the exact raw bytes.

## 6. worldToViewPos algebra resolved on both slices

The ARMv6 listing originally rendered VFP words as `.long`; disassembling the same bytes with the ARMv6 VFPv2 feature enabled exposes the full instruction sequence. The ARMv7 implementation uses packed D-register operations, but its low-lane dataflow reduces to the same scalar formula.

Let `s` be the map-view scale read from Game+42564, `x,y` the input world point, `W,H` the selected stage width/height, `Mx,My` the selected scroll maxima, and `Ox,Oy` the selected scroll offsets. The code computes:

```text
oneMinusScale = 1 - s
xIntercept = -1.2 * oneMinusScale
xCoefficient = Mx + Ox * oneMinusScale - xIntercept
yIntercept = oneMinusScale
yCoefficient = (My - Oy * oneMinusScale) - oneMinusScale
viewX = xIntercept + xCoefficient * (x / W)
viewY = yIntercept + yCoefficient * (y / H)
```

Equivalent simplified coefficients:
- `xCoefficient = Mx + (Ox + 1.2) * (1-s)`
- `yCoefficient = My - (Oy + 1) * (1-s)`

Paired VFP evidence:
- ARMv6: `worldToViewPos` 0xFC74. `1-s` at 0xFC9C; x intercept at 0xFCB0; y intercept at 0xFCB4; x/y max-offset terms at 0xFCD4/0xFCF0; normalized input divide at 0xFD14; coefficients at 0xFD1C/0xFD20; final accumulates at 0xFD30/0xFD34; output stores x/y at 0xFD3C/0xFD38.
- ARMv7: `worldToViewPos` 0xF2C0. Packed operations derive the same `1-s`, x/y intercepts and coefficients; final packed accumulates at 0xF384/0xF388 and output stores at 0xF390/0xF38C. The table values and function arithmetic are otherwise identical.

## 7. Initial-Story evaluation and architecture delta

For Matrix[0]=(5,5): W=1247, H=1023, Mx=-3.2, My=4.48, Ox=4.2, Oy=5.6. At the initial GameSceneInit scale s=0.5:
- xIntercept=-0.6; xCoefficient=-0.5 (binary32 result approximately -0.50000012).
- yIntercept=0.5; yCoefficient=1.18 (binary32 result approximately 1.18000007).

The mapScrollScript caller passes V6 `(worldX+304s, worldY+224s)`, while V7 passes `(worldX+64+304s, worldY+64+224s)`. Since the transform is now proven equivalent, the extra V7 pre-call +64 on both axes produces a real final-target delta at s=0.5:
- `deltaViewX = -0.0256616`
- `deltaViewY = +0.0738221`

Section-9 examples, conditional on the scale still being 0.5 when the command executes:

| Pack | BASE_DATA world point | V6 pre-call | V6 view target | V7 pre-call | V7 view target |
|---|---:|---:|---:|---:|---:|
| map.dat | (1520,1024) | (1672,1136) | (-1.270409,1.810342) | (1736,1200) | (-1.296071,1.884164) |
| trial/tgs (no BASE_DATA match) | (0,0) | (152,112) | (-0.660946,0.629189) | (216,176) | (-0.686608,0.703011) |

These are binary32-sequence evaluations rounded for display. The scale is read dynamically at each command, so the exact target at a later Story event depends on whether zoom changed Game+42564 after GameSceneInit. The formula and architecture delta for arbitrary `s` are now established; do not silently substitute 0.5 for an event-time scale without a runtime-state proof.

## 8. Remaining transform work

The Matrix[40] initializer, all six 11-element table contents and the worldToViewPos formula are closed for both slices. Remaining: establish the event-time scale for a particular scripted scroll command if an exact in-play numeric target is needed. The V6/V7 +64 pre-call offset is now confirmed to cause the view-target delta above at the initial scale.


## 9. Runtime scale domain — zoom clamps the transform scale to [0.5, 1.0]

The scale is not a constant after GameSceneInit. `Scene::Game::zoom(float)` recomputes the scroll target with the requested scale and then stores it at Game+42564 (ARMv6 store 0xFDEC; ARMv7 store 0xF440).

`Scene::Game::updateZoom()` reads the current Game+42564 scale, applies the pending integer zoom delta, and clamps the result:
- lower bound 0.5f (ARMv6 compare/materialize around 0xFE40–0xFE50; ARMv7 0xF490–0xF4A4);
- upper bound 1.0f (ARMv6 0xFE54–0xFE64; ARMv7 0xF4A8–0xF4B8);
- then calls `zoom(float)` (ARMv6 0xFE6C; ARMv7 0xF4C0).

The interactive paths are real: `doubleTapEnd()` calls `startZoom()`; `pinch()` calls `zoom()`; and the Game touch/update path calls `updateZoom()`. Therefore a later Story `mapScrollScript` can observe a scale changed by user interaction. The initial 0.5f from GameSceneInit is not an unconditional event-time value.

For any current scale `s ∈ [0.5,1.0]`, the V7-minus-V6 target difference caused by the extra +64 on both world axes is:

```text
deltaX(s) = [-3.2 + 5.4 * (1-s)] * 64 / 1247
deltaY(s) = [ 4.48 - 6.6 * (1-s)] * 64 / 1023
```

At the two clamp endpoints:
- s=0.5: delta=(-0.0256616, +0.0738221)
- s=1.0: delta=(-0.1642342, +0.2802737)

Thus across the supported scale interval, deltaX ranges from about -0.025662 to -0.164234 and deltaY from about +0.073822 to +0.280274. Exact event-time targets still require the live Game+42564 value at the instant the script command executes.


## 10. EventCtrl / zoom update order and the remaining event-time question

The Game frame order is directly visible in `Scene::Game::GameScene()`:
1. `Script::EventCtrl()` is called at ARMv6 0x399D4 (ARMv7 paired GameScene body has the same order).
2. `Script::EventCtrl()` calls `Script::ScriptFunc()` at 0x7544C, then `MessageFunc()`, optional `SelectFunc()`, `ShakeFunc()`, and `MapScrollFunc()` at 0x75478, before returning.
3. Back in `GameScene()`, `Script::isRun()` is checked at 0x399DC.
4. If the script is running and the active Game selector at Game+0xA844 is not 20, GameScene returns before dispatching the current process update.
5. The ordinary gameplay update path calls `Game::updateZoom()` later at 0x31C30, inside `Game::updateGamePlay()`.

Therefore a `mapScrollScript` command is evaluated during EventCtrl **before** the same frame's normal `updateZoom()` call. If the script remains running, the normal gameplay update is skipped on that frame. This does not prove that the scale is frozen for the whole script: `Game::pinch()` can call `Game::zoom(float)` directly from touch-move selection helpers, and `doubleTapEnd()` enters `startZoom()`. Input routing and Script::isRun gating must be checked before excluding direct input-driven scale changes while an event script is active.

The event-time scale is thus bounded to [0.5,1.0], but its exact value for a specific mapScrollScript call is still an input/state question, not derivable from the static initial value alone.


## 11. Selector-specific touch path can bypass Script::isRun during pinch

The static input routing does **not** justify claiming that scale is frozen for the duration of a running script:

- `Game::touchBegin()` first checks the admission field at Game+0xABC0 (>15), then routes selectors 9/15 to the dialog path or other selectors through `childTouchBegin()`. Its `Script::isRun()` check occurs **after** the child begin handler has already been called.
- `Game::touchMove()` uses the same Game+0xABC0 admission gate. If Game+0xA87C is nonzero it takes `dialogTouchMove()`; otherwise selectors 9/15 receive a `Script::isRun()` check, but other selectors are sent directly to `childTouchMove()` without that check.
- `childTouchMove()` maps selector 6 to `touchMoveSelectHeadBase()` and selector 16 to `touchMoveSelectItemBase()`. Both call `Game::pinch()` when the touch-pair vector contains two entries. `Game::pinch()` calls `Game::zoom(float)`, which recomputes the target and stores Game+42564.
- Selector 4 maps to `MapView::touchMove()`, whose implementation is an immediate `bx lr`; it is not itself a pinch path.

Therefore a direct pinch-driven scale change is statically possible while `Script::isRun()` is true if the active child selector is 6 or 16 and the touch admission/dialog gates permit it. This is a conditional reachability result, not proof that a particular Story mode-3 event actually has one of those selectors active. The event-specific active selector and gate values are still needed to calculate its exact scale.


## Implementation checkpoint — native MapView inverse wired to SDL skip restore — 2026-12-30

The exact forward/inverse transform recovered above is now implemented in core/game/native_map_view_transform.hpp:

- nativeWorldToMapViewPosition(mapIndex, scale, worldX, worldY)
- nativeMapViewToWorldPosition(mapIndex, scale, viewX, viewY)

The header contains all 40 Scene::Matrix index pairs and the six 11-entry arrays: stage widths/heights, scroll maxima X/Y and scroll-offset maxima X/Y. The formula preserves the original operation order:

    oneMinusScale = 1 - s
    xIntercept = -1.2 * oneMinusScale
    xCoefficient = Mx + Ox * oneMinusScale - xIntercept
    yIntercept = oneMinusScale
    yCoefficient = (My - Oy * oneMinusScale) - oneMinusScale

    viewX = xIntercept + xCoefficient * (worldX / stageWidth[xIndex])
    viewY = yIntercept + yCoefficient * (worldY / stageHeight[yIndex])

The inverse recovers the world point represented by the native normalized MapView position:

    worldX = (viewX - xIntercept) * stageWidth[xIndex] / xCoefficient
    worldY = (viewY - yIntercept) * stageHeight[yIndex] / yCoefficient

A regression test reproduces the paired ARM Story example for Matrix[0]=(5,5), scale 0.5: world (1672,1136) maps to approximately (-1.270409,1.810342) and the inverse returns the original world point. Invalid map indices, non-positive scale and non-finite inputs fail closed.

The SDL FreeMapViewHost::restoreMapViewPosition() now consumes Script+0x754/+0x758 after successful Script::skip, uses the restored Game scale A644 and map index A7E0, then translates the inverse world point into the SDL graph's already-used center-minus-world camera convention (world center 992,840). The raw native A648/A64C values remain in GameEngineState. This is an exact native coordinate transform feeding the existing SDL world-graph presentation; it is not a claim that the graph renderer reproduces the original MapView drawing/clip pipeline pixel-for-pixel.

The initial GameSceneInit scale is 0.5f; suspend restore overrides it with the saved Game+A644 value. The native zoom range is [0.5,1.0]; the current viewer seeds only the initial scale and does not claim full native pinch/zoom input parity.
