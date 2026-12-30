## Implementation correction — EventText embedded object base and Skip-button setter — 2026-12-30

- **Correction to the immediately preceding offset note:** the embedded Scene::EventText base is Game+0xBCC, not Game+0xBC0. The independent native latch at Game+0xBE3 is exactly EventText +0x17 and confirms this object base.
- Game::addEventText(int,int,int,int) calls Script::isSkipable() and stores its result at Game+0xD80. With the correct object base, 0xD80 - 0xBCC = 0x1B4; therefore this caller **does set EventText+0x1B4**, the Skip-button visibility flag. The earlier conclusion that it wrote EventText+0x1C0 was wrong.
- EventText::show clears +0x1B4 before Game::addEventText writes the current Script skipable value back. This reconciles the EventText-local direct-store census (show/skipEnd clear only) with the external Game caller (sets it from Script::isSkipable).
- EventText +0x1C0 is a separate field. The Game::skip caller/mode latch and automatic page-transition request must not be conflated with the +0x1B4 Skip-button flag. The SDL host now displays the original Skip image only when ScriptEventTextRuntime::skipable() reflects the Game::addEventText setter; its pointer release calls Game::skip, not a direct cursor increment.
- **Game::skip order:** successful Skip touchEnd runs EventText::skipEnd first: it clears +0x1B4, sets EventText+0x17=Game+0xBE3, and enables multi-tap. Game::updateDialog consumes the latch and calls Game::skip. Game::skip advances EventText only when Game+0xA87C==7, clears that mode, then invokes Script::skip. If Script has no target or its saved view is missing, the preceding EventText step remains committed; Script snapshot mutation/host effects do not occur. Regression tests cover both paths.
- The previous note's claim that Script::isSkipable() must not drive Skip visibility is superseded by this correction. The correct relation is Game+0xD80 = EventText+0x1B4 due the Game+0xBCC base.
## Implementation checkpoint — native SkipEnd latch and MapView restore integrated — 2026-12-30

- Native EventText embedded base is Game+0xBCC. Thus Game+0xD80 is EventText+0x1B4, set by Game::addEventText from Script::isSkipable after EventText::show clears it.
- touchEnd on Skip calls EventText::skipEnd: enable multi-tap, EventText+0x17 / Game+0xBE3 latch = 1, and clear +0x1B4. Game::updateDialog consumes the latch and enters Game::skip. Game::skip performs EventText::skip only when A87C==7, clears A87C, then always invokes Script::skip. If Script has no destination or saved view, EventText's preceding cursor step still happens; Script state and host effects remain unchanged on Script failure.
- Script saved view fields are restored from suspend payload: Script vector words54/55 → Script+0x754/+0x758 as signed int32 /100. Game outer camera words4127–4129 → Game+A644/A648/A64C as signed int32 /100. GameSuspendResumeCoordinator now commits the corresponding GameEngineState camera scale and normalized position.
- native_map_view_transform.hpp implements the exact inverse from normalized Game+A648/A64C to world coordinates using the 40-row Matrix table and six native 11-entry arrays. Story scale-0.5 fixture (1672,1136) ↔ (-1.270409,1.810342) passes. SDL restore uses mapIndex A7E0 and cameraScale A644 to set its world camera center through the existing 992/840 center-minus-world mapping. The underlying SDL map renderer remains a platform projection, not pixel-exact original MapView output.
- ScriptInit still resets only fields represented by imported state. ShakeInit and opaque Script fields +0x194/+0x198/+0x75C/+0x760/+0x764/+0xB44 remain outside the bounded snapshot.
- Latest tested-green implementation source is HEAD fb805fda606a1ba6117a9e38ff09f671439c11a2 (push 52708094840): Python, native progression, Windows/MSVC, Windows CTest and EXE artifact upload passed. Supplementary Apple Foundation job remained queued.

## Confirmed live opcode35 → Skip button path — 2026-12-30

- GameApplication::createFromFreeMapFile() calls loadFreeMapScriptEvents(), then initializeFreeMapScriptEvents() with the initial Game/Map predicate inputs; after startup state is installed it calls gameRuntime().restoreNativeScriptEventSnapshot(scriptEvents.snapshot) before returning the application.
- FreeMapViewHost exposes both scriptCommandExecutionHost() and scriptEventControllerServices(). GameEngineRuntime::update() sees both with an installed snapshot and calls runNativeEventCtrl() at the native EventCtrl point; it does not fall back to the empty host eventCtrl().
- runNativeEventCtrl() constructs ScriptSkipTargetCommandHost and passes it into ScriptEventTextCommandRouter. When opcode 35 executes, the host stores the decoded signed target into snapshot.queue.skipTarget11C; the native common cursor postamble increments the command cursor.
- ScriptEventTextCommandHost calls sink_.setSkipable(snapshot.queue.skipTarget11C != -1) immediately before addEventText. The Game adapter stores this at Game+D80 = EventText+1B4 after EventText::show has cleared the flag. Thus the original Skip button can appear/disappear from the live Script target in the running Free Map viewer; it is not merely driven by suspend restore or a test-injected snapshot.
- This closes the live snapshot connection risk. A successful jump still depends on the loaded event command stream containing opcode35 with a valid target and the saved-view fields; no target remains a native no-op after EventText::skip.

## Implementation checkpoint — native EventText line fade wired into Windows SDL — 2026-12-30

- `core/events/native_event_text_animation.hpp` models three scalar +0x1C8 fade values (one per current NSString line slot), exact +0.07f saturated progression, +0x18C 0/1 toggle every eight updates, the all-current-lines-visible predicate, page-indicator y 139/140 and the live +0x30 bypass input.
- Initial zero fade values are an **Inferred SDL fade-in seed**; the native initial writer for +0x1C8 is not yet imported. The page-icon fade gate is now connected to the original CommonWindow atlas found in the nested `png.zip` resource archive.
- `FreeMapViewHost::updateDialog()` now calls the animation update once per eligible Game update, before EventCtrl and `messageFunc()`. The existing +0x1C0/+0x1C4 page countdown remains in `messageFunc()`, so it is not double-ticked.
- `synchronizeEventTextPageQueue()` updates the current line count when EventData/message identity changes. The three scalar fade values and EventText-level +0x18C eight-frame phase both persist across text-vector/segment changes, matching the current `NativeEventTextAnimation` model.
- SDL debug text receives its matching scalar fade modulation. This is a fixed-font colour projection, not original `ipl::Texture` rasterization/blend parity. The live +0x30 bypass input is connected from `eventTextRuntime().cachedWords()[0]`. The original CommonWindow atlas is decoded at build time; its `(112,112,16,16)` page-icon cell is rendered at `(332,139 + +0x18C,16,16)` after the native all-lines visibility gate.
- Native tests cover 14/15 updates, 8/16 toggle, multi-line visibility, fade-state persistence across line-vector changes and bypass. A new Python test checks the original atlas SHA-256, CgBI decoding and exact source-cell transparency. Push run [52753916652](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52753916652), source HEAD `fc06b6d43aba801b8b95811abf0a0341d730b781`: Python, native progression, Windows/MSVC build, Windows SDL/EventText CTest and EXE upload all succeeded. Artifact [18242241579](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52753916652/artifacts/18242241579). Supplementary Apple Foundation job remained queued at last check.
- **Resource correction and closure:** EventText::createTexture passes the exact cache key `window_serihu.png` to Manager::getTexture on both ARMv6 and ARMv7. The atlas was present inside `HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip`; the earlier flat-list archive check missed nested ZIP entries. Its original 128×128 CgBI PNG is now embedded by the SDL build converter. `drawRight()` selects `(112,112,16,16)` and draws at `(332,139 + +0x18C,16,16)`. The separate `freemap_page_icon.png` is not aliased. The current SDL implementation draws only this confirmed page-indicator cell; full CommonWindow sentence/frame rendering remains distinct.



- Native +0x18C toggles 0/1 every eight EventText::update calls; three scalar line-fade slots at +0x1C8 advance +0.07f and clamp at 1.0; +0x30>1 forces all slots to 1.0. The CommonWindow icon is source `(112,112,16,16)` at destination `(332,139 + +0x18C,16,16)`; its original atlas is now embedded in SDL.
- The portable per-line state and native offsets are recorded in docs/EVENT_TEXT_ANIMATION_RUNTIME_NOTES.md.
- GameEngineRuntime::update calls host.updateDialog() before EventCtrl; FreeMapViewHost::updateDialog() ticks the native fade projection and live bypass once per eligible update. The separate +0x1C0/+0x1C4 page transition remains in messageFunc.
- New page text is grouped into up to three lines. The animation projection changes its active line count while preserving the EventText-owned fade array, including across page transitions inside the same source string.
- The portable NativeEventTextAnimation component, Game-update tick, SDL line modulation and original page-icon atlas cell are implemented. The remaining rendering gap is full CommonWindow sentence/frame and original glyph texture parity; do not replace the real atlas with generated substitute art.

## Implementation checkpoint — native EventText Skip and Log controls in Windows SDL — 2026-12-30

- **Native object base correction:** the embedded `EventText` begins at `Game+0xBCC`, confirmed by the EventText+0x17 latch at `Game+0xBE3`. Therefore `Game+0xD80` is exactly `EventText+0x1B4` (not +0x1C0).
- **Skip eligibility is confirmed:** `Game::addEventText` calls `Script::isSkipable()` after the initial `EventText::show()`, then writes its byte result to `Game+0xD80 == EventText+0x1B4`. Paired ARMv7 PCs: addEventText 0x146C4, isSkipable call 0x14728, store 0x14740; the embedded object base is built as `Game+0xBCC`. Paired ARMv6 call/store are 0x151C8/0x151E0 (addEventText 0x15164). The initial zero store by EventText::show is followed by the caller's eligibility store; the later clear in skipEnd is expected.
- **Do not conflate the three fields:** `EventText+0x1B4` is Script skip eligibility/Skip Button visibility; `EventText+0x1C0` is the separate queued-page-transition flag/countdown path; `Game+0xA87C` is Game dialog mode 7, consumed/cleared by `Game::skip`.
- **Native button rectangles:** Skip is `(347,3,128,48)` and Log is `(5,3,128,48)` in the 480×320 native stage. Slider rect is `(121,282,238,16)`; Slider::getTouchRect is `(117,282,224,26)`.
- **Native Skip press/release:** touchBegin checks Skip when +0x1B4 is nonzero and calls Button.down inside the Skip rect. touchMove cancels the down state when leaving. touchEnd requires down and release-inside, then skipEnd sets multi-tap enabled, EventText+0x17=1 (the Game+0xBE3 latch), and clears +0x1B4. Game::updateDialog consumes the latch and calls Game::skip.
- **Game::skip ordering:** V7 0x14630 / V6 0x150CC checks `Game+0xA87C==7`; if true it calls EventText::skip and clears A87C, then always calls Script::skip. EventText::skip advances the EventData cursor one record without resizing the vector. The portable engine now models that sequence in `runNativeGameSkip()`.
- **Script saved-view source is now connected:** Script::setSuspendSaveData saves Game+A648/A64C as vector s32 hundredths; Script vector words 54/55 are restored by restoreKnownScriptSuspendFieldsFromGameSuspendPayload() into Script+0x754/+0x758 as float32(s32)/100. The outer payload independently stores Game+A644/A648/A64C at words 4127/4128/4129; GameSuspendResumeCoordinator restores these as cameraScaleA644/mapViewPositionA648/mapViewPositionA64C. Script::skip uses the saved Script pair to restore Game+A648/A64C before ScriptInit.
- **SDL implementation:** exact Skip/Log hit rectangles are projected from the native 480×320 stage. Both buttons use their original checked-in pixel assets. Skip uses Button.down → cancel-on-leave → release-inside and calls the engine Game-skip bridge. Log opens the seek bar; the seek bar now uses its own +0x1C/+0x20 path and is no longer incorrectly gated by Script skipable (+0x1B4). Slider row selection calls the existing EventData cursor change without vector mutation.
- **ScriptInit coverage:** the SDL skip host resets only imported fields confirmed in both ARM slices (+0x0C/+0x10 and visual-effect snapshot +0x120/+0x13C/+0x150). ShakeInit and opaque Script fields +0x194/+0x198/+0x75C/+0x760/+0x764/+0xB44 remain outside the bounded snapshot; they are not claimed as implemented.
- **Build verification:** implementation HEAD `fb805fda606a1ba6117a9e38ff09f671439c11a2`, push run [52708094840](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52708094840): Python, native progression, Windows/MSVC viewer build, Windows CTest and EXE artifact upload all succeeded. Supplementary Apple Foundation job was queued. No live playthrough is claimed.

## Implementation checkpoint — original EventText Skip/Log button assets found — 2026-12-30

- **Confirmed from the supplied original extracted ZIP** (archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`): both native EventText button images are present under `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/`.
  - `skip_button.png`: 7,091 bytes, 128×64, PNG with Apple `CgBI` optimization chunk; SHA-256 `958b6d780c18b6646b7084d1773d6252681ce30eaa330f1661e7122371702e0f`.
  - `log_button.png`: 7,046 bytes, 128×64, PNG with Apple `CgBI` optimization chunk; SHA-256 `053ed347b6ec9fb8fdf306ad5e505082184ed01ed5b61ff002bbc4ee92ec5c37`.
- **Correction:** the previous handoff treated the Skip/Log artwork as unavailable / not yet confirmed. The original bitmap resources are present; the remaining issue is their CgBI decoding and connection to the SDL renderer, not missing source art.
- **Next:** finish the paired ARMv6/ARMv7 input/state trace for skip and log, then load these exact bitmaps in the Windows SDL host. Do not replace them with generated or substitute button art.

## Implementation checkpoint — EventText page indicator visibility and one-pixel toggle — 2026-12-30

- **Correction:** EventText +0x18C is not an incrementing blink-frame counter. `EventText::update()` toggles its boolean value with `1 - value` every eighth update: ARMv7 VAs `0x844DC` load, `0x844E0` reverse-subtract, `0x844E4` store; ARMv6 VAs `0x85DE4`, `0x85DE8`, `0x85DEC`. Its observed states are 0 and 1.
- `isVisiblePageIcon() const` is ARMv7 VA `0x82458`, ARMv6 VA `0x83D20`. It iterates the current `vector<shared_ptr<ipl::Texture>>` at EventText +0x48; for each texture index it reads the corresponding `boost::array<float,3>` at +0x1C8 and returns false if any channel is below 1.0. The icon is visible only once every current line's three-channel value has reached 1.0.
- The same +0x1C8 channels are advanced by +0.07 per native update (literal float `0x3D8F5C29`) and clamped at 1.0. When EventText +0x30 is greater than 1.0, update fills all three channels directly to 1.0, bypassing the fade-in.
- `drawRight() const` is ARMv7 VA `0x83780`, ARMv6 VA `0x85070`. It first calls CommonWindow::drawRightSentence with EventText +0x38, then checks isVisiblePageIcon. If visible, it selects a UV region from that same +0x38 texture and draws it at y = 139 + EventText[+0x18C]. Therefore the eight-frame toggle produces a one-pixel vertical bob, not a changing sprite index. The page indicator is a subregion of the CommonWindow texture, not an independently proven +0x18C texture map.
- The Mach-O string table contains the filename literal `freemap_page_icon.png`, but no such path occurs in the supplied extracted archive. The precise Manager::getTexture resource key that supplies EventText +0x38 and its alias to that filename have not yet been closed; do not infer identity merely from the filename literal.
- **SDL decision:** keep the existing textual Page n/N affordance until the CommonWindow texture key/resource mapping is proven and the original bitmap is available. Do not draw a guessed substitute icon. The page queue/countdown and text layout continue to work independently.
- **Next bounded resource step:** resolve the 8-character PC-relative key passed by EventText::createTexture to Manager::getTexture for +0x38 on both ARM slices; follow Manager's resource-key lookup into the supplied archive. Confirm whether the key resolves to the page-icon bitmap or a larger CommonWindow atlas. If the referenced asset is absent, record that and move to the next playable SDL task rather than fabricating a sprite.

## Implementation checkpoint — native EventText line textures, page delay and centered layout — 2026-12-30

- **Correction to earlier note:** `EventText::changeText(vector<NSString*> const&)` does not create one texture per glyph. Paired ARMv6/ARMv7 implementations (V6 VA `0x85A80`, V7 `0x84178`) resize the `vector<shared_ptr<ipl::Texture>>` at EventText +0x48 to the number of NSString line entries and call `ipl::createTextPtr` once for each line. A parallel `vector<int>` lives at +0x3C. Its entries are consumed by getTextLineCount but their internal semantic value is left unnamed.
- **Line count:** `getTextLineCount() const` is V6 VA `0x83AF4`, V7 `0x8222C`; it iterates the +0x3C integer vector and counts entries strictly greater than zero.
- **Width:** `getTextWidth() const` is V6 VA `0x83CA8`, V7 `0x823E0`; it iterates the +0x48 texture vector, reads each texture width at texture +0x34, converts to integer and returns the maximum. This is the width input to the native whole-block centering.
- **Draw geometry:** `drawMessage() const` is V6 VA `0x84F70`, V7 `0x83684`. It obtains the positive-entry line count and max texture width, computes a shared line origin `x = 240 - ceil(width / 2)`, `y = 161 - 10 * lineCount`, then draws each line texture with a 20-unit vertical increment. All lines share the same x origin; the block is centered, not each line independently.
- **Page transition timing:** `touchEnd()` sets EventText +0x1C0 (V6 store PC `0x8683C`, V7 `0x84F30`). Each queued-transition `update()` step subtracts 8 from +0x1C4. The next deque segment is consumed only when the signed value becomes strictly less than -80; starting at zero this is the eleventh update. The transition then calls changeText, resets +0x1C4 and clears +0x1C0. The +0x18C page-indicator toggle flips 0↔1 every eighth update and moves the indicator vertically between y=139 and y=140; it is not a frame counter.
- **Portable queue:** `core/events/event_text_page_queue.hpp` implements the native three-line grouping from `NSString::lineRangeForRange:`, the CRLF-only empty-line special case, Cocoa line terminators, no synthetic trailing line, and an incomplete final page. `NativeEventTextPageTransition` models the -8 / strict -80 countdown. Unit tests cover three-line pages, CRLF, empty/trailing strings, Unicode separators, exact ten/eleven-tick timing and reset.
- **SDL host:** the dialogue panel advances one three-line page only after the 11-frame countdown; the Script operation state remains zero while more pages exist and becomes -1 only on confirmation of the last page. Additional input during an active transition does not restart the timer. EventData/cursor/map/mode/source identity changes, EventText end and runtime detach reset both page queue and countdown.
- **SDL draw projection:** lines share one horizontal origin and use 20px vertical spacing. The origin is estimated from the fixed-width SDL debug font (8px per byte) and is centered in the panel; this is a viewport projection, not the native `ipl::Texture` width. Long lines use the existing wrapped-text fallback. Exact native text texture metrics remain distinct from the SDL font.
- **Latest fully completed required CI on the preceding page-queue checkpoint `bd31aa0c5b6c371d8a4f19e611691c83e5b55148`:** Windows/MSVC viewer build, all 5 CTest, viewer artifact upload, native progression and Python passed. The supplementary Apple preference-store job was still queued. Current transition/layout changes are on HEAD `121a0e4f658888b051a10307c7a6fdd36394c37a`; push run [52683049199](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52683049199) and PR run [52683051922](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52683051922) are queued/in progress and are not yet reported green.
- **Open presentation:** +0x18C toggle and `isVisiblePageIcon` fade gate are implemented with the original `window_serihu.png` atlas. The seven Free Map face textures are also embedded into SDL by ID0–6. `drawLeft()` now uses the confirmed native portrait destination `(4,160,124,148)` and native name-texture center `(385,184)` after `show()` zeros +0x20. The name width is still estimated from the SDL debug font rather than the original `Texture+0x80` width. SDL now draws the six original atlas slices for `CommonWindow::drawLeftSentence()` using the confirmed source/destination rectangles and native frame/body bounds. Both native `CommonWindow::drawLeftSentence()` and `drawRightSentence()` frame variants are now drawn from the original atlas; right/left mode, portrait destination and speaker-name anchor follow `EventText::draw()`/`drawRight()`. On Windows the SDL host now rasterizes EventText names and body lines with a cached GDI Arial 16px proportional-text adapter, uses measured widths for centering and applies the native per-line fade to texture alpha. This replaces the fixed-byte-width `SDL_RenderDebugText` projection for EventText on the target Windows viewer. The adapter approximates UIKit `systemFontOfSize:16`; exact iOS font metrics, glyph shaping, black/color CoreGraphics passes, `Rgb` input and ARMv6/ARMv7 second-int meaning remain open. The native +0x16 frame-suppression lifecycle is now mirrored in the SDL host; the adjacent +0x15 byte is recorded but not consumed by `EventText::draw()`. Non-Windows keeps the SDL debug-text fallback; no pixel-perfect parity is claimed.

## Implementation checkpoint — native EventText speaker names and page queue boundary — 2026-12-30

- **Corrected name-ID interpretation:** EventText name ID is not a speaker string itself, nor only a portrait index. Paired ARMv6/ARMv7 `Scene::EventText::getName(int,int) const` (V6 VA `0x8403C`, V7 `0x8276C`) calls `Event::Map::getNameId(mapIndex,eventId,EventData.field2)`, applies event-specific overrides, formats `Name%d`, then calls `NSBundle::localizedStringForKey:value:table:` with table name `Chara`.
- **EventData integration:** `Scene::EventText::change(EventData const&)` (V6 `0x85F88`, V7 `0x8467C`) stores fields0/1, resolves the message through `getMessage(field1)`, creates the text queue, resolves final name ID from the map/event/field2 tuple, and calls getName only when the cached name ID at EventText +0x1E0 changes. It creates a separate name-label texture via `ipl::Texture::createText` at EventText +0x54 with font size16 (V6 call PC `0x8607C`; V7 `0x84770`).
- **Separate portrait path — resource correction:** the same final name ID keys the texture map at EventText +0xA0. IDs0–6 select `freemap_face_alan.png`, `freemap_face_dean.png`, `freemap_face_claude.png`, `freemap_face_viola.png`, `freemap_face_damon.png`, `freemap_face_saki.png`, and `freemap_face_zelgius.png`; native `getFaceCoord` uses EventData word3 plus the final name ID to set the normalized crop. All seven files are present inside `HillsAndRiversRemainFiles/Payload/国破れて山河.app/png.zip`. **Correction:** the preceding statement that the delivered archive did not contain these paths was false; the earlier check inspected the extracted top level and did not inspect the nested PNG ZIP. The originals are preserved in `resources/sdl3/event_text/freemap_faces.zip` in native ID order. Its Store and ZIP-LZMA compressed payloads are retained; the build-time generator checks each entry CRC, extracts the original PNG and uses the shared CgBI/PNG decoder to embed RGBA. `ScriptEventTextRuntime::resolveCurrentFaceCoordinates()` supplies the already-resolved native final name ID and raw EventData word3. SDL selects only IDs0–6, converts the native normalized rectangle into source pixels, and omits invalid/out-of-bounds crops without clamping. The portrait source crop uses the native final name ID and EventData word3. The displayed portrait rectangle is now native `(4,160,124,148)` in the 480×320 stage, scaled to the current SDL output. The speaker label is positioned from native center anchor `(385,184)`, but its width is an 8-pixel-per-byte SDL debug-font estimate rather than the measured native name texture width. The surrounding CommonWindow frame and exact text glyph raster remain SDL projections.
- **SDL implementation:** EventTextLocalizationCatalog now loads `Chara.strings` beside the message tables and resolves decimal name-ID keys. ScriptEventTextRuntime supplies the already-computed final name ID; the SDL dialogue panel renders the localized speaker label and message, with no raw EventData/name-ID diagnostics. Missing Chara table/key/no-name values remain distinct. Regression coverage verifies ID0→Alan, negative no-name sentinel, absent key, unknown name ID and current Map32 EventData→final name ID.
- **Native CI on implementation HEAD `219eff8bc178d78ab146f81c7cba4b36d3d58626`:** push run [52680380942](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52680380942) and PR run [52680385401](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52680385401) both completed native progression and Python successfully. Windows/MSVC configure/build, all 5 CTest and viewer artifact upload succeeded on the push run; artifact [18210563683](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52680380942/artifacts/18210563683). The separate Apple preference-store job was still queued at this checkpoint.
- **Corrected paired native presentation model:** changeText creates one texture per NSString line, not per glyph; see the checkpoint above for the line-count/width accessors and drawMessage layout. The three-line segment queue, CRLF handling and strict -80 transition countdown are implemented in SDL.
- **Current limitation:** the SDL viewer renders localized line textures through its fixed-width debug-font projection, not the original `ipl::Texture` font renderer. The original CommonWindow page-icon atlas and all seven low-ID Free Map face images are embedded. Portrait ID/crop, destination `(4,160,124,148)` and speaker-name anchor `(385,184)` follow paired native `drawLeft()`; only the name width uses the SDL 8-pixel-per-byte estimate. Original glyph raster/blend and exact native name-texture width remain open; both six-slice frame variants are connected and the +0x16 visibility latch now follows `show`/new `add` (clear), last-record pointer `touchEnd` (set), and `skip` (set). The 11-frame page countdown is implemented; no live playthrough or runtime capture is claimed.

## Implementation checkpoint — Map32 Event1 command path and current Windows viewer — 2026-12-30

- Owner scope is implementation of a playable Windows application. Return to the original binary only to resolve a specific missing caller/behavior.
- EventText chain: EventData field1 → Free Map32 message vector → native selector/key → binary-plist `.strings`. Paired ARMv6/ARMv7 selector mapping: 0=Game, 1=CommonSentence, 2=StoryTxt%02d(mapIndex), 3=FreeTxt%02d(mapIndex-1), 4=Tutorial, 5=Epilogue. Map32 selector3 loads `English.lproj/FreeTxt31.strings`.
- Source `freemap.dat`: 329,995 bytes; SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`. Section33 / Map32 has 16 events. Event1 has 29 nested commands; message-vector indexes111–118 resolve to FreeTxt31 keys1–8 (23 keys total). Key0 is separate introduction narration; key1 begins “Hey, bub.”
- Startup: EventDataInit leaves immediate type0 active and type1 in Script +0x118. SDL Free Map startup calls native `RunStartScript` before process9: type0 stays active, type1 queues behind it, +0x118 clears and +0xB48 becomes1. Windows regression verifies the exact queue transition.
- Event0 opcode37 type1 now checks EventFlag group2 bit49 through native `ConditionCheck` type1 semantics and branches to target8 only when that bit is clear. Other `ifScript` condition families remain explicitly unsupported.
- **Corrected paired ARMv6/ARMv7 message contract:** `Script::messageScript(std::string const&)` V6 VA `0x70F0C`, V7 `0x6F6E0`, 80 bytes; after `Game::addEventText`, both set Script +0x110=0, increment +0x10C themselves and return1 (yield). `generalMessageScript` follows the same contract (V6 `0x70E80`, V7 `0x6F654`). The earlier opcode0 common-postamble implementation was wrong and is corrected. Paired `Script::MessageFunc()` V6 `0x6EF38` / V7 `0x6D744` consumes Game +0xBE1 and sets Script +0x110=-1. `Game::updateDialog()` process7 calls `EventText::update()` (V6 `0x18490`, V7 `0x178C0`). SDL click/Enter models acknowledgement; the localized speaker label is now loaded from Chara.strings. Native glyph animation and exact queued-page segmentation remain Open.
- Event1 command coverage in SDL host: existing wait/skip/cursor/text flow plus MapScroll opcode24 (selectors -1 coordinate, 0..3 STATE_DATA head-base, selector4 sync no target), selector18 cursor effects, BGM opcode31 request, bgmFade opcode30 exact-equals-one gate. For the actual Map32 script, explicit Scroll (3,2) resolves BASE_DATA[23]; selector0 resolves Section33 STATE_DATA[0] head-base63 at world(720,1024). Map32/34 suppress horizontal camera motion. The host adapts the native 0.06 normalized movement step to its SDL graph projection; this is not a native pixel-transform claim.
- Event1's two opcode18 selector18/mode0 commands set neutral markers for matrix(1,1) and (5,1). The second waits in state18; current adapter keeps it active for 60 EffectFunc calls and releases on the 61st. Original `base_flash.png` artwork is not present, so the renderer uses neutral outlines, not fabricated original animation. BGM request track2 is recorded but not played; actual Map32 bgmFade byte1=0 causes no track change. No audio backend is connected.
- Current Windows CI run [52658051403](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52658051403), commit `36bf40b22a8f9c42eaa2f2c5a09878d7a48d1918`: Windows/MSVC x64 build passed; 5/5 CTest passed; headless native progression and Python tests passed; artifact `18203031092` uploaded. This is not a live run on the owner's PC. The current package `hnr-free-map-32-windows-x64.zip` includes PE32+ x64 exe, source DAT, English.lproj and Russian launch instructions.
- Remaining viewer limitations: native EventText animation/process7 presentation, original terrain/map override/effect art, audio output, and wider gameplay/interaction services. The current result is a working Free Map runtime prototype, not a completed playable port.
- **Battle runtime checkpoint:** the engine-owned round calculator now applies casualty losses and preserves the exact pre-reset BASE_DATA +0x1C value through EventCheck(2,4). Ordinary capture selects Map32 Event10/11 for bases11/15; Sally nonzero pending bypasses ordinary capture, while Sally zero-pending cleanup continues through the same EventCheck path. The remaining limitation is that no production AttackAnimation/Scene::Game callback owner is present in this source tree.
- **Portrait integration checkpoint:** all seven original low-name-ID Free Map face resources are now checked into `resources/sdl3/event_text/freemap_faces.zip` in native ID order. Build-time extraction verifies the original CRCs and decodes each source to RGBA. The SDL host uses `resolveCurrentFaceCoordinates()` to select ID0–6 and convert the native normalized crop into source pixels; invalid crops are omitted, not substituted. The face card uses an explicitly labelled SDL projection because exact native `drawLeft()` screen placement has not been imported. The previous missing-file claim is superseded by this checkpoint.
- **Native body-text texture creation — 2026-12-30:** paired ARMv6/ARMv7 `Scene::EventText::changeText()` (V6 VA `0x85A80`, V7 VA `0x84178`) resizes the EventText `boost::vector<boost::shared_ptr<ipl::Texture>>` at `EventText+0x48` to match the supplied `NSString*` line vector, then fills it through `ipl::createTextPtr()` once per line (V6 call PC `0x85C40` → helper VA `0x7F44C`; V7 call PC `0x84338` → helper VA `0x7DBBC`). The helper allocates a 72-byte `ipl::Texture`, calls its constructor and forwards the two integer arguments plus the RGB reference to `Texture::createText()` (V6 VA `0x5A1BC`, V7 VA `0x58C30`), then constructs a `boost::shared_ptr<Texture>` in the caller's hidden result slot. `changeText()` passes first integer `16` on both slices and second integer `1` on ARMv6 / `0` on ARMv7. The complex `ipl::createTextTexture()` path (V6 VA `0xC224`, V7 VA `0xB8FC`) calls UIKit `systemFontOfSize:` with the forwarded size and `sizeWithFont:` for measured string bounds, then uses `NSString` line-range/substrings, `drawAtPoint:withFont:`, `blackColor`, `colorWithRed:green:blue:alpha:`, CoreGraphics bitmap context creation and GL texture upload. `Texture+0x34` is consumed as a 64-bit CGFloat width by `EventText::getTextWidth()` when taking the maximum row width. `EventText::drawMessage()` (V6 VA `0x84F70`, V7 VA `0x83684`) does not create textures; it iterates the prebuilt `+0x48` vector, calls `Texture::bind/filter/drawEff`, and centers all rows from the maximum measured width. The semantic meaning of the second integer (V6 1 / V7 0), exact RGB reference value, CoreGraphics raster/blend/shadow parity and native name-texture creation remain open. No dedicated font file has been identified in the checked resource paths.
- **Windows SDL EventText text raster — 2026-12-30:** `platform/sdl3/windows_event_text_rasterizer.hpp` provides a Win32 GDI adapter using Arial at 16px, UTF-8 conversion, `GetTextExtentPoint32W` measured width and a top-down 32-bit DIB converted into an RGBA glyph-coverage mask. `FreeMapViewHost` caches up to 32 SDL textures, centers the current line block using measured proportional widths, preserves the native 20-unit row step and modulates each line's alpha using the existing +0x1C8 fade. The speaker-name anchor also uses the GDI measured width. Windows links `gdi32`; a Windows-only CTest verifies proportional width (`iiii` vs `WWWW`), UTF-8 Cyrillic, RGBA dimensions/coverage and invalid inputs. This is an expedient Windows presentation approximation of UIKit `systemFontOfSize:16`, not the original UIFont/CoreGraphics rasterizer: exact iOS glyph shapes/metrics, the black/color draw passes, `Rgb` input, second integer arg distinction and native text texture behavior are not claimed. Non-Windows builds retain the existing SDL debug-text fallback.
- **Native EventText+0x16 frame visibility lifecycle — 2026-12-30:** `EventText::draw()` skips both `drawLeft()` and `drawRight()` when +0x16 is nonzero, but continues to `drawMessage()`. Paired ARMv6/ARMv7 `touchEnd()` increments EventText+0xCC and compares the new index with the EventData vector size; if the incremented cursor reaches the end, it writes +0x15=1 and +0x16=1 (V6 PCs `0x86824`/`0x86828`; V7 `0x84F18`/`0x84F1C`). If another EventData row exists, it calls `change(next)` and bypasses those stores. `add()` clears +0x17 at entry and +0x16 at its tail (V6 `0x86920`/`0x86968`, V7 `0x85010`/`0x85054`). `skip()` writes +0x16=1 and +0x15=1 (V6 `0x869DC`/`0x869E0`, V7 `0x850CC`/`0x850D0`). The SDL host now follows the +0x16 lifecycle: a new show/map context and a newly appended EventData record clear suppression, pointer-driven `touchEnd()` sets it only at end-of-vector, and `Game::skip()` sets it regardless of whether a next record remains. A keyboard acknowledgement is kept separate from native pointer `touchEnd()`. The mode selector +0x30 still chooses left/right independently of suppression, so hidden-frame right-layout text retains its right-side body coordinates. The adjacent +0x15 byte is documented but not projected because `EventText::draw()` gates on +0x16. The ninth regression group tests this lifecycle. The full push run on HEAD `32fef845e86b05ed9fc319b7568204c5fed23972` passed Python, native progression, Windows/MSVC, Apple Foundation and Windows CTest 7/7 ([run 52799598048](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52799598048)); the x64 viewer artifact is [18261194002](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52799598048/artifacts/18261194002).
- **Windows verification — EventText frame lifecycle HEAD `32fef845e86b05ed9fc319b7568204c5fed23972`:** Python and full native progression passed, including the 9-group EventText frame/face-coordinate lifecycle regression. Windows/MSVC x64 viewer build passed; Windows CTest passed 7/7 including `event-text-face-coordinates` and `windows-event-text-rasterizer`; Apple Foundation provider/GameApplication build and CTest passed. The Windows viewer artifact is `hnr-sdl3-free-map-viewer-windows-x64` ([artifact 18261194002](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52799598048/artifacts/18261194002)). Full workflow: [52799598048](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52799598048). This validates builds and tests, not a live playthrough.
- **Native EventText::drawRight() and CommonWindow right frame — 2026-12-30:** paired ARMv6/ARMv7 `Scene::EventText::drawRight()` (V6 VA `0x85070`, V7 VA `0x83780`) calls `CommonWindow::drawRightSentence()` (V6 VA `0x9BC98`, V7 VA `0x9A284`). Both slices make six direct `Texture::uv(float,float,float,float)` / `Texture::draw(float,float,float,float)` pairs. The six source/destination rectangles in the 128×128 `window_serihu.png` atlas are `src(88,0,40,32)→dst(4,21,40,32)`, `src(88,32,8,32)→dst(44,21,124,32)`, `src(88,64,40,32)→dst(168,21,40,32)`, `src(8,0,32,112)→dst(4,53,32,112)`, `src(40,0,8,112)→dst(36,53,408,112)`, and `src(48,0,32,112)→dst(444,53,32,112)`. The visible frame bounds are `(4,21,472,144)` and the lower message body is `(36,53,408,112)`. `EventText::drawRight()` then draws face texture +0x9C at `(348,9,124,148)` and the name texture +0x54 centered at `(95,33)` using its measured +0x80 width. The SDL host now switches the six-slice left/right frames from cached EventData word0 (the live +0x30 mode mirror), moves the original portrait to the corresponding native rectangle, and uses the appropriate name center; only the 8-pixel-per-byte debug-font width estimate remains. `EventText::draw()` gates both frame variants on +0x16, then selects `drawLeft()` for +0x30==0, `drawRight()` for +0x30==1, and neither for other values; `drawMessage()` still runs. Paired ARMv6/ARMv7 `EventText::show()` clears +0x16 (V6 PC `0x84780`, V7 PC `0x82E98`), while `touchEnd()`/`add()`/`skip()` contain later stores to +0x16 (V6 PCs `0x86828`/`0x86968`/`0x869DC`; V7 `0x84F1C`/`0x85054`/`0x850CC`). `touchEnd()` writes +0x16=1 only on the last-EventData branch after incrementing +0xCC (V6 PC `0x86828`, V7 PC `0x84F1C`); when another EventData row exists it calls `change(next)` without setting the latch. `add()` explicitly writes +0x16=0 at its tail (V6 `0x86968`, V7 `0x85054`; it also clears +0x17 at entry), and `skip()` writes +0x16=1 (V6 `0x869DC`, V7 `0x850CC`). SDL now mirrors this with `NativeEventTextFrameVisibility`: a new show/map context or an appended EventData record clears suppression; pointer `touchEnd` sets it only at the end of the record vector; `Game::skip()` sets it unconditionally. Keyboard acknowledgement is deliberately not treated as native `touchEnd`. Nine test groups cover both frame variants and this lifecycle. The adjacent +0x15 byte is co-written by touchEnd/skip but is not read by `EventText::draw()` and is not projected. Native glyph raster/blend and the exact `Texture+0x80` speaker-name width remain open.
- **Windows verification — `CommonWindow::drawLeftSentence()` implementation HEAD `c1aae78fd0790584f2dc76dd201614a6dee60074`:** Python suite and the full native progression suite passed, including the 7-group face-coordinate/CommonWindow frame regression. Windows/MSVC x64 viewer build passed, all 6/6 CTest passed including `event-text-face-coordinates`, and artifact `hnr-sdl3-free-map-viewer-windows-x64` was uploaded ([artifact 18253304946](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52785203700/artifacts/18253304946)). This verifies compilation and tests, not a live playthrough.
- **Native CommonWindow::drawLeftSentence() frame — 2026-12-30:** ARMv6 `Scene::CommonWindow::drawLeftSentence()` (VA `0x9BE18`) makes six alternating `ipl::Texture::uv(float,float,float,float)` / `draw(float,float,float,float)` calls. The source/destination pairs in the 128×128 `window_serihu.png` atlas are `src(88,64,40,32)→dst(272,172,40,32)`, `src(88,32,8,32)→dst(312,172,124,32)`, `src(88,0,40,32)→dst(436,172,40,32)`, `src(8,0,32,112)→dst(4,204,32,112)`, `src(40,0,8,112)→dst(36,204,408,112)`, and `src(48,0,32,112)→dst(444,204,32,112)`, all in the native 480×320 stage. The first three destination Y values are `172 - EventText+0x20`; the last three are `204 - EventText+0x20`. Paired ARMv6/ARMv7 EventText::drawLeft call sites pass the negated +0x20 value, and `show()` initializes +0x20 to zero; hence the normal visible layout uses Y=172 and204. ARMv7 has the same float argument setup and source/destination constants at its call site, but its branch targets resolve to shared helper blocks rather than the direct ARMv6 Texture::uv/draw symbols; exact helper equivalence is retained as a caveat rather than claimed as identical calls. SDL now renders the six atlas slices and uses native panel bounds `(4,172,472,144)` with message body `(36,204,408,112)`. The test checks all six source/destination rectangles, +0x20 displacement and output scaling, and now runs both in the headless native suite and Windows CTest. The text glyph raster/blend and native text texture width remain SDL projections.
- **Windows verification — implementation HEAD `0b90c875d644845c803c8da752e591a7303e42dc`:** Python suite and native progression suite passed; the six-group EventText face-coordinate regression passed; Windows/MSVC x64 SDL build passed; all 5/5 Windows CTest passed; the viewer artifact `hnr-sdl3-free-map-viewer-windows-x64` was uploaded ([artifact 18252002630](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52776923730/artifacts/18252002630)). The supplementary Apple Foundation job was still queued at the last check. This validates build and tests, not a live playthrough.
- **Native EventText::drawLeft() geometry — 2026-12-30:** paired ARMv6/ARMv7 `Scene::EventText::drawLeft()` (V6 VA `0x85368`, V7 VA `0x83A6C`) passes EventText+0x38 to `CommonWindow::drawLeftSentence()` (V6 VA `0x9BE18`, V7 VA `0x9A404`) with the negative EventText+0x20 offset. It then draws the selected face texture from EventText+0x9C at native rectangle `(4,160 - +0x20,124,148)`. `EventText::show()` stores zero into +0x20 (V6 PC `0x84798`, V7 PC `0x82EB0`); the paired `EventText::update()` routines contain no write to +0x20, so the normal shown state uses `(4,160,124,148)`. The speaker-name texture at EventText+0x54 is drawn with its measured width from +0x80, centered at x=385 and y=184 - +0x20. SDL now uses the exact portrait destination and the native name center anchor; the label width is projected as `speakerLabel.size()*8` because the SDL fixed debug font is not the native `ipl::Texture` font. Regression tests cover the 480×320 geometry, doubled output scaling and name anchor. `Texture::load()` was also checked in the ARMv7 slice: after the image-loader call it writes the decoded width to Texture+0x2C and height to +0x30. Thus for the confirmed 128×128 `window_serihu.png`, `Texture::uv(CGRect)` divides logical source-pixel coordinates by 128, and the known page-icon crop `(112,112,16,16)` maps to that same PNG pixel rectangle. `CommonWindow::drawLeftSentence()` and `drawRightSentence()` are both connected through six native atlas slices. Native glyph raster/blend remains open.
- **Windows verification — implementation HEAD `ad25b508635d2b0e9f43cec0980eb3e23eb3c3ca`:** Python suite and native progression suite passed; the dedicated EventText face-coordinate regression passed; Windows/MSVC x64 SDL build passed; all 5/5 Windows CTest passed; the viewer artifact `hnr-sdl3-free-map-viewer-windows-x64` was uploaded ([artifact 18250338459](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/52773449664/artifacts/18250338459)). The supplementary Apple Foundation job was still queued at the last check. This validates build and tests, not a live playthrough.


## Historical research status
## libsystem_blocks has no image-load initializer or C++/locale import surface — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_blocks.dylib: universal Mach-O 35,968 bytes; blob SHA-1 04e6143be358833308e6fa3d304431bed042cd90; V6 offset 0x1000, size 15,488, UUID e3b784d21f9131bc8239a6cf706d8774; V7 offset 0x5000, size 15,488, UUID ccc041df3de73eafb7a59e74cdb1702b.
- Both slices depend directly only on libgcc_s.1.dylib and libSystem.B.dylib, and have exactly nine undefined imports: _OSAtomicCompareAndSwapInt, ___sprintf_chk, _free, _malloc, _memcpy, _memmove, _printf, _sprintf and dyld_stub_binder.
- Neither slice contains __mod_init_func, __mod_term_func, __objc_* sections or LC_ROUTINES. No Itanium C++ ABI, locale/ctype/rune, or Objective-C runtime imports are present.
- __NSConcreteStackBlock, MallocBlock, AutoBlock, FinalizingBlock, GlobalBlock and WeakBlockVariable plus block runtime function tables are ordinary __DATA entries. The image defines __Block_use_GC / __Block_use_GC5 / __Block_use_RR, but their presence is not evidence that they execute as constructors; no image-load initializer section exists.
- **Confirmed:** this image contributes no automatic module initializer or Objective-C load callback and no direct C++/locale/rune import path. Full section inventory, identities and symbol census are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Open / next:** trace explicit Block runtime configuration entry points __Block_use_RR, __Block_use_GC and __Block_use_GC5, their direct callers and data writes in both ARM slices. Establish whether the calls only configure block memory-management function pointers on explicit invocation or whether any hidden path reaches them during the dyld/libSystem image-load phase.

## libdnsinfo DNS setup is lazy and both accessors share one pthread_once callback — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libdnsinfo.dylib: universal Mach-O 31,072 bytes; blob SHA-1 935adfefcaa16d64825a20dfae956de16b631847; V6 offset 0x1000, size 14,704, UUID 43a17d1ecb743609b51550c158f3b64b; V7 offset 0x5000, size 10,592, UUID 21415179ffa03f949fa8cc851c6c31c7. Both direct deps only libgcc_s.1.dylib and libSystem.B.dylib; 25 undefined nlist entries; no __mod_init_func, __mod_term_func, __objc_*, LC_ROUTINES, C++ ABI or locale/rune imports.
- _dns_configuration_copy passes __dns_initialized as pthread_once control and ___dns_initialize as callback: V6 control 0x2068 / callback 0x1B6C / pthread_once call PC 0x16A4; V7 control 0x1068 / callback 0x0BCC / call PC 0x0880. The control word is initially 0x30B1BCBA in both slices.
- _dns_configuration_notify_key is a second accessor but shares that exact same control/callback pair: V6 once call PC 0x1BA8 with args 0x2068/0x1B6C; V7 PC 0x0BF0 with args 0x1068/0x0BCC. It then calls local __dns_configuration_notify_key (V6 PC 0x1BAC; V7 0x0BF4), a getter returning the cstring com.apple.system.SystemConfiguration.dns_configuration (V6 string VA 0x1F24; V7 0x0F24). This local function is not a second once callback and does not create a pthread key.
- The shared ___dns_initialize callback only calls pthread_atfork (V6 PC 0x1B84; V7 0x0BD8), registering ___dns_fork_handler as the child handler with no prepare/parent handler. The fork handler clears __dns_server (V6 VA 0x209C; V7 VA 0x109C) in the child. No locale/ctype or C++ facet work occurs in this once callback.
- _dns_configuration_copy later calls _shared_dns_infoGet (V6 PC 0x16C4; V7 0x0892) for Mach IPC and __dns_configuration_server_port (V6 PC 0x173C; V7 0x08DE/0x08E6) for the bootstrap DNS service lookup. These are nested under the explicit DNS configuration API call. Complete literal/argument arithmetic, direct callers and fork reset evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Confirmed:** libdnsinfo has no image-load initializer or C++/locale/rune import surface. Its process-once work is lazy and shared by _dns_configuration_copy and _dns_configuration_notify_key. The callback registers only a fork-child cache reset; the notify-key-named local function is a service-name getter.
- **Open / next:** continue the single libSystem re-export audit with /usr/lib/system/libsystem_blocks.dylib (paired ARMv6/ARMv7), checking image identity, dependencies, module initializer/Objective-C load surfaces and C++/locale/rune imports. Keep exact device-runtime UUID matching and dyld/libdyld sHelpers runtime mismatch Open.

## libsystem_dnssd dispatch source is installed by the explicit DNSServiceSetDispatchQueue API — 2026-12-29

- _DNSServiceSetDispatchQueue extents: V6 0x1C0C–0x1D80; V7 0x1558–0x163C. It obtains the socket via _DNSServiceRefSockFD, creates a dispatch_source_type_read source (V6 PC 0x1CA0; V7 0x15A4), stores it in DNSServiceRef +0x38, stores the supplied queue in +0x3C (V6 store PCs 0x1CA8/0x1CCC; V7 0x15A8/0x15BC), installs an event handler (0x1D00 / 0x15D8), a cancel handler (0x1D34 / 0x15F6), and resumes the source (0x1D3C / 0x15FC). Read-source and stack-block symbol slots: V6 0x8008 / 0x800C; V7 0x6008 / 0x600C.
- Event block captures DNSServiceRef at block+0x14 and calls _DNSServiceProcessResult: V6 block 0x4B3C–0x4B44 tail-branches to 0x472C; V7 block 0x33D4–0x33E0 calls ProcessResult at PC 0x33DA (callee 0x3134). Cancel block captures fd at +0x14 and calls _close$NOCANCEL: V6 PC 0x1D8C; V7 PC 0x1642.
- _DNSServiceRefDeallocate cancels/releases the stored source (V6 PCs 0x3A74/0x3A7C; V7 0x28F4/0x28FA); _DNSServiceProcessResult also cancels/releases it on terminal/error paths (V6 0x4850/0x4858 and 0x492C/0x4934; V7 0x31DA/0x31E0 and 0x3266/0x326C).
- Paired external callers in libsystem_network: V6 _tcp_connection_resolve_srv_result PC 0x1EF8 and ___tcp_connection_start_block_invoke_1 PC 0x234C through stub 0x2AD8; V7 callers 0x139A and 0x1622 through stub 0x1AD8. The dispatch source is therefore attached during explicit DNS/TCP activity, not at image load. No direct internal callers occur within libsystem_dnssd itself.
- **Confirmed:** this is API-time DNS-SD callback/source setup. It is not a constructor or load-time initializer; full source/block ownership, pointer slots and PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Open / next:** continue the single libSystem re-export audit with /usr/lib/system/libdnsinfo.dylib (paired ARMv6/ARMv7), checking image identity, dependencies, module initializer/Objective-C load surfaces and C++/locale/rune imports. Keep exact device-runtime UUID matching and dyld/libdyld sHelpers runtime mismatch Open.

## libsystem_dnssd has no automatic initializer or C++/locale imports — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_dnssd.dylib: universal Mach-O 90,816 bytes; blob SHA-1 d1192a1778e16a72b6f21ba9ed0b4f6641975b67; V6 offset 0x1000, size 45,824, UUID ae5699f9b74334ed851285c403719cb6; V7 offset 0xD000, size 37,568, UUID c7cfe523e2d73521abc01587313ef730.
- Both slices depend directly only on libgcc_s.1.dylib and libSystem.B.dylib, have 55 undefined nlist entries, and have no __mod_init_func, __mod_term_func, __objc_* sections or LC_ROUTINES.
- No Itanium C++ ABI, locale/ctype/rune, or Objective-C runtime undefined imports are present. Dispatch/block imports (__NSConcreteStackBlock, _dispatch_source_type_read, _dispatch_source_create, set_event_handler, set_cancel_handler, cancel, resume, release) belong to the DNS-SD API's asynchronous operations, not a Mach-O initializer.
- **Confirmed:** this image contributes no automatic module initializer or Objective-C load callback and no direct C++/locale/rune import path. This result is bounded to its own sections, undefined symbols and direct load-command dependencies.
- **Confirmed later in this status:** _DNSServiceSetDispatchQueue creates a read dispatch source and event/cancel blocks only during explicit DNS-SD/TCP operations. Paired external callers in libsystem_network are mapped. The active next image is libdnsinfo.dylib; see top section and technical audit for exact callback/lifetime PCs.

## libsystem_info: C rune consumers and lazy API-driven SI/TSD initialization — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_info.dylib: universal Mach-O 429,088 bytes; blob SHA-1 9b4e77a6feb653475bb45997b796afe1ed50a283; V6 offset 0x1000, size 236,832, UUID 4f6432d37d1c3c59a9fa964499304461; V7 offset 0x3C000, size 183,328, UUID 48016be86e3f3cd9aeee1c6590e1ac6f. Both depend only on libgcc_s.1.dylib and libSystem.B.dylib, have 183 undefined nlist entries, no __mod_init_func / __mod_term_func / __objc_* sections, and no C++ ABI undefined imports.
- Both slices import the C rune symbols __DefaultRuneLocale, ___maskrune and ___tolower. The __DefaultRuneLocale non-lazy pointer slots are V6 0x2B084 and V7 0x1E084. ___istype loads the rune pointer and falls back to ___maskrune (V6 call PC 0x12D4; V7 0x1620); _mklower calls ___istype/___tolower; ___ivaliduser_sa also calls ___maskrune/___tolower. This is C rune-table use, not C++ std::ctype facet initialization.
- The __DATA module registry is four 12-byte {name pointer, initializer pointer, cached module instance} records. V6 table _modules.10488 at 0x2B7E0: search→_si_module_static_search (0x14EB0), cache→_si_module_static_cache (0x9BB4), file→_si_module_static_file (0xA098), mdns→_si_module_static_mdns (0x133AC). V7 _modules.11367 at 0x1E7E0 carries the paired Thumb pointers 0xE831, 0x72C5, 0x7619, 0xD589. _si_module_with_name iterates by 12 bytes, invokes the initializer pointer via BLX only when the cached instance at record+8 is null, then caches the returned instance (V6 BLX PC 0x18FE4/store 0x18FEC; V7 BLX 0x111F2/store 0x111F6). The module strings resolve to search/cache/file/mdns.
- These four factories are guarded by dispatch_once and are reached from _si_search or the search module's category-configuration block. _si_search is called by explicit passwd/group/host/network/service/protocol/RPC/filesystem lookup APIs. The four factories are lazy lookup-time module initializers, not Mach-O image constructors. Cache/file callbacks use strdup/calloc; mdns also uses pthread_atfork/getenv; search builds category configuration and parses its search configuration. Exact callback bodies and call PCs: docs/RENDERER_NATIVE_PATH_AUDIT.md.
- A separate libinfo per-thread key is also lazy: _LI_get_thread_info calls pthread_once (V6 PC 0x19144; V7 0x112D6), whose callback __LI_data_init calls pthread_key_create (V6 PC 0x1931C; V7 0x113FC) with destructor __LI_data_free. The key storage is __info_key (V6 0x2C1A0 / V7 0x1F1A0), success flag __info_key_ok (V6 0x2C19C / V7 0x1F19C), once control __info_key_initialized (V6 0x2B81C / V7 0x1E81C). This is separate from the C locale TSD key 10 and std::ctype<char>::id.
- **Confirmed:** this image has no automatic image initializer and no C++ ABI imports; it does use the C rune table in selected C-classification helpers and has two independent lazy API/runtime initialization paths (the SI module registry and libinfo TSD key). No path traced here assigns std::ctype<char>::id.
- **Confirmed later in this status:** libsystem_dnssd has no image-load initializer or Objective-C load section and no C++/locale/rune imports. The active next boundary is the API-time DNS-SD dispatch-source callback path; see the top section and technical audit.

## libsystem_sandbox has no automatic initializer or C++/locale import surface — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_sandbox.dylib: universal Mach-O 30,896 bytes; blob SHA-1 944a171a97f18720376271349126a5dad015a317; V6 UUID 596d0e229a4436c5a16cb3c4e2fa4d6f; V7 UUID f47c01d627853b328e088b3fdd08e87d.
- Both slices have 12 load commands, direct dependencies only on libgcc_s.1.dylib and libSystem.B.dylib, no __mod_init_func / __mod_term_func / __objc_* sections and no LC_ROUTINES.
- Both slices have exactly 12 undefined nlist entries (same list): ___error, ___sandbox_ms, ___strcpy_chk, _asprintf, _dlclose, _dlerror, _dlopen, _dlsym, _free, _malloc, _strerror, dyld_stub_binder. No Itanium C++ ABI, locale/ctype/ios_base/stream/rune, or Objective-C runtime imports.
- _sandbox_init_internal (V6 0x1578–0x1C58; V7 0x0820–0x0C7C) has exactly three direct callers in each slice: _sandbox_init_with_extensions, _sandbox_init_with_parameters and _sandbox_init. Paired caller PCs: V6 0x1C74, 0x1C9C, 0x1CC4; V7 0x0C8A, 0x0CAA, 0x0CC6. The helper uses dlopen/dlsym/dlerror/asprintf for the sandbox service; it is API-reached, not an image constructor.
- **Confirmed:** this image contributes no automatic module initializer or Objective-C load callback and no direct C++/locale/rune import path. The result is bounded to this image's own sections, undefined symbols and direct caller graph.
- **Confirmed later in this status:** libsystem_info has no image constructor and no C++ ABI imports. It does use C rune helpers, but the four SI module factories and its thread key are lazy API/runtime paths, not load-time C++ locale initialization. The active next image is libsystem_dnssd.dylib; see the top section and technical audit for exact table entries, pointers and PCs.

## libsystem_network TCP callback/source setup occurs on explicit start/address path — 2026-12-29

- _tcp_connection_create_with_hostname, _tcp_connection_create_with_service, _tcp_connection_create and _tcp_connection_start are external text symbols; _tcp_connection_allocate is the lower allocation helper. Allocation sets up connection context and a serial dispatch queue, not dispatch sources.
- _tcp_connection_start submits the asynchronous start block. The resolver/address/socket-completion path reaches _tcp_connection_prepare_complete, which creates two dispatch sources, builds stack Block literals and installs event/cancel/timer handlers before resuming the sources.
- Paired PCs: dispatch_source_create V6 0x2588/0x2654; V7 0x178E/0x180C. Event handler setters V6 0x25DC/0x2704; V7 0x17C2/0x1872. Cancel handler V6 0x2610; V7 0x17E0. Timer setup V6 0x26C4; V7 0x184E. dispatch_resume V6 0x270C/0x2714; V7 0x1878/0x187E.
- **Confirmed:** this setup occurs after the explicit asynchronous TCP start/address path reaches socket completion; libsystem_network has no module initializer or Objective-C load surface to trigger it automatically. The APIs register stack-block callbacks for later dispatch events; registration itself does not execute those callbacks. No direct locale/rune/ctype, ios_base/stream or std::ctype<char>::id path was found in the traced functions.
- **Open:** exact ARMv7 stack-block-to-invoke mapping and whether another image explicitly invokes a public TCP start API during its own startup remain unresolved. Keep conclusions local to this API-time path.
- **Next:** inspect /usr/lib/system/libsystem_sandbox.dylib in ARMv6/ARMv7 for module initializers, Objective-C load surfaces and C++/locale/rune imports. Full PCs and bounded call graph: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## libsystem_network has no automatic initializer or C++/locale import surface — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_network.dylib: universal Mach-O 47,168 bytes; blob SHA-1 4fccfb839c68d114dbbedb38685ca37d0aa29211; V6 UUID 52bafe18513a3da1b773410e0bdce71e; V7 UUID 39bf0f48bd8539169a77f8f61cdcd4c9.
- Both slices depend on libdispatch, libdyld, libsystem_blocks, libsystem_c, libsystem_dnssd, libsystem_info and libsystem_kernel; neither has __mod_init_func, __mod_term_func or __objc_* sections.
- Both have 47 undefined symbols (identical names): DNS-SD, Block copy/release, dispatch queue/source/timer, getaddrinfo/freeaddrinfo, socket/connect/recv/send/setsockopt and memory/string helpers. No C++ ABI, std::locale/ios_base/stream/ctype facet, __DefaultRuneLocale/___maskrune/___tolower, setlocale or _loadlocale imports.
- **Confirmed:** this image contributes no automatic constructor/Objective-C load callback and no direct C++/locale/rune import path. Its dispatch/Blocks/DNS-SD dependencies support explicit networking API operations.
- **Confirmed later in this status:** the local TCP creation/start/address path and dispatch-source setup are traced; source/event/cancel/timer callbacks are installed in _tcp_connection_prepare_complete after explicit start, not by an image initializer. Exact V7 stack-block callback mapping and cross-image early API calls remain Open. The next re-export audit target is libsystem_sandbox.dylib.

## libsystem_dnssd has no automatic initializer or C++/locale import surface — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_dnssd.dylib: universal Mach-O 90,816 bytes; blob SHA-1 d1192a1778e16a72b6f21ba9ed0b4f6641975b67; V6 UUID ae5699f9b74334ed851285c403719cb6; V7 UUID c7cfe523e2d73521abc01587313ef730.
- Both slices depend on libgcc_s.1.dylib and libSystem.B.dylib and have no __mod_init_func, __mod_term_func or __objc_* sections.
- Both slices have 55 undefined symbols (identical names). They include Block/dispatch, pthread mutex, Mach IPC, socket and memory helpers, but no Itanium-mangled C++/locale/ctype/stream/rune imports, no setlocale/_loadlocale and no named C++ ctype-ID resolver.
- **Confirmed:** this image contributes no automatic constructor or Objective-C load callback; its Block/dispatch dependencies serve explicit DNS-SD APIs. No direct C++/locale/rune route is present in its imports.
- **Confirmed later in this status:** libsystem_network has no module initializer or ObjC load surface, and its 47 imports contain no C++/locale/rune path. The current bounded follow-up is to inspect its local TCP connection creation functions and block/callback setup for API-time versus load-time registration; see the top section.

## libsystem_info's C rune calls are confined to DNS/resolver and user-validation helpers — 2026-12-29

- The __DefaultRuneLocale non-lazy pointer cell is V6 0x2B084 and V7 0x1E084. Three duplicated local ___istype functions in each architecture compute that cell, load the rune-locale pointer, index its runetype table at structure offset +0x34, and fall back to ___maskrune for non-ASCII input. Exact instruction PCs/literal offsets: docs/RENDERER_NATIVE_PATH_AUDIT.md.
- ___maskrune callsites: V6 PCs 0x12D4, 0x4A74, 0x574C (three ___istype copies) and 0x2454C (___ivaliduser_sa); V7 PCs 0x161E, 0x3AC6, 0x44DE and 0x18656. ___tolower callsites: V6 0x14A4 (_mklower), 0x24564 (___ivaliduser_sa); V7 0x175C and 0x18664.
- The three ___istype copies are reached by DNS/resolver functions _dn_expand/_mklower, _res_init and ___hostalias. _mklower is reached from _dn_comp. ___ivaliduser_sa is reached by ___ivaliduser, _iruserok_sa and ___ivaliduser_af. Exact incoming caller PCs are listed in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Confirmed:** libsystem_info contains real C BSD rune-locale operations in ordinary DNS/resolver and rhosts/user-validation APIs. Its own image has no __mod_init_func or ObjC initializer surface, and the traced libSystem initializer does not directly call these routines. This is not a C++ std::ctype<char>::id operation.
- **Open:** another system image or caller could explicitly invoke _res_init/DNS/user-validation functions during its own startup; cross-image reachability is not exhaustively ruled out by the local trace. Keep the dyld/libdyld sHelpers runtime mismatch and device UUID pairing Open.
- **Next:** inspect /usr/lib/system/libsystem_dnssd.dylib in both ARM slices for initializer/Objective-C surfaces and any direct C++/locale/rune path. Keep this as the single active re-exported-image boundary.

## libsystem_info has no automatic initializer but imports BSD rune helpers — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_info.dylib: universal Mach-O 429,088 bytes; blob SHA-1 9b4e77a6feb653475bb45997b796afe1ed50a283; V6 UUID 4f6432d37d1c3c59a9fa964499304461; V7 UUID 48016be86e3f3cd9aeee1c6590e1ac6f.
- Both slices have 12 load commands, depend on libgcc_s.1.dylib and libSystem.B.dylib, and have no __mod_init_func, __mod_term_func or __objc_* sections.
- Both slices have 183 undefined symbols and import __DefaultRuneLocale, ___maskrune and ___tolower. They do not import Itanium-mangled C++/std::locale/ios_base/stream/ctype facet helpers, setlocale, _loadlocale or a named C++ ctype-ID resolver.
- **Confirmed:** this library does not add its own automatic module initializer or Objective-C load callback. Its C rune imports are real and potentially relevant to locale/rune behavior, but import presence alone does not establish process-startup reachability or C++ facet-ID assignment.
- **Confirmed later in this status:** the C rune references map to three ___istype copies and the DNS/resolver/user-validation routines; none is called by a libsystem_info module initializer (there is no initializer) or by the traced libSystem initializer. The next re-export audit target is libsystem_dnssd.dylib. Cross-image startup reachability remains Open.

## libsystem_blocks re-export has no automatic initializer or early C++/locale path — 2026-12-29

- Pinned iPhoneOS4.3 /usr/lib/system/libsystem_blocks.dylib: universal Mach-O 35,968 bytes, SHA-1 04e6143be358833308e6fa3d304431bed042cd90; V6 UUID e3b784d21f9131bc8239a6cf706d8774; V7 UUID ccc041df3de73eafb7a59e74cdb1702b. libSystem.B.dylib re-exports this image in both slices.
- Neither slice has __mod_init_func, __mod_term_func or __objc_* sections. Its undefined imports are _OSAtomicCompareAndSwapInt, ___sprintf_chk, _free, _malloc, _memcpy, _memmove, _printf and _sprintf; no C++ mangled, locale, ctype, rune, ios_base or stream imports are present.
- __Block_use_RR is an explicit no-call setter: V6 0x1040–0x105C stores r0 to __Block_retain_object (0x234C) and r1 to __Block_release_object (0x233C); V7 0x143C–0x1454 performs the same stores. It is not in a module initializer and neither the traced libSystem nor libdispatch early initializer calls it. __Block_use_GC5 similarly explicitly forwards to __Block_use_GC; neither is an automatic constructor.
- libdispatch imports __Block_copy and __Block_release through the libSystem re-export for ordinary block ownership operations, but these imports do not form an early initializer call. The libSystem initializer and _libdispatch_init do not call __Block_use_RR, __Block_use_GC or __Block_use_GC5.
- **Confirmed:** this Blocks runtime image contributes no automatic module initializer, Objective-C load callback, C++ startup constructor or locale/ctype path to the early chain. Its callback setters require explicit calls. This result is bounded to libsystem_blocks and the exact libSystem/libdispatch initializer path.
- **Confirmed later in this status:** libsystem_info has no __mod_init_func or ObjC initializer surface in either slice, but imports __DefaultRuneLocale / ___maskrune / ___tolower. The active next task is to trace those V6/V7 callsites and data references for startup reachability; do not treat them as C++ facet-ID operations.

## libdispatch early init registers static TSD cleanup keys 20–22 — 2026-12-29

- Pinned iPhoneOS 4.3 /usr/lib/system/libdispatch.dylib: 170,448-byte universal Mach-O, SHA-1 34f4411670891597bce0989fcc6f1854d8131239; ARMv6 UUID 6bfd5efd048e37198b83dbdcf7c78fd6; ARMv7 UUID 9a0511ad5ebc3db898f1f49ed1a73d34. Neither slice has __mod_init_func. libSystem's final initializer call resolves directly to _libdispatch_init in V6 and through the V7 export resolver (stub 0xC728, resolver 0xB701) to mp/up variants.
- Every implementation calls _pthread_key_init_np three times with fixed static key IDs 20, 21 and 22. V6 call PCs 0x2F7C/0x2F8C/0x2F9C; V7 mp 0x2D5A/0x2D66/0x2D70; V7 up 0x7E96/0x7EA2/0x7EAC. The provider in libsystem_c stores destructor pointers in the static pthread TSD destructor table under a lock; these are not dynamic pthread_key_create calls.
- Registered callbacks: V6 keys20/21/22 -> __dispatch_queue_cleanup / _dispatch_release / __dispatch_cache_cleanup; V7 mp -> __dispatch_queue_cleanup / NULL / __dispatch_cache_cleanup; V7 up -> __dispatch_queue_cleanup / _dispatch_release$VARIANT$up / __dispatch_cache_cleanup. Exact callback bodies and pointer cells: docs/RENDERER_NATIVE_PATH_AUDIT.md.
- The ARMv7 resolver reads fixed flag byte 0x40000021 and tests bit 0x80: clear selects mp (pointer cell 0xF4D4 -> 0x2D51), set selects up (0xF4D8 -> 0x7E8D). The flag's meaning and exact device runtime variant are Open.
- **Confirmed:** registration occurs in _libdispatch_init; the three cleanup callbacks are stored for later per-thread TSD destruction and are not called at registration time. The traced _libdispatch_init variants and _pthread_key_init_np helper have no direct setlocale/xlocale, rune/ctype, ios_base/stream or std::ctype<char>::id path. This result is bounded to the early initializer and registration helper.
- **Confirmed later in this status:** libsystem_blocks is re-exported by libSystem but has no __mod_init_func, ObjC load surface, C++ imports or locale/ctype route. Its __Block_use_RR is explicit-only callback configuration. The active next boundary is libsystem_info.dylib; see the top section and docs/RENDERER_NATIVE_PATH_AUDIT.md.

## dyld's five module initializers traced: container globals, stack guard and emergency mutex — 2026-12-29

- Pinned iPhoneOS 4.3 dyld executable has exactly five __mod_init_func entries in both slices. The three C++ static-init TUs initialize dyld-owned containers and register destructors with ___cxa_atexit; the mapped objects are sAllImages, sImageRoots, sImageFilesNeedingTermination, sImageFilesNeedingDOFUnregistration, sAddImageCallbacks, sRemoveImageCallbacks, sSingleHandlers, sBatchHandlers, sDylibOverrides, sImageInfos, sImageUUIDs, fgDynamicImageReExports and fgInterposingTuples. Exact per-architecture PCs and destructor wrappers are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- The third mod-init entry is ___guard_setup, with direct _strncmp and _arc4random calls in both slices. The fifth initializes the global emergency_mutex by resolving the indirect constructor pointer to __gnu_cxx::__mutexC2Ev (V6 body 0x2FE189B0, object 0x2FE4E964; V7 body 0x2FE18C50, object 0x2FE4D964). The constructor copies initialized mutex state and has no direct calls; later lock/unlock methods are separate paths.
- **Confirmed:** these five entries are real C++/system startup, but the traced objects are dyld/ImageLoader container state and the emergency mutex. None calls setlocale/xlocale, accesses rune/ctype state, invokes ios_base/stream initialization, assigns std::ctype<char>::id, or fills libdyld's sHelpers fields. This is a bounded result for these five module initializers, not a global negative for all dyld callbacks or system libraries.
- **Confirmed later in this status:** _libdispatch_init now has a paired ARMv6/ARMv7 trace; it registers static TSD destructor slots 20–22 through _pthread_key_init_np. It has no direct locale/ctype/facet path. The next re-exported image is libsystem_blocks.dylib; see the top section and docs/RENDERER_NATIVE_PATH_AUDIT.md.

## dyld thread-helper lookup is registered; pinned libdyld helper slots remain zero — 2026-12-29

- dyld local symbol __ZL10dyld_funcs is at V6 0x2FE27494 / V7 0x2FE26494. Its entry 15 maps the exact lookup string __dyld_register_thread_helpers to the Thumb function pointer V6 0x2FE081B5 (body 0x2FE081B4) / V7 0x2FE083E5 (body 0x2FE083E4). The lookup function is present in both executable dyld slices.
- The libdyld __ZL8sHelpers table passed at VA 0x2054 is version 8, but words at table+0x2C (0x2080) and table+0x30 (0x2084) are zero in both ARM slices. There are no section relocations, LC_DYSYMTAB external/local relocation records, dyld bind/lazy-bind entries, or rebase opcodes for either slot. Lazy bindings for _pthread_key_create and _pthread_setspecific instead target __la_symbol_ptr entries 0x2024 and 0x203C.
- dyld registerThreadHelpers checks version>4 and invokes table+0x2C via BLX without a null check (V6 PC 0x2FE081D8; V7 0x2FE08408). ___Unwind_SjLj_SetThreadKey later invokes table+0x30 via BLX (V6 PC 0x2FE08C44; V7 0x2FE08E76). Thus the pinned SDK images show a real binary-level inconsistency; do not claim the callback actually executes successfully on a device until the runtime image pairing / missing field population is resolved.
- The dyld __DATA,__mod_init_func section is 0x14 bytes with five entries in both slices: V6 0x2FE07A24 (CoreSymbolication unload image global init), 0x2FE0950C (addImagesToAllImages global init), 0x2FE095DC (___guard_setup), 0x2FE0BF80 (ImageLoader shared-cache static init), 0x2FE18BA0 (emergency_mutex static init); V7 paired targets 0x2FE07D04, 0x2FE097BC, 0x2FE0988C, 0x2FE0BFC0, 0x2FE18D9C.
- **Confirmed later in this status:** the complete five-entry dyld __mod_init_func table is now traced; its C++ entries initialize only dyld/ImageLoader container globals and emergency_mutex. ___guard_setup is stack-canary setup. None writes libdyld sHelpers or reaches locale/ctype/rune/ios_base/stream initialization. _libdispatch_init has also been traced in the top section.

## libdyld thread-helper registration resolved; TLV initializer is a return stub — 2026-12-29

- Pinned iPhoneOS 4.3 libdyld.dylib: universal Mach-O 42,176 bytes; blob de169454d0c7ec08a0130e19e8d6672bd107afd5; ARMv6 UUID 82131c729088313ead186fc36d16fbcd; ARMv7 UUID 41a7b5e5d9983449ab33affed0f635ad.
- __dyld_initializer (V6 0x1840; V7 0x1940) calls dyldGlobalLockInitialize, looks up the exact cstring __dyld_register_thread_helpers (VA 0x1FA4), and, if found, calls the returned function pointer with the LibSystemHelpers table at VA 0x2054. The table's first word is version 8 in both slices.
- The executable dyld (blob 4e00d5710638ce5c8bca2559633fc94a55a2df4c; V6 UUID 052095a806f33890bdeea9f444024d7b; V7 UUID bb9bfc7d242331d29a79adf7ef7aaa18) contains __ZL21registerThreadHelpersPKN4dyld16LibSystemHelpersE at V6 0x2FE081B4 and V7 0x2FE083E4. Both are 60-byte Thumb functions, including the ARMv6 slice. They store the helper-table pointer, set a registration flag, check table version >4 and call an indirect callback from table offset +0x2C; on a zero return they pass the resulting key to ___Unwind_SjLj_SetThreadKey (V6 call PC 0x2FE081E0; V7 0x2FE0840E).
- **Open:** the static SDK word at libdyld VA 0x2080 (helper table +0x2C) is zero, so its runtime callback target must be resolved from the Mach-O relocation/binding records before naming it. Do not assume pthread_key_create from the two-argument call shape.
- **Confirmed:** _tlv_initializer in libdyld is exactly one return instruction in both slices (V6 VA 0x1B64, A32 word 0xE12FFF1E; V7 VA 0x1B64, Thumb halfword 0x4770). Its __text section ends immediately after it; it performs no TLS allocation or callback registration. Adjacent _dyld_register_tlv_state_change_handler (0x1B5C) and _dyld_enumerate_tlv_storage (0x1B60) are also return-only stubs.
- **Open / next:** decode ARMv6/ARMv7 LC_DYSYMTAB relocation records affecting libdyld __DATA,__data VA 0x2080, identify and trace the helper callback, then trace ___Unwind_SjLj_SetThreadKey. Inspect dyld's own __mod_init_func list as the next separate startup boundary. Full paired evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## libSystem ___keymgr_initializer registers DWARF2 dyld image hooks — 2026-12-29

- Internal libSystem.B.dylib initializer: ARMv6 ___keymgr_initializer 0x1368–0x13B8; ARMv7 0x14C4–0x14FC. It calls __keymgr_get_and_lock_processwide_ptr and __keymgr_set_and_unlock_processwide_ptr with process-wide key 0x12E, then registers two dyld callbacks.
- Registered callbacks: _dwarf2_unwind_dyld_add_image_hook (V6 0x13B8; V7 0x14FC) via __dyld_register_func_for_add_image; _dwarf2_unwind_dyld_remove_image_hook (V6 0x33BD8; V7 0x2BCB4) via __dyld_register_func_for_remove_image.
- The add-image callback allocates a 0x28-byte bookkeeping record with calloc and links it through keymgr process-wide pointer helpers. The remove-image callback removes the record and uses ___cxa_finalize, _dladdr, keymgr lock/unlock helpers, an indirect callback/destructor path, _abort and _free. ___cxa_finalize belongs to image removal, not the early initializer/add-image registration path.
- **Confirmed:** this is DWARF2 unwind metadata bookkeeping for dyld image add/remove notifications; the initializer and traced add-image callback do not call setlocale, xlocale, rune/ctype initialization, std::locale/ios_base, stream constructors or facet-ID resolvers. Do not treat the remove-image ___cxa_finalize call as an early constructor.
- **Confirmed later in this status:** __dyld_initializer in libdyld and the dyld thread-helper registration entry are now traced; see the top section and docs/RENDERER_NATIVE_PATH_AUDIT.md. The unresolved helper callback relocation and dyld __mod_init_func list are the active next boundary.

## libsystem_c _pthread_init fully traced before ___libc_init — 2026-12-29

- Pinned iPhoneOS 4.3 libsystem_c image: universal Mach-O 1,416,256 bytes; blob SHA-1 9441b388a5666afd54b01a950b77649e40b7fb5e; V6 UUID 7eff3c4d4a943901aee81beef2b02406; V7 UUID a7077267b6743ed3bbdd86d4380c75d9.
- _pthread_init exact entries: V6 0x33198; V7 0x32BF8. Its paired call census includes _pthread_attr_init, __pthread_set_self, __pthread_keys_init, __pthread_create, _mig_init, ___bsdthread_register and ___thread_selfid plus Mach/sysctl setup. Full PCs and targets are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- _pthread_init passes the primary __thread record as non-null r0 to __pthread_set_self: V6 record 0x892F4 (PC 0x3326C); V7 record 0x8848C (PC 0x32C8A). The wrapper stores its self pointer at record+0x48 and invokes the low-level thread-pointer setter. Its separate null-input fallback may zero the record under a condition, but that fallback is not taken by _pthread_init.
- Low-level ___pthread_set_self is four instructions ending in svc #0x80 (V6 VA 0x35DD4; V7 VA 0x34BC8). __pthread_keys_init (V6 0x60E2C; V7 0x5EBBC) compares ___pthread_tsd_first with 1; the actual static value is 10, so it returns without rewriting the TSD range. Static first/start/end/max values are 10/0x100/0x300/10 in both slices.
- Neither _pthread_init, __pthread_set_self nor __pthread_keys_init directly references ___global_locale, ___locale_key, ___c_locale, __CurrentRuneLocale, __DefaultRuneXLocale or std::ctype<char>::id. The C locale key 10 is used later by ___xlocale_init inside ___libc_init, a distinct later startup step.
- **Confirmed:** pre-app pthread/TLS startup installs the main thread pointer and uses a statically populated TSD range; it does not allocate or resolve the public C++ ctype facet ID. The earlier overly broad wording that the wrapper always clears the record is corrected: the actual _pthread_init caller provides a non-null record and takes the self-pointer store/syscall path, not the null-input bzero fallback.
- **Confirmed later in this status:** ___keymgr_initializer and both registered DWARF2 image callbacks are now traced; see the top section and docs/RENDERER_NATIVE_PATH_AUDIT.md. The remaining next step is __dyld_initializer.

## libSystem _bootstrap_init provider identified and traced — 2026-12-29

- Exact provider: iPhoneOS 4.3 /usr/lib/system/liblaunch.dylib, universal Mach-O 96,528 bytes; blob SHA-1 0cd40fe4006923258243a196bcf0a57e83b4cbd2. ARMv6 UUID 2efd5c005dbb31419582046694877654 (offset 0x1000, size 51,584); ARMv7 UUID f5ccc8234aea3ebd9a88bd37f0fa23ae (offset 0xE000, size 39,184).
- Both slices have 13 load commands, 10 sections, no __mod_init_func, no __mod_term_func, no __objc_* sections and no LC_ROUTINES. Direct dependencies are libgcc_s.1.dylib and libSystem.B.dylib. Each has 68 undefined imports; no Itanium-mangled C++ imports, locale/ctype/setlocale/streambuf helpers or direct libstdc++ dependency.
- Exact _bootstrap_init: V6 0x4C40–0x4C6C; V7 0x314C–0x316C. Stub-table mapping resolves calls to _task_self_trap, _task_get_special_port and _abort in both architectures.
- The function sets TASK_BOOTSTRAP_PORT (literal 4) and passes the current task port plus &_bootstrap_port to task_get_special_port. The output globals are V6 _bootstrap_port 0x914C and V7 0x614C, both zero-initialized. SDK header usr/include/mach/task_special_ports.h confirms TASK_BOOTSTRAP_PORT=4 and task_get_bootstrap_port expands to this task_get_special_port call.
- Return code zero skips the fatal path and returns normally with the bootstrap port stored; nonzero calls abort. **Confirmed:** this early path initializes the task's Mach bootstrap port only; it has no locale/rune/C++ facet-ID action.
- **Confirmed later in this status:** the _pthread_init provider and paired call path are now traced; see the top section and docs/RENDERER_NATIVE_PATH_AUDIT.md. This earlier entry records the historical next-step before that trace.


## libSystem umbrella initializer traced to libsystem_c — 2026-12-29

- Pinned iPhoneOS 4.3 image: usr/lib/libSystem.B.dylib, complete universal Mach-O 631,232 bytes; blob SHA-1 430d0f42111821fbb95b095d37f1e7a0293249d2. ARMv6 UUID 4f0e30bd1b4232378b86c802a246b31f (offset 0x1000, size 328,288); ARMv7 UUID 33dcf9a403ae3fd5971d6030ada2fcab (offset 0x52000, size 295,360).
- Both slices have 26 load commands, 12 sections and one __mod_init_func entry: ARMv6 0x1280 (_libSystem_initializer), ARMv7 raw 0x1421 → Thumb target 0x1420. No __mod_term_func, no __objc_* sections, no LC_ROUTINES, no direct C++ imports and no libstdc++ dependency.
- libSystem has no LC_LOAD_DYLIB commands; it has 16 LC_REEXPORT_DYLIB entries, including /usr/lib/system/libsystem_c.dylib. The exact full re-export list and paired section tables are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- The initializer's confirmed call order in both slices is __libkernel_init → _bootstrap_init → _mach_init → _pthread_init → ___libc_init → ___keymgr_initializer → __dyld_initializer → _libdispatch_init. Paired call PCs/targets: V6 0x1300/1304/1308/130C/1330/1334/1338/133C; V7 0x146C/1470/1474/1478/148C/1490/1494/1498.
- **Confirmed:** libSystem itself adds no direct C++/ctype/locale-ID call. Its early initializer explicitly enters the re-exported libc layer through ___libc_init; this is the next real code path to audit.
- **Open / next:** trace the seven ___libc_init callees in libsystem_c through their smallest relevant bodies/callees, with priority on the unsymbolized internal targets; determine whether any reaches setlocale or ctype/rune initialization. Other libSystem re-exported images and exact SDK-vs-device UUID matching remain open.

## libgcc_s.1.dylib has no early initializer or C++ locale route — 2026-12-29

- Pinned iPhoneOS 4.3 image: usr/lib/libgcc_s.1.dylib, universal Mach-O 56,144 bytes; blob SHA-1 efcb18baa85029e063cac6511554b441fce6f8f9.
- ARMv6 UUID 3fad368231a939018623ab94b13df8f4 (offset 0x1000, size 27,760); ARMv7 UUID a2631ac302f4310dae8367939e16b7c2 (offset 0x8000, size 23,376). Both slices have 11 load commands, 8 sections, no __mod_init_func, no __mod_term_func and no __objc_* sections.
- Undefined imports: 17 (V6), 16 (V7), no Itanium-mangled C++ imports and no locale/ctype/ios_base/streambuf helpers. No direct libstdc++ dependency.
- Direct dependency in both slices: libSystem.B.dylib. **Confirmed:** libgcc_s itself adds no early C/C++ initializer, Objective-C +load registration, termination callback or direct ctype/locale-ID route.
- **Open / next:** trace the seven ___libc_init callees in libsystem_c through their smallest relevant bodies/callees; the remaining process-wide image/callback closure and SDK-vs-device UUID matching remain open. Full exact identity and section evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## liblockdown.dylib exact SDK image has no early C++ or Objective-C startup — 2026-12-29

- Resolved the actual pinned SDK file at usr/lib/liblockdown.dylib (not a Lockdown.framework path); complete universal Mach-O 157,712 bytes; blob SHA-1 6c1712a7202bf44c5e3be788e46d7850bef2e12a.
- ARMv7 UUID 14c89b7346433c1f8675f454531f6ca3 (offset 0x1000, size 71,664); ARMv6 UUID 811f722bd9ce398e80c0eb378107ea99 (offset 0x14000, size 75,792). Both slices have 15 load commands, 12 sections, no __mod_init_func, no __mod_term_func, no __objc_* sections and no LC_ROUTINES.
- Both undefined-symbol tables contain 136 entries, no Itanium-mangled C++ imports, no locale/ctype/ios_base/streambuf helpers, no setlocale and no direct libstdc++ dependency.
- Locale-named exports _kLockdownLocaleKey, _kLockdownSupportedLocalesKey and _kLockdownUserSetLocaleKey are static protocol-key data, not facet IDs or initialization routines.
- **Confirmed:** liblockdown itself adds no early C/C++ initializer, Objective-C +load registration, termination callback or direct ctype/locale-ID route. Direct dependencies are MobileKeyBag, CoreFoundation, Security, libgcc_s and libSystem.
- **Open / next:** inspect /usr/lib/system/libsystem_kernel.dylib via the __libSystem_initializer → __libkernel_init edge; indirect calls from other system images and exact SDK-vs-device UUID matching remain open. Full exact identity, section and symbol evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## libicucore has a C++ ABI edge but no startup initializer — 2026-12-29

- Pinned iPhoneOS 4.3 image: usr/lib/libicucore.A.dylib, universal Mach-O 3,298,416 bytes; blob SHA-1 ab98cd5e4469f1dcc83c1f5a51adb1ffacb4d464.
- ARMv7 UUID bada0c2725bb31a483d5adf9aaf1f8df (offset 0x1000, size 1,638,208); ARMv6 UUID 7a3c3c7dc5ac3bb285938bf6f4b9610f (offset 0x194000, size 1,643,632). Both slices have 13 load commands, 10 sections, no __mod_init_func, no __mod_term_func, no __objc_* sections and no LC_ROUTINES.
- ICU directly loads libstdc++.6.dylib and imports six C++ ABI symbols for RTTI vtables and allocation/deallocation; it has no direct std::locale/ctype/ios_base/streambuf helpers. It also imports C _setlocale and __DefaultRuneLocale.
- **Confirmed:** ICU itself contributes no pre-app C/C++ initializer or Objective-C +load registration; the libstdc++ load dependency only invokes the runtime's already-audited nine module initializers. The moneypunct guard writes remain separate from ctype<char>::id.
- Direct `_setlocale` is in ICU's private shared locale helper (V6 PC `0x20708`, V7 `0x20200`); the helper is called from `_uprv_getDefaultLocaleID` with `LC_MESSAGES=6` and `_uprv_getDefaultCodepage` with `LC_CTYPE=2`. In both cases the second argument is NULL, so these calls query the current C locale rather than changing it. `_nl_langinfo` is called from `_uprv_getDefaultCodepage` (V6 `0x207E2`, V7 `0x202CE`) with `CODESET=0` on the uncached path. `___maskrune` / `___toupper` callsites belong to plugin-path, locale-keyword and collation APIs. These are runtime API call paths, not ICU module initializers.
- CoreFoundation's paired `LC_ROUTINES` path was separately checked: `___CFInitialize` → `___CFStringInitializeSystemEncoding` → `_CFStringGetSystemEncoding` uses CF-local `_CFStringEncodingGetConverter` → `___CFGetConverter`; the latter has no direct ICU stub or indirect-BLX target. No direct ICU import callsite was found in the inspected `___CFOAInitialize`, `___CFInitialize` or system-encoding initializer path. This excludes the proposed direct CF image-initializer → ICU locale/default-codepage edge for the pinned SDK.
- **Open / next:** inspect `liblockdown` in the pinned SDK only if an exact binary is present; continue remaining system-image and untraced-indirect-call closure, AppSupport call paths and exact SDK-vs-device UUID matching. AppSupport itself has no `__mod_init_func` or non-lazy Objective-C load lists; its ordinary class/category metadata does not establish an early `+load` callback.
- Full exact sections, symbols, dependency identities and the paired libstdc++ trace are in docs/RENDERER_NATIVE_PATH_AUDIT.md.

## libsqlite3 has no own initializer or C++ runtime edge — 2026-12-29

- Pinned iPhoneOS 4.3 image: usr/lib/libsqlite3.dylib, universal Mach-O 884,912 bytes; blob SHA-1 7b4ab683160c9baf61512268990ccdd0ce3a9bbd.
- ARMv6 UUID 561f3469373535b88723584b6415443c (offset 0x2000, size 508,784); ARMv7 UUID 8a41cc6a6d9332308bc415d27577fd24 (offset 0x80000, size 360,624). Both slices have 12 load commands, 10 sections, no __mod_init_func, no __mod_term_func and no __objc_* sections.
- Both undefined-symbol tables contain 89 entries; no Itanium-mangled C++ imports, no locale/ctype/ios_base/streambuf helpers and no direct libstdc++ dependency.
- Direct dependencies: libgcc_s and libSystem. **Confirmed:** sqlite3 itself adds no early C/C++ initializer, Objective-C class/category metadata, termination callback or direct ctype/locale-ID route.
- **Open / next:** inspect libicucore.A.dylib, a direct AppSupport dependency. AppSupport, liblockdown, CoreFoundation indirect behavior, other system images and SDK-vs-device UUID matching remain open. Full exact identity, sections and dependencies: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## SystemConfiguration has no own initializer or Objective-C load list — 2026-12-29

- Pinned iPhoneOS 4.3 image: SystemConfiguration.framework/SystemConfiguration, universal Mach-O 724,128 bytes; blob SHA-1 5bcaaadee44b1ada2891c1c6f1c56bd5070ea55b.
- ARMv6 UUID ab934115d10c3e3cbe3cfbd30e3d2e2f (offset 0x2000, size 396,896); ARMv7 UUID 1d73b8a159363f96bb9c039655c5eae6 (offset 0x64000, size 314,528). Both slices have 13 load commands, 11 sections, no __mod_init_func, no __mod_term_func and no __objc_* sections.
- Both undefined-symbol tables contain 345 entries, with no Itanium-mangled C++ imports, no direct locale/ctype/ios_base/streambuf helpers and no direct libstdc++ dependency. __DefaultRuneLocale is the only name matched by a broad locale-text filter.
- Direct dependencies: CoreFoundation, libgcc_s and libSystem. **Confirmed:** SystemConfiguration itself adds no early C/C++ initializer, Objective-C +load list, termination callback or direct ctype/locale-ID route.
- **Open / next:** resolve and inspect liblockdown in the pinned SDK if an actual binary is present; AppSupport-originated calls from other earlier initializers, CoreFoundation indirect behavior, other system images and SDK-vs-device UUID matching remain open. Full exact identity, sections and dependencies: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## Bom private framework has no initializer; its only lifecycle pointer is termination cleanup — 2026-12-29

- Pinned iPhoneOS 4.3 image: PrivateFrameworks/Bom.framework/Bom, universal Mach-O 355,056 bytes; blob SHA-1 353d7f8996f6e4f6c3a567d5b658c129c0db7b12.
- ARMv6 UUID 819e3ecc4d6e35f68c24083eb7843aeb (offset 0x1000, size 175,040); ARMv7 UUID b178e3efb4d733c694bd5a55e57a314f (offset 0x2C000, size 174,832). Both slices have 15 load commands, 12 sections, no __mod_init_func and no __objc_* sections.
- Each slice has one __mod_term_func pointer to __destroyBufferPool (V6 0x107F → 0x107E; V7 0x1AB1 → 0x1AB0). This is termination cleanup, not pre-app initialization.
- Undefined imports: 205 (V6), 202 (V7), no Itanium-mangled C++/locale helpers and no direct libstdc++ dependency. CFReadStream/CFWriteStream imports are CoreFoundation C APIs.
- Direct dependencies: CoreFoundation, libz, libbz2, libgcc_s, libSystem. **Confirmed:** Bom itself adds no early C/C++ initializer, Objective-C +load list or direct ctype/locale-ID route.
- **Open / next:** resolve the liblockdown image; AppSupport-originated calls from other earlier initializers, CoreFoundation/compression transitive behavior and SDK-vs-device UUID matching remain open. Full exact symbol, section and term-pointer evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## MobileInstallation has no own initializer or Objective-C load list — 2026-12-29

- Pinned iPhoneOS 4.3 image: PrivateFrameworks/MobileInstallation.framework/MobileInstallation, universal Mach-O 62,000 bytes; blob SHA-1 47a75334976de5b82f480c3d04a19640a6d30700.
- ARMv6 UUID 2109c67da49938af85439eaf140a0935 (offset 0x1000, size 29,248); ARMv7 UUID 94b6d6c5d9883175af26764567528127 (offset 0x9000, size 25,136). Both slices have 15 load commands, 11 sections, no __mod_init_func and no __objc_* sections.
- Both undefined-symbol tables contain 69 entries, no Itanium-mangled C++ imports and no direct locale/ctype/ios_base/streambuf helper. No direct libstdc++ dependency.
- Direct dependencies: CoreFoundation, private Bom, Security, libgcc_s and libSystem. **Confirmed:** MobileInstallation itself adds no early C/C++ initializer, Objective-C +load list or direct ctype/locale-ID route.
- **Open / next:** resolve the liblockdown image; CoreFoundation/Security transitive behavior, AppSupport-originated calls from other earlier initializers, other system images and SDK-vs-device UUID matching remain open. Full exact identity, sections and dependencies: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## Security.framework has no own initializer or Objective-C load list — 2026-12-29

- Pinned iPhoneOS 4.3 image: Security.framework/Security, universal Mach-O 847,648 bytes; blob SHA-1 b397a886cccc685a0d6b1308fa3a150477f59503.
- ARMv6 UUID 1260177567c53700abbbe799911a331d (offset 0x1000, size 471,408); ARMv7 UUID 6599f42a910b3b31a0e1d98c883d61cb (offset 0x75000, size 368,416). Both slices have 14 load commands and 12 sections, with no __mod_init_func and no __objc_* sections.
- Both slices have 206 undefined imports, no Itanium-mangled C++ imports and no direct libstdc++ dependency. Imports are CoreFoundation/IOKit, CommonCrypto C APIs and libSystem; __DefaultRuneLocale is the only name matched by a broad locale-text filter.
- **Confirmed:** Security itself adds no early C/C++ initializer, Objective-C +load registration list or direct C++ ctype/locale-ID route in either ARM slice.
- **Open:** transitive CoreFoundation/IOKit behavior, AppSupport-originated calls from other earlier initializers, liblockdown, other system images and exact SDK-vs-device UUID matching. Full section/dependency/import evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.

## CoreTelephony + libstdc++ pre-app startup path traced — 2026-12-29

- Pinned runtime: iPhoneOS 4.3 libstdc++.6.0.9.dylib, complete universal Mach-O 1,534,928 bytes, blob SHA-1 d07a2c87ebf3df74016d4ec69b32afd74d0621b0; LC_ID_DYLIB is /usr/lib/libstdc++.6.dylib. V7 UUID b2cac408951c3f3c9ba3cf563e54ce81; V6 UUID 1f0b199ef8fd388bbaed3eb6665d5b98.
- Each libstdc++ slice has nine __mod_init_func entries. Two moneypunct initializers set 24 locale facet-ID guard bytes (12 char / 12 wchar facets). Exact facet names and addresses are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- Public std::ctype<char>::id is a separate zero-fill __DATA,__common object (V7 0x4F418; V6 0x70418). Neither slice contains __ZGVNSt5ctypeIcE2idE, and neither runtime initializer table targets this object. The moneypunct guard initializers do not call locale ID resolvers, stream constructors, has_facet or use_facet.
- CoreTelephony's three initializers were traced through their static-init helpers in both slices: they construct one GNU hash_map<std::string,...>, one std::string, initialize a static datum and register destructors. None calls istringstream/ostringstream constructors, ios_base::Init, std::locale::id::_M_id, _S_initialize_once, _S_initialize, has_facet/use_facet, or ctype ID. Its stream imports are not executed by those startup helpers.
- **Confirmed:** the startup code in these two pinned SDK images performs locale guard-byte initialization for 24 other facets but does not assign the public narrow ctype ID in either image. This is a bounded result for libstdc++ + CoreTelephony, not a process-wide exclusion.
- **Open:** AppSupport-originated calls from other earlier-loaded initializers, liblockdown, CoreFoundation/IOKit indirect behavior, other system images / Objective-C callbacks, and exact SDK-vs-device UUID matching. See the detailed paired ARM trace in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## UIKit's private CoreSurface dependency inspected — 2026-12-29

- Exact pinned SDK image: `CoreSurface.framework/CoreSurface`, universal Mach-O 51,360 bytes; blob SHA-1 `9d338629b9013eb60946e53c073d0ce73feb0664`.
- ARMv6 UUID `c687b1ec5b6f332783d0980dbaeb7ad7`; ARMv7 UUID `7b83cd757da73e6e826693c29296d3fa`. Both slices have no `__mod_init_func`, Objective-C class/category lists (ordinary or non-lazy), or direct C++ locale/facet imports.
- The 53 undefined imports in each slice are CoreFoundation/IOSurface C APIs plus runtime data/linker symbols. Direct dependencies are CoreFoundation, IOSurface, `libgcc_s` and `libSystem`; exact sections, symbols and offsets are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Confirmed:** CoreSurface has no own early C/C++ initializer or Objective-C `+load` registration route in either ARM slice.
- **Open:** AppSupport-originated calls from other initializers, liblockdown, the remaining UIKit/system graph and SDK-vs-device UUID matching. This does not exclude indirect behavior in CoreFoundation or IOSurface.

## UIKit's IOKit / IOMobileFramebuffer / AppSupport layer inspected — 2026-12-28

- IOKit (V6 UUID `8d19aa04937633138526059ab3c3a3d5`, V7 `80ae313ad69d3363935c88e51a11862d`) and IOMobileFramebuffer (V6 `f8acf6a15e5d3baab0945ab97de0a5e8`, V7 `683f321680763e519d61541170ba2133`) have no `__mod_init_func` or Objective-C class/category lists.
- AppSupport (V6 `09357d8e9f563d479b8e253573e2d531`, V7 `0217468bd9f839229a47910b7816b3d5`) has ordinary class/category lists only: `__objc_classlist` 112 bytes and `__objc_catlist` 16 bytes. It has no `__objc_nlclslist`, `__objc_nlcatlist` or `__mod_init_func`.
- All three have no mangled C++ undefined imports or direct libstdc++ locale-ID helpers. Their exact dependencies/blob IDs are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Confirmed:** these three candidates have no own early C++ module init and no ObjC non-lazy load list. **Open:** CoreTelephony, Security, SystemConfiguration, sqlite3, liblockdown and the remaining UIKit direct/transitive dependency images; SDK UUID identity against the target runtime remains unproven.

## UIKit private dependencies IOSurface, MobileKeyBag and GraphicsServices inspected — 2026-12-28

- Complete universal SDK Mach-O binaries inspected in both ARMv6/ARMv7 slices: IOSurface, MobileKeyBag and GraphicsServices. All three have no `__mod_init_func` and no Objective-C class/category lists, including non-lazy lists.
- Their direct dependency lists are saved in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. IOSurface/MobileKeyBag depend on IOKit and CoreFoundation; GraphicsServices also depends on IOMobileFramebuffer, CoreTelephony, AppSupport and `libstdc++.6.dylib`.
- The three undefined-symbol tables contain no mangled Itanium C++ or direct std::locale ID helpers. GraphicsServices imports CF stream/property-list C APIs despite its separate libstdc++ load dependency.
- **Confirmed:** these three binaries contain no own early C++ module initializer or Objective-C load list. **Open:** IOKit/IOMobileFramebuffer/AppSupport/CoreTelephony and remaining transitive/private dependencies.

## CoreGraphics iOS 4.3 Mach-O has no initializer or Objective-C load lists — 2026-12-28

- Pinned binary: `System/Library/Frameworks/CoreGraphics.framework/CoreGraphics`, blob `d12b86826267bab43d7d718f15eacfe42ad1a894`, 3,544,491 bytes.
- ARMv6 UUID `ab0aeb3ff5013a5cbcd93c47e6a93407`; ARMv7 UUID `65f6c8701b563542820a26b0dfc4f6a4`. Both install names use current 600.0.0 / compatibility 64.0.0.
- Both slices have no `__mod_init_func`, no Objective-C class/category (including non-lazy) sections, and no direct Itanium C++ imports or libstdc++ locale-ID helpers.
- Direct dependencies: libz, libicucore, CoreFoundation, libgcc_s, libSystem. The undefined-symbol table contains CFLocale/ICU C APIs, not std::locale facet IDs.
- **Confirmed:** this CoreGraphics SDK candidate has no direct pre-initializer C++/Objective-C load route. **Open:** its transitive dependencies and exact SDK-vs-device UUID identity remain unclosed.

## Dyld state-45 callback runs Objective-C +load before image initializers — 2026-12-28

- Pinned iPhoneOS 4.3 SDK dyld executable `usr/lib/dyld` (blob `4e00d5710638ce5c8bca2559633fc94a55a2df4c`, ARMv6 UUID `052095a806f33890bdeea9f444024d7b`, ARMv7 UUID `bb9bfc7d242331d29a79adf7ef7aaa18`) identifies `ImageLoader::recursiveInitialization` in both slices.
- In both slices dyld stores numeric image state `0x2D` at `ImageLoader+0x34`, calls `notify` via vtable slot `+0x20`, then calls the image initializer via slot `+0x120`; state `0x32` notification follows. Paired PCs are in the native audit. This confirms callback-before-initializer order.
- `libobjc::__objc_init` registers state `0x28` batch and state `0x2D` single-image callbacks (V6 callsites `0x1034/0x1048`, V7 `0x1028/0x1036`). State45 goes through `_load_images` → `_prepare_load_methods` → `_call_load_methods` (V6 `0x2EEC/0x2F6C/0x3110`, V7 `0x2414/0x2468/0x2574)).
- Foundation has one `__objc_nlcatlist` category in each slice: `NSObject`. Its `+load` at V6 `0x19C0A` / V7 `0x19504` calls `__NSInitializePlatform` (V6 `0xD2CA` / V7 `0xCF48`), which reads environment toggles and sets runtime diagnostic/platform flags. The inspected Foundation undefined symbol tables contain no mangled C++ or libstdc++ locale-ID imports.
- UIKit, QuartzCore, AudioToolbox, StoreKit, OpenAL and OpenGLES have no non-lazy Objective-C class/category list in the inspected slices. CoreGraphics and private/transitive image closure remain open.
- `libSystem.B.dylib` has no libstdc++ dependency or direct C++ locale imports; its internal private runtime calls remain a separate audit boundary.
- **Confirmed:** the audited Foundation +load route is called before the image's initializer table and has no direct C++ locale path. **Open:** exact SDK-vs-device UUID identity, indirect CF behavior, private/transitive dependency closure, and final broad process-wide exclusion.

## Consuming game Mach-O confirms first app initializer constructs ios_base::Init — 2026-12-28

- The original game universal Mach-O was recovered from the already-supplied Library ZIP and SHA-256 verified: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`, 4,047,536 bytes.
- In both slices the first `__mod_init_func` entry is `__GLOBAL__I__Z24IsDeviceOSVersionContainP8NSString` (V7 `0xFF47C→0x34A4`; V6 `0x10147C→0x3D10`). Its static-init body directly calls `ios_base::Init::C1` (V7 `0x3478`; V6 `0x3CE0`) with the TU-local `__ioinit` object as `r0` (V7 `0x104ED0`; V6 `0x106ED0`) and registers its destructor through `__cxa_atexit`.
- The app `__mod_init_func` contains 127 entries; there are 126 `ios_base::Init::C1` callsites per slice. The first initializer starts the standard iostream bootstrap before the remaining app module initializers. App symbol tables do not import locale ID/query helpers directly; Objective-C metadata contains no exact `+load` or `+initialize` method.
- **Confirmed app-local order:** no later app C++ global initializer can allocate a locale ID before the first `ios_base::Init` call. The first streambuf default locale triggers classic construction before `basic_ios<char>::init`; thus the app-local clean-path `ctype<char>::id` index is 27 and classic slot27 remains empty.
- **Open external boundary:** system framework/runtime images loaded before the app initializer array are not in the reduced archive and were not analyzed. The exact libstdc++ DSO init table is closed and does not allocate IDs or create streams; do not generalize beyond audited app/dylib code.

## Clean iostream startup resolves classic narrow ctype lookup to empty index 27 — 2026-12-28

- In the `ios_base::Init` path, the first three `basic_streambuf<char>::C2` constructors run before any narrow ostream/istream C1. The first streambuf's embedded default `std::locale()` calls `_S_initialize()` and triggers `_S_initialize_once()`, building `c_locale_impl` via `_Impl(2)` before `basic_ios<char>::init` reaches `_M_cache_locale`.
- The 28 `_M_install_facet` calls contain 27 distinct ID objects: pair1/raw1 and pair12/raw13 reuse the same `std::time_put<char>::id`. From the zero-initialized `_S_refcount`, the distinct IDs receive indices 0–26 in installation order; public `std::ctype<char>::id` is not among them.
- On the first `has_facet<ctype<char>>` in the clean startup path, public `ctype<char>::id` receives index27. The classic facet table bound is28, but slot27 is still null, so `has_facet` returns false and `basic_ios<char>::_M_cache_locale` skips `use_facet`.
- This result is confirmed for the isolated iPhoneOS 4.3 dylib startup path. An application-specific global constructor which runs before its `ios_base::Init` and allocates other locale IDs could shift the shared counter; the consuming application Mach-O was not part of this audit.

## libstdc++ DSO initializer boundary — no automatic iostream Init — 2026-12-28

- The exact __DATA,__mod_init_func section contains nine entries in both ARM slices. They initialize internal mutex/free-list state, the two moneypunct::intl flags and __cxa exception state.
- No ios_base::Init constructor, standard stream bootstrap or basic_ios::_M_cache_locale call is scheduled by this dylib's module initializer table. The DSO contains ios_base::Init C1/C2 code, but no entry for it in __mod_init_func.
- **Open:** application-level global objects may still invoke ios_base::Init after dylib load; next inspect the Init C1/C2 callsites and basic_ios::_M_cache_locale callers before final lazy ID numbering.

## Ctype query-helper caller scan — no helper calls from _Impl(2) — 2026-12-28

- Direct BL scans in both slices find no caller of use_facet<ctype<char>> or use_facet<ctype<wchar_t>> inside the _Impl(2) C2 body. Their known direct callers include basic_ios::_M_cache_locale, stream extraction/formatting and facet implementations.
- ctype_c C1 is called from _Impl(2) at V7 0x7FC4 -> 0x4424 / V6 0xB1C0 -> 0x5750; those constructor bodies do not directly call id::_M_id() or either ctype use_facet helper.
- Within _Impl(2), the only direct _M_id() call families are the internal call from each of its 28 _M_install_facet calls and eight trailing explicit lookups of already-installed numpunct/moneypunct/timepunct IDs.
- **Open:** a DSO module initializer may create standard streams and call basic_ios::_M_cache_locale before/around first _S_initialize_once(); inspect that startup path before final numeric index assignment.

## Ctype query-helper ID arguments corrected — 2026-12-28

- V7 `0x44B6` / V6 `0x580C` is the `_M_id()` call inside `use_facet<ctype<wchar_t>>`; its `r0` ID object is public `ctype<wchar_t>::id` (`0x4F41C / 0x7041C`).
- V7 `0x44D2` / V6 `0x5838` is the `_M_id()` call inside `use_facet<ctype<char>>`; its `r0` ID object is public `ctype<char>::id` (`0x4F418 / 0x70418`).
- Correction: these are query-helper callsites, not ctype constructor callsites. Exact literals, PC rules and nlist names are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: scan direct callers of both helpers and all other `_M_id()` callsites to establish whether public ctype ID can be reached before/during `_S_initialize_once()` / `_Impl(2)` construction.

## Named-locale ctype path and lazy-ID index follow-up — 2026-12-28

- The named `std::locale(const char*)` constructor reaches `_Impl(const char*,size_t)`; its first facet allocation constructs `std::ctype<char>` and calls `_M_install_facet` with public `std::ctype<char>::id` (`0x4F418 / 0x70418`) in ARMv7/ARMv6.
- `_M_replace_categories` is called from `_M_coalesce` into a newly created destination implementation. It can copy ctype from a named source locale into a composite locale, but does not mutate the static `c_locale_impl` in place.
- Pair1 and pair12 use the same exact `std::time_put<char>::id` object pointer; they therefore reuse one cached index and target the same facet-table slot. Pair12 replaces the slot written by pair1.
- **Still open:** numeric lazy indices for `std::time_put<char>::id` and public `std::ctype<char>::id`. Both ID words are zero-initialized separately; direct `_M_id()` calls inside ctype-constructor code must be resolved to their actual ID arguments before calculating indices. See the latest section in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: trace the `r0) ID pointer at V7 `0x44B6 / 0x44D2` and V6 `0x580C / 0x5838`, then reconstruct the lazy index allocation sequence from the initial counter. Do not infer numeric equality or inequality solely from ID-object addresses.

## Locale replacement path separated from classic initialization — 2026-12-28

- In both slices, `_M_replace_categories` calls `_M_replace_category`, which calls `_M_replace_facet`: V7 `0x942E→0x8AD0→0x77B8→0x7780`; V6 `0xCFD4→0xC184→0xA4F0→0xA490`. The chain belongs to the named-locale `_Impl(const char*,size_t)` C1 constructor.
- Static `_S_initialize_once()` constructs `c_locale_impl` with `_Impl(2)`, assigns `_S_classic/_S_global`, and constructs `c_locale`; it does not call category replacement.
- Next: compare actual lazy `id::_M_id()` indices for `time_put<char>::id` and public `ctype<char>::id` in both slices. Different ID addresses alone do not prove different table indices; do not conclude that the classic ctype slot is absent until the numeric indices are compared.

## Classic-locale accessor and cache-table boundary — 2026-12-28

- std::locale::classic() on ARMv7 (0x878C) and ARMv6 (0xBCC8) calls _S_initialize() and returns static c_locale (0x4E288 / 0x6F288); it performs no further facet installation.
- _Impl::_M_install_cache (0x79BC / 0xA82C) writes only the separate _Impl+0x0C cache table, not the _Impl+0x04 facet table. Its six paired callers are __use_cache specializations for moneypunct/numpunct caches (three narrow, three wide); it is not a ctype registration route.
- Next: inspect _M_replace_facet, _M_replace_category/_M_replace_categories and the named-locale _Impl(const char*,size_t) constructor, because these are the remaining confirmed table mutation/installation paths outside _Impl(2). Determine whether they can supply the public ctype<char>::id to the classic implementation.

## Classic-locale accessor boundary — 2026-12-28

- Exact ARMv7 std::locale::classic() (0x878C) and ARMv6 (0xBCC8) both call _S_initialize(), then return the address of static c_locale (0x4E288 / 0x6F288). The accessor performs no further facet install, cache install, or ctype construction.
- The complete 28-call _Impl(2) census is therefore the registration sequence used when _S_initialize_once() builds c_locale_impl; classic() is not a second installation route. See docs/RENDERER_NATIVE_PATH_AUDIT.md.
- Next: inspect the other native _Impl mutation methods (_M_install_cache, _M_replace_facet, and category replacement) and their callers to determine whether any path can install the public std::ctype<char>::id into the classic _Impl.

## `_Impl` facet-install pair 27 is `messages_w` under `messages<wchar_t>::id` — 2026-12-28

- Handoff-labelled pair27 (raw census ordinal28; V7 `0x8486` / V6 `0xB92C`) registers static `messages_w` (`0x4EBD0` / `0x6FBD0`) under `std::messages<wchar_t>::id` (`0x50688` / `0x71688`).
- Its C1 constructor calls are V7 `0x8474→0x32950`, V6 `0xB910→0x49E08`; each delegates to C2 (`0x327C8` / `0x49BD0`). C2 installs the exact `std::messages<wchar_t>` vtable from slots `0x4B210` / `0x6C210`, yielding derived vptrs `0x4D2F0` / `0x6E2F0`.
- ID slots are V7 `0x4B38C` and V6 `0x6C38C`. Exact paired literal arithmetic and nlist symbols are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- All 28 direct `_M_install_facet` calls in the exact iPhoneOS 4.3 `_Impl` constructor are now attributed in ARMv6/ARMv7. Raw row3 (`0x8040 / 0xB278`) is `numpunct_c` under `numpunct<char>::id`; raw row4 (`0x8072 / 0xB2BC`) is `num_get_c` under `num_get<char>::id`. The old detailed pair3 note was corrected; historical labels pair4 onward remain one lower than raw census ordinals. Next: resolve why the 28-call `_Impl` census does not register public `std::ctype<char>::id` (`0x4F418 / 0x70418`) and trace the separate classic-locale initialization path without repeating already saved helper traces.

## `_Impl` facet-install pair 26 is `time_put_w` under `time_put<wchar_t>::id` — 2026-12-28

- Handoff-labelled pair26 (`0x8462` V7 / `0xB8F0` V6) passes static `time_put_w` (`0x4EBC8` / `0x6FBC8`) under `std::time_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x50680` / `0x71680`).
- ID slots are V7 `0x4B49C` and V6 `0x6C49C`; vtable slots `0x4B4A8` / `0x6C4A8` resolve to the matching wide `time_put` vtable. Derived vptrs are `0x4D1B4` / `0x6E1B4`. Exact paired literal arithmetic and nlist names are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- No separate constructor call is present in the immediate setup; the exact writes from `[sp+0x30]`, scalar `1`, and `vtable+8` are retained without assigning a semantic name to the saved pointer.
- In the raw 28-call census this is installer ordinal27. Next contiguous/final call: `0x8486` V7 / `0xB92C` V6. At this earlier pair26 checkpoint, raw row4 (`0x8072` / `0xB2BC`) remained Open; it is now attributed in the latest correction above.

## `_Impl` facet-install pair 25 is `time_get_w` under `time_get<wchar_t>::id` — 2026-12-28

- Handoff-labelled pair25 (`0x8440` V7 / `0xB8B8` V6) passes static `time_get_w` (`0x4EBC0` / `0x6FBC0`) under `std::time_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50684` / `0x71684`).
- ID slots are V7 `0x4B3B4` and V6 `0x6C3B4`. Vtable slots `0x4B488` / `0x6C488` resolve to the matching wide `time_get` vtable; derived vptrs are `0x4D178` / `0x6E178`. Exact paired literal arithmetic and nlist names are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- No separate constructor call is present in the immediate setup; the exact writes from `[sp+0x30]`, scalar `1`, and `vtable+8` are retained without assigning a semantic name to the saved pointer.
- In the raw 28-call census this is installer ordinal26. The next contiguous calls are `0x8462` / `0xB8F0` and `0x8486` / `0xB92C`. A separate earlier direct installer at raw row4 (`0x8072` / `0xB2BC`) had been omitted from detailed attribution at this checkpoint; the latest correction above now attributes it without renumbering historical labels.

# Research status

## Raw census row4 is `num_get_c` under `num_get<char>::id` — 2026-12-28

- Direct installer call V7 `0x8072` / V6 `0xB2BC` passes `num_get_c` (`0x4E5C8` / `0x6F5C8`) under `std::num_get<char,istreambuf_iterator<char>>::id` (`0x505D4` / `0x715D4`).
- Effective ID slots are `0x4B4B0` / `0x6C4B0`; vtable slots resolve `std::locale::facet` base vtable and then the matching `std::num_get<char>` vtable, yielding derived vptrs `0x4C6B0` / `0x6D6B0`. Full literal and nlist evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This corrects the former pair3 attribution: raw row3 is `numpunct_c` under `numpunct<char>::id`; raw row4 is a separate `num_get_c` registration. All 28 raw installer rows are now attributed.


## `_Impl` facet-install pair 24 is `timepunct_w` under `__timepunct<wchar_t>::id` — 2026-12-28

- Pair 24 (`0x841E` V7 / `0xB880` V6) passes static `timepunct_w` (`0x4EBAC` / `0x6FBAC`) under `std::__timepunct<wchar_t>::id` (`0x5067C` / `0x7167C`).
- ID slots are V7 `0x4B3BC` and V6 `0x6C3BC`. Preceding constructor calls: V7 `0x840C→0x32E24`, V6 `0xB864→0x4A510`, with the saved pointer argument preserved as `[sp+0x50]` and scalar argument `1`. Exact literal/symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to pair10's narrow `timepunct_c`. Next: pair25 (`0x8440` V7 / `0xB8B8` V6).

## `_Impl` facet-install pair 23 is `money_put_w` under `money_put<wchar_t>::id` — 2026-12-28

- Pair 23 (`0x83E6` V7 / `0xB820` V6) passes static `money_put_w` (`0x4EBA4` / `0x6FBA4`) under `std::money_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x5066C` / `0x7166C`).
- ID slots are V7 `0x4B4AC` and V6 `0x6C4AC`; vtable slots `0x4B4A0` / `0x6C4A0` resolve to the matching wide `money_put` vtable. Exact paired literal/PC arithmetic is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to pair9's narrow `money_put_c`. Next: pair24 (`0x841E` V7 / `0xB880` V6).

## `_Impl` facet-install pair 22 is `money_get_w` under `money_get<wchar_t>::id` — 2026-12-28

- Pair 22 (`0x83C4` V7 / `0xB7E8` V6) passes static `money_get_w` (`0x4EB9C` / `0x6FB9C`) under `std::money_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50668` / `0x71668`).
- Effective ID slots are V7 `0x4B414` and V6 `0x6C414`. V7 reaches its slot via literal `0x43056` plus PC `0x83BE`; V6 via literal `0x60C28` plus PC `0xB7EC`. Both slots are in `__nl_symbol_ptr`; full arithmetic is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to pair8's narrow `money_get_c`. Next: pair23 (`0x83E6` V7 / `0xB820` V6).

## `_Impl` facet-install pair 21 is `moneypunct_wt` under `moneypunct<wchar_t,true>::id` — 2026-12-28

- Pair 21 (`0x83A2` V7 / `0xB7B0` V6) passes static `moneypunct_wt` (`0x4EB84` / `0x6FB84`) under `std::moneypunct<wchar_t,true>::id` (`0x50664` / `0x71664`).
- ID slots are V7 `0x4B3C0` and V6 `0x6C3C0`. Preceding constructor calls: V7 `0x8390→0x33344`, V6 `0xB794→0x4AC28`; the saved pointer argument is preserved as `[sp+0x68]` without renaming. Exact literal and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Together with pair20, both wide `moneypunct<wchar_t,bool>` specializations are confirmed. Next: pair22 (`0x83C4` V7 / `0xB7E8` V6).

## `_Impl` facet-install pair 20 is `moneypunct_wf` under `moneypunct<wchar_t,false>::id` — 2026-12-28

- Pair 20 (`0x836A` V7 / `0xB750` V6) passes static `moneypunct_wf` (`0x4EB90` / `0x6FB90`) under `std::moneypunct<wchar_t,false>::id` (`0x50660` / `0x71660`).
- ID slots are V7 `0x4B3A8` and V6 `0x6C3A8`. Preceding constructor calls: V7 `0x8358→0x3369C`, V6 `0xB734→0x4B0DC`; the saved pointer argument is preserved as `[sp+0x64]` without renaming. Exact literals and symbols are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide false-specialization counterpart to pair6's narrow `moneypunct_cf`. Next: pair21 (`0x83A2` V7 / `0xB7B0` V6).

## `_Impl` facet-install pair 19 is `collate_w` under `collate<wchar_t>::id` — 2026-12-28

- Pair 19 (`0x8332` V7 / `0xB6F0` V6) passes static `collate_w` (`0x4EB50` / `0x6FB50`) under `std::collate<wchar_t>::id` (`0x5068C` / `0x7168C`).
- ID slots are V7 `0x4B3EC` and V6 `0x6C3EC`. Preceding constructor calls: V7 `0x8320→0x3257C`, V6 `0xB6D4→0x49898`, with scalar argument `1`. Literal and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to pair5's narrow `collate_c`. Next: pair20 (`0x836A` V7 / `0xB750` V6).

## `_Impl` facet-install pair 18 is `num_put_w` under `num_put<wchar_t>::id` — 2026-12-28

- Pair 18 (`0x830E` V7 / `0xB6B4` V6) passes static `num_put_w` (`0x4EB70` / `0x6FB70`) under `std::num_put<wchar_t,ostreambuf_iterator<wchar_t>>::id` (`0x50678` / `0x71678`).
- ID slots are V7 `0x4B3E0` and V6 `0x6C3E0`; object literals and exact nlist names are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. No constructor/lifecycle edge is inferred.
- This is the wide counterpart to pair4's narrow `num_put_c`. Next: pair19 (`0x8332` V7 / `0xB6F0` V6).

## `_Impl` facet-install pair 17 is `num_get_w` under `num_get<wchar_t>::id` — 2026-12-28

- Pair 17 (`0x82EC` V7 / `0xB67C` V6) passes static `num_get_w` (`0x4EB68` / `0x6FB68`) under `std::num_get<wchar_t,istreambuf_iterator<wchar_t>>::id` (`0x50674` / `0x71674`).
- ID slots are V7 `0x4B4B4` and V6 `0x6C4B4`; paired object/ID literal evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. The object's earlier constructor/lifecycle edge remains open rather than inferred.
- This is the wide counterpart to raw census row4's narrow `num_get_c`. Next: pair18 (`0x830E` V7 / `0xB6B4` V6).

## `_Impl` facet-install pair 16 is `numpunct_w` under `numpunct<wchar_t>::id` — 2026-12-28

- Pair 16 (`0x82CA` V7 / `0xB644` V6) passes static `numpunct_w` (`0x4EB5C` / `0x6FB5C`) under `std::numpunct<wchar_t>::id` (`0x50670` / `0x71670`).
- ID slots are V7 `0x4B3F0` and V6 `0x6C3F0`. Preceding constructor calls: V7 `0x82B8→0x32FEC`, V6 `0xB628→0x4A780`; the second constructor argument is preserved as the saved `[sp+0x60]` pointer without guessing its meaning. Full evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to the earlier narrow `numpunct_c` registration. Next: pair 17 (`0x82EC` V7 / `0xB67C` V6).

## `_Impl` facet-install pair 15 is `codecvt_w` under `codecvt<wchar_t>::id` — 2026-12-28

- Pair 15 (`0x8292` V7 / `0xB5E4` V6) passes static `codecvt_w` (`0x4EB78` / `0x6FB78`) under `std::codecvt<wchar_t,wchar_t,mbstate_t>::id` (`0x4F414` / `0x70414`).
- ID slots are V7 `0x4B388` and V6 `0x6C388`. Preceding constructor calls: V7 `0x8280→0x2D3C`, V6 `0xB5C8→0x3568`, with scalar argument `1`. The V6 object literal is at `0xBB68`; all literal/symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide counterpart to pair2's `codecvt_c`; it does not overwrite the narrow codecvt facet. Next: pair16 (`0x82CA` V7 / `0xB644` V6).

## `_Impl` facet-install pair 14 is `ctype_w` under `ctype<wchar_t>::id` — 2026-12-28

- Pair 14 (`0x826E` V7 / `0xB5A8` V6) passes static `ctype_w` (`0x4E640` / `0x6F640`) under `std::ctype<wchar_t>::id` (`0x4F41C` / `0x7041C`).
- ID slots are V7 `0x4B400` and V6 `0x6C400`. Preceding constructor calls: V7 `0x825C→0x46A4`, V6 `0xB58C→0x5AD4`, with scalar argument `1`. Exact literal and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is the wide-character facet and does not populate `std::ctype<char>::id`. Next: pair 15 (`0x8292` V7 / `0xB5E4` V6).

## `_Impl` facet-install pair 13 is `messages_c` under `messages<char>::id` — 2026-12-28

- Pair 13 (`0x824A` V7 / `0xB56C` V6) passes static `messages_c` (`0x4E630` / `0x6F630`) under `std::messages<char>::id` (`0x505E8` / `0x715E8`).
- ID slots are V7 `0x4B3F8` and V6 `0x6C3F8`. The immediately preceding constructor calls are V7 `0x8236→0x1CE18` and V6 `0xB550→0x29BD0`, with scalar argument `1`. Literal, argument and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This corrects the former one-call shift: pair12 is `time_put_c` under `time_put<char>::id`; pair13 is `messages_c`. Next: pair14 (`0x826E` V7 / `0xB5A8` V6).

## Corrected `_Impl` facet-install pair 12 is `time_put_c` under `time_put<char>::id` — 2026-12-28

- Pair 12 (`0x8222` V7 / `0xB530` V6) passes static `time_put_c` (`0x4E628` / `0x6F628`) under `std::time_put<char>::id` (`0x505E0` / `0x715E0`).
- ID slots are V7 `0x4B490` and V6 `0x6C490`. The preceding sequence patches the static object's vptr; actual `r2` is the `time_put_c` object address, not `sp+0x30`. Full literal and argument evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Correction to previous status entry:** `messages_c` is pair13 (`0x824A` / `0xB56C`), not pair12. Pair1 also uses `time_put<char>::id` for a different object (`ctype_c`); both tuples are retained separately in the technical trace.
- Next: attribute pair13 (`0x824A` / `0xB56C`) independently; do not repeat pairs 1–12.

## `_Impl` facet-install pair 11 is `time_get_c` under `time_get<char>::id` — 2026-12-28

- Pair 11 (`0x81FA` V7 / `0xB4F8` V6) passes static `time_get_c` (`0x4E620` / `0x6F620`) under `std::time_get<char,istreambuf_iterator<char>>::id` (`0x505E4` / `0x715E4`).
- ID slots are V7 `0x4B474` and V6 `0x6C474`; vtable slots resolve to `std::time_get<char,istreambuf_iterator<char>>` in both slices. Exact instruction/slot evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: attribute pair 12 (`0x8222` V7 / `0xB530` V6); do not repeat pairs 1–11.

## `_Impl` facet-install pair 10 is `timepunct_c` under `__timepunct<char>::id` — 2026-12-28

- Pair 10 (`0x81D2` V7 / `0xB4C0` V6) passes static `timepunct_c` (`0x4E60C` / `0x6F60C`) under `std::__timepunct<char>::id` (`0x505DC` / `0x715DC`).
- ID slots are V7 `0x4B418` and V6 `0x6C418`. Preceding constructor calls: V7 `0x81BE→0x1D2EC`, V6 `0xB4A4→0x2A2D8`; exact argument registers are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This ID is the internal `__timepunct<char>::id`, distinct from public `time_get`, `time_put`, and `ctype` IDs. Next: pair 11 (`0x81FA` V7 / `0xB4F8` V6).

## `_Impl` facet-install pair 9 is `money_put_c` under `money_put<char>::id` — 2026-12-28

- Pair 9 (`0x8192` V7 / `0xB460` V6) passes static `money_put_c` (`0x4E604` / `0x6F604`) under `std::money_put<char,ostreambuf_iterator<char>>::id` (`0x505CC` / `0x715CC`).
- ID slots are V7 `0x4B4A4` and V6 `0x6C4A4`; the vtable symbols match `std::money_put<char,ostreambuf_iterator<char>>` in both slices. Exact instruction/slot evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: attribute pair 10 (`0x81D2` V7 / `0xB4C0` V6); do not repeat pairs 1–9.

## `_Impl` facet-install pair 8 is `money_get_c` under `money_get<char>::id` — 2026-12-28

- Pair 8 (`0x816A` V7 / `0xB428` V6) passes static `money_get_c` (`0x4E5FC` / `0x6F5FC`) under `std::money_get<char,istreambuf_iterator<char>>::id` (`0x505C8` / `0x715C8`).
- ID slots are V7 `0x4B494` and V6 `0x6C494`; vtable slots resolve to `std::money_get<char,istreambuf_iterator<char>>` in both slices. Exact instruction/slot evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: attribute pair 9 (`0x8192` V7 / `0xB460` V6); do not repeat pairs 1–8.

## `_Impl` facet-install pair 7 is `moneypunct_ct` under `moneypunct<char,true>::id` — 2026-12-28

- Pair 7 (`0x8142` V7 / `0xB3F0` V6) passes static `moneypunct_ct` (`0x4E5E4` / `0x6F5E4`) under `std::moneypunct<char,true>::id` (`0x505C4` / `0x715C4`).
- ID slots are V7 `0x4B40C` and V6 `0x6C40C`. Preceding constructor calls: V7 `0x812E→0x1D80C`, V6 `0xB3D4→0x2A9F0`; exact arguments are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Together with pair 6, both bool specializations of `moneypunct<char, bool>` have been attributed. Next: pair 8 (`0x816A` V7 / `0xB428` V6).

## `_Impl` facet-install pair 6 is `moneypunct_cf` under `moneypunct<char,false>::id` — 2026-12-28

- Pair 6 (`0x8102` V7 / `0xB390` V6) passes static `moneypunct_cf` (`0x4E5F0` / `0x6F5F0`) under `std::moneypunct<char,false>::id` (`0x505C0` / `0x715C0`).
- ID slots are V7 `0x4B3E8` and V6 `0x6C3E8`. Preceding constructor-call sites: V7 `0x80EE→0x1DB64`, V6 `0xB374→0x2AEA4`; arguments are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md` without assigning an unproven meaning to the second pointer.
- Next: attribute pair 7 (`0x8142` V7 / `0xB3F0` V6); do not repeat pairs 1–6.

## `_Impl` facet-install pair 5 is `collate_c` under `collate<char>::id` — 2026-12-28

- Pair 5 (`0x80C2` V7 / `0xB330` V6) passes static `collate_c` (`0x4E5B0` / `0x6F5B0`) under `std::collate<char>::id` (`0x505EC` / `0x715EC`).
- ID slots are V7 `0x4B410` and V6 `0x6C410`. The preceding constructor-call sites are V7 `0x80AE→0x1CA44`, V6 `0xB314→0x29660`, with argument `1`; see `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: attribute pair 6 (`0x8102` V7 / `0xB390` V6); do not repeat pairs 1–5.

## Historical facet-install pair 4 (raw census ordinal5) is `num_put_c` under `num_put<char>::id` — 2026-12-28

- Historical pair4 (`0x809A` V7 / `0xB2F4` V6; raw ordinal5) passes static `num_put_c` (`0x4E5D0` / `0x6F5D0`) under `std::num_put<char,ostreambuf_iterator<char>>::id` (`0x505D8` / `0x715D8`).
- ID slots are V7 `0x4B3DC` and V6 `0x6C3DC`; vtable slots resolve to `std::num_put<char,ostreambuf_iterator<char>>` in both slices. Exact instruction/slot evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Historical labels from pair4 onward are one lower than raw census ordinals because raw row4 was omitted from the original detailed sequence; it is now separately attributed as `num_get_c` under `num_get<char>::id`.

## `_Impl` facet-install pair 3 is `numpunct_c` under `numpunct<char>::id` — corrected 2026-12-28

- Raw census row3 (historical pair3; `0x8040` V7 / `0xB278` V6) passes static `numpunct_c` (`0x4E5BC` / `0x6F5BC`) under `std::numpunct<char>::id` (`0x505D0` / `0x715D0`).
- Preceding C2 constructor calls are V7 `0x802C→0x1D4B4` and V6 `0xB25C→0x2A548`, both `std::numpunct<char>::numpunct(__numpunct_cache<char>*,unsigned long)`; C2 installs the matching numpunct vtable and derived vptrs `0x4C868` / `0x6D868`. Full literal and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- The previously misattributed `num_get_c` tuple belongs to the separate raw census row4 at `0x8072 / 0xB2BC`, documented independently below.

## Exact iPhoneOS 4.3 `_Impl(unsigned long)` installation call-site census — 2026-12-28

- The complete C2 bodies in the pinned 4.3 dylib contain exactly 28 direct `_M_install_facet` BL call sites in ARMv7 and 28 in ARMv6, in matching order. Full paired PC list and binary/blob identity are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Pairs 1–2 remain confirmed: `ctype_c` → `time_put<char>::id`, and `codecvt_c` → `codecvt<char>::id`. All remaining direct calls are now attributed, including corrected raw row3 `numpunct_c` and raw row4 `num_get_c`; no one of the 28 calls supplies public `ctype<char>::id`.
- Next: decode `r1` ID and `r2` facet arguments for pairs 3–28; start with `0x8040` V7 / `0xB278` V6. Do not repeat the first two registrations or public ctype query-helper traces.

## ctype query helpers use the public ctype ID, not the first install's time_put ID — 2026-12-28

- `has_facet<ctype<char>>` loads the public ctype ID: V7 slot `0x4B390 → 0x4F418`; V6 slot `0x6C390 → 0x70418`. Both target the exact `std::ctype<char>::id` symbol and call the normal `id::_M_id()` (`0x74DC` / `0xA020`).
- `use_facet<ctype<char>>` resolves the same public ID directly: V7 `0x44D0 → 0x4F418`; V6 `0x5834 → 0x70418`, then calls the same ID helper.
- The earlier `ctype_c` install uses slot `0x4B490 / 0x6C490 → 0x505E0 / 0x715E0`, whose nlist symbol is `std::time_put<char>::id`. Therefore initial ctype-object installation and ctype query use distinct IDs; that first installation alone does not populate the public ctype slot.
- Whether a later install registers under public ctype ID remains open. Do not yet infer a false runtime lookup. Full instruction/literal/slot calculations are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## ctype object is passed to `_M_install_facet` under `time_put<char>::id` — 2026-12-28

- The first `_Impl::_M_install_facet` call receives `ctype_c` (`0x4E390` V7 / `0x6F390` V6), just constructed by `std::ctype<char>::C1` (`0x7FC4→0x4424` / `0xB1C0→0x5750`).
- Its ID pointer slot (`0x4B490` / `0x6C490`) resolves to `0x505E0` / `0x715E0`, whose exact Mach-O nlist symbol is `std::time_put<char>::id`.
- The public `std::ctype<char>::id` is separately at `0x4F418` / `0x70418`; `_Impl::_S_id_ctype` (`0x4BAF8` / `0x6CAF8`) points to that public ctype ID.
- The binary-level type/ID mismatch is confirmed; whether intentional aliasing, wrapper behavior or a native defect remains open. Exact symbol and pointer evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## Exact iPhoneOS 4.3 `ctype<char>` static facet constructed/registered — 2026-12-28

- Before `codecvt_c`, `_Impl` constructs static `ctype_c` as `std::ctype<char>` and calls `_M_install_facet` with that same object in both ARM slices.
- ARMv7: `ctype_c=0x4E390`, C1 call `0x7FC4→0x4424`, install `0x7FD8→0x758C`; ID pointer slot `0x4B490` loads local target `0x505E0`.
- ARMv6: `ctype_c=0x6F390`, C1 call `0xB1C0→0x5750`, install `0xB1DC→0xA14C`; ID pointer slot `0x6C490` loads local target `0x715E0`.
- Public `std::ctype<char>::id` is separately named at `0x4F418/0x70418`, and `_Impl::_S_id_ctype` points to it; its relation to the actual local install pointer `0x505E0/0x715E0` is still open. Full exact argument and symbol evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## Default `basic_filebuf` codecvt path proven true — 2026-12-28

- `_Impl::_M_install_facet` and codecvt-specialized `has_facet`/`use_facet` all call the same `codecvt<char>::id::_M_id()` and use the same `_Impl+0x04` facet table indexed by that stable ID. Installation writes `table[id]`; `has_facet` reads `table[id]` and returns true for non-null; `use_facet` returns the stored pointer.
- ARMv7: install entry `0x758C`, ID call `0x75CE→0x74DC`, table write `0x7716`; has `0x1C124`, ID call `0x1C162→0x74DC`, table read `0x1C178`; use `0x1C48C`, table read `0x1C4A8`.
- ARMv6: install entry `0xA14C`, ID call `0xA1B0→0xA020`, table write `0xA3F4`; has `0x2892C`, ID call `0x28988→0xA020`, table read `0x289A8`; use `0x28E2C`, table read `0x28E5C`.
- The default streambuf locale at `filebuf+0x1C` points to `_S_global == c_locale_impl`, whose table contains `codecvt_c`. Therefore `has_facet` is true and `use_facet` returns `codecvt_c` (`0x4E5D8` V7 / `0x6F5D8` V6), which is stored at `filebuf+0x1F0` (`0xD660` V7 / `0x13108` V6). Full paired instructions are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## `basic_streambuf<char>` constructs default locale at `this+0x1C` — 2026-12-28

- `basic_filebuf<char>::C2` calls the named `basic_streambuf<char>::C2` in both slices: ARMv7 `0xD598 → 0x2D7BC`; ARMv6 `0x12FE0 → 0x42818`.
- The base C2 constructor adds `0x1C` to `this` and calls default `std::locale()` C1 on that exact address: ARMv7 `0x2DDA → 0x88CC`, ARMv6 `0x42850 → 0xBE9C`. The C1 route enters C2 (`0x87E0` / `0xBD48`).
- The default locale C2 uses `_S_global`, whose initialized value is `c_locale_impl`; therefore the locale passed by `basic_filebuf` to `has_facet` is backed by the same implementation containing `codecvt_c`. Exact paired instructions are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: join `_M_install_facet`'s ID-to-slot write to `has_facet`'s table read and then confirm the true branch without repeating the closed constructor path.

## Exact default `std::locale()` C2 uses `_S_global` — 2026-12-28

- On both ARM slices, default `std::locale()` C2 calls `_S_initialize`, loads `_S_global`, atomically increments the first word of the selected `_Impl`, then stores the same `_Impl*` into the new locale object's first word.
- ARMv7: C2 `0x87E0`, `_S_initialize` call `0x881E`, `_S_global` slot `0x4B41C` → symbol `0x505B4`, atomic increment `0x883A–0x885C`, store to `*this` `0x8868`.
- ARMv6: C2 `0xBD48`, `_S_initialize` call `0xBDA8`, `_S_global` slot `0x6C41C` → symbol `0x715B4`, atomic increment `0xBDD0–0xBE08`, store to `*this` `0xBE1C`.
- Since `_S_initialize_once` assigns `c_locale_impl` to `_S_global`, the default locale constructor selects that same implementation containing the registered `codecvt<char>` facet. Exact literal calculations and exclusive-load/store loops are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Still open: join `basic_streambuf<char>` construction of the locale subobject at `filebuf+0x1C` to this default C2 call.

## Exact `basic_filebuf<char>` codecvt lookup and `+0x1F0` assignment — 2026-12-28

- Both ARM slices' default `basic_filebuf<char>` C2 constructors clear `filebuf+0x1F0`, pass the embedded locale object at `filebuf+0x1C` to `has_facet<codecvt<char>>`, and branch on its boolean result.
- On a true result they call `use_facet<codecvt<char>>` and store its returned pointer at `filebuf+0x1F0`: ARMv7 `has_facet 0xD64E→0x1C124`, `use_facet 0xD65A→0x1C48C`, store `0xD660`; ARMv6 `has_facet 0x130E8→0x2892C`, `use_facet 0x13100→0x28E2C`, store `0x13108`.
- The helpers look up the exact `codecvt<char>::id` index in the supplied locale implementation table. Full branch and helper evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- The protocol is confirmed, but the true/false outcome for the default embedded locale is still open until its `_Impl*` provenance is joined to the registered `c_locale_impl`.

## Exact iPhoneOS 4.3 `codecvt<char>` facet constructed and registered — 2026-12-28

- `_Impl::_Impl(unsigned long)` constructs static `codecvt_c` as `std::codecvt<char,char,mbstate_t>(1)`, then registers that same object with `_Impl::_M_install_facet` under `std::codecvt<char,char,mbstate_t>::id` in both ARM slices.
- ARMv7: `codecvt_c=0x4E5D8`, constructor call `0x7FEC → 0x2F7C`, `id=0x4F410` via slot `0x4B470`, registration `0x8000 → 0x758C`.
- ARMv6: `codecvt_c=0x6F5D8`, constructor call `0xB1FC → 0x3878`, `id=0x70410` via slot `0x6C470`, registration `0xB218 → 0xA14C`.
- At registration, `r0` is the current `c_locale_impl`, `r1` is the exact codecvt ID pointer and `r2` is the same `codecvt_c` pointer constructed immediately beforehand. Full literal/PC arithmetic and instructions are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This confirms `codecvt<char>` is installed in the native 4.3 classic/global `_Impl`; remaining standard facet registrations and the `basic_filebuf` retrieval/store at `this+0x1F0` remain open.

## Exact iPhoneOS 4.3 `_Impl` constructor initial table layout — 2026-12-28

- Both `_Impl::_Impl(unsigned long)` bodies (`0x7EFC` V7 / `0xB07C` V6) store `0x1C` at `this+0x08`, preserve the incoming constructor argument (`2` in the `_S_initialize_once` call) at `this+0x00`, set `this+0x10` to zero, and clear two pointer-referenced arrays for indices0..27.
- Paired instruction ranges for the writes and 28-entry loop are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Member names are not inferred from offsets.
- The same constructor continues into standard-facet creation/registration. Next: isolate the concrete `codecvt<char>` object constructor and its `_M_install_facet` registration.

## Exact static `c_locale` construction after locale globals — 2026-12-28

- After `_S_classic` and `_S_global` are assigned, `_S_initialize_once()` calls the named `std::locale::locale(_Impl*)` C1 constructor to build the static `c_locale` object from `c_locale_impl`.
- ARMv7: `c_locale=0x4E288`, `c_locale_impl=0x4E274`, call `0x8746 → 0x7344`, args `r0=0x4E288`, `r1=0x4E274`. ARMv6: `c_locale=0x6F288`, `c_locale_impl=0x6F274`, call `0xBC6C → 0x9D88`, args `r0=0x6F288`, `r1=0x6F274`.
- Exact symbol identity and callsite proof are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Facet population of `c_locale_impl` is still open.

## Exact iPhoneOS 4.3 locale initialization guard and pointer selection — 2026-12-28

- `_S_initialize()` tests `std::locale::_S_classic`, not `_S_global`. If `_S_classic != nullptr`, it returns; if null, it enters `_S_initialize_once()` (V7 `0x8776–0x8778`; V6 `0xBCAC–0xBCB8`).
- `_S_initialize_once()` constructs the static `c_locale_impl` (`0x4E274` V7 / `0x6F274` V6) through `_Impl::Impl(2)`, then stores its address into `_S_classic` (`0x505B0` / `0x715B0`) and `_S_global` (`0x505B4` / `0x715B4`). The non-lazy pointer-slot mapping and exact instruction ranges are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This proves both locale globals are initialized to the same `_Impl`; the following `c_locale` object and facet installation remain open.

## Exact iPhoneOS 4.3 default `std::locale` initialization entry chain — 2026-12-28

- Exact 4.3 SDK dylib symbols identify `std::locale::locale()` C1/C2, `_S_initialize()`, `_S_initialize_once()`, `classic()` and `_S_classic` for both ARMv6/ARMv7.
- Disassembly confirms C1→C2 (`0x88D0` V7; tail branch at `0xBE9C` V6) and C2→`_S_initialize()` (`0x881E` V7; `0xBDA8` V6). Entries: C1 `0x88CC/0xBE9C`, C2 `0x87E0/0xBD48`, `_S_initialize` `0x875C/0xBC84`, `_S_initialize_once` `0x8720/0xBC2C`.
- Exact paired evidence and symbol identities are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Which `_Impl` is selected and the `codecvt<char>` installation/use path remain open.

## Exact iPhoneOS 4.3 default ifstream constructor chain confirmed — 2026-12-27

- `basic_ifstream<char>::basic_ifstream()` calls `basic_filebuf<char>::basic_filebuf()`, which calls its `basic_streambuf<char>` base constructor. This is confirmed from the exact SDK disassembly in both slices.
- ARMv7: ifstream `0xFE5C`, call filebuf `0xFECE → 0xD55C`, filebuf calls streambuf `0xD598 → 0x2D7BC`.
- ARMv6: ifstream `0x169FC`, call filebuf `0x16AB8 → 0x12F88`, filebuf calls streambuf `0x12FE0 → 0x42818`.
- `basic_streambuf` then calls default `std::locale()` for its embedded member at `+0x1C` (`0x2D7DA → 0x88CC` V7; `0x42850 → 0xBE9C` V6). This confirms a real default locale object is constructed for normal ifstream use; its facet contents remain the next step.

## Exact iPhoneOS 4.3 default streambuf constructs its locale member — 2026-12-27

- Both ARM slices' default `basic_streambuf<char>` constructors set the vtable, zero get/put pointer slots `+0x04..+0x18`, then call `std::locale::locale()` to construct the embedded object at `this+0x1C`.
- ARMv7 entry `0x2D7BC`, locale call `0x2D7DA → 0x88CC`; ARMv6 entry `0x42818`, locale call `0x42850 → 0xBE9C`. Full paired writes/addresses are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This proves a constructed default locale object, not yet its facet contents or codecvt selection.

## Exact iPhoneOS 4.3 `codecvt<char>::do_always_noconv()` returns true — 2026-12-27

- The exact 4.3 SDK implementation is a constant-true leaf: ARMv7 entry `0x2C64` (`movs r0,#1; bx lr`), ARMv6 entry `0x3420` (`mov r0,#1; bx lr`).
- `basic_filebuf<char>::xsgetn` invokes its selected facet through vtable offset `+0x18` and tests the result. If it is this facet, the fast-path predicate is satisfied.
- This proves the method result, not default-facet attachment. Default `ifstream<char>` locale/facet selection remains the next task. Full trace is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## Exact iPhoneOS 4.3 `basic_filebuf::xsgetn` accumulates positive short reads on its guarded fast path — 2026-12-27

- Both ARM slices contain an optimized input path requiring: positive request; empty get area; request above the `this+0x1DC` threshold; `do_always_noconv()` true from the facet at `this+0x1F0`; input-mode bit `0x08`; state byte `this+0x1E2` zero.
- It drains buffered bytes, then repeatedly calls `__basic_file::xsgetn` for the remaining count. Positive results are accumulated; if bytes remain, destination pointer advances and the loop repeats. A zero return terminates as EOF; a distinct negative path enters I/O-error handling.
- ARMv7 function `0xD84C`; ARMv6 `0x133A8`. Exact gate and loop addresses are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This proves the guarded fast path; it does not yet prove the default `ifstream<char>` instance always takes it. Next: verify the exact 4.3 `codecvt<char>` result and default filebuf locale/facet construction.

## Exact iPhoneOS 4.3 `__basic_file::xsgetn` retries only EINTR; positive short count returns — 2026-12-27

- Both ARM slices call `_fileno(FILE*)`, then `_read(fd,buffer,requestedCount)`. They retry only when `_read` returns `-1` and `___error()` reports errno4 (`EINTR`).
- Positive short results are returned unchanged; this low-level function does not compare result with requested count or loop to fill the remainder.
- ARMv7 entry `0x3F0A0`, `_fileno` call `0x3F0B2`, `_read` call `0x3F0BA`, EINTR test/retry `0x3F0BE–0x3F0CE`. ARMv6 entry `0x5CEB4`, `_fileno` `0x5CED0`, `_read` `0x5CEDC`, EINTR test/retry `0x5CEE0–0x5CEF8`. Exact import stub resolution is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: inspect higher-level `basic_filebuf<char>::xsgetn` to determine whether it accumulates these returned positive short counts.

## Exact iPhoneOS 4.3 `__basic_file::open` forwards filename to `_fopen` unchecked — 2026-12-27

- ARMv7 `__basic_file<char>::open` at `0x3EFAC` copies incoming filename to `r0` at `0x3EFB8`, checks mode/open-state, and calls the `_fopen` stub at `0x44CCC` (`0x3F046`).
- ARMv6 entry `0x5CCAC` copies filename at `0x5CCC0` and calls the `_fopen` stub at `0x65CCC` (`0x5CE40`). Both stubs resolve through `__picsymbolstub4` slot34 / nlist index4335 to `_fopen`.
- Neither slice tests the filename pointer for NULL before `_fopen`. If `_fopen` itself returns NULL, this libstdc++ function returns false and does not set the open marker.
- The outcome of `_fopen(nullptr, mode)` is still Open; the `libSystem` implementation is outside this proof. Exact machine-code PCs and boundaries are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## HRR dependency matched to exact iPhoneOS 4.3 SDK libstdc++ — 2026-12-27

- Re-read the original HRR Mach-O from the Library archive. Both ARMv6 and ARMv7 executable slices request `/usr/lib/libstdc++.6.dylib`, current version7.9.0 / compatibility7.0.0.
- The exact iPhoneOS 4.3 SDK dylib found in `EachAndOther/Legacy-iOS-SDKs` has matching ARMv6 subtype6 and ARMv7 subtype9 slices, matching install name, and matching current/compatibility versions in both slices.
- This proves the SDK copy is a direct architecture/install-version match for HRR's recorded dependency. It does not prove UUID identity with a particular physical device's system image, because `LC_LOAD_DYLIB` contains no UUID. Full correction and values are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- The earlier statement that the exact 4.3 SDK dylib was unavailable is explicitly withdrawn.

## Exact iPhoneOS 4.3 SDK libstdc++ binary located — 2026-12-27

- Found `iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib` in public repository `EachAndOther/Legacy-iOS-SDKs`, commit `f188cd4e635c290c8a041ce857981c3d1baebdc9`.
- Exact Git blob `d07a2c87ebf3df74016d4ec69b32afd74d0621b0`, decoded size1,534,928 bytes, FAT Mach-O with ARMv7 UUID `b2cac408951c3f3c9ba3cf563e54ce81` and ARMv6 UUID `1f0b199ef8fd388bbaed3eb6665d5b98`.
- Both slices identify themselves as `/usr/lib/libstdc++.6.dylib`, current version7.9.0, compatibility7.0.0. Exact slice offsets/sizes and dependency list are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This is an exact SDK binary, not proof yet of identity with every device's runtime image. Next: compare HRR's original Mach-O load command/imports and inspect the actual 4.3 library implementations.

## Pinned iPhoneOS 4.0 default `ifstream<char>` enables the `always_noconv` read loop — 2026-12-27

- `basic_ifstream()` constructs default `basic_filebuf<char>`; `basic_streambuf()` sets `_M_buf_locale=locale()`; default `locale()` resolves to `_S_global == _S_classic`.
- The classic C locale installs `codecvt<char,char,mbstate_t>`, and `codecvt<char>::do_always_noconv()` returns true. `basic_filebuf()` therefore obtains that facet from its default locale.
- In this pinned iPhoneOS 4.0 `libstdcxx-39` reference, the previously documented `basic_filebuf::xsgetn` positive-short-read completion loop is active for ordinary default-locale input `ifstream<char>` requests larger than the internal buffer. It retries positive partial counts until full or EOF.
- Exact source paths/blob identities and the iOS 4.0 versus HRR iOS 4.3 boundary are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. This is not yet a guarantee for the HRR 4.3 system dylib.

## Pinned iPhoneOS 4.0 filebuf may fill positive short reads before `istream::read` sees them — 2026-12-27

- `__basic_file<char>::xsgetn` retries `read(2)` only for `EINTR`; it returns a positive partial count directly.
- In the `basic_filebuf::xsgetn` optimized branch (`n > buffer_length`, `always_noconv`, input mode, not writing), positive partial counts are accumulated in a loop until the requested count is filled or an underlying read returns zero. The non-optimized branch delegates to the base streambuf path.
- This is pinned iPhoneOS 4.0 source evidence, not proof for the HRR iPhoneOS 4.3 dylib or for the exact selected codecvt predicate. Full blobs and conditions are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.

## Pinned iPhoneOS 4.0 `istream::read` sets EOF+FAIL on a short read — 2026-12-27

- In Apple's pinned `libstdcxx-39` source (`basic_istream::read`), `_M_gcount` receives the actual `sgetn` count; if it differs from the requested size, `eofbit | failbit` is set before returning.
- HRR's exact `LoadFromFile` disassembly independently confirms no stream-state/gcount test between `istream::read` and `LoadFromMemory`, so those reference flags do not form a caller-side early exit.
- Source blob/revision and the iPhoneOS 4.0 (not 4.3) version boundary are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Exact 4.3 library behavior remains Open.

## External C++ runtime source located; exact 4.3 binary still open — 2026-12-27

- Pinned Apple's open-source libstdcxx source tag `libstdcxx-39` at commit `dac27f80215d2c496945244c2cc83fadca676335`. In its `basic_file_stdio.cc`, `__basic_file<char>::open` passes the filename directly to `fopen`/`fopen64` without an explicit null check; `fstream.tcc` forwards the path into that method.
- touchHLE's `libstdc++.6.0.9.dylib` provenance is explicitly iPhoneOS 4.0 SDK, not 4.3. This is **reference evidence only**, not a byte-matched implementation for HRR's system library. Exact 4.3 null-pointer behaviour remains Open.
- Pinned source blob IDs and the version boundary are documented in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: trace `istream::read` state-setting in this pinned source and maintain the 4.0 vs 4.3 distinction.

## Failed PVR header leaves Texture dimension inputs uninitialized — 2026-12-27

- `LoadFromMemory` rejects invalid `PVR!` magic/unsupported format before writing `PVRLoader+0/+4`; these words are not initialized by the constructor either.
- `LoadFromFile` propagates the false parser result, `Submit` returns false for zero mip levels, but `Texture::loadPvr` continues and loads PVRLoader `+0/+4` into `Texture+0x2C/+0x30` after float conversion.
- Paired ARMv6/ARMv7 addresses and exact write/return boundaries are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. The actual stale values are unknown and intentionally not guessed.

## `PVRLoader` constructor initializes counters/pointer, not dimensions — 2026-12-27

- `PVRLoader::PVRLoader` writes zero only to `this+0x90` (mip-level count) and `this+0x94` (read-buffer pointer); it contains no stores to `this+0x00/+0x04`, the two dimension words later read by `Texture::loadPvr`.
- ARMv7 constructor `0xDBCC0` stores at `0xDBCC4/0xDBCC8`; ARMv6 constructor `0xDDA58` stores at `0xDDA5C/0xDDA60`. Full write-set is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: pair every `LoadFromMemory` false branch against writes to `PVRLoader+0/+4`, then finish the consumer stores to `Texture+0x2C/+0x30` without assigning concrete uninitialized values.

## `Texture::loadPvr` continues after a false `Submit` result — 2026-12-27

- `Texture::loadPvr` does not compare the boolean returned by `PVRLoader::Submit`; it proceeds directly to both `GL_TEXTURE_WRAP_S/T` parameter calls.
- ARMv7: `Submit` call `0x58DC0`, sampler calls `0x58DCC` / `0x58DE0`; ARMv6: `0x5A34C`, sampler calls `0x5A35C` / `0x5A36C`. Paired sequence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: determine whether the PVRLoader width/height words used after these calls were initialized when the parser returns false.

## `PVRLoader::Submit` zero-level path returns false without upload — 2026-12-27

- `Submit()` reads mip count at loader `+0x90`; zero branches directly to the epilogue before the compressed-upload loop and bypasses the `r0=1` success assignment. It therefore returns false with no `glCompressedTexImage2D` call.
- ARMv7: entry `0xDBE34`, zero test/branch `0xDBE48–0xDBE50`, success assignment `0xDBEC4`. ARMv6: entry `0xDDBD4`, zero test/branch `0xDDBE8–0xDDBF0`, success assignment `0xDDC60`. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: determine whether `Texture::loadPvr` tests `Submit`'s return and trace the dimension stores after a rejected PVR header.

## `Texture::loadPvr` does not gate `Submit` on `LoadFromFile` success — 2026-12-27

- Both ARM slices call `LoadFromFile` and then unconditionally call `PVRLoader::Submit`; the boolean result is overwritten by the next loader-object argument setup, with no compare or conditional branch.
- Call PCs: ARMv7 `0x58DB8 → 0x58DC0`; ARMv6 `0x5A344 → 0x5A34C`. Full evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Next: inspect `Submit`'s zero-mip-count return and confirm whether `Texture::loadPvr` checks `Submit`'s own result or continues into texture parameter/dimension stores.

## PVR read completion is not checked before `LoadFromMemory` — 2026-12-27

- On both ARM slices, `LoadFromFile` calls `istream::read(buffer,size)` and immediately passes the buffer to `LoadFromMemory`; there is no intervening stream-state, EOF/failbit or `gcount()` test.
- Exact PCs: read `0xDC014`, parser call `0xDC020` on ARMv7; read `0xDDDB4`, parser call `0xDDDC0` on ARMv6. `LoadFromMemory` receives only `void const*`, not the read length. See `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This proves a short-read is not rejected at the `LoadFromFile` call site before parsing. It does not assert parser acceptance or behavior for any actual truncated resource.

## PVR stream-open failure short-circuits before file read/parser — 2026-12-27

- After `basic_ifstream::open`, both ARMv6 and ARMv7 test the local stream-state word. Nonzero state stores `false`, destroys the stream and bypasses `seekg`, `tellg`, buffer allocation, `read`, and `LoadFromMemory`.
- Exact addresses and branch destinations are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md` (`0xDBFA4–0xDC0C8` ARMv7; `0xDDD44–0xDDE68` ARMv6).
- Still open: behavior for a null filename passed into `open`, short reads after a successful open, and how PVR parser failure is returned to `Texture::loadPvr`.

## `Texture::loadPvr` passes unchecked bundle-path results to `LoadFromFile` — 2026-12-27

- On both ARM slices, `pathForResource:ofType:`'s returned object is passed directly to `UTF8String` without a caller-side null comparison/branch.
- The returned `UTF8String` pointer is then passed unchanged as `r1` to `PVRLoader::LoadFromFile` without a caller-side null comparison/branch. Exact PCs and instruction sequence are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- This establishes only the absence of checks in `Texture::loadPvr`; behavior inside `LoadFromFile(nullptr)`, stream-open failure and parser failure remains open.

## Per-tile PVR reader/ownership path — 2026-12-27

- Both ARM slices show `loadMapTexture → ipl::loadPvrPtr`, which allocates a 72-byte `ipl::Texture`, calls its constructor, forwards the original `NSString*` to `Texture::loadPvr`, then builds a `boost::shared_ptr<ipl::Texture>`.
- `Texture::loadPvr` is the same helper already traced for the two special-base textures: `NSBundle mainBundle` → `pathForResource:ofType:@\"\"` → `UTF8String` → `PVRLoader::LoadFromFile`. The per-tile loader has no distinct bundle/file path.
- Exact paired addresses and ownership steps are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. Next: trace absent-resource/file-open error propagation only; do not repeat filename generation or unrelated asset audits.

## Free Map ID23 — exact sixteen per-tile PVR names (2026-12-27)

- `getMapFileName()` uses the exact format `map_fr%02d_%d_%d.pvr` in selector1/mapID23's `mapID>9` branch on both ARMv6 and ARMv7.
- `%02d` receives `mapID+1=24`; the next placeholder receives `Game+0xABC0 % 4`; the last receives `floor(Game+0xABC0 / 4)`. This yields exactly `map_fr24_{0..3}_{0..3}.pvr` across counter values0..15; all sixteen names and literal/object addresses are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- These are confirmed native resource requests, not proof that each payload is present or loads successfully. Next: trace `loadPvrPtr` to its actual file/bundle reader without repeating this branch.

## Free Map ID23 per-tile filename arguments — 2026-12-27

- `loadMapTexture()` calls `getMapFileName()` with `(Game+0xA7E4, Game+0xA7E0, Game+0xABC0 % 4, floor(Game+0xABC0 / 4))` in that exact register order on both ARMv6 and ARMv7.
- For fresh Free Map ID23 the sixteen normal-return passes supply `(1,23,remainder,quotient)` for counter values0..15. Exact call PCs, helper entries, local spill/load sites and all sixteen tuples are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- The third/fourth inputs are recorded as arithmetic remainder/quotient only; no x/y or row/column semantics are inferred. Exact output filenames remain open and are the next bounded action.
## Fresh Free Map per-tile texture entry — `Game+0xABC0` closed (2026-12-27)

- Both the Game constructor and `Game::LoadMapData(bool)` explicitly set `Game+0xABC0=0` in ARMv6/ARMv7. The per-map reset occurs before reading the selected map section.
- Fresh `startFreeGame()` calls `GameStart(false)`; `GameStart` calls `LoadMapData(true)`. Thus the first `Game::update()` sees zero and takes the `<=15` path to `loadMapTexture()`, not `GameScene()`.
- `loadMapTexture()` increments `Game+0xABC0` once at its normal-return epilogue. Static control flow gives sixteen normal-return loading passes at values0..15, then `GameScene()` on the next update when the value is16.
- Paired addresses and exact stores/branches are in `docs/GAME_UPDATE_DISPATCH_NOTES.md`. No runtime capture or PVR payload availability is claimed. Research score remains65.4%; this does not change playable-port readiness.

## Free Map ID23 special-base resource requests — 2026-12-27
## Free Map ID23 special-base resource requests — 2026-12-27

- `startFreeGame()` calls `loadStageTexture()`; `loadStageTexture()` calls `loadOverrideMap()` in both ARM slices.
- The `loadOverrideMap()` switch on `Game+0xA7E0` sends map ID23 (index19 after subtracting4) to a two-PVR branch. It requests `map_fr24_special_bases01.pvr` and `map_fr24_special_bases02.pvr` into `Game+0x53AC` and `Game+0x53F4` respectively.
- `Texture::loadPvr` resolves each name with `NSBundle mainBundle` → `pathForResource:ofType:@""` → `UTF8String`; `PVRLoader::LoadFromFile` opens the resulting path via `std::ifstream` before the existing PVR parser/upload path.
- Paired ARMv6/ARMv7 addresses, literal object/c-string pointers and evidence boundary are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`. No DAT was reparsed; the 65.4% research score is unchanged.

## Section24 event0 first-execution state — 2026-12-27

- Fresh map load is now confirmed in both ARM slices: Script::LoadMapEvent zeros the eight-word EventFlag bank Script+0x14..+0x30 and all twenty expression slots Script+0x78..+0xC4, including slot4 at +0x88. Script::Script() and ScriptInit() do not initialize these ranges.
- Before first event0 execution on a fresh section24 load, slot4 remains zero: event0 is the only section24 body with opcode3/expressionScript; event7 is wait/message/wait; event5's family0 expression is Game::getNeutralBaseCount(), not the Script substitution array.
- EventFlag group0 starts zero but is not guaranteed to remain zero until first turnEnd: section24 events1–5 can mutate bits under their documented trigger/branch gates (event1 bit7, event2 bit9, event3 bit10, event4 bit8; event5 bits14–17/21–24).
- Suspend-load is separate: after GameStart(true)/LoadMapData(true), the 72-word saved Script component restores the eight EventFlag words and all twenty expression slots. Do not assume slot4/group0 zero on resume.
- Full paired addresses, bounds and exact fill ranges are in docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md. This closes the previous HANDOFF task; no section24 event0 body reparse was performed.

## Free Map resource-selection path — 2026-12-27

- The Free Map selector/data-index distinction is now confirmed in paired ARMv6/ARMv7: `startFreeGame` writes selector1 to `Game+0xA7E4`, copies `FreeModeData+0` (map ID/index) to `Game+0xA7E0`, and `Game::LoadMapData` transfers those values separately to `MapData+0` and `MapData+4`.
- `MapData::readPackData` selector1 and selector5 share the same branch and construct the exact CFString literal `freemap.dat` in both slices. `ReadResourceData` → `ipl::File::readAllFileBundle` → `bundlePath` → `readAllFile` resolves the main-bundle resource; `ReadBuffPackData` then receives the zero-based `MapData+4` index and mode0.
- Corrected the prior DAT_FORMAT_NOTES claim that `Scene::Game::LoadMapData` always selects selector0. That was a Story-only conclusion incorrectly generalized to Free Map.
- Paired addresses and CFString object/c-string locations are recorded in `docs/DAT_FORMAT_NOTES.md`. No DAT section was reparsed; the 65.4% research score is unchanged.

## Current cross-stage status — 2026-12-27

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Latest verified native RE evidence checkpoint:** section24 event0's complete 344-command body and control flow are documented through cmd343. All10 flag-gated setup groups, all10 cleanup alternatives, Script-local MT19937 target selection, fallback-to-G0 path and the exact Script+0x78[4]=0 cleanup assignment are confirmed. All100 baseChain source/direction slots were independently replayed: each of the50 cleanup pairs matches its corresponding setup pair (zero mismatches). FreeMap ID23 ordinary mapWrite/mapFill are no-op; the distinct baseChain overlay overload remains active for mapKind1/3. See `FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md`.

## freemap.dat section26 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section26 / zero-based index25; bounds `[0x33776,0x35A22)`, size `0x22AC`; section SHA-256 `3f9125da26fd8ffc6f563c8a2e2e3fadc2c2a29d1f63f7d7e61412bff55a6818`.
- **Directory:** 27×27; mode0/control0x0C; 12 CP932 entries at section offsets `0x1100..0x1169`; cursor table at `0x1178`, first signed-BE16 delta+26; all256 chained reads end at event-count `0x1D4C` (file `0x354C2`), count7.
- **Events:** event0 type4/selector1, signed BE16 +19..+20=`0x001D`, 9 commands; event1 type0 immediate,2 commands; event2 type4/selector4/+19=0,7 commands; event3 type4/selector4/+19=2,16 commands; event4 type4/selector4/+19=1,16 commands; event5 type1 deferred,3 commands; event6 type4/selector5/+19=4 wildcard,99 commands. Total152 commands /1,151 wire bytes /999 native bytes.
- **Exact body hashes/bounds:** event0 `[0x1D6D,0x1DAB)`, native SHA `5cb8dedccd138db037fd1a085f7e710cde864c75afd944dc735ead72bdaf5d5d`; event1 `[0x1DCB,0x1DD5)`, `00abc6af8cfe6d6816acd21b64b0182f65a10853e0c250f6b54f3f18276a871b`; event2 `[0x1DF5,0x1E29)`, `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f`; event3 `[0x1E49,0x1EC7)`, `b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02`; event4 `[0x1EE7,0x1F65)`, `b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1`; event5 `[0x1F85,0x1F93)`, `34358024259a3bbda592eeff3a909faaac88ade7b18ec5bb4edff23abe1b28a7`; event6 `[0x1FB3,0x22AC)`, `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.
- **Evidence boundary:** directory structure is Confirmed. Caller/order semantics and event body operations remain open. No Map ID is assigned by index arithmetic.
- **Next:** trace section26's selector1/4/5 callers and type0/type1 scheduling; decode event6's99-command selector5 body. Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section26 — native callers and initial event lifecycle (2026-12-19)

- **Caller matrix:** event0 type4/selector1/signedBE16 turn29 is selected by `turnEnd()` before the turn-count increment (V7 `0x1D550`, V6 `0x1E1F0`). Events2/3/4 selector4 map to SetGameEnd states0/2/1 using `(4,4,state,0)`. Event6 selector5/+19=4 wildcard is selected by SetBaseUser only for a valid BASE_DATA row with oldOwner != newOwner, with EventCheck preceding the owner store (V7 `0x2CF38`, V6 `0x2DEB0`).
- **LoadMapEvent:** after ScriptStackClear (V7 `0x741D0`, V6 `0x75A14`), ScriptInit, and before returning, descriptors reach EventDataInit. Type0 calls ReserveScript; type1 writes Script+0x118. All section26 descriptors have +6=0.
- **Corrected ReserveScript:** when Script+0x108==-1 it directly initializes active event state and sets +0x108=index (V7 `0x70C5C..0x70C80`, V6 `0x72484..0x724A8`), bypassing the queue. When an event is active, it scans 16 queue slots and writes the first -1; it has no duplicate-index guard. This corrects the previous generic description that every type0 record is queued.
- **Type0 event1:** two opcode9 commands set BASE_DATA[80] and BASE_DATA[8] base_type_index to -1. Event1 is the first appearing type0 descriptor after StackClear and therefore becomes active directly.
- **Initial data:** BASE_DATA[8] at section+0x8F / file `0x33805`: `00 FF 05 FF 12 07 FF 00 00 00 00 00 00 00`; BASE_DATA[80] at section+0x47F / file `0x33BF5`: `00 FF 05 46 FF FF 51 00 00 00 00 00 00 00`. Both start type0, owner-1, neutral soldier5.
- **Event0 turn29:** nine source commands. It restores each base_type_index to0, sets each owner to0 using opcode11, then sets each soldier count to30 using opcode10. Between the two base transitions it calls `mapReWrite` with exact pairs `(0,8)` and `(8,0)`, respectively. These pairs were decoded from command bytes +2/+3; an earlier shorthand that described both as `(8,0)` is corrected.
- **Event6 trigger and queue:** each opcode11 calls AddSoldier then SetBaseUser. Both bases are valid after their preceding opcode9 restoration and both old owners -1 differ from new owner0, so both calls invoke `EventCheck(4,5,0,0)` and match event6 wildcard4. When event0 is active, the ordinary ReserveScript path scans free queue slots without deduplication; if two entries are free, event index6 can be queued twice. This is conditional on queue capacity; no live queue state is claimed.
- **Event6 source identity:** body `[0x1FB3,0x22AC)`, file `[0x35729,0x35A22)`,99 commands,761 wire bytes,662 native bytes, SHA `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`. Exact literals: command1 neutral count>=17; commands6,18,30,42 high per-state counts>=32. Exactly five native command strings differ from section28/29; other94 are byte-identical.
- **Research:** Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.


## freemap.dat section26 event6 — complete selector5 body (2026-12-19)

- **Source stream:** section `[0x33776,0x35A22)`; descriptor index6 at `0x1F93`; command stream `[0x1FB3,0x22AC)` / file `[0x35729,0x35A22)`. Exactly99 records,761 wire bytes,662 native bytes; concatenated native SHA-256 `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.
- **Five source-specific thresholds:** command1 neutral count>=17; commands6,18,30,42 base counts for states0,3,2,1 respectively >=32. All low count predicates remain<=4. Only five command strings differ from section28 event4/section29 event5;94 are byte-identical by command index.
- **Branch behavior:** neutral>=17 jumps to cmd98; otherwise high candidates states0,3,2,1 then low candidates same order. Candidate gates require the matching entry-state and two group0 bits clear. Count-pass candidates run tone/generalMessage/tone/flag updates then jump to common cmd97/cmd98. Counts5..31 meet neither high nor low threshold.
- **Original asymmetries:** High D cmd39 entry-state index2 vs count/message state1; Low D cmd95 clears group0 bit16 rather than17 and sets bit24. Do not normalize these.
- **Research:** Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.


## Section26 nested-command count correction (2026-12-19)

The structural note previously displayed147 as the sum of all section26 event commands. Re-adding the seven descriptor counts (9+2+7+16+16+3+99) gives **152**. The1,151 wire-byte total,999 native-byte total, all individual per-event counts, command-stream hashes, exact event end offsets and zero trailing bytes remain correct. Only the arithmetic total row and cross-references were corrected.


## Active native reverse-engineering task

Trace the exact Free Map ID23 per-tile texture-name arguments in `Game::loadMapTexture()` and `getMapFileName(int,int,int,int)` on both ARM slices. Establish the coordinate/index sequence and exact argument order, derive the resulting `map_fr24_*.pvr` names from the original format strings and native operands, then follow the selected name through `ipl::loadPvrPtr` to its bundle/file reader. The fresh path is now proven to enter `loadMapTexture()` for counter values0..15 on normal return; do not repeat the `Game+0xABC0` audit, enumerate unrelated files, reparse DAT sections, or infer missing assets from directory listings.
## freemap.dat section24 — structural checkpoint (2026-12-19)

- **Source:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section24 / zero-based index23; file bounds `[0x2EA00,0x31355)`, size0x2955; section SHA `5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c`.
- **Directory:** dimension factors18×18; trailing-span factors18,18; control offset0x0AAB, raw0x0C (mode0);12 CP932 prefix values across groups[4,4,4]; cursor table starts0x0B24, first signed-BE16 delta+26;256 reads end at0x19B8 (file0x303B8), event count8.
- **Events:** event0 type4/selector1/+19..+20=0x270F wildcard,344 commands; events1–4 type4/selector4 states0/2/1/3,7/5/5/5 commands; event5 type4/selector5/+19=4,99 commands; event6 type4/selector7,5 commands; event7 type1 deferred,3 commands. Total473 nested commands,3,740 wire bytes,3,267 native bytes; final cursor exactly0x2955, zero section trailing bytes.
- **Next:** trace event0's paired native caller and 344-command body. No event reachability, player-facing meaning or Map ID is inferred. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event0 — selector1 caller checkpoint (2026-12-19)

- **Descriptor:** section `0x19B9`, file `0x303B9`; type4/selector1; exact word +19..+20 `27 0F` =0x270F; appearance+6=0.
- **Caller:** Scene::Game::turnEnd() calls EventCheck(4,1,0,0) before incrementing Game+A7F8; call PCs V7 `0x1D550`, V6 `0x1E1F0`. The CheckExtraEvent selector1 branch V7 `0x6F8B0`, V6 `0x710E0` accepts0x270F unconditionally; otherwise it compares the signed BE16 word with getTurnCount(). Argument3 is unused by selector1.
- **Reservation:** after the predicate, Script::EventCheck still applies hasWinner; if false it calls ReserveScript(0). The no-active path sets Script+0x108=0 directly; the active path scans the16 slots at +0xC8 without deduplicating. The 344-command body is not executed inline during turnEnd.
- **Body:** event0 `[0x19D9,0x24A3)`, 344 commands,2762 wire/2418 native bytes, native SHA `94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf`.
- **Next:** decode the complete344-command body and paired handler branches. Static caller only; no live playthrough or queue contents claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event0 — command-prefix trace (2026-12-19)

- **Prefix:** section `[0x19D9,0x1A11)`, absolute file `[0x303D9,0x30411)`, commands0–7.
- **Cmd1:** opcode3/action6, Script+0x78 index4, operation1/add, signed literal1; increments the existing slot4.
- **Cmd2:** opcode37/category0/target4, GetExpressionVariable(type6,arg4), operator0==, signed literal2; predicate Script+0x78[4]==2. True skips cmd3; false executes opcode26 Game::mapReWrite(1,87).
- **Cmd5:** opcode37/category1/target7; group0 bit0 expected-set; if set, skip cmd6; if clear, Game::mapReWrite(0,24).
- **Cmd7:** opcode12 configures directed BASE_DATA link21/dir0 to base11/dir1 with passability0; byte+7=-1 selects ArmyArrival if ArmyCarry finds a matching active ARMY_DATA record. No live array state is inferred.
- **Correction:** cmd0 is opcode41, not ifScript. The earlier preliminary category13 description was wrong; byte0x25 is opcode37 and cmd2's category byte is0. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event0 — full344-command structure (2026-12-19)

- **Body:** `[0x19D9,0x24A3)`,344 commands,2,762 wire/2,418 native bytes, native SHA `94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf`.
- **Opcode census:** opcode3=11; opcode4=20; opcode12=100; opcode25=50; opcode26=100; opcode37=11; opcode38=20; opcode39=1; opcode41=30; opcode42=1.
- **Phase A:** core groups begin `[7,27,47,67,87,107,127,147,167,187]`; group0 bits `[0,1,2,3,4,5,6,11,12,13]`; each group5 baseChain +10 mapWrite +flag clear; groups0–8 have two shared advances plus if/set-bit + goto-skip; group9 goes to the opcode39 dispatcher.
- **Phase B:** cmd203 carries10 target command indices `[204,218,232,246,260,274,288,302,316,330]`; each alternative has14 commands,5 baseChain,5 mapFill, one flag set and one action6 operation0 expression command. First9 exit via goto343; final block ends at cmd343 ScriptFuncEnd.
- **Correction:** cmd3/cmd6 in the opening prefix are opcode38 gotoScript to343/24, not opcode26 mapWrite. `Event0 command-prefix proof` in the native note has the corrected raw table and behavior.
- **Next:** resolve opcode39 and expression action6 op0; preserve numeric geometry tuples and RNG implementation as Open until native handlers are mapped. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event0 — opcode39 RNG and action6 reset (2026-12-19)

- **Opcode39:** paired randomGotoScript V7/V6 `0x6E0F0/0x6F8EC`; body command203 at section/file `0x201A/0x30A1A`, bound10, targets `[204,218,232,246,260,274,288,302,316,330]`. Uses Script-local RNG receivers `0x108BC8/0x10ABC8`, not Game RNG. Common::Random V7/V6 `0x3EC68/0x3FF9C`: n<=0 returns0 without draw; n>0 consumes one MT word and returns `(word>>4)%n`. Native modulo, not rejection sampling; no equal-probability claim.
- **Action6 op0:** cmd216 at section/file `0x2093/0x30A93` and cmd342 at `0x2495/0x30E95`, both native `03 06 00 04 00 00 00 00 00 00 00`. They assign immediate0 to Script+0x78[4]. Paired action6 op0 assignment path: V7 entry/action region `0x703A0/0x7077C–0x707F0`; V6 `0x71BD8/0x71FA8–0x7201C`.
- **Next:** source-replay the full numeric baseChain/mapWrite/mapFill tuple inventory. Script RNG seed/runtime state and all map visual/owner/army runtime facts remain Open.


## freemap.dat section24 event0 — full numeric tuple audit (2026-12-19)

- **Counts:**50 setup baseChainScript;100 mapWriteScript;50 cleanup baseChainScript;50 mapFillScript. All250 records were independently read from the original DAT by nested command index.
- **Graph:** all50 cleanup links mirror the setup source BASE_DATA index/direction exactly, changing target to -1. All passability bytes are0; cleanup target-direction byte is0. Group0 bits `[0,1,2,3,4,5,6,11,12,13]` clear at setup group ends and are set by their matching alternative block.
- **ArmyCarry modes:** 39 setup records use -1; 11 use11 (G4 cmd90, all G8 cmds167/170/173/176/179 and all G9 cmds187/190/193/196/199). All50 cleanup records use11. Native meaning remains conditional on an old/conflicting link and a matching active ARMY_DATA record: -1 selects ArmyArrival, 11 selects ArmyVanish(...,11).
- **Map keys:** all100 mapWrite pairs and50 mapFill pairs are listed in the ten-group matrix. Each group's five mapFill pairs equal the first key from mapWrite pair positions0,2,4,6,8.
- **Integrity:** four category-specific native/wire SHA-256 pairs and the unchanged event0 global body hash are in the native caller note. No Game+0xA7E0 mode, live base/army state or player-visible map label is inferred.
- **Next:** trace section24 event5, type4/selector5/+19=4, through SetBaseUser and decode its99-command body. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event5 — selector5 caller and 99-command body (2026-12-19)

- **Caller:** paired SetBaseUser V7/V6 `0x2CE2C/0x2DDA4`; valid BASE_DATA row (type != -1) and oldOwner != newOwner gate; EventCheck `0x2CF38/0x2DEB0` with arguments `(4,5,newOwner,0)` before owner store `0x2D120/0x2E098`. Selector5 CheckExtraEvent V7/V6 `0x6F984/0x711B4` compares signed descriptor+19 to4 (wildcard) or caller newOwner. +20 unread. Common hasWinner gate and ReserveScript still apply.
- **Descriptor:** section/file `0x25CF/0x30FCF`; type4/selector5; signed +19=4; +20=0; appearance+6=0.
- **Body:** section `[0x25EF,0x28E8)`, file `[0x30FEF,0x312E8)`,99 commands,761 wire/662 native bytes; native SHA `4f4cc7eafd8b7ecfdc2f78413fdd997ce6f01817790400fb9880bb27bb9116e8`; wire SHA `b5512fb7d96c2e0e2e8bc158196fb3bddb64758130f64fef2cc29f952d0b1db7`.
- **Branches:** global neutral-base count>=14 exits; high phase uses entry/flag gates plus state base count>=22; low phase uses paired entry/flag gates plus state count<=3. Eight ordered candidate branches, with tone/generalMessage/tone/flag transitions, terminal ScriptFuncEnd.
- **Source anomalies:** High D (state1 count/message) checks isEntryState(2); Low D clears group0 bit16 while High D sets bit17. Both are source-confirmed and retained.
- **Runtime boundary:** actual mode, BASE_DATA owner/type/count, entry flags, group0 flags and generalIds/localized text remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event1 — selector4/state0 end-result body (2026-12-19)

- **Caller:** SetGameEnd state0 calls EventCheck(4,4,0,0) only after entry bit0 set, Game+A810[0]==0 and GetSoldier(0)==0; it sets A810[0]=1 before the call. Paired PCs V7 `0x15D1C`, V6 `0x16830`.
- **Descriptor:** section/file `0x24A3/0x30EA3`; type4/selector4; signed +19=0; +20=0; appearance+6=0.
- **Selector semantics:** CheckExtraEvent selector4 V7/V6 `0x6F978/0x711A8` compares signed descriptor byte+19 with the supplied state index. Event1 matches state0; byte+20 is not read. Common hasWinner gate remains.
- **Body:** section `[0x24C3,0x24F7)`, file `[0x30EC3,0x30EF7)`,7 commands,52 wire/45 native bytes; native SHA `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f`; wire SHA `d30ef9eaa85124f9292012b20dad69938ab0bcc4bb251fb81df66f32983bacf3`.
- **Effects:** tone-in/tone-out duration8; generalMessage STATE_DATA[0]/base26 with dynamic EventData field3; set group0 bit7; wait10 (=20 Script/EventCtrl update calls); EventData `(2,1,0,0)`; gameEndScript(1) writes Game+A850=1 and clears ScriptStack.
- **Evidence boundary:** runtime entry/ruin/soldier gates, generalId, localized output and result1 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event2 — selector4/state2 five-command body (2026-12-19)

- **Caller:** SetGameEnd state2 requires entry bit2 set, Game+A810[2]==0 and GetSoldier(2)==0; it sets A810[2]=1 before EventCheck(4,4,2,0). Paired call PCs V7 `0x15E28`, V6 `0x1693C`.
- **Descriptor:** section/file `0x24F7/0x30EF7`; type4/selector4; signed +19=2, +20=0, appearance+6=0. Selector4 compares signed +19 with the state index, so this is state2.
- **Body:** section `[0x2517,0x253F)`, file `[0x30F17,0x30F3F)`,5 commands,40 wire/35 native bytes; native SHA `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91`; wire SHA `6042be57d16e99eb23faa9d0c266fe1b73e3269401541414c2add98872e38d87`.
- **Effects:** tone-in/tone-out duration8; generalMessage STATE_DATA[2]/base26 with dynamic EventData field3; set group0 bit9; ScriptFuncEnd. No Game+A850 result write or ScriptStackClear.
- **Correction:** previous handoff labelled event2 state1; +19=2 and paired caller prove state2. Event3 +19=1 is state1. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event3 — selector4/state1 five-command body (2026-12-19)

- **Caller:** SetGameEnd state1 requires entry bit1 set, Game+A810[1]==0 and GetSoldier(1)==0; it sets A810[1]=1 before EventCheck(4,4,1,0). Paired call PCs V7 `0x15DA0`, V6 `0x168B4`.
- **Descriptor:** section/file `0x253F/0x30F3F`; type4/selector4; signed +19=1, +20=0, appearance+6=0. Selector4 compares signed +19 with the state index, so this is state1.
- **Body:** section `[0x255F,0x2587)`, file `[0x30F5F,0x30F87)`,5 commands,40 wire/35 native bytes; native SHA `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64`; wire SHA `318a345dc6453a008e207712b782589e7da47a4cd3b666ef5f19f86495df21b0`.
- **Effects:** tone-in/tone-out duration8; generalMessage STATE_DATA[1]/base26 with dynamic EventData field3; set group0 bit10; ScriptFuncEnd. No Game+A850 result write or ScriptStackClear.
- **Evidence boundary:** entry/ruin/soldier gates, generalId, localized output and player-facing meaning remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event4 — selector4/state3 five-command body (2026-12-19)

- **Caller:** SetGameEnd state3 requires entry bit3 set, Game+A810[3]==0 and GetSoldier(3)==0; it sets A810[3]=1 before EventCheck(4,4,3,0). Paired call PCs V7 `0x15EB0`, V6 `0x169C4`.
- **Descriptor:** section/file `0x2587/0x30F87`; type4/selector4; signed +19=3, +20=0, appearance+6=0. Selector4 compares signed +19 with the state index, so this is state3.
- **Body:** section `[0x25A7,0x25CF)`, file `[0x30FA7,0x30FCF)`,5 commands,40 wire/35 native bytes; native SHA `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07`; wire SHA `54d50d496168255793b8ca0c4d75ee2946156a58653c3d65c4fd6323617e9fe4`.
- **Effects:** tone-in/tone-out duration8; generalMessage STATE_DATA[3]/base26 with dynamic EventData field3; set group0 bit8; ScriptFuncEnd. No Game+A850 result write or ScriptStackClear.
- **Evidence boundary:** entry/ruin/soldier gates, generalId, localized output and player-facing meaning remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 event6 — selector7 anchor0 caller (2026-12-19)

- Descriptor: section/file 0x28E8/0x312E8; type4, selector byte+18=7, signed anchor byte+19=0, appearance+6=0.
- Paired SetGameEnd selector7 call PCs: V7 0x15D34, 0x15DB8, 0x15E40, 0x15EC8; V6 0x16848, 0x168CC, 0x16954, 0x169DC. Each follows a gate requiring Game+0xA7EC bit i, Game+0xA810[i]==0 and GetSoldier(i)==0.
- Argument correction: calls are EventCheck(4,7,0,0), not EventCheck(4,7,i,0). The i value is for selector4; selector7 gets the zero GetSoldier result in both remaining args.
- Selector7 predicate: both slices require entryState(0), not ruinState(0), and every other entered state 1–3 to be either IsUnion(0,j) or ruinState(j). It reads signed descriptor+19 and does not use external integer args or descriptor+20.
- Script::EventCheck then applies hasWinner; on false it reserves the matched event index. No inline body execution at the SetGameEnd caller.
- Next: independently parse/decode event6's five nested commands and verify opcode handlers. Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section24 event6 — selector7 body (2026-12-19)

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section/file 0x28E8/0x312E8; type4/selector7/anchor0; body section [0x2908,0x2927), file [0x31308,0x31327), five commands,31 wire/26 native bytes. Wire SHA cec4f12a834317ea641fee765474d17389629e319869120ea2464fe5f20b122e; native SHA 35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9.
- Paired ScriptFunc dispatch confirms opcode28 wait, opcode0 message, opcode1 generalMessage, opcode40 gameEndScript. The sequence is wait20 updates → addEventText(2,0,0,0) → wait20 updates → generalMessage(STATE_DATA[0],base11, first arg0; runtime g from STATE_DATA[0]+0x14) → write numeric0 to Game+0xA850 and ScriptStackClear.
- Both wait handlers store 2×10=20 countdown units. Both ScriptStackClear versions set all16 queue slots and Script+0x108/+0x110/+0x118 to -1; they do not explicitly write +0x10C or +0x114. There is no opcode42/ScriptFuncEnd.
- The complete paired handler table, exact command bytes, EventData formula and Confirmed/Inferred/Open boundaries are in docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md.
- **Next:** trace section24 event7's type1 deferred-start scheduling and RunStartScript consumer in ARMv6/ARMv7, then decode its three original nested commands. Preserve exact type1 scheduling boundary and source bytes/hash; do not infer localized text or result labels.
- Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section24 event7 — type1 deferred-start lifecycle (2026-12-19)

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section/file 0x2927/0x3127; type1; appearance byte+6=0; index7; three commands. Body section [0x2947,0x2955), file [0x31347,0x31355), 14 wire/11 native bytes; wire SHA 26d04e0872d39359e4ad0e80a1cbb772719d7ae381525f89a06514f12aec4a4b; native SHA 88d57596876c45c245494a4f47d7d01225b36b9ca712954c1c285cc69c38f711.
- Paired EventDataInit type1 routes V7 0x73F34/0x73F3C/0x73F44 and V6 0x75778/0x75780/0x75788: after IsEventAppear, store descriptor index7 into Script+0x118, not ReserveScript.
- Paired RunStartScript V7 0x70CD0 and V6 0x724FC: if +0x118!=-1, ReserveScript(index), clear +0x118 to -1; always set byte +0xB48=1. It is called by several Game transition paths; toStartAnimation gate is Game+0xA7E4==1; updateStageAnimation, updateMapView and updateFadeIn have separate caller-side gates; suspend-load has additional calls.
- Body: wait20 → addEventText(2,222,0,0) → wait20. No explicit end opcode. ScriptFunc compares command index to count and branches to ScriptFuncEnd at V7 0x73BD8 / V6 0x7541C when all3 commands have been consumed. ScriptFuncEnd V7 0x70D00 / V6 0x7252C resets active state, drains one queued entry if present, then calls endEventScene.
- **Next:** section24 event5, type4/selector5/anchor4, 99-command body. Trace its SetBaseUser/owner-change caller and selector5 predicate in both slices, then decode the exact original nested command stream. No player-facing identity/result label inferred.
- Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section24 event5 — selector5 source and caller (2026-12-19)

- Descriptor section/file 0x25CF/0x30FCF; type4, selector5, signed +19=4 wildcard, appearance +6=0. 99 nested commands.
- Original section SHA 5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c. Body section [0x25EF,0x28E8), file [0x30FEF,0x312E8), 761 wire/662 native bytes; wire SHA b5512fb7d96c2e0e2e8bc158196fb3bddb64758130f64fef2cc29f952d0b1db7; native SHA 4f4cc7eafd8b7ecfdc2f78413fdd997ce6f01817790400fb9880bb27bb9116e8. Cursor ends exactly at event6 descriptor.
- SetBaseUser paired entry V7 0x2CE2C / V6 0x2DDA4. It calls EventCheck(4,5,newOwner,0) at V7 0x2CF38 / V6 0x2DEB0 only if BASE_DATA type-index != -1 and current owner at +0x04 differs from newOwner. EventCheck precedes the later owner write at V7 0x2D120 / V6 0x2E098.
- CheckExtraEvent selector5 branch V7 0x6F984 / V6 0x711B4: signed descriptor+19==4 is wildcard true; otherwise compare signed descriptor byte with newOwner. Byte+20 is not read. Shared EventCheck hasWinner/reservation gates apply.
- Opcode census: 0x25×33, 0x16×16, 0x04×16, 0x26×15, 0x29×10, 0x01×8, 0x2A×1. Paired dispatch correction: 0x25=ifScript, 0x26=gotoScript, 0x29=pass-through.
- **Next:** map all eight event5 branch blocks and their exact guard/side-effect conditions; trace tone and generalMessage fields and flag transitions on both slices. Runtime count/flag values and player-facing labels remain Open.
- Stage0–3 remains65.4% (17/26); no percentage change from documentation.


### Section24 event5 opcode-index correction (2026-12-19)

Paired ScriptFunc jump tables confirm native byte0x25=37→ifScript, 0x26=38→gotoScript, 0x27=39→randomGotoScript, 0x28=40→gameEndScript, 0x29=41→command-index-only pass-through, and 0x2A=42→ScriptFuncEnd. Event5 contains 33 ifScript,15 gotoScript,10 pass-through and one explicit ScriptFuncEnd. This corrects the earlier one-position-lower shorthand; paired PC evidence is in FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md. ConditionCheck and every event5 branch operand remain active work.


### Section24 event5 ConditionCheck — paired ARMv6/ARMv7 (2026-12-19)

- ConditionCheck V7 0x73408 / V6 0x74C50; used branches: family0 V7 0x73444 / V6 0x74C8C; family1 V7 0x7353C / V6 0x74D84; family5 V7 0x7370C / V6 0x74F54.
- Family0: `GetExpressionVariable(cmd[4], BE16(cmd+5))` compared with a literal BE32 at cmd+10 (event5 RHS mode cmd[8]=0). Operator selectors0..5 map ==, !=, <, >, <=, >=.
- Family1 expression mapping: family byte1 / argument0 -> getNeutralBaseCount; arguments1..4 -> getBaseCount(argument-1); other family1 args return0.
- Family1 flag guard: EventFlag(category=cmd[6]&0x7F,index=BE16(cmd+4),op=3 flopCheck), compare with cmd[6]>>7. Event5 uses0x80 on every guard, therefore tests whether category0/index is set.
- Family5: compare isEntryState(cmd[4]) with expected cmd[5]; all event5 records expect0, so true means state is not entered and branches to the next block.
- The paired GetExpressionVariable entries are V7 0x70240 / V6 0x71A78; EventFlag V7 0x700C4 / V6 0x718FC.
- Exact instruction-level evidence and operands are saved in FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md. Next step is to finish the eight block guard + mutation graph with tone/generalMessage fields.


### Section24 event5 ConditionCheck operand-order correction (2026-12-19)

The paired ARM code executes CMP(RHS,LHS). Condition selector4 means RHS<=LHS, equivalent to expression LHS>=literal RHS; selector5 means RHS>=LHS, equivalent to LHS<=RHS. Correct event5 thresholds: cmd1 jumps to ScriptFuncEnd when neutralBaseCount>=14; commands6,18,30,42 branch into their bodies when their indexed getBaseCount>=22; commands54,66,78,90 branch into their bodies when getBaseCount<=3. Therefore the script proceeds past its global gate only when neutralBaseCount<14. The detailed technical note explicitly documents this register order; this supersedes any shorthand that presents selectors as LHS op RHS.


## freemap.dat section24 event0 — map ID23 routing (2026-12-19)

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Paired startup code: `startFreeGame` V7 0x3A0D8 / V6 0x3B300; Game+0xA7E4=1 (FreeMap pack selector), Game+0xA7E0=FreeModeData[0] (actual map ID). Section24 selects actual ID23 from the 40 indexed sections.
- Ordinary event0 mapWrite IDs accepted by the two-argument mapReWrite switch exclude23 (accepted5,7,9,18,19,20,21,26,30,33,36,39); mapFill accepted IDs20,29,35,39. Therefore the100 mapWrite and50 mapFill opcodes are no-op for ID23.
- Special `baseChainScript` remains active: paired handlers V7 0x71FB4 / V6 0x737D4 call the 4-argument mapReWrite overload at V7 0x72120/0x7226C/0x7235C/0x7244C and V6 0x73940/0x73A8C/0x73B7C/0x73C6C. Overload V7 0x2A23C / V6 0x2B124 maps kind1 to vertical vector +0xA3EC and kind3 to horizontal +0xA3E0; bool true removes existing key, false adds on a miss.
- Open: runtime BASE_DATA coordinates and prior reciprocal links; actual overlay mutations in a live run; random branch selection and initial state; user-visible identity of numeric ID23.
- No Stage0–3 percentage change; documentation-only evidence is not progress-score completion.


## freemap.dat section24 event0 — setup groups G0–G5 (2026-12-19)

- Completed per-command baseChainScript caller/effect analysis for source commands10,13,16,19 and full G1–G5 setup groups; G0 structure and exact numeric tuple matrix already saved.
- Group0 flag gates and clears: G0 bit0 at cmd22; G1 gated bit1, clears at42; G2 gated bit2, clears62; G3 gated bit3, clears82; G4 gated bit4, clears102; G5 gated bit5, clears122. Each next group has a true branch to its first command and a false goto that skips to the following gate.
- 25 setup links have both reciprocal BASE_DATA neighbor writes and both passability fields set0; old link handling remains conditional via GetChain/ArmyCarry. One decoded G4 record, cmd90, uses ArmyCarry mode11 and therefore calls ArmyVanish(armyIndex,11) only if a matching active army exists; other decoded setup records use mode-1/ArmyArrival.
- FreeMap ID23 overlay attempts for groups G0–G5 are listed individually in technical trace. For each, one supported kind1 or kind3 side can add a vertical/horizontal chip; the other kind0/2 side is a no-op. Actual coordinate keys and old reciprocal removals depend on runtime BASE_DATA.
- All ordinary mapWrite records interleaved with these setup groups are no-ops on ID23.
- **Next:** continue G6 from command127, then G7–G9; preserve exact direction/ArmyCarry exceptions and gate bits11–13.
- Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section24 event0 — full setup/cleanup graph (2026-12-27)

- Section24 event0 is decoded from original `freemap.dat` through all344 command records and terminal cmd343. G0–G9 setup and all ten cleanup alternatives are recorded with exact branch targets and paired ARMv6/ARMv7 effects.
- All100 `baseChainScript` records were independently replayed. Each cleanup group's five `(source BASE_DATA index, direction)` tuples match the corresponding setup group's five tuples: 50/50 exact matches, zero mismatches. Setup modes are39 × -1 and11 × 11; cleanup modes are50 × 11.
- Section24 loads as actual FreeMap ID23. Ordinary mapWrite/mapFill are no-op for this ID; the special four-argument baseChain overlay rewrite handles mapKind1/3 only.
- **Next:** prove first-execution state for Script+0x78[4] and EventFlag group0 on fresh Game/Script construction, plus distinguish suspend restoration. Current documented research percentage remains65.4% (17/26); this does not represent playable-port readiness.
- **Playable-port readiness:** 0%, as recorded in `docs/PROJECT_STATUS.md`. No release date is currently supportable.


## iPhoneOS 4.3 SDK system-image initializer inventory (2026-12-28)

- Pinned source: `EachAndOther/Legacy-iOS-SDKs` commit `f188cd4e635c290c8a041ce857981c3d1baebdc9`. This is a separate SDK source; the game ZIP remains unchanged and is still the only app-specific source archive.
- Confirmed ARMv6/ARMv7 Mach-O files and exact Git blob IDs/UUIDs for Foundation, CoreFoundation, QuartzCore, SystemConfiguration, AudioToolbox, StoreKit, `libgcc_s.1.dylib`, `libobjc.A.dylib`, and `libSystem.B.dylib`; full table is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Foundation, CoreFoundation, QuartzCore, SystemConfiguration, AudioToolbox, StoreKit, and `libgcc_s` have no `__mod_init_func` section in either slice.
- `libobjc` has one initializer per slice: `__objc_init` (ARMv6 pointer `0x1000`, ARMv7 Thumb pointer `0x1001`). `libSystem` has one: `_libSystem_initializer` (ARMv6 `0x1280`, ARMv7 Thumb `0x1421`).
- No direct imported C++ symbols for `ios_base::Init`, libstdc++ locale-ID allocation, `has_facet`, or `use_facet` were found in the inspected image symbol tables. Objective-C `+load` execution and transitive callbacks are not ruled out by this import scan.
- **Open:** match the SDK candidates' UUIDs/build identities to exact on-device/runtime images; trace both found initializer bodies and inspect the remaining app-linked/transitive system dependencies. This does not change the finite Stage 0–3 milestone accounting or playable-port readiness.


## libobjc imports Block invocation helpers but not Block ownership/GC setup — 2026-12-29

- Pinned iPhoneOS4.3 `usr/lib/libobjc.A.dylib` blob SHA-1 `4c1097dfe511c70f5446bc2a296858ae290a2297`; binary length **2,287,808 bytes** (corrects the earlier 2,325,939-byte table typo). ARMv6 UUID `8e441dd98af23222976ef3dfb358f8bd`; ARMv7 UUID `6b51e76fde9f381bb7b3bc5badbfee3a`.
- Both slices have one `__mod_init_func` entry targeting `__objc_init` (V6 pointer `0x1000`, V7 Thumb pointer `0x1001`). Direct dependencies are libstdc++, libgcc_s and libSystem.
- Exact Block undefined imports in both slices: `__Block_copy`, `__Block_has_signature`, `__Block_release`, `__Block_use_stret`. No imports of `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`; full-slice byte-string scan also finds none of those three names.
- Existing paired `__objc_init` trace registers dyld image-state callbacks (V6 PCs `0x1034/0x1048`; V7 `0x1028/0x1036`). The imports do not expose a direct call edge from `libobjc` to the three ownership/GC setup functions.
- **Confirmed:** `libobjc` uses Block copy/release/signature/stret helpers, but it does not directly import or directly name-call the three Block ownership/GC setup APIs. This closes only the direct `libobjc` edge; other images and synthesized indirect lookups remain open. Exact slice extents, stub VAs and blob verification are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Open / next:** inspect Foundation's image-load / Objective-C `+load` path and its direct/indirect references to the three Block setup functions. Preserve the already-proven dyld state-45-before-module-initializer ordering and keep exact device-runtime UUID matching open.


## Foundation early NSObject +load does not configure Block ownership/GC callbacks — 2026-12-29

- Pinned Foundation blob SHA-1 `87dd8faf9b169bd3eed3a57a7843943c3b815bff`; verified file length **4,072,176 bytes** (corrects earlier 4,140,045-byte table value). ARMv6 UUID `717fe9fa1b893c8bb0b37c8a48ff6754`; ARMv7 UUID `09ff368178c5321c9715b9c8d491d53f`.
- Both slices have no `__mod_init_func`; each has one `__objc_nlcatlist` entry for the non-lazy `NSObject` category and no `__objc_nlclslist`. Its +load IMPs are V6 `0x19C0A`, V7 `0x19504`.
- Paired +load bodies each make one direct BL to `__NSInitializePlatform` (V6 PC `0x19C0E` → `0x0D2CA`; V7 PC `0x19508` → `0x0CF48`) and immediately return. The helper reads environment flags such as `NSZombieEnabled` and `NSDeallocateZombies` and sets diagnostic/platform flags.
- Foundation's Block-related undefined imports are only `__Block_copy` and `__Block_release`; it does not import `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`, and none of their names occur in either complete slice. `_dlsym` is imported, so arbitrary synthesized lookup elsewhere is not globally excluded; the inspected +load body itself contains no dlsym or Block setup call.
- **Confirmed:** the Foundation pre-initializer NSObject +load path is diagnostic/environment setup and supplies no direct or indirect call to the three Block ownership/GC setters. Exact method bytes, category list pointers and paired addresses are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Open / next:** trace relevant `_dlsym` callsites/arguments or the next actual runtime callback path before concluding no dynamic setup route exists. Keep device-runtime UUID matching open.


## libobjc's dynamic lookup is for the CoreFoundation constant-string class, not Block setup — 2026-12-29

- Pinned `libobjc.A.dylib` blob SHA-1 `4c1097dfe511c70f5446bc2a296858ae290a2297`; both ARM slices were scanned. It imports the dlopen/dlsym/dlclose family as well as ordinary Block invocation helpers, but no `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`.
- In ARMv6 `__read_images` (start `0x12E4`), the direct call sequence is `_dlopen` PC `0x1414`, `_dlsym` PC `0x1428`, and `_dlclose` PC `0x144C`. The `_dlsym` second argument is formed from the PC-relative literal at `0x1B4C` and resolves to the cstring `__CFConstantStringClassReference` at VA `0x188E8`.
- ARMv6 also has `_dlopen` at `0x13D5C` in `_map_images_nolock`; it is a separate image-path/handle path, not a `_dlsym` call. ARMv7 has the same `__CFConstantStringClassReference` string at slice offset `0x128C8`, but no direct `_dlsym` branch caller was found in the paired Thumb-2 call scan.
- Foundation's one non-lazy `NSObject +load` method calls only `__NSInitializePlatform` and returns. Its `_dlsym` import has no direct branch call or absolute slot/stub address reference located in either slice. It imports Block copy/release only and contains none of the three setup names.
- **Confirmed:** the direct `libobjc` dynamic lookup located in ARMv6 targets `__CFConstantStringClassReference`, not a Block setup API. The pre-initializer Foundation +load path does not call `_dlsym` or Block setup. These close the proposed direct/dlsym paths in the two inspected images, not every possible indirect runtime-created function pointer.
- **Open / next:** enumerate other SDK system/framework images that are in the early load closure and inspect their undefined imports, Objective-C load surfaces and any direct/synthesized lookup paths for the three Block setup APIs. Preserve the existing libSystem/libdispatch negative call-chain result and the unresolved exact device-runtime UUID match.


## Remaining usr/lib/system leaf images contain no Block setup initializer/caller surface — paired ARMv6/ARMv7 census (2026-12-29)

- Six remaining leaf images were checked from the pinned SDK commit: `libcache`, `libcopyfile`, `liblaunch`, `libmacho`, `libnotify`, and `libremovefile`. Exact Git blob SHA-1s, file sizes and paired UUIDs are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- Both slices of all six have only direct dependencies on `libgcc_s.1.dylib` and `libSystem.B.dylib`; no `__mod_init_func`, `__mod_term_func`, Objective-C sections or `LC_ROUTINES`.
- Neither architecture in any of the six imports `__Block_use_RR`, `__Block_use_GC`, or `__Block_use_GC5`; no `_dlsym`, `_dlopen`, or `_dlclose` import; complete-slice scans find none of the three setup names.
- `libcache` imports only `__NSConcreteGlobalBlock` among Block symbols; `libnotify` imports Block copy/object assign/object dispose/release and concrete global/stack block classes. These are ordinary Block API dependencies, not runtime setup calls. The other four have no Block undefined imports.
- **Confirmed:** the remaining six `usr/lib/system` leaf images expose no initializer/ObjC load or direct Block setup import/dynamic-loader path in either slice. This closes only the leaf-image subset; higher-level frameworks are still Open.
- **Open / next:** inspect `CoreFoundation.framework/CoreFoundation`, the provider image for `__CFConstantStringClassReference` requested by the known ARMv6 `libobjc.__read_images` `_dlsym` call, then continue the framework load closure.


## CoreFoundation automatically installs Block RR callbacks from LC_ROUTINES — paired ARMv6/ARMv7 trace (2026-12-29)

- Pinned `CoreFoundation.framework/CoreFoundation` blob SHA-1 `c231496fc08ca04e4d22554a1e44ecfbdf22f08c`, 3,937,936 bytes. ARMv6 UUID `436c685ea7c73a9daacb0bf51b404074`; ARMv7 UUID `a8444f997111304c9571b3ff974b769c`.
- Both slices have `LC_ROUTINES` and no `__mod_init_func`: V6 `init_address=0x7BE69` → `___CFInitialize@0x7BE68`; V7 `0x79035` → `___CFInitialize@0x79034`. The pinned SDK `mach-o/loader.h` states the dynamic linker calls this routine before modules from that image are used and before its C++ module initializers.
- Paired direct caller chain: V6 `___CFInitialize` BL at `0x7C240` → `___CFMakeNSBlockClasses@0xBE33A`; V7 BL at `0x7943A` → `___CFMakeNSBlockClasses@0xB98EC`. (The same initializer also calls `___CFOAInitialize` at V6 `0x7C21C` → `0x7BDE0`, V7 `0x79414` → `0x78FAC`.)
- `___CFMakeNSBlockClasses` calls `__Block_use_RR` through Thumb BLX: V6 PC `0xBE41A` → stub `0xC1AB8`; V7 PC `0xB99CE` → stub `0xBCDC8`.
- Setter arguments are recovered from the adjacent PC-relative literal loads and `ADD ...,PC`: V6 `r0=0x1A069` (`_sendRetain` Thumb entry at `0x1A068`), `r1=0x1DDC5` (`_sendRelease` at `0x1DDC4`); V7 `r0=0x19681` (`_sendRetain` at `0x19680`), `r1=0x1D039` (`_sendRelease` at `0x1D038`). The already documented setter body stores these into `__Block_retain_object` and `__Block_release_object`.
- CoreFoundation imports `__Block_use_RR` and does not import `__Block_use_GC` or `__Block_use_GC5`. Its direct dependency on `libSystem.B.dylib` reaches the Blocks implementation through the existing libSystem re-export. This is automatic image initialization, not an app-level lazy API call.
- **Confirmed:** CoreFoundation automatically sets the process Block RR callbacks to `_sendRetain` / `_sendRelease` in both ARM slices. This is the first confirmed automatic caller for a Block setup API in the audited early image closure. The inspected path uses RR only; GC and GC5 remain uncalled by this path.
- **Open / next:** trace pinned dyld's handling/order of `LC_ROUTINES` relative to Objective-C non-lazy `+load` callbacks (`__objc_nlcatlist`) and `__mod_init_func`. The `loader.h` comment explicitly establishes ordering before C++ module initializers, but does not by itself establish the relative order against ObjC `+load`. Exact device-runtime UUID matching remains Open. Detailed evidence is in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.


## dyld confirms Objective-C +load → LC_ROUTINES → __mod_init_func — paired ARMv6/ARMv7 order (2026-12-29)

- Pinned dyld blob SHA-1 `4e00d5710638ce5c8bca2559633fc94a55a2df4c` independently recomputes from the fetched bytes; exact file size is **465,056 bytes**, correcting the earlier 472,808-byte table value. V6/V7 UUIDs are `052095a806f33890bdeea9f444024d7b` / `bb9bfc7d242331d29a79adf7ef7aaa18`.
- `ImageLoader::recursiveInitialization` sets image state 45, invokes image-state notification, and only then calls the virtual initializer slot `ImageLoader + 0x120`: V6 notify PC `0x2FE0A432` then initializer PC `0x2FE0A442`; V7 `0x2FE0A6AC` then `0x2FE0A6BA`. Existing `libobjc.__objc_init` registration at numeric state 45 enters `_load_images` / `_call_load_methods`, so Objective-C `+load` dispatch completes before this image initializer method.
- The concrete `ImageLoaderMachO` vtable maps `+0x120` to `ImageLoaderMachO::doInitialization`: V6 vtable slot `0x2FE278E4` → Thumb pointer `0x2FE0C8D9` (`doInitialization@0x2FE0C8D8`); V7 slot `0x2FE268E4` → `0x2FE0C921` (`doInitialization@0x2FE0C920`).
- Both `doInitialization` bodies then make direct calls in this order: `doImageInit` (V6 PC `0x2FE0C8E0` → `0x2FE0C7DC`; V7 PC `0x2FE0C928` → `0x2FE0C81C`), followed by `doModInitFunctions` (V6 PC `0x2FE0C8E8` → `0x2FE0C684`; V7 PC `0x2FE0C930` → `0x2FE0C6C8`). These implement the `LC_ROUTINES` phase followed by the `__mod_init_func` phase; the pinned `mach-o/loader.h` comment separately specifies LC_ROUTINES before module initialization routines.
- **Confirmed for one image:** Objective-C state-45 `+load` → `LC_ROUTINES` → `__mod_init_func` → state 50. This is stronger than the header's C++-only ordering guarantee: the relative position of `+load` is established by `recursiveInitialization` and the concrete vtable.
- CoreFoundation's `__objc_nlcatlist` has one `NSObject` category with `+load` (V6 IMP `0x26456`, V7 `0x25328`). That method is therefore processed before CoreFoundation's `LC_ROUTINES` `___CFInitialize`, which later calls `___CFMakeNSBlockClasses` → `__Block_use_RR` with `_sendRetain` / `_sendRelease`. CoreFoundation has no `__mod_init_func`.
- Foundation directly depends on CoreFoundation in both slices. Dependency recursion completes CoreFoundation initialization (including its RR callback setup) before Foundation's own state-45 `NSObject +load` callback.
- **Confirmed:** CoreFoundation's Block RR setup occurs after CoreFoundation's own `+load`, but before Foundation `+load` and before the app's later `__mod_init_func`. Do not flatten these per-image phases into a global ordering detached from the dependency graph.
- **Open:** exact device-runtime UUID matching remains unresolved. Detailed call PCs, vtable slots, category method list, image identities and corrected size are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.


## CoreFoundation pre-routine NSObject +load does not use Block setup — paired ARMv6/ARMv7 trace (2026-12-29)

- CoreFoundation's only `__objc_nlcatlist` entry is an `NSObject` category; its class-method list includes `load` (V6 IMP `0x26457`, V7 `0x25329`). The paired `+load` function bodies contain 33 (V6) and 31 (V7) indirect Thumb BLX callsites.
- The complete indirect call target census resolves those callsites to Objective-C metadata APIs: `_objc_lookUpClass`, `_object_getClass`, `_protocol_copyMethodDescriptionList`, `_class_getInstanceMethod`, `_class_getClassMethod`, `_method_getName`, `_method_getImplementation`, `_method_getTypeEncoding`, `_class_addMethod`, `_class_replaceMethod`, `_class_addProtocol`, and `_free`.
- None of those call targets is a Block runtime helper. In particular, `+load` does not call `__Block_copy`, `__Block_release`, or `__Block_use_RR`. The unique direct `__Block_use_RR` callsite in the entire CoreFoundation image remains the BLX in `___CFMakeNSBlockClasses` (V6 PC `0xBE41A`; V7 `0xB99CE`), reached from `___CFInitialize` only through `LC_ROUTINES`.
- **Confirmed:** CoreFoundation's own `+load` precedes its `LC_ROUTINES` setter but is limited to Objective-C class/method/protocol metadata operations; it does not depend on preinstalled Block RR callbacks. The setup runs afterwards in `___CFInitialize`.
- **Open / next:** inspect `libicucore.A.dylib`, a direct CoreFoundation dependency initialized before CoreFoundation's state-45 callback and `LC_ROUTINES`, for its initializer/ObjC surfaces and any locale/rune or C++ ABI activity. Keep device-runtime UUID matching open. Detailed callsite-to-stub mappings are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.


## liblockdown.dylib has no early initializer; CF type registration and CFSocket run-loop setup are API-time — paired ARMv6/ARMv7 trace (2026-12-29)

- Pinned `usr/lib/liblockdown.dylib` blob SHA-1 `6c1712a7202bf44c5e3be788e46d7850bef2e12a`, 157,712 bytes. V7 UUID `14c89b7346433c1f8675f454531f6ca3` (offset `0x1000`, size 71,664); V6 UUID `811f722bd9ce398e80c0eb378107ea99` (offset `0x14000`, size 75,792).
- Both slices have direct dependencies on MobileKeyBag, CoreFoundation, Security, libgcc_s and libSystem, with no `LC_ROUTINES`, `__mod_init_func`, `__mod_term_func`, or Objective-C class/category/non-lazy load sections. The `__DATA,__cfstring` section is only CF string constants, not Objective-C load metadata.
- Both have 136 undefined symbols, with no Block/dispatch, locale/rune/ICU, C++ ABI/libstdc++ locale, `pthread_once` or dynamic-loader imports. Main APIs are CF collections/property lists, CFSocket/CFRunLoop, Security SSL/key/cert, MobileKeyBag and POSIX sockets/files.
- The two CF runtime imports are used only from explicit APIs: `_LockdownServiceGetTypeID` calls `__CFRuntimeRegisterClass` (V7 PC `0x3A8E`, V6 `0x48E4`); `_LockdownServiceCreate` calls `__CFRuntimeCreateInstance` (V7 `0x3AE2`, V6 `0x495C`). The getter itself is first reached by `_LockdownServiceCreate` (V7 `0x3AD6`, V6 `0x4948`).
- `_LockdownServiceGetTypeID` is lazily guarded by `_OSAtomicCompareAndSwap32`: V7 PC `0x3A80`, V6 `0x48D0`. Args are `old=0`, `new=1`, pointer to BSS `___gLockdownServiceTypeInitialized` (V7 `0x8D20`, V6 `0x9D20`). The pinned `libkern/OSAtomic.h` confirms the CAS returns TRUE on a successful swap. On success it registers static `___LockdownServiceClass` and stores the TypeID in `___gLockdownServiceTypeID` (V7 `0x8D24`, V6 `0x9D24`); later calls reuse it. This is first-use registration, not a Mach-O initializer.
- Socket lifecycle is CFRunLoop-based: `LockdownServiceCreate` calls CFSocketCreateWithNative; `LockdownServiceScheduleWithRunLoop` creates a CFSocket run-loop source and adds it to the run loop; `LockdownServiceInvalidate` removes it; `LockdownServiceSendMessage` calls CFSocketSendData. There is no `dispatch_source_create` or dispatch/Block API in the image.
- **Confirmed:** the pinned `liblockdown` image contributes no early startup initializer, Block/locale/C++ setup, or dispatch-source registration. CF TypeID registration and CFRunLoop socket-source setup occur only when Lockdown APIs are invoked. The per-call addresses and exact ABI details are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Open / next:** continue the remaining transitive startup/indirect-call closure (especially untraced image-state callbacks and actual binaries only); exact SDK-vs-device UUID matching remains unresolved.


## UIKit.framework/UIKit has no own initializer or non-lazy Objective-C +load lists — paired ARMv6/ARMv7 check (2026-12-29)

- Pinned UIKit blob SHA-1 `9b10242c905fc667de23345b5ba834d3dc6a8cbd`, file length 13,249,248 bytes. V6 UUID `bb84547dcc87306e9e1498d86089c366` (offset `0x1000`, size 7,146,688); V7 UUID `c271b78464d93cb7bf28c6e49df293ba` (offset `0x6D2000`, size 6,097,632). `LC_ID_DYLIB` is `/System/Library/Frameworks/UIKit.framework/UIKit`, current version `0x05DC0000`, compat `0x00010000`.
- Both slices have 42 load commands and 32 direct dependencies. Neither contains `LC_ROUTINES`, `__mod_init_func` or `__mod_term_func`.
- Ordinary ObjC metadata exists (`__objc_classlist` 630 entries; `__objc_catlist` 328 entries), but neither slice has `__objc_nlclslist` or `__objc_nlcatlist`; ordinary class/category metadata alone does not establish an eager `+load` list.
- Both slices have 1,247 undefined symbols. Only four Itanium C++ ABI imports are allocation/exception helpers (`__ZSt17__throw_bad_allocv`, `__ZSt20__throw_length_errorPKc`, `__ZdlPv`, `__Znwm`). No `std::locale`/ctype ID, `ios_base::Init`, facet query, iostream or streambuf imports.
- UIKit imports ordinary Block copy/object helpers and concrete global/stack Block classes but no `__Block_use_RR/GC/GC5` imports or strings. Locale-aware API imports include CFLocale/NSLocale calls, `__DefaultRuneLocale`, `___maskrune`, and `___toupper`; no `_setlocale` or `_nl_langinfo` import.
- **Confirmed:** the pinned UIKit image contributes no own module initializer, LC_ROUTINES entry, terminator callback or non-lazy Objective-C `+load` list. Its locale-related imports are an API surface and do not establish loader-time locale setup. Detailed identity, 32 load dependencies, symbols and sections are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Open:** UIKit dependency initialization and later API callers remain separate; this result does not rule out an external `+load` invoking UIKit APIs. Exact SDK-vs-device UUID matching remains Open.


## OpenGLES and OpenAL images have no own automatic initializer — paired ARMv6/ARMv7 baseline (2026-12-29)

- Exact SDK files exist: `OpenGLES.framework/OpenGLES` (190,096 bytes; blob `8d3f4ffcfd88e53bc086ee77c52966a43c78b022`) and `OpenAL.framework/OpenAL` (289,408 bytes; blob `6b61327357f9e387cdb394975ccd8a390adfa8ee`). Both were inspected as complete universal Mach-O binaries.
- OpenGLES V6/V7 UUIDs: `807c84fb43dc34d48b5cf98c497b876e` / `5a76beaeaa013f0cbf16e5cb154598ab`; OpenAL V6/V7 UUIDs: `d43f3f45d20d3b7a92f8786d0dc9d267` / `162722d7da273d649798b27ae0e4458c`.
- Neither image has `LC_ROUTINES`, `__mod_init_func`, `__mod_term_func`, `__objc_nlclslist` or `__objc_nlcatlist` in either slice. OpenGLES has one ordinary `__objc_classlist` pointer (8 bytes) and no category list; OpenAL has no Objective-C sections.
- OpenGLES has 56 undefined imports and its direct dependencies are libGFXShared, IOKit, Foundation, IOMobileFramebuffer, IOSurface, libstdc++, libgcc_s, libSystem, libobjc and CoreFoundation. Its `_dlopen/_dlsym/_dlclose` and `_pthread_once` imports are the next API-level caller trace; they are not yet shown to execute at image load.
- OpenAL has 93 undefined imports and directly depends on CoreFoundation, AudioToolbox, libstdc++, libgcc_s and libSystem. It imports C rune helpers and C++ ABI / exception / allocation helpers, but has no loader initializer or dispatch/Block API imports; imports alone are not constructor evidence.
- **Confirmed:** neither renderer/audio framework itself contributes a dyld-managed initializer or non-lazy Objective-C `+load` list. The one OpenGLES class-list entry is ordinary metadata. Exact dependencies, sections and UUIDs are recorded in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.
- **Open / next:** trace OpenGLES dynamic-loader and `pthread_once` sites with exact callers, arguments and both architecture addresses; determine whether the paths are lazy plugin/renderer selection or reachable from image initialization. Keep OpenAL's C++ and rune surfaces separate until an actual startup caller is demonstrated.


## OpenGLES dynamic-loader entry is API-time through EAGLSharegroup initialization — paired ARMv6/ARMv7 callsite (2026-12-29)

- Full direct branch/call scan of both OpenGLES `__text` slices found exactly one direct caller of internal `_eagl_init`: `-[EAGLSharegroup initWithAPI:]`.
- ARMv6: caller starts `0x6B54`, ARM BL at PC `0x6BFC` → `_eagl_init@0x7200`.
- ARMv7: caller starts `0x4FAC`, Thumb BL at PC `0x5016` → `_eagl_init@0x5428`.
- The respective caller extents are `[0x6B54,0x6D48)` / `[0x4FAC,0x5100)`; `_eagl_init` extents are `[0x7200,0x76BC)` / `[0x5428,0x57B0)`.
- **Confirmed:** OpenGLES' own engine loader entry is reached from ordinary EAGLSharegroup object initialization, not via a Mach-O image initializer; the image has no `LC_ROUTINES`, `__mod_init_func`, `__mod_term_func` or non-lazy ObjC load sections.
- **Open:** the higher-level callers which create EAGLSharegroups and any cross-image callbacks that could reach this API are not yet exhaustively traced. Next resolve `pthread_once` callback/control arguments and `dlopen/dlsym` strings inside `_eagl_init`. Full exact call PCs are in `docs/RENDERER_NATIVE_PATH_AUDIT.md`.


## OpenGLES pthread_once callback is EAGL mutex/TLS bootstrap, not image initialization — paired ARMv6/ARMv7 trace (2026-12-29)

- _eagl_init calls pthread_once before its loader/device-discovery body: ARMv6 BL PC 0x7228, r0=&onceControl 0x114CC, r1=_eagl_init_once@0x70CC; ARMv7 Thumb BLX PC 0x5442, r0=&onceControl 0xF4CC, r1=Thumb pointer 0x5365 (_eagl_init_once@0x5364).
- _eagl_init_once first calls pthread_mutex_init(&_eagl_mutex,NULL): V6 PC 0x70E0, mutex 0x114D8; V7 PC 0x536E, mutex 0xF4D8. If initialization fails, the callback returns.
- On success it calls pthread_key_create(&tlsKey,_eagl_ctx_tls_destroy): V6 PC 0x70FC, key storage 0x114D4, destructor 0x7030; V7 PC 0x537C, key storage 0xF4D4, destructor Thumb pointer 0x52F5 (symbol body 0x52F4).
- **Confirmed:** this once callback is a pthread mutex/TLS setup routine for EAGL context ownership; it does not call Block APIs, ObjC class registration or loader initialization. It is reached only after the EAGLSharegroup API-time entry identified above.
- **Open / next:** trace the CFBundle identifier, appended /GLEngine.bundle/GLEngine path, dlopen flags, dlsym names and indirect function-pointer calls; exact higher-level/cross-image EAGLSharegroup callers remain Open. Full per-slice literal and instruction evidence is in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## OpenGLES GLEngine path and GLI symbol table are API-time — paired ARMv6/ARMv7 loader trace (2026-12-29)

- _eagl_init obtains CFBundle "com.apple.opengles" (CFString object V6 0x11420 / V7 0xF420), resolves its filesystem URL path, appends "/GLEngine.bundle/GLEngine" with strlcat (V6 PC 0x7314 / V7 0x54F2, size 1024), and calls dlopen (V6 PC 0x7320 / V7 0x54FA) with flags 5.
- The pinned iOS 4.3 dlfcn.h defines RTLD_LAZY=1 and RTLD_LOCAL=4: flags 5 = RTLD_LAZY | RTLD_LOCAL.
- It resolves "gliInitializeLibrary" through dlsym (V6 PC 0x7340 / V7 0x550C) and invokes the returned pointer (V6 BLX r6 PC 0x73E8 / V7 BLX r5 PC 0x5580).
- It then resolves an 18-entry GLI function table through dlsym (V6 PC 0x7414 / V7 0x559E). The name table is in __const at V6 0x10DC0, V7 0xEDC0, with entries every 0x20 bytes; results populate 18 four-byte function slots. Names, in order: gliChoosePixelFormat, gliDestroyPixelFormat, gliQueryRendererInfo, gliDestroyRendererInfo, gliCreateContext, gliCreateContextWithShared, gliDestroyContext, gliAttachDrawable, gliAttachDrawableWithOptions, gliSwapBuffers, gliSetInteger, gliGetInteger, gliGetAttribute, gliSetAttribute, gliCopyAttributes, gliGetVersion, gliBindViewES, gliPresentViewES. Missing required entry follows the dlclose error path.
- The same API-time function queries IOServiceMatching names IOAcceleratorES / IOAcceleratorES_A0 (V6 PCs 0x7370 / 0x7398; V7 0x5532 / 0x5546), then AppleMBXDevice (V6 0x74AC; V7 0x5602).
- It reopens CFBundle "com.apple.opengles", asks for resource MBXGLEngine of type bundle (CFString objects V6 0x11430 / 0x11440; V7 0xF430 / 0xF440), creates that bundle, and obtains GLESGetEGLInterface (CFString object V6 0x11450 / V7 0xF450) through CFBundleGetDataPointerForName (V6 PC 0x7568 / V7 0x5686). The pointer is invoked indirectly (V6 PC 0x7574 / V7 0x569C).
- **Confirmed:** this is a concrete lazy renderer-engine/plugin loading flow inside the API-time EAGL initialization path, not an OpenGLES dyld initializer. Full arguments, string/object addresses and the 18-entry name table are recorded in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Open / next:** inspect _eagl_dealloc and the gliTerminateLibrary string to attribute teardown/close behaviour; exact cross-image callers of EAGLSharegroup construction remain Open.


## OpenGLES GLI teardown is tied to final EAGLSharegroup deallocation — paired ARMv6/ARMv7 trace (2026-12-29)

- The only direct caller of _eagl_dealloc is -[EAGLSharegroup dealloc]: V6 ARM BL PC 0x6DF0 → _eagl_dealloc@0x7110; V7 Thumb BL PC 0x5158 → _eagl_dealloc@0x5390.
- Both paths lock/unlock the same _eagl_mutex: V6 lock/unlock PCs 0x7124 / 0x71D0, address 0x114D8; V7 PCs 0x5398 / 0x53FA, address 0xF4D8.
- _eagl_init increments _eagl_plugin_refcount with OSAtomicAdd32(+1): V6 PC 0x7244, global 0x11504; V7 PC 0x5454, global 0xF504. _eagl_dealloc decrements it with OSAtomicAdd32(-1): V6 PC 0x7134; V7 PC 0x53A4. The pinned OSAtomic.h specifies that the call returns the new count. A nonzero value exits the cleanup path; the final reference (zero) proceeds, provided _eagl_initialized is set (V6 0x11508; V7 0xF508).
- Final teardown sequence if GLEngine handle is non-null: invoke GLI table slot 1 (gliDestroyPixelFormat) with the opaque value stored at V6 0x114C4 / V7 0xF4C4 (BLX r3 PCs 0x7178 / 0x53C4); call dlsym(handle,"gliTerminateLibrary") (V6 PC 0x718C, V7 0x53CE); invoke returned pointer (V6 BLX r0 0x7190, V7 0x53D2); then dlclose(handle) (V6 0x7198, V7 0x53D6) and clear the handle.
- Afterwards it CFReleases the retained _mbx_engine_bundle (V6 global 0x1150C, V7 0xF50C), clears the bundle and an unnamed adjacent data slot (V6 0x114C8, V7 0xF4C8), clears the initialized flag and unlocks the mutex.
- **Confirmed:** this is a real symmetric engine teardown path reached via final EAGLSharegroup deallocation, not a Mach-O initializer. The string gliTerminateLibrary is actually resolved via dlsym, invoked, and followed by dlclose.
- **Open / next:** _eagl_ctx_tls_destroy performs an objc_msgSend (V6 PC 0x7044, V7 0x5300), but its selector is not yet resolved. Determine the exact selector reference before assigning a name; then continue the cross-image EAGLSharegroup caller graph. Full per-slice addresses and guard evidence are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## OpenGLES TLS destructor selector resolved as release — paired ARMv6/ARMv7 (2026-12-29)

- V6 _eagl_ctx_tls_destroy: the literal at 0x704C is 0xA2E0; the indexed LDR at PC 0x7040 uses ARM PC 0x7048 and reaches __objc_selrefs slot 0x11328. That slot contains pointer 0x10A42, whose cstring is release.
- V7: literal at 0x5308 is 0xA028; ADD PC at 0x52FC uses PC 0x5300 and reaches __objc_selrefs slot 0xF328. That slot contains 0xEA42, whose cstring is release.
- The objc_msgSend call is V6 PC 0x7044 / V7 PC 0x5300. Both implementations first load r0 from [r0], then send selector release.
- **Confirmed:** the pthread TLS destructor releases the object pointer in the first word of its TLS payload. The payload's type and relationship to EAGLContext remain Open; _eagl_ctx_tls_set stores the same r4 value into two keys, including private _eagl_pkey and fixed key 30, and those key roles need direct caller/argument analysis.


## EAGLContext TLS payload and dual-key ownership model — paired ARMv6/ARMv7 trace (2026-12-29)

- +[EAGLContext setCurrentContext:] receives the public context object in r2/r4, loads its _private ivar at offset 4 via Objective-C metadata offset cell V6 0x11240 / V7 0xF240 (both contain 4), then passes the resulting _EAGLContextPrivate* to _eagl_ctx_tls_set (V6 PC 0x6A18; V7 PC 0x4ECA).
- The _EAGLContextPrivate type encoding begins with fields EAGLContext object pointer, EAGLSharegroup object pointer, then integer/context state. The private pointer is the TLS payload; it is not the public EAGLContext pointer.
- _eagl_ctx_tls_set sends that same pointer to two locations: pthread_setspecific(30, privatePtr) (V6 PC 0x7064; V7 0x5316) and pthread_setspecific(*_eagl_pkey, privatePtr) (V6 PC 0x7080; V7 0x5328). _eagl_pkey lives at V6 0x114D4 / V7 0xF4D4 and is created with _eagl_ctx_tls_destroy as its destructor.
- +[EAGLContext currentContext:] reads raw thread pointer + 0x78 (30 * 4) and returns the first field of that private structure as the public EAGLContext pointer (V6 method starts 0x6A68; V7 0x4F00). Fixed slot 30 is the fast getter path; the private pthread key is the thread-exit destructor path.
- setCurrentContext compares old and new private pointers, calls _eagl_ctx_tls_set only on change, then retains the new EAGLContext object (V6 objc_msgSend PC 0x6A34; V7 0x4EDA) and releases the previous context from [oldPrivate] (V6 PC 0x6A4C; V7 0x4EE8). Selector references resolve to retain and release respectively.
- At thread exit _eagl_ctx_tls_destroy dereferences the first field of the private structure and sends release to that EAGLContext object. This matches the explicit retain/release ownership maintained by setCurrentContext.
- **Confirmed:** the dual-TLS design has distinct roles: fixed TSD slot 30 for currentContext lookup and dynamic _eagl_pkey for automatic thread-exit release. The TLS payload is _EAGLContextPrivate*.
- **Open / next:** identify the actual framework/application callers which construct EAGLContext or EAGLSharegroup and can therefore reach the OpenGLES lazy GLEngine loader. Full paired ABI and metadata evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.


## QuartzCore WindowServer callers reach the CAEAGL factory — paired ARMv6/ARMv7 trace (2026-12-29)

- Pinned QuartzCore binary blob a8dc8391038b515d398331256134269caddb13e1, 2,542,352 bytes. ARMv6 UUID b23a609740f532a1aead857043161498; ARMv7 UUID ef9632c9781f3101916b65e9faae1579.
- The only direct in-image caller of CAEAGLContextCreate in both slices is CA::WindowServer::Display::eagl_context(unsigned): V6 PC 0x26D54 → factory 0x47280; V7 PC 0x1AE0A → factory 0x31EF8.
- The method checks the cached EAGLContext at this+0x60; on cache miss it calls the factory and stores the result at +0x60 plus the display ID at +0x64.
- Direct callers of Display::eagl_context include M2Display constructors and normal WindowServer rendering paths: V6 M2Display ctor PCs 0xB5088/0xB50AC, MBXServer::gles_context PC 0xB4534, flush PC 0xB47C0, add_swap_token PC 0xB48A4; V7 M2Display ctor PCs 0x80396/0x803AC, EAGLServer::renderer PC 0x7BB44, flush PC 0x7BD18, add_iosurface_accelerator_token PC 0x7BD5A, add_swap_token PC 0x7BD90.
- Other direct CAEAGL wrapper callsites establish the rendering lifecycle: GLESContext bind_image_impl → AttachImage; make_buffer_current → SetCurrent / AttachImage; release_display_surface → GetCurrent / SetCurrent; WindowServer flush → GetCurrent / SetCurrent; add_swap_token → SwapNotification. All paired addresses are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- QuartzCore has ordinary Objective-C class/category metadata, but no LC_ROUTINES, __mod_init_func, __mod_term_func, __objc_nlclslist or __objc_nlcatlist in either slice.
- **Confirmed:** QuartzCore's direct call graph reaches the CAEAGLContext factory through Display::eagl_context on a cache miss. This is a concrete WindowServer-to-OpenGLES edge; it is not merely an import or selector reference.
- **Open / next:** trace the higher-level callers/dispatch which construct M2Display and WindowServer renderer objects; separately resolve CAEAGLContextCreate's objc_msgSend receiver/selector arguments from actual classrefs/selrefs/GOT values. The binary caller graph alone does not prove whether a higher-level display constructor can be reached from another image's initializer.


## QuartzCore ensure_displays is entered from CADisplay class APIs — paired ARMv6/ARMv7 trace (2026-12-29)

- Full QuartzCore __text direct-branch scan found only three direct in-image callers of ensure_displays: +[CADisplay displays] (V6 PC 0x2F620; V7 0x211B8), +[CADisplay TVOutDisplay] (V6 0xD5630; V7 0x974F4), and +[CADisplay mainDisplay] (V6 0xD564C; V7 0x97508).
- Symbol starts: V6 ensure_displays 0x2F634, displays 0x2F618, TVOutDisplay 0xD5628, mainDisplay 0xD5644; V7 ensure_displays 0x211C8, displays 0x211B4, TVOutDisplay 0x974F0, mainDisplay 0x97504.
- **Confirmed:** the direct in-image caller boundary for display discovery is three CADisplay class API methods. QuartzCore has no LC_ROUTINES/__mod_init_func and no ObjC non-lazy +load lists, and no direct initializer call to ensure_displays was found.
- **Open:** external images could still call a CADisplay class method from their own initializer; indirect entry is not proven absent. Next trace ensure_displays' internal display enumeration and its indirect dispatch to concrete display subclass open methods. Exact paired call PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## UIKit has no direct EAGLContext/EAGLSharegroup imports; QuartzCore supplies the bridge — paired SDK binary check (2026-12-29)

- UIKit exact blob 9b10242c905fc667de23345b5ba834d3dc6a8cbd (13,249,248 bytes; UUIDs bb84547dcc87306e9e1498d86089c366 / c271b78464d93cb7bf28c6e49df293ba) imports CAEAGLLayer, but no EAGLContext or EAGLSharegroup class.
- QuartzCore exact blob a8dc8391038b515d398331256134269caddb13e1 (2,542,352 bytes; UUIDs b23a609740f532a1aead857043161498 / ef9632c9781f3101916b65e9faae1579) imports EAGLContext, EAGLSharegroup and their property keys and directly depends on OpenGLES.
- **Confirmed:** the direct EAGL bridge is in QuartzCore, not UIKit. This excludes only direct class imports in these images; reflective or dynamic routes remain possible.
- **Open / next:** resolve the exact Objective-C class receiver, selectors and argument flow in CAEAGLContextCreate from PC-relative refs/bind data in both slices, then continue the upstream M2Display/WindowServer constructor call graph.


## QuartzCore CAEAGLContextCreate constructs EAGLContext from Display::eagl_context — paired ARMv6/ARMv7 trace (2026-12-29)

- Dyld bind/classref cells: NSMutableDictionary V6 0xF5BD8 / V7 0xB6BB8; EAGLContext V6 0xF5BDC / V7 0xB6BBC; EAGLSharegroup V6 0xF5BD4 / V7 0xB6BB4.
- Exact selector slots: alloc F5508/B64E8; init F5504/B64E4; setObject:forKey: F5500/B64E0; initWithAPI:properties: F54FC/B64DC; release F54F8/B64D8.
- _CAEAGLContextCreate message sequence: NSMutableDictionary alloc/init (V6 PCs 0x472A8 / 0x472B4; V7 0x31F12 / 0x31F1C); one setObject:forKey: insertion unconditionally (V6 0x472E0; V7 0x31F3A), a second insertion only when original input r1 != 0 (V6 branch at 0x472E8, message at 0x47304; V7 branch at 0x31F42, message at 0x31F52); EAGLContext alloc (V6 0x47314; V7 0x31F5E); initWithAPI:properties: (V6 0x47328; V7 0x31F6C); release temporary dictionary (V6 0x4733C; V7 0x31F7A).
- The initWithAPI:properties: arguments are original factory r0 in r2 and properties dictionary in r3 (both slices).
- Display::eagl_context(unsigned) is the only direct in-image factory caller: its cache-miss path calls _CAEAGLContextCreate with r0=the saved unsigned argument and r1=0 (V6 BL PC 0x26D54; V7 Thumb BL PC 0x1AE0A). It caches the returned context at this+0x60 and stores the unsigned value at this+0x64.
- **Confirmed:** this QuartzCore path creates a real EAGLContext object using the pinned Objective-C API method selector, not merely an opaque C factory. The optional second factory input is null in the Display::eagl_context caller, so the second dictionary insertion is skipped there.
- **Open / next:** trace EAGLContext initWithAPI:properties: in the OpenGLES image with this incoming null-sharegroup-property dictionary; establish whether it creates EAGLSharegroup, then link that to the already confirmed _eagl_init lazy GLEngine caller. Upstream M2Display/WindowServer construction remains open.


## QuartzCore Display cache miss reaches OpenGLES GLEngine loader through default EAGLSharegroup — paired ARMv6/ARMv7 (2026-12-29)

- QuartzCore dyld bind cells: kCFBooleanTrue V6 0xEF24C / V7 0xB0250; kEAGLContextPropertyAccelerated V6 0xEF250 / V7 0xB0254; kEAGLContextPropertySharegroup V6 0xEF254 / V7 0xB0258.
- _CAEAGLContextCreate always inserts kCFBooleanTrue under the accelerated property (V6 setObject:forKey: PC 0x472E0; V7 0x31F3A). Its optional second insertion uses the passed sharegroup object under kEAGLContextPropertySharegroup (V6 PC 0x47304; V7 0x31F52), but is skipped when the second factory argument is null. Display::eagl_context cache miss passes r1=0 (V6 factory call PC 0x26D54; V7 0x1AE0A).
- OpenGLES -[EAGLContext initWithAPI:properties:] calls objectForKey: for CFString "EAGLContextPropertySharegroup" (V6 CFString object 0x113B0, selector slot 0x11324, msgSend PC 0x5C58; V7 object 0xF3B0, selector 0xF324, Thumb PC 0x456E). When the result is null, the code falls through to default sharegroup creation; a non-null result takes the separate supplied-sharegroup path.
- Default path: EAGLSharegroup classref V6 0x11350 / V7 0xF350; alloc calls V6 PC 0x5C74 / V7 0x4582; initWithAPI: calls V6 PC 0x5C84 / V7 0x458E. The original API argument is forwarded in r2.
- That EAGLSharegroup init calls _eagl_init: V6 PC 0x6BFC → 0x7200; V7 PC 0x5016 → 0x5428. From there the previously confirmed lazy GLEngine dlopen/GLI setup runs.
- **Confirmed:** on the QuartzCore Display::eagl_context(unsigned) cache-miss path, the factory call passes a null sharegroup, OpenGLES creates a default EAGLSharegroup, and the same API init chain reaches _eagl_init / GLEngine loading. This proves an in-image QuartzCore-to-OpenGLES API call chain; it does not prove when the higher-level Display object is constructed or that a dyld initializer invokes it.
- **Open / next:** trace the upstream constructors and dispatch which create M2Display and WindowServer renderer Display objects, then determine when those call Display::eagl_context. Detailed paired instruction, bind, selector, classref and CFString evidence is in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## CAWindowServer::_detectDisplays dispatches a static open_funcs list — paired ARMv6/ARMv7 (2026-12-29)

- V6 _detectDisplays range [0xD64E4,0xD6638), table 0xFA05C: H1CLCDDisplay::open, H1TVOutDisplay::open, M2CLCDDisplay::open, M2TVOutDisplay::open, then null.
- V7 _detectDisplays range [0x97F3C,0x9802C), table 0xBB368: M2CLCDDisplay::open, M2TVOutDisplay::open, H3CLCDDisplay::open, H3RGBOutDisplay::open, H4CLCDDisplay::open, H4RGBOutDisplay::open, then null. Thumb pointers carry low bit 1.
- The table entries are called indirectly (V6 BLX r3 PC 0xD6544; V7 BLX r3 PC 0x97F7A); the loop advances the pointer by 4 and stops on a null table entry. A null callback result skips that entry's setup. The function also calls Server::attach_contexts (V6 PC 0xD659C; V7 PC 0x97FBA).
- **Confirmed:** this is the architecture-specific dispatch mechanism that tries the available display-open implementations. It does not identify which candidate succeeds on a device.
- **Open / next:** find the actual selector/caller of -[CAWindowServer _detectDisplays] and trace CAWindowServer instance construction; no direct BL caller was found in the complete text scan. Detailed table entries and loop PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## CAWindowServer display detection is run from its dispatch_once_f singleton callback — paired ARMv6/ARMv7 (2026-12-29)

- +[CAWindowServer server] checks the global singleton and invokes _dispatch_once_f: V6 BL PC 0xD6758 with once storage 0xFAB70; V7 Thumb BLX PC 0x980EC with once storage 0xBBE4C.
- The once callback is __ZL18shared_server_initv: V6 0xD6778; V7 0x9810C (Thumb pointer 0x9810D).
- The callback calls Render::Server::register_name/start (V6 PCs 0xD6788/0xD678C; V7 0x98116/0x9811A), then CAWindowServer alloc (V6 0xD67A4; V7 0x9812C), _init (V6 0xD67B4; V7 0x98138), stores the singleton (V6 0xD67C0; V7 0x98142), and calls _detectDisplays (V6 0xD67C4; V7 0x98144).
- Selector refs: _init V6 0xF5BB8 / V7 0xB6B98; _detectDisplays V6 0xF5BB4 / V7 0xB6B94.
- **Confirmed:** _detectDisplays and its open_funcs loop are part of the dispatch_once_f singleton initialization path, not an image initializer. The first caller of +[CAWindowServer server] is not yet identified, so this still does not establish whether an external image initializer triggers it during process startup.
- **Open / next:** find the first caller of +[CAWindowServer server]; then link M2TVOutDisplay/M2CLCDDisplay open callbacks to the M2Display constructor and its Display::eagl_context call. Exact per-architecture callsites are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## M2Display virtual new_server selects MBXServer on ARMv6 and EAGLServer on ARMv7 (2026-12-29)

- The _detectDisplays success path loads the returned display object's vtable entry at virtual offset +0x98 and calls it indirectly: V6 BLX r3 PC 0xD6574; V7 Thumb BLX r3 PC 0x97F9C.
- M2Display vtable symbols: V6 0xF9658, V7 0xBA968. Because two ABI header words precede the address point, raw slot 40 at symbol+0xA0 is virtual offset +0x98. It contains M2Display::new_server: V6 0xB5160; V7 Thumb pointer 0x80431 (body 0x80430).
- The V6 new_server body calls MBXServer constructor at PC 0xB51AC → 0xB4774, then WindowServer::Server constructor at PC 0xB51C8 → 0xB59B4.
- The V7 new_server body calls EAGLServer constructor at Thumb PC 0x80464 → 0x7BC90, then WindowServer::Server constructor at PC 0x80478 → 0x80988.
- **Confirmed:** a successful M2Display callback uses a virtual factory with an architecture-specific backend: MBXServer in V6, EAGLServer in V7. This is not a direct call from the callback loop.
- **Open / next:** trace the M2Display constructor's two Display::eagl_context calls and the V7 EAGLServer constructor's context use; connect the M2 V7 path to the established OpenGLES default-EAGLSharegroup loader. V6 MBXServer remains a distinct backend. Exact vtable slots and PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## M2Display requests OpenGLES2 and conditionally OpenGLES1 — paired ARMv6/ARMv7 (2026-12-29)

- Pinned EAGL.h blob e4537a2f40fcabc0b2524c2bed42c5e165d5fde9 defines kEAGLRenderingAPIOpenGLES1=1 and kEAGLRenderingAPIOpenGLES2=2.
- M2Display constructor calls Display::eagl_context(2): V6 ARM BL PC 0xB5088, V7 Thumb BL PC 0x80396.
- It then tests its field this+0x1BC. The first call's null return conditionally writes 2 to that field: V6 compare/store PCs 0xB508C/0xB5094; V7 0x8039A/0x8039E. Only if the field remains zero does it call Display::eagl_context(1): V6 PC 0xB50AC; V7 PC 0x803AC.
- A null second return conditionally writes 1 to this+0x1BC: V6 PCs 0xB50B0/0xB50B4/0xB50B8; V7 PCs 0x803B0/0x803B2/0x803B4.
- **Confirmed:** values 2 and 1 are the SDK's OpenGLES2 and OpenGLES1 API enums. The exact branch is based on the first result and the state field; do not simplify it to a conventional fallback without understanding the cache/state semantics.
- **Open / next:** identify this+0x1BC and inspect Display::eagl_context cache/return logic; then inspect V7 EAGLServer constructor and its M2Display/context relationship. Full instruction PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## Display::eagl_context is a single-API cache; M2Display API1 request is rejected after API2 — paired ARMv6/ARMv7 (2026-12-29)

- Display::eagl_context caches the EAGLContext at this+0x60 and its API id at this+0x64 (V6 extent [0x26D34,0x26D80), V7 [0x1ADFC,0x1AE24)).
- On cache miss it calls _CAEAGLContextCreate(requestedAPI,NULL), then stores API and context. On cache hit it compares the stored API to the request; an API mismatch returns null without creating/replacing the context.
- Exact PCs: V6 cache load/test 0x26D40/0x26D48, factory call 0x26D54, API/context stores 0x26D58/0x26D60, API compare/return 0x26D68–0x26D74. V7 corresponding PCs 0x1AE02/0x1AE06, factory 0x1AE0A, stores 0x1AE0E/0x1AE12, compare/return 0x1AE16–0x1AE20.
- M2Display calls API2 then, only if its state field this+0x1BC remains zero, requests API1 (V6 PCs 0xB5088/0xB50AC; V7 0x80396/0x803AC). If API2 succeeded, API1 is rejected by the already populated cache and returns null; that path writes 1 to this+0x1BC. If API2 returned null, it writes 2 and skips API1.
- **Confirmed:** this is not a successful ES1 fallback after ES2. There is one context cache per Display, with a strict API-id match. The meaning of the separate M2Display field this+0x1BC is still Open; only its tested values and branch behavior are established.
- **Open / next:** trace all accesses to this+0x1BC and inspect EAGLServer constructor/context use. Full cache instructions and exact return paths are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## V7 EAGLServer renderer reacquires Display EAGL context and wraps GLESContext — paired constructor/runtime path (2026-12-29)

- M2Display::new_server checks this+0x1BC against 2 (V7 PC 0x8044E/0x80452). On equality it passes the field as r3 to EAGLServer C1 at PC 0x80464.
- EAGLServer C2 [0x7BC1C,0x7BC90) calls IOMFBServer C2 at 0x7BC24 and stores incoming r3 at this+0xE0 at 0x7BC2A.
- EAGLServer::renderer [0x7BB24,0x7BBAC) checks cached renderer this+0xDC, then on cache miss calls Display::eagl_context(display, this+0xE0) at PC 0x7BB44. A non-null EAGLContext is passed into GLESContext creation: supports_api_version at 0x7BB62, GLESContext constructor at 0x7BB76; the resulting GLESContext is stored at this+0xDC.
- EAGLServer::render_update calls renderer() at 0x7BBB6, then Render::render_display at 0x7BBC0 and the base Server::render_update at 0x7BBD6.
- **Confirmed:** V7's EAGLServer backend reuses the M2Display EAGL context cache; it doesn't introduce a separate EAGLContext allocation path. If no API2 context exists, Display::eagl_context can repeat the QuartzCore factory path when renderer() first runs.
- **Open / next:** trace all uses of M2Display this+0x1BC and the caller/scheduling of EAGLServer::render_update; server construction does not by itself prove renderer() has run. Full PCs and field propagation are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## M2Display +0x1BC gates the backend; V7 EAGLServer reuses the stored API in renderer() (2026-12-29)

- Direct immediate-offset accesses to M2Display +0x1BC in V6/V7 __text are limited to the M2Display constructor and new_server: V6 writes/reads at PCs 0xB5084/0xB5094/0xB5098/0xB50B8/0xB50C0 and reads/compares at 0xB518C/0xB5190; V7 PCs 0x80390/0x8039E/0x803A2/0x803B4/0x803BA and 0x8044E/0x80452.
- Backend consumer: V6 value 1 selects MBXServer (allocation 0xB5198, constructor 0xB51AC); V7 value 2 selects EAGLServer (allocation 0x80456, constructor 0x80464). Other values take the generic Server branch.
- **Confirmed:** +0x1BC is a backend-selection discriminator, but its original member name remains unknown. The direct-offset scan does not rule out register-derived/indirect accesses elsewhere.
- V7 EAGLServer C2 stores the constructor's r3 API value at this+0xE0 (PC 0x7BC2A). EAGLServer::renderer checks cached GLESContext this+0xDC and, on cache miss, calls Display::eagl_context(display, this+0xE0) at 0x7BB44; it checks API support (0x7BB62), constructs GLESContext (0x7BB76) and caches it (0x7BB7A). render_update calls renderer() at 0x7BBB6.
- **Confirmed:** the V7 EAGLServer rendering path reuses the M2Display context cache with the API value selected by new_server; it does not allocate an unrelated EAGLContext object.
- **Open / next:** find the Server base vtable/thread dispatch that invokes EAGLServer::render_update and determine when renderer() runs; continue source/type clues for unnamed +0x1BC without guessing its name. Full PCs are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## WindowServer timer callback enters render_for_time and virtual Server::render_update — paired ARMv6/ARMv7 (2026-12-29)

- WindowServer::Server::timer_callback calls Server::render_for_time: V6 ARM BL PC 0x12894; V7 Thumb BL PC 0xC9AA. The timer callback obtains current media time and forwards it.
- render_for_time extents: V6 [0x1289C,0x130F4); V7 [0xC9B0,0xD030).
- It invokes the current Server object's virtual method at vptr+0x14: V6 LDR r3,[r3,#0x14] PC 0x12E20 and BLX r3 PC 0x12E24; V7 LDR r3,[r3,#0x14] PC 0xCDF8 and BLX r3 PC 0xCDFA.
- This is the same vtable slot previously mapped to Server::render_update and overridden by EAGLServer. For an EAGLServer receiver, the call enters EAGLServer::render_update, which calls renderer() at V7 PC 0x7BBB6; renderer() requests Display::eagl_context with the saved API and creates/caches GLESContext.
- **Confirmed:** a timer-driven render pass reaches virtual render_update and, for an EAGLServer receiver, the EAGL renderer/context path. The earlier GLEngine loader can therefore be reached from this render path if the Display's API cache is still empty. This does not yet establish timer registration time or which concrete receiver is active on a given device.
- **Open / next:** locate timer_callback registration/scheduling, interval and owner lifetime; trace the Server container iteration in render_for_time to identify how the EAGLServer receiver enters that loop. Exact paired PCs and call flow are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## WindowServer::Server::set_next_update queues timer_callback through Render::Server::add_callback — paired ARMv6/ARMv7 (2026-12-29)

- set_next_update extents: V6 [0x1218C,0x12228); V7 [0xC4E8,0xC564).
- The callback pointer is formed from PC-relative literals: V6 LDR PC 0x121F4 reads 0x66C and ADD PC 0x12200 computes 0x12874; V7 LDR PC 0xC53A reads 0x0453 and ADD PC 0xC542 computes Thumb pointer 0xC999 (body 0xC998).
- Both functions pass CallbackBehavior value 3 and the Server instance as opaque callback context, then invoke Render::Server::add_callback: V6 ARM BL PC 0x12208 → 0x12228; V7 Thumb BL PC 0xC546 → 0xC564.
- **Confirmed:** the WindowServer timer callback is entered through the Render::Server callback queue, not through a CFRunLoopTimer/dispatch source at this registration site. The numeric behavior 3 remains semantically unnamed.
- **Open / next:** trace all set_next_update callers; inspect add_callback behavior 3, time/deadline calculation, cancellation and ownership/removal. Exact argument/pointer arithmetic is in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## IOMFBServer::set_next_update is the only direct caller of WindowServer::Server::set_next_update — paired ARMv6/ARMv7 (2026-12-29)

- Full QuartzCore __text direct BL scan found one direct caller per architecture: V6 IOMFBServer::set_next_update [0x12060,0x1218C), BL PC 0x120C4 → Server::set_next_update@0x1218C; V7 [0xC418,0xC4E8), Thumb BL PC 0xC44A → Server::set_next_update@0xC4E8.
- No other direct in-image BL/Thumb BL caller of Server::set_next_update was found; virtual, callback and cross-image paths are not excluded.
- **Confirmed:** the direct wrapper chain is IOMFBServer::set_next_update → Server::set_next_update → Render::Server::add_callback(timer_callback, Server context).
- **Open / next:** resolve the IOMFBServer wrapper arguments and its callers; establish whether its timing inputs originate from an IOMFB display-link path or another update scheduler. Do not equate import/symbol presence with a concrete registration path.


## IOMFBServer timer registration is gated by display enabled state and +0xC4 — paired ARMv6/ARMv7 (2026-12-29)

- IOMFBServer::set_next_update obtains the display pointer from this+0x34 and calls IOMFBDisplay::is_enabled via vptr+0x24: V6 LDR/BLX PCs 0x12094/0x12098; V7 0xC434/0xC436. The IOMFBDisplay vtable slot is confirmed at V6 table 0xF94C0 slot 9 (entry 0x12180) and V7 table 0xBA82C slot 9 (Thumb entry 0xC4DD).
- If the call returns zero, scheduling is skipped: V6 CMP/BEQ at 0x1209C/0x120A0; V7 CBZ at 0xC438.
- If display is enabled, it next reads this+0xC4 and skips scheduling when nonzero: V6 LDR/CMP/BNE PCs 0x120A4/0x120A8/0x120AC; V7 LDR/CBNZ PCs 0xC43A/0xC43E.
- Only when display is enabled and +0xC4 is zero does it delegate to Server::set_next_update: V6 PC 0x120C4; V7 PC 0xC44A. IOMFBServer overrides the Server vtable slot +0x0C (V6 IOMFBServer vtable 0xF959C slot 3; V7 0xBA908 slot 3).
- **Confirmed:** timer registration through this wrapper is conditional on IOMFBDisplay::is_enabled and a zero +0xC4 field. The latter field remains unnamed.
- **Open / next:** identify the virtual caller of IOMFBServer::set_next_update at slot +0x0C and resolve +0xC4; then inspect add_callback behavior 3 and callback queue lifecycle.


## IOMFBServer +0xC4 identified as the VSync CFRunLoopSourceRef — paired ARMv6/ARMv7 (2026-12-29)

- add_vsync_source reads +0xC4 and returns if already non-null; after enabling IOMobileFramebuffer VSync notifications it obtains _IOMobileFramebufferGetVSyncRunLoopSource and stores the returned pointer at +0xC4 (V6 import call PC 0x1FBF0 / STR 0x1FBF8; V7 Thumb import call PC 0x1615E / STR.W 0x16164).
- remove_vsync_source reads +0xC4, disables VSync notifications, loads the run loop at +0xC0 and source at +0xC4, calls _CFRunLoopRemoveSource, then clears +0xC4 (V6 PCs 0x1B7C8, 0x1B800, 0x1B808/0x1B80C, 0x1B818, 0x1B820; V7 0x13468, 0x13482, 0x13488/0x1348C, 0x13496, 0x1349C).
- **Confirmed:** +0xC4 is the active VSync CFRunLoopSourceRef; +0xC0 is the run-loop reference used to remove it. The set_next_update guard therefore checks whether this VSync source exists, not an unnamed boolean.
- **Open / next:** identify the virtual caller of IOMFBServer::set_next_update. The current candidate is IOMFBDisplay::finish_update_, which calls virtual slot 3 through the pointer loaded from this+0x1B4 (V6 PC 0x26E68; V7 0x1AEC0); trace its construction/back-reference before assigning the receiver type.


## Correction: finish_update_ slot-3 call is CommandStream::flush_command_stream, not the timer wrapper — paired ARMv6/ARMv7 (2026-12-29)

- The pointer at IOMFBDisplay+0x1B4 is stored by MBXServer (V6) / EAGLServer (V7) constructors as the derived server's secondary CommandStream subobject at outer this+0xD8 (V6 store PC 0xB4720; V7 0x7BC70).
- That secondary vptr address point is V6 0xF9644 and V7 0xBA2F0. Its slot 3 points to the adjusting thunk for MBXServer::flush_command_stream (V6 table entry 0xF9650 → 0xB4778) / EAGLServer::flush_command_stream (V7 entry 0xBA2FC → 0x7BD05).
- Therefore the previously examined IOMFBDisplay::finish_update_ virtual calls (V6 PC 0x26E68 / V7 0x1AEC0) are CommandStream flush calls, not IOMFBServer::set_next_update callers.
- The primary IOMFBServer vtable address points remain distinct: V6 0xF95A4 with slot3 at 0xF95B0 → set_next_update@0x12060; V7 0xBA910 with slot3 at 0xBA91C → set_next_update@0xC418.
- **Confirmed correction:** do not cite finish_update_ as the timer wrapper's virtual caller. The actual primary-vptr slot-3 caller remains Open.
- **Open / next:** search the full image specifically for dispatch through the primary IOMFBServer vptr and inspect VSync callback / update scheduler paths. Detailed constructor, secondary-vtable and callsite proof is in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## Primary IOMFBServer set_next_update caller traced through Server::render_for_time — paired ARMv6/ARMv7 (2026-12-29)

- IOMFBServer::vsync_callback loads the callback-context stack argument into r6 (V6 PC 0x26F94, SP+0x84; V7 PC 0x1AFB0, SP+0x7C), moves it into r0 (V6 0x27060; V7 0x1B036) and calls Server::render_for_time (V6 BL 0x2706C; V7 Thumb BL 0x1B03C).
- Server::render_for_time saves incoming this into r10 (V6 MOV PC 0x128B8; V7 MOV PC 0xC9BE), loads its primary vptr [r10] (V6 0x13024; V7 0xCF8C), loads slot +0x0C into r12 (V6 0x13030; V7 0xCF90), restores r0=this (V6 0x1304C; V7 0xCFAA) and dispatches BLX r12 (V6 0x13050; V7 0xCFB2).
- Primary IOMFBServer-derived vtables resolve slot3 to IOMFBServer::set_next_update: MBXServer V6 address point 0xF9608, slot3 at 0xF9614 → 0x12060; EAGLServer V7 address point 0xBA2AC, slot3 at 0xBA2B8 → Thumb 0xC419 / body 0xC418.
- **Confirmed:** this is the primary-vptr virtual caller path for set_next_update, distinct from the secondary CommandStream call in IOMFBDisplay::finish_update_.
- **Open / next:** bind the callback's opaque info pointer to the actual IOMFBServer/MBXServer/EAGLServer instance by tracing callback/source registration or the IOMFB framebuffer open/setup path. Do not assign a type to the callback context from the static callback symbol name alone.


## IOMFBServer +0xC8 identified as the HotPlug CFRunLoopSourceRef — paired ARMv6/ARMv7 (2026-12-29)

- add_hotplug_source reads +0xC8 and returns if already non-null; after checking the display state and adding the server's run-loop source, it calls _IOMobileFramebufferEnableHotPlugDetectNotifications, obtains _IOMobileFramebufferGetHotPlugRunLoopSource and stores the returned source at +0xC8 (V6 call/store PCs 0xB36E4/0xB36EC; V7 0x7F9A4/0x7F9AA).
- remove_hotplug_source reads +0xC8, resolves the framebuffer through the display vtable, calls _IOMobileFramebufferDisableHotPlugDetectNotifications, loads runloop +0xC0 and source +0xC8, calls _CFRunLoopRemoveSource, and clears +0xC8 (V6 PCs 0xB363C, 0xB3644/0xB3648, 0xB3654, 0xB365C; V7 0x7F93A, 0x7F940/0x7F944, 0x7F94E, 0x7F954).
- **Confirmed:** +0xC8 is the HotPlug CFRunLoopSourceRef; +0xC4 is the separate VSync CFRunLoopSourceRef; both use the same +0xC0 run loop.
- **Open / next:** compare the hotplug_callback and vsync_callback prologues and trace callback-info construction/binding; the returned run-loop source alone does not identify the opaque callback context type.


## VSync callback context proven to be the concrete IOMFBServer* — paired QuartzCore/IOMobileFramebuffer ARMv6/ARMv7 trace (2026-12-29)

- Pinned IOMobileFramebuffer binary: blob SHA-1 fd3eb5ff2d32c06459a4d711fcea6cfea6b093a9, 61,904 bytes.
- QuartzCore add_vsync_source passes callback pointer and server object separately: V6 LDR literal 0x73A4 at 0x1FBCC, PC-relative ADD at 0x1FBD4 → vsync_callback@0x26F80, MOV r2,r4 at 0x1FBD0, API BL at 0x1FBD8; V7 literal 0x4E53 at 0x16170, ADD at 0x1614E → Thumb 0x1AFA5 / body 0x1AFA4, MOV r2,r4 at 0x1614C, API BL at 0x16150.
- IOMobileFramebuffer EnableVSyncNotifications stores r1 callback pointer at wrapper+0xFC and r2 context at +0x100 (V6 STR PCs 0x1EAC / 0x1EA8; V7 0x1546 / 0x154A). Its VsyncNotifyFunc reloads callback from +0xFC and info from +0x100, places info at callback stack argument +0x0C, then indirect-calls it (V6 load/store/call 0x2540/0x2590/0x259C; V7 0x1990/0x19BE/0x19C4).
- QuartzCore vsync_callback reads that same incoming argument as r6 (V6 PC 0x26F94, [sp+0x84]; V7 PC 0x1AFB0, [sp+0x7C]; both normalize to entry SP+0x0C), then calls Server::render_for_time with r0=r6 (V6 0x2706C; V7 0x1B03C). render_for_time dispatches primary slot3 on that same object, which resolves to IOMFBServer::set_next_update.
- HotPlug follows the same registration pair: QuartzCore passes hotplug_callback as r1 and this as r2 (V6 API call PC 0xB36D0, callback pointer resolves to 0xB348C; V7 call PC 0x7F998, Thumb pointer 0x7F7F9). IOMobileFramebuffer stores callback/info in wrapper+0x10C/+0x110; HotPlugNotifyFunc reloads them and passes info in r3 (V6 callback dispatch at 0x248C/0x24AC/0x24B4; V7 0x1920/0x192E/0x1938); QuartzCore hotplug_callback moves r3 to r0 (V6 0xB3494; V7 0x7F7FC).
- **Confirmed:** the previously open callback context is the actual IOMFBServer object. The full VSync callback → render_for_time → primary virtual slot3 → set_next_update path is proven in both ARM slices, not inferred from the callback symbol name.
- **Open / next:** trace set_next_update's timer scheduling and the timer callback created in thread_body, including ownership, fire-date update, callback arguments and re-arm/stop paths.


## IOMFBServer thread_body creates a 100-year no-op CFRunLoopTimer sentinel — paired ARMv6/ARMv7 (2026-12-29)

- null_timer is a one-instruction no-op in both slices: V6 BX LR at 0xB3448 (0xE12FFF1E); V7 BX LR at 0x7F7BC (0x4770), followed by padding NOP.
- Both slices use the same binary64 constant 0x41E77F03C0000000 = 3,153,600,000 seconds. thread_body computes fire date CFAbsoluteTimeGetCurrent()+100 years, and passes the same 100-year value as interval. Flags=0, order=0, callout=null_timer, context=NULL. CFRunLoopTimerCreate PCs V6 0xB3520 / V7 0x7F86C.
- thread_body stores current runloop at +0xC0 (V6 0xB34E0 / V7 0x7F836), keeps the timer local, adds it to the runloop (V6 0xB3540 / V7 0x7F884), calls CFRunLoopRun (V6 0xB3554 / V7 0x7F894), then removes timer (V6 0xB356C / V7 0x7F8A6), CFReleases it (V6 0xB3574 / V7 0x7F8AC), clears +0xC0/+0x74 (V6 0xB357C/0xB3580; V7 0x7F8B2/0x7F8B6).
- **Confirmed:** this thread-body CFRunLoopTimer is a far-future no-op sentinel, not the per-frame Server::timer_callback used by the Render callback queue. **Inferred purpose:** keeping the event loop continuously sourced; the binary proves timer construction and lifetime, not the design comment.
- **Open / next:** resolve the real frame callback scheduling in IOMFBServer::set_next_update and Server::set_next_update, including CallbackBehavior=3, the fire-date clamp and callback re-arm/stop conditions.


## IOMFBServer::set_next_update control-flow correction; base deadline computation closed — paired ARMv6/ARMv7 (2026-12-29)

- **Correction:** an earlier status/audit sentence said that is_enabled()==0 skips Server::set_next_update. This was wrong. The actual BEQ/CBZ destination is the base-call block: V6 PC 0x120A0 → 0x120B0, V7 PC 0xC438 → 0xC440. When is_enabled()!=0, this+0xC4 is then tested; if +0xC4 is zero, the method also uses the base-call block (V6 BNE 0x120AC, V7 CBNZ 0xC43E skip away to the special path only when nonzero).
- **Confirmed:** the special VSync coalescing branch is reached only when is_enabled()!=0 and this+0xC4 is non-null. It locks this+0x78, compares the new second-double argument with the saved double at this+0xCC/+0xD0, and preserves the earlier deadline: V6 VCMPE PC 0x12150 / BMI PC 0x12158; V7 VCMPE PC 0xC4BC / BMI PC 0xC4C0. Equal or later input unlocks without replacing the stored value.
- On the earlier-deadline path, a finite second-double value can pass the +0xD4 zero gate and call _IOMobileFramebufferEnableVSyncNotifications with the existing VSync callback and the IOMFBServer pointer (V6 call PC 0x1211C; V7 call PC 0xC488); the function then writes numeric 3 to +0xD4 (V6 0x12124; V7 0xC48E), stores the double at +0xCC/+0xD0, and unlocks. NaN/±infinity skip this notification-enable block. +0xD4 remains an unnamed state field; value 3 is observed, not assigned an enum name.
- Base Server::set_next_update computes a finite callback deadline: second double zero → _CACurrentMediaTime (V6 PC 0x121BC / V7 0xC50A); if first double is nonzero, add virtual update_delay() (vptr slot +0x10; V6 BLX 0x121DC / V7 BLX 0xC522) and clamp deadline upward to firstArg+update_delay (V6 VADD/VCMP/VMOVMI 0x121E4/0x121E8/0x121F0; V7 0xC528/0xC52C/0xC536). It calls Render::Server::add_callback with behavior 3, Server::timer_callback and this as context (V6 PC 0x12208; V7 PC 0xC546).
- **Confirmed:** the generic callback-queue path and IOMFB VSync-source coalescing path are different branches. This corrects the former “enabled && null +0xC4 only” description and closes the base deadline calculation. Full paired disassembly and correction are in docs/RENDERER_NATIVE_PATH_AUDIT.md.
- **Open / next:** resolve Render::Server::add_callback behavior 3's duplicate callback/context rule, sorted-list insertion, kick_server timing, and callback removal/re-arm lifecycle. Do not equate its queue with the separate IOMFB VSync source at +0xC4.


## Render callback behavior 3 queue and timed Mach receive lifecycle closed — paired ARMv6/ARMv7 (2026-12-29)

- Render::Server::add_callback record layout is next@+0, binary64 deadline@+4, callback@+0xC, context@+0x10. Behavior 3 matches by callback+context; if an existing deadline is earlier, it is retained, otherwise that node is replaced by the earlier/equal new deadline. New/replacement nodes are inserted in ascending deadline order. Key PCs: V6 comparisons 0x12270/0x1227C, old deadline compare 0x1229C; V7 0xC592/0xC59A/0xC5AA. Successful insertion calls kick_server (V6 0x12358; V7 0xC62A).
- remove_callback(callback,context) unlinks/frees the exact pair and kicks the server thread only when a record was removed (V6 kick tail branch 0x81568; V7 BL 0x5BFDC).
- kick_server checks an in-progress guard and compares pthread_self() with the server thread ID. An external thread builds/sends a Render::Message via mach_msg; calls include pthread_self V6 0x123B8 / V7 0xC672, Message::init V6 0x123FC / V7 0xC69A, mach_msg V6 0x1241C / V7 0xC6AC. Same-thread calls do not send a wake message.
- The only direct in-image run_callbacks caller in each complete __text slice is Render::Server::server_thread: V6 PC 0x81980; V7 PC 0x5C2AA. run_callbacks reads current media time, computes (head.deadline-now)*1000, and returns a positive integer millisecond wait when the head is future; due nodes are unlinked, the spinlock is released before invoking callback(context, max(deadline,now)), then the node is freed and the spinlock reacquired. V6 callback BLX PC 0x12820; V7 0xC952.
- server_thread uses the returned delay for mach_msg: nonzero delay → MACH_RCV_MSG|MACH_RCV_LARGE|MACH_RCV_TIMEOUT (0x106) with timeout in milliseconds; zero/empty queue → MACH_RCV_MSG|MACH_RCV_LARGE (0x6) with no receive timeout. Pinned mach/message.h blob 15c9be460e8cb7133314b2168539dbb6473cd277 defines the flags/units. Add/remove from another thread wakes the loop through kick_server so it recalculates the queue deadline.
- Server::timer_callback samples fresh _CACurrentMediaTime (V6 PC 0x12880; V7 0xC99E), not the scheduled deadline, and re-enters Server::render_for_time with the stored Server* context (V6 tail branch PC 0x12898; V7 BL PC 0xC9AA). render_for_time dispatches primary virtual slot +0x0C; for IOMFBServer-derived objects this returns to IOMFBServer::set_next_update, which may re-arm through the generic callback path or take the separate VSync coalescing branch.
- **Confirmed:** Render callback records are one-shot and removed before invocation; render_for_time may re-arm by inserting a new deadline. Queue empty means indefinite Mach receive, not a far-future per-callback CFRunLoopTimer. This is separate from the VSync CFRunLoopSource at IOMFBServer+0xC4 and the 100-year no-op run-loop sentinel in thread_body.
- **Open / next:** identify the semantic lifecycle of the IOMFBServer+0xD4 gate: all writers including constructor/destructor, enable/disable VSync notification branches, resets and value transitions. Do not name it from the observed value 3 alone. Detailed PCs and branch evidence: docs/RENDERER_NATIVE_PATH_AUDIT.md.


## IOMFBServer +0xD4 is a three-VSync-notification countdown — paired ARMv6/ARMv7 (2026-12-29)

- Complete immediate-offset scans of both QuartzCore __text slices identified the IOMFBServer +0xD4 state accesses: constructor zero-initialization V6 PC 0xB372C / V7 0x7F9D2; add_vsync_source guard V6 0x1FBB0 / V7 0x1613C; set_next_update guard V6 0x120F4 / V7 0xC474; set_next_update store 3 V6 0x12124 / V7 0xC48E; vsync_callback read V6 0x26FB0 / V7 0x1AFC0; decrement/store V6 0x26FC8 / V7 0x1AFC8.
- Constructor also initializes the separate saved deadline +0xCC/+0xD0 to positive infinity (high word 0x7FF00000): V6 stores 0xB3734/0xB3738; V7 0x7F9DA/0x7F9DE.
- set_next_update calls _IOMobileFramebufferEnableVSyncNotifications (V6 PC 0x1211C / V7 0xC488) and writes integer 3 to +0xD4. Each vsync_callback locks the +0x78 mutex, reads the count, decrements/stores if nonzero, and when the result reaches zero calls _IOMobileFramebufferDisableVSyncNotifications with the incoming framebuffer argument (V6 BL PC 0x26FD4 → stub 0xDE1B8; V7 BLX PC 0x1AFD0 → stub 0x9D9D0). Both stubs are confirmed by the pinned indirect symbol table to be the exact disable API.
- add_vsync_source checks +0xD4 after obtaining/storing the CFRunLoopSource: zero leaves notification delivery disabled, nonzero follows the enable path. remove_vsync_source removes the run-loop source and disables notifications; the complete direct +0xD4 write census found no reset there.
- **Confirmed:** +0xD4 is a three-notification VSync countdown, not a boolean or enum: zero=not armed; a qualifying update arms it to 3 while enabling notifications; each VSync callback decrements it; transition 1→0 disables notifications. The purpose of exactly three notifications and the conditions for re-arming remain Open.
- **Open / next:** trace the branch conditions in vsync_callback → render_for_time → set_next_update to determine when the countdown is armed again versus left at zero; inspect shutdown/destructor and add/remove VSync source transitions for any indirect state resets. Full PCs and the complete access census are in docs/RENDERER_NATIVE_PATH_AUDIT.md.


## VSync countdown re-arm is gated by render_for_time's normal scheduling path — paired ARMv6/ARMv7 (2026-12-29)

- vsync_callback enters Server::render_for_time after decrement/optional DisableVSyncNotifications: V6 BL PC 0x2706C → 0x1289C; V7 BL PC 0x1B03C → 0xC9B0.
- render_for_time first tests bit 2 of this+0x70: V6 LDRB/LSR/ANDS/BEQ PCs 0x128DC/0x128E0/0x128E4/0x128E8; V7 0xC9E4/0xC9E8/0xC9EA/0xC9EE. If bit 2 is set, it calls an alternate helper (V6 PC 0x128F4; V7 PC 0xC9F8) and branches to the epilogue (V6 PC 0x128F8; V7 0xC9FC → 0xCFE0), bypassing the normal scheduling dispatch.
- With bit 2 clear, the normal update path reaches the receiver's primary vtable slot +0x0C: V6 loads vptr+0x0C at PC 0x13030 and calls at 0x13050; V7 loads at 0xCF90 and calls at 0xCFB2. For IOMFBServer this is set_next_update; a finite earlier deadline can re-arm notifications and set +0xD4=3 after the callback reduced it to zero.
- Before render_for_time, vsync_callback resets saved deadline +0xCC/+0xD0 to positive infinity (low zero/high 0x7FF00000): V6 stores PCs 0x27058/0x2705C; V7 0x1B02E/0x1B032.
- **Confirmed:** after countdown transition 1→0 and DisableVSyncNotifications, re-arm is conditional. The render_for_time bit-2 early-exit path does not run the +0x0C scheduling dispatch, so +0xD4 remains zero. The normal scheduling path can call set_next_update and re-arm at 3 when a qualifying finite deadline exists. The meaning/owner of +0x70 bit 2 remains Open; no “paused” or “disabled” label is assigned.
- **Open / next:** identify who sets/clears this+0x70 bit 2 and its calling context; inspect IOMFBServer shutdown/destructor and add/remove-vsync-source lifecycle for indirect resets and notification state transitions. Full paired addresses and branches: docs/RENDERER_NATIVE_PATH_AUDIT.md.


## WindowServer Server+0x70 bit 2 is the shutdown latch — paired ARMv6/ARMv7 (2026-12-29)

- Server::shutdown loads byte [this+0x70], tests bit 2 and sets it via ORR originalByte,#4 only when clear: V6 load/test/write PCs 0xB602C/0xB6030–0xB6038/0xB603C–0xB6044; V7 0x80DB6/0x80DBA–0x80DC0/0x80DC2–0x80DC8. It preserves all other bits and is idempotent.
- Server::render_for_time tests bit 2 before its normal vtable +0x0C dispatch (V6 0x128DC–0x128E8; V7 0xC9E4–0xC9EE). Set takes the alternate early-exit path.
- Server D0 and D2 destructors test the same bit (V6 D0 0xB7310–0xB7318, D2 0xB73FC–0xB7404; V7 D0 0x8172A–0x81732, D2 0x817B6–0x817BE).
- Server::set_blanked tests/updates bit 1 only: it clears mask 0x02 and inserts the requested bool in bit 1, preserving bit 2 (V6 0x1EBC0–0x1EBE0; V7 0x15724–0x1573C). Server::context_created reads/tests bit 0 (V6 0xB719C/0xB71A0; V7 0x81B6A/0x81B6E).
- The exact-offset scan finds no other direct Server+0x70 bit-2 writer or clearer in either complete __text slice. render_context_layer's +0x70 byte accesses are SP-relative stack accesses, not Server fields. Indirect/bulk aliases remain Open.
- **Confirmed:** the previously unnamed render_for_time bit-2 gate is the Server shutdown latch: Server::shutdown sets it; render_for_time and both Server destructors test it; set_blanked changes a separate neighboring bit.
- Research scoring crosswalk is unchanged: Stage 0–3 remains 17/26 weighted points = 65.4%; this new renderer evidence is adjacent native-system audit work and does not complete an existing Stage 0–3 control point or affect playable-port readiness.
- **Open / next:** trace IOMFBServer::shutdown, D0/D1/D2 and add/remove_vsync_source in ARMv6/ARMv7 as one lifecycle. Determine the actual call order, the source/+0xC4 handling, and whether an indirect path resets +0xD4; do not infer reset from destructor presence.


## IOMFBServer shutdown explicitly removes sources and waits for worker before destruction — paired ARMv6/ARMv7 (2026-12-29)

- IOMFBServer::shutdown direct order: base Server::shutdown (V6 BL 0xB378C, V7 0x7FA16) → remove_vsync_source (V6 0xB3794, V7 0x7FA20) → remove_hotplug_source (V6 0xB379C, V7 0x7FA26) → lock this+0x78 → _CFRunLoopStop(this+0xC0) if worker/runloop has been published → condition wait on this+0xA4 while this+0xC0 remains non-null → unlock. Wait PCs: V6 0xB37CC, V7 0x7FA44.
- remove_vsync_source reads source pointer this+0xC4 and returns if null (V6 0x1B7C8/0x1B7D4; V7 0x13468/0x1346E). If present it conditionally disables VSync notifications using the framebuffer from this+0x34 (V6 0x1B800; V7 0x13482), calls _CFRunLoopRemoveSource with runloop this+0xC0/source this+0xC4 (V6 0x1B818; V7 0x13496), then stores zero to this+0xC4 (V6 0x1B820; V7 0x1349C). It does not touch +0xD4.
- add_vsync_source obtains _IOMobileFramebufferGetVSyncRunLoopSource (V6 0x1FBF0; V7 0x1615E), stores at +0xC4 (V6 0x1FBF8; V7 0x16164), adds it through add_runloop_source, and reads +0xD4 only as a guard before enabling notifications. It does not write +0xD4.
- add_runloop_source locks +0x78, creates the worker if +0x74 is not present, waits for +0xC0 to be published via condition +0xA4, calls _CFRunLoopAddSource, and unlocks. PCs: V6 lock/create/wait/add/unlock 0x1FC28/0x1FC44/0x1FC58/0x1FC78/0x1FC80; V7 0x1618A/0x16198/0x161A6/0x161BC/0x161C2.
- IOMFBServer D2 destroys mutex +0x78 and condition +0xA4, then calls base Server D2 (V6 0xB346C/0xB3474/0xB347C; V7 0x7F7D2/0x7F7DA/0x7F7E0). D1 thunks to D2. D0 repeats primitive destruction, calls base D2, then frees the 0xD8 allocation (V6 0xB35D4/0xB35DC/0xB35E4/0xB35F0; V7 0x7F8FA/0x7F902/0x7F908/0x7F910). None removes sources.
- Base Server D0/D2 asserts _shutdown_called if bit 2 at +0x70 is clear. V6 D2 resolves ~Server 0xE39FC, windowserver-server.cpp 0xE39D0, _shutdown_called 0xE39E8, line 123, assert call PC 0xB7424. V7 D2 resolves ~Server 0xA4EBC, file 0xA4E54, _shutdown_called 0xA4E6C, line 123, assert call PC 0x817D0.
- A fresh paired +0xD4 access scan reconfirms only constructor-zero, set_next_update guard/store 3, add_vsync_source guard, and vsync_callback read/decrement/store accesses. No direct +0xD4 access exists in IOMFBServer shutdown, D0/D1/D2, remove_vsync_source, remove_hotplug_source or add_runloop_source.
- **Confirmed:** VSync source removal is explicit shutdown work, not destructor fallback. It disables notifications, removes the CFRunLoopSource and clears +0xC4; the separate +0xD4 countdown is not reset by any identified direct teardown path. Base destruction asserts shutdown was performed first.
- Research scoring remains 17/26 weighted points = 65.4%; this adjacent native-system audit does not complete a finite Stage 0–3 roadmap point and does not change playable-port readiness.
- **Open / next:** trace IOMFBServer::thread_body: exact publish/clear of +0xC0, condition signalling on +0xA4, and exit after _CFRunLoopStop; then resolve CFRunLoopSource retain/release ownership in add/remove paths. External IOMobileFramebuffer internals remain Open.


## IOMFBServer worker publishes and clears +0xC0 under the +0x78/+0xA4 synchronization pair — paired ARMv6/ARMv7 (2026-12-29)

- Worker function extents: V6 IOMFBServer::thread_body [0xB34A0,0xB35B4); V7 [0x7F804,0x7F8E8).
- Startup: lock this+0x78 (V6 PC 0xB34D4; V7 0x7F82A), call CFRunLoopGetCurrent (V6 0xB34D8; V7 0x7F82E), store returned run loop at this+0xC0 (V6 0xB34E0; V7 0x7F838), create/add far-future sentinel timer, signal condition this+0xA4 (V6 0xB3548; V7 0x7F88A), then unlock (V6 0xB3550; V7 0x7F890) and enter CFRunLoopRun (V6 0xB3554; V7 0x7F894).
- Exit: after CFRunLoopRun returns, reacquire this+0x78 (V6 0xB355C; V7 0x7F89A), remove/release sentinel timer (V6 CFRunLoopRemoveTimer/CFRelease 0xB356C/0xB3574; V7 0x7F8A6/0x7F8AC), clear this+0xC0 (V6 STR 0xB357C; V7 STR.W 0x7F8B2), clear this+0x74 (V6 0xB3580; V7 0x7F8B6), signal this+0xA4 (V6 0xB3584; V7 0x7F8BA), unlock (V6 0xB358C; V7 0x7F8C0).
- **Confirmed:** add_runloop_source waits for +0xC0 to become non-null; thread_body publishes it before signalling. shutdown stops the run loop and waits for +0xC0 to become null; thread_body clears +0xC0/+0x74 before signalling the exit condition. The synchronization uses the same mutex +0x78 and condition +0xA4.
- thread_body contains no +0xD4 access and does not itself manipulate the VSync counter. It runs the sentinel timer and hosts the CFRunLoop sources.
- Research scoring remains 17/26 = 65.4%; this adjacent native-system audit does not complete a finite Stage 0–3 roadmap point.
- **Open / next:** establish CFRunLoopSource retain/release ownership for the add/remove path from the pinned SDK API documentation/implementation, and check whether QuartzCore performs any explicit CFRetain/CFRelease outside CFRunLoopAddSource/RemoveSource.


## CFRunLoopAddSource retains the IOMFB source through CFType source collections — pinned iOS 4.3 CoreFoundation proof (2026-12-29)

- CoreFoundation binary blob c231496fc08ca04e4d22554a1e44ecfbdf22f08c; V6 and V7 slices are both Thumb. Pinned CFSet.h blob 3d7767a781295baa2cde98e66a442effb3acd16b.
- CFRunLoopAddSource loads the kCFTypeSetCallBacks pointer into r2: V6 __nl_symbol_ptr cell 0xEB290 → 0x105CE4; V7 cell 0xE6288 → 0x100C74. These are the __nl_symbol_ptr cells and corresponding __DATA,__const callback structures.
- The first two CFSetCreateMutable calls receive that callback structure and store their returned sets in the current run-loop mode at +0x3C and +0x40 (V6 PCs 0x1DFFE/0x1E00A; V7 0x1D25E/0x1D26A). The source input is saved from r1 to r4 (V6 PC 0x1DED6; V7 0x1D13A) and then added to both sets with CFSetAddValue (V6 0x1E03E/0x1E048; V7 0x1D29E/0x1D2A8).
- The callback table uses ___CFTypeCollectionRetain and ___CFTypeCollectionRelease: V6 retain body 0x7BDBA calls _CFRetain at 0x7BDC4, release body 0x7BD8A calls _CFRelease at 0x7BD94; V7 retain body 0x78F8C calls _CFRetain at 0x78F96, release body 0x78F60 calls _CFRelease at 0x78F6A.
- Pinned CFSet.h documents that the retain callback adds a set-owned retain on insertion and the release callback removes it on removal; kCFTypeSetCallBacks is the predefined callback structure for CFType values. The binary's exact callback pointer and CFSetAddValue arguments connect this contract to the actual run-loop source collections.
- CFRunLoopRemoveSource additionally performs a temporary source retain/release around the removal: V6 save source to r5 at 0x1FA42, _CFRetain 0x1FA88, _CFSetRemoveValue 0x1FA98/0x1FAA2, _CFRelease 0x1FB0A; V7 save to r5 at 0x1EA76, _CFRetain 0x1EAC0, _CFSetRemoveValue 0x1EAD2/0x1EADA, _CFRelease 0x1EB3C.
- QuartzCore's IOMFBServer::add_vsync_source stores the source at +0xC4 and registers it through CFRunLoopAddSource; remove_vsync_source removes it through CFRunLoopRemoveSource and clears +0xC4. Neither method contains an explicit CFRetain/CFRelease around that field.
- **Confirmed:** CFRunLoop's source collections retain the registered source via CFType callbacks and release those references when removed; RemoveSource has an additional temporary retain/release during mutation. QuartzCore relies on the CFRunLoop collection ownership for the registered reference.
- **Open / next:** determine whether _IOMobileFramebufferGetVSyncRunLoopSource returns a borrowed reference or a separate owned (+1) reference. The +0xC4 QuartzCore field has no explicit balancing CFRelease at teardown, so do not label its independent ownership without pinned IOMobileFramebuffer API/binary evidence. Research score remains 17/26 = 65.4%.
