# Current handoff

Last updated: 2026-12-09

## Mandatory start

Read `docs/WORKING_RULES.md` before analysis. Then read this file and `docs/RESEARCH_STATUS.md`. Check the current `main` HEAD and resume from the next bounded action below. The detailed project state remains in `docs/PROJECT_STATUS.md` and `docs/ROADMAP.md`.

## Last verified checkpoint before this handoff

- Main was verified at `33c844f6b8d3389d8d52fc89e9aa3f0e763bb51d` (`Add concise research status and research-only progress estimate`).
- The Story introduction/event-order note was authored by the assistant in commit `6569d48d79fe79aaa91183c23a74e3f5f9235abe` (`Document Story introduction and event scheduling path`). Those are assistant-produced findings and must be treated as prior research to verify, not as user-provided evidence.
- The Story note already records the non-final Result → GameStart/LoadMapData → LoadMapEvent → GameSceneInit/IntroductionText path, the type-0 wait that blocks IntroductionText updates, the process 2 → 4 → 3 map/YAS sequence, and the process-3 completion call to RunStartScript that releases the pending type-1 slot. ARMv6/ARMv7 addresses and data census are in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.
- The Story note currently proves `IntroductionText::show(int)` passes its integer argument unchanged to `loadText(int)`: ARMv7 0x7D864–0x7D8C8; ARMv6 show begins at 0x7F0EC and calls the matching loadText at the end of the function.
- `IntroductionText::loadText(int)` entries in the retained disassembly: ARMv7 0x7D4C4; ARMv6 0x7ED4C. The ARM disassembly contains a call using selector `localizedStringForKey:value:table:`; the selector appears in the binary's Objective-C selector references. Fully resolve its three arguments and subsequent text processing below before editing the technical conclusion.
- The actual supplied `English.lproj/Introduction.strings` is a binary plist with 17 numeric string keys: 0–9, 29–34, 36. SHA-256: `4075e3af1c25e5ea55a077f3ce76478880b351548b7164fd4d38a354695dc183`. This was read from the already-materialized copy of the user's original archive; do not request another upload.
- Prior speculation that a missing `HeadSelecting.strings` was required for Introduction is withdrawn. Do not revive it. The active lookup path must be resolved from the actual loadText call and its arguments.

## Next bounded task — IntroductionText resource and text/render path

Finish the `IntroductionText::loadText(int)` analysis, in this order:

1. Independently resolve the ARMv7 Objective-C call arguments at the `localizedStringForKey:value:table:` call and match them to the static string/CFString objects. Confirm whether the key is generated as decimal text from the integer argument, whether the fallback is a single space, and whether the table name is exactly `Introduction`. Cross-check the corresponding ARMv6 call and constants. Preserve the exact instruction addresses, pointer targets, and literal bytes.
2. Follow the returned NSString through the remaining loadText code: line-break splitting, per-line measurement, font choice, texture/text creation, array ownership, and all relevant bounds/error branches. Do not infer behavior from selector names alone; use the actual arguments and consumers.
3. Trace IntroductionText::update/isEnd and draw/drawText/drawGradationBoard enough to establish the text's update cadence, scroll/skip behavior, texture draw order, and any resource lifetime constraints. Distinguish update passes from wall-clock time.
4. Cross-check all actual keys and values in `Introduction.strings`; do not map numeric keys to stage names by coincidence. Keep it separate from StoryTxt00/StoryTxt01 and from HeadSelecting uses elsewhere in the executable.
5. The first independently confirmed fact must be saved immediately in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`, then update this file and `docs/RESEARCH_STATUS.md`, commit, verify main, and continue the next substep without waiting.

## Evidence already present

- ARMv7 disassembly: `/mnt/data/hrr_armv7.dis`; ARMv6: `/mnt/data/hrr_armv6.dis`.
- Original archive extracted for analysis under `/mnt/data/hrr_extract/Hills and Rivers Remain/Payload/`.
- Isolated plist audit copy: `/mnt/data/story_intro_audit/Introduction.strings`.
- Existing Story flow and event facts: `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.
- Related Script/event behavior: `docs/MAP_EVENT_NOTES.md`, `docs/SCRIPT_SUSPEND_RESTORE_NOTES.md`.

## Constraints and known blockers

- Keep Confirmed / Inferred / Open explicit. Do not present this static trace as a live playthrough or screen capture.
- Do not reopen completed timer, spatial, EventFlag, or Script suspend-cursor work without contradictory binary/data evidence.
- The sequential Story loader mode-3/control-7-or-11 non-advancing loop remains unresolved and separate. Preserve the bounds-checked validation error; do not silently patch it.
- Continue the mandatory cycle in `docs/WORKING_RULES.md`: first confirmed fact → technical note + research status + handoff → commit → verify exact SHA/main → continue.
