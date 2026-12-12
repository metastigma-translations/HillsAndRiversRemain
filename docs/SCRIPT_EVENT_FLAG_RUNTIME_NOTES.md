# Script EventFlag opcode 4 — portable runtime integration

Last updated: 2026-12-12

## Native contract

The native evidence is in `docs/MAP_EVENT_NOTES.md`, section “Event flag storage and opcode 4 (flagScript)”, checked against both ARMv6 and ARMv7.

`Script::EventFlag(group, bitIndex, operation)` owns three independent word arrays:

| Group | Script offset | Words | Capacity |
|---:|---:|---:|---:|
| 0 | +0x14 | 8 | 256 bits |
| 1 | +0x34 | 1 | 32 bits |
| 2 | +0x38 | 16 | 512 bits |

The native numeric operations are 0 clear, 1 set, 2 toggle, 3 check. An out-of-range group/bit address returns zero without mutation. An unsupported operation also returns zero without applying one of the four helpers.

`Script::flagScript(std::string const&)` is Script opcode 4. Its command string is five bytes:
- +1: signed 8-bit group;
- +2..+3: signed big-endian 16-bit bit index;
- +4: signed 8-bit operation.

The handler passes these values unchanged to EventFlag, ignores the return value, and returns synchronously to ScriptFunc. Thus the usual ScriptFunc command-cursor postamble advances the cursor.

For a valid group-2 address, any operation other than 3 enters the native common save tail: all sixteen Script group-2 words at +0x38 are copied to `SaveData::Skip +0x28`, followed by `SaveData::Skip::save()`. Group-2 check does not save. Groups 0 and 1 do not take this EventFlag-specific save path.

The supplied corpus census in MAP_EVENT_NOTES.md covers 1,290 opcode-4 commands in 66 sections: 552 group-0 clears, 641 group-0 sets, and 97 group-2 sets. No story labels are inferred for numeric bit positions.

## Portable implementation

The implementation is split across the existing EventFlag core and the Script/engine adapter:

- `core/events/native_event_flags.hpp`: shared word-group model and pure native operation projection.
- `core/script/script_event_runtime.hpp`: `ScriptEventRuntimeSnapshot::eventFlags` owns the 8+1+16 words. Because the Script snapshot already participates in `GameEngineGlobalsSnapshot`, the flag arrays survive GameEngine snapshot copy/restore.
- `core/script/script_event_flag_command.hpp`: five-byte opcode-4 decoder, signed extension, cursor validation, staged EventFlag mutation and group-2 persistence callback.
- `core/script/script_event_text_command.hpp`: router dispatches opcode 4 to `ScriptEventFlagCommandHost` before the generic fallback.
- `core/engine/game_engine_runtime.hpp`: `GameEngineHost::scriptEventFlagPersistenceHost()` supplies the optional persistence implementation; the engine's native EventCtrl builds and wires the flag command host. `lastNativeEventFlagCommandError()` exposes the explicit command/persistence failure reason.

The flag command returns synchronously (zero) on completed and native invalid-address paths. It does not write the Script command cursor itself, preserving ScriptFunc's common postamble.

The command host stages all three flag groups. For valid group-2 operations that require persistence, it sends the full post-mutation 16-word array to the persistence service first and publishes the staged EventFlag state only if the service reports success. Missing or failed persistence therefore leaves both the Script flag words and command cursor unchanged. Unsupported group-2 operations still take the native save tail for valid addresses, even though the bit array remains unchanged.

## Validation

Strict C++17 target:
- `tests/cpp/test_script_event_flag_command.cpp`: 11 groups covering five-byte decoding, signed group/index/operation, independent group capacities, group-2 post-mutation 16-word save, group-2 check no-save, unsupported operation save-tail, missing/failed persistence atomicity, invalid address, router dispatch, malformed command/cursor cases, and Script snapshot copy.
- `tests/cpp/test_game_engine_runtime.cpp`: 45 groups. New coverage exercises the command through the full `GameEngineRuntime::update → EventCtrl → router` path and verifies the injected GameEngineHost persistence service receives all sixteen words. The existing engine suspend round-trip test now checks all 25 EventFlag words.

GitHub Actions [#2058](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918799026) passed on exact main SHA `fa9cb097274e8766f321141a2b19e0af6b80409b`. All three jobs succeeded: `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. Native logs confirm `[PASS] 11 Script EventFlag command tests` and `[PASS] 45 GameEngineRuntime test groups`.

## Explicit integration boundary

The repository has no concrete `SaveData::Skip` class or save-file adapter. The current SDL3 application bridge delegates game-specific services to an injected `GameEngineHost`; it is not itself a SaveData implementation. Therefore the portable command path reports `group_two_persistence_host_missing` until the application supplies a host that performs both the native +0x28 copy and the SaveData save call. It does not silently treat an in-memory copy as durable persistence.

This means:
- opcode 4 decoding, flag operations, state ownership, ScriptFunc behavior, and error handling are implemented and CI-verified;
- durable group-2 save integration remains an external host responsibility until the save subsystem is available;
- the GameEngine update test uses a recording persistence host to verify ordering and all sixteen words, not to claim real disk persistence.

## Next bounded implementation

The native ConditionCheck type-1 path is now the next self-contained target. MAP_EVENT_NOTES.md establishes:
- IsEventAppear reads condition type from descriptor +7 and uses expression start +8;
- type 1 reads signed BE16 bit index from descriptor +8..+9;
- descriptor +10 low seven bits are the EventFlag group selector; its high bit is the expected boolean;
- ConditionCheck calls EventFlag with operation 3 and compares its 0/1 return against that high bit;
- the supplied 75 conditional appearance descriptors all use category 1, group 0, and bit indices in the documented small set.

Implement this from engine-owned Script EventFlag state in both EventDataInit and runtime EventCheck, while retaining the injected host path for other condition types and synthetic records without raw descriptor bytes. Do not invent labels for individual flag bits.
