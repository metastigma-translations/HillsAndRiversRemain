# EventText line animation runtime — 2026-12-30

## Confirmed native behavior

- `Scene::EventText::update()` runs at ARMv7 VA 0x84494 and ARMv6 VA 0x85D9C.
- EventText +0x18C toggles 0/1 every eight update calls. ARMv7 instructions: 0x844DC, 0x844E0, 0x844E4. ARMv6: 0x85DE4, 0x85DE8, 0x85DEC.
- EventText +0x1C8 is one `boost::array<float,3>` containing **three scalar fade values**, one per maximum NSString line. It is not RGB. `update()` addresses indices 0, 1 and 2; `drawRight()` selects the matching scalar for each texture line; `getColorCoord(float)` expands that scalar into the four RGBA components used for texture vertices.
- Each scalar advances by the single-precision literal 0x3D8F5C29 (+0.07f), then clamps at 1.0. `isVisiblePageIcon()` loops over the current line-texture vector and returns true only when the corresponding scalar for every current line is at least 1.0.
- `EventText::change(EventData const&)` copies raw EventData word0 into EventText +0x30. Native update compares +0x30 with 1 using an unsigned condition: if `uint32(EventData[0]) > 1`, it fills all three fade scalars directly to 1.0; values 0 and 1 use the gradual +0.07 path. This includes raw -1 / 0xFFFFFFFF in the bypass case.
- The +0x1C8 array is EventText-level state, not a member of the per-message line vector. `changeText()` replaces the current NSString/Texture vector but does not write +0x1C8; the values persist across messages and three-line page segments. `update()` updates all three scalar slots even when fewer than three lines are currently displayed.
- The EventText constructor explicitly initializes several nearby members (+0x1C0, +0x1C4, +0x1C6, +0x1B8 and +0x1BC), but contains no explicit store to +0x1C8 in either inspected slice. The allocation/zero-initialization owner for +0x1C8 is still unconfirmed; the portable component's initial 0.0 values are therefore an **Inferred SDL seed**, not a confirmed native constructor value.
- `drawRight()` uses +0x18C as a one-pixel vertical offset for the page-indicator subregion at y=139 or y=140. It does not choose an animation frame. Paired ARMv6/ARMv7 drawRight selects atlas source `(112,112,16,16)` and draws it at `(332,139 + +0x18C,16,16)` in the 480×320 stage.
- The exact CommonWindow texture cache key passed from EventText::createTexture is `window_serihu.png`, not `freemap_page_icon.png`. The original 128×128 CgBI atlas is present inside `HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip`; SHA-256 `1d6a264913c1e21c56bd9b7aff026a0b5a566955e5618feee9dab14869a0dad2`. The separate `freemap_page_icon.png` entry is not the EventText +0x38 texture. Full lookup/archive evidence: `docs/EVENT_TEXT_RESOURCE_LOOKUP_NOTES.md`.

## Implemented Windows SDL projection

- `core/events/native_event_text_animation.hpp` models the three shared scalar fade values, the +0.07f saturated update, the every-eight-call +0x18C toggle, current-line visibility gate and y=139/140.
- `FreeMapViewHost::updateDialog()` ticks the state once per eligible visible EventText Game update, before EventCtrl and `messageFunc()`.
- The live bypass input is connected: the host reads `eventTextRuntime().cachedWords()[0]`, which is the selected EventData word0 copied to EventText +0x30 by native `change(EventData const&)`; `shouldBypassFade()` performs the unsigned `>1` comparison.
- Changing the current line count does not reset the three scalar values, matching the native EventText-owned array. The +0x18C phase also persists at EventText scope.
- Each SDL debug-text line looks up its own scalar and modulates the base RGBA as a platform colour/alpha projection. This is not original `ipl::Texture` rasterization or blend-pipeline parity.
- The original `window_serihu.png` CgBI atlas is decoded at build time into `event_text_window_image.hpp`; `FreeMapViewHost` creates an SDL texture and draws its native `(112,112,16,16)` page-icon cell at `(332,139/140,16,16)` only after the current line fade gate opens. The textual page counter remains as an additional viewer affordance. The full native CommonWindow line/frame composition is not yet a pixel-exact SDL rendering.

## Test coverage

The native EventText test target checks:
- 14th/15th update boundary and the +0.07f clamp;
- 8th/16th +0x18C toggle;
- three line-fade slots, including the third slot when fewer lines are shown;
- fade-state persistence when the current message/page line vector changes;
- EventData word0 bypass: 0/1 gradual, 2 and raw -1 immediate.

## Remaining implementation boundary

The CommonWindow icon cell is now rendered from the original atlas. The surrounding native text renderer still uses the SDL fixed-width text projection rather than the original `ipl::Texture` font rasterization/blend pipeline. The zero seed for +0x1C8 remains inferred because the EventText constructor contains no explicit initialization; do not reopen allocator analysis unless a concrete Windows runtime comparison shows the initial fade state is wrong. Continue with playable SDL integration rather than expanding reverse-engineering scope.
