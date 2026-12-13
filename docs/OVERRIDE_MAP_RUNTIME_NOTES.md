# Portable map-fill override runtime — implementation boundary

Last updated: 2026-12-13

## Confirmed native command and state owner

`Script::mapFillScript(std::string const&)` is Script opcode 25:
- ARMv7 handler entry: `0x6E48C`.
- Command bytes `+2` and `+3` are read as unsigned bytes and passed unchanged to `Scene::Game::mapFill(int,int)`.
- ARMv7 callee: `0x2A9F0`; paired ARMv6 callee: `0x2B908`.
- The handler returns zero synchronously. It does not set a wait state or mutate BASE_DATA.

The state owner implemented here is the **first** `OverrideMapChip` vector at Game `+0xA3E0`; it models only the two-argument `mapFill` function. Game also has a second vector header at `+0xA3EC`, used by the separate `mapReWrite` path and not owned by this runtime yet. Each live `OverrideMapChip` record is 40 bytes:
- `+0x00`: two int32 key values;
- `+0x08`: source CGRect (x, y, width, height);
- `+0x18`: destination CGRect (x, y, width, height).

The native constructor `Scene::OverrideMapChip` copies these three components. `Scene::Game::drawOverrideMap()` at ARMv7 `0x20124` iterates the vector, uses the source rectangle for `Texture::uv()`, and draws the destination rectangle with the map-overlay texture at Game `+0x53AC`.

## Bounded mapFill scenario behavior

The selector is Game `+0xA7E0`, and the two command bytes are the numeric key pair:

| Selector | Native effect |
|---:|---|
| 20 or 35 | Find the first matching key pair in the first vector (+0xA3E0) and erase it; missing key is a no-op. |
| 29 | Toggle a matching key in the first vector (+0xA3E0): erase if present; otherwise insert a predefined chip only for (3,1), (3,7), (1,4), or (5,4). |
| 39 | Clear the first vector (+0xA3E0), leaving the second vector outside this function's clear path. |
| Other | No mutation. |

For selector 29 the source and destination CGRect values are:

| Key | Source CGRect | Destination CGRect |
|---|---|---|
| (3,1) | (16,176,96,320) | (736,352,96,320) |
| (3,7) | (144,208,96,288) | (736,960,96,288) |
| (1,4) | (288,224,192,64) | (448,768,192,64) |
| (5,4) | (288,352,160,64) | (960,768,160,64) |

These values and all four key-to-rectangle pairings match in ARMv6 and ARMv7.

## Portable implementation — opcode 25 completed

The renderer-independent owner is implemented:
- `core/game/override_map_runtime.hpp` models the 40-byte `OverrideMapChip` record with a compile-time size assertion and preserves key/source/destination rectangles.
- `core/script/script_event_map_fill_command.hpp` decodes unsigned command bytes +2/+3, validates opcode/string/cursor/scenario availability, applies the selector-specific operation and returns native synchronous result 0.
- `core/script/script_event_text_command.hpp` routes opcode 25 through the dedicated host before the generic fallback.
- `GameEngineRuntime` owns the override vector, supplies Game +0xA7E0 to the host, exposes the last result/error and includes the vector in `GameEngineGlobalsSnapshot` copy/restore.
- Native tests: 7 `OverrideMapRuntime` groups, 4 opcode-25 host/router groups, and one GameEngine end-to-end EventCtrl group. The latter runs through `GameEngineRuntime::update → runNativeEventCtrl → ScriptEventTextCommandRouter` and verifies the created (3,1) chip plus synchronous event completion.

Exact-SHA GitHub Actions [#2582](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49152253538) passed native C++, Python and SDL3. Native logs report `[PASS] 7 OverrideMapRuntime test groups`, `[PASS] 4 Script opcode-25 mapFill command test groups`, and `[PASS] 81 GameEngineRuntime test groups`. SDL3 configure/build and platform event/game-host CTest passed.

## Outer suspend replay plan — implemented, mapReWrite bodies still external

The Game suspend setter's producer/consumer contract is reconciled:
- The live first and second `OverrideMapChip` vectors are separate 40-byte-record owners at Game +0xA3E0 and +0xA3EC.
- `getSuspendOverrideMapData()` walks both live vectors with a 40-byte stride and serializes only the two int32 key fields from each chip. Each list has its own word-count header; each live 40-byte record becomes one saved 8-byte key pair.
- `setSuspendOverrideMapData()` resets both vector end pointers, then replays first-stream pairs followed by second-stream pairs.
- Selector23 dispatches to four-argument `mapReWrite(x,y,3,false)` for the first stream and `mapReWrite(x,y,1,false)` for the second stream.
- Selector29 dispatches `mapFill(x,y)` then two-argument `mapReWrite(x,y)` for each pair in each stream.
- Other selectors dispatch two-argument `mapReWrite(x,y)` for each pair. The caller subsequently invokes `updateSortedBaseData()`.

`core/game/game_suspend_override_map_replay_plan.hpp` now builds a typed, ordered representation of this native call sequence from the decoded outer payload. It records both vector resets, separate stream provenance, coordinates, selector-specific overload and mode arguments, and the post-replay sorted-BASE_DATA update. Five native test groups cover selectors 23/29/default, independent stream ordering, empty streams, and the process-18 no-OverrideMap branch. Exact-SHA GitHub Actions [#2597](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49160106008) passed native C++, Python and SDL3.

This is a **replay plan**, not a production map-edit executor. The portable engine currently owns the first-vector `mapFill` behavior through `OverrideMapRuntime`. `core/game/override_map_rewrite_projection.hpp` now has two bounded `mapReWrite` projections:
- selectors 5/7 produce the exact pair-keyed texture-resource request and A88C flag effect (six native test groups cover the resource key/path rules);
- selector 9 with key `(9,4)` produces the exact 40-byte chip (source `(16,16,96,192)`, destination `(1696,672,96,192)`) targeted at the second vector `Game+0xA3EC`; other selector-9 key cases remain unprojected.

These are projections only. The actual `ipl::Texture` loading/map ownership, selector-9 insertion into a second-vector runtime owner, the other scenario-specific `mapReWrite` chips, four-argument selector-23 effects, and actual suspend-to-GameEngine execution are not implemented.

## Explicit scope boundary

The next implementation slice is to port scenario-specific `mapReWrite` behavior behind distinct owners:
1. the selector23 four-argument path, preserving its separate first/second-vector modes and special-map gate;
2. the two-argument path's pair-keyed texture-map selectors 5/7;
3. the two-argument path's predefined 40-byte chip records for selectors 9/18/19/20/21/26/30/33/36/39.

Do not merge these owners into opcode25's `mapFill` handler, do not treat 8-byte saved pairs as 40-byte chips, and do not claim that the replay plan now executes renderer/texture effects.
