# Native GetImportantBase ranking

This note records the target-ranking routine used by ComputerSendArmy and ComputerMoveHead. It is a reconstruction of the native ARMv6 and ARMv7 control flow and integer arithmetic. It does not assign invented gameplay names to the remaining raw general-data and Game fields.

## 1. Function and inputs

| Function | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Game::GetImportantBase(int)` | `0x19158` | `0x19D8C` |
| `Scene::Game::GetBaseNum(int) const` | `0x1363C` | same algorithm in ARMv6 |
| `Scene::Game::GetBaseSolPow(int,int) const` | `0x18ED4` | ARMv6 counterpart in its symbolized slice |
| `Scene::Game::IsPassable(int,int,int) const` | `0x11124` | `0x11B08` |
| `Scene::Game::IsUnion(int,int) const` | `0x10044` | matching branch structure in ARMv6 |

`GetImportantBase(state)` consumes the candidate list prepared by its caller:
- candidate count: `Game +0xA894`;
- candidate BASE_DATA indices: `Game +0xA898 + 4*i`;
- per-candidate signed scratch score: `Game +0xAA28 + 4*i`.

The method returns the selected BASE_DATA index, not the candidate-list position. It returns -1 if no candidate score exceeds the initial best score.

The general-data row is selected by `STATE_DATA[state] +0x14` (the general/character ID). Rows have a 0x14-byte stride. The raw integer `g` used by this ranking is row offset +0x0C. The complete 12-row static table and all current +0x0C/+0x10 AI consumers are inventoried in [GENERAL_DATA_TABLE_NOTES.md](GENERAL_DATA_TABLE_NOTES.md); the user-facing semantic name of `g` has not been established.

## 2. Native base-count helper

`GetBaseNum(state)` sums the eight integers at `STATE_DATA[state] +0x64 + 4*typeIndex`, for type indices 0 through 7. These are the per-type owned-base counts maintained in the state record. Therefore, in the formulas below, `ownedBaseCount` means this exact sum, not a separately inferred economic or production statistic.

```
ownedBaseCount = sum(STATE_DATA[state].baseTypeCount[0..7])
```

All divisions described as `trunc0` use native signed integer division semantics: truncate toward zero. The ARM reciprocal/shift sequences preserve that result for negative as well as positive inputs.

## 3. Two compiled-in base-type pair tables

The function uses two eight-row integer pair tables. The entries are the same in ARMv6 and ARMv7; only the virtual addresses differ.

**Neighbor-type pair table** — ARMv7 `0xFDBB8`, ARMv6 `0xFFBB8`:

| BASE_DATA base type index | first | second |
|---:|---:|---:|
| 0 | 23 | 1 |
| 1 | 3 | 20 |
| 2 | 50 | 34 |
| 3 | 5 | 7 |
| 4 | 80 | 50 |
| 5 | 0 | 0 |
| 6 | 0 | 0 |
| 7 | 0 | 0 |

When a candidate has a passable neighbor, the neighbor's base type indexes this table. Its contribution is computed with two separately truncated integer divisions:

```
neighborBias =
    trunc0(
        (pair.first + trunc0(pair.second * ownedBaseCount / 4))
        / 2
    )
```

That bias is added to the candidate score for each passable neighbor before the owner/team-specific adjustment below.

**Candidate-owned-base pair table** — ARMv7 `0xFDCB8`, ARMv6 `0xFFCB8`:

| BASE_DATA base type index | first | second |
|---:|---:|---:|
| 0 | 0 | 0 |
| 1 | 10 | 5 |
| 2 | 8 | 3 |
| 3 | 4 | 1 |
| 4 | 10 | 2 |
| 5 | 8 | 3 |
| 6 | 8 | 2 |
| 7 | 0 | 0 |

When the final per-candidate condition permits the owned-base adjustment and the candidate itself is owned by the active state, this table contributes:

```
candidateTypeBonus = pair.first + pair.second * ownedBaseCount
```

Do not conflate these two tables: one weights each passable neighboring base; the other is a final adjustment based on the candidate's own type.

## 4. General-derived integer thresholds

At function entry the raw general-data value `g` is read once. The native code prepares these signed truncated values:

```
g8    = trunc0(g / 8)
g4    = trunc0(g / 4)
g2    = trunc0(g / 2)
g50_2 = trunc0((g - 50) / 2)
```

The division by four and the divisions by two/eight are independent native integer operations. Do not combine them algebraically in a way that changes truncation for negative values.

## 5. Candidate and four-direction scan

Candidates are processed in the order already stored in `Game +0xA898`; for each candidate the four directional slots are processed in numeric order 0, 1, 2, 3.

For candidate base `b`:
1. Set `score[bPosition] = 0`.
2. Compute `candidatePower = GetBaseSolPow(b,state)`.
3. Initialize a local flag `hasRelevantNonFriendlyNeighbor = false` (the native scratch starts at 1 and is cleared by a qualifying neighboring branch).
4. Examine the neighbor in each direction.

### 5.1 Passable neighboring base

When `IsPassable(b,state,direction)` is true, the routine reads:
- `neighbor = BASE_DATA[b] +0x34 + 4*direction`;
- `neighborType = BASE_DATA[neighbor] +0x00`;
- `neighborOwner = BASE_DATA[neighbor] +0x04`.

It first adds `neighborBias` from the neighbor-type table in section 3.

It then obtains `neighborOwnerPower = GetBaseSolPow(neighbor,neighborOwner)` and applies one of these branches:

**Neutral neighbor** (`neighborOwner == -1`):

```
score += max(0, 10 + g8 - neighborOwnerPower)
hasRelevantNonFriendlyNeighbor = true
```

The native code sets the local qualifying-neighbor flag to its cleared state even when this particular bonus is zero.

**Non-neutral neighbor on a different team** (owner's `STATE_DATA +0x00` differs from the active state's teamIndex):

```
delta = neighborOwnerPower - candidatePower
enemyNeighborBonus = max(g50_2, 2 + g4 * delta)
score += enemyNeighborBonus
hasRelevantNonFriendlyNeighbor = true
```

The multiplier is the already truncated `g4`; the product is not divided again.

**Neighbor on the active state's team** (teamIndex equality):

No owner-power bonus is added and the qualifying-neighbor flag is not cleared by this branch. The neighbor-type bias from above remains in the score.

### 5.2 Special blocked-direction neighbor

When `IsPassable(b,state,direction)` is false, there is a separate native branch. It contributes only if all of these conditions hold:

1. The directional neighbor index is not -1.
2. The neighbor BASE_DATA record is occupied (`neighbor +0x00 != -1`).
3. The current candidate's direction rule word `BASE_DATA[b] +0x44 + 4*direction` equals exactly 1.
4. The neighbor owner is not -1.
5. The neighbor owner's STATE_DATA teamIndex differs from the active state's teamIndex.
6. The neighbor owner has a positive type-index-3 base count at `STATE_DATA[neighborOwner] +0x64 + 4*3`.

When all six conditions pass, the routine adds:

```
score += GetBaseSolPow(neighbor, neighborOwner)
hasRelevantNonFriendlyNeighbor = true
```

This is a distinct branch from the normal IsPassable path. Do not treat every blocked edge as a passable route or infer that the special type-3 ownership gate is a general IsTroops rule.

## 6. Per-candidate adjustments after all four directions

After the four directional checks:

- If no qualifying neutral/different-team/special blocked neighbor was found, subtract:
  `20 + g2`
  from the candidate score. The signed result can be negative.
- Otherwise, if the candidate BASE_DATA owner equals the active state, add the candidate-owned-base type bonus from the second table in section 3.
- If the candidate owner is in a union with the active state (`IsUnion(candidateOwner,state)`), apply the further adjustment:
  `score += Game +0xA7F0 - 10`.

The final union adjustment is signed addition of `d - 10`, where `d = Game +0xA7F0`. It is not `10 - d`.

The native code applies these adjustments after the direction loop. It does not apply the candidate-owned-base type bonus to an enemy or neutral candidate.

## 7. Choosing the highest-scoring candidate

The best score begins at -1000 and the best candidate-list position begins at -1. The routine scans the score array in ascending candidate-list position:

```
bestScore = -1000
bestPosition = -1

for position in [0, candidateCount):
    if score[position] > bestScore:
        bestScore = score[position]
        bestPosition = position

if bestPosition == -1:
    return -1
return Game[+0xA898 + 4*bestPosition]
```

The comparison is strictly greater-than. Equal scores retain the earlier candidate in the caller's list. Candidates scoring exactly -1000 do not qualify.

## 8. ARMv6/ARMv7 comparison

The two executable slices agree on:
- candidate list and scratch-score fields;
- general ID source, 0x14-byte row stride, and raw +0x0C value use;
- eight-counter GetBaseNum sum;
- both eight-row weight tables and all pair values;
- direction scan order and passable/special-blocked gates;
- neutral and different-team neighbor score formulas;
- signed truncation order;
- candidate owner/type and union adjustments;
- initial best score -1000 and strict tie handling.

The table addresses are different because the slices have different layouts, but the table contents used by this function match.

## 9. Remaining questions

1. The semantic name of general-data row +0x0C (`g`) remains unknown. Its numeric use in both ComputerInroad and GetImportantBase is recovered.
2. `Game +0xA7F0` is the Free Map level/difficulty index 0–4. Here it contributes the signed `d - 10` union adjustment; ComputerSendArmy also uses it as an army-count gate and in the Random bound. Its UI/save source and full consumer list are in [GAME_A7F0_AUDIT.md](GAME_A7F0_AUDIT.md).
3. GetImportantBase's own score is separate from route distance. After it returns the target base, ComputerSendArmy calls GetBasePath for each eligible source; GetBasePath writes its path metric (local destination distance +1) into `Game +0xA890`, and ComputerSendArmy chooses the smallest eligible metric with strict tie retention. The same Game word is also reused by scene-transition/fade progress. The operational data flow is documented in [COMPUTER_SEND_ARMY_NOTES.md](COMPUTER_SEND_ARMY_NOTES.md) and [GAME_A890_SHARED_FIELD_NOTES.md](GAME_A890_SHARED_FIELD_NOTES.md); only the original design rationale for sharing the member across these contexts remains unknown.
4. ComputerAvoidBomb's full decision path and the meaning of ComputerInroad's accumulated integer passed to `ComputerUseItem(state,int)` remain open.
