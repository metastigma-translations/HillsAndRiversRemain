# EventText line animation runtime — 2026-12-30

## Confirmed native behavior

- `Scene::EventText::update()` toggles the boolean at EventText +0x18C by `1 - value` once per eight update calls. ARMv7 store/load sequence VAs: 0x844DC, 0x844E0, 0x844E4. ARMv6: 0x85DE4, 0x85DE8, 0x85DEC. Observed states are 0 and 1.
- The EventText +0x48 vector contains one `shared_ptr<ipl::Texture>` per NSString line. The parallel per-line `boost::array<float,3>` values begin at +0x1C8. `isVisiblePageIcon()` returns false while any channel for any current line is below 1.0.
- The three channels advance by the exact single-precision literal 0x3D8F5C29 (+0.07f) per EventText::update and clamp at 1.0. If EventText +0x30 is greater than 1.0, update fills all current channels directly to 1.0 instead of stepping them.
- `drawRight()` uses the +0x18C boolean as a one-pixel vertical offset for the page-icon subregion in the CommonWindow texture at +0x38: y=139 or y=140. It does not choose a sprite/frame index.
- The CommonWindow +0x38 resource key/bitmap alias remains Open; the supplied archive does not contain a path named `freemap_page_icon.png`. Do not draw a substitute icon.

## Implemented Windows SDL projection

- `GameEngineRuntime::update()` calls `GameEngineHost::updateDialog()` before its EventCtrl pass. `FreeMapViewHost::updateDialog()` now calls `eventTextAnimation_.update(false)` exactly once per visible EventText Game update.
- `messageFunc()` retains the separate +0x1C0/+0x1C4 page countdown. After its 11th update advances the page queue, the host resizes/resets the per-line channel vector to the new three-line segment. `synchronizeEventTextPageQueue()` does the same on EventData cursor/map/mode/raw-record/localized-source changes. The +0x18C EventText-level 8-call phase is preserved when only the page segment changes.
- Each current page line looks up its own RGB triplet and multiplies the SDL debug-font base colour (215,224,236). The footer resets to the base colour after the line loop. This is deliberately labelled a colour projection, not original `ipl::Texture` rendering/blend parity.
- Added native tests for the 14th/15th update boundary, 8th/16th indicator phase, multi-line gate, reset on new segment and bypass-to-one. Windows/Native CI source HEAD `fc06b6d43aba801b8b95811abf0a0341d730b781`, run [52753916652](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52753916652): Python, native progression, Windows/MSVC viewer/runtime build, Windows CTest and viewer artifact upload all succeeded. Artifact [18242241579](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52753916652/artifacts/18242241579). Apple Foundation job was queued at last observation.

## Implementation boundary

- **Inferred SDL initial state:** initialize each new current-page line's three modulation channels to 0.0, then apply the confirmed +0.07f step per `updateDialog()` tick. This represents a fade-in projection; the exact native writer/initial values for the +0x1C8 array and the live owner of +0x30 are not yet imported into the portable snapshot.
- **SDL presentation projection:** the fixed-width debug-font renderer can modulate the line draw color from the same three channel values. This is not a claim of pixel parity with original `ipl::Texture` rendering or its blend pipeline.
- The page-icon fade gate and 8-frame y-offset state can be modeled and tested, but the original atlas remains unavailable. Keep the existing textual Page n/N affordance; do not make a fake icon or bob unrelated text.
- The +0x30 > 1.0 bypass stays an explicit input to the animation component, but the current Free Map host uses the normal fade path until that native owner is imported.

## Next bounded implementation step

Trace the one 8-character PC-relative resource key passed by native `EventText::createTexture` to `Manager::getTexture` for the CommonWindow object at EventText +0x38, on both ARMv6 and ARMv7. Follow only that lookup key through Manager's resource mapping and the supplied extracted archive. Confirm whether it selects `freemap_page_icon.png`, a larger CommonWindow atlas or a missing resource. Preserve the exact key, PCs and archive lookup result. If no corresponding asset exists, record the absence and move back to the next playable SDL task; do not invent a sprite or texture alias.
