# Portable map-fill override runtime — implementation boundary

Last updated: 2026-12-13

## Confirmed native command and state owner

`Script::mapFillScript(std::string const&)` is Script opcode 25:
- ARMv7 handler entry: `0x6E48C`.
- Command bytes `+2` and `+3` are read as unsigned bytes and passed unchanged to `Scene::Game::mapFill(int,int)`.
- ARMv7 callee: `0x2A9F0`; paired ARMv6 callee: `0x2B908`.
- The handler returns zero synchronously. It does not set a wait state or mutate BASE_DATA.

The state owner is the `OverrideMapChip` vector at Game `+0xA3E0`. Each native record is 40 bytes:
- `+0x00`: two int32 key values;
- `+0x08`: source CGRect (x, y, width, height);
- `+0x18`: destination CGRect (x, y, width, height).

The native constructor `Scene::OverrideMapChip` copies these three components. `Scene::Game::drawOverrideMap()` at ARMv7 `0x20124` iterates the vector, uses the source rectangle for `Texture::uv()`, and draws the destination rectangle with the map-overlay texture at Game `+0x53AC`.

## Bounded mapFill scenario behavior

The selector is Game `+0xA7E0`, and the two command bytes are the numeric key pair:

| Selector | Native effect |
|---:|---|
| 20 or 36 | Find the first matching key pair and erase that chip; missing key is a no-op. |
| 30 | Toggle a matching key: erase if present; otherwise insert a predefined chip only for (3,1), (3,7), (1,4), or (5,4). |
| 39 | Clear the entire OverrideMapChip vector. |
| Other | No mutation. |

For selector 30 the source and destination CGRect values are:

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

Do not equate the GameEngine snapshot with the outer Game suspend component. `MAP_EVENT_NOTES.md` establishes a 40-byte `OverrideMapChip` used by the opcode-25 mapFill owner at Game +0xA3E0. However, `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md` section 10.4 describes two streams at Game +0xA3E0/+0xA3EC whose suspend record stride is 8 bytes (two int32 key values); the setter replays those pairs through selector-dependent `mapReWrite` and `mapFill` calls rather than copying 40-byte records.

These are two different proven instruction-level descriptions of the same region and must be reconciled before a portable outer-suspend restore is connected. Keep the two independent count headers and the selector 23 / 29 / default replay branches. Do not reinterpret the 8-byte pair streams as direct serialization of the 40-byte chip record, and do not collapse the +0xA3E0 and +0xA3EC containers.

## Explicit scope boundary

This implementation does not add a renderer, texture upload, BASE_DATA mutation, opcode 27 `mapWriteScript`, or the separate pair-keyed texture map at Game +0x5110. It also does not claim that `GameSuspendOverrideMapAdapter` now restores the 40-byte presentation records. The remaining bounded task is to reconcile the 8-byte suspend replay representation with the two live map-edit owners and then connect the adapter to the appropriate engine state.
