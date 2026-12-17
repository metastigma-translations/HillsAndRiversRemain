# Research status

## Current cross-stage status — 2026-12-17

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Latest verified direction checkpoint:** `5044877189adfef104139a6b142135213e003907`; it records the RE priority. This next commit records the first native call-census result.
- **Latest fully green code SHA:** `e57360d59519b776e5118fc77bda961e32c34e36`; exact-SHA Actions #49818233333 passed all four configured jobs.
- **Research Stage 0–3:** 65.4% (17/26 weighted points) under the existing fixed crosswalk. No increase is claimed from this documentation update.
- **Stage 4 portable simulation core:** 50.0% (6/12 provisional implementation points).
- **Stage 5 resource/presentation runtime:** 8.3% (0.5/6).
- **Stage 6 desktop ports:** 6.25% (0.5/8; SDL3 shell only).
- **Stage 7 Android:** 0%; **Stage 8 optional systems/parity:** 0%.
- **Production GamePlay host / real GameStart + map-loader integration:** 0%; **playable-port readiness:** 0%.
- Keep research, implementation and playable readiness separate. Do not average unlike measures.

## First confirmed native reverse-engineering result — Game startup direct callers

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:

- `GameSceneInit()`: 11 direct BL callsites per architecture.
- `GameStart(bool)`: 11 direct BL callsites per architecture.
- `createTexture()`: 4 direct BL callsites per architecture.
- `LoadMapData(bool)`: exactly 1 direct BL callsite per architecture; caller is `GameStart(bool)`.
- ARMv6/ARMv7 caller identities and multiplicities match for all four targets.
- Full disassembly validation: 24,935 BL/BLX PCs matched per architecture, zero missing/extra PCs.

## Active native reverse-engineering task

Decode branch conditions, register/stack arguments and ordering at each direct caller, then trace the Manager factory-key-4 Game object through `Manager::startGame(Scene::Base*) const` and its dynamic startup dispatch. Prioritize the four `suspendLoad()` GameStart sites, the three GameSceneInit sites, retry/Result transitions, and `updateIntroduction()` → `createTexture()`. Exact call PCs and current confirmed census are recorded in the technical note and HANDOFF.

