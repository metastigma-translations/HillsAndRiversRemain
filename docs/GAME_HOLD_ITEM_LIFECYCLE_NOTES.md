# Hold item: targeting, duration and timer lifecycle

This extends the movement finding in this document with the item-application path and the timer's actual unit of measure. The same behavior is present in the ARMv6 and ARMv7 executable slices.

## Item application

`Scene::Game::UseItem(int itemId, int targetFaction)` dispatches by `itemId % 10`. The Hold family is the remainder-4 branch:

| Item ID | `itemId / 10` tier | Added Hold duration |
|---:|---:|---:|
| 4 | 0 | 450 process-9 update passes |
| 14 | 1 | 600 process-9 update passes |
| 24 | 2 | 750 process-9 update passes |

The native calculation is:

`duration = 450 + 150 * floor(itemId / 10)`

For each faction index 0 through 3, the code:
1. skips the selected `targetFaction` itself;
2. calls `IsUnion(factionIndex, targetFaction)`;
3. skips factions that are in the same union;
4. adds the computed duration to that faction's timer slot 4, saturating at 900.

Therefore the effect targets factions hostile to the selected faction, not the selected faction and not its allies. The timer is additive: applying another Hold extends the remaining value, but the result is capped at 900.

The timer is `STATE_DATA +0x3C[4]` (effective offset `+0x4C` in the state record). The code uses the same slot index 4 that `BattleFunc()` checks before advancing `ARMY_DATA +0x1C`.

## Timer decrement and unit

`Scene::Game::TurnEndFunc()` iterates the four `STATE_DATA` records and all ten counters in each record's `+0x3C` array. Every positive counter is decremented by exactly one.

This is not once per logical turn. `Scene::Game::updateGamePlay()` calls `TurnEndFunc()` on the normal process-9 update path, after the character/battle update and computer update. Thus the Hold values 450, 600 and 750 are counts of eligible process-9 update passes—not seconds and not logical turn ends.

Consequences:
- A counter at 1 still blocks movement during that pass's earlier `BattleFunc()`; `TurnEndFunc()` then changes it to 0. Movement can resume on the next eligible process-9 pass.
- If ordinary process dispatch is paused by an active script event, `updateGamePlay()` is not run and Hold counters do not tick during that pause. See the active-script gate documented in `docs/GAME_UPDATE_DISPATCH_NOTES.md`.
- The counter naturally reaches zero; the Hold check in `BattleFunc()` is simply a positive-value check. No animation freeze or explicit movement-reset operation is involved.
- `TurnEndFunc()` contains a separate early-return gate for the special state `Game +0xA7E4 == 5` when `isServer()` is false. Do not count such a skipped call as a timer decrement.

The timer count cannot be converted into a reliable wall-clock duration from static analysis alone because the number and timing of eligible process-9 updates, pauses and frame pacing are runtime-dependent.

## ARMv6 / ARMv7 evidence

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::UseItem(int,int)` | `0x21BBC` | `0x229B0` |
| Hold branch (`itemId % 10 == 4`) | `0x21EA4` | `0x22C98` |
| Per-pass timer update, `Scene::Game::TurnEndFunc()` | `0x25658` | `0x264AC` |
| Call from `updateGamePlay()` | `0x30DCC` | `0x31DFC` |

The per-faction timer addition, ally filtering, additive cap and decrement loop have matching control flow in both slices.

## Item-use caller and target faction

The normal player-side item-use path is also traced. `Scene::Game::updateItemUsed()` passes the pending item ID from `Game +0x11D8` and the faction index from `Game +0x11E0` to `UseItem(itemId, targetFaction)`:

- ARMv7 caller: `updateItemUsed()` at `0x31228`, call to `UseItem` at `0x312C8`.
- ARMv6 call to `UseItem`: `0x3235C`.

The second argument is used directly as a `STATE_DATA[4]` array index and as the faction passed to `IsUnion()`. It is therefore a faction index, not a base index. The Hold logic excludes this faction and its union allies, applying the timer to opposing factions.
