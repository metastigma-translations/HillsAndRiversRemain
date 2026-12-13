# Tutorial live runtime trace — capture boundary

Date: 2026-12-13

Inspection base: `67e0a8dc080b727ef6d8aaf9185bf3704cf070af` (verified `main` head before this documentation checkpoint).

## Confirmed — tracked repository integration boundary

The tracked project contains a portable reconstruction of selected `GameScene` / process-9 behavior, but it does not contain a production bridge to the original running iOS `Scene::Game` object.

1. **The core is an injected model, not an attached native Game instance.**
   - `GameEngineHost` is an abstract interface with pure-virtual Game callbacks; its comment identifies the host as the platform/presentation seam ([game_engine_runtime.hpp, lines 159–176](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/engine/game_engine_runtime.hpp#L159-L176)).
   - `GamePlayProcess9Host` is a second abstract seam. The source says each callback must be bound to the actual Game/presentation owner; `runGamePlayProcess9` receives this host and a caller-supplied `NativeBattleSlice` ([lines 34–43](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/engine/game_engine_runtime.hpp#L34-L43), [1128–1155](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/engine/game_engine_runtime.hpp#L1128-L1155)).
   - Process handlers are installed explicitly by `registerProcessHandler`; an absent handler returns `process_handler_missing`, not success ([lines 1009–1019](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/engine/game_engine_runtime.hpp#L1009-L1019)). The `GameApplication` constructor only registers the scene with `ManagerRuntime`; it does not register native process 9 ([game_application.cpp, lines 8–22](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/platform/sdl3/game_application.cpp#L8-L22)).

2. **The SDL3 shell does not supply the missing Game owner.**
   - `GameApplication` requires caller-provided `GameEngineHost&`, `ManagerRuntimeHost&`, and `GamePlatformServices&`; its class comment says game-specific services remain injected ([game_application.hpp, lines 36–58](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/platform/sdl3/game_application.hpp#L36-L58)).
   - The tracked `GameApplicationHost` implements only the outer `ApplicationHost`: it forwards platform events to `GamePlatformServices` and calls `ManagerRuntime::runFrame`. It is not a `GameEngineHost` or `GamePlayProcess9Host` implementation ([game_application_host.hpp, lines 13–55](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/platform/sdl3/game_application_host.hpp#L13-L55)).
   - CMake builds `hnr_sdl3_platform` as a static library plus test executables; it defines no original-app executable, native iOS attachment target, or live-process capture target ([CMakeLists.txt, lines 1–39](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/CMakeLists.txt#L1-L39)).

3. **Available snapshots are useful primitives, not live capture.**
   - `GameEngineGlobalsSnapshot` is explicitly a selected-field projection, not a byte image of the native Game or Script objects; it stores selected Game fields plus BombItem, Sally, Script-event and EventText projections ([game_engine_runtime.hpp, lines 135–145](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/engine/game_engine_runtime.hpp#L135-L145)).
   - `MapRouteRuntime` can copy complete BASE_DATA, STATE_DATA and all 30 ARMY_DATA rows when the corresponding projections have been fully imported/configured ([map_route_runtime.hpp, lines 478–492](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/game/map_route_runtime.hpp#L478-L492), [3163–3220](https://github.com/metastigma-translations/HillsAndRiversRemain/blob/main/core/game/map_route_runtime.hpp#L3163-L3220)). This does not read original-process memory or establish that those rows came from a live Game owner.

4. **No automatic ordered runtime recorder is wired into the application shell.**
   - The scene bridge retains the last update result; the SDL host retains the last frame result and frame count. Event/host calls remain injected. Those are frame/result observables, not the requested timestamped callback-and-memory trace.

## Conclusion

**Confirmed:** a C++ unit test, an SDL3 shell frame, or a manually populated `GameEngineRuntime` snapshot cannot be reported as a live Tutorial run of the original binary. The existing static opcode-40/Sally finding remains **Confirmed as conditional static reachability only**; this inspection neither proves nor refutes a live occurrence.

The complete 30-row ARMY_DATA snapshot primitive already exists. The missing part is the authoritative live source and capture bridge: an accessible running original Tutorial process plus debugger/instrumentation capable of reading native Game, Script and table memory at the specified callback boundaries. No trace is fabricated from the portable model.

## Open — required external runtime evidence

For one `GameScene` process-9 pass, retain:
- Exact original executable/build identity and active ARM slice.
- Ordered callbacks, with timestamps or sequence counters: `EventCtrl` → `ScriptFunc` / opcode 40 → `updateGamePlay` entry → final A850 gate.
- Before/after Game fields +0xA620, +0xA698, +0xA7E8, +0xA850, +0xABB8.
- All 30 raw ARMY_DATA rows (14 words each), plus selected-source BASE_DATA owner/soldier data and relevant STATE_DATA team fields.
- Script active event, queue slots, command cursor, timer flags/value and actual opcode-40 descriptor/command position.

Capture native Game RNG state separately only when exact battle replay is required.

## Next action

Obtain that trace from a live original-app device/emulator session using an available debugger or instrumentation hook. Do not broaden the completed static caller census, register a fake process-9 handler, or label a portable test run as runtime proof. Without access to the running original process and a memory-read/trace mechanism, the live-trace task is blocked on that external runtime input.
