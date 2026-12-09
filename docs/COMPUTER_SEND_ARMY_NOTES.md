# Native ComputerSendArmy selection and send path

This note records the ordinary computer-player army-send routine, not the separate ComputerInroad route-scoring model. The two functions use different candidate logic and must remain separate. ARMv6 and ARMv7 were compared instruction-by-instruction.

## 1. Entry gates and helpers

| Method | ARMv7 VA | ARMv6 VA | Role in this path |
|---|---:|---:|---|
| `ComputerSendArmy(int)` | `0x234CC` | `0x242E8` | Candidate collection, source/direction selection, random dispatch amount and send |
| `GetImportantBase(int)` | `0x19158` | `0x19D8C` | Selects one important BASE_DATA index from the candidate list |
| `GetBasePath(int,int,int)` | `0x11C58` | `0x1267C` | Returns a usable first direction toward a target, or -1 |
| `IsPassable(int,int,int) const` | `0x11124` | `0x11B08` | Tests one outgoing neighbor/route edge |
| `IsTroops(int,int,int,int) const` | `0x11200` | `0x11BE4` | Final sendability gate for the selected route direction |
| `Common::Random::operator()(int)` call | `0x23740` | `0x2455C` | One dynamic-bound draw, if the wrapper receives a positive bound |
| `SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` | Commits the army path segment and reservation |

All helper entry addresses in this table were checked against both symbolized executable slices.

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

The best-source scratch value starts at 100. For each passing source/direction pair, `GetBasePath` has just written its path-search metric (`localDistance[destination] + 1`) to `Game +0xA890`. ComputerSendArmy then compares that freshly written value with its stack-local best metric. A candidate replaces the current selection only when the saved best is **strictly greater** than the new path metric. On replacement the routine saves:
- the source BASE_DATA index;
- the `GetBasePath` route direction;
- the current `Game +0xA890` path metric.

This is minimum-path selection, not an AI aggression/priority weight. Since the local best starts at 100 and the comparison is strict, only a new path metric below 100 can replace it; equal metrics retain the earlier candidate in the ascending source scan. The ARMv7 comparator is at `0x236B0–0x236C8`; ARMv6 uses the same sequence at `0x244CC–0x244E4`. `GetBasePath`'s write is at ARMv7 `0x12114–0x12124` and the matching ARMv6 path uses the literal-pool offset `0xA890`. The same Game word is reused by `GameSceneInit`, StageAnimation and fade transition/draw paths, so it has context-dependent roles. The route-search and scene-transition uses are documented in [GAME_A890_SHARED_FIELD_NOTES.md](GAME_A890_SHARED_FIELD_NOTES.md). Do not model it as a persistent AI configuration field.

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

## 8. Remaining questions

1. The operational use of `Game +0xA890` is resolved: GetBasePath writes its local path metric +1, and ComputerSendArmy chooses the smallest passing metric with strict tie retention. The same word is reused for scene-transition/fade progress. Only the original source-level design rationale for sharing the member across these contexts remains unknown; see [GAME_A890_SHARED_FIELD_NOTES.md](GAME_A890_SHARED_FIELD_NOTES.md).
2. The full `GetImportantBase` candidate ranking, integer score formulas, both base-type pair tables, strict -1000 initial threshold and stable tie order are now documented in [GET_IMPORTANT_BASE_NOTES.md](GET_IMPORTANT_BASE_NOTES.md). The user-facing meaning of the raw general-data +0x0C value remains unknown.
3. `Game +0xA7F0` is the Free Map level/difficulty index 0–4, not an AI-only field. This method uses the selected difficulty as a strict in-flight army-count limit and in the random-bound multiplier; see [GAME_A7F0_AUDIT.md](GAME_A7F0_AUDIT.md) for its StageConfig/FreeModeData source and other consumers.
4. Full candidate scoring for `ComputerRetreat` and `ComputerAvoidBomb`, plus the accumulated integer passed from `ComputerInroad` to `ComputerUseItem`, remain separate tasks.


## 7. GetImportantBase: delegated base-ranking formula

The call at ARMv7 `0x235CC` / ARMv6 `0x243E8` is now decoded. `GetImportantBase(state)` ranks the entries already collected at Game +0xA898 and returns the original BASE_DATA index of the highest positive score.

| Helper / table | ARMv7 | ARMv6 | Recovered role |
|---|---:|---:|---|
| `GetImportantBase(int)` | `0x19158` | `0x19D8C` | Scores each candidate and chooses the maximum |
| `GetBaseNum(int) const` | `0x1363C` | `0x14094` | Returns the sum of the eight owned-base-type counts in STATE_DATA +0x64 |
| General-data row | `0xFDAF0` | `0xFFAF0` | Acting general ID selects a 0x14-byte row; field +0x0C supplies parameter `g` |
| Base-type weight table | `0xFDCB8` | `0xFFCB8` | Eight-byte rows indexed by candidate BASE_DATA +0x00; two integer weights are consumed |

The code uses signed integer arithmetic throughout. For the acting state's general-data field `g = generalDat[STATE_DATA[state].generalId].field(+0x0C)`, it precomputes:

```
g20 = trunc_toward_zero(g / 20)
g10 = trunc_toward_zero(g / 10)
g5  = trunc_toward_zero(g / 5)
halfOffset = trunc_toward_zero((g - 50) / 2)
```

For each candidate BASE_DATA index, in the order stored at Game +0xA898, it initializes the parallel score slot at Game +0xAA28 to zero and computes `sourcePower = GetBaseSolPow(candidate,state)`. It then checks all four numeric neighbor directions 0, 1, 2, 3 with `IsPassable(candidate,state,direction)`.

### 7.1 Neighbor contribution

For every passable direction, let `neighbor` be the linked BASE_DATA record and `owner = neighbor.BASE_DATA +0x04`.

- **Neutral neighbor (`owner == -1`):** calculate `neutralPower = GetBaseSolPow(neighbor,-1)`, then add:

  ```
  max(0, 10 + g20 - neutralPower)
  ```

- **Non-neutral neighbor on a different team:** first compare `STATE_DATA[owner].teamIndex` with `STATE_DATA[state].teamIndex`. Equal team indices contribute nothing. Otherwise calculate `ownerPower = GetBaseSolPow(neighbor,owner)` and add:

  ```
  max(halfOffset, 2 + g10 * (ownerPower - sourcePower))
  ```

  The multiplication and addition occur as signed 32-bit integer operations; `g10` and `halfOffset` are already truncated as shown above.

- **Non-neutral neighbor on the same team:** no contribution is added for that direction.

A candidate has a local “found a scoreable neighbor” flag. If no direction reaches either the neutral or different-team contribution branch (all directions are blocked or only same-team neighbors qualify), the routine applies this penalty once after the four-direction scan:

```
score[candidate] -= 20 + g5
```

This is not a penalty per blocked direction. It is the fallback when no scoreable neighbor was found at all.

### 7.2 Candidate-owner adjustments

After the neighbor scan:

- If the candidate base owner equals the acting state, the routine reads two integers from the compiled-in eight-byte row indexed by the candidate's base-type index, then adds:

  ```
  baseTypeWeight0[type] + baseTypeWeight1[type] * GetBaseNum(state)
  ```

  `GetBaseNum(state)` is not a raw soldier count. It sums all eight base-type count elements in `STATE_DATA[state] +0x64`. The two compiled-in row values are recorded as raw weights; their intended game-design names are not proven.

- Independently, if `IsUnion(candidateOwner,state)` succeeds, it adds:

  ```
  Game +0xA7F0 - 10
  ```

  This is the literal field expression used by the routine. Do not label +0xA7F0 as an aggression value or convert the adjustment into a percentage.

The own-base weight and union-owner adjustment are separate branches; an ordinary enemy or neutral candidate does not receive either adjustment unless the explicit ownership/IsUnion condition passes.

### 7.3 Choosing the important base

After all candidate scores are computed, the routine scans the score slots in candidate-list order:

- initial best score is 0;
- initial best list position is -1;
- a candidate replaces the current best only when its score is **strictly greater** than the best score;
- equal scores keep the earlier candidate;
- if every score is zero or negative, the function returns -1;
- otherwise it returns the BASE_DATA index stored at Game +0xA898 for the winning list position.

Thus the candidate priority is a signed sum of adjacent-neighbor contributions, an optional own-base type/count weight, an optional union-owner adjustment, and at most one no-qualifying-neighbor penalty. It is not a path-distance score. Path connectivity was already used while ComputerSendArmy built the candidate list and is separately used later to derive the dispatch direction toward the chosen important base.

### 7.4 ARMv6/ARMv7 agreement

Both slices use the same:
- acting-general lookup and signed division/truncation for `g20`, `g10`, `g5`, and `halfOffset`;
- four-direction passability scan and neutral/different-team/same-team branches;
- `GetBaseSolPow` arguments and the neighbor contribution formulas above;
- one-time penalty when no scoreable neighbor is found;
- candidate-owner base-type/count addition and IsUnion adjustment;
- strictly-greater-than maximum selection, candidate-list tie order, and -1 when no positive score exists.

The code addresses and compiled-in table base addresses differ by the expected ARM slice layout; the logic is the same.

