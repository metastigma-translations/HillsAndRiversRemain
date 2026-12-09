# Session entry point

This file is retained for compatibility with older sessions. The canonical project workflow and current next action are:

1. Read `docs/WORKING_RULES.md`.
2. Read `docs/RESEARCH_STATUS.md`.
3. Read `docs/HANDOFF.md` and resume at its single next bounded task.
4. Check the current `main` HEAD; do not restart already completed analyses.
5. Apply the mandatory loop: first confirmed fact → technical note + status + handoff → commit → verify → continue.

## Canonical project records

- Mandatory rules: `docs/WORKING_RULES.md`
- Current research status and research-only estimate: `docs/RESEARCH_STATUS.md`
- Single next action: `docs/HANDOFF.md`
- Detailed status: `docs/PROJECT_STATUS.md`
- Roadmap: `docs/ROADMAP.md`

Do not treat this compatibility file as a second independent task list. When its contents conflict with `docs/HANDOFF.md`, the current canonical handoff wins.

## Current task snapshot — IntroductionText

The active bounded work is the final `IntroductionText` text-raster geometry audit (NSString measured dimensions → logical Texture dimensions → draw placement). The whole-binary sampler audit is complete and recorded in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`; do not repeat it. The canonical next action is in `docs/HANDOFF.md`.

Already confirmed in both ARM slices:
- `IntroductionText::show(int)` forwards the integer unchanged to `loadText(int)`.
- `loadText(int)` formats the lookup key with `%d`.
- `NSBundle mainBundle` is used.
- The localization table is `Introduction`.
- The `value:` fallback constant resolves to `kEntryState`; the former single-space claim has been withdrawn.
- The supplied `English.lproj/Introduction.strings` binary plist has 17 numeric keys: 0–9, 29–34 and 36.

Next: trace line splitting, measurement, font choice, per-line text texture creation, vector ownership/cleanup, then `update/isEnd/draw`. Preserve the exact bytes/addresses and keep Confirmed / Inferred / Open separate.

## Original source material

The original archive is already present in the project Library and was materialized for analysis. Do not ask the user to upload it again. The local extracted paths and both disassemblies are listed in `docs/HANDOFF.md`.

## Separate unresolved blocker

The sequential Story loader mode-3/control-7-or-11 non-advancing loop in map.dat sections 6–9 remains unresolved. Preserve the bounds-checked error and do not silently patch around it. It is not the current IntroductionText task.
