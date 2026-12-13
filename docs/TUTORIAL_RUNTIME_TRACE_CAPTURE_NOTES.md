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


## Prepared LLDB live-capture helper — source committed, live capture still Open

The tracked capture script is `tools/lldb_capture_tutorial_runtime.py`; its pure memory-decoding tests are `tests/test_lldb_capture_tutorial_runtime.py`. The latter are included by the existing Python `unittest discover -s tests` CI command.

### Breakpoint map

| Label | ARMv7 VA | ARMv6 VA | Observation |
|---|---:|---:|---|
| `game_scene_entry` | `0x387C8` | `0x3998C` | Record only if Game +0xA844 == 9; establishes Game pointer for that thread |
| `eventctrl_scriptfunc_call` | `0x73C08` | `0x75410` | ScriptFunc call inside EventCtrl |
| `script_func_entry` | `0x73840` | `0x75088` | Script command dispatcher entry |
| `game_end_script_entry` | `0x6E7C0` | `0x6FFB8` | Opcode-40 gameEndScript handler |
| `script_stack_clear_entry` | `0x6E79C` | `0x6FF94` | ScriptStackClear after opcode 40 |
| `update_game_play_entry` | `0x30B2C` | `0x31B5C` | Process-9 gameplay entry |
| `a850_gate` | `0x30E18` | `0x31E48` | Final Game +0xA850 load/gate |

The callback correlates Script breakpoints to the same thread that entered GameScene with process selector 9. It records PC/LR, r0-r3, pid/thread, sequence counter, UTC and monotonic timestamps. Full table reads are limited to GameScene entry, opcode-40 handler and the A850 gate. Script callbacks also record whether r0 equals Game+0x04.

### Memory included in each full snapshot

- Game fields: +0xA620, +0xA698, +0xA7E4, +0xA7E8, +0xA844, +0xA850, +0xABB8, +0xA744 and +0xA7F8.
- Embedded Script at Game+0x04: raw 0x120 bytes, timer flags/value, 16 queue slots +0xC8..+0x104, active event +0x108, command cursor +0x10C, operation state +0x110, wait +0x114, deferred +0x118, skip target +0x11C and continuation byte +0xB48.
- STATE_DATA: Game+0x5450, 4 × 0xAC, complete raw image plus decoded team/head/Bomb/Field-HQ fields.
- BASE_DATA: Game+0x5700, 100 × 0xB4, complete raw image plus selected A620 row's type, owner, five soldier slots, attacker and Shield duration.
- ARMY_DATA: Game+0x9DA0, 30 × 0x38, all 14 signed int32 words per row and complete raw image. The Boost array object itself begins at Game+0x9D50; the data region read by the helper begins at +0x9DA0.

### Invocation

1. Attach LLDB to the original app and confirm executable identity. Independently compute SHA-256 for the original universal Mach-O; expected digest: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
2. Run `image list -o -f`. Supply the actual ASLR slide (load address minus the Mach-O preferred image base), not an arbitrary runtime address.
3. Import and start capture:

```text
command script import /path/to/lldb_capture_tutorial_runtime.py
tutorial-capture --arch armv7 --slide 0x... --binary-sha256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de --output /tmp/tutorial.jsonl
continue
tutorial-capture-stop
```

Use `--arch armv6` for the ARMv6 slice. Optional `--no-tables` disables the three full-table snapshots; `--max-events` bounds the log. The helper checks only that the supplied SHA string equals the known digest; it cannot independently hash the on-device executable from the debuggee. The operator must verify the executable file separately.

### Validation boundary

The helper and decoder tests are tracked. They exercise synthetic mapped memory only: exact Game/Script offsets, selected-base owner/soldier decoding, all 30×14 ARMY_DATA words, raw-table lengths and fail-closed short reads. They do **not** exercise live LLDB SBProcess/breakpoint APIs against the original app. No live trace has been captured; the first real attachment must verify ASLR slide, breakpoint resolution, register conventions and memory reads before any JSONL is treated as evidence.

## LLDB helper correction — Script continuation byte is outside the 0x120-byte prefix

CI #2406 caught a decoder boundary error in the first helper commit: script_snapshot() read Script raw prefix length 0x120 and then incorrectly indexed raw[0xB48]. The continuation byte is at Script +0xB48, well beyond that prefix. The corrected helper reads it separately at Game +0x04 +0xB48; it does not enlarge or mislabel the raw 0x120-byte prefix. The synthetic-memory test seeds the byte at that separately addressed offset.

This was a helper/test error, not new evidence about the native game. CI #2406 Python failed only at this test; the other four new decoder tests passed. The corrected source is checked by the next exact-SHA CI run.
## Explicit per-GameScene pass correlation

Each admitted GameScene entry with `Game +0xA844 == 9` allocates a monotonically increasing `game_scene_pass` ID per LLDB thread. Every subsequent Script/EventCtrl, opcode-40, ScriptStackClear, process-9 update and A850-gate record on that thread carries that ID. The process-9 update breakpoint is accepted only when its `this` pointer matches the Game object captured at the corresponding GameScene entry. This makes the JSONL pass boundary explicit rather than inferring it solely from timestamps. IDs reset at each capture session and are independent across threads. A unit test verifies monotonic per-thread IDs; only a live attachment can confirm that actual thread/pointer assumptions match the original app.


## JSONL trace validator

The companion offline validator is `tools/inspect_tutorial_runtime_trace.py`; tests are `tests/test_inspect_tutorial_runtime_trace.py`. It accepts a capture only when a single `game_scene_pass` contains, in order: GameScene entry → EventCtrl/ScriptFunc call → ScriptFunc entry → opcode-40 gameEndScript → ScriptStackClear → updateGamePlay → A850 gate. It checks Script-this/Game+4 consistency, stable A850 between opcode 40 and the final gate, process selector 9 at the gate, table roots/raw lengths, four STATE_DATA records and 30×14 ARMY_DATA words. By default all three full raw tables are required; `--allow-missing-tables` permits a reduced capture, and `--require-sally-active` additionally requires A698 to remain nonzero at the final A850 gate. The validator reports only evidence present in JSONL; it does not infer or fabricate missing observations.


## JSONL validator import correction

CI #2409 found a public constant name mismatch only: the test module imported `EXPECTED_EVENTS`, while the validator defined the same event tuple as `ORDER`. The validator now exposes the tuple as `EXPECTED_EVENTS`; no validation logic or runtime interpretation changed. CI must confirm the corrected import and all six validator cases.


The first constant rename left one derived-set reference using the old name `ORDER`. That remaining reference in `SCRIPT_EVENTS` is now changed to `EXPECTED_EVENTS[1:5]`. This is still a symbol-name consistency correction only; event validation semantics are unchanged.


## Table-root comparison correction

The capture helper emits root addresses with Python `hex()`, which uses lowercase hexadecimal digits. The validator now parses each root string to an integer and compares it with the independently derived `Game + offset`. This preserves exact address verification without rejecting a correct lowercase JSONL address. The synthetic fixture now uses the helper's actual lowercase ARMY_DATA root representation (`0x109da0`).


## Critical LLDB callback registration correction

The official LLDB Python API distinguishes two overloads: `SetScriptCallbackFunction(name)` returns no value, while `SetScriptCallbackFunction(name, SBStructuredData)` returns `SBError` and passes `(frame, bp_loc, extra_args, internal_dict)` to the callback. The first helper draft incorrectly used the void overload in a boolean expression, which would reject the breakpoint. The helper now uses the error-reporting overload, checks `SBError.Fail()`, and accepts the four-argument callback. Two synthetic tests verify the successful and error-return paths. See the [official SBBreakpoint API](https://lldb.llvm.org/python_api/lldb.SBBreakpoint.html) and [SBError API](https://lldb.llvm.org/python_api/lldb.SBError.html).


## Exact-SHA CI rollup after LLDB callback API fix

- CI #2411 (`99281513763a52db5efc01bb0900ffe74e5bc800`): Python, native progression and SDL3 all passed.
- CI #2412 (`69dd958a05123b42349f186fc0a4c306cc1da053`): all three jobs passed, including lowercase numeric table-root comparison.
- CI #2413 (`ea73f729167db9f20601d6366e4ea68028854a9a`): all three jobs passed, including the LLDB callback overload fix and tests.
- CI #2409 and #2410 were intermediate Python failures during validator constant-name cleanup; their native and SDL3 jobs passed. The subsequent full-green runs confirm the corrections.
- CI success validates repository tests and SDL3 compilation/tests; it does not replace the first real LLDB attachment/live-process capture.
