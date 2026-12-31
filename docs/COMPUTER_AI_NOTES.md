# Computer AI native notes

This note records native ARMv6/ARMv7 traces for `ComputerInroad(state, int&)` and `ComputerRetreat(state)`. It is not a generic strategy model. ComputerInroad's weighted enemy/neutral route scoring and ComputerRetreat's attacked-base evacuation logic are recovered. The ordinary computer send path is in [COMPUTER_SEND_ARMY_NOTES.md](COMPUTER_SEND_ARMY_NOTES.md), its delegated target ranking is in [GET_IMPORTANT_BASE_NOTES.md](GET_IMPORTANT_BASE_NOTES.md), and the Bomb-target evacuation path is in [COMPUTER_AVOID_BOMB_NOTES.md](COMPUTER_AVOID_BOMB_NOTES.md). The ComputerInroad → ComputerUseItem data flow is now resolved in section 8: the caller passes the active-attack-base garrison total, which feeds a difficulty-scaled Random(100) threshold for the Battle/Offense/Defense item-selection candidate. The raw 12×0x14-byte m_generalDat table, all 60 constant words, and the +0x0C/+0x10 caller formulas are now consolidated in [GENERAL_DATA_TABLE_NOTES.md](GENERAL_DATA_TABLE_NOTES.md); their player-facing semantic labels remain unknown. The operational Game +0xA890 path is now resolved: GetBasePath writes a path-search distance metric and ComputerSendArmy selects the smallest eligible metric; the same Game word is reused by scene-transition/fade progress. Only the original design rationale for sharing the member across these contexts remains unknown; see docs/GAME_A890_SHARED_FIELD_NOTES.md. `Game +0xA7F0` is now identified as the Free Map level/difficulty index 0–4; its source and other consumers are documented in [GAME_A7F0_AUDIT.md](GAME_A7F0_AUDIT.md).

## 1. Entry, caller, and ordering

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `ComputerInroad(int,int&)` | `0x23BD0` | `0x249F8` |
| `ComputerSendArmy(int)` | `0x234CC` | `0x242E8` |
| `IsTroops(int,int,int,int) const` | `0x11200` | `0x11BE4` |
| `SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` |
| `Common::Random::operator()(int)` call in ComputerInroad | `0x24A48` | `0x25870` |

`updateComputer()` visits entered state slots in order 0, 1, 2, 3, subject to its script, cooldown, active-state and ruined-state guards. Within one reached `ComputerFunc(state)`, the order is:

1. Optional `ComputerMoveHead` then `ComputerAvoidBomb`.
2. `ComputerInroad(state, int&)`.
3. `ComputerSendArmy(state)`.
4. `ComputerRetreat(state)`.
5. `ComputerUseItem(state, accumulatedValue)`.

The caller initializes the reference argument to zero. `ComputerInroad` adds soldier counts from bases whose `BASE_DATA +0x1C` is not -1. The resulting integer is passed later to `ComputerUseItem(state, int)`. This establishes the data flow, not the semantic meaning of that argument.

At entry, ComputerInroad obtains a free army slot and reads `GetArmy(state)`. It returns when the current value is greater than `Game +0xA7F0`, or when `GetFreeArmy()` returns -1. The comparison is strict: equality with the Game field is allowed.

## 2. Source-base candidate list

The routine scans all 100 BASE_DATA records in ascending index order. A base is placed in the temporary list at `Game +0xA898` when its soldier slot for the acting state (`BASE_DATA +0x08+4*state`) is positive. The list count is `Game +0xA894`.

For each listed base:

- If `BASE_DATA +0x1C != -1`, its acting-state soldier count is added to the caller's reference accumulator and this base is skipped by the route-score calculation.
- Otherwise, `GetBaseSolPow(base,state)` must be positive before the base can contribute a route score.
- The four numeric directions 0, 1, 2, 3 are considered separately and use `IsPassable(source,state,direction)`.

The per-candidate score scratch array starts at `Game +0xAA28`, indexed by position in the temporary source list. Each candidate score is initialized to zero and then adjusted by its directional neighbors.

## 3. Directional score calculation

For a candidate source and one passable direction, let:

- `S = GetBaseSolPow(source, actingState)`;
- `owner = destination.BASE_DATA +0x04`;
- `Powner = GetBaseSolPow(destination, owner)`;
- `Pstate = GetBaseSolPow(destination, actingState)`;
- `D = Powner - Pstate`;
- `delta = S - D`.

A target whose `BASE_DATA +0x2C` has bit `0x02` set is excluded. For a non-neutral target, the routine also excludes it when `STATE_DATA[owner].teamIndex` equals `STATE_DATA[actingState].teamIndex`. This is the native team-index equality check; do not replace it with an invented recursive alliance rule.

For a **neutral target** (`owner == -1`), the candidate score receives:

`max(0, delta)`.

For a **non-neutral target on another team**, the routine reads the integer at:

- table: `Scene::Game::m_generalDat`;
- row: `STATE_DATA[actingState] +0x14` (the general/character ID);
- row stride: `0x14` bytes;
- field: row offset `+0x0C`.

Call this table value `g`. The directional score adjustment is:

```
if delta > 0:
    k = max(150, 100 + g)
else:
    k = max(150, 200 - g)

score[sourceCandidate] += trunc_toward_zero(delta * k / 100)
```

The signed multiply-high sequence uses the native reciprocal for division by 100 and a sign correction, giving signed integer division truncated toward zero. The same structure is repeated for all four directions. The table is a native static object, not a guessed tuning parameter: its ARMv7 address is `0xFDAF0`, and its ARMv6 address is `0xFFAF0`. The meaning/name of the selected +0x0C field is not established; it is safest to refer to it as the per-general table value `g`.

This explains the directional score contribution but does not rename `Game +0xAA28` as a user-facing priority, difficulty or aggression field. It is a temporary score accumulator used by this routine.

## 4. Selecting a source and direction

After all candidate scores are computed, the routine evaluates candidates in the original ascending BASE_DATA scan order. The global best score starts at zero. A candidate is only considered as the new best when its score is **strictly greater** than the current best; equal scores retain the earlier candidate.

For a candidate source, directions are again checked 0 through 3. Each direction must pass `IsTroops(source, actingState, direction, 1)`. In this path IsTroops incorporates the Hold counter (`STATE_DATA +0x4C)), route passability, and the per-direction outgoing reservation mask at `BASE_DATA +0x54+4*direction`. The target is again rejected if its `+0x2C & 0x02` flag is set; a non-neutral target with the same teamIndex is also rejected.

The routine computes a separate route-eligibility surplus:

- Neutral destination: `sourceSoldiers[actingState] - destinationSoldiers[neutralSlot]`.
- Non-neutral destination on another team: `trunc_toward_zero(3 * (sourceSoldiers[actingState] - destinationSoldiers[owner]) / 2)`.

The best surplus starts at 1 and is replaced only by a strictly larger value. Thus a route must produce a surplus greater than 1 to become eligible; ties preserve the earlier direction. The chosen surplus is used to qualify and choose a direction. It is **not** the final army size; that is computed separately below.

The winning source is therefore the eligible source with the highest accumulated directional score, with the original scan order breaking score ties. Within that source, the earliest direction with the largest qualifying surplus wins.

## 5. Final dispatched amount and RNG bound

After a winning source/direction is found, the routine gets the direction's destination base and computes the random bound from the destination power and `d = Game +0xA7F0`.

```
p = GetBaseSolPow(destination, destinationOwner)

m = p + 2*d + trunc_toward_zero(d*p / 8)

if destination.BASE_DATA +0x1C == actingState:
    m -= destinationSoldiers[actingState]

q = trunc_toward_zero(m / (d + 1))
u = Common::Random::operator()(q)
rawAmount = m + trunc_toward_zero(q / 2) - u
```

The signed division by 8 is implemented with an add-7 correction for negative products before arithmetic shift. The division by `d+1` is native signed integer division. The half-`q` term uses a sign correction before arithmetic shift, matching truncation toward zero. If `q <= 0`, the Random wrapper returns zero without consuming an MT output; otherwise it consumes exactly one output and returns `(output >> 4) % q`.

The proposed amount is clamped as:

```
amount = min(max(2, rawAmount), sourceSoldiers[actingState] - 1)
```

If the result is not positive, the routine returns without creating the army. The upper bound leaves at least one soldier in the source base.

## 6. State writes and the repeated dispatch-pool debit

For a successful ComputerInroad send, before calling SetArmyMove the routine writes the selected ARMY_DATA row:

- `+0x00 = actingState`;
- `+0x04 = -1`;
- `+0x08 = amount`;
- `+0x0C = source BASE_DATA index`.

It then subtracts `amount` from the source soldier slot and also subtracts `amount` from the same source dispatch-pool slot at `BASE_DATA +0x8C+4*actingState`. It calls `SetArmyMove(armyIndex, direction, true)`.

SetArmyMove independently reconstructs the same source BASE_DATA record from ARMY_DATA +0x0C, reads owner/state from ARMY_DATA +0x00, and unconditionally subtracts ARMY_DATA +0x08 from that same dispatch-pool slot. It then clears the matching pending-send slot at `BASE_DATA +0xA0+4*actingState`. The optional `true` branch separately sets the direction reservation bit and calls EventCheck; the dispatch-pool subtraction is outside that optional branch.

**Observed native result:** this ComputerInroad path subtracts the dispatched amount from the same dispatch-pool slot twice, once in ComputerInroad and once in SetArmyMove. ARMv6 and ARMv7 both show the same source pointer, state index and amount through both writes. This is a confirmed instruction/data-flow observation, not a conclusion that the original developers intended it or that it is harmless. Preserve it as an anomaly until a captured runtime state or a wider caller invariant explains it.

Comparison paths are useful:

- `ComputerSendArmy` also debits the source soldier slot before SetArmyMove, but does not pre-debit `BASE_DATA +0x8C`; SetArmyMove performs the dispatch-pool debit once.
- Manual `troop(direction)` reaches SetArmyMove after the pending-send gauge is positive; SetArmyMove performs its dispatch-pool debit once.

Thus the duplicate dispatch-pool write is specific to the traced ComputerInroad caller path, not a universal SetArmyMove behavior.

## 7. What remains unresolved

1. The semantic label for `m_generalDat[generalId] +0x0C` is not established. Its exact row values and use in both ComputerInroad and GetImportantBase signed integer score formulas are documented in [GENERAL_DATA_TABLE_NOTES.md](GENERAL_DATA_TABLE_NOTES.md).
2. The former ComputerInroad accumulator question is now resolved in section 8 below: it is a sum of acting-state garrisons at candidate bases with an active attack marker, and it scales the Random(100) threshold in the combat-bonus item-selection branch of ComputerUseItem(state,int). The threshold's exact formula, denominator and effect-timer deductions are recorded there.
3. `ComputerSendArmy`'s source candidate collection, direction gates, GetBasePath-to-IsTroops route, exact divide-by-five random bound, draw-before-reservation ordering and single dispatch-pool debit are in [COMPUTER_SEND_ARMY_NOTES.md](COMPUTER_SEND_ARMY_NOTES.md). Its delegated GetImportantBase ranking, both integer weight tables and tie behavior are in [GET_IMPORTANT_BASE_NOTES.md](GET_IMPORTANT_BASE_NOTES.md). The Game +0xA890 comparator design intent remains unknown. ComputerAvoidBomb's complete entry random threshold, Bomb target/counter matching, owned-base scan, nearest eligible direction, source troop/debit sequence and duplicate dispatch-pool debit are in [COMPUTER_AVOID_BOMB_NOTES.md](COMPUTER_AVOID_BOMB_NOTES.md).
4. **Fresh Free Map `Game +0xA82C` is resolved and `SetFreeItem` is now implemented.** On a new Free Map start, `startFreeGame(FreeModeData const&)` copies `FreeModeData +0x08` into `Game +0xA82C` before the first `SetFreeItem(state)` call. The unmodified StageConfig fallback is 2; TeamConfig's later `FixCondition::getInitItem` override yields map 11 → 0, map 18 → 3 and map 31 → 0. The SDL viewer seeds those defaults because it skips the original StageConfig count screen; a user-adjustable StageConfig count is not exposed yet. The separate native resume path remains unsafe: `GameStart(true)` reaches `SetFreeItem` before suspendLoad restores saved vector entry 29, and the newly allocated Game constructor leaves +0xA82C outside its explicit fills. Do not apply fresh-start defaults to that pre-restore resume read. See [GAME_A82C_INITIALIZATION_NOTES.md](GAME_A82C_INITIALIZATION_NOTES.md).
5. The outer render/scene process path and internal per-update ordering are documented in `docs/GAME_UPDATE_DISPATCH_NOTES.md` and `docs/BATTLE_RNG_STREAM_NOTES.md`; the actual drawView callback frequency and exact runtime RNG replay remain unproven.
6. Exact runtime RNG replay, captured battle fixtures, complete turn-state reconstruction and exhaustive Sally invalidation proof remain open.

ARMv6 and ARMv7 agree on the candidate order, score branches, random-bound arithmetic, amount clamp, and duplicate dispatch-pool debit. Their addresses and static `m_generalDat` base differ as recorded above.


## 7. ComputerRetreat: evacuating an attacked owned base

`ComputerRetreat(state)` is a distinct evacuation path. It does not choose an enemy target and it does not use ComputerInroad's weighted enemy-base score. It scans the acting state's own bases, looks for a base with an active attacker marker, and attempts to move almost all soldiers from that source to the strongest reachable friendly/union destination according to `GetBaseSolPow`.

### Entry points and cross-slice addresses

| Method / site | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `ComputerRetreat(int)` | `0x22F80` | `0x23D94` |
| `MakeBaseList(int)` | `0x123D8` | `0x12E0C` |
| `GetFreeArmy() const` | `0xFC38` | `0x10610` |
| `GetArmy(int) const` | `0xFAC4` | `0x1049C` |
| `GetBaseSolPow(int,int) const` | `0x18ED4` | `0x19B04` |
| `IsPassable(int,int,int) const` | `0x11124` | `0x11B08` |
| `IsUnion(int,int) const` | `0x10044` | `0x10A1C` |
| Game-local `Random(200)` call | `0x23474` | `0x24288` |
| `SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` |
| `updateSortedArmyData()` | `0x181E0` | `0x18DE8` |

Both slices implement the same candidate scan, probability gate, source/route predicates, direction tie order, army-row writes, and call sequence. Only the instruction addresses differ.

### 7.1 Candidate source list and per-base random gate

At entry the function calls `MakeBaseList(state)`. That helper scans the 100 BASE_DATA records and appends each record whose owner field at +0x04 equals the requested state. It writes the resulting indices to the temporary list beginning at `Game +0xA898`; its count is `Game +0xA894`. There is no additional base-type filter in this list builder.

For each listed source index, in list order, ComputerRetreat:

1. Calls `GetFreeArmy()` and `GetArmy(state)`.
2. Skips the candidate when `GetArmy(state) > Game +0xA7F0`. Equality is allowed; the native comparison is strict greater-than.
3. Skips the candidate without a random draw when `GetFreeArmy()` returned -1.
4. Otherwise consumes one Game-local `Random(200)` output and compares it with a per-general integer threshold:
   - obtains the general ID from `STATE_DATA[state] +0x14`;
   - indexes a 0x14-byte general-data row by that ID;
   - reads the integer at row offset +0x10;
   - continues evaluating this source only when `randomValue < row[+0x10]`.

The native path does not clamp the +0x10 threshold in this function. Since the Random wrapper returns values 0..199 for bound 200, preserve the literal comparison; do not rename the value to a percentage or assume its valid data range without the table/data audit.

**RNG consequence:** this random gate is reached before the source's +0x1C attacker-marker test. Therefore, for every listed owned base, one draw is consumed when a free ARMY_DATA row exists and the current army count is within the limit—even if that base later turns out not to be under attack or has no eligible retreat route. No draw is consumed when the army count is already above the limit or no free army row exists.

### 7.2 Source must be under attack and numerically threatened

After the random gate, the source BASE_DATA record must have `+0x1C != -1`. This is the runtime active-attacker-state marker documented in MAP_RECORD_NOTES; -1 means no active attacking state is recorded there.

The source's own soldier slot for the acting state is read from:

`source.BASE_DATA +0x08 + 4*state`.

It must be strictly greater than 1. The routine also requires the signed result of this exact native expression to be negative:

```
GetBaseSolPow(sourceBase, state)
    + source.BASE_DATA.soldiers[state] < 0
```

The implementation uses ARM `CMN` on those two values followed by a positive-or-zero branch to reject the candidate. Keep the signed addition and strict `< 0` condition as written. The code does not merely test that the source has an attacker marker, nor does it test a generic soldier percentage.

`GetBaseSolPow` is the native helper used for the comparison. It calculates a state-relative base strength from the base owner's soldier slot (neutral slot 4 for owner -1), applies the applicable `GetSolPow` coefficient, includes direct union partners when their entered-state bits and `IsUnion` checks pass, and accounts for the active-attacker-state contribution at BASE_DATA +0x1C. For the retreat decision, preserve the helper's output rather than replacing it with a guessed “HP”, “defense”, or simple raw troop total.

### 7.3 Destination scan and direction selection

The function examines directions in numeric order 0, 1, 2, 3. For each direction:

1. `IsPassable(sourceBase,state,direction)` must return true.
2. The corresponding source outgoing-reservation mask at `BASE_DATA +0x54 + 4*direction` must not contain bit `1 << state`.
3. The destination index is read from the matching neighbor field at `BASE_DATA +0x34 + 4*direction`.
4. The destination owner at +0x04 must either equal `state` or pass `IsUnion(destinationOwner,state)`. An ordinary neutral base is not accepted by this owner/union gate.
5. The candidate destination is scored with `GetBaseSolPow(destinationBase,state)`.

The best score starts at zero and the best direction starts at -1. The first direction is accepted only when its score is positive; directions 1–3 replace the best only when their score is **strictly greater** than the current best. Equal scores therefore retain the earlier direction. A route is committed only if a direction was found.

This path does not reuse ComputerInroad's `m_generalDat[generalId] +0x0C` direction weighting or its enemy/neutral target score. Retreat picks among own/union destinations by the native `GetBaseSolPow` result, with reservation and passability gates.

### 7.4 Army creation and source debit

For a successful retreat, the function initializes the selected free ARMY_DATA row:

- `+0x00 = state`;
- `+0x04 = -1`;
- `+0x08 = sourceSoldiers[state] - 1`;
- `+0x0C = source BASE_DATA index`.

It then writes the source soldier slot to the remainder after subtracting the new army amount. Because the dispatched amount is exactly `sourceSoldiers[state] - 1`, the source retains one soldier.

Finally it calls:

```
SetArmyMove(freeArmyIndex, selectedDirection, true)
updateSortedArmyData()
```

SetArmyMove performs the route/neighbor/progress setup, sets the corresponding outgoing reservation bit, and debits the source dispatch pool. ComputerRetreat does not pre-debit `BASE_DATA +0x8C` before this call; this differs from the confirmed duplicate dispatch-pool debit in ComputerInroad. The source soldier-slot reduction is performed by ComputerRetreat itself, while the dispatch-pool reduction is performed by SetArmyMove.

After this success path the outer candidate loop continues to its next list entry. It reacquires the free army slot and current `GetArmy(state)` count for that next candidate, so the routine is not hard-coded to create only one retreat army per invocation. The strict `GetArmy > Game +0xA7F0` guard is re-evaluated for each candidate.

### 7.5 What is established and what remains unnamed

Confirmed in ARMv6 and ARMv7:
- MakeBaseList is an owner-equality scan over the 100 BASE_DATA records.
- A free army row and the Game +0xA7F0 army-count limit gate the per-source random draw.
- The probability draw uses bound 200 and compares against the acting general's raw general-data row +0x10 integer.
- The source must have BASE_DATA +0x1C != -1, more than one soldier in the acting state's slot, and a negative signed sum of GetBaseSolPow(source,state) plus that soldier slot.
- All four direction slots use IsPassable, the corresponding outgoing reservation bit, and a same-owner-or-IsUnion destination gate.
- Destination scores use GetBaseSolPow and strict greater-than, so the earliest direction wins ties.
- A successful retreat moves sourceSoldiers[state]-1 and leaves one soldier at the source, then delegates route setup and dispatch-pool debit to SetArmyMove.

Not named by this trace:
- the player-facing meaning of the general-data +0x10 probability threshold;
- the semantic label, unit, or interpretation of the signed GetBaseSolPow balance used by the source gate and destination ranking;
- any intended design rationale for retaining exactly one source soldier.

The native arithmetic and branch conditions are recovered; the labels above deliberately remain at the level supported by the code.

## 8. ComputerInroad accumulator → ComputerUseItem combat-item gate

The second argument passed from ComputerFunc(state) into ComputerUseItem(state,int) is now traced end-to-end in both ARM slices. It is neither an item ID nor a count of ARMY_DATA rows. It is a soldier total accumulated by ComputerInroad and subsequently used as an input to one probability threshold in the combat-bonus item-selection path.

### 8.1 Initialization and call order

ComputerFunc(state) allocates one stack-local integer, initializes it to zero, then passes its address as the second argument to ComputerInroad(state,int&). After that call returns, it calls ComputerSendArmy(state), then ComputerRetreat(state), then loads the same local integer and passes it by value to ComputerUseItem(state,int).

| Function / operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| ComputerFunc(int) entry | 0x2545C | 0x26298 |
| Zero local accumulator | 0x254B0–0x254B8 | 0x262EC–0x262F4 |
| Call ComputerInroad(state, int&) | 0x254C0 | 0x262FC |
| Load accumulator and call ComputerUseItem(state,int) | 0x254E4–0x254E8 | 0x26320–0x26324 |
| ComputerInroad(int,int&) entry | 0x23BD0 | 0x249F8 |
| ComputerUseItem(int,int) entry | 0x1A324 | 0x1AF74 |

This ordering is material: the integer is computed during ComputerInroad and held unchanged while ComputerSendArmy and ComputerRetreat run. It is not recomputed after those two routines.

### 8.2 Exact accumulation in ComputerInroad

ComputerInroad first builds the source-candidate list from BASE_DATA records whose soldier slot for the acting state is positive. While walking that list, it tests each candidate's BASE_DATA +0x1C word:

- If BASE_DATA +0x1C == -1, the base continues into the route-score calculation and does not add to this accumulator.
- If BASE_DATA +0x1C != -1, ComputerInroad reads the acting state's soldier slot at BASE_DATA +0x08 + 4*state and adds that integer through the caller-supplied reference.

Thus, for acting state s, the accumulated input is:

A[s] = sum(BASE_DATA[b].soldier[s] for b in the ComputerInroad source-candidate list where BASE_DATA[b].activeAttackingState != -1).

The candidate list itself was built using the positive-soldier test for that same state. The accumulator therefore sums positive acting-state soldier counts at candidate bases whose +0x1C attack-state marker is active. It does not sum army records, route scores, or the number of armies in transit. BASE_DATA +0x1C is the transient active attacking-state index documented in MAP_RECORD_NOTES.md.

### 8.3 How ComputerUseItem uses the argument

At ComputerUseItem(state,int) entry the second argument is copied to r6 and retained until the probability calculation at the addresses below. This incoming value is read once in the function body, as the multiplier in:

threshold = trunc_toward_zero(A[state] * (40 + 4*d) / totalSoldiers)

Then the native code applies three fixed deductions:

- If STATE_DATA[state].+0x3C[3] > 0 (Defense active), subtract 10.
- If STATE_DATA[state].+0x3C[2] > 0 (Offense active), subtract 10.
- If STATE_DATA[state].+0x3C[1] > 0 (Battle active), subtract 10.

Here d = Game +0xA7F0, and totalSoldiers = GetSoldier(state). The function then calls Common::Random::operator()(100) and accepts this candidate only when threshold > randomResult. If accepted, it resolves the candidate prepared by the preceding category-3/2/1 inventory and active-effect checks through GetItemIndex(state,candidate), then writes the returned raw inventory slot to STATE_DATA +0x18. The parameterless ComputerUseItem() path later consumes that selected-slot override and performs the actual IsItemUse/item-application flow. A failed comparison does not write this combat-candidate override.

This is a specific selection gate for the Battle/Offense/Defense candidate path, not a global multiplier over every AI item category. The other item paths in ComputerUseItem have their own independent gates and random draws. In particular, do not claim that this accumulator directly chooses a Teleporter destination or the item ID.

### 8.4 GetSoldier denominator

GetSoldier(state) for state indices 0–3 sums:
1. the acting state's soldier slot across each occupied BASE_DATA record; and
2. ARMY_DATA +0x08 for each army row whose owner at ARMY_DATA +0x00 equals the acting state.

The denominator therefore includes both garrisoned and in-flight soldiers. The numerator is narrower: it counts only the acting state's garrisons at ComputerInroad candidate bases with BASE_DATA +0x1C != -1. This defines the ratio used by the threshold without relabeling it as a count of moving armies.

### 8.5 Arithmetic and RNG boundaries

- Game +0xA7F0 is the Free Map difficulty index: 0 Easy, 1 Normal, 2 Hard, 3 Harder, 4 Hardest. The multiplier 40 + 4*d is therefore 40, 44, 48, 52 or 56 respectively.
- The division is native signed integer division (___divsi3), truncating toward zero. It is not floating-point division.
- The threshold is not clamped to 0–100 in this sequence. The signed result is compared directly to Random(100).
- The comparison is strict: equality fails. Since the Random result is in 0..99, a threshold <= 0 always fails; a threshold > 99 always passes.
- Random(100) consumes one Game-local MT output when this instruction is reached.
- The active-timer deductions occur after the ratio is calculated, and each eligible timer subtracts exactly ten regardless of its positive magnitude.

### 8.6 ARMv6/ARMv7 agreement and addresses

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| ComputerInroad attack-marker test BASE_DATA +0x1C | 0x23CB0–0x23CD0 | 0x24AD8–0x24AFC |
| ComputerFunc accumulator zero / Inroad call | 0x254B0–0x254C0 | 0x262EC–0x262FC |
| ComputerFunc forwards same local value to ComputerUseItem | 0x254E4–0x254E8 | 0x26320–0x26324 |
| Difficulty multiplier and incoming accumulator multiply | 0x1A73C–0x1A750 | 0x1B38C–0x1B3A0 |
| GetSoldier(state) denominator call | 0x1A754–0x1A764 | 0x1B3A4–0x1B3B4 |
| Active timer deductions, indices 3/2/1 | 0x1A770–0x1A7E0 | 0x1B3C0–0x1B430 |
| Random(100) and strict comparison | 0x1A7E4–0x1A7EC | 0x1B434–0x1B43C |
| Selected-slot override write after success | 0x1A7F0–0x1A810 | 0x1B440–0x1B460 |
| GetSoldier(int) entry | 0x130DC | 0x13B24 |

Both slices agree on the accumulator source, zero initialization, call order, difficulty multiplier, GetSoldier denominator, timer deductions, Random bound and strict threshold comparison. The value is accurately described as the active-attack-base garrison total; preserve the raw summation source and integer formula rather than substituting total ARMY_DATA troops or a generic item-use probability.

### 8.7 Confirmed GetItemIndex and implemented combat-bonus selection substep

The original universal Mach-O was checked in both ARMv6 and ARMv7 slices. The `GetItemIndex(state,itemID)` helper agrees in both slices:

- It first returns -1 when `STATE_DATA[state] +0x18 != -1`.
- It next returns -1 when `STATE_DATA[state] +0x24` holds a positive ComputerUseItem cooldown. The parameterless routine decrements this value toward zero on each pass; see §8.8.
- Otherwise it computes signed `itemID % 10`, scans the five raw inventory words at `STATE_DATA +0x28..+0x38` in slot order, compares each signed `storedItemID % 10`, and returns the first matching raw slot 0..4. No compacted inventory index is used.
- Address correction: ARMv7 `GetItemIndex` starts at 0xFE44 (not 0x1FE44; that extra leading `1` was a transcription error in this checkpoint); ARMv6 starts at 0x1081C. `ComputerUseItem(state,int)` enters at ARMv7 0x1A324 and ARMv6 0x1AF74. The category-3/2/1 candidate flow and combat-bonus arithmetic agree between slices.

The portable engine now implements only the category-3/2/1 combat-bonus selection substep, under the precondition that the preceding category-4 Hold logic did not already select or write an item slot:

1. It checks effect counters in native order 3, 2, 1. A category is eligible for item lookup only when its timer equals zero. A found later candidate replaces an earlier one, so category 1 has final priority over 2 and 3.
2. With a candidate, it calculates `trunc_toward_zero(accumulator * (40 + 4*d) / GetSoldier(state))`, then subtracts 10 for each positive timer among indices 3, 2 and 1.
3. It consumes one Game-local `Random(100)` and accepts only when `threshold > roll`. Equality fails. The accepted path repeats `GetItemIndex(state,selectedItemID)` and writes that raw slot (including the native -1 return) to +0x18.
4. No category-3/2/1 candidate means this substep returns before GetSoldier or Random(100); the Game-local MT stream remains untouched.

`GetSoldier(state)` reuses the already implemented native projection: all occupied BASE_DATA garrisons for the state plus ARMY_DATA +0x08 from each row whose owner is the state. The portable engine preserves 32-bit multiplication wrap and signed division truncation, and refuses zero/overflow division rather than invoking undefined C++ behavior.

Regression uses Game seed 0. The accepted case has numerator 400, GetSoldier 25, threshold 16 and roll 2; the equality case has threshold 2 and roll 2 and therefore does not write +0x18; a positive cooldown at +0x24 blocks GetItemIndex and preserves the RNG snapshot. Both ARM slices agree on the arithmetic, timer order, helper checks, strict comparison and selected-slot write.

**Scope boundary — not full ComputerUseItem:** the preceding category-4 Hold branch, later item selection/application paths, parameterless `ComputerUseItem()`, and automatic `ComputerFunc` cadence remain open. This substep must not be used as evidence that the whole AI item path is complete.
### 8.8 Parameterless ComputerUseItem: confirmed cooldown and candidate selection

The paired ARMv6/ARMv7 `Scene::Game::ComputerUseItem()` routine is ARMv7 `0x19E3C` / ARMv6 `0x1AA80`. Its entry performs the following identical work for STATE_DATA rows 0, 1, 2 and 3:

- Read raw `STATE_DATA[state] +0x24`, subtract one, and store `max(oldValue - 1, 0)`. This is the ComputerUseItem cooldown counter; the `GetItemIndex` gate is therefore specifically a positive-cooldown rejection, not an unexplained opaque condition.
- If `STATE_DATA[state] +0x18 != -1`, read the selected raw inventory slot at `+0x28 + 4*(+0x18)` and call `IsItemUse(itemID,state,STATE_DATA[state]+0x1C)`. Only a passing predicate adds that state to the local candidate list.
- If the candidate list is empty, the function skips the random draw. Otherwise it calls the Game-owned `Common::Random(candidateCount)` exactly once and selects one state.
- For the selected state, store `4*(4-difficulty)` at `STATE_DATA +0x24` (16,12,8,4,0 for difficulty0..4), and copy its `STATE_DATA +0x1C` selected target base to `Game +0xA888`.
- Item category is the selected item ID modulo10. Category6 enters the Teleporter path (`GetFreeArmy`, then `IsTeleport(state,source,destination)` and the provisional ARMY_DATA/debit sequence); other categories proceed to `setProcess(13)` and `ItemUsed::show(...)`.
- On every exit path, clear `STATE_DATA[state] +0x18` to -1 for all four state rows. This includes no-candidate and failed Teleporter attempts.

The old generic `kComputerItemSelectionGateWordOffset`/accessor name has been corrected in code to `kComputerItemCooldownOffset`/`nativeComputerItemCooldown` now that the paired no-argument routine confirms decrement/reset behavior. The value is still accessed as a raw integer; the current tests do not yet model the full once-per-update no-argument routine.

Address checkpoints: ARMv7 cooldown decrement for STATE_DATA[0] `0x19E68–0x19E98`, candidate random `0x1A058–0x1A064`, selected cooldown write `0x1A084–0x1A09C`, final +0x18 clears `0x1A2C8–0x1A30C`; ARMv6 equivalents `0x1AAA8–0x1AAD8`, `0x1AC9C–0x1ACA8`, `0x1ACC4–0x1ACDC`, and `0x1AF0C–0x1AF50`. The same control flow and operands are present in both slices.

### 8.9 IsItemUse availability predicate — implemented

`Game::IsItemUse(itemID,stateIndex,baseIndex)` behavior is already documented in `docs/ITEM_SELECTION_NOTES.md` and is now exposed as `nativeIsItemUse()` in `core/game/computer_ai_runtime.hpp`:

| Category (`itemID % 10`) | Availability rule |
|---|---|
| 0–4 | Always available. |
| 5 Shield / 9 Draft | Selected base is occupied and owned by the requesting state. |
| 6 Teleporter, requesting state is active | At least one occupied base owned by that state has dispatch-pool slot `+0x8C + 4*state > 1`. |
| 6 Teleporter, requesting state is not active | Selected base is occupied and owned by that state, and its soldier slot for the state is `> 1`. |
| 7 Bomb | Selected base is occupied; `STATE_DATA +0x08 == -1`; base owner differs from requester; and `IsUnion(baseOwner,requester)` is false. |
| 8 Field HQ | Selected base is occupied and owned by requester; `STATE_DATA +0x10 == -1`; selected base differs from `STATE_DATA +0x04` main-head base. |

For the active Teleporter branch the helper requires a complete native BASE_DATA snapshot before scanning dispatch pools; it does not treat the runtime's default zeroes as confirmed data. Missing required state/team/base inputs return an explicit unknown status rather than inventing an availability result. Regression covers ordinary ownership, Bomb pending/union gates, Field-HQ target/head gates, both Teleporter branches, and missing raw BASE_DATA.

**Implementation boundary:** the helper is only the availability predicate. The parameterless `ComputerUseItem()` candidate list/random selection/cooldown pass, `IsTeleport`, Teleporter ARMY_DATA creation and dispatch debits, `setProcess(13)`, and `ItemUsed::show()` are not yet connected as one runtime operation. Do not equate predicate coverage with complete item use.
### 8.10 Parameterless ComputerUseItem cooldown/candidate pass — implemented

`GameEngineRuntime::runNativeComputerUseItemSelectionPass()` implements the parameterless `ComputerUseItem()` cooldown/candidate pass using the paired ARMv6/ARMv7 trace from §8.8 and `nativeIsItemUse()` from §8.9. Its four STATE_DATA rows can be read from either a complete raw 0xAC image or the narrower typed owner used by fresh Free Map: five inventory words, +0x18 selected-slot override, +0x1C target base, and +0x24 cooldown. Full raw STATE_DATA remains authoritative whenever supplied.

1. It reads each state's selected slot (+0x18), cooldown (+0x24), and selected target base (+0x1C) from the authoritative raw or typed projection.
2. It scans STATE_DATA rows in order 0,1,2,3. A selected slot must be in the five-slot inventory range; its exact item ID is passed to `nativeIsItemUse(itemID,state,targetBase,activeState)`. Only `available` results enter the candidate list; `unavailable` is skipped, and incomplete predicate inputs fail closed.
3. If at least one candidate exists, it validates difficulty and consumes exactly one Game-local `Random(candidateCount)` to choose the candidate in list order. An empty candidate list consumes no random value.
4. On every successful pass, all four cooldowns are decremented with a zero floor, the chosen state's cooldown is reset to `4*(4-difficulty)`, and all four selected-slot overrides at +0x18 are set to -1. If a candidate was chosen, its +0x1C target base is stored in the `Game +0xA888` projection.
5. For an ordinary selected category, `FreeMapViewHost::updateComputer()` passes the exact selection result to `GameEngineRuntime::beginNativeComputerItemUse()`. The new entry requires a non-active state, revalidates the original inventory slot and `IsItemUse` predicate, preserves the selected General ID, and starts process13/ItemUsed. Category6 remains a distinct Teleporter candidate and is reported as deferred rather than being sent through the manual active-Sally path.

The 31-update ItemUsed path then executes the normal `EventCheck(4,0,itemID,0)`, original-slot clear condition, per-category counter, and already connected item effect. Regression now proves a typed-only AI State2 item selection enters process13, applies Battle for 600 update counts on the 31st pass, consumes only its original inventory slot, and returns to process9 without fabricating a full raw STATE_DATA image. Earlier candidate-order/cooldown/RNG tests remain in place.

**Scope boundary:** ordinary AI item application is now connected through process13 when the native candidate and target predicates pass. AI category6 still needs its separate `GetFreeArmy/IsTeleport/temporary ARMY_DATA` transaction through +0xABBC. The initial typed +0x1C target is the confirmed -1 sentinel; target-dependent categories remain unavailable until their native target-selection writer supplies a valid base.
### 8.11 Native invocation cadence and automatic updateComputer ordering — integrated, STATE_DATA owner still open

Paired ARMv6/ARMv7 `Scene::Game::ComputerUseItem(state,accumulator)` now has its outer cadence gate implemented rather than accepting a caller-provided boolean:

- The routine reads Game +0xA7F0 difficulty and Game +0xA690 update counter, obtains `Manager::instance()` and its FPS value at Manager +0x138, converts that FPS value to a signed integer, and forms the divisor `int(FPS) * (5 - difficulty)`.
- Hold/category4 and the following category3/2/1 combat-bonus selection are entered only when the signed remainder `Game +0xA690 % divisor` is zero. A nonzero remainder exits that item-use subroutine before `GetItemIndex(state,4)`, before the turn-count gate, and before any item RNG draw.
- Both ARMv6 and ARMv7 `Scene::Game::Game()` constructors explicitly initialize Game +0xA690 to zero. `Scene::Game::update()` then increments it before its map-texture/GameScene gate; the signed-range reset sets the counter to zero when the incremented value exceeds 2147483644. The portable `GameEngineRuntime` models both the constructor's zero default and the per-update increment, rather than relying on allocator memory or a synthetic SDL timer.
- `Manager::updateFps()` runs after the active scene update. The SDL Manager host now supplies its previous one-second FPS sample to the next Game update; the sampled value is integer-truncated and clamped to at least 1 for the divisor. This is the SDL host's implementation of Manager +0x138, not a claim that SDL and the original device have identical callback timing.

The state-level runtime order is now wired as `ComputerMoveHead -> ComputerAvoidBomb` when the existing A744 countdown gate passes, then `ComputerInroad -> ComputerSendArmy -> ComputerRetreat -> ComputerUseItem(state, Inroad.accumulatedAttackGarrison)`. The per-state ComputerUseItem invocation performs Hold first and the existing category3/2/1 bonus selection only after the native cadence gate passes.

The parameterless `ComputerUseItem()` candidate/cooldown pass is invoked **before** the per-state loop, matching native `updateComputer()`. It decrements each state's +0x24 cooldown, chooses any eligible preselected +0x18 item, and clears all four +0x18 overrides. Game +0xA850 != -1 skips only this no-argument overload; the entered, non-active, non-ruined per-state AI loop still runs. Fresh Free Map creation seeds the confirmed successful `GameStart(false)` values Game +0xA7F8=0 and Game +0xA850=-1.

Regression now covers the A690 modulo gate (including no lookup/RNG mutation off cadence), the signed-range rollover, Hold's strict hostile-army threshold, the native per-state ordering, the pre-loop no-argument pass, and the A850 winner gate.

**Live SDL Free Map boundary:** the viewer still does not import a complete native four-row 0xAC STATE_DATA image, so opaque/unmodelled words remain unavailable; it now has narrow typed owners for the fields required by the ordinary AI item-selection path. Fresh initState seeds STATE_DATA +0x00 to the row index, +0x18=-1, +0x1C=-1 and +0x24=`120*(4-difficulty)`; the skipped StageConfig/FreeModeData selector defaults to Normal difficulty1, so the initial cooldown is360. SetRegulation bit0x04 overrides team IDs later. The raw four-row 0xAC image remains absent and is not synthesized. Fresh startup runs native SetFreeItem before RunStartScript, using the confirmed 12×30 weight table and Game-local Common RNG, and commits only the five inventory words per state. The original StageConfig item-count/difficulty UI is not connected; new-start item counts remain 2 normally and 0/3/0 for maps11/18/31. Manual U-inventory use is connected for categories0–5,7,8,9 through the shared process13/31-pass ItemUsed path; manual category6 is the separate active-Sally Teleporter route described above. The no-argument AI selection/cooldown pass now reads typed inventory/+0x18/+0x1C/+0x24, and ordinary selected items begin process13 for a non-active state; the 31st pass consumes the original AI slot and applies the connected effect. AI category6 now has a per-state GetItemIndex/MakeBaseList/GetSolPow/IsTeleport target-preparation writer: it selects source + destination, writes STATE_DATA +0x18/+0x1C/+0x20, and hands the source/destination to the separate +0xABBC temporary-army transaction. This is data-dependent and has no complete raw 0xAC STATE_DATA import or full live-playthrough claim. The paired ARMv6/ARMv7 per-state preselection sequence is now composed through category6: first the hostile-army Hold branch; category3/2/1 combat-bonus; the second accelerated Hold branch (`Random(100) < 5*GetArmy(state)` when +0x4C is zero); category9 then category8; Shield5; Bomb7; Teleporter6. Each later `GetItemIndex` respects +0x18 and cannot replace an earlier selected slot. Category9/8 writes the selected owned MakeBaseList row itself as +0x1C; Bomb retains the native cross-base strongest-power accumulator and direction-3 own-power fallback. The full raw 0xAC STATE_DATA image and presentation parity remain separate boundaries. The fresh Free Map host supplies all thirty initially empty ARMY_DATA rows needed by Speed-up/Draft. SDL panels and feedback are substitutes, not UIKit/texture/sound parity.

### 8.12 Free Map General selection and partial STATE_DATA +0x14 ownership — implemented

The SDL Free Map participant setup now also collects one General ID for every participating state before RunStartScript:

- State 1 remains the human-controlled active faction; keys 2–4 toggle the other participant bits.
- Tab selects which state's General is being edited; Up/Down cycles the base FreeMode candidate order `[0,1,2,9,3,10,4,5,6]`, with fixed Piece IDs added for Map29 (11) and Maps30/31/34 (7). Other fixed IDs already present in the base list remain available on their maps. Regression exercises Map29→11, Map30/31/34→7 and ordinary Map32→0 after the same ten Up presses.
- `TeamConfig::createGenerals()` gates ordinary non-0/1 entries through `SaveData::Stage::isUsableCharacter(id)`. The SDL FreeMap host does not yet import that StorySave availability state; the current picker exposes the known candidate universe without reproducing the native progression lock. The map-specific Piece options are scoped by map ID, but the native static-pointer guard in `initFixGenerals()` is not yet represented by a SaveData Stage owner. These choices are a port-side setup aid, not exact availability parity. Do not claim native unlock/guard parity until that owner is connected.
- Enter is blocked until each participating state has a valid General selection. MapData SetRegulation bit `0x02` remains authoritative and bypasses manual selection by using its four fixed prefix IDs.
- The selected values are written to `GameEngineState::stateGeneralIdsA14` and `StateDataRuntime::setGeneralIndex()`. The latter now owns a typed +0x14 projection even without a complete native 0xAC record; it mirrors to raw and suspend records whenever those backing images exist.
- When GameApplication receives a full raw STATE_DATA snapshot, it hydrates the Game-side General projection from those authoritative +0x14 words. The later SetRegulation override still takes precedence.

Regression covers the Free Map setup sequence (State1 General0, State2 General6), confirms both Game and typed STATE_DATA +0x14 owners expose the selected IDs, and verifies that the complete raw STATE_DATA snapshot and item inventory remain unavailable. A separate factory regression confirms raw STATE_DATA General IDs are mirrored into the Game projection, while a missing source remains unknown.

**Boundary:** General ID +0x14, fresh-start SetFreeItem, the five-slot inventory owner, ten +0x84 item-use counters and AI item-selection fields +0x18/+0x1C/+0x24 now have typed runtime owners. Manual item use is connected for categories0–5,7,8,9; ordinary AI-selected categories enter the same process13/31-pass ItemUsed path for non-active states when their IsItemUse target gate passes. The viewer's U inventory panel and ItemUsed progress overlay are SDL substitutes, not UIKit/texture/sound parity. Fresh Free Map supplies all thirty initial ARMY_DATA rows. AI category6 Teleporter's source/destination preparation is now implemented in the per-state AI path and writes +0x18/+0x1C/+0x20 before the next parameterless selection pass. It requires complete BASE_DATA, item inventory, Game RNG and any coalition/battle inputs used by the selected target; the full raw 0xAC STATE_DATA provider and unrelated opaque words remain absent. The native per-state preselection order is now composed through categories9/8/5/7 and both category4 Hold branches; full raw STATE_DATA and frame-perfect presentation remain separate boundaries. The complete raw STATE_DATA provider and unrelated opaque words remain absent; they are not fabricated. The complete raw STATE_DATA provider and unrelated opaque words remain absent; they are not fabricated. Fresh-start +0xA82C is resolved; native suspend-resume's pre-restore read remains a separate unresolved hazard.


### 8.13 AI category-6 Teleporter selection and transaction — implemented

The parameterless `ComputerUseItem()` candidate pass now has an execution owner for the non-active AI Teleporter branch. It is intentionally separate from the manual Sally path:

1. The per-state `ComputerUseItem(state,accumulator)` category-6 branch now selects the source from `MakeBaseList(state)` and the destination from the native 100-base `IsTeleport` scan, then writes source to `STATE_DATA +0x1C` and destination to `+0x20`. The later no-argument candidate pass consumes the original inventory slot and source; no Base0 or manual Sally value is substituted.
2. The engine revalidates the live inventory slot, non-active `IsItemUse` predicate and `IsTeleport(state,source,destination)`. The destination must be occupied; a friendly destination is accepted after the distinct-base check, while a non-friendly destination must be neutral and have `BASE_DATA +0x1C == -1`.
3. Native `GetTotalSoldier` determines the transfer amount. For a non-neutral destination the amount is `max(1, min(trunc(destination selected-state garrison / 2), GetTotalSoldier(destination,true)))`; for a neutral destination it is `max(1, min(trunc(3*neutral population / 2), trunc(destination selected-state garrison / 3)))`. The owner/battle-attacker total includes the selected owner's garrison plus other state slots accepted by native `IsUnion`; unknown team rows do not become zero.
4. `GetFreeArmy` allocates the first raw ARMY_DATA row whose owner `+0x00 == -1`. The transaction initializes owner, soldier amount, source, destination and the native `-3` progress sentinel, debits the source BASE_DATA garrison and dispatch pool by the same amount, stores the allocated row in Game `+0xABBC`, sets Game `+0xA888` to the destination and begins process13. It does not use or overwrite manual Sally's `+0xABB8` provisional row.
5. The common ItemUsed completion stage runs the 31st-update `EventCheck(4,0,itemID,0)`/counter/slot-clear path. Since AI state is non-active and `+0xABBC` is occupied, the original inventory slot is consumed. The shared process14 Teleporter effect then resolves via `teleportArmyArrival()` and existing AddSoldier/SetBattle/ArmyInit cleanup, finally clearing `+0xABBC`.

Regression `testNativeComputerTeleporterOwnsItsArmyAndUsesProcess13ThenProcess14()` checks the neutral-destination amount, first free army slot, raw `-3` sentinel, source garrison and dispatch debits, 31-pass ItemUsed completion, process14 battle arrival and ArmyInit reset. A second fixture has only typed inventory/source fields and no raw/suspend `+0x20`; it verifies that the transaction stays unavailable without a fabricated target or any mutation. The full GameEngineRuntime suite now reports 138 groups, including the category9/8/5/7 target-selection and AI Teleporter regressions.

**Live Free Map boundary:** fresh typed STATE_DATA still starts with `+0x1C=-1` and an unavailable `+0x20`, but the per-state AI cadence pass now owns the native writer and fills both values when a valid item, source, destination and required map data exist. The full raw 0xAC STATE_DATA image is still not synthesized; the +0x20 writer is represented by a narrow typed live-session owner and mirrors into a raw image when one is present. If BASE_DATA, item availability, RNG or required battle/team inputs are missing, selection remains fail-closed.


### 8.14 AI Teleporter target selection — paired native writer integrated

The missing writer is in the overloaded `Scene::Game::ComputerUseItem(int,int)`, invoked once per AI state by `ComputerFunc`, not in the parameterless candidate pass. The original code is paired:

- ARMv7: function starts at `0x1A324`; category-6 lookup is called at `0x1B26C`; destination scan starts at `0x1B380` and finishes at `0x1B4D8`; selected slot/source/destination stores are at `0x1B530`, `0x1B554`, and `0x1B564`.
- ARMv6: function starts at `0x1AF74`; category-6 lookup is called at `0x1BEB8`; destination scan loop starts at `0x1C004` (IsTeleport call at `0x1C018`) and ends at `0x1C15C`; selected slot/source/destination stores are at `0x1C1B4`, `0x1C1D8`, and `0x1C1E8`.

The portable per-state pass preserves these decisions:

1. `GetItemIndex(state,6)` respects the selected-slot override and positive +0x24 cooldown gate.
2. `MakeBaseList(state)` traverses owned BASE_DATA rows in row order. The source is the first row with the greatest selected-state garrison; the Teleporter branch requires that maximum to be strictly greater than 11. `GetSolPow(sourceGarrison,state)` supplies the source power.
3. Destinations are scanned in BASE_DATA order through the paired `IsTeleport(state,source,destination)` predicate. A neutral destination is scored as source power minus neutral population; strict higher score wins, and an exact tie consumes `Common::Random(2)`, replacing the current choice only on zero.
4. An owned destination is considered only when it is the requesting state's base and has a non-`-1` battle-attacker marker. The score is attacker coalition power minus defender coalition power, each `GetUnionParam(base,state,1) * GetTotalSoldier(base,attacker/owner) / 100`. It replaces the current choice only when the score is strictly higher and strictly below half the source power. These calculations reuse the paired battle-math `GetSolPow`/`GetUnionParam` projections and native 32-bit multiplication wrapping.
5. Only after a destination is chosen and `IsItemUse(itemID,state,source)` passes does the engine write +0x18 selected slot, +0x1C source and +0x20 destination. The source is not the destination; the shared process13/ItemUsed/process14 transaction remains the next stage.

`StateDataRuntime` now owns the transient +0x20 writer result when no full raw STATE_DATA image is present; if raw records exist, they remain authoritative and are updated at offset +0x20. The 40-word suspend payload does not serialize this in-memory gap. This change does not alter manual Sally's +0xABB8 flow.

Regression now runs the category-6 preselection against a neutral destination with +0x20 initialized to -1, verifies the engine writes source 0/destination 1 and inventory slot 0, then passes that result through the existing no-argument selection and full temporary-army/process13/process14 test. The separate missing-destination transaction test remains fail-closed.


**Current composition boundary (2026-12-31):** per-state AI item preselection now follows the paired ARMv6/ARMv7 sequence: first Hold against other entered hostile factions, then category3/2/1 combat-bonus selection, then accelerated Hold (`Random(100) < 5*GetArmy(state)` when the Hold effect counter is zero), category9 followed by category8, Shield5, Bomb7 and Teleporter6. Every lookup after a successful +0x18 write is blocked by `GetItemIndex`, preserving native priority. Category9/8 scores hostile passable neighbors against the owned base's GetSolPow and writes that selected owned base as +0x1C. Shield scores incoming moving hostile ARMY_DATA against owned-base power. Bomb carries one global strongest-power accumulator over BASE_DATA order; hostile/neutral neighbor power or own GetSolPow can replace its selected row, with the own-power case using direction3, and its Random(30) gate is `bestPower - 3*difficulty`. Teleporter then selects source/destination and enters its existing +0xABBC temporary-army/process13/process14 transaction. Regression covers category8-over-9 precedence, Shield-before-Bomb, Bomb directional targeting, accelerated Hold GetArmy counting, and Teleporter's neutral target path. The full raw 0xAC STATE_DATA image, frame-perfect YAS/AttackAnimation and a full interactive playthrough are not claimed.

### 8.15 Remaining ComputerUseItem(state,accumulator) branches — completed in the runtime

ARMv7 ComputerUseItem(int,int) starts at 0x1A324; the final preselection sequence is:

- 0x1A378–0x1A618: primary Hold selection using other entered, non-ruined, non-allied states with Hold counter zero; GetArmy(otherState) feeds Random(difficulty).
- 0x1A618–0x1A814: categories3/2/1 combat-bonus choice. Later available category overwrites the earlier candidate; active effect counters subtract ten from the probability threshold. The threshold is trunc0((40 + 4*difficulty) * accumulatedAttackGarrison / GetSoldier(state)), then Random(100).
- 0x1A814–0x1A8B4: accelerated category4 Hold branch. Only when the requesting state's +0x4C Hold counter is zero, it calls GetItemIndex(state,4), consumes Random(100), counts GetArmy(state) and selects the slot only when roll < 5*armyCount.
- 0x1A8B4–0x1AC78: category9 then category8 target scoring. Category8 overwrites the category9 scratch item when available. It scans the owned MakeBaseList rows, sums hostile passable-neighbor GetBaseSolPow, subtracts own GetSolPow, selects strict maximum, uses Random(100), then IsItemUse on the selected owned row itself before writing +0x18/+0x1C.
- 0x1AC78–0x1AE68: Shield5 scans all 30 ARMY_DATA rows for active moving hostile non-union armies whose destination is the candidate owned base, sums GetSolPow, subtracts own base GetSolPow, then applies Random(100) and writes that own base.
- 0x1AE68–0x1B260: Bomb7. One global accumulator is kept across MakeBaseList rows. Every passable neutral neighbor contributes its raw population; hostile non-allied neighbors contribute GetBaseSolPow. The candidate's own GetSolPow is compared directly against this same global accumulator; when it wins, the selected direction becomes 3. Random(30) must be below bestPower - 3*difficulty; IsItemUse checks the BASE_DATA neighbor at the selected direction before +0x18/+0x1C writes.
- 0x1B260–0x1B568: Teleporter6 source/destination selection and its separate temporary-army path.

The runtime now calls these branches in that order. GetItemIndex's +0x18 early return provides the native short-circuit: a successful earlier branch prevents every subsequent category lookup. The paired ARMv6 disassembly at ComputerUseItem(int,int) start 0x1AF74 was checked for the same branch ordering and stores. Regression count: 138 GameEngineRuntime groups; Windows x86/x64 builds and native progression are checked separately by CI.
