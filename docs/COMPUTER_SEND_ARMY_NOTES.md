# Native ComputerSendArmy selection and send path

This note records the ordinary computer-player army-send routine, not the separate ComputerInroad route-scoring model. The two functions use different candidate logic and must remain separate. ARMv6 and ARMv7 were compared instruction-by-instruction.

## 1. Entry gates and helpers

| Method | ARMv7 VA | ARMv6 VA | Role in this path |
|---|---:|---:|---|
| `ComputerSendArmy(int)` | `0x234CC` | `0x242E8` | Candidate collection, source/direction selection, random dispatch amount and send |
| `GetImportantBase(int)` | `0x19158` | `0x19D8C` | Selects one important BASE_DATA index from the candidate list |
| `GetBasePath(int,int,int)` | `0x11C58` | `0x1267C` | Returns a usable first direction toward a target, or -1 |
| `IsPassable(int,int,int) const` | `0x11124` | `0x11F??` | Tests one outgoing neighbor/route edge |
| `IsTroops(int,int,int,int) const` | `0x11200` | `0x120??` | Final sendability gate for the selected route direction |
| `Common::Random::operator()(int)` call | `0x23740` | `0x2455C` | One dynamic-bound draw, if the wrapper receives a positive bound |
| `SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` | Commits the army path segment and reservation |

The helper addresses marked `??` should be filled only after a fresh symbol-entry check; the call targets and helper argument order are nevertheless visible in the ComputerSendArmy bodies. The ComputerSendArmy entry addresses and random-call addresses are exact.

At entry the routine:
1. Calls `GetFreeArmy()` and stores its result.
2. Calls `GetArmy(state)`.
3. Returns if `GetArmy(state) > Game +0xA7F0`. Equality is allowed; the native branch is strict greater-than.
4. Returns if the free army index is -1.

It then uses the shared candidate scratch fields `Game +0xA894` (count) and `Game +0xA898...` (candidate BASE_DATA indices).

## 2. First pass: build the input list for GetImportantBase

The routine scans BASE_DATA indices 0 through 99 in ascending order. For each record, let `owner = BASE_DATA[index] +0x04`.

- If `owner != state`, it calls `IsUnion(owner,state)`.
  - If the result is false (including a neutral owner of -1), the base index is appended directly to the candidate list.
  - If the result is true, the code checks the active state's `STATE_DATA[state] +0x04` head-base index. If that field is -1, the candidate is appended. Otherwise, it calls `GetBasePath(baseIndex, activeStateHeadBase, state)` and appends the candidate only when the result is not -1.
- If `owner == state`, the code performs the same active-state head-base check: a -1 head-base is accepted directly; otherwise, the base is appended only when `GetBasePath(baseIndex, activeStateHeadBase, state)` returns a non--1 direction.

The candidate index is appended to `Game +0xA898[count]`, then the count at `Game +0xA894` is incremented. The initial scan itself does not test the current-attack marker at BASE_DATA +0x1C; that check occurs in the later source-selection pass.

After this list is built, `GetImportantBase(state)` chooses one BASE_DATA index from the list. That return value is held as `importantBase`. The ranking calculation belongs to GetImportantBase; this note treats its return as a selected native base index and does not relabel its score as a player-visible priority or an economy value.

## 3. Second pass: select a source base and route direction

The routine scans all 100 source BASE_DATA indices in ascending order, skipping the one equal to `importantBase`.

A source is considered only when its active-attack marker `BASE_DATA[source] +0x1C` is -1. The routine then tests its four directional neighbor slots, in order 0, 1, 2, 3.

For each neighbor direction:
1. `IsPassable(source,state,neighborDirection)` must return true.
2. The neighbor BASE_DATA record is read from the matching +0x34/+0x38/+0x3C/+0x40 slot.
3. If the neighbor owner is -1, this owner/head-base comparison is bypassed.
4. If the neighbor owner is not -1, the neighbor owner's `STATE_DATA[owner] +0x04` head-base index must equal the active state's `STATE_DATA[state] +0x04` head-base index.
5. The routine calls `GetBasePath(source,importantBase,state)`. A result of -1 rejects this source/neighbor candidate.
6. It passes the **GetBasePath return value** (the route direction toward importantBase) to `IsTroops(source,state,pathDirection,1)`. The outer neighbor direction is only used for the IsPassable/neighbor-owner gate; it is not the direction stored for the final army.

The best-source scratch value starts at 100. A candidate replaces the current selection only when the saved value is strictly greater than the integer currently stored at `Game +0xA890`. On replacement the routine saves:
- the source BASE_DATA index;
- the `GetBasePath` route direction;
- the current `Game +0xA890` value.

This comparator must be described literally. `Game +0xA890` is also written/read by Game scene/fade paths: `GameSceneInit` initializes it to zero (ARMv7 store at `0x3810C`, ARMv6 at `0x39278`), fade-out increments it toward 38, and rendering uses it in fade presentation. Its use as the ComputerSendArmy comparison value is confirmed, but it is not established as a dedicated AI aggression/priority parameter. In the normal initialized value of zero, the strict comparison preserves the first qualifying candidate in scan order; nonzero values can change whether a candidate replaces the current choice. Do not rename this field as an AI score.

If no source/direction pair passes these gates, the stored source remains -1 and the routine returns without a random draw.

## 4. Random amount calculation

After a source/direction pair is selected, the routine reads:
- `sourceOwner = BASE_DATA[source] +0x04`;
- `sourceSoldiers = BASE_DATA[source] +0x08 + 4*state`.

It uses:
```
available = sourceSoldiers - (sourceOwner == state ? 1 : 0)
q = trunc_toward_zero(available * (5 - (Game +0xA7F0)) / 5)
randomLoss = Common::Random::operator()(q)
amount = available - randomLoss
```

The division by five is native signed integer truncation toward zero. ARMv7 uses the signed reciprocal sequence with literal `0x66666667`; ARMv6 uses the equivalent sequence. This is **division by 5**, not division by 3. The random bound in the earlier RNG call-site table was incorrect and must be corrected accordingly.

The subtraction of one is conditional on the source base being owned by the active state; if the source is owned by a different state, the complete active-state soldier slot is used. If `q <= 0`, the Random wrapper returns zero without advancing the Game-local MT stream. Otherwise it consumes exactly one output and applies the native `(output >> 4) % q` mapping. If `amount <= 0`, the routine returns.

There is no second random draw and no explicit post-random max/min clamp in this function.

## 5. Reservation test and send commit

The reservation check occurs **after** the random call and positive-amount check. The routine tests bit `1 << state` in the selected source's directional mask:
`BASE_DATA[source] +0x54 + 4*pathDirection`.

If that bit is already set, the routine returns. Therefore a positive-bound random draw can already have advanced the Game-local MT stream even though the direction reservation subsequently rejects the send.

When the reservation is clear, the routine initializes the selected free ARMY_DATA row:

| ARMY_DATA offset | Value |
|---:|---|
| +0x00 | active state index |
| +0x04 | selected `importantBase` index returned by GetImportantBase |
| +0x08 | calculated amount |
| +0x0C | source BASE_DATA index |

It subtracts `amount` from the source soldier slot `BASE_DATA[source] +0x08 + 4*state`, then calls `SetArmyMove(freeArmyIndex,pathDirection,true)` and refreshes sorted army data.

`SetArmyMove(...,true)` performs the dispatch-pool debit at BASE_DATA +0x8C+4*state, sets the directional reservation bit, builds the next path segment and runs its event check. ComputerSendArmy does **not** pre-debit the dispatch pool before the call. Unlike the separately reconstructed ComputerInroad path, this caller therefore has one source dispatch-pool debit, not the observed double debit.

## 6. RNG consumption summary and architecture agreement

For one reached ComputerSendArmy invocation:
- no free army, `GetArmy(state) > Game+0xA7F0`, no important base, or no eligible source/direction: no call to Random;
- after a selected source/direction: exactly one call to Random occurs;
- if its computed `q <= 0`, no MT output is consumed;
- if `q > 0`, exactly one Game-local MT output is consumed;
- a later occupied reservation bit does not undo that already-consumed output.

ARMv6 and ARMv7 agree on:
- the first-pass owner/IsUnion/head-base/GetBasePath candidate-list gates;
- the ascending 100-base and direction-0-to-3 scan order;
- the source +0x1C == -1 gate;
- the neighbor owner/head-base equality test;
- the GetBasePath-to-IsTroops route direction;
- the Game +0xA890 strict comparison;
- the conditional source-soldier minus-one rule;
- the signed division-by-five bound, random-before-reservation ordering, and final army-slot/state updates;
- the single dispatch-pool debit through SetArmyMove.

## 7. Remaining questions

1. The full purpose of the `Game +0xA890` field reuse in the AI comparator is unknown. Its scene/fade usage and its ComputerSendArmy comparator are both confirmed; do not infer an intended strategic meaning.
2. The ranking/weight formula inside `GetImportantBase` is a separate calculation. ComputerSendArmy's call and returned base index are confirmed, but this note does not claim that its internal ranking formula has been fully semantically named.
3. The semantic label for `Game +0xA7F0` is still not established. This method uses it as a strict in-flight army count limit and in the random-bound multiplier; other AI routines also use it.
4. Full candidate scoring for `ComputerRetreat` and `ComputerAvoidBomb`, plus the accumulated integer passed from `ComputerInroad` to `ComputerUseItem`, remain separate tasks.
