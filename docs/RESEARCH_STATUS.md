# Research status

## Current cross-stage status — 2026-12-17

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Current verified native RE checkpoint:** `37a53fb14b150e07e993c8440f6910eade67d32a`; main was verified at this SHA. Exact-SHA Actions #49947591312 was in progress at the last observation.
- **Latest fully green code SHA:** `e57360d59519b776e5118fc77bda961e32c34e36`; exact-SHA Actions #49818233333 passed Apple Foundation, native progression, Python, and SDL3.
- **Research Stage 0–3:** 65.4% (17/26 weighted points), using the existing formal crosswalk in `docs/ROADMAP.md`. This score is not increased by documentation commits.
- **Stage 4 portable simulation core:** 50.0% (6/12 provisional implementation points).
- **Stage 5 resource/presentation runtime:** 8.3% (0.5/6).
- **Stage 6 desktop ports:** 6.25% (0.5/8; SDL3 shell only).
- **Stage 7 Android:** 0%; **Stage 8 optional systems/parity:** 0%.
- **Production GamePlay host / real GameStart + map-loader integration:** 0%; **playable-port readiness:** 0%.
- Keep research, implementation and playable readiness separate. Do not average unlike measures.

## Confirmed native RE results

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:

- Direct BL callers per architecture: GameSceneInit 11; GameStart 11; createTexture 4; Game::LoadMapData 1. Two additional tail-B transfers to createTexture come from startEpilogue and startFreeGame.
- Manager sceneFactory key 4 constructs a fresh Game then calls Manager::startGame at V7 `0xDF368` / V6 `0xE1134`; this is the only direct callsite to that helper in each slice.
- Manager::startGame dispatch table: 0 Story, 1 Free, 2 Tutorial, 3 Epilogue, 4 no-op, 5 Network; Manager+0x41 nonzero selects startResumeGame(Manager+0x44).
- GameStart always executes initState then LoadMapData(true). False executes the subsequent reset block; true skips it after a successful map load.
- Normal Story/Free/Tutorial/Epilogue pass false. Network passes an address-valued nonzero bool representation; its native source-level provenance remains Open.

## Active native reverse-engineering task

Decode every `suspendLoad()` GameStart/GameSceneInit branch and the exact bool/process/state values, then trace the two Resume-mode routes end-to-end. Resolve the odd Network bool literal provenance in both slices. See `docs/HANDOFF.md` for PCs and sequence; do not switch to implementation.
