# Sally/manual provisional army — lifecycle and cleanup audit

This note consolidates the temporary manual-send mode around `Game +0xABB8` and byte `Game +0xA698`. It distinguishes a real rollback/free from a transfer into a moving army or Teleporter/battle context. ARMv6 and ARMv7 control flow agree.

## 1. State being tracked

| Field | Meaning |
|---|---|
| `Game +0xA698` | Sally/manual-send mode byte |
| `Game +0xA620` | selected source BASE_DATA index |
| `Game +0xA7E8` | active faction/state index |
| `Game +0xABB8` | provisional ARMY_DATA index for the manual send |
| `Game +0xABBC` | separate temporary Teleporter-resolution ARMY_DATA index |
| `ARMY_DATA +0x00` | provisional/moving army owner |
| `ARMY_DATA +0x08` | provisional/moving army troop count |

`ArmyInit(index)` is deliberately a partial reset: it writes army +0x00=-1, +0x04=-1 and +0x08=0, and may clear the separate Game +0xA800 if that field names the same row. It does not clear all trailing row fields and does not clear scalar +0xABB8. A stale in-range +0xABB8 after cleanup is therefore not sufficient evidence that Sally mode remains active; the mode byte and `IsSallyBase()` predicate are authoritative.

## 2. Activation and predicate

The normal manual-send setup in `singleTapEnd()` asks `GetFreeArmy()` for a row and stores its result in +0xABB8. A result of -1 exits before row initialization and before the Sally flag is enabled.

For a valid row, the code initializes owner +0x00 to the active state, source snapshot +0x04 to -1, and troop count +0x08 to zero. Only after the provisional row and selected-base setup does it set +0xA698=1 and save the selected source at +0xA620.

`IsSallyBase(baseIndex)` is true only when all these conditions hold:
1. `Game +0xA698 != 0`;
2. the candidate base owner at `BASE_DATA +0x04` is not -1;
3. that base owner's `STATE_DATA +0x00` teamIndex equals the active state's teamIndex;
4. `Game +0xA620 == baseIndex`.

This is a transient player-selected source-base condition, not a permanent BASE_DATA base-type property.

## 3. Exit paths — distinguish transfer from destruction

| Path | Condition / action | Effect on provisional row | Flag / index result |
|---|---|---|---|
| Successful manual troop dispatch | `troop(direction)` passes `IsTroops(source,activeState,direction,0)` and the pending send amount is positive; calls `SetArmyMove(+0xABB8,direction,true)` | Row becomes an ordinary moving army; it is **not** ArmyInit'ed | Clears +0xA698; +0xABB8 can remain stale |
| Explicit rollback | `cancelArmy()` | Restores source soldiers from dispatch pool, clears pending amount, then calls `ArmyInit(+0xABB8)` | Clears +0xA698; scalar +0xABB8 is not necessarily cleared |
| Teleporter handoff | Successful `singleTapEndSelectItemBase()` destination flow | Transfers row ownership from Sally context to Teleporter resolution; later `teleportArmyArrival()` resolves it and calls ArmyInit | Copies +0xABB8 to +0xABBC, sets +0xABB8=-1 and clears +0xA698; arrival clears +0xABBC |
| Zero troop amount during Bomb resolution | `updateBombItem()` checks the provisional army after Bomb effects; if `ARMY_DATA +0x08 == 0`, calls ArmyInit | Frees the empty provisional row | Clears +0xA698 |
| Zero troop amount during Bombard processing | `BombardFunc()` checks the provisional army after the amount adjustment; if `ARMY_DATA +0x08 == 0`, calls ArmyInit | Frees the empty provisional row | Clears +0xA698 |
| Source/base becomes battle destination during ownership change | `SetBaseUser()` reaches its `IsSallyBase(baseIndex)` branch; writes the base index to provisional row +0x14, calls `SetBattle(base, +0xABB8)` | Transfers the provisional row into the battle as the attacking army; no ArmyInit at this handoff | Clears +0xA698; later battle settlement owns the row lifecycle |
| Battle settlement after the Sally battle | `DamageCalculate()` completes its capture/settlement branch | Calls `ArmyInit(+0xABB8)` after updating the pending-send field | Clears +0xA698 and related transient Sally fields |
| Betray/team-change special path | `BetrayFunc()` first checks `IsSallyBase(0)`; on the differing-team branch it merges provisional troops into the relevant base soldier slot, calls ArmyInit | Frees the provisional row after the merge | Clears +0xA698 |
| Script sets base soldier amount | `Script::setBaseSoldierScript()` adjusts the provisional Sally amount against the scripted base amount; if the resulting provisional `+0x08` is zero it calls ArmyInit | Frees the now-empty provisional row | Clears +0xA698 |
| New GameScene initialization | `GameSceneInit()` initializes the Sally byte | This store alone is a mode reset; it is not evidence that an old army row was individually freed | Writes +0xA698=0 |

### Important non-exit: UIKit touch cancellation

The UIKit `touchesCancelled → Manager::touchCancel → Game::touchCancel` route does **not** call `cancelArmy()` for map processes 9 and 15. It clears transient touch/pinch/tap state, then returns. It does not:
- restore the source soldier pool from dispatch;
- zero the pending-send amount;
- call `ArmyInit(+0xABB8)`;
- clear `Game +0xA698`.

Thus a system gesture cancellation is not the native rollback operation. The prepared Sally mode and provisional row may remain active after UIKit cancels the touch stream. The explicit game-level `cancelArmy()` or another listed gameplay transition is required to resolve it.

## 4. Suspend boundary

When `suspendSave()` sees an active Sally byte, it normalizes only the **temporary save snapshot** after copying the arrays: saved `Game +0xA620` becomes -1; the saved selected base's soldier count `BASE_DATA +0x08` is replaced from its active-state dispatch pool `+0x8C`; pending send at `BASE_DATA +0xA0 + 4*activeState` becomes 0; and the saved provisional ARMY_DATA row has owner `+0x00` and source snapshot `+0x04` set to -1. ARMv7 sequence `0x2BC94–0x2BD64`; ARMv6 `0x2CBD4–0x2CCA4`. These are writes to stack-backed snapshot copies, not the live game objects, so the in-progress send resumes as cancelled/rolled back rather than as an active Sally selection.

The scalar +0xABB8 is not directly serialized/restored in the observed path, and the active Sally mode is not reconstructed by `suspendLoad()`. Therefore do not promise that an in-progress manual Sally preparation resumes as the same active selection after suspend. The saved representation is a normalized/cancelled preparation, not a serialized active Sally pointer.

This is distinct from an already committed army: after `troop()` calls `SetArmyMove()`, the row is an ordinary moving ARMY_DATA record and is serialized by the normal army-array save path.

## 5. AddSoldier is a related adjustment, not an exit

`AddSoldier(base,state,amount)` has a mode-specific adjustment in selector 2. When Sally mode is active, it reads the provisional army's current `+0x08` amount and includes it when enforcing the base's soldier cap and recalculating the dispatch-pool balance. This code does not itself clear +0xA698 or ArmyInit the row. The separate script setter can clear Sally when its resulting provisional amount reaches zero; do not treat every AddSoldier call as a Sally exit.

## 6. ARMv7 / ARMv6 direct Sally-byte stores

The direct byte stores to `Game +0xA698` are classified below. The successful manual activation is the only observed nonzero activation store; the other listed stores are zero/reset/transition writes.

| Site | ARMv7 VA | ARMv6 VA | Classification |
|---|---:|---:|---|
| `singleTapEnd()` successful provisional setup | `0x30420` | `0x313E8` | Writes 1: activate |
| `updateBombItem()` | `0x162B4` | `0x16DD4` | Zero-troop provisional army cleanup |
| `cancelArmy()` | `0x185E0` | `0x191EC` | Explicit rollback |
| `BombardFunc()` | `0x1C200` | `0x1CE78` | Zero-troop provisional army cleanup |
| `singleTapEndSelectItemBase()` | `0x21630` | `0x22404` | Teleporter transfer |
| `troop()` | `0x22F3C` | `0x23D44` | Commit to ordinary movement |
| `BetrayFunc()` | `0x2B5BC` | `0x2C4E8` | Conditional team-change/merge cleanup |
| `SetBaseUser()` | `0x2D180` | `0x2E0F8` | Handoff to SetBattle |
| `DamageCalculate()` | `0x2EB4C` | `0x2FAF8` | Battle settlement cleanup |
| `GameSceneInit()` | `0x3807C` | `0x391E8` | Scene mode reset |
| `Script::setBaseSoldierScript()` | `0x6F518` | `0x70D2C` | Scripted zero-troop cleanup |

The store sites and their surrounding control-flow blocks were compared in both slices. Read-only uses in `IsSallyBase`, gauge/arrow rendering, touch handling and `suspendSave()` are not additional lifecycle transitions.

## 7. Implementation rules for the portable model

- Represent the Sally flag and the provisional army index as separate state. The index may be stale after the flag is cleared.
- Model successful `troop()` and Teleporter/`SetBattle` paths as transfers, not frees.
- Model `cancelArmy()` as a true rollback with soldier/dispatch/pending restoration.
- Model zero-troop cleanup from Bomb, Bombard and script writes as ArmyInit plus flag clear.
- Keep UIKit `touchCancel` separate from `cancelArmy()`; they have different side effects.
- On suspend, normalize the provisional row in the serialized copy; do not restore an active Sally pointer/flag from the saved data.
