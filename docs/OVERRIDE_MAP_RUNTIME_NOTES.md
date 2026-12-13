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

## Open boundary — outer suspend replay and structure reconciliation

Do not equate the GameEngine `mapFill` snapshot with the outer Game suspend component. The live first `OverrideMapChip` vector at Game +0xA3E0 uses 40-byte records; the adjacent second vector at +0xA3EC is a separate mapReWrite owner. The outer suspend setter clears both vector lengths and replays its two independently counted pair streams through selector-dependent native calls. For selector 23 it calls the four-argument `mapReWrite` overload with different mode values for the first and second streams; for selector 29 it calls `mapFill(x,y)` and then `mapReWrite(x,y)` for each pair; other selectors call `mapReWrite(x,y)`. This replay path is distinct from opcode-25 handling.

The paired producer/consumer cross-check is now complete: the getter at V7 0x18884 / V6 0x194B4 traverses both 40-byte live vectors at +0xA3E0 and +0xA3EC, copies only each record's two int32 key fields, and emits two independent count-prefixed 8-byte pair streams. The setter at V7 0x36C2C / V6 0x37D40 clears both vector end pointers before replaying the two streams. Do not raw-copy a saved pair stream into a 40-byte record, and do not collapse the +0xA3E0 and +0xA3EC vector owners.

## Explicit scope boundary

This implementation does not add a renderer, texture upload, BASE_DATA mutation, opcode 27 `mapWriteScript`, or the separate pair-keyed texture map at Game +0x5110. It also does not claim that `GameSuspendOverrideMapAdapter` now restores the 40-byte presentation records. The remaining bounded task is to reconcile the 8-byte suspend replay representation with the two live map-edit owners and then connect the adapter to the appropriate engine state.
