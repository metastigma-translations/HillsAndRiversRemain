# Shield item: native barrier at the target-base entry boundary

This note resolves the combat/movement consumer of the per-base Shield timer at `BASE_DATA +0x30`. The item is an entry barrier for a protected base, not a damage modifier. The control flow is the same in ARMv6 and ARMv7.

## 1. Exact condition

While processing each active moving army in `Scene::Game::BattleFunc()`, the game resolves the army's destination from `ARMY_DATA +0x14` and reads the destination base's Shield counter at `BASE_DATA +0x30`.

The Shield barrier is active only when all these conditions hold:
1. the destination base's signed `+0x30` counter is positive;
2. the attacking army owner differs from the destination base owner;
3. `IsUnion(attackingOwner, destinationOwner)` returns false;
4. the army has not yet reached the final destination-entry segment boundary: `progress < progressLimit - segmentSpan`;
5. the network-authority guard does not bypass this code: when `Game +0xA7E4 == 5`, the barrier test is skipped on a non-server instance.

Same-owner and union armies bypass the barrier. A neutral destination owner (-1) is not considered a union by `IsUnion()`; the code's predicate is non-union rather than an explicit owner>=0 test.

## 2. What BattleFunc changes

The movement fields are:
- `ARMY_DATA +0x1C`: current route progress;
- `ARMY_DATA +0x20`: end-of-route progress limit;
- `ARMY_DATA +0x24`: length/span of the first and final path portions.

Let:

`entryBoundary = progressLimit - segmentSpan`

For a hostile, non-union army whose current progress is still before that boundary, BattleFunc computes the normal candidate `progress + 1` but clamps the stored value to:

`maxProgressWhileShielded = entryBoundary - 1`

Equivalently, it stores:

`min(progress + 1, progressLimit - segmentSpan - 1)`

This means the army can finish the road portion and approach the protected base, but its progress never enters the final destination-entry segment while the Shield check remains active. At the cap it stays on the last pre-entry progress value; it does not call `ArmyArrival()` because it has not reached the route's final `+0x20) threshold.

### Important edge case: Shield is not retroactive

The Shield clamp is applied only when the current progress is **less than** `progressLimit - segmentSpan`. If an enemy army is already at or beyond that boundary when Shield becomes active, BattleFunc takes the ordinary progress path for it. The code does not rewind the army or eject it from the final entry segment.

Thus Shield prevents an approaching enemy from crossing the entry boundary; it is not an unconditional freeze for every army already targeting that base.

## 3. What it does not do

- `DamageCalculate()` has no confirmed read of `BASE_DATA +0x30`; Shield is not a direct casualty reduction, offense/defense multiplier or damage percentage.
- It does not erase the enemy army or remove soldiers.
- It does not alter the route destination or rewrite the path.
- It does not stop same-owner or union armies.
- It is separate from the Hold item: Hold checks the attacking faction's `STATE_DATA +0x3C[4]` and skips route-progress advancement for every affected army; Shield checks the destination base and caps hostile non-union progress just before that base's entry segment.

The Shield timer still participates in the visual overlay through `getShieldPositions()`, but the movement barrier is a separate read in BattleFunc. The visual-position list is not the mechanism that blocks entry.

## 4. Expiry and ownership change

Shield IDs 5/15/25 add 900/1200/1500 to `BASE_DATA +0x30`, capped at 1800. `TurnEndFunc()` decrements the counter once per eligible process-9 gameplay-update pass and clamps at zero. Since `BattleFunc()` runs earlier in the same `updateGamePlay()) pass:
- a timer value of 1 still blocks an eligible hostile army that pass;
- TurnEndFunc then decrements it to 0;
- the army can resume normal progress on the next eligible pass.

The application's configured repeating NSTimer interval is 1/30 second (see `EAGLVIEW_UPDATE_CADENCE_NOTES.md`), so the macro display values 30/40/50 seconds nominally match 900/1200/1500 update counts. Actual delivery can be delayed by run-loop stalls and game process gates.

`SetBaseUser()` clears the base's `+0x30` counter when ownership changes. This removes the old owner's Shield as part of the transfer.

## 5. ARMv6 / ARMv7 control-flow anchors

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::BattleFunc()` entry | `0x2EEE0` | `0x2FE9C` |
| Destination Shield read and positive test | `0x2EFEC–0x2EFF4` | `0x2FFA8–0x2FFB0` |
| Attacker/destination owner comparison | `0x2F000–0x2F020` | `0x2FFBC–0x2FFDC` |
| `IsUnion(attacker,destinationOwner)` call and test | `0x2F048–0x2F054` | `0x2FFFF–0x30010` |
| Current progress vs `progressLimit - segmentSpan` | `0x2F058–0x2F070` | `0x30014–0x3002C` |
| Candidate +1 and clamp to boundary -1 | `0x2F074–0x2F0A8` | `0x30030–0x30064` |
| Shared ordinary progress increment when Shield does not block | `0x2F3A0–0x2F3AC` | `0x3035C–0x30368` |
| `SetBaseUser()` Shield clear | `0x2D0E8` | `0x2E060` |

The per-slice branch destinations confirm the same semantics: a positive Shield timer plus a hostile non-union attacker before the entry boundary uses the clamped progress write; the no-Shield, same-owner, union, or already-entered path reaches the ordinary progress increment.

## 6. Portable-model requirements

- Store Shield duration per base, not per faction.
- During army movement, inspect the destination base's timer and destination owner/team.
- Permit same-owner and `IsUnion` armies to proceed.
- For a hostile non-union army still before `progressLimit - segmentSpan`, cap progress at `progressLimit - segmentSpan - 1`.
- Do not rewind an army already at or beyond that boundary when Shield is applied.
- Keep this independent from DamageCalculate and casualty allocation.
- Clear the base Shield timer on ownership change.
- Tick the timer in the process-9 update clock, not the logical turn-end clock.
