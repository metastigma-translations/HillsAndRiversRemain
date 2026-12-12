# ConditionCheck category 0 — expression-variable owner audit

Last updated: 2026-12-12

## Confirmed native layout

The source evidence is recorded in `docs/MAP_EVENT_NOTES.md`, under “ConditionCheck — numeric condition-type dispatch” and “Command argument layout — opcode 3 (expressionScript)”.

When `IsEventAppear` dispatches ConditionCheck category 0, the condition payload begins at descriptor +8:

| Descriptor offset | Native type | Use |
|---:|---|---|
| +8 | signed 8-bit | first GetExpressionVariable type |
| +9..+10 | signed BE16 | first resolver argument |
| +11 | signed 8-bit | comparison: 0 ==, 1 !=, 2 <, 3 >, 4 <=, 5 >= |
| +12 | signed 8-bit | a second resolver is selected only when this equals 1 |
| +13 | signed 8-bit | second GetExpressionVariable type when +12 == 1 |
| +14..+17 | signed BE32 | second resolver argument when +12 == 1; otherwise the immediate second value |

The comparison uses signed integer operands. The exact +12 test is equality with 1; do not treat every nonzero byte as enabling the second lookup.

## Confirmed GetExpressionVariable dispatch

`Script::GetExpressionVariable(char type, int argument)` is documented at ARMv7 0x70240 and has the same selector layout in the inspected ARM slices:

| Signed type | Accepted argument | Native source |
|---:|---|---|
| 0 | 0 | `Game::getAliveStateCount()` |
| 0 | 1 | `Game::getTurnCount()` |
| 0 | 2 | `Game +0x10 / 30`, using native integer arithmetic |
| 1 | 0 | `Game::getNeutralBaseCount()` |
| 1 | 1..4 | `Game::getBaseCount(argument - 1)` |
| 2 | 0..4 | `Game::getSoldierCount(argument - 1)`; argument 0 selects neutral |
| 3 | passed through | `Game::getTeam(argument)` |
| 4 | passed through | `Game::getGeneral(argument)` |
| 5 | 0..2 | event army user, soldier, or destination base; returns 0 when no event army exists |
| 6 | 0..19 | Script-owned integer array at Script +0x78 |

Unsupported type/argument combinations return native zero. This is different from a missing *owner snapshot*: the portable integration must not silently map unavailable source data to zero unless that exact native branch is established for the input.

## Confirmed Script +0x78 producer/consumer relationship

The Script integer array at +0x78 is not hypothetical:

- Opcode 5 `substituteScript` stores its computed signed integer at the destination index in Script +0x78.
- Opcode 3 `expressionScript`, action selector 6, can assign/add/subtract an entry in the same 20-element array.
- `GetExpressionVariable(type=6, argument)` reads this array at indices 0..19.

This proves a concrete Script-owned expression-variable source for type 6 and an existing producer/consumer relationship. It does not supply the other type domains or justify assigning story meanings to the array slots.

## Current implementation boundary

No category-0 evaluator is added by this checkpoint. The next audit checks whether current `GameEngineRuntime` / `MapRouteRuntime` state contains sufficient, authoritative providers for types 0–5, and whether event-army getters can be backed without fabricating state.

The eventual portable resolver should be an explicit optional query for each source. A source may return:
- a proven numeric value;
- native zero for a confirmed native no-object/default branch;
- unavailable when the required Game-owned data is not present.

Do not infer `getTeam` or `getGeneral` from similarly named UI mappings, and do not infer alive-state count from ownership counts without tracing the native callee. Do not equate Script timer/field aliases until their width and call path are checked.



## Confirmed Game/MapRoute providers found in the repository

The owner search established these additional source-to-runtime correspondences:

- **Expression type 0, argument 1 — turn count:** the native table maps this to `Game::getTurnCount()`. The existing `GameEngineState::turnCountA7F8` field is already the optional projection of the native Game +0xA7F8 turn counter. This source can be read when that field is populated.
- **Expression type 1, argument 0 — neutral base count:** `getNeutralBaseCount()` is total occupied BASE_DATA records minus the sum of the four player-state base totals.
- **Expression type 1, arguments 1..4 — per-state base count:** `GetBaseNum(state)` sums the eight signed counters at each STATE_DATA +0x64..+0x83. `MapRouteRuntime` already owns the corresponding `StateBaseTypeCounters` object, initialized by the native MapData-load scan and updated by the confirmed SetBaseUser transition.
- **Expression type 3 — team ID:** the paired map-record note confirms `Game::getTeam(stateIndex)` reads that state's STATE_DATA +0x00 team index. `StateDataRuntime::teamIndex(state)` is the current optional read-only projection.
- **Expression type 4 — general ID:** the same note confirms `Game::getGeneral(stateIndex)` returns that state's STATE_DATA +0x14 word. `GameEngineState::stateGeneralIdsA14` is already optionally populated by the Free Map section regulation bit 0x02; complete imported STATE_DATA raw records also retain +0x14 and can back a raw accessor.
- **Expression type 2 — soldier count:** paired AddSoldier/GetSoldier notes establish that `GetSoldier(state)` scans all 100 BASE_DATA rows, skips only empty +0x00 == -1, adds the requested base soldier slot, and then scans all 30 ARMY_DATA rows adding +0x08 whenever ARMY_DATA +0x00 matches the requested state. `MapRouteRuntime::copyAddSoldierArmySnapshot()` already returns these owner/count pairs only when all 30 army rows are present. The expression dispatch maps argument 0 to state -1 (the native neutral soldier-count case) and arguments 1..4 to states 0..3. The five BASE_DATA slots are already retained by `BaseRuntimeState`.
- **Expression type 5 and type 6:** type 5 reads properties of the current event army, a Game-owned object not yet projected in `GameEngineState`. Type 6 reads Script +0x78; the native opcode-5 and expressionScript action-6 producers are known, but this array and those producer paths are not yet represented in the current Script runtime.

This means category 0 need not be all-or-nothing. The owner model can safely resolve types 0/1/2/3/4 only where the corresponding source inputs are present, and leave the remaining type0 selectors plus types 5/6 explicitly unavailable for the existing injected whole-predicate fallback. However, the Game +0x10 / 30 value (type0 argument 2) is not yet mapped to a distinct typed engine field; do not alias it to Script timer flags merely because of the embedded Script offset.

