# Research status

Last updated: 2026-12-09

## Research-only progress

**Documented reverse-engineering coverage: approximately 70%.** This is a qualitative research estimate based on the breadth of native/data paths already documented and the remaining identified research areas. It is not a playability, port-completion, or platform-build percentage.

**Portable runtime / playable build:** not measured by this research percentage. The full game-state simulation, integrated rendering/UI, desktop shell, and Android shell have not been implemented.

## Confirmed

- Source archive identity and hashes are recorded in `docs/SOURCE_MATERIALS.md`; the supplied universal executable has ARMv6 and ARMv7 slices.
- YAS, indexed DAT containers, Free Map records, event-section framing, and the Script command dispatch table are documented. The event corpus currently has 66 terminating sections, 548 descriptors, and 12,955 nested command records; twelve mode-3/control-7-or-11 sections remain in the native non-advancing prefix loop.
- Native event handlers, condition categories, event scheduling, timer events, EventFlag storage/operations, and Script suspend serialization/replay behavior have dedicated technical notes.
- Story Result → next-map → type-0 initialization → Introduction → stage animation → deferred type-1 release ordering is documented in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. This was previously written into the repository by the assistant in commit `6569d48`; it is assistant-authored research, not a user-provided finding.
- ARMv6/ARMv7 process-18 Result restore and Script scheduling are documented. The earlier claims that process18 suppresses EventCtrl and that Script overlays draw over Result were corrected: GameScene calls EventCtrl in process18, while Game::draw's process18 branch bypasses Script::DrawEventCtrl.
- The C++ reference/test set has 71 native test groups: 41 progression/resource, 19 battle, 6 MT19937, and 5 EventFlag. These isolated references are not an integrated simulation.

## Active investigation

**IntroductionText load/draw/update:** per line uses `createTextPtr(line,16,1,rgb)`: 16 becomes `UIFont.systemFontOfSize(16)`, mode1 centers via `abs(allocatedWidth-measuredWidth)/2` (mode2 right-aligns; other modes left). Text raster is power-of-two RGBA in zeroed 8-bit DeviceRGB context, GL_RGBA/UNSIGNED_BYTE; min/mag GL_LINEAR at draw. RGB +0/+4/+8 are signed 32-bit red/green/blue converted to float /255.0; alpha 1.0; Objective-C `colorWithRed:green:blue:alpha:` then `set` applies the fill.

Scroll completion is now traced: `isEnd()` returns byte +0x7A. `update()` computes strict bound `scrollOffset(+0x5C) < -21×(lineCount+1)`; crossing sets latch +0x79. On the following update +0x79 sets +0x7A, persists `SaveData::Skip[+0x58]` once and enables Manager multi-tap. `doubleTapEnd` has a separate gate: it only sets +0x7A if that skip entry is already true.

Touch paths and the post-release update integrator are now traced in both ARM slices. `touchBegin` sets +0x60=0/+0x6C=1; `touchCancel` sets +0x70=5, clears +0x6D/+0x6C and sets +0x74=-1. `touchEnd` clears +0x6C; if abs(+0x64)>1 it sets +0x6D=1, copies +0x64 to +0x60 and clears +0x64; otherwise it sets +0x70=5/+0x6D=0. The double-tap path is strict elapsed(+0x74) < getDoubleTapDuration(), then disables +0x74 and calls doubleTapEnd; the latter still requires a previously saved Skip bit. `touchMove` reads only the first current/previous pair, stores previousY-currentY in +0x64 and applies new +0x5C=old+currentY-previousY. Its lower acceptance bound is 36-abs(21*(N+1)); it selects edge 320/290 via +0x78; negative touch delta is clamped only below -10; |delta|<1 is cleared; positive delta has no +10 cap. `update()` skips integration while +0x6C is active; otherwise it applies candidateOffset=oldOffset-(+0x60). A negative +0x60 step sets the one-way +0x78 latch; after that the upper edge is 290, and candidate offsets above the edge are clamped for negative steps. With +0x6D set, +0x60 is adjusted asymmetrically around 1.0 using +/- candidateOffset; when its crossing condition is met, +0x6D/+0x60 reset and +0x70 becomes 4. +0x70 counts down on later updates and sets +0x60=1.0 when it reaches zero, after which the offset advances by one per eligible update. Important correction: +0x78 is set by the **negative sign of +0x60**, not by crossing the candidate-offset threshold; the ARMv7 compare flags for candidate/edge are overwritten by the subsequent step/zero compare before the conditional store. Full branch/address detail is in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md` (technical checkpoint commits d4b24eb and d451129). The IntroductionText constructor/destructor and texture release path are now confirmed in both ARM slices: per-line vector of shared_ptr<Texture> at +0x04, embedded gradation Texture at +0x10, initial state/offset values, normal destruction order Texture(+0x10) → vector(+0x04) → Base, SjLj cleanup branches, and Texture::dispose glDeleteTextures-if-nonzero then ID=0. Exact PCs and the ARMv6 +0x74 constructor-store correction are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. The embedded gradation Texture path is confirmed in both ARM slices: `loadGradationBoard()` at ARMv7 0x7CB7C / ARMv6 0x7E3E0 lazily loads CFString resource `gradationboard.png` only when the GL id at IntroductionText +0x10 is zero; `show()` calls it after `loadText()` (V7 0x7D8D4; V6 0x7F15C). `Texture::load` reads via `File::readAllFileBundle`; the UIImage upload helper sets GL_TEXTURE_WRAP_S/T to GL_CLAMP_TO_EDGE; `drawGradationBoard()` applies GL_LINEAR and draws 0,0 over 320×480. Both reduced ZIPs have 348 members and neither contains the PNG, so alpha/pixels remain unknown.

The separate text-raster path is now traced in both slices. createTextTexture makes two NSString passes: measure/count, then redraw. Pass-1 sizeWithFont returns CGSize components converted with VCVT.U32.F32 (truncate toward zero) in ARMv7 at 0xBA54–0xBA68 and 0xBA8C–0xBAA8; ARMv6 has the matching register/stack flow in raw VFP words around 0xC384–0xC390 and 0xC3B4–0xC3F4. maxLineWidth and maxLineHeight are tracked separately; logical width is maxLineWidth and logical height is lineCount × maxLineHeight. lineCount starts at 1 even before the first range loop. The backing dimensions independently use <=31→32, <=63→64, <=127→128, <=255→256, <512→512, otherwise1024. Texture::createText stores POT backing width/height at +0x2C/+0x30, float line count at +0x34, logical measured height at +0x38, and logical measured width at +0x40. Correction: Texture::draw(float,float) and IntroductionText's x-centering use backing +0x2C/+0x30, not the logical dimensions; mode 1 separately centers each NSString line inside the backing width. The per-line y increment remains fontSize + trunc0(fontSize/4), so IntroductionText fontSize16 yields 20 points. Text upload uses glGenTextures/glBindTexture/glTexImage2D RGBA/UNSIGNED_BYTE (V7 0xBFB4/0xBFC0/0xBFF0; V6 0xC8E0/0xC8EC/0xC91C). No glTexParameteri exists in createTextTexture or its Texture::createText wrapper; Texture::filter changes MIN/MAG only. Full evidence and corrections are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, technical commits 7fc52af416e4b8152ed5088d03b64925766a3c90 and a586fb18661bf73d0fe448587ede3092affa1790.

The whole-binary sampler audit is complete. Exactly three glTexParameteri regions (six calls) exist in each slice: UIImage upload sets WRAP_S/T=CLAMP_TO_EDGE; Texture::loadPvr sets WRAP_S/T=CLAMP_TO_EDGE; Texture::filter writes only MAG_FILTER and MIN_FILTER. IntroductionText per-line objects are created by Texture::createText (V7 0x7DC78 / V6 0x7F508), then drawText binds/filters/draws them (V7 bind/filter/draw 0x7CC28/0x7CC30/0x7CC74; V6 0x7E490/0x7E498/0x7E4D8). The PVR and UIImage loaders do not receive that line-vector object. No subsequent native path mutates its S/T parameters. The resulting default wrap value is still Open; the binary proves only that it is left untouched.

The native UIFont metric-accessor audit is closed as a negative result. Whole-Mach-O selector scanning found only systemFontOfSize:, sizeWithFont:, and drawAtPoint:withFont: in the text-raster path. No selector string occurs in either slice for ascender, descender, leading, lineHeight, capHeight, xHeight, baseline, fontDescriptor, or pointSize. The game passes a CGPoint to UIKit but does not request a numeric glyph baseline. Technical evidence: docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit f7aa103f8e00bee155ce4abfdc0b2f5d98417814.

The actual Introduction.strings plist (SHA-256 4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183; 5,915 bytes; 17 keys) contains only CRLF separators: 169 separators and 186 delimiter-separated fragments. Foundation's documented lineRangeForRange returns whole lines including terminators and prefers CRLF as the longest delimiter. A Swift Foundation 6.2 Corelibs probe returns 186 ranges for these values, including 22 CRLF-only blank-paragraph ranges and 11 two-space-only ranges; all ranges advance to NSString.length. Native loadText calls lineRangeForRange before checking length, then copies/pushes the substring and checks whether to loop. Exact addresses and per-key range results are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 031275170e5d7a8620fd0c1e6ac2cb26fa3063dd. The 186 target-iOS count is strongly supported by Apple's API contract plus this probe, but is still an inference rather than a live device capture.

Still open: live target-iOS capture of the 186 Foundation line ranges and exact CGSize/pixel alpha for empty, CRLF-only and two-space-only substrings; UIKit/CoreText internal glyph baseline/ascent/descent and rendered glyph pixels; actual gradationboard.png alpha/pixels (asset absent); negative/NaN/out-of-range CGSize conversion behavior; exact Story map/stage-index to YAS resource/frame-count mapping and a live target-device visual capture; process-3 update/draw receiver identity, first-frame consumption and A890 terminal delay are now statically confirmed in both ARM slices; and external state changes outside this retained executable. The native loadText loop is confirmed to call lineRangeForRange: before its first cursor<length test, then advance to each returned range end. Apple documents that lineRangeForRange includes line terminators and prefers CRLF as the longest sequence. Swift Foundation 6.2 returns 186 ranges across the 17 actual values, including 22 CRLF-only blank-paragraph ranges and 11 two-space-only ranges; every range reaches the exact NSString length. Each extracted fragment in a second Swift Foundation pass also contains exactly one inner line range, so target Texture +0x34 is inferred as 1.0 for every per-line texture. Exact native addresses and the Foundation comparison are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 031275170e5d7a8620fd0c1e6ac2cb26fa3063dd and a3e98f8703b7c66a474e4363e5d29dd53b2b204b.

The native show() reset is offset 320/step1; update completion is strict offset < -21×(N+1), followed by one latch update. Each of the 17 keys loads only its own N=5..19 textures; key8 is longest (N=19), yielding 741 movement updates plus one completion-latch update. This is an update-call count, not seconds. Full per-key table is in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 8f3681095999c09db62d429526ad491700a35b51.

## Open / not yet proven

- The sequential Story loader stall for map.dat sections 6–9 (mode 3, control 7/11) remains unresolved; preserve bounded validation and do not patch around it without new native/runtime evidence.
- A live original-process Game-local MT19937 seed/state/output capture is still required for exact battle replay.
- Exact drawView callback frequency and wall-clock meaning of update-pass counters are not established globally.
- Full-state captured battle fixtures, exhaustive Sally invalidation proof, remaining turn/event paths, and portions of child-control visual behavior remain open.
- No integrated full-game runtime, desktop build, Android build, or playable parity release exists.

## Navigation

- Mandatory workflow: `docs/WORKING_RULES.md`
- Single next action: `docs/HANDOFF.md`
- Detailed evidence: `docs/PROJECT_STATUS.md`, `docs/ROADMAP.md`, and the subsystem notes linked there
- Session entry: `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md`


## IntroductionText update integrator checkpoint — 2026-12-09

Technical analysis: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`, commits `d4b24eb6ed0de8df7db40be449f69cf6ec45158a` and correction `d451129d233801973adfb16a3db237710d510036`. ARMv7/ARMv6 update entries are 0x7CDD0/0x7E640. The `+0x78` correction is explicit: the VFP condition flags from candidate-vs-edge are overwritten by the following compare of old +0x60 against zero; the conditional store therefore sets +0x78 only for a negative step. The new technical note contains equations, strict/equal comparisons and paired instruction intervals. Next: IntroductionText constructor/destructor member ownership and gradation texture cleanup.


## IntroductionText constructor/destructor checkpoint — 2026-12-09

Technical note commits: `78091ac26ec3e54e4d3eb3ce830a3870752b8fa2` and ARMv6 address correction `04f939a591303a9e8ba0bbc22c302de073062848`. Confirmed constructor at ARMv7 0x7D254 / ARMv6 0x7EADC. It initializes the empty per-line shared_ptr vector at +0x04, constructs an embedded Texture at +0x10, initializes selected index/counters, offset +0x5C=320, step +0x60=1.0, and all touch/latch bytes to zero. Destructor D2 normal order: embedded Texture(+0x10), vector(+0x04), Base; D0 additionally operator-deletes the object. Texture::dispose deletes one GL name only when Texture +0 is nonzero and then clears it. Vector shared_ptr destruction releases owners; final GL deletion depends on last strong reference. Exception landing paths are recorded as state-controlled cleanup and rethrow, without over-interpreting their internal state numbers.

**Next:** trace IntroductionText's embedded gradation Texture load/creation and drawing consumers in both slices; identify the asset name from code/resource references and determine whether any extra shared owner exists. Then revisit text baseline/wrap S/T with native call sites and available assets.


## IntroductionText gradation texture checkpoint — 2026-12-09

Technical note commit: `d1163754e40d5f64bb2ce0d3ba2141793486b196`. Confirmed resource `gradationboard.png` via CFString objects at ARMv7 0x10248C and ARMv6 0x10448C, each pointing to a 18-byte cstring in the corresponding __cstring section. `loadGradationBoard` is lazy on GL id zero; `show()` calls it after `loadText`. Bundle load goes through File::readAllFileBundle; UIImage upload sets CLAMP_TO_EDGE on S/T; `drawGradationBoard` sets min/mag GL_LINEAR and draws 320×480. The PNG is absent from both supplied 348-member reduced ZIPs, so visual/alpha details remain Open. The UIImage upload parameter passed as 0x2601 is not consumed by createTextureFromImage; min/mag here are applied by the draw call, not by guessing from that argument.


## IntroductionText text raster pass and GL state checkpoint — 2026-12-09

Technical note commit: `7eef80a1974a0241415b72a4f9f481039a46b22b`. The technical note records paired pass-1/pass-2 NSString callsites, lineAdvance formula, logical-vs-bucket dimensions and the explicit negative result that no wrap S/T parameters are set by the separate text-raster path. UIImage/PVR loader clamp settings are separate. Next: verify no texture-parameter mutator is called indirectly by the NSString drawing/Texture draw path; then close actual font baseline/line-height limits and remaining lifecycle details.

## IntroductionText CGSize conversion and Texture dimension checkpoint — 2026-12-09

Technical note: docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 7fc52af416e4b8152ed5088d03b64925766a3c90 and  a586fb18661bf73d0fe448587ede3092affa1790.

Confirmed:
- NSString.sizeWithFont CGSize width/height are converted to unsigned integers using ARM VCVT.U32.F32, i.e. truncation toward zero, not rounding to nearest. ARMv7 conversion sites: 0xBA54–0xBA68 (width) and 0xBA8C–0xBAA8 (height). ARMv6 matching VFP instructions remain raw words around 0xC384–0xC390 and 0xC3B4–0xC3F4; the surrounding data flow matches.
- maxLineWidth and maxLineHeight are independent; logical measured width is maxLineWidth, logical measured height is lineCount × maxLineHeight. lineCount initializes to 1 before the first NSString line-range iteration and is incremented only when the consumed NSRange end is still less than NSString.length.
- Texture fields are not interchangeable: +0x2C/+0x30 are allocated POT backing width/height; +0x34 is lineCount converted to float; +0x38 is logical measured height (float); +0x40 is logical measured width (unsigned integer).
- Texture::draw(float,float) draws the backing bucket size from +0x2C/+0x30; IntroductionText centers the backing at 240 − +0x2C/2. Mode 1 separately centers each measured NSString line within that backing width. Earlier claims that +0x2C/+0x30 were logical dimensions are corrected and withdrawn.
- For a non-null empty NSString, there is no pre-loop zero-length exit and lineCount begins at one; exact empty-substring CGSize values remain UIKit-dependent. Zero-valued dimensions fall through the native bucket comparisons and select 32.

This remains reverse-engineering evidence, not a measured UIKit raster fixture. UIFont's actual glyph baseline/ascent/descent, Foundation's exact empty-string CGSize, and pathological negative/NaN values remain open.


## IntroductionText UIFont metric selector audit — 2026-12-09

Confirmed whole-Mach-O scan across both universal ARM slices: the text path uses systemFontOfSize: (ARMv6 absolute file offset 0xFBE54 / ARMv7 0x2E8E54), sizeWithFont: (0xFBE46 / 0x2E8E46), and drawAtPoint:withFont: (0xF8299 / 0x2E5299). No selector strings occur for ascender, descender, leading, lineHeight, capHeight, xHeight, baseline, fontDescriptor, or pointSize. The game obtains CGSize, converts it as documented, and supplies a CGPoint to drawAtPoint:withFont:; it does not read a numeric UIKit font metric. Native baseline derivation is closed as Open/owned by UIKit, not as a guessed constant. See docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit f7aa103f8e00bee155ce4abfdc0b2f5d98417814.

## Introduction.strings source structure — 2026-12-09

The actual plist was parsed from the materialized supplied resource. SHA-256 4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183; 5,915 bytes; 17 numeric keys. Every value contains CRLF only (no bare LF): 169 CRLF delimiters yield 186 delimiter-separated fragments, with 22 empty fragments and 11 fragments consisting of exactly two spaces. Per-key counts and evidence classification are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 67f850278be9aced115be045871c10c430da8293.

This describes source plist bytes only. The native loader splits through NSString lineRangeForRange:/substringWithRange:. Whether target iOS Foundation enumerates every CRLF/empty fragment exactly as a simple split is the next bounded question; do not convert the delimiter census directly into a claimed texture count or rendered-line count.

## IntroductionText Foundation line-range checkpoint — 2026-12-09

Apple's NSString documentation says lineRangeForRange: returns complete line ranges including line-termination characters, with CRLF preferred as a single longest terminator (Apple docs URLs and Corelibs comparison are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md). The actual plist's 17 strings contain only CRLF; a Swift Foundation 6.2 probe gives exactly 186 ranges, including 22 CRLF-only blank paragraph ranges and 11 two-space-only ranges, and consumes every string exactly.

Native loadText calls lineRangeForRange: at V7 0x7D5F8 / V6 0x7EE80, substringWithRange: at 0x7D624 / 0x7EEAC, and vector push at 0x7D644 / 0x7EECC. Cursor advances to range end and is compared to NSString.length only after the first extraction (V7 0x7D668–0x7D66C; V6 0x7EEF0–0x7EEF4). The next per-line createTextPtr is V7 0x7D768 / V6 0x7EFF0. Inference: the supplied 17 keys should generate 186 per-line Texture creation attempts in target iOS Foundation; this has not been captured on a device.

Important edge correction: a blank paragraph is returned as a CRLF-only substring, not an empty NSString. A truly empty localized string would still cause one initial range call/push because the loop compares cursor and length afterwards; the cursor remains zero and the loop terminates. The actual 17 plist values are nonempty.

## IntroductionText per-key scroll bounds — 2026-12-09

Each show(index) resets scroll offset +0x5C to 320 and step +0x60 to 1.0; the natural completion test uses current vector size N and strict offset < -21×(N+1), then latches +0x79 and commits isEnd/+0x7A on the next update. Using the source's per-key Foundation range counts, the expected line/texture count spans 5–19 per individual introduction. The longest is key8 (19 lines): threshold -420, 741 movement updates, 742 total calls including completion latch. The 186 total ranges belong to all 17 keys combined, not a single displayed introduction. See docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commit 8f3681095999c09db62d429526ad491700a35b51. The target-iOS 186 range count and per-key values remain inferred from Apple's NSString contract + Corelibs comparison rather than a live device capture.

## IntroductionText line extraction and scroll-cadence checkpoint — 2026-12-09

Apple's NSString contract includes line terminators in lineRangeForRange: and prefers CRLF as a single delimiter. Swift Foundation 6.2 enumeration of the actual 17-key Introduction.strings plist gives 186 ranges, 22 CRLF-only blank lines and 11 two-space-only lines; a nested pass over each outer substring returns exactly one inner range. Native loadText advances by range.location + range.length and compares cursor with NSString.length only after the first extraction. The target-iOS 186 count and Texture +0x34=1.0 per fragment remain inference (not device capture). Technical addresses/tables are in docs/STORY_INTRO_EVENT_ORDER_NOTES.md, commits 031275170e5d7a8620fd0c1e6ac2cb26fa3063dd and a3e98f8703b7c66a474e4363e5d29dd53b2b204b.

Each individual show(index) loads only that key. The natural scroll bound is strict offset < -21×(N+1); show resets offset=320 and step=1. For the longest key8 (N=19), 741 movement updates cross the boundary and one further update commits +0x7A/isEnd; shortest key36 (N=5) takes 447+1. These are native update calls, not elapsed seconds. Per-key table: technical note commit 8f3681095999c09db62d429526ad491700a35b51.

## Native YAS Animation playback-mode checkpoint — 2026-12-09

Both ARM slices agree. Animation::play(int) (V7 0x78538 / V6 0x79D9C) returns if state +0x08==0; otherwise it stores mode at +0x10, sets playing +0x0C=1, resets current frame +0x48 and elapsed ticks +0x4C to zero, and sets state +0x08=3. isPlayEnd (V7 0x785B4 / V6 0x79E18) returns true exactly for state +0x08==5. stop() only clears playing +0x0C and does not create terminal state5. toEndFrame() sets current frame to frameCount-1, mode0, elapsed0 and state5.

Animation::update() (V7 0x786E8 / V6 0x79F4C) requires playing +0x0C and visible +0x14, returns if state5, increments elapsed +0x4C once per call, compares with current frame duration at the 12-byte descriptor array +0x5C, and advances/reset ticks when duration is reached. At end of frame list: mode0 sets last frame and state5; mode1 hides (+0x14=0), resets frame index0 and sets state5; mode2 resets frame index0 and remains active (loop). Thus stage caller's play(1) is one-shot/hide-at-end, not loop. All 5,269 supplied YAS frame records have duration1, so a reached Animation::update advances one frame in this corpus. Technical evidence: docs/YAS_FORMAT_NOTES.md, commit af4d14db7247d5d70369e5e2bba77248bea73567.

Next: verify process-3 first-frame visibility. updateStageAnimation calls play(1) on reaching phase4, then unconditionally calls Animation::update at its tail in the same process-3 update. The stage renderer later calls Animation::draw; inspect whether draw reads +0x48 current frame directly and whether any pre-update draw exists. Keep possible frame-0 skip as Open until proven.

## Process-3 stage YAS receiver and first-frame checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `e8326715ffc9d631ab7c99e21941f3e9e0ff3732`.

**Confirmed in ARMv7 and ARMv6:** the Game constructor creates the stage YAS `Animation` at `Game +0x4514` (constructor call V7 `0x32764`, V6 `0x33834`). `updateStageAnimation` and `drawStageAnimation` both pass this same receiver to Animation methods. Update receiver computation is V7 `0x170C8–0x170CC`, V6 `0x17C70–0x17C74`; draw receiver computation is V7 `0x3E180–0x3E184`, V6 `0x3F480–0x3F484`. The draw call is V7 `0x3E188`, V6 `0x3F488`. The previous `Game +0xA614` draw-receiver statement was an address error and is explicitly withdrawn. `+0xA614` is separately accessed as a scalar in `updateSelectableBase` (V7 entry/load/store `0xE5A8/0xE5BC/0xE630`; V6 `0xEEF4/0xEF08/0xEF7C`); its higher-level name remains unknown.

Because `play(1)` is followed by `Animation::update()` in the same process-3 method call, the all-duration-1 supplied YAS corpus consumes frame 0 before the same callback's subsequent draw. `Animation::draw` reads current +0x48 directly. Thus clips with F>1 first draw frame index 1 and expose F−1 frames; an F=1 clip is hidden by the mode-1 terminal branch before its first draw. This is a static render-path conclusion, not a target-device capture. The existing six-process-3-update A890 terminal delay and process1/RunStartScript release path are also confirmed; details remain in the YAS note.

**Active:** pair the actual Story map/stage index selection with the exact YAS resource loaded by the process-3 path, then extract each selected clip's frame count and texture references. Keep map section index, Story stage index, and selector/mode distinct.

**Open:** target-device visual confirmation, exact global drawView frequency, and any resource selection path not represented in the reduced archive.


## Story stage → YAS filename mapping checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b5d547751fe2fb6382d384457cc1175f27bc3fe6`.

**Confirmed in ARMv6 and ARMv7:** Story `startStoryGame` stores zero to Game +0xA7E0 (V7 0x3A444; V6 0x3B68C). Process-4 `updateMapView` loads that field, multiplies it by four, selects the same-index pointer from a ten-entry static filename table, then calls `yas::Animation::open(filename)` and `loadTexture`. ARMv7 table base 0x103968; ARMv6 base 0x105968. The entries are stage01.yas through stage10.yas in order, so zero-based Story stage index 0 → stage01.yas, index 1 → stage02.yas, … index9 → stage10.yas. For Story selector0 the corresponding map.dat section is one-based stage index + 1 (sections1–10); this must not be generalized to Free Map/special selector paths.

**Active:** parse the actual ten stageNN.yas members from the supplied archive and record each clip's frame count and texture references. Use the already-confirmed all-duration-1 corpus fact to calculate visible-frame counts after the immediate process-3 update. Keep one-frame clips explicitly separate (they are hidden before the first draw).

**Open:** target-device visual capture and actual per-clip runtime reachability for the Story stages blocked by map.dat mode3/control7-or11. This filename mapping is static binary/data evidence, not proof that the synchronous Story loader successfully reaches all ten sections.


## Story stage01 YAS clip census — first per-stage checkpoint — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b888a50c6a87cd8e193f57c44d6dc434b5bb39bb`.

The exact ARM table maps Story stage index0 / map.dat section1 to `stage01.yas`. The English bundle member is 44,892 bytes, SHA-256 `60ee00a671dfd8f608f70730cda6740912457332b109500f5fe193aca166fb3d`. Its YAS header declares 119 frames, name table 64 bytes / 2 slots, texture table 25,280 bytes / 790 records, and frame data 19,516 bytes. The entire parser cursor ends exactly at file end `0xAF5C`.

Name slot0 is empty; slot1 is `stage01_01.png`. All 790 texture records use slot1, every record is referenced, and all 119 frames have duration1 and 39 ordered texture references each (4,641 total). Frame0 refs begin `[0, 1×38]`; frame1 begins `[2,3,4,5,6,0,1×33]`. With the native immediate process-3 update after play(1), the first rendered frame is index1; this stage can show at most 118 frames on that static path.

**Active:** parse stage02.yas (Story stage index1 / map.dat section2) and checkpoint its frame/texture census separately, then proceed one file at a time through stage10.yas.

**Open:** live device playback capture; Story stages whose map.dat sections hit the mode3/control7-or11 loader stall are not proven runtime reachable.


## Story stage02 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `7755ad9ca53fa3866abe3947dca5a651ae6c1d56`.

Story stage index1 / map.dat section2 maps to `stage02.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage02.yas`; size 59,244 bytes; SHA-256 `4f0df5ab810991a076d08d1710ada475d774ca0bb0cbcbd58f496cf3f1bef696`. Parser cursor ends exactly at `0xE76C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table33,920 bytes / 1,060 records; frame data25,228 bytes. Name slot0 empty, slot1 `stage02_01.png`; all texture records reference slot1. Each frame has duration1 and exactly51 refs (6,069 total); every record0..1059 is referenced. Frame0 ordered refs `[0,1×50]`; frame1 `[2,3,4,5,6,0,1×45]`. The immediate process-3 update consumes frame0, so first draw sees frame1 and this static path exposes118 frames.

**Active:** stage03.yas / Story index2 / map.dat section3. Continue one resource at a time and checkpoint each clip before proceeding.


## Story stage03 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b32e581b2ed07eaff68e75537f0bc18e7744fb3d`.

Story stage index2 / map.dat section3 selects `stage03.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage03.yas`; size42,500 bytes; SHA-256 `7cce8df5df0d459168df6cbc471056d607b9c1928e0baad969273e65f026cc33`. Parser cursor ends exactly at `0xA604`.

Header: 119 frames; name table64 bytes / 2 slots; texture table23,840 bytes / 745 records; frame data18,564 bytes. Name slot0 empty, slot1 `stage03_01.png`; all texture records reference slot1. Each frame has duration1 and exactly37 refs (4,403 total); all indices0..744 are used. Frame0 `[0,1×36]`; frame1 `[2,3,4,5,6,0,1×31]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** stage04.yas / Story index3 / map.dat section4. Continue one file at a time.


## Story stage04 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `53aafdb7e35b692b904643705209ef57a8d78dc1`.

Story stage index3 / map.dat section4 selects `stage04.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage04.yas`; size44,892 bytes; SHA-256 `e8bdc62b343818322097b4e9b5ae26235fbadd6838c957be6cc3312193777986`. Parser cursor ends exactly at `0xAF5C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table25,280 bytes / 790 records; frame data19,516 bytes. Name slot0 empty, slot1 `stage04_01.png`; all texture records reference slot1. Each frame has duration1 and exactly39 refs (4,641 total); every record0..789 is used. Frame0 `[0,1×38]`; frame1 `[2,3,4,5,6,0,1×33]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** compare stage04's complete ordered frame-reference stream and texture-record geometry with stage01 (same size/frame/ref counts). Do not infer identity from counts alone; if equivalence is confirmed, save that relation and then continue to stage05.


## Stage01 / stage04 YAS frame-topology comparison — 2026-12-09

Technical note: docs/YAS_FORMAT_NOTES.md, commit 55fd2e7111b3f61f54361c9375e84f9b9b8a97df.

Full record comparison confirms that stage01.yas and stage04.yas have identical 119-frame ordered reference streams: every corresponding frame has the same duration1 and exactly the same ordered 39 texture indices. All 790 record indices are referenced by both clips. This is stronger than matching counts; it is exact frame-reference topology equality.

The 790 32-byte texture records are not all identical: 330 differ and 460 are byte-identical. All record name-slot words +0..+3 match (slot1); bytes +24..+31 match in every record, including both unknown halfwords, three opaque bytes and modulation byte. Differences are confined to geometry fields within +4..+23: draw X/Y differ in 330 records; draw width240, draw height210; source X300, source Y210, source width240, source height210. +8/+10 are unchanged. Slot1 points to different external files: stage01_01.png vs stage04_01.png.

Confirmed: identical animation reference topology with stage-specific record geometry and resource name. Not inferred: same pixels, same appearance/theme, or file identity.

Active: stage05.yas / Story index4 / map.dat section5. Continue the per-file census and checkpoint each clip before proceeding.

## Story stage05 YAS clip census — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `f6cd430a1ccf7258436dadabe82da1d46cfc8b4f`.

Story stage index4 / map.dat section5 selects `stage05.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage05.yas`; size32,932 bytes; SHA-256 `98171629553e4fd7309288be6a1f1ea83cfc57d74157cfb4013c28e26fe0cfae`. Parser cursor ends exactly at `0x80A4`.

Header: 119 frames; name table64 bytes / 2 slots; texture table18,080 bytes / 565 records; frame data14,756 bytes. Name slot0 empty, slot1 `stage05_01.png`; all texture records reference slot1. Each frame has duration1 and exactly29 refs (3,451 total); every record0..564 is used. Frame0 `[0,1×28]`; frame1 `[2,3,4,5,6,0,1×23]`. First draw sees frame1, giving at most118 frames on the static process-3 path.

**Active:** stage06.yas / Story index5 / map.dat section6. Continue the static byte census, but record separately that section6 is in the native sequential Story mode3/control7-or11 non-advancing loader loop. Successful YAS parsing does not prove process4 is reached at runtime.


## Story stage06 YAS clip census — static file only, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `db30df11e4486664596e0395e6f618507513759a`.

Story stage index5 / map.dat section6 statically selects `stage06.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage06.yas`; size52,068 bytes; SHA-256 `49375a01ef94349a168316f24137f93602f351b495e398e827aca10f59ec5e28`. Parser cursor ends exactly at `0xCB64`.

Header: 119 frames; name table64 bytes / 2 slots; texture table29,600 bytes / 925 records; frame data22,372 bytes. Name slot0 empty, slot1 `stage06_01.png`; all texture records reference slot1. Each frame has duration1 and exactly45 refs (5,355 total); every record0..924 is used. Frame0 `[0,1×44]`; frame1 `[2,3,4,5,6,0,1×39]`.

**Runtime remains blocked:** map.dat section6 belongs to the twelve sequential Story sections whose native mode3/control7-or11 prefix loop does not advance. stage06.yas parsing is confirmed static resource metadata only; it does not prove process4/process3 or any visible playback is reached. If reached, first draw would use frame1 and expose at most118 frames.

**Active:** stage07.yas / Story index6 / map.dat section7. Continue the static file census separately from runtime reachability.


## Story stage07 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `6ca2fae0387d71b61150bf117cb58094ef359272`.

Story stage index6 / map.dat section7 statically selects `stage07.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage07.yas`; size52,068 bytes; SHA-256 `473102498cdd09f90c9ea6a1e6b841736c66b28b7d79807546964787317e9929`. Parser cursor ends exactly at `0xCB64`.

Header: 119 frames; name table64 bytes / 2 slots; texture table29,600 bytes / 925 records; frame data22,372 bytes. Name slot0 empty, slot1 `stage07_01.png`; all texture records reference slot1. Each frame has duration1 and exactly45 refs (5,355 total); every record0..924 is used. Frame0 `[0,1×44]`; frame1 `[2,3,4,5,6,0,1×39]`.

**Runtime remains blocked:** map.dat section7 is in the native mode3/control7-or11 non-advancing sequential Story prefix loop. stage07.yas is parsed static metadata; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage08.yas / Story index7 / map.dat section8. Continue the static file census separately from runtime reachability.


## Story stage08 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b7b5c496fdf58129432b28bd3ce0b46992104d4b`.

Story stage index7 / map.dat section8 statically selects `stage08.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage08.yas`; size44,892 bytes; SHA-256 `e475609cd0ac1f0a1bd9349308626ed172220df1feb2f23270d692950f5f0e4d`. Parser cursor ends exactly at `0xAF5C`.

Header: 119 frames; name table64 bytes / 2 slots; texture table25,280 bytes / 790 records; frame data19,516 bytes. Name slot0 empty, slot1 `stage08_01.png`; all texture records reference slot1. Each frame has duration1 and exactly39 refs (4,641 total); every record0..789 is used. Frame0 `[0,1×38]`; frame1 `[2,3,4,5,6,0,1×33]`.

**Runtime remains blocked:** map.dat section8 is within the native mode3/control7-or11 non-advancing sequential Story prefix loop. This is static YAS file metadata only; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage09.yas / Story index8 / map.dat section9. Continue the static file census separately from runtime reachability.


## Story stage09 YAS clip census — static file, runtime blocked — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `ecb9120014c8e1086f47796dc9a6efe346064e11`.

Story stage index8 / map.dat section9 statically selects `stage09.yas`. Archive member: `Hills and Rivers Remain/Payload/国破れて山河.app/English.lproj/stage09.yas`; size56,852 bytes; SHA-256 `3af20649b851cffbdeec88f8517440e541ae273af9d567a1b1018c7844cc89f3`. Parser cursor ends exactly at `0xDE14`.

Header: 119 frames; name table64 bytes / 2 slots; texture table32,480 bytes / 1,015 records; frame data24,276 bytes. Name slot0 empty, slot1 `stage09_01.png`; all texture records reference slot1. Each frame has duration1 and exactly49 refs (5,831 total); every record0..1014 is used. Frame0 `[0,1×48]`; frame1 `[2,3,4,5,6,0,1×43]`.

**Runtime remains blocked:** map.dat section9 is within the native mode3/control7-or11 non-advancing sequential Story prefix loop. This is static resource metadata only; process4/process3 execution or a visible animation is not established. If reached, first draw would see frame1 and expose at most118 frames.

**Active:** stage10.yas / Story index9 / map.dat section10. This is the final Story stage; its result transition goes to process21/Congraturation rather than incrementing to another Story section.


## Complete Story stage01–stage10 YAS census — 2026-12-09

All ten names in the native Story YAS pointer table have now been matched to archive members and parsed with the repository's bounded YAS layout (32-byte header, name slots, 32-byte texture records, variable per-frame reference lists). Every parser cursor reached its exact declared file end; all frame texture indices are in bounds; all texture records in each file are referenced; all 1,190 frame descriptors have duration1.

| Story index | map.dat section | YAS file | Size (bytes) | Frames | Texture records | Refs/frame | Total refs | Name slot1 |
|---:|---:|---|---:|---:|---:|---:|---:|---|
| 0 | 1 | stage01.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage01_01.png |
| 1 | 2 | stage02.yas | 59,244 | 119 | 1,060 | 51 | 6,069 | stage02_01.png |
| 2 | 3 | stage03.yas | 42,500 | 119 | 745 | 37 | 4,403 | stage03_01.png |
| 3 | 4 | stage04.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage04_01.png |
| 4 | 5 | stage05.yas | 32,932 | 119 | 565 | 29 | 3,451 | stage05_01.png |
| 5 | 6 | stage06.yas | 52,068 | 119 | 925 | 45 | 5,355 | stage06_01.png |
| 6 | 7 | stage07.yas | 52,068 | 119 | 925 | 45 | 5,355 | stage07_01.png |
| 7 | 8 | stage08.yas | 44,892 | 119 | 790 | 39 | 4,641 | stage08_01.png |
| 8 | 9 | stage09.yas | 56,852 | 119 | 1,015 | 49 | 5,831 | stage09_01.png |
| 9 | 10 | stage10.yas | 66,132 | 119 | 1,186 | 57 | 6,783 | stage10_01.png |
| **Total** | **1–10** | **10 files** | **496,472** | **1,190** | **8,791** | — | **51,170** | — |

The ten individual file SHA-256 values, parser section boundaries, first-frame reference lists and exact member paths are recorded in docs/YAS_FORMAT_NOTES.md. This table is the native filename-table order (zero-based Game +0xA7E0); section numbers are one-based map.dat positions.

**Runtime reachability is separate:** the native sequential Story map loader still stalls for map.dat sections6–9 (zero-based stage indices5–8) in its mode3/control7-or11 prefix loop. Thus stage06.yas–stage09.yas are confirmed valid static archive resources, but the normal sequential Story flow is not proven to reach their process-4/process-3 animation. Stages0–4 and final stage9 (stage10.yas) are outside that specific stall; this is static path/data analysis, not a live playthrough.

The process-3 animation uses one Animation object at Game +0x4514 for update and draw in both ARM slices. All supplied frame durations are1; stage path calls play(1) then update before draw. Therefore every 119-frame Story clip has the same upper-bound render result on that path: first draw frame1, then indices1..118 (118 frames); frame0 is consumed before draw. This remains a static rendering consequence, not a device capture.

**Active follow-up:** compare full ordered frame-reference streams and the texture-record geometry between stage clips. Stage01 and stage04 are already confirmed to have identical frame-reference topology but 330/790 geometric record differences. Do not generalize that relation to the other clips solely from matching frame/ref counts.


## Complete Story YAS frame-reference topology comparison — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `3f2b997144d59539f248477998b575df928356f3`.

Canonical topology comparison used every frame's signed duration byte, u32 reference count, and complete ordered u32 texture-index list. Exactly one multi-file equivalence class exists: stage01.yas, stage04.yas and stage08.yas share the same 119-frame ordered reference stream (39 refs/frame), canonical topology SHA-256 `eae9d5879daaff8b0ca377011fe5748c6d10826423b68f77a017ffbcfe6a86f9`. The other seven files all have unique topology hashes; the exact per-file hashes are recorded in the technical note.

Important negative result: stage06 and stage07 both have45 references in every frame, but they do **not** share the same frame topology. 72/119 frames differ and 719 individual reference positions differ; only47 frames match. Their texture tables each contain925 records, with419 byte-identical corresponding records and506 different. Name-slot index matches for all; differences include draw/source geometry, +8 unknown field on172 records, and modulation byte +31 on156. Details and mismatch frame ranges are in docs/YAS_FORMAT_NOTES.md.

For the stage01/04/08 topology family, all three pairwise comparisons show330 differing texture records (indices within the range35..684), while all 119 ordered frame-reference lists match exactly. More precise changed-index-set and three-way field comparisons are the next task. This relation proves same frame-reference topology, not same image pixels, visible theme, or file identity.

**Active:** compare the exact set of 330 changed texture-record indices across stage01/04/08, and field-by-field whether each geometry record follows the same transform/selection relation in all three. Keep source geometry fields numeric; do not infer a stage theme from matching topology.


## Stage01 / stage04 / stage08 exact shared geometry-index set — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `e6e46cf75b6b09deb9aa4efb8619c9ba1581efce`.

The identical-topology trio has the **same exact set of 330 changed texture-record indices** in every pairwise comparison; the other460/790 records are byte-identical across all three. At each changed index, all three full records are pairwise distinct. The changed-index set spans35..684 and its ascending-u32-LE SHA-256 is `2befaae527b9386177d56a29a280fe73d88e57e3b8c832533b8b4cb6bcef20eb`.

Three-way field summary across all790 indices:
- name slot +0, unknown +8/+10, unknown +24/+26, opaque +28..+30 and modulation +31 are unchanged across all three;
- draw X/Y (+4/+6) differ at all330 changed indices, and all three stage values are pairwise distinct at each one;
- draw width/height (+12/+14), source X/Y (+16/+18), and signed source width/height (+20/+22) have the exact three-way difference counts recorded in the technical note; some indices reuse a value between two stages and others have three distinct values.
All fields remain numeric signed/unsigned as parsed. No translation/scale/atlas transform formula is yet asserted.

**Active:** compare the actual signed coordinate/size values at the common330 indices across all three variants; test candidate relations using exact integer arithmetic, and record negative results as well. Keep source-width/height signs intact because they control flip behavior.


## Stage01 / stage04 / stage08 numeric texture geometry relations — 2026-12-09

Technical note: `docs/YAS_FORMAT_NOTES.md`, commit `b159e6c4d5bbc0cf30de01c4f7743dc0270b57eb`.

For the shared 330 record indices:
- all three clips have `draw_width(+12) == signed_source_width(+20)` and `draw_height(+14) == signed_source_height(+22)`; all these source sizes are positive;
- `draw_y(+6) - source_y(+18)` is constant over all330 records per file: -51 (stage01), -45 (stage04), -46 (stage08);
- `draw_x - source_x` is not constant: 9 distinct values in stage01, 9 in stage04, 8 in stage08. A single global affine relation does not fit the x/y/size mappings across all changed indices;
- between stage variants, draw-size deltas equal corresponding source-size deltas at all330 indices, but draw-coordinate deltas never equal source-coordinate deltas at the same indices.

The unchanged 460 texture records are byte-identical across the three files and contain all observed negative source-size flip records and draw/source size exceptions: 20 negative widths, 20 negative heights; 30 width-equality exceptions and38 height-equality exceptions. Exact common index sets are enumerated in the YAS note. The changed330 have no negative source-size entries.

**Active:** verify how Animation::draw consumes draw X/Y/size and signed source rect/flip fields in ARMv6/ARMv7. Trace from YAS record lookup through coordinate conversion/vertex/UV setup to the texture draw call. Use raw instructions; do not infer coordinate system or pivot from values alone.
