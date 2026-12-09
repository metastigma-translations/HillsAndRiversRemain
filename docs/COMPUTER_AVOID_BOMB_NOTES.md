# Native ComputerAvoidBomb evacuation path

This note records the computer player's response to a Bomb approaching detonation. It follows the exact ARMv6/ARMv7 routine and its caller-owned candidate list. It does not assume a generic “avoid danger” strategy beyond the native branch that is present.

## 1. Entry points and call order

| Function | ARMv7 VA | ARMv6 VA | Role |
|---|---:|---:|---|
| `Scene::Game::ComputerFunc(int)` | `0x2545C` | `0x26298` | Calls the AI routines in order |
| `Scene::Game::ComputerMoveHead(int)` | `0x19644` | `0x1A280` | Prepares the active-state base list and updates its head-base choice |
| `Scene::Game::MakeBaseList(int)` | `0x123D8` | `0x12E0C` | Builds the owned-base candidate list |
| `Scene::Game::ComputerAvoidBomb(int)` | `0x24C50` | `0x25A80` | Looks for the active state's owned bases targeted by a Bomb and evacuates them |
| `Scene::Game::IsPassable(int,int,int) const` | `0x11124` | `0x11B08` | Checks the direction edge |
| `Scene::Game::IsUnion(int,int) const` | `0x10044` | matching ARMv6 implementation | Accepts a friendly or union-owned destination |
| `Scene::Game::SetArmyMove(int,int,bool)` | `0x22CF4` | `0x23AF8` | Commits the selected evacuation route |

Within the qualifying `ComputerFunc(state)` branch, the relevant order is:
1. `ComputerMoveHead(state)`;
2. `ComputerAvoidBomb(state)`;
3. `ComputerInroad(state, accumulatedValue)`;
4. `ComputerSendArmy(state)`;
5. `ComputerRetreat(state)`;
6. `ComputerUseItem(state, accumulatedValue)`.

The ComputerAvoidBomb function does **not** call MakeBaseList itself. It consumes the list prepared by the immediately preceding ComputerMoveHead call.

## 2. Candidate list source: only bases owned by the active state

`ComputerMoveHead(state)` begins with `MakeBaseList(state)`, then calls `GetImportantBase(state)`. It may update `STATE_DATA[state] +0x04` (the active state's head-base index) and run EventCheck, but it does not rebuild or reorder the candidate list after MakeBaseList returns.

`MakeBaseList(state)`:
- sets `Game +0xA894 = 0`;
- scans BASE_DATA indices 0 through 99 in ascending order;
- appends each index whose `BASE_DATA[index] +0x04 == state`;
- writes indices at `Game +0xA898 + 4*position` and increments the count at +0xA894.

There is no soldier-count filter in MakeBaseList. This is an ownership list, not a list of bases selected by troop strength. Consequently ComputerAvoidBomb only tests bases owned by the active AI state, even though the Bomb target it is looking for may have been placed by any of the four states.

## 3. One unconditional random gate at function entry

At the very start of every reached `ComputerAvoidBomb(state)`, before scanning Bomb state or candidate bases, the method calls:

```
r = Common::Random::operator()(100)
d = Game + 0xA7F0
generalID = STATE_DATA[state] + 0x14
g = m_generalDat[generalID].int32_at(+0x10)
threshold = 5*d + g

continueScanning only when r < threshold
```

The general-data rows use a 0x14-byte stride. The raw integer at row +0x10 has not been given a user-facing semantic name. It is not the +0x0C value used by ComputerInroad/GetImportantBase. The complete 12-row table and the separate +0x0C/+0x10 consumers are documented in [GENERAL_DATA_TABLE_NOTES.md](GENERAL_DATA_TABLE_NOTES.md).

The comparison is strict: if `r >= threshold`, the routine returns. No clamp is applied to `threshold` before the compare. The Game-local Random wrapper receives the positive bound 100, so each actual function invocation consumes exactly **one** Game-local MT output here, even when the result then fails the threshold comparison.

There are no additional direct Random calls inside ComputerAvoidBomb. Whether this function is invoked at all depends on the surrounding ComputerFunc branch; the one-draw statement is per reached invocation, not per GamePlay update.

## 4. Bombed-base match and expiry gate

After the random gate, the routine iterates the four STATE_DATA records in ascending state index 0, 1, 2, 3.

For each Bomb-owning state slot `bombState`, it reads:
- `bombTarget = STATE_DATA[bombState] +0x08`;
- `bombTurns = STATE_DATA[bombState] +0x3C + 4*7`.

A target value of -1 is skipped. Otherwise the routine scans the active state's owned-base candidate list at `Game +0xA898`:

1. Candidate BASE_DATA index must equal `bombTarget`.
2. The Bomb countdown `STATE_DATA[bombState] +0x3C[7]` must equal exactly **1**.
3. The active state must have a free ARMY_DATA slot: `GetFreeArmy() != -1`.
4. The active state's current army count must satisfy `GetArmy(activeState) <= Game +0xA7F0`. The branch is strict greater-than for rejection, so equality is allowed.
5. The bombed source base's soldier slot for the active state, `BASE_DATA[source] +0x08 + 4*activeState`, must be strictly greater than 1.

The equality-to-one test is on the raw Bomb counter at STATE_DATA +0x3C[7]. This note deliberately says “counter equals 1” rather than converting it to seconds or claiming a wall-clock deadline.

A single ComputerAvoidBomb invocation can process more than one Bomb-owning state if multiple Bomb targets match distinct active-state-owned candidate bases and each passes the remaining gates. The loop is over Bomb-owner states, with the candidate list nested inside.

## 5. Four-direction evacuation selection

For a qualifying bombed source base, the routine examines numeric directions 0, 1, 2, 3 in that order. The native linked-neighbor and reservation fields are paired by direction:

| Direction | Neighbor field | Reservation mask |
|---:|---:|---:|
| 0 | BASE_DATA +0x34 | BASE_DATA +0x54 |
| 1 | BASE_DATA +0x38 | BASE_DATA +0x58 |
| 2 | BASE_DATA +0x3C | BASE_DATA +0x5C |
| 3 | BASE_DATA +0x40 | BASE_DATA +0x60 |

A direction can qualify only when:
1. `IsPassable(source,activeState,direction)` returns true;
2. bit `1 << activeState` is clear in the matching reservation mask;
3. the linked neighbor's owner at `BASE_DATA[neighbor] +0x04` equals the active state or `IsUnion(neighborOwner,activeState)` returns true.

The code does not call `IsTroops` in this four-direction selection. Its explicit gates are passability, directional reservation, and owner/union eligibility.

### Distance metric

For each qualifying neighbor, the routine computes squared distance on the 10×10 BASE_DATA index grid:

```
row(i) = trunc0(i / 10)
col(i) = i - 10*row(i)
distanceSquared =
    (row(source) - row(neighbor))^2
  + (col(source) - col(neighbor))^2
```

The operands are BASE_DATA linear indices, not the visual hit-test coordinates at BASE_DATA +0x84/+0x88. The native signed reciprocal sequences implement the equivalent quotient/remainder calculation; because the indices are 0..99, the resulting row and column values are 0..9.

The best distance begins at 200 and best direction at -1. The first direction (0) is accepted only when its distance is <=199. Each later direction replaces the current best only when its distance is **strictly smaller**. Equal distances keep the earlier direction. Therefore:
- direction 0 wins a tie against 1–3;
- direction 1 wins a tie against 2–3 if it replaced direction 0;
- direction 2 wins a tie against 3 if it is already best;
- if no direction meets the route gates, best direction remains -1 and no evacuation occurs.

This is a “nearest adjacent eligible linked base” choice under the native 10×10 index-grid metric, with stable numeric direction ordering on ties.

## 6. Temporary army and source debits

When a valid direction is found, the selected free ARMY_DATA row is prepared:

| ARMY_DATA offset | Value |
|---:|---|
| +0x00 | active state index |
| +0x04 | -1 |
| +0x08 | source BASE_DATA active-state soldier count minus 1 |
| +0x0C | bombed source BASE_DATA index |

The routine leaves one active-state soldier in the bombed source. It then performs these writes before calling SetArmyMove:
1. subtracts `amount = sourceSoldiers - 1` from the source soldier slot `BASE_DATA[source] +0x08 + 4*activeState`;
2. subtracts the same amount from the source dispatch pool `BASE_DATA[source] +0x8C + 4*activeState`;
3. calls `SetArmyMove(freeArmyIndex,bestDirection,true)`;
4. refreshes sorted army data.

### Confirmed duplicate dispatch-pool debit

SetArmyMove independently debits the source dispatch pool again using the ARMY_DATA +0x08 amount. The unconditional debit is at:
- ARMv7 SetArmyMove: `0x22E48–0x22E54`;
- ARMv6 SetArmyMove: `0x23C3C–0x23C54`.

That code is outside the optional `reserve` branch, so it occurs for this `true` call. Therefore the ComputerAvoidBomb caller subtracts the evacuation amount from `BASE_DATA +0x8C` once before the call and SetArmyMove subtracts it a second time.

This is the same *kind* of caller/helper double debit previously established in ComputerInroad, and is distinct from ComputerSendArmy, which does not pre-debit the dispatch pool. It is a confirmed native write sequence, not a claim that the original developers intended it or that a repair should preserve/change it.

## 7. RNG and state-change summary

For each reached ComputerAvoidBomb invocation:
- one call to `Random(100)` occurs immediately at entry;
- exactly one Game-local MT output is consumed, because the bound is positive;
- if the random result is greater than or equal to `5*(Game +0xA7F0) + m_generalDat[generalID].int32_at(+0x10)`, no base scan occurs;
- no other Random call exists inside the method;
- any successful evacuation pre-debits both the source soldier slot and dispatch pool, then SetArmyMove debits the dispatch pool again and creates the route segment.

An invocation can evacuate multiple eligible bombed bases (at most one matching owned-base candidate per Bomb-owning state slot); it does not perform one random draw per base or per direction.

## 8. ARMv6/ARMv7 agreement

Both executable slices agree on:
- unconditional entry `Random(100)` and the strict threshold comparison;
- `5 * Game +0xA7F0 + generalData[generalID].int32_at(+0x10)`;
- the four-state Bomb-target loop and raw +0x3C[7] == 1 expiry gate;
- the active-state MakeBaseList candidate list built by ComputerMoveHead;
- free-army and `GetArmy <= Game +0xA7F0` conditions;
- source soldier count >1;
- four passable, unreserved directions and friendly/union destination rules;
- squared 10×10 index-grid distance and strict lower-distance selection;
- ARMY_DATA owner/target/amount/source initialization;
- the source soldier/dispatch pre-debits and the second dispatch debit inside SetArmyMove.

## 9. Remaining questions

1. The semantic label for the general-data row +0x10 threshold is unknown; its values and use in both ComputerAvoidBomb and ComputerRetreat are inventoried in [GENERAL_DATA_TABLE_NOTES.md](GENERAL_DATA_TABLE_NOTES.md).
2. `Game +0xA7F0` is the Free Map level/difficulty index 0–4. This function uses it as an army-count limit and as the multiplier input to its entry threshold; see [GAME_A7F0_AUDIT.md](GAME_A7F0_AUDIT.md) for the UI, persistence and cross-routine consumers.
3. The gameplay-level design intent of the ComputerAvoidBomb and ComputerInroad duplicate dispatch-pool debits remains unproven. Keep the two call paths separate from ComputerSendArmy, which debits the dispatch pool only through SetArmyMove.
4. Exact runtime RNG replay still requires a native-observed Game-local MT state/output fixture and the complete outer update/input sequence.
