# Computer AI native notes

This note records the recovered `ComputerInroad(state, int&)` path. It is an ARMv6/ARMv7 binary trace, not a generic strategy model. The score routine is now substantially decoded, but the other AI routines and the complete outer update chronology are separate work.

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

1. The semantic label for the selected `m_generalDat[generalId] +0x0C` value is not established. The raw lookup and the signed score arithmetic are recovered.
2. The caller's accumulated integer (sum of soldiers on source candidates with `BASE_DATA +0x1C != -1`) is passed to `ComputerUseItem(state,int)`, but its exact effect in item selection has not yet been decoded.
3. `ComputerSendArmy`, `ComputerRetreat`, and `ComputerAvoidBomb` have their RNG call bounds/guards documented, but their complete candidate-score models are not all reconstructed here.
4. `Game +0xA82C`, read by SetFreeItem as its maximum residual-weight selection passes, still has no proven source/writer.
5. The outer process/update dispatch that determines when each `updateGamePlay()` pass occurs remains open. Internal per-update ordering is in `docs/BATTLE_RNG_STREAM_NOTES.md`.
6. Exact runtime RNG replay, captured battle fixtures, complete turn-state reconstruction and exhaustive Sally invalidation proof remain open.

ARMv6 and ARMv7 agree on the candidate order, score branches, random-bound arithmetic, amount clamp, and duplicate dispatch-pool debit. Their addresses and static `m_generalDat` base differ as recorded above.
