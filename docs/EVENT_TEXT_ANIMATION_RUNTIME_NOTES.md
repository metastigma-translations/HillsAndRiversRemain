# EventText line animation runtime — 2026-12-30

## Confirmed native behavior

- `Scene::EventText::update()` toggles the boolean at EventText +0x18C by `1 - value` once per eight update calls. ARMv7 store/load sequence VAs: 0x844DC, 0x844E0, 0x844E4. ARMv6: 0x85DE4, 0x85DE8, 0x85DEC. Observed states are 0 and 1.
- The EventText +0x48 vector contains one `shared_ptr<ipl::Texture>` per NSString line. The parallel per-line `boost::array<float,3>` values begin at +0x1C8. `isVisiblePageIcon()` returns false while any channel for any current line is below 1.0.
- The three channels advance by the exact single-precision literal 0x3D8F5C29 (+0.07f) per EventText::update and clamp at 1.0. If EventText +0x30 is greater than 1.0, update fills all current channels directly to 1.0 instead of stepping them.
- `drawRight()` uses the +0x18C boolean as a one-pixel vertical offset for the page-icon subregion in the CommonWindow texture at +0x38: y=139 or y=140. It does not choose a sprite/frame index.
- The CommonWindow +0x38 resource key/bitmap alias remains Open; the supplied archive does not contain a path named `freemap_page_icon.png`. Do not draw a substitute icon.

## Confirmed portable call point

- `GameEngineRuntime::update()` calls `GameEngineHost::updateDialog()` before its EventCtrl pass on each eligible Game update.
- `FreeMapViewHost::updateDialog()` currently returns false without work. This is the correct SDL host point to advance the native EventText animation projection once per Game update while leaving the existing EventCtrl/message/page timing in its separate owner.
- `FreeMapViewHost::messageFunc()` already synchronizes the NSString-derived page queue and drives the separate +0x1C0/+0x1C4 page-transition countdown. A transition that advances to the next deque segment replaces the current line-text vector; the animation projection must reset its per-line channels on that page change.
- `synchronizeEventTextPageQueue()` detects EventData cursor/map/mode/raw-record/localized-source changes. It is the existing point where a new message's per-line animation state can be initialized. A page-index change within the same source is handled separately after `eventTextPages_.advance()`.

## Implementation boundary

- **Inferred SDL initial state:** initialize each new current-page line's three modulation channels to 0.0, then apply the confirmed +0.07f step per `updateDialog()` tick. This represents a fade-in projection; the exact native writer/initial values for the +0x1C8 array and the live owner of +0x30 are not yet imported into the portable snapshot.
- **SDL presentation projection:** the fixed-width debug-font renderer can modulate the line draw color from the same three channel values. This is not a claim of pixel parity with original `ipl::Texture` rendering or its blend pipeline.
- The page-icon fade gate and 8-frame y-offset state can be modeled and tested, but the original atlas remains unavailable. Keep the existing textual Page n/N affordance; do not make a fake icon or bob unrelated text.
- The +0x30 > 1.0 bypass stays an explicit input to the animation component, but the current Free Map host uses the normal fade path until that native owner is imported.

## Next bounded implementation step

Add a small portable EventText animation state with per-line RGB triplets, +0.07f saturated update, the every-eight-call 0↔1 offset, and the all-lines-visible predicate. Tick it from `FreeMapViewHost::updateDialog()`, reset it on new EventText/page segments, apply its per-line modulation to SDL debug text, and add tests for 14/15 update completion, 8/16 update toggle, multi-line gating and +0x30 bypass. Do not touch the unresolved CommonWindow asset in this slice.
