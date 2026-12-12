# Script expressionScript action 6 — portable runtime integration

Last updated: 2026-12-12

## Native contract

The native evidence is in `docs/MAP_EVENT_NOTES.md`, subsection “Writer 2: expressionScript action selector 6”, checked against both ARMv6 and ARMv7.

The five leading command fields are:
- byte +1: signed outer expression action selector; only value 6 accesses Script +0x78;
- bytes +2..+3: unsigned BE16 destination index, valid 0..19;
- byte +4: signed operation selector;
- byte +5: signed variable/immediate RHS selector; exactly 1 uses an expression variable;
- byte +6: signed expression-variable type when +5 == 1;
- bytes +7..+10: signed BE32 expression-variable argument or immediate RHS.

If +5 == 1, the RHS comes from `GetExpressionVariable(type, argument)`; otherwise it is the signed immediate at +7..+10. When signed byte +4 equals 3, native code calls `Common::Random(rhs + 1)` before outer action dispatch/destination validation. Action selector 6 uses operations 0 assign, 1 add, 2 subtract, 3 randomized assign; unsupported values do not write. The command returns synchronously, leaving the common ScriptFunc cursor postamble to advance +0x10C once.

All stores target one element of the twenty signed words at Script +0x78..+0xC4. The array begins uninitialized on fresh Game/Script construction until a writer or suspend restore supplies a value.

## Script-local RNG contract

`docs/BATTLE_RNG_STREAM_NOTES.md` establishes that Script's `Common::Rand` is a distinct local-linkage MT19937 object, not the Game stream. Its Common::Random operator returns 0 for bound <=0 without consuming MT output; for a positive bound it consumes exactly one raw MT19937 uint32 and returns `(output >> 4) % bound`.

The portable service `ScriptCommonRandomHost::nextScriptMt19937Output()` therefore supplies only the next raw word from Script's own MT stream. The portable command applies the native shift/modulo itself. No STL distribution, std::rand, deterministic bound, or Game-local RNG is used.

## Implementation

- `core/script/script_event_expression_command.hpp` implements `ScriptExpressionAction6CommandHost`.
- The handler accepts only opcode 3 / outer selector 6. Other expressionScript selectors are left to the existing generic command host.
- RHS evaluation occurs from the current Game/Map expression input set; the Script type-6 slots are refreshed from the live command snapshot on each invocation, so earlier action-6 writes in the same event are visible to later commands.
- Assignment establishes an unknown destination. Add/subtract require a known old value; otherwise the handler returns an explicit unavailable result without mutating slot/cursor.
- Add/subtract use unsigned-word arithmetic plus defined signed reconstruction to reproduce 32-bit wrap without C++ signed-overflow undefined behavior.
- For operation 3, signed rhs+1 uses 32-bit wrap. A non-positive bound returns zero without an RNG host or draw. A positive bound requires the injected Script-local RNG, consumes exactly one raw word, and applies `(output >> 4) % bound`. Missing host or missing raw output is an explicit no-mutation failure.
- Native ordering is preserved: RHS resolution and the +4==3 RNG step occur before destination bounds; thus randomized operation with invalid destination still consumes one positive-bound output and then performs no write.
- `ScriptEventTextCommandRouter` dispatches opcode 3 / selector 6 to the dedicated host and leaves other expression actions untouched.
- `GameEngineHost::scriptCommonRandomHost()` supplies the Script-local RNG service. `GameEngineRuntime::currentScriptExpressionVariableInputs()` builds expression sources from the same authoritative Game/Map state owners used by EventCheck. `runNativeEventCtrl()` constructs the action-6 host and exposes `lastNativeExpressionAction6Error()`.

## Validation

Strict C++17 target:
- `tests/cpp/test_script_expression_action6.cpp`: 14 groups covering immediate RHS, live type-6 RHS, other existing expression inputs, assign/add/subtract, signed wraparound, unknown RHS/destination, unsupported op, invalid destination, RNG transform, bound <=0 no-draw, missing RNG host, missing raw output, RNG-before-invalid-index ordering, cursor validation, and router fallback for other action selectors.
- `tests/cpp/test_game_engine_runtime.cpp`: 66 groups. New end-to-end coverage drives expression action 6 through GameEngineRuntime::update → EventCtrl → ScriptFunc → router; verifies ordinary write, injected Script RNG draw/value, and missing-RNG failure atomicity.
- Prior 20-slot optional ownership and 72-word suspend restore tests remain in the native progression suite.

GitHub Actions [#2250](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48966999354) passed on exact main SHA `6dbb079cddd060d96b72c385f1fe82e21c99477a`. All three jobs succeeded: `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. Native logs confirm `[PASS] 14 expressionScript action-6 command groups` and `[PASS] 66 GameEngineRuntime test groups`.

## Boundaries

This implements expressionScript outer selector 6 only. Other expressionScript actions remain on the fallback host. Opcode 5 `substituteScript` is a separate writer and requires its own BASE_DATA/Sally/ARMY_DATA producer inputs. It is not implemented here.
