# Mandatory research and checkpoint workflow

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


This file is mandatory for every analysis, reverse-engineering, implementation, and resumed session in this repository.

## Mandatory working rule

> **Analyze → save the first confirmed fact → commit → verify → continue.**
>
> A commit is a checkpoint, **not** a stopping point. After every verified commit, continue the next analysis step automatically. Do not wait for approval or for the user to say “ok”.

1. Start by reading the current handoff/status, checking `main`, and resuming from the next recorded action.
2. The moment the **first independently confirmed fact** is found, document it immediately in the relevant technical document, update `docs/RESEARCH_STATUS.md` and `docs/HANDOFF.md`, then commit. Do not collect several findings before saving.
3. Verify the commit SHA and that `main` points to it. Record the SHA and next action.
4. **Immediately continue analysis after verification.** Repeat the same cycle for each new confirmed fact. Never stop just because a commit was made; never ask whether to continue.
5. Stop only when a real user decision/question or missing input is required, a genuine technical/access/tool blocker prevents further proof, or the user explicitly says to stop. Save confirmed work before raising a blocker.
6. Label evidence **Confirmed / Inferred / Open** and preserve exact addresses, bytes, offsets, call chains, sources, negative results, and corrections. Never present an inference as proof.
7. Keep the handoff and progress percentage current. The percentage measures documented research only unless explicitly stated otherwise; it is not a playability measure.

## Scope guard — explicit owner direction controls

- `docs/HANDOFF.md` selects exactly one active workstream. Follow that workstream; do not create parallel task queues.
- **Current owner direction (2026-12-30): prioritize implementation of a working, playable game.** This supersedes the earlier 2026-12-17 reverse-engineering-first direction.
- Reverse-engineer the original binary only when a specific implementation step is blocked by missing or ambiguous native behavior. Reuse existing confirmed ARMv6/ARMv7 notes first; inspect only the smallest missing caller/data path, then return to implementation immediately.
- Do not replace gameplay implementation with standalone reverse-engineering, documentation expansion, CI housekeeping, status reporting, or platform/build detours. Renderer and platform work are in scope only when they directly move the playable application forward.
- The active deliverable is working runtime behavior connected to a launchable application: game state, gameplay/update flow, input, rendering and real resource loading. A green test suite or a map preview alone is not playable-port completion.
- **PLATFORM ORDER IS FIXED BY THE OWNER: WINDOWS FIRST (Win32/x86 32-bit BASELINE + x64 64-bit BUILD), ANDROID SECOND, LINUX THIRD. macOS IS NOT A TARGET.** Implement and verify the first playable Windows application with both Win32/x86 and x64 builds; x86 is a required baseline, not an optional compatibility build. Only after the Windows playable milestone, port the same game core to Android; Linux follows Android. Both MSVC architectures must be built and tested in CI for the Windows phase. Linux/native CI is supplementary test infrastructure, not an application deliverable and never proof that the owner can run the game. The Android Stage 7 baseline is fixed in [docs/ANDROID_PLATFORM_TARGET.md](ANDROID_PLATFORM_TARGET.md): minSdk/API 21 (Android 5.0), required `armeabi-v7a` + `arm64-v8a`, current SDL3 SDK 36+ / NDK r28c+, targetSdk API 36 for Google Play as of 2026-12-31 (re-check at release). Android ARMv6 devices are outside this baseline. Do not silently drop 32-bit ARM.
- Preserve confirmed native behavior and unknown binary fields. Never invent mechanics to avoid a missing-data blocker; label a required behavior Open, then investigate only that blocker.
- Keep research coverage, implementation artifacts, runtime integration and playable-port readiness separate. Research/documentation commits do not increase playable-port readiness.
- Keep the research denominator tied to the finite Stage 0–3 workstreams already present in the roadmap. Recalculate the research percentage only when a research checkpoint actually changes one of those milestones; do not use it as a measure of game readiness.

**This workflow is mandatory for every analysis and implementation session.**

## Repository-specific file roles

- `docs/WORKING_RULES.md` — this mandatory workflow. Read it before doing any work.
- `docs/RESEARCH_STATUS.md` — concise current research status, completed/active/open areas, blockers, and research-only percentage.
- `docs/HANDOFF.md` — the single next bounded action, evidence already established, last verified commit, and exact resume point.
- `docs/PROJECT_STATUS.md` — detailed project and technical status; retain its existing subsystem evidence.
- `docs/ROADMAP.md` — stages and ordered technical milestones.
- `START_HERE__SOURCE_ARCHIVE_AND_SESSION_HANDOFF.md` — compatibility/start entry point. It must link to the files above and must not contradict the current handoff.

The concise status/handoff files are navigation and current-state records, not replacements for the detailed technical notes. Do not duplicate long technical analyses into them.

## Evidence and correction discipline

- The executable/archive is the authority for native behavior. A statement in an earlier assistant message or an existing document is a lead to verify, not proof by itself.
- Check both ARMv6 and ARMv7 when both slices exist. Record architecture-specific differences instead of smoothing them over.
- Keep facts, inferences, and unknowns visibly separate.
- A correction must explicitly identify the prior false statement, state the corrected behavior, and link the technical evidence. Do not leave contradictory old wording active elsewhere in the handoff/status.
- Do not claim a live playthrough, runtime capture, user-visible result, wall-clock duration, or parity unless that evidence was actually obtained.
- A green CI run validates only the tests that ran; it does not prove unrelated native behavior.
- Do not stop after a documentation or code commit. Verify the new main HEAD, then continue the next bounded task immediately.
- Never ask the user to repeat information already present in repository files or the existing archive/Library. Ask only when a genuine missing input or user decision blocks proof.
- Preserve all source resources and unknown binary fields. Do not quietly patch around a native parser/data discrepancy.
