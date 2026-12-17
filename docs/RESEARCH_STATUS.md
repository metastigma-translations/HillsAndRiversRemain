# Research status

## Current cross-stage status — 2026-12-17

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Current verified native RE checkpoint before this update:** 488b59982d2193eb5f917e167a124c069e2488fc; main was verified at this SHA. No CI success is asserted for this documentation/analysis checkpoint.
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

## Confirmed Resume lifecycle and saved-process gates

Saved in docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md:

- Manager::startResumeGame stores mode in Manager+0x44, sets Manager+0x41=1 and requests scene 4.
- Game::startResumeGame accepts modes 0/1, stores Game+0xA7E4 and orders GameSceneInit → createTexture → suspendLoad → clearSuspendSaveData.
- A non-null preference NSData path restores +0xA7E0 and +0xA844 before GameStart(true). The remainder of the payload is restored after map load.
- Saved process selector 1, 3–5, and conditionally 2 trigger a secondary GameStart(false) + GameSceneInit. Selector 2’s gate is exact: Free mode only, map index outside 29–36 or a clear bit in mask 0xBF (map index 35 is the sole clear-bit member in that range).
- ARMv6/ARMv7 call PCs and branch conditions match; key tables and all exact PCs are in the technical note.

## Confirmed process-2 / Free-map route

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:
- Game process handlers are confirmed: 1=updatePreEvent, 2=updateFadeIn, 3=updateStageAnimation, 4=updateMapView, 5=updateBaseSelectInfo (paired entry addresses in the note).
- The same Free-map mask 0xBF is used in saved-process-2 Resume, updateMapView and updatePreEvent.
- Free Map IDs 29–34 and 36 take process1 → Script → toStartAnimation. Map ID35 is excluded from 0xBF; updateMapView still enters process1 through secondary mask 0x2A06FFC3 and BGM3, but updatePreEvent then selects process5 / BaseSelectInfo instead of the YAS animation.
- Resume therefore re-enters GameStart(false) + GameSceneInit + process2 for map35 and IDs outside 29–36, rebuilding FadeIn/MapView and the correct map-specific continuation; IDs29–34/36 preserve the restored continuation.
- freemap.dat section36/mapID35 contains 8 events (one type1, seven type4). This is only a correlation; native routing does not branch on event-type counts.

## Confirmed BaseSelectInfo dismissal and neutral-base candidate state

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`:

- `Game+0x3818` is the mirrored touch-end latch `TextWindow+0x54` inside embedded BaseSelectInfo. show() resets it, touchEnd sets it, BaseSelectInfo::update mirrors it, and Game process 5 consumes it, clears A7DC and advances to process 6.
- `kSelectHeadBase` is localized as “Choose your headquarters. (From among the neutral bases.)”.
- `Game+0xA7DC` is the pending neutral-base candidate index used by drawUseBase and singleTapEndSelectHeadBase. A neutral row can become the candidate; matching selection calls selectPlayerHeadBase → SetBaseUser.
- No explicit constructor initialization for A7DC was found in the examined ARMv6/ARMv7 constructors; A7DC is absent from the mapped Game suspend prefix and BASE_DATA/ARMY_DATA copy spans. Its initial value and any indirect writes remain Open.

## Confirmed process-6 neutral-head selection and commit

Saved in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md:
- Process-6 touch end stores the point at Game+A628/+A62C and starts pending tap A6A8. Process-6 update increments it and, only when strictly greater than the adaptive threshold, resets it to -1 and invokes singleTapEndSelectHeadBase.
- A quick second release before the threshold is doubleTapEnd/zoom. A7DC candidate creation and confirmation are two separate deferred single-tap expirations.
- selectPlayerHeadBase copies neutral soldier slot +0x18 into the active state's soldier slot, mirrors the active soldier amount into its dispatch pool slot, clears +0x18, then calls SetBaseUser(baseIndex,activeState).
- It stores the base index in active STATE_DATA +0x04 and Game+A624. Free Map enters toStartAnimation; Network calls sendHeadBase, shows WaitBaseSelect and enters process 7. Actual network packet semantics remain Open.

## Confirmed Game+A624 architecture-specific initialization

Saved in `docs/GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md`: ARMv7 Game C2 stores -1 into Game+A624 at 0x339D4. No corresponding direct store or identified overlapping fill is present in the inspected ARMv6 C2 constructor; its pre-GameSceneInit value remains Open. Both slices then overwrite A624 in GameSceneInit from STATE_DATA[0]+0x04 before `setProcess(2)` (V7 0x38124; V6 0x39290). Do not transfer the ARMv7 sentinel claim to ARMv6 or to A7DC.

## Active native reverse-engineering task

Resolve `Game::toStartAnimation()`'s exact YAS resource key from its PC-relative string pointer; trace open → loadTexture → visible → play → process 8 in both slices, then process-8 animation completion into Script/map startup. Keep Network WaitBaseSelect/sendHeadBase/process-7 as the parallel Open branch. No implementation.