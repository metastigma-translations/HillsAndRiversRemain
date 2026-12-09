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

## Next bounded task — continue inside loadText after localized lookup

Trace the returned NSString, instruction by instruction, through the remainder of `IntroductionText::loadText(int)`:
1. Resolve the actual Objective-C selectors and arguments after the localized lookup; distinguish string splitting from measurement calls.
2. Establish the exact line delimiter, line-vector construction/iteration, substring/range boundaries, and all empty/invalid/bounds paths.
3. Identify the selected font and size, the per-line width/height calculations, and the exact `ipl::createTextPtr` calls/arguments.
4. Establish where each text texture is stored, vector resize/indexing behavior, ordering, and cleanup/lifetime rules.
5. Cross-check both ARM slices and the actual plist values. Preserve raw key/value strings; do not infer meaning from numeric key alone.

Useful ARMv7 path starts immediately after localized lookup:
- return from lookup at 0x7D574;
- Objective-C string/measurement/splitting path continues through 0x7D5F8–0x7D66C;
- line texture creation uses `ipl::createTextPtr` at 0x7D768;
- per-line loop and vector storage continue through 0x7D7D8;
- function cleanup/return at 0x7D7F4–0x7D81C.
ARMv6 matching function starts at 0x7ED4C; corresponding code is offset differently. Do not copy ARMv7 PCs to ARMv6; calculate and record the actual paired addresses from `/mnt/data/hrr_armv6.dis`.

After this subtask, continue `IntroductionText::update/isEnd/draw/drawText/drawGradationBoard`, including skip/scroll state and draw order. Do not stop after a documentation commit.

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
