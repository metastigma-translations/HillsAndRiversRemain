# Mandatory implementation-first workflow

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


This file is mandatory for every implementation and resumed session in this repository.

## Mandatory implementation loop

> **Find the smallest gameplay gap → implement connected runtime behavior → add/extend regression tests → verify Windows x86 and x64 → update the handoff → continue toward a testable game.**

1. Resume from the existing active PR branch `implementation/battlefunc-movement-pass` and the next concrete gameplay action in `docs/HANDOFF.md`. Do not switch to or modify `main`, merge, or rebase unless the owner explicitly directs it.
2. Choose work by its direct contribution to a runnable, playable application: real input, state changes, movement, battles, AI turns, rendering, resource loading, saving/loading, or test/debug affordances.
3. Prefer implementation over investigation. Reuse confirmed native behavior and existing code first; do not reopen research or expand documentation merely because it is available.
4. Reverse-engineer the original binary only when one specific implementation step is blocked by missing or ambiguous behavior. Investigate only that blocker, record the minimum useful result, and return directly to implementation. Research is never an independent deliverable.
5. Add regression coverage for new runtime behavior and verify the actual Windows application/build path. Windows Win32/x86 and x64 are both mandatory. A passing test suite or map viewer shell is not, by itself, a playable-game milestone.
6. A commit is a checkpoint, not a reason to stop or change tasks. Verify the active branch commit and relevant CI, then continue the next smallest gameplay implementation step when the current one is sound.
7. Update `docs/HANDOFF.md` when the active implementation state or next action changes. Update research notes and `docs/RESEARCH_STATUS.md` only when a concrete implementation blocker required new research; do not maintain research percentages as a substitute for game progress.
8. Keep confirmed behavior, implementation assumptions, and unresolved runtime ownership distinct. Never silently invent native behavior to bypass a blocker; use a clearly labelled temporary/test-only fallback only when it helps produce a runnable build and can be replaced.

## Scope guard — explicit owner direction controls

- `docs/HANDOFF.md` selects exactly one active workstream. Follow that workstream; do not create parallel task queues.
- **Current owner direction (reaffirmed 2026-12-31): priority #1 is a working, runnable game for hands-on testing and bug fixes.** This supersedes the earlier 2026-12-17 reverse-engineering-first direction.
- Reverse-engineer the original binary only when a specific implementation step is blocked by missing or ambiguous native behavior. Reuse existing confirmed ARMv6/ARMv7 notes first; inspect only the smallest missing caller/data path, then return to implementation immediately.
- Do not replace gameplay implementation with standalone reverse-engineering, documentation expansion, CI housekeeping, status reporting, or platform/build detours. Renderer and platform work are in scope only when they directly move the playable application forward.
- The active deliverable is working runtime behavior connected to a launchable application: game state, gameplay/update flow, input, rendering and real resource loading. A green test suite or a map preview alone is not playable-port completion.
- **PLATFORM ORDER IS FIXED BY THE OWNER: WINDOWS FIRST (Win32/x86 32-bit BASELINE + x64 64-bit BUILD), ANDROID SECOND, LINUX THIRD. macOS IS NOT A TARGET.** Implement and verify the first playable Windows application with both Win32/x86 and x64 builds; x86 is a required baseline, not an optional compatibility build. Only after the Windows playable milestone, port the same game core to Android; Linux follows Android. Both MSVC architectures must be built and tested in CI for the Windows phase. Linux/native CI is supplementary test infrastructure, not an application deliverable and never proof that the owner can run the game. The Android Stage 7 baseline is fixed in [docs/ANDROID_PLATFORM_TARGET.md](ANDROID_PLATFORM_TARGET.md): minSdk/API 21 (Android 5.0), required `armeabi-v7a` + `arm64-v8a`, current SDL3 SDK 36+ / NDK r28c+, targetSdk API 36 for Google Play as of 2026-12-31 (re-check at release). Android ARMv6 devices are outside this baseline. Do not silently drop 32-bit ARM.
- Preserve confirmed native behavior and unknown binary fields. Never invent mechanics to avoid a missing-data blocker; label a required behavior Open, then investigate only that blocker.
- Keep research coverage, implementation artifacts, runtime integration and playable-port readiness separate. Research/documentation commits do not increase playable-port readiness.
- Keep the research denominator tied to the finite Stage 0–3 workstreams already present in the roadmap. Recalculate the research percentage only when a research checkpoint actually changes one of those milestones; do not use it as a measure of game readiness.

**This implementation-first workflow is mandatory for every resumed and implementation session.**

## Repository-specific file roles

- `docs/WORKING_RULES.md` — this mandatory workflow. Read it before doing any work.
- `docs/RESEARCH_STATUS.md` — concise current research status, completed/active/open areas, blockers, and research-only percentage.
- `docs/HANDOFF.md` — the single next bounded action, evidence already established, last verified commit, and exact resume point.
- `docs/PROJECT_STATUS.md` — detailed project and technical status; retain its existing subsystem evidence.
- `docs/ROADMAP.md` — stages and ordered technical milestones.
- `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md` — compatibility/start entry point. It must link to the files above and must not contradict the current handoff.

The concise status/handoff files are navigation and current-state records, not replacements for the detailed technical notes. Do not duplicate long technical analyses into them.

## Source tree and Windows runtime path discipline

- **The original game filesystem is the expanded loose-file tree described by the root-level `file_catalog.csv`.** Treat that catalog as the authoritative map of actual game paths, filenames, directories, extensions and recorded sizes. Read it before choosing resource paths or looking for assets.
- The physical GitHub tree is only the repository's storage representation. To work around GitHub per-file/storage limits, the companion repository may pack those loose game files into ordinary ZIPs or split ZIP parts under `Payload/国破れて山河.app/`. **Those ZIPs and split parts exist only in the GitHub repository; they are not files in the original app bundle and are not an in-game resource format.**
- Never infer the game's filesystem from the repository's physical blob tree. Never ask the user to delete repository ZIPs. Never tell the user that the game contains ZIP files. The game/runtime side must consume the loose filenames shown by `file_catalog.csv`, not repository ZIP containers.
- When preparing resources from a repository checkout, use `file_catalog.csv` to identify the intended loose game files, then expand only the corresponding repository storage containers into their catalogued relative paths. Preserve every member's internal relative path: a member such as `English.lproj/Game.strings` becomes a loose file under `English.lproj`. Do not copy repository ZIP containers into the runtime folder, flatten paths, or invent a wrapper directory.
- The original extensionless Payload/国破れて山河.app/国破れて山河 is the iOS Mach-O executable, not the Windows application. The Windows SDL viewer is a separate hnr_sdl3_free_map_viewer.exe.
- The Windows viewer's default resource root is the directory containing the EXE (SDL_GetBasePath), not the process current working directory. Launch scripts must use %~dp0, quote paths, and disable CMD delayed expansion so spaces, Cyrillic and ! in parent paths are preserved.
- Any optional explicit resource path must be resolved intentionally and tested separately. Do not write run instructions that only work because the shell happens to be in the repository or resource directory.

## Evidence and correction discipline

- The original executable and the expanded app resources are the authorities for native behavior. A statement in an earlier assistant message or an existing document is a lead to verify, not proof by itself.
- Check both ARMv6 and ARMv7 when both slices exist. Record architecture-specific differences instead of smoothing them over.
- Keep facts, inferences, and unknowns visibly separate.
- A correction must explicitly identify the prior false statement, state the corrected behavior, and link the technical evidence. Do not leave contradictory old wording active elsewhere in the handoff/status.
- Do not claim a live playthrough, runtime capture, user-visible result, wall-clock duration, or parity unless that evidence was actually obtained.
- A green CI run validates only the tests that ran; it does not prove unrelated native behavior.
- Do not stop after a documentation or code commit. Verify the active PR-branch HEAD and relevant checks; do not require `main` to move and do not merge without owner instruction.
- Never ask the user to repeat information already present in repository files, the expanded app filesystem, or the existing conversation Library. Ask only when a genuine missing input or user decision blocks proof.
- Preserve all source resources and unknown binary fields. Do not quietly patch around a native parser/data discrepancy.
