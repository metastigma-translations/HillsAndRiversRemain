# Native ItemEffect YAS and PNG selector catalog

Status: **Confirmed for ARMv7**. The selector/name table is recovered from the original app's ARMv7 ItemEffect::getAnimationFileName(int) and ItemEffect::getTexture(int) implementations and cross-checked against the texture-name slots referenced by the corresponding original YAS files.

ItemEffect::play(selector, mode) uses the first argument to select both the YAS clip and its PNG texture. The second argument is the YAS playback mode: 0 holds the last frame, 1 plays once and hides, and 2 loops.

| Selector | Native YAS | Texture atlas |
|---:|---|---|
| 0 | e_hors_001.yas | effect_002.png |
| 1 | e_cast_001.yas | effect_004.png |
| 2 | e_atta_001.yas | effect_001.png |
| 3 | e_defe_001.yas | effect_002.png |
| 4 | e_stin_001.yas | effect_002.png |
| 5 | e_bloc_001.yas | effect_003.png |
| 6 | e_jiin_001.yas | effect_003.png |
| 8 | e_sodo_001.yas | effect_001.png |
| 9 | e_merc_001.yas | effect_003.png |
| 10 | e_stco_001.yas | effect_002.png |
| 11 | e_bloc_002.yas | effect_003.png |
| 12 | e_jiwa_001.yas | effect_003.png |
| 13 | e_jien_001.yas | effect_003.png |

Selector 7 is absent from the native switch and must not be assigned a fabricated resource.

The original YAS texture-name tables confirm that e_hors_001, e_defe_001, e_stin_001 and e_stco_001 reference effect_002.png; e_cast_001 references effect_004.png; and e_jiin_001, e_jiwa_001 and e_jien_001 reference effect_003.png.

The SDL Free Map Teleporter phases use native selectors 6, 12 and 13. Consequently the inbound animation is e_jiin_001.yas, not e_sodo_001.yas; the move and outbound clips remain e_jiwa_001.yas and e_jien_001.yas. This corrects the inbound YAS selection while keeping the generic YAS frame draw plan: source crop, signed U/V flip, destination geometry and modulation are read from each native YAS texture record.

Implementation:
- core/resources/native_item_effect_asset_catalog.hpp stores the confirmed selector table and a YAS/atlas consistency check.
- platform/sdl3/free_map_view_host.hpp obtains Teleporter clip names from selectors 6, 12 and 13 rather than duplicating guessed string literals.
- tests/cpp/test_native_item_effect_asset_catalog.cpp checks all 13 valid selectors, missing selector 7, and atlas mismatch rejection.
- The Windows SDL3 workflow explicitly builds and runs this regression target.

This catalog documents the confirmed asset selectors and the currently integrated live SDL presentation paths. It does not claim that every ItemEffect category (for example selectors 0–5, 8 and 9) is already wired into the live gameplay renderer.

## Hold and Shield live presentation — 2027-01-01

ARMv7 `ItemEffect::playHold()` calls selector 10 with loop mode 2, resolving to `e_stco_001.yas` / `effect_002.png`. `ItemEffect::playShield()` calls selector 11 with loop mode 2, resolving to `e_bloc_002.yas` / `effect_003.png`.

`Game::getHoldPositions()` supplies the draw-origin vector from current moving ARMY_DATA routes owned by states whose STATE_DATA Hold timer at `+0x3C[4]` is positive. Each origin comes from `GetArmyPoint`; it is not a base-center marker. `Game::getShieldPositions()` scans the complete 100-row BASE_DATA array and appends raw `+0x84/+0x88` positions for every row whose `+0x30` Shield duration is positive. The native scan tests the timer directly; it does not first test the base-type/occupied field at `+0x00`.

The SDL host now loads the two original YAS resources from the loose EXE resource root, verifies each YAS texture-name slot against the native selector catalog, and owns one looping `YasAnimationCursor` per ItemEffect. Each current YAS frame is expanded across the current native position vector by `buildYasFrameDrawPlan`; source/destination rectangles, UV flips and modulation remain sourced from the original YAS records. The native Hold projection does not filter on soldier count, destination presence or stationary progress. The engine's Game-update hook advances the two animation cursors once per update and the renderer draws all positions. Missing live source fields clear the corresponding presentation list instead of leaving stale markers. The new Windows regression targets exercise multi-position cursor timing and native Hold/Shield position collection.

Resource staging now includes `e_jiin_001.yas` (Teleporter inbound), `e_stco_001.yas` (Hold), and `e_bloc_002.yas` (Shield), alongside `effect_003.png`. Both the already-expanded game tree and companion-repository storage representation produce these as ordinary loose files beside the Windows EXE; the runtime EXE does not open ZIP containers.

The implementation is integrated into the PR branch, but the current Windows x86/x64 CI run is still queued; a successful compile/runtime test is not claimed until that run completes.

## Selector-1 Battle cast presentation — 2027-01-01

ARMv7 `Game::UseItem` passes selector 1 through `ItemEffect::play(int)`. That overload starts mode 1 (`play_once_and_hide`), and the native YAS selector table resolves it to `e_cast_001.yas` / `effect_004.png`. The generic selector-1 position vector is built by scanning BASE_DATA in native row order, selecting records whose owner field `+0x04` equals the acting state, and appending each raw `+0x84/+0x88` origin.

The runtime now publishes a generation-tagged selector-1 presentation request after the 31st ItemUsed update for a category-1 Battle item. The SDL host consumes that request, projects the matching BASE_DATA origin list, plays the original cast YAS once across all origins with one shared cursor, then hides it on native completion. The source rectangles, destination rectangles, signed UV flips, modulation and per-frame timing remain owned by the YAS records. A regression in `test_game_engine_runtime.cpp` checks the selector/state/generation request, and the position tests check multiple owned-base origins and their raw positions.

The Windows loose-resource staging now includes `e_cast_001.yas` alongside `effect_004.png`; it is copied from the expanded app tree or expanded from companion storage as a loose root file. The EXE continues to read ordinary resources beside itself and does not open ZIP containers.

## Generic Game::UseItem one-shot ItemEffect selectors 1-4 — 2027-01-01

The ARMv7 `Game::UseItem` dispatcher sends generic item categories 1 through 4 through the same owned-base position collection and `ItemEffect::play(int)` call. The raw item ID is passed as the selector; `ItemEffect::play(int)` selects playback mode 1 (`play_once_and_hide`). The confirmed clips are:

| Raw selector | Item category | YAS | Atlas |
|---:|---|---|---|
| 1 | Battle | e_cast_001.yas | effect_004.png |
| 2 | Offense | e_atta_001.yas | effect_001.png |
| 3 | Defense | e_defe_001.yas | effect_002.png |
| 4 | Hold | e_stin_001.yas | effect_002.png |

The position list scans BASE_DATA in native row order, selecting records whose owner field `+0x04` equals the acting state and appending raw `+0x84/+0x88` origins. The engine publishes the raw selector after the 31st ItemUsed pass; the SDL adapter consumes it, resolves only a confirmed loaded selector clip, and renders one shared one-shot cursor across all owned-base origins. It does not normalize the selector by tier or substitute another YAS if an item ID has no catalog entry.

The loose Windows runtime staging includes all four YAS files. Together with the separate Hold selector10 (`e_stco_001.yas`) and Shield selector11 (`e_bloc_002.yas`) loops, both original `effect_002.png` and `effect_004.png` now have live ItemEffect consumers using the original YAS source/destination rectangles, UV flips and modulation.
