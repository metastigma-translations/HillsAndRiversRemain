# Session entry point

> # **!!! ABSOLUTE PRIORITY — A WORKING, RUNNABLE GAME FOR HANDS-ON TESTING AND BUG FIXES !!!**
>
> **PRIORITY #1: IMPLEMENT AND RUN THE GAME.** The immediate deliverable is a playable application that launches, accepts gameplay input, updates real game state, renders the result, and can be repeatedly tested and corrected.
>
> **RESEARCH IS SUPPORT WORK — NEVER THE GOAL.** Reverse engineering and further research are allowed only to unblock a specific implementation task that lacks confirmed data. Reuse existing confirmed evidence first, inspect only the missing behavior, then return directly to implementation.
>
> **DOCUMENTATION, CI, BUILD AUDITS, AND RESEARCH PERCENTAGES MUST NOT REPLACE GAMEPLAY PROGRESS.** A passing test suite, a map-viewer shell, or a higher research percentage is NOT a playable-game milestone.
>
> **THIS RULE OVERRIDES ANY OLDER RESEARCH-FIRST WORDING. Every task must be judged by whether it moves us toward a working game that can be play-tested and fixed.**
>

> # **!!! PLATFORM PRIORITY — WINDOWS FIRST, ANDROID SECOND, LINUX THIRD !!!**
>
> **1. WINDOWS — PRIMARY TARGET AND FIRST PLAYABLE RELEASE.**
> **Windows x86 (32-bit) is the mandatory baseline; Windows x64 (64-bit) is also a required build target.**
> **2. ANDROID — SECOND TARGET. IT MUST NOT BE DROPPED OR SKIPPED.**
> **ANDROID BASELINE: Android 5.0 / API 21 minimum; `armeabi-v7a` (ARMv7 32-bit) + `arm64-v8a` (ARM64) both required; current SDL3 toolchain: SDK 36+ / NDK r28c+. ARMv6 Android devices are not supported.**
> **3. LINUX — THIRD TARGET. START AFTER ANDROID.**
>
> **macOS IS NOT A PROJECT TARGET. DO NOT ADD macOS PORT OR CI WORK.**


This file is retained for compatibility with older sessions. The canonical project workflow and current next action are:

1. Read `docs/WORKING_RULES.md`.
2. Read `docs/RESEARCH_STATUS.md`.
3. Read `docs/HANDOFF.md` and resume at its single next bounded task.
4. Check both the current `main` HEAD and the active PR-branch HEAD. Keep implementation changes on `implementation/battlefunc-movement-pass`; do not edit, merge or rebase `main` unless explicitly directed.
5. Apply the implementation-first loop: smallest gameplay gap → connected runtime behavior → regression tests → Windows x86/x64 verification → handoff → continue. Research only when a specific implementation gap is blocked by missing native evidence.

## Canonical project records

- Mandatory rules: `docs/WORKING_RULES.md`
- Current research status and research-only estimate: `docs/RESEARCH_STATUS.md`
- Single next action: `docs/HANDOFF.md`
- Detailed status: `docs/PROJECT_STATUS.md`
- Roadmap: `docs/ROADMAP.md`
- Android OS/ABI target: `docs/ANDROID_PLATFORM_TARGET.md`

Do not treat this compatibility file as a second independent task list. When its contents conflict with `docs/HANDOFF.md`, the current canonical handoff wins.

## Historical checkpoint — IntroductionText (completed)

The `IntroductionText` text-raster geometry audit (NSString measured dimensions → logical Texture dimensions → draw placement) is a completed historical workstream recorded in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`; do not repeat it. The canonical current next action is in `docs/HANDOFF.md`.

Already confirmed in both ARM slices:
- `IntroductionText::show(int)` forwards the integer unchanged to `loadText(int)`.
- `loadText(int)` formats the lookup key with `%d`.
- `NSBundle mainBundle` is used.
- The localization table is `Introduction`.
- The `value:` fallback constant resolves to `kEntryState`; the former single-space claim has been withdrawn.
- The supplied `English.lproj/Introduction.strings` binary plist has 17 numeric keys: 0–9, 29–34 and 36.

This workstream is complete and retained in `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`. It is not the active task; resume only from the implementation-first `docs/HANDOFF.md`.

## Historical checkpoint — STATE_DATA cursor-relative adapter — 2026-12-10

`StateDataRuntime` is integrated into the SetBaseUser continuation. The lossless suspend adapter retains each 40-word record and supports atomic restore/export of the four-state 160-word block at the caller's current cursor. CI #1407 passed both Python and native jobs for main SHA `f343826a773899dc03fa0240d0f6bd7cc8171433`.

The portable repository still has no production outer suspend-vector owner or `Scene::Game::suspendLoad` implementation. The cursor-relative STATE_DATA adapter remains an implemented component boundary, but it is not the active workstream. The current active blocker is the missing production Game/Scene host, outer-suspend blob/load owner and resume dispatcher; see section 11 of `docs/GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md` and the single next action in `docs/HANDOFF.md`. Do not fabricate a parser or global offset.

## Original source material

The original archive is already present in the project Library and was materialized for analysis. Do not ask the user to upload it again. The local extracted paths and both disassemblies are listed in `docs/HANDOFF.md`.

## Historical open data/parser issue — not the active workstream

The sequential Story loader mode-3/control-7-or-11 non-advancing loop in map.dat sections 6–9 remains an unresolved separate issue. Preserve the bounds-checked error and do not silently patch around it. The canonical current action remains the production resume/host boundary in `docs/HANDOFF.md`.
