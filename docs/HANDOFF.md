# Current handoff

Last updated: 2026-12-09

## Mandatory start

Read `docs/WORKING_RULES.md`, then this file and `docs/RESEARCH_STATUS.md`. Check `main` and resume at the next bounded action below. Do not repeat completed Story flow, EventCheck, timer, spatial, EventFlag, or Script suspend analyses without contradictory new evidence.

## Latest verified checkpoint

- Technical lookup finding committed in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`: commit `345e64251957ba1c5aa9018d201617f81abb71b8`.
- Research status update: commit `43e32be30a783f33eb428691a16d328790a928e8`.
- Verify current `main` after this handoff update and then continue automatically.

## Confirmed IntroductionText flow

- `IntroductionText::show(int)` passes its integer unchanged to `loadText(int)`: ARMv7 0x7D864–0x7D8C8; ARMv6 show begins 0x7F0EC and calls the matching loadText at the function tail.
- `loadText(int)` entries in the retained disassembly: ARMv7 0x7D4C4; ARMv6 0x7ED4C.
- The call chain uses `NSString stringWithFormat:` with `%d`, then `NSBundle mainBundle`, then `localizedStringForKey:value:table:`.
- The table argument is the constant `Introduction`; the key is the decimal representation of the unchanged integer.
- The `value:` constant resolves to `kEntryState` in both slices. The earlier claim that this fallback is a single space is explicitly withdrawn. Literal/object addresses and strings are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.
- The supplied `English.lproj/Introduction.strings` binary plist has 17 numeric keys: 0–9, 29–34, 36. SHA-256 `4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183`. Do not infer stage names from numeric coincidence.
- Keep this separate from StoryTxt00/StoryTxt01 and from HeadSelecting uses elsewhere.

## Next bounded task — text layout mode, line drawing and GL texture state

The helper's backing-store path is now documented in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`:
- `createTextPtr(line,16,1,rgb)` constructs a 72-byte Texture and calls `Texture::createText`; 16 reaches `UIFont.systemFontOfSize:` (ARMv7 0xBA30; ARMv6 0xC35C).
- It measures through `NSString sizeWithFont:` (ARMv7 0xBA44; ARMv6 0xC370), calculates logical width/height, then rounds the axes separately to 32/64/128/256/512/1024.
- It allocates a zeroed RGBA byte vector of width×height×4 and creates a DeviceRGB 8-bit CGContext with row stride width×4.
- It calls `glTexImage2D` as RGBA/UNSIGNED_BYTE; output logical dimensions are written separately from the power-of-two GL allocation size. Full paired addresses are in the Story note.

Now finish the parts between bitmap context creation and upload:
1. Identify the Objective-C selector calls in the per-character/line-wrap loops; establish whether it uses drawAtPoint:withFont:, constrained measurements, line spacing, or truncation.
2. Trace how numeric mode 1 affects the computed x/y positions compared with mode 2. Keep the mode numeric until the actual positioning effect is proved; preserve both call paths.
3. Trace the RGB argument's source, channel conversion/clamping, alpha, and color-space values.
4. Inspect the texture parameter setup after `glGenTextures`/`glBindTexture` and before/after `glTexImage2D`; determine min/mag filter, wrap mode, and error/empty-texture fallback.
5. Verify the logical vs allocated dimensions stored in `ipl::Texture` (+0x2C/+0x30/+0x34/+0x38 etc.) and how draw callers use them.

Then proceed to `IntroductionText::update/isEnd/draw/drawText/drawGradationBoard`, including skip/scroll state, text vector ownership and draw order. Do not stop after a commit.

## Source evidence available locally

- ARMv7 disassembly: `/mnt/data/hrr_armv7.dis`
- ARMv6 disassembly: `/mnt/data/hrr_armv6.dis`
- Original executable: `/mnt/data/hrr_extract/Hills and Rivers Remain/Payload/#U56fd#U7834#U308c#U3066#U5c71#U6cb3.app/#U56fd#U7834#U308c#U3066#U5c71#U6cb3`
- Introduction plist: `/mnt/data/story_intro_audit/Introduction.strings`
- Main technical note: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`

## Relevant existing flow

The non-final Story transition is already documented: Result completion → GameStart(false) → synchronous map/event load → type-0 immediate reservation and type-1 pending +0x118 → GameSceneInit/process0/IntroductionText → process2 → process4 → process3 stage YAS → process1/RunStartScript release. The immediate type-0 wait blocks IntroductionText updates until Script drains. Do not repeat this flow unless a new contradiction appears.

## Open blocker kept separate

The sequential Story loader still stalls for map.dat sections 6–9 (mode3/control7 or11). Preserve the bounds-checked validation error; do not silently patch the parser. This does not block the current IntroductionText resource/render analysis.

## Checkpoint discipline

At the first new independently confirmed fact: update the relevant technical note, this handoff, and `docs/RESEARCH_STATUS.md`; commit; verify exact SHA and `main`; immediately continue to the next fact. Clearly separate Confirmed / Inferred / Open. Research percentage measures documented research only, not playability.


## Latest checkpoint — IntroductionText line extraction

- Technical note commit: 9d6a93b4596296f55ef0996396def376eae8deec (docs/STORY_INTRO_EVENT_ORDER_NOTES.md).
- Status commit: 0f05cecb8fea8f702c4bfff2c552824d4c2783af (docs/RESEARCH_STATUS.md).
- Confirmed in both ARM slices: localized NSString is walked using lineRangeForRange: with a zero-length range at the current cursor; each returned range is extracted with substringWithRange:, copied/autoreleased, and appended to a temporary vector<NSString*>. Cursor advances by range location + range length and is compared with source string length. Exact PCs are in the Story note.
- Per-line createTextPtr calls: ARMv7 0x7D768 / ARMv6 0x7EFF0. Wrapper entries: ARMv7 0x7DBBC / ARMv6 0x7F44C. Next resolve actual createText parameters and texture storage/lifetime before drawing/update analysis.


## Latest confirmed fact — old IntroductionText textures are released before replacement

Technical note: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`; fact commit `a5e778f9dab0d04073b99a5ac882210cf6d2861d`.

In both ARM slices, after Foundation line extraction and before the first `createTextPtr`, `IntroductionText::loadText` destroys the existing `boost::shared_ptr<ipl::Texture>` elements in the member vector at +0x04, resets its end pointer to the begin pointer, then resizes to the new line count.

- ARMv7: `_Destroy` 0x7D67C–0x7D690; end=begin 0x7D6B8–0x7D6C0; resize 0x7D6C4–0x7D6F0; first `createTextPtr` call 0x7D768.
- ARMv6: `_Destroy` 0x7EF04–0x7EF18; end=begin 0x7EF40–0x7EF48; resize 0x7EF4C–0x7EF78; first `createTextPtr` call 0x7EFF0.

This proves each previous shared_ptr element releases its ownership before the new per-line set is created. Actual Texture deletion at that point still depends on whether another shared owner exists. Vector capacity reuse is not yet established.

**Next:** trace `ipl::createTextPtr` into `ipl::Texture::createText`; establish the semantics of the `16`, `4`, and `Rgb` arguments from the callee/font helper in both slices. Then continue the cleanup/allocation and update/draw analysis.

## Latest checkpoint — IntroductionText system font and per-line Texture construction

Technical note commit: `4317c0ae510ada48ec4ccee6cbadba035bc689fd`; status commit: `8d691a7d38790e94f64ac7f9bd9a1536fa6e4a40`.

Correction: the line-extraction call table previously listed `substringWithRange:` as a second `lineRangeForRange:` address. Correct: lineRange ARMv7 0x7D5F8 / ARMv6 0x7EE80; substring ARMv7 0x7D624 / ARMv6 0x7EEAC. There is one lineRange call site reused by the loop.

`loadText` calls `createTextPtr(line,16,1,rgb)`. The 16 becomes UIFont.systemFontOfSize(16). Existing shared texture slots are destroyed/released before the vector is resized and repopulated. Mode 1's meaning is not yet established. Exact per-call addresses and evidence are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.


## Latest checkpoint — IntroductionText RGBA rasterization

- Technical note commit: `bbba853dd623b765a02da255bc47124b557177c2` (`docs/STORY_INTRO_EVENT_ORDER_NOTES.md`).
- Research status commit: `68276fc6ef135fb826a96be2ed25d8eea4587406` (`docs/RESEARCH_STATUS.md`).
- Confirmed in both slices: `createTextTexture` uses independent width/height buckets 32/64/128/256/512/1024, zero-fills width×height×4 bytes, creates an 8-bit DeviceRGB bitmap context with row stride width×4, then uploads GL_RGBA/GL_UNSIGNED_BYTE using glTexImage2D. Logical dimensions are returned separately from allocated bucket dimensions. Exact ARMv7/ARMv6 PCs are in the technical note.
- Open: mode1/2 positioning, text drawing/wrapping selectors, RGB/alpha, GL min/mag filters and wrap state, then IntroductionText update/draw cadence.