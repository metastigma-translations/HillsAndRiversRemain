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
| Source/base becomes battle destination during ownership change | `SetBaseUser()` reaches its `IsSallyBase(baseIndex)` branch; writes the base index to provisional row +0x14, calls `SetBattle(base, +0xABB8)` | `SetBattle` copies the army's owner/troop count into BASE_DATA battle state, starts the attack animation, then calls `ArmyInit(+0xABB8)` before returning | The caller clears +0xA698 immediately after `SetBattle` returns; +0xABB8 remains a stale scalar index |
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
| `DamageCalculate()` — nonzero-pending transfer branch | `0x2EAC8` | `0x2FA78` | Writes zero after the provisional row ArmyInit |
| `DamageCalculate()` — zero-pending Sally cleanup branch | `0x2EB4C` | `0x2FAF8` | Writes zero after the provisional row ArmyInit |
| `GameSceneInit()` | `0x3807C` | `0x391E8` | Scene mode reset |
| `Script::setBaseSoldierScript()` | `0x6F518` | `0x70D2C` | Scripted zero-troop cleanup |

The paired direct-store census contains 12 byte-store instructions across the two slices: one activation store (singleTapEnd) and eleven zero/reset stores. DamageCalculate contributes two distinct, mutually exclusive zero stores (0x2EAC8 / 0x2FA78 and 0x2EB4C / 0x2FAF8); the earlier one-row summary omitted the first. The complete ARMv7 direct-reference scan and its ARMv6 literal-pool/store counterparts found no additional direct A698 byte writers. Read-only uses in IsSallyBase, gauge/arrow rendering, touch handling and suspendSave are not additional lifecycle transitions.

## 7. Implementation rules for the portable model

- Represent the Sally flag and the provisional army index as separate state. The index may be stale after the flag is cleared.
- Model successful `troop()` as a transfer into ordinary movement; model Teleporter as a transfer into +0xABBC resolution; model the Sally `SetBattle` path as a synchronous commit into BASE_DATA followed by `ArmyInit(+0xABB8)` before the caller clears +0xA698.
- Model `cancelArmy()` as a true rollback with soldier/dispatch/pending restoration.
- Model zero-troop cleanup from Bomb, Bombard and script writes as ArmyInit plus flag clear.
- Keep UIKit `touchCancel` separate from `cancelArmy()`; they have different side effects.
- On suspend, normalize the provisional row in the serialized copy; do not restore an active Sally pointer/flag from the saved data.

## 8. SetBattle consumes and frees the Sally provisional row synchronously

The `SetBaseUser()` Sally branch is not a long-lived army transfer into a later battle-owned ARMY_DATA row. It calls `SetBattle(base, Game +0xABB8)`, and `SetBattle` consumes the row and frees it before returning:

- ARMv7 `SetBattle` entry `0x2B240`; ARMv6 entry `0x2C168`.
- The incoming army index is saved from the second argument at ARMv7 `0x2B264` / ARMv6 `0x2C18C` and used to resolve the 30-row ARMY_DATA record.
- `SetBattle` reads the row owner (`+0x00`) and troop count (`+0x08`), writes the attacking-state marker to destination `BASE_DATA +0x1C`, adds the troop count to the attacker's BASE_DATA soldier slot, clears BASE_DATA `+0x20`, and debits the corresponding dispatch-pool slot `+0x8C`.
- It creates/starts the attack animation, then calls `ArmyInit(armyIndex)`: ARMv7 `0x2B43C`; ARMv6 `0x2C364`. The argument is reloaded from the saved original second parameter (`sp+0x0C`), not inferred from a later Game field read.
- The Sally caller `SetBaseUser` then clears byte `Game +0xA698`: ARMv7 `0x2D180`; ARMv6 `0x2E0F8`. The call and flag clear are adjacent in the caller's synchronous control flow.

Therefore the Sally army is committed into BASE_DATA battle state and its ARMY_DATA row is freed inside `SetBattle`; it is not retained as a live ARMY_DATA battle participant. The scalar `Game +0xABB8` can remain stale after this sequence, but the row's owner/troop words have already been reset by ArmyInit and the Sally gate is cleared on return.

### Other ArmyInit callers checked for the temporal Sally invariant

A complete direct-call census of `ArmyInit(int)` in the supplied executable was compared in both slices. Besides the Sally-specific paths already listed in section 3, additional callers are:

| Caller | ARMv7 call site | ARMv6 call site | Argument source / classification |
|---|---:|---:|---|
| `updateGameEnd()` | `0x12CE0–0x12D98` | `0x13720–0x137D8` | Explicitly resets army slots 0–29 during game-end transition; not a single Sally-index invalidation path. |
| `ArmyVanish()` | `0x15C60` | `0x16774` | Frees the army index passed by its caller; its only direct callers in the inspected Game code are ArmyArrival route/relay branches. |
| `SetBattle()` | `0x2B43C` | `0x2C364` | Frees the army index passed as argument 2 after its owner/troop count have been committed to BASE_DATA and animation state. This includes the explicit Sally SetBaseUser handoff. |
| `ArmyArrival()` | `0x2CB0C` | `0x2DA84` | Frees the arriving/relaying army index after its soldier/dispatch transfer; normal movement completion path. |
| `Script::expressionScript()` | `0x70738` | `0x71F64` | Loads `Game +0xA800` and passes that separate scalar to ArmyInit; it does not load `Game +0xABB8`. |

`ArmyVanish` is reached from `ArmyArrival` branches after movement/relay processing; its index is the current moving row. `updateGameEnd` resets all 30 rows. The Script expression path uses `+0xA800`, which is a distinct Game field. No additional direct ArmyInit caller that independently reads `+0xABB8` was found in the complete symbol-call census.

**Temporal conclusion (confirmed for direct calls):** every observed Sally-specific ArmyInit/free is paired with the corresponding Sally mode transition in the same synchronous operation or is a downstream cleanup after Sally is already inactive. The `SetBattle` case specifically frees the row before the caller clears +0xA698, but no interleaved callback occurs between those adjacent instructions in the native caller. This closes the direct-call temporal gap; unidentified indirect calls/aliases remain outside the direct-call census.

## 9. Additional update-loop reader — updateSelectableBase

A complete direct-reference inventory found an additional `Game +0xA698` reader that was not listed in the lifecycle table above: `Scene::Game::updateSelectableBase()`.

- ARMv7 entry: `0x0E5A8`; ARMv6 entry: `0x0EEF4`.
- Both slices load the byte at `this + 0xA698` with `LDRB`, compare it to zero, and return immediately when zero (ARMv7 `0x0E5A8–0x0E5B4`; ARMv6 `0x0EEF4–0x0EF00`).
- When nonzero, the function continues into a separate update of `Game +0xA614` and the binary32 field at `Game +0xA618`. It changes the float in 0.1 steps toward 1.0 or 0.0, clamps the endpoint, and changes the +0xA614 direction/sentinel word to -1 or 1 at the endpoint. ARMv7 constant 0.1 is at `0x0E638`; ARMv6's corresponding literal is at `0x0EF84`. The two instruction paths are structurally equivalent.
- This is a read/use of the Sally mode byte in the update path, **not** an additional Sally activation/deactivation write and not evidence that the provisional army row is allocated or freed here.

The prior section-6 summary of read-only uses was incomplete because it did not name this update-loop gate. The direct lifecycle writer table remains unchanged; this reader is now included in the offset census. Do not assign a stronger semantic name to +0xA614/+0xA618 from this function alone.

## 10. touchGauge writes the selected count into the provisional ARMY_DATA row

`Scene::Game::touchGauge(CGPoint)` is a direct writer to the Sally provisional row, not merely a reader of its index.

- Function entries: ARMv7 `0x2070C`; ARMv6 `0x21450`.
- ARMv7 loads `Game +0xABB8` at `0x20858`, resolves the indexed `ARMY_DATA` record, and stores the selected gauge amount `r5` into its `+0x08` troop-count word at `0x20860`.
- ARMv6 performs the paired index load at `0x2159C`, resolves the same 30-row array, and stores the selected amount `r5` into `ARMY_DATA +0x08` at `0x215A4`.
- In the same path the amount is also written to the selected base's pending-send slot at `BASE_DATA +0xA0 + 4*activeState` (ARMv7 `0x2082C`; ARMv6 `0x21570`). The provisional-row write follows that pending slot update.
- This path changes the live provisional army amount. It does not call `ArmyInit`, does not clear `Game +0xA698`, and therefore is not a Sally exit/rollback. The existing note's activation/rollback table should be read together with this in-mode amount-update writer.

ARMv6 and ARMv7 instruction order and selected-row behavior agree. `longTapGauge()` has a separate provisional-row write; its exact field links are classified in section 11 below, while the detailed +0xA6B0 arithmetic remains in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 9.

## 11. longTapGauge copies the recalculated pending amount into the Sally row

`Scene::Game::longTapGauge()` reads both Sally fields and writes the recomputed pending-send amount into the provisional army's soldier word. The full multiplier/clamp formula is already recorded in `docs/GAME_TOUCH_GAUGE_STATE_NOTES.md`, section 9; this section records the Sally-offset and row-owner linkage without duplicating that formula.

- Function ranges: ARMv7 `0x11778–0x118C4`; ARMv6 `0x12184–0x122D4`.
- ARMv7 reads `Game +0xA698` as an unsigned byte at `0x11790` after materializing the offset at `0x1178C`; zero branches directly to the return at `0x118BC`. ARMv6 loads the `+0xA698` literal at `0x12198`, reads the byte at `0x1219C`, and branches to the return at `0x122CC` when zero.
- ARMv7 materializes `Game +0xABB8` at `0x11818` and loads the provisional row index at `0x11840`; ARMv6 loads the `+0xABB8` literal at `0x12224` (literal word `0x122EC`) and loads the index at `0x1224C`.
- After selecting the corresponding 30-row `ARMY_DATA` record, ARMv7 loads the recalculated pending amount from the selected BASE_DATA `+0xA0` slot at `0x11848` and stores it to `ARMY_DATA +0x08` at `0x11850`. ARMv6 performs the paired load at `0x12254` and store at `0x1225C`.
- The same function then debits the selected state's BASE_DATA soldier word using the `Game +0xA6B0` multiplier and the signed `trunc(dispatchPool/5)`-derived delta. Active-owner and non-active-owner pending clamps and the remaining-garrison floor are distinct native branches; use the existing gauge-note formula rather than deriving them again here.
- No `ArmyInit` call and no `Game +0xA698` clear occur in this function. It is an in-mode repeat writer, not a row free/rollback.

Thus `touchGauge()` directly writes the selected amount to `ARMY_DATA +0x08`, while `longTapGauge()` mirrors the already-adjusted pending BASE_DATA amount into that same provisional word. Both are distinct from activation, cancellation and row cleanup.

## 12. Game constructor initializes the Sally and Teleporter row indexes to -1

The primary `Scene::Game::Game()` constructor explicitly seeds the two temporary army-index fields to the invalid sentinel `-1`; this is not inferred from allocation behavior or a later `ArmyInit()`.

- ARMv7 constructor entry: `0x32400`; the `Game +0xABB8` store is at `0x338FC`.
- ARMv6 constructor entry: `0x334D0`; the `Game +0xABB8` store is at `0x349E8`. Its PC-relative load at `0x349B4` resolves to literal-pool word `0x34368 = 0x0000ABB8`.
- In both slices the stored value is formed as `1 - 2 = -1` immediately before the store. Thus a newly constructed Game starts with `+0xABB8 == -1`.
- The adjacent `Game +0xABBC` field is initialized independently to `-1` by the same constructor sequence: ARMv7 store `0x33904`; ARMv6 store `0x349F0`. This is the separate Teleporter-resolution row index, not an alias of Sally's `+0xABB8`.

This proves fresh-object constructor defaults only. It does not establish that retry, GameSceneInit, suspend restore, or every other lifecycle path rewrites `+0xABB8`; those must remain separately classified from their own call sites. It also must not be used to replace the already-proven possibility of a stale in-range value after `ArmyInit()`.

## 13. drawGauge is fully gated by the Sally-mode byte

`Scene::Game::drawGauge() const` uses `Game +0xA698` as a display gate. Both slices compare the byte before any gauge geometry, texture, or overlay work:

- ARMv7 entry `0x20B3C`: `movw r0,#0xA698` at `0x20B50`; `LDRB` at `0x20B54`; compare at `0x20B58`; zero branches to the common epilogue at `0x20D1C` (`0x20B5C`).
- ARMv6 entry `0x218C8`: literal load at `0x218DC` resolves to `0x21AD4 = 0xA698`; `LDRB` at `0x218E0`; compare at `0x218E4`; zero branches to the epilogue at `0x21AA8` (`0x218E8`).
- When nonzero, both paths call `gaugeRect()`, bind/filter the gauge texture, and draw the gauge frame and base. Internal resource/selector checks choose between the Sally manual-send fill path and the alternate use-gauge/knob overlay. ARMv7 calls `gaugeRect` at `0x20B68`, `drawGaugeFrame` at `0x20BD8` or `0x20C90`, and `drawGaugeBase` at `0x20BFC`/`0x20C50`; ARMv6 paired calls are `0x218F4`, `0x21964`/`0x21A1C`, and `0x21988`/`0x21A3C`.
- The zero path branches around the entire `gaugeRect`/texture/frame/base/overlay sequence and returns; this function does not draw the ordinary base view when Sally mode is inactive.
- This is read-only presentation behavior. No store to `Game +0xA698`, `Game +0xABB8`, BASE_DATA, or ARMY_DATA occurs in this function.

Thus `+0xA698` is not just a gameplay predicate: it also controls whether this Sally gauge presentation is emitted. Keep the rendering gate distinct from the lifecycle writer table.

## 14. drawStopIcon gates directional markers on Sally mode and a positive provisional army count

`Scene::Game::drawStopIcon() const` is a read-only presentation wrapper. It first requires active Sally mode, then resolves the provisional row through `Game +0xABB8` and requires its `ARMY_DATA +0x08` troop count to be positive before checking directional BASE_DATA links and invoking the coordinate/direction overload.

- ARMv7 entry `0x25F80`: `LDRB Game +0xA698` at `0x25F98`, zero branch to the epilogue at `0x2635C` (`0x25FA0`); materializes `+0xABB8` at `0x25FA8`, loads the provisional row index at `0x25FB0`, resolves the 30-row ARMY_DATA array, reads `ARMY_DATA +0x08` at `0x25FB8`, and returns at `0x2635C` when the count is non-positive (`0x25FC4`).
- ARMv6 entry `0x26DDC`: loads the `+0xA698` literal at `0x26DF0` (pool word `0x271C4`), performs `LDRB` at `0x26DF4`, and branches to the epilogue `0x271B8` when zero (`0x26DFC`). It loads the `+0xABB8` literal at `0x26E00` (pool word `0x271C8`), reads the row index at `0x26E0C`, resolves ARMY_DATA, reads `+0x08` at `0x26E14`, and branches to the epilogue when non-positive (`0x26E20`).
- After these two gates, both wrappers inspect the selected army row's base-index field at `ARMY_DATA +0x0C`, examine the direction-specific BASE_DATA neighbor links, and call `IsTroops`/the directional `drawStopIcon(CGPoint const&, int)` overload for eligible marker positions. This is the stop-marker presentation path; the wrapper does not change the Sally byte, provisional index, ARMY_DATA, BASE_DATA, or dispatch pools.
- The pair is structurally equivalent in ARMv6 and ARMv7. The constructor sentinel `+0xABB8=-1` is therefore excluded from dereference by the `+0xA698` mode gate under the normal fresh-object state; after mode activation the index must identify the active provisional row, whose positive count is a second independent display gate.

Do not collapse these into one generic check: `+0xA698` gates the whole Sally presentation wrapper, while the provisional `+0x08 > 0` test suppresses stop markers when Sally is active but no troops are pending.

## 15. drawArrow gates directional arrows on Sally mode and a positive provisional army count

`Scene::Game::drawArrow() const` uses the same two independent display gates as `drawStopIcon()`: Sally byte active, then positive troops in the provisional row selected by `Game +0xABB8`.

- ARMv7 entry `0x26378`: reads `Game +0xA698` with `LDRB` at `0x2638C`; zero branches to the epilogue `0x26584` (`0x26394`). It materializes `+0xABB8` at `0x2639C`, loads the provisional index at `0x263A4`, resolves the 30-row ARMY_DATA array, reads `ARMY_DATA +0x08` at `0x263AC`, and skips the arrow pass when the count is non-positive (`0x263B8`).
- ARMv6 entry `0x271E0`: loads the `+0xA698` literal at `0x271F0` (pool word `0x273F4`), performs `LDRB` at `0x271F4`, and branches to the epilogue `0x273EC` when zero (`0x271FC`). It loads `+0xABB8` from the literal at `0x27200` (pool word `0x273F8`), reads the row index at `0x2720C`, resolves ARMY_DATA, reads `+0x08` at `0x27214`, and skips when non-positive (`0x27220`).
- With both gates satisfied, each wrapper reads the provisional army's base index from `ARMY_DATA +0x0C` and checks the four corresponding BASE_DATA neighbor slots (`+0x34`, `+0x38`, `+0x3C`, `+0x40`). For each nonempty/occupied neighbor it passes the selected base's coordinates and direction index 0–3 to `drawArrow(CGPoint const&, int)`. ARMv7 call sites are `0x2643C`, `0x264A8`, `0x26514`, `0x26580`; ARMv6 call sites are `0x272A4`, `0x27310`, `0x2737C`, `0x273E8`.
- This wrapper reads Sally/army/base fields for presentation only. It does not write `Game +0xA698`, `Game +0xABB8`, ARMY_DATA, BASE_DATA, or dispatch pools.

Thus the stop-marker and arrow wrappers share the same mode/count gates, but traverse the directional neighbor links to emit distinct visual elements. The exact overloaded draw helper owns the per-direction geometry; do not treat these wrapper-level neighbor tests as army movement or path reservation.

## 16. drawCharacterCount displays the BASE_DATA pending-send amount, not the provisional ARMY_DATA count

`Scene::Game::drawCharacterCount() const` reads `Game +0xA698` as a byte gate. If Sally mode is inactive it returns without drawing; if active it displays the selected base's pending-send amount using `NumberTexture`. It does **not** read `Game +0xABB8` or the provisional ARMY_DATA row.

- ARMv7 entry `0x26DF0`: materializes `+0xA698` at `0x26E08`, reads it with `LDRB` at `0x26E0C`, and branches to the common epilogue `0x26F40` when zero (`0x26E14`). ARMv6 entry `0x27C80`: loads the `+0xA698` literal at `0x27C98` (pool word `0x27DF8`), reads the byte at `0x27C9C`, and branches to epilogue `0x27DC8` when zero (`0x27CA4`).
- After the gate, both slices obtain the selected base from `Game +0xA620`, convert its BASE_DATA coordinate with `toLocalObjectPos()`, and require `inLocalViewRange()` before drawing.
- The displayed value is read from the selected BASE_DATA record's pending-send array at `+0xA0 + 4*activeState`: ARMv7 reads `Game +0xA7E8` at `0x26EBC`, computes the slot pointer, and loads the pending value at `0x26EC8`; ARMv6 reads the active-state index at `0x27D48`, computes the slot pointer, and loads the pending value at `0x27D54` (`LDR r5,[r11,#0xA0]`).
- The number is passed to `NumberTexture::draw(int, CGPoint, float)` (ARMv7 `0x26F3C`; ARMv6 `0x27DC4`). The routine also derives a display scale from the amount range and the gauge phase `Game +0xA6CC`; those visual details do not change the source of the displayed count.
- Direct references to `Game +0xABB8` or an ARMY_DATA record are absent from this method. The shown value is therefore the selected base's pending-send amount, not an independently read provisional army count.

This distinguishes the visual numeric label from `drawStopIcon()` / `drawArrow()`, which explicitly dereference the provisional row and test `ARMY_DATA +0x08 > 0`. Both are Sally presentation consumers, but they do not read the same storage source.

## 17. drawSelectableBase gates directional selectable-base overlays on Sally mode and provisional troops

`Scene::Game::drawSelectableBase() const` requires both a nonzero Sally byte and a positive troop count in the provisional row. It then uses that row's `+0x0C` base index as the source for four directional neighbor checks and draws the selectable-base overlay for eligible, visible neighbors.

- ARMv7 entry `0x270C0`: `Game +0xA698` is loaded as a byte at `0x270D8`; zero branches to epilogue `0x27650` (`0x270E0`). The provisional index `Game +0xABB8` is loaded at `0x270F0`; after resolving `ARMY_DATA[index]`, its `+0x08` count is read at `0x270F8`, and non-positive count branches to the same epilogue (`0x27104`).
- ARMv6 entry `0x27F70`: the `+0xA698` literal is loaded at `0x27F84` (pool word `0x283F4`), byte read at `0x27F88`, and zero branches to `0x28514` (`0x27F90`). The `+0xABB8` index is loaded at `0x27FA0` (literal reference `0x27F94`, pool word `0x283F8`); the row's `+0x08` count is read at `0x27FA8`, and non-positive count branches to `0x28514` (`0x27FB4`).
- After the gates, the method takes the provisional source-base index from `ARMY_DATA +0x0C` and active state from `Game +0xA7E8`, then resolves the state's selectable-base texture via `GetColIdx()`. ARMv7 active-state load/call: `0x2710C` / `0x27114`; ARMv6: `0x27FC4` / `0x27FC8`.
- Four direction passes read the source base's BASE_DATA neighbor slots `+0x34`, `+0x38`, `+0x3C`, `+0x40`. Each pass resolves the neighbor row, checks the corresponding same-direction link and occupied-base sentinel, calls `IsTroops(sourceBase, ownerState, direction, 0)`, and requires `inViewRange()` before drawing the overlay. ARMv7 `IsTroops` call sites are `0x27194`, `0x272D0`, `0x27414`, `0x2763C`; ARMv6 call sites are `0x28044`, `0x28180`, `0x282C0`, `0x284FC`.
- The drawing path binds the resolved selectable-base texture, builds its color/UV state, converts the eligible neighbor's BASE_DATA coordinates, and calls `Texture::draw`. When an already-selected overlay variant is active it reuses the established texture/color state; otherwise it binds and prepares the directional overlay. This is presentation only: no Sally flag, provisional index/count, BASE_DATA, or dispatch-pool write occurs.

This consumer differs from `drawCharacterCount()`: it explicitly dereferences the provisional ARMY_DATA row and gates on `+0x08 > 0`, whereas the numeric count label reads the selected BASE_DATA pending-send word. It also differs from `drawStopIcon()`/`drawArrow()` only in the overlay asset and per-neighbor `IsTroops`/viewport drawing sequence.

## 18. touchBegin, touchEnd and updateItemSelect use the Sally byte as an input-routing gate

These three handlers read `Game +0xA698`, but none directly reads `Game +0xABB8`. Their roles are different: gauge hit-test routing, touch-release routing, and pending-send confirmation.

- `Scene::Game::touchBegin(CGPoint,CGPoint,int)`: ARMv7 reads `+0xA698` with `LDRB` at `0x211A8`; zero branches around the Sally gauge hit-test (`0x211B0 → 0x21228`). When nonzero it computes `touchGaugeRect()` (`0x211C0`) and applies `CGRectContainsPoint` (`0x211D8`). A hit sets the adjacent touch/gauge state (`+0xA6A0=1` at `0x211F4`, copies the touch mode into `+0xA6A4` at `0x21204`, and stores the gauge touch point in the Game touch-coordinate area). ARMv6 reads `+0xA698` at `0x21F5C` (literal pool word `0x221CC`); zero branches to `0x21FD8`, while nonzero enters `touchGaugeRect()` at `0x21F70` and the point hit-test at `0x21F88`. The paired +0xA6A0/+0xA6A4 writes occur at `0x21FA8/0x21FB4`. Neither version reads `+0xABB8` here.
- `Scene::Game::touchEnd(CGPoint,CGPoint,int)`: ARMv7 reads `+0xA698` at `0x30A0C`; if nonzero it resets the separate double-tap timer word `+0xA6A8=-1` at `0x30A20` and calls `singleTapEnd(CGPoint const&)` at `0x30A34`. If zero, it follows the ordinary double-tap timer path instead. ARMv6 reads `+0xA698` at `0x319F4` (literal pool word `0x31B54`), resets `+0xA6A8=-1` at `0x31A08`, and calls `singleTapEnd` at `0x31A1C` when active. `touchEnd()` itself has no direct `+0xABB8` read; provisional-row use belongs to the called `singleTapEnd()` implementation.
- `Scene::Game::updateItemSelect()`: ARMv7 reads `+0xA698` at `0x313BC`; ARMv6 reads it at `0x32468` (literal pool word `0x325CC`). On the active branch both read the selected base index from `Game +0xA620`, then the active state from `Game +0xA7E8`, and load its BASE_DATA pending-send word at `+0xA0 + 4*activeState` (ARMv7 `0x313E8`; ARMv6 `0x32494`). A positive pending amount advances to process 16 and shows the item-base selection prompt (ARMv7 `setProcess(16)` at `0x31408`; ARMv6 `0x324B4`). A non-positive amount calls `cancelArmy()` (ARMv7 `0x3143C`; ARMv6 `0x324E8`), then enters process 15 / dialog mode 8. `updateItemSelect()` itself does not directly load `+0xABB8`; the cleanup callee `cancelArmy()` owns that row-index read and ArmyInit transition.

Thus +0xA698 acts as an input-routing mode flag in these handlers. `updateItemSelect()` uses BASE_DATA pending-send as its decision value, while `touchEnd()` delegates any actual Sally action to `singleTapEnd()`. Do not classify indirect callee accesses as direct references in these wrappers.

## 19. singleTapEnd reads/activates Sally mode and stores the GetFreeArmy result before checking it

`Scene::Game::singleTapEnd(CGPoint const&)` contains the live Sally input path, the provisional-row allocator handoff, and the final flag activation. The direct offsets are paired in both ARM slices:

- ARMv7 entry `0x2FE30`: the three `Game +0xA698` byte reads are `0x2FEC0`, `0x30084`, and `0x304C8`. They respectively gate the active-Sally arrow/troop path, route an active Sally base selection into the destination/Teleporter check, and decide whether an unsuccessful selection must call `cancelArmy()`.
- ARMv6 entry `0x30DF8`: the paired byte reads are `0x30E88`, `0x3104C`, and `0x3148C`. These implement the same three decisions.
- ARMv7 calls `GetFreeArmy()` at `0x3052C`, receives its result in `r0`, stores it to `Game +0xABB8` at `0x302D8`, then tests it against `-1`; if `-1`, it exits before indexing ARMY_DATA. ARMv6 calls `GetFreeArmy()` at `0x314F4`, stores the returned index to `+0xABB8` at `0x312A0`, then tests it; `-1` likewise exits before row dereference.
- For a valid index, ARMv7 loads `Game +0xABB8` and resolves the row at `0x30314`; ARMv6 resolves the row from `+0xABB8` at `0x312DC`. The initial row writes are the already established owner `+0x00=activeState`, source snapshot `+0x04=-1`, troop count `+0x08=0`, and current/source base index `+0x0C`. The later partial-reset fields and `SetArmyAnim` setup are part of the same initialization sequence.
- The selected BASE_DATA pending-send word `+0xA0 + 4*activeState` is initialized from provisional `ARMY_DATA +0x08` (therefore zero at this point): ARMv7 store at `0x30410`; ARMv6 store at `0x313D8`. The method then writes `Game +0xA698=1` (ARMv7 `0x30420`; ARMv6 `0x313E8`) and stores the selected base index into `Game +0xA620` (ARMv7 `0x30430`; ARMv6 `0x313F4`).
- On a later failed selection while Sally mode is still active, the final `+0xA698` read branches to `cancelArmy()` (ARMv7 call `0x304DC`; ARMv6 call `0x314A4`). The callee owns the rollback/ArmyInit details documented in sections 3 and 8; they are not direct `singleTapEnd` row writes.

Important order: the returned `GetFreeArmy()` index, including sentinel `-1`, is first copied to `+0xABB8`; `-1` is tested before any ARMY_DATA dereference; a valid row is initialized, the pending BASE_DATA slot is seeded, and only then is the Sally byte enabled. This distinguishes stored allocator result from a successfully active Sally provisional row.

## 20. singleTapEndSelectItemBase transfers the Sally index to the separate Teleporter owner

`Scene::Game::singleTapEndSelectItemBase(CGPoint const&)` does not read `Game +0xA698` as a gate; it completes the destination selection after the caller has routed into the Sally/Teleporter branch. Its direct offset operations are:

- ARMv7 entry `0x2140C`: load provisional `Game +0xABB8` at `0x21568`, copy it to Teleporter index `Game +0xABBC` at `0x21578`, and set the Sally scalar `+0xABB8=-1` at `0x2157C`. It later loads the transferred row by `+0xABBC` at `0x215D4`.
- ARMv6 entry `0x221E0`: read `+0xABB8` at `0x22340` (literal pool word `0x22748=0xABB8`), copy it to `+0xABBC` at `0x2234C` (pool word `0x2274C=0xABBC`), and write `+0xABB8=-1` at `0x22350`; it later resolves the row through `+0xABBC` at `0x223A8`.
- The transferred row's `ARMY_DATA +0x08` troop count is consumed by the destination/base adjustment: ARMv7 load `0x215DC`, ARMv6 load `0x223B0`. The selected BASE_DATA dispatch word `+0x8C` is reduced by that amount (V7 store `0x215F0`, V6 `0x223C4`), and the active-state pending-send word `BASE_DATA +0xA0 + 4*activeState` is cleared (V7 `0x21620`, V6 `0x223F8`).
- The selected Teleporter/destination context value held in `Game +0xA888` is copied into the transferred ARMY_DATA row's `+0x14` word (V7 `0x2159C`, V6 `0x22370`). The binary evidence proves the copy and destination flow but this offset audit does not assign a broader name to `ARMY_DATA +0x14`.
- Finally the caller clears `Game +0xA698` (ARMv7 `0x21630`; ARMv6 `0x22404`) and enters process 13. It does not call `ArmyInit` in this function; the transferred row remains owned via `+0xABBC` for the later `teleportArmyArrival()` path already documented in section 3.

This closes the direct Sally→Teleporter scalar transfer in both slices: after the copy, `+0xABB8` is invalidated and must not be used to resolve the in-flight Teleporter row; `+0xABBC` is its live owner until arrival cleanup.

## 21. AddSoldier reads the Sally provisional count for selector-2 cap adjustment

`Scene::Game::AddSoldier(int baseIndex,int stateIndex,int amount)` has a distinct Sally-aware branch, gated by the Game map/resource selector being 2. Only inside that branch does it test `Game +0xA698` and, when active, add the current provisional army troop count to the base's current soldier amount before enforcing the 100-soldier cap.

- ARMv7 entry `0x13454`: the map/resource selector `Game +0xA7E4` is read at `0x13568` and compared with 2 at `0x1356C`. The Sally mode byte is read at `0x13578`; zero selects provisional addition 0 (`0x13584–0x135A0`). If nonzero, the provisional row index `Game +0xABB8` is loaded at `0x13590`, ARMY_DATA is resolved, and `ARMY_DATA +0x08` is read at `0x1359C`. That value is added to the selected base's existing soldier slot before the selector-2 cap correction.
- ARMv6 entry `0x13E9C`: selector `Game +0xA7E4` is loaded through literal `0x14088` at `0x13FAC` and compared with 2 at `0x13FB4`. The Sally mode literal is loaded at `0x13FBC` (pool word `0x1408C=0xA698`) and the byte is read at `0x13FC0`; if nonzero, the provisional-index literal is loaded at `0x13FD0` (pool word `0x14090=0xABB8`), the indexed `Game +0xABB8` load occurs at `0x13FDC`, the row is resolved, and its `+0x08` count is read at `0x13FE4`.
- The method then combines the provisional amount with the base soldier count and uses the existing 100-soldier cap/redistribution path. This is a read of the provisional row only; `AddSoldier` does not write `Game +0xA698`, does not allocate/clear `+0xABB8`, and does not `ArmyInit` the Sally row.

This consumer is distinct from `updateItemSelect()` and `drawCharacterCount()`: it reads the provisional ARMY_DATA soldier word as a gameplay cap input, whereas those wrappers read BASE_DATA pending-send amount or only route control flow.

## 22. updateBombItem and cancelArmy — paired Sally-row references and direct/helper distinction

These two cleanup/update functions were checked instruction-by-instruction in both ARM slices. They share the `Game +0xABB8` provisional row, but they do not use `Game +0xA698` in the same way.

### updateBombItem

`Scene::Game::updateBombItem()` is ARMv7 `0x15F28–0x16364` and ARMv6 `0x16A48–0x16E7C`.

- The function itself does **not** load `Game +0xA698` as a direct gate. It calls `IsSallyBase(baseIndex)` before reading the provisional row; that helper owns the Sally-byte predicate. The first Sally-specific calls are ARMv7 `0x15FEC` and ARMv6 `0x16B0C`; another Sally-base check later in the update path is ARMv7 `0x16180` and ARMv6 `0x16CA0`.
- ARMv7 directly loads `Game +0xABB8` for the initial provisional-count read at `0x16004`, then for subsequent row accesses at `0x1621C`, `0x16224`, `0x1626C`, `0x1628C`, and the cleanup argument at `0x162A8`. The initial row's `ARMY_DATA +0x08` count is read at `0x1600C` and added to the selected base's working soldier value.
- ARMv6 has the paired direct row-index loads at `0x16B24`, `0x16D3C`, `0x16D48`, `0x16D8C`, `0x16D9C`, and `0x16DC8`. Its literal pool confirms `0x16E8C = 0x0000ABB8`; the `+0xABB8` load at `0x16B18` resolves through this word. The later loads at `0x16D24`, `0x16D5C`, `0x16D98`, and `0x16DC0` also resolve to `0x16E8C`.
- In the in-mode update, the computed amount is written back to the provisional row's `ARMY_DATA +0x08` (ARMv7 `0x16268`; ARMv6 `0x16D88`). The corresponding BASE_DATA dispatch slot is then updated from the provisional amount and existing base value (`+0x8C` write ARMv7 `0x16288`, ARMv6 `0x16DA8`). A later read tests the row's resulting `+0x08` (ARMv7 `0x16294–0x16298`; ARMv6 `0x16DB4–0x16DB8`).
- If that resulting troop word is zero, the function reloads the same `Game +0xABB8` index and calls `ArmyInit` (ARMv7 `0x162A8–0x162AC`; ARMv6 `0x16DC8–0x16DCC`), then clears `Game +0xA698` (ARMv7 store `0x162B4`; ARMv6 store `0x16DD4`). The ARMv6 literal pool word `0x16E94` contains `0x0000A698`, confirming the final `strb` destination.

Therefore `updateBombItem()` is both a provisional-count reader/writer and a zero-count cleanup caller. Its active-mode check is **indirect through `IsSallyBase()`**, whereas its mode-byte clear on the zero-count branch is a direct store. Do not list it as a direct A698 reader.

### cancelArmy

`Scene::Game::cancelArmy()` is ARMv7 `0x1850C–0x185F4` and ARMv6 `0x19114–0x19218`.

- The function first checks `Game +0xA7E4`; a selector-5 branch calls `sendDisposeArmy`, then the explicit rollback branch is entered only when the selector equals 2 (ARMv7 compare `0x18544`; ARMv6 compare `0x1914C`). It does **not** directly read `Game +0xA698` to decide whether Sally is active.
- In the selector-2 rollback branch it resolves the selected base from `Game +0xA620` and the active state from `Game +0xA7E8`, copies that state's dispatch-pool value (`BASE_DATA +0x8C + 4*state`) back into its soldier slot (`BASE_DATA +0x08 + 4*state`), then zeroes the selected state's pending-send word (`BASE_DATA +0xA0 + 4*state`). ARMv7 restore is `0x185A4–0x185AC`, pending clear `0x185D0`; ARMv6 restore is `0x191AC–0x191B4`, pending clear `0x191D8`.
- It reads the provisional row index directly from `Game +0xABB8` and passes it to `ArmyInit`: ARMv7 load/call `0x185D4` / `0x185D8`; ARMv6 `0x191DC` / `0x191E0`.
- It then clears `Game +0xA698`: ARMv7 direct store `0x185E0`; ARMv6 direct store `0x191EC`. The ARMv6 literal pool resolves the store offset at `0x19214 = 0x0000A698`; its `+0xABB8` index literal is `0x19210 = 0x0000ABB8`.
- The byte at `Game +0x5014`, read at ARMv7 `0x18550` / ARMv6 `0x19158`, is a separate transient flag. Its conditional clear and the `Game +0x5018=-1` write (`0x1855C–0x18568`; `0x19164–0x19170`) are not accesses to the Sally byte at `+0xA698`.

Thus `cancelArmy()` is the explicit rollback callee: it restores soldier/dispatch state, clears the pending-send amount, frees the provisional row, and clears Sally mode. Its direct Sally xrefs are one `+0xABB8` row-index read and one `+0xA698` write in each slice; it has no direct `+0xA698` read. Callers such as `singleTapEnd()` and `updateItemSelect()` decide when to invoke it; do not transfer their Sally-byte reads into the callee's xref list.

## 23. BombardFunc — Sally provisional-count reduction and zero-count cleanup

`Scene::Game::BombardFunc()` is ARMv7 `0x1BE44–0x1C9B4` and ARMv6 `0x1CABC–0x1D648`. Its Sally-specific row path is reached only after the bombard adjustment leaves a positive amount (`r4 > 0`) and `IsSallyBase(baseIndex)` returns true.

- The Sally predicate call is ARMv7 `0x1C168` and ARMv6 `0x1CDE0`. The function itself does **not** directly read `Game +0xA698`; the mode-byte test is mediated by `IsSallyBase()`.
- ARMv7 materializes `Game +0xABB8` at `0x1C178`; it loads the index at `0x1C184` and `0x1C194` for the two `boost::array<ARMY_DATA,30>::operator[]` accesses. It reads the row's `+0x08` count at `0x1C1A8`, computes the remaining amount after the bombard reduction, and stores the clamped value back to `ARMY_DATA +0x08` at `0x1C1CC`.
- ARMv6 uses the literal-pool word `0x1D634 = 0x0000ABB8`; the paired index loads are `0x1CE00` and `0x1CE0C`. It reads `ARMY_DATA +0x08` at `0x1CE20` and writes the nonnegative remainder to the same field at `0x1CE44`.
- Both slices then resolve the same provisional row again and test its resulting `+0x08`: ARMv7 read/compare `0x1C1E0–0x1C1E4`; ARMv6 `0x1CE54–0x1CE60`. If nonzero, the function continues without freeing the Sally row.
- If the result is zero, ARMv7 reloads `Game +0xABB8` at `0x1C1F0`, calls `ArmyInit` at `0x1C1F4`, and clears `Game +0xA698` with `strb` at `0x1C200` (the `movw` materialization is `0x1C1FC`). ARMv6 performs the paired reload/call at `0x1CE68/0x1CE6C`, then clears A698 at `0x1CE78`; literal-pool word `0x1D638 = 0x0000A698` supplies the offset.
- The function leaves scalar `Game +0xABB8` untouched after `ArmyInit`, consistent with the previously confirmed stale-index rule. The Sally mode byte is cleared only in the zero-result cleanup path.

Thus `BombardFunc()` is another in-mode `ARMY_DATA +0x08` reducer, not a direct Sally-mode reader. Its A698 decision is helper-mediated, and its direct A698 reference is only the conditional zero-count store after `ArmyInit`. The caller-side process-9 ordering remains separately documented in the Game update notes; it must not be conflated with these callee-local field references.

## 24. troop() commits the Sally row to ordinary movement

`Scene::Game::troop(int direction)` is ARMv7 `0x22E80–0x22F80` and ARMv6 `0x23C84–0x23D84` (the ARMv6 literal pool for this function follows at `0x23D84–0x23D90`).

- The function itself does **not** read `Game +0xA698`. It first checks `IsTroops(sourceBase, activeState, direction, 0)` (ARMv7 call `0x22EB4`; ARMv6 `0x23CB8`) and then requires the selected base's pending-send word `BASE_DATA +0xA0 + 4*activeState` to be positive (ARMv7 load/compare `0x22ED8–0x22EDC`; ARMv6 `0x23CDC–0x23CE0`). A failed route/pending check returns without clearing Sally mode.
- For resource selector `Game +0xA7E4 == 5`, the function has an additional `sendStartArmyMove` notification path. It derives the provisional index offset from `Game +0xA7E8 + 0x3D0 = 0xABB8`, resolves the row, reads `ARMY_DATA +0x08`, and calls `sendStartArmyMove(index,direction,count)` (ARMv7 index/row amount/call `0x22EFC` / `0x22F10` / `0x22F18`; ARMv6 `0x23D04` / `0x23D14` / `0x23D1C`). This selector-5 notification is separate from the actual movement commit.
- The movement commit passes the Sally row index, direction, and boolean `true` to `SetArmyMove`. ARMv7 explicitly materializes `+0xABB8` at `0x22F1C`, loads the index at `0x22F20`, and calls `SetArmyMove` at `0x22F30`. ARMv6 uses literal-pool word `0x23D8C = 0x0000ABB8`; it loads the index at `0x23D30` and calls `SetArmyMove` at `0x23D34` with the same argument order and `r3=1`.
- Only after `SetArmyMove` returns does the function clear byte `Game +0xA698`: ARMv7 `strb` at `0x22F3C` (offset materialized at `0x22F38`); ARMv6 `strb` at `0x23D44`, with literal-pool word `0x23D90 = 0x0000A698`.
- The function does **not** call `ArmyInit`. The provisional ARMY_DATA row is transferred to ordinary moving-army ownership by `SetArmyMove`; clearing the Sally byte ends the manual-send mode, but `Game +0xABB8` may remain as a stale scalar index. This matches the earlier lifecycle classification of successful `troop()` as a transfer, not destruction.

### Caller-side Sally gates (not direct troop() references)

`singleTapEnd(CGPoint const&)` owns the Sally byte checks that route input into `troop()`; these reads must not be attributed to the callee:

- ARMv7 `singleTapEnd` reads `+0xA698` at `0x2FEC0` before the directional-arrow/troop path and calls `troop()` at `0x30040` for the right-direction tap. The later selected-destination branch reads `+0xA698` at `0x30084` and calls `troop()` at `0x30104` when the selected destination is accepted.
- ARMv6 paired reads are `0x30E88` and `0x3104C`; the corresponding `troop()` call sites are `0x31008` and `0x310CC`.

Therefore `troop()` has one direct `+0xABB8` read for the `SetArmyMove` argument (plus the selector-5 row lookup), one direct `+0xA698` clear after successful commit, and no direct Sally-byte read or ArmyInit. The active-mode predicate is in its caller's control flow; the commit itself is the transition from provisional to ordinary movement.

## 25. BetrayFunc — one pre-loop Sally merge for BASE_DATA[0]

`Scene::Game::BetrayFunc(int stateIndex,int newTeam)` contains a single Sally-specific check before its BASE_DATA scan. The function does **not** call `IsSallyBase(baseIndex)` for every row in the later 0..99 loop.

- Function bounds: ARMv7 `0x2B4C8–0x2BAC0`; ARMv6 `0x2C3F4–0x2C9EC`.
- The function first resolves `BASE_DATA[0]` and tests its owner (`BASE_DATA[0] +0x04`) for -1. Only when base 0 is owned does it call `IsSallyBase(0)`: ARMv7 call `0x2B52C`; ARMv6 `0x2C458`. This is the only direct `IsSallyBase` call in BetrayFunc in either slice.
- When the predicate succeeds, it resolves `STATE_DATA[stateIndex]`, saves the entry `+0x00` team word to a stack local, and temporarily stores `newTeam` into that word: ARMv7 store `0x2B54C`, saved original from stack later restored at `0x2B5D0`; ARMv6 store `0x2C478`, saved original restored at `0x2C4FC`.
- It reads the active state index from `Game +0xA7E8` (ARMv7 load `0x2B554`; ARMv6 literal-pool load `0x2C480` via pool word `0x2C9F0 = 0x0000A7E8`). It obtains the active state's `STATE_DATA +0x00` team and the owner state's team for `BASE_DATA[0]`, then compares them: ARMv7 loads/compare at `0x2B560–0x2B570`; ARMv6 at `0x2C488–0x2C49C`.
- If those team indexes are equal, it skips the provisional army merge, `ArmyInit`, and A698 clear, then restores the selected STATE_DATA team word. If they differ, it computes the active state's soldier slot in `BASE_DATA[0]`, reads that slot, reads the Sally provisional row selected by `Game +0xABB8`, adds its `ARMY_DATA +0x08` count, and writes the sum back to that active-state BASE_DATA soldier slot.
- ARMv7 provisional-row references: `+0xABB8` offset materialized at `0x2B58C`; index loads at `0x2B590` and `0x2B5AC`; row `+0x08` read at `0x2B59C`. The active-state BASE_DATA soldier word is read at `0x2B594` and receives the sum at `0x2B5A8`.
- ARMv6 uses pool word `0x2C9F4 = 0x0000ABB8`; the offset is loaded at `0x2C4B4`, and the row index is read at `0x2C4C0` and reloaded for cleanup at `0x2C4D8`. The row `+0x08` read is `0x2C4C8`; active-state BASE_DATA soldier word read/store are `0x2C4BC` / `0x2C4D4`.
- After the merge, BetrayFunc calls `ArmyInit(Game +0xABB8)` (ARMv7 `0x2B5B0`; ARMv6 `0x2C4DC`) and clears `Game +0xA698` (ARMv7 `strb` `0x2B5BC`, offset materialized at `0x2B5B4`; ARMv6 literal-pool load `0x2C4E0` via `0x2C9F8 = 0x0000A698`, store `0x2C4E8`). The provisional index scalar itself is not cleared.
- The temporary `STATE_DATA[stateIndex] +0x00` value is restored after either Sally comparison outcome (ARMv7 `0x2B5D0`; ARMv6 `0x2C4FC`). BetrayFunc therefore does not persist the requested team in STATE_DATA.

### Direct Sally-offset classification

- `Game +0xABB8`: direct read-only index loads for the provisional-row merge and the subsequent ArmyInit argument; **no scalar store** to ABB8 occurs in BetrayFunc.
- `Game +0xA698`: no direct read in BetrayFunc. The predicate is helper-mediated by `IsSallyBase(0)`; one direct zero store occurs only after the differing-team provisional merge and ArmyInit.
- `Game +0xA7E8`: active-state index reader, not the Sally provisional row index.
- The function's temporary STATE_DATA team write/restore is internal to BetrayFunc. The separate outer `expressionScript` selector-3 caller invokes BetrayFunc only when old team differs, then performs the persistent team write at ARMv7 `0x707EC` / ARMv6 `0x71FDC`; do not attribute that caller-owned final store to BetrayFunc.

### Correction to the previous loop description

The earlier wording that said BetrayFunc evaluates `IsSallyBase(baseIndex)` for each occupied BASE_DATA row was too broad. The binary shows one pre-loop `IsSallyBase(0)` call tied to `BASE_DATA[0]`; the later 0..99 base scan is a distinct Branch-A/Branch-B algorithm and does not repeat the Sally predicate per row. The Sally provisional-count merge described here is therefore a one-time base-0 prelude, not a per-base Sally side effect.

## 26. suspendSave — Sally mode is inspected after full BASE_DATA/ARMY_DATA staging copies

`Scene::Game::suspendSave(bool)` is ARMv7 `0x2BBAC–0x2C8CC` and ARMv6 `0x2CAEC–0x2D80C`. The Sally-specific normalization occurs after both record arrays have been copied to stack staging buffers. It edits the staged serialized copies, not the live Game/BASE_DATA/ARMY_DATA records.

### Pre-copy Teleporter handling is separate

- ARMv7 reads live `Game +0xABBC` at `0x2BC20`; when it is not -1, the staged saved Game scalar is set to -1 at `0x2BC3C`, then live `teleportArmyArrival()` is called at `0x2BC44` before the array copies.
- ARMv6 reads ABBC at `0x2CB60` via literal-pool word `0x2D824 = 0x0000ABBC`; it writes -1 into the saved scalar at `0x2CB7C`, then calls live `teleportArmyArrival()` at `0x2CB84`.
- This pre-copy operation resolves the separate Teleporter owner `+0xABBC`; it is not the later Sally `+0xA698/+0xABB8` snapshot-normalization branch.

### Array staging copies

- BASE_DATA: copy `0x4650` bytes (100 × `0xB4`) from live `Game +0x5700` to a stack buffer rooted at `sp+0x10`. ARMv7 memcpy call `0x2BC64`; ARMv6 `0x2CBA4` (V6 pool word `0x2D820 = 0x00004650`).
- ARMY_DATA: copy `0x690` bytes (30 × `0x38`) from the live Game ARMY_DATA data pointer (`Game +0x9DA0`, array object begins at `+0x9D50`) to a stack buffer rooted at `sp+0x8`. ARMv7 memcpy call `0x2BC8C`; ARMv6 `0x2CBCC`.
- Only after both copies does the Sally gate run. Therefore subsequent BASE_DATA and ARMY_DATA writes described below address the staging buffers, not the live arrays.

### Sally gate and exact direct references

- ARMv7 directly reads live byte `Game +0xA698`: materializes the offset at `0x2BC94`, `LDRB` at `0x2BC98`, compare/zero branch at `0x2BC9C–0x2BCA0`.
- ARMv6 uses literal-pool word `0x2D830 = 0x0000A698`; the literal load is at `0x2CBD0`, byte read at `0x2CBD8`, and zero compare/branch at `0x2CBDC–0x2CBE0`.
- There is no `IsSallyBase()` call, no direct A698 store/clear, and no `ArmyInit()` call in this suspend normalization block. A698 is a direct read-only gate here.

### BASE_DATA normalization in the saved copy

- The live selected-base scalar `Game +0xA620` is read and used to index the **staged BASE_DATA** copy. ARMv7 reads it at `0x2BCB4` and again at `0x2BCD8`; V6 loads through pool word `0x2D834 = 0x0000A620` at `0x2CBF4` and `0x2CC18`.
- The saved Game scalar copy of `+0xA620` is replaced with -1 (ARMv7 `0x2BCB8–0x2BCBC`; ARMv6 `0x2CBF4–0x2CBFC`, with staged scalar destination resolved through pool word `0x2D828 = 0xFFFFB28C`). The live Game +0xA620 is not overwritten.
- Active state is read from live `Game +0xA7E8` (ARMv7 `0x2BCEC` and `0x2BD24`; ARMv6 via pool `0x2D838 = 0x0000A7E8` at `0x2CC2C` and `0x2CC64`).
- In the staged selected BASE_DATA row, the active state's dispatch word `+0x8C + 4*state` is copied into its soldier word `+0x08 + 4*state` (ARMv7 read/store `0x2BD00/0x2BD04`; ARMv6 `0x2CC40/0x2CC44`). The staged pending-send word `+0xA0 + 4*state` is set to zero (ARMv7 `0x2BD34`; ARMv6 `0x2CC74`).
- These stores affect only the temporary BASE_DATA snapshot. The live selected base's soldier, dispatch and pending-send fields remain unchanged by this suspend normalization.

### ARMY_DATA normalization in the saved copy

- The provisional row index is read from live `Game +0xABB8` and used to index the **staged ARMY_DATA** buffer: ARMv7 materializes ABB8 at `0x2BD20`, reads the row index at `0x2BD3C`, then resolves the row against `sp+0x8`.
- ARMv6 uses pool word `0x2D83C = 0x0000ABB8`; the staged-row index load occurs at `0x2CC7C` and resolves against the `sp+0x8` staging buffer.
- The staged row owner `ARMY_DATA +0x00` is set to -1 (ARMv7 `0x2BD4C`; ARMv6 `0x2CC8C`); the staged source snapshot `ARMY_DATA +0x04` is set to -1 (ARMv7 `0x2BD64`; ARMv6 `0x2CCA4`).
- No staged `ARMY_DATA +0x08` troop-count store is made; the remaining twelve row words retain their copied values. Neither the live row nor the scalar `Game +0xABB8` is cleared or rewritten in this branch.
- ARMv6 literal-pool aliases used by this branch are `0x2D820=0x4650`, `0x2D824=0xABBC`, `0x2D828=0xFFFFB28C` (saved Game scalar slot), `0x2D830=0xA698`, `0x2D834=0xA620`, `0x2D838=0xA7E8`, and `0x2D83C=0xABB8`.

### Load-side result

`suspendLoad()` restores the saved Game/BASE_DATA/ARMY_DATA images as serialized; it does not rerun this Sally normalization and does not reconstruct an active Sally mode from an ABB8 scalar. `Game +0xABB8` is not present in the scalar prefix. The restored selected base therefore has the staged soldier/dispatch/pending normalization, and the provisional ARMY row has owner/source `-1/-1` while its copied troop count remains unchanged. This represents a cancelled/uncommitted preparation in the save, not a live provisional Sally army.


## 27. SetBaseUser — exact Sally caller xrefs in both ARM slices

**Confirmed from the supplied universal Mach-O.** The core coordinate overload is ARMv7 `0x2CE2C` and ARMv6 `0x2DDA4`. Its Sally-specific path is reached only after the previous-owner value has passed the non-neutral (`!= -1`) guard. Each slice contains one direct `IsSallyBase(changedBaseIndex)` call in this core routine:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Previous-owner non-neutral guard | `0x2D124–0x2D12C` | `0x2E09C–0x2E0A4` |
| `IsSallyBase(baseIndex)` call | `0x2D138` | `0x2E0B0` |
| Materialize/read `Game +0xABB8` row index | `MOVW 0x2D148; LDR 0x2D150` | literal load `0x2E0BC`, pool word `0x2E808 = 0x0000ABB8`; indexed read `0x2E0C8` |
| Write changed base to provisional `ARMY_DATA +0x14` | `0x2D15C` | `0x2E0D4` |
| Reload `Game +0xABB8` as `SetBattle` argument 2 | `0x2D168` | `0x2E0E0` |
| Call `SetBattle(BASE_DATA&, int)` | `0x2D174` | `0x2E0EC` |
| Clear `Game +0xA698` after return | `MOVW 0x2D178; STRB 0x2D180` | literal load `0x2E0F0`, pool word `0x2E80C = 0x0000A698`; `STRB 0x2E0F8` |

The call order is synchronous and identical in both slices:

1. Check that the old owner exists.
2. Call `IsSallyBase(changedBaseIndex)`.
3. Read the provisional row index from `Game +0xABB8`.
4. Write the changed base index into that row's `+0x14` target.
5. Reload `Game +0xABB8` and pass it to `SetBattle(changedBase, armyIndex)`.
6. Only after `SetBattle` returns, clear byte `Game +0xA698`.

**Caller/callee boundary:** `SetBaseUser` does not itself call `ArmyInit`. `SetBattle` consumes the row, applies the battle handoff to BASE_DATA and starts its attack presentation, then calls `ArmyInit(armyIndex)` at ARMv7 `0x2B43C` / ARMv6 `0x2C364`. The caller's A698 clear therefore occurs after the callee has freed/reset the row. The scalar `Game +0xABB8` is not cleared by this caller sequence and may remain a stale index; do not model it as proof of a live ARMY_DATA row.

This corrects the imprecise earlier wording in section 5 that called the handoff “not an ArmyInit/free operation”: the caller does not perform ArmyInit, but its synchronous `SetBattle` callee does so before returning. Detailed SetBattle row-consumption writes and the temporal proof remain in section 8 above.

Evidence source: original archive executable `Payload/国破れて山河.app/国破れて山河`, universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; ARMv7 and ARMv6 disassembly of the ranges listed in the table. The exact xrefs are independent of CI; CI validates portable tests only.


## 28. DamageCalculate — paired Sally reads, settlement stores and capture ordering

Confirmed from the supplied universal Mach-O (SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de). Function starts: ARMv7 0x2DEFC; ARMv6 0x2EEA8.

### Sally contribution to the temporary five-slot battle input

Before calculating the sample count N, DamageCalculate copies the five BASE_DATA soldier words into a temporary five-element array. The Sally contribution is conditional on both the base owner matching the active state and IsSallyBase(baseIndex) returning true. The helper owns the Game +0xA698 predicate; this function has no direct A698 load.

- ARMv7: owner/active-state comparison 0x2DF44; IsSallyBase(baseIndex) call 0x2DF54. The five conditional provisional-index materialization/read pairs are 0x2DFC0/0x2DFC4, 0x2E030/0x2E034, 0x2E0A0/0x2E0A4, 0x2E110/0x2E114, and 0x2E180/0x2E184. Each selected Game +0xABB8 index resolves an ARMY_DATA row and reads its +0x08 troop word before adding it to that temporary slot.
- ARMv6: owner/active-state comparison 0x2EEF0; IsSallyBase(baseIndex) call 0x2EF00. The five literal-pool/index-read pairs are 0x2EF68/0x2EF70, 0x2EFD8/0x2EFE0, 0x2F048/0x2F050, 0x2F0B8/0x2F0C0, and 0x2F128/0x2F130. Literal-pool word 0x2FE84 is 0x0000ABB8; each selected row's +0x08 value is added to the temporary slot.

This contribution changes the temporary five-slot sum used for N = max(5, floor(sum/5)). It does not enter GetTotalSoldier() coalition totals, is not a sixth loss-allocation slot, and DamageCalculate does not write a casualty amount to ARMY_DATA +0x08.

### Settlement gate and the pending-send test

The Sally settlement block is reached after GetTotalSoldier(baseIndex, true) returns zero; a nonzero result branches to the common battle cleanup instead. The first settlement IsSallyBase(baseIndex) gate is ARMv7 0x2EA30, ARMv6 0x2F9DC. If false, control proceeds to ordinary capture.

For a Sally base, Game +0xA7E8 selects the active state and BASE_DATA +0xA0 + 4*activeState is loaded. The comparison is exactly against zero:
- ARMv7 pending load/compare/zero branch: 0x2EA4C–0x2EA54.
- ARMv6 pending load/compare/zero branch: 0x2F9F8–0x2FA00.

Every nonzero word, including a negative signed value, enters the transfer branch. This is not a pending > 0 test.

### Nonzero pending: transfer and bypass ordinary capture

- If the base owner differs from the active state, SetBaseUser(baseIndex, activeState) is called at ARMv7 0x2EA6C / ARMv6 0x2FA18.
- The raw pending word is copied to the active soldier slot: ARMv7 load/store 0x2EA7C/0x2EA80; ARMv6 0x2FA28/0x2FA2C.
- The resulting soldier word overwrites the active dispatch slot, rather than being added to its old value: ARMv7 0x2EA94/0x2EA98; ARMv6 0x2FA40/0x2FA44.
- The pending slot is then written with zero, not -1. ARMv7 store is 0x2EAB0; ARMv6 store is 0x2FA5C. This is not inferred from a semantic name: r4 is assigned by subs r4,r0,#0 after GetTotalSoldier at ARMv7 0x2EA18 / ARMv6 0x2F9C4; the corresponding bne at 0x2EA24 / 0x2F9D0 bypasses this block when the result is nonzero. Thus r4 == 0 on this path and remains in the callee-saved register across the intervening calls.
- Game +0xABB8 is loaded as the ArmyInit argument at ARMv7 0x2EAB4 / ARMv6 0x2FA60; direct calls are 0x2EAB8 / 0x2FA64.
- The branch then resets raw Game fields: +0xA698=0 at ARMv7 0x2EAC8 / ARMv6 0x2FA78; +0xA61C=0 at 0x2EAD0 / 0x2FA80; +0xA6AC=-1 at 0x2EAD4 / 0x2FA7C; and +0xA6C8=0 at 0x2EAD8 / 0x2FA84. It also writes BASE_DATA +0x20=0 at 0x2EADC / 0x2FA88.
- It branches to common battle cleanup (0x2EC40 / 0x2FBEC) and bypasses the ordinary sound, ItemDrop, EventCheck and capture/ownership sequence.

### Zero pending: second predicate, cleanup, then ordinary capture

The zero path performs a second IsSallyBase(baseIndex) recheck: ARMv7 call 0x2EEC4, ARMv6 call 0x2FE70. If this recheck is false, execution goes directly to ordinary capture (0x2EB60 / 0x2FB0C) without the Sally ArmyInit cleanup block. If true:

- If owner differs from active state, SetBaseUser is called at ARMv7 0x2EB14 / ARMv6 0x2FAC0.
- The already-zero pending slot is explicitly written with zero again: ARMv7 0x2EB30; ARMv6 0x2FADC.
- The provisional row index is reloaded from Game +0xABB8 at ARMv7 0x2EB34 / ARMv6 0x2FAE0, then the direct ArmyInit call occurs at 0x2EB38 / 0x2FAE4.
- The same raw fields are reset: A698 zero at 0x2EB4C / 0x2FAF8; A6AC -1 at 0x2EB50 / 0x2FAFC; A61C zero at 0x2EB54 / 0x2FB00; A6C8 zero at 0x2EB58 / 0x2FB04; BASE_DATA +0x20 zero at 0x2EB5C / 0x2FB08.
- Unlike the nonzero branch, this path falls through into ordinary capture at 0x2EB60 / 0x2FB0C: sound effect 4, ItemDrop, EventCheck(2,4), attacker marker BASE_DATA +0x1C clear, SetBaseUser capture, EventCheck(2,6), and the conditional head-base/EventCheck(2,5) continuation.

### Direct-field classification and caller/callee boundary

- Game +0xA698: no direct read in DamageCalculate; its Sally state checks are helper-mediated through IsSallyBase. The direct references within the settlement paths are the zero stores listed above.
- Game +0xABB8: read for the temporary Sally contribution and re-read as the direct ArmyInit argument in each mutually exclusive settlement branch. No scalar store to ABB8 occurs in DamageCalculate. After the row reset it can therefore remain a stale integer and is not proof of an active ARMY_DATA record.
- ArmyInit is called directly by DamageCalculate after the branch's pending write. If the preceding conditional SetBaseUser takes its Sally handoff branch, that callee synchronously invokes SetBattle, which itself calls ArmyInit before returning (section 27). The subsequent DamageCalculate-local ArmyInit is a separate later call; do not attribute either callee call to the caller's direct-call census.
- The ARMv6 and ARMv7 branches agree in test semantics and effect ordering. Addresses above are instruction addresses in the corresponding executable slice; these binary findings are independent of CI.

Correction to the previous portable model: the nonzero-pending Sally transfer writes zero to the BASE_DATA pending slot. The former portable -1 write and its corresponding test expectation were inconsistent with the native store. The implementation and tests are corrected to zero in the same checkpoint as this audit.


## 29. Script::substituteScript — Sally-aware substitution read and predicate order

Confirmed from the supplied universal Mach-O (SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de). Handler entries: ARMv7 0x6F2C8; ARMv6 0x70AD4.

### ScriptFunc caller and command-byte selection

There is one direct Script::substituteScript call site in each executable slice, from Script::ScriptFunc() opcode dispatch:
- ARMv7: ScriptFunc entry 0x73840; switch dispatch 0x738B8; opcode-5 table entry 0x738D4 branches to handler setup at 0x739BC; call is 0x739C4.
- ARMv6: ScriptFunc entry 0x75088; switch dispatch 0x750FC; opcode-5 table entry 0x75118 branches to handler setup at 0x75200; call is 0x75208.

The handler reads a four-byte command: byte +1 is the BASE_DATA index (unsigned), byte +2 is the soldier selector (signed), and byte +3 is the destination substitution slot (unsigned). It rejects destination values above 19 before the BASE_DATA lookup: ARMv7 destination load/check 0x6F2E0/0x6F2E4, early return 0x6F3A8; ARMv6 0x70AEC/0x70AF0, early return 0x70BB4. The destination is ultimately written to the Script-owned 20-int array at Script +0x78 + 4*destination (ARMv7 array selection/store 0x6F3A0/0x6F3A4; ARMv6 0x70BAC/0x70BB0).

### BASE_DATA selector modes and the Sally gate

The handler reads the selected BASE_DATA record first (ARMv7 array accessor 0x6F2FC; ARMv6 0x70B08), then the signed selector at ARMv7 0x6F304 / ARMv6 0x70B10.

- Selector 4: sum all five signed soldier words at BASE_DATA +0x08,+0x0C,+0x10,+0x14,+0x18 (ARMv7 loads 0x6F310,0x6F314,0x6F318,0x6F31C,0x6F328; ARMv6 0x70B1C,0x70B20,0x70B24,0x70B28,0x70B34). The branch then always calls IsSallyBase(baseIndex): ARMv7 0x6F36C; ARMv6 0x70B78. This does not depend on selector 4 matching Game +0xA7E8.
- Selector -1: read only the neutral soldier word BASE_DATA +0x18 (ARMv7 0x6F340/0x6F344; ARMv6 0x70B48/0x70B4C) and skip the Sally predicate.
- Selectors 0..3: read BASE_DATA +0x08 + 4*selector (ARMv7 0x6F354; ARMv6 0x70B60). Compare the selector with Game +0xA7E8; a mismatch skips IsSallyBase and the provisional army addition (ARMv7 active-state read/compare/branch 0x6F35C/0x6F360/0x6F364; ARMv6 0x70B68/0x70B6C/0x70B70). A match falls through to the same helper call as selector 4.
- If IsSallyBase returns true, read the provisional row index from Game +0xABB8, resolve the 30-entry ARMY_DATA array, read ARMY_DATA +0x08, and add it to the BASE_DATA-derived value. ARMv7 materializes ABB8 at 0x6F37C, reads the index 0x6F388, calls the ARMY_DATA array accessor 0x6F38C, reads +0x08 at 0x6F390, and adds at 0x6F394. ARMv6 literal-pool word 0x70BC4=0xABB8 is loaded at 0x70B88, the index is read at 0x70B94, array accessor called at 0x70B98, +0x08 read at 0x70B9C, and added at 0x70BA0.
- There is no positive/nonzero troop-count gate: after the provisional +0x08 load, the value is added directly. A zero provisional count contributes zero but does not bypass the Sally path.

### IsSallyBase callee order and portable correction

substituteScript does not load Game +0xA698 directly. Its Sally predicate is helper-mediated through Scene::Game::IsSallyBase(baseIndex). Paired helper entries: ARMv7 0x11534; ARMv6 0x11F1C. Both execute these early-outs in this order:

1. Read Game +0xA698 as a byte and return false if zero: ARMv7 materialize/load/compare at 0x11544/0x1154C/0x11550; ARMv6 literal-pool word 0x11FBC=0xA698, literal load 0x11F2C, byte read 0x11F34, compare 0x11F38.
2. Read candidate BASE_DATA owner at +0x04 and return false if -1: ARMv7 load/compare 0x11568/0x1156C; ARMv6 0x11F4C/0x11F50.
3. Read active-state index from Game +0xA7E8, load its STATE_DATA +0x00 team index, then load candidate owner's STATE_DATA +0x00 team index. Return false on mismatch: ARMv7 active-state load 0x1157C, active team load 0x1158C, owner team load 0x115A4, compare/branch 0x115A8/0x115AC; ARMv6 literal-pool word 0x11FC0=0xA7E8, Game read 0x11F68, active team load 0x11F74, owner team load 0x11F8C, compare/branch 0x11F90/0x11F94.
4. Only after matching teams, compare Game +0xA620 with candidate base index: ARMv7 load/compare 0x115B4/0x115B8; ARMv6 literal-pool word 0x11FC4=0xA620, Game read 0x11F9C, compare 0x11FA0.

Portable discrepancy found and corrected: evaluateIsSallyBase previously compared selectedBaseIndex before reading active/owner team indexes. That reversed native early-out order and could return false where required team data was unavailable, or unknown where a known team mismatch should already return false. The portable predicate now checks active/owner teams first and consults selected-base identity only after they match. New tests cover both boundary cases. Invalid state indexes remain a safe unknown in the portable projection rather than reproducing an out-of-range native array access.

### Negative findings — no Sally settlement here

Within substituteScript and its IsSallyBase callee, there is no read or write of BASE_DATA pending-send +0xA0, no BASE_DATA write, no ARMY_DATA write, and no ArmyInit call. The sole provisional-row operation is the conditional read of ARMY_DATA +0x08 described above. IsSallyBase reads +0xA698; substituteScript reads +0xABB8 only after that helper returns true. This is a read-only value-substitution path, not a pending-send settlement, row reset, or cleanup path.

The handler returns zero synchronously (ARMv7 0x6F3A8; ARMv6 0x70BB4). ScriptFunc receives that result at its shared continuation and advances its own command cursor Script +0x10C (ARMv7 increment/store 0x73BB8/0x73BBC; ARMv6 0x753FC/0x75400). Cursor advancement is caller-side and occurs after the handler returns.


## 30. Script::setBaseSoldierScript — Sally count split, ArmyInit and garrison/dispatch commit

Confirmed from the supplied universal Mach-O (SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de). Handler entries: ARMv7 `0x6F3B4`; ARMv6 `0x70BC8`.

### ScriptFunc caller and command selection

There is one direct caller per slice: `Script::ScriptFunc()` opcode **10**. ARMv7 jump-table entry `0x738E8` selects the handler block at `0x73A0C`, which calls `setBaseSoldierScript` at `0x73A14`. ARMv6 jump-table entry `0x7512C` selects `0x75250`, with the call at `0x75258`. The handler returns zero synchronously (ARMv7 `0x6F5E8`; ARMv6 `0x70DFC`); the shared caller postamble increments `Script +0x10C` at ARMv7 `0x73BB8/0x73BBC` and ARMv6 `0x753FC/0x75400`.

The first gate is `Game +0xA7E4 == 2`, which returns before command data is read: ARMv7 load/compare/branch `0x6F3D4/0x6F3D8/0x6F3DC`; ARMv6 literal-pool word `0x70E0C=0xA7E4`, Game load `0x70BE8`, compare/branch `0x70BEC/0x70BF0`.

Command bytes are read as signed bytes where noted:
- `+1`: if `-1`, use signed byte `+2` as the BASE_DATA index (ARMv7 `0x6F424`; ARMv6 `0x70C38`). Otherwise use `STATE_DATA[byte+1] +0x04` as the BASE_DATA index (array lookup/read ARMv7 `0x6F3FC/0x6F400`, ARMv6 `0x70C10/0x70C14`). A result of `-1` logs and returns (ARMv7 `0x6F404–0x6F420`; ARMv6 `0x70C18–0x70C34`).
- `+3..+4`: BE16 value read by `FileManager::GetBuffTo2Byte(command,3)` (call ARMv7 `0x6F430`; ARMv6 `0x70C44`).
- `+5`: signed branch selector (load/compare ARMv7 `0x6F438/0x6F43C`; ARMv6 `0x70C4C/0x70C50`). Nonzero calls `Game::AddSoldier(baseIndex, BASE_DATA[baseIndex].owner_state_index, value)` (ARMv7 `0x6F468`; ARMv6 `0x70C7C`) and bypasses this handler's direct Sally/ArmyInit branch. Zero enters the bounded direct-update path below.

For byte `+5 == 0`, `value-1` is compared unsigned against `0x3E6`; out-of-range values return before `IsSallyBase`. This accepts values 1..999 and excludes zero and values above 999: ARMv7 subtract/limit/compare/branch `0x6F470–0x6F47C`; ARMv6 subtract `0x70C88`, literal-pool limit `0x70E14=0x3E6`, compare/branch `0x70C8C/0x70C90`.

### Sally branch — clamp provisional army, then calculate only the remainder

The direct `IsSallyBase(baseIndex)` calls are ARMv7 `0x6F488` and ARMv6 `0x70C9C`. The caller does not directly read `Game +0xA698`; the helper performs the predicate. If false, control skips the provisional-row work and retains the full requested value for the ordinary BASE_DATA writes. If true:

1. Read the provisional row index from `Game +0xABB8` and resolve the 30-entry ARMY_DATA array. ARMv7 materializes `0xABB8` at `0x6F498`, reads it at `0x6F4A0/0x6F4B0`, and resolves rows at `0x6F4A8/0x6F4C0`. ARMv6 literal-pool word `0x70E18=0xABB8` is loaded at `0x70CAC`; the scalar is read at `0x70CB8/0x70CC4`, and rows are resolved at `0x70CBC/0x70CD4`.
2. Read current `ARMY_DATA +0x08`, compare it with `value-1`, and store the lesser value back to the same provisional row. ARMv7 read/compare/select/store `0x6F4C8–0x6F4DC`; ARMv6 `0x70CDC–0x70CF0`. The comparison is signed (`LT`/`GE` conditional selection); the code does not add the provisional amount to the BASE_DATA value at this point.
3. Re-read the resulting `ARMY_DATA +0x08`. If nonzero, skip cleanup. If zero, call `ArmyInit(Game +0xABB8)` and only after it returns store the zero register to byte `Game +0xA698`. ARMv7 re-read/zero test `0x6F4F8–0x6F500`, `ArmyInit` call `0x6F50C`, A698 address materialization/store `0x6F514/0x6F518`. ARMv6 re-read/zero test `0x70D0C–0x70D14`, call `0x70D20`, and A698 literal-pool word `0x70E1C=0xA698` is loaded/stored at `0x70D28/0x70D2C`. The stored register is the just-tested zero value.
4. Re-read the same row's `+0x08` after the optional `ArmyInit`, then compute `delta = original value - resulting provisional soldierCount`. ARMv7 read/subtract `0x6F530/0x6F534`; ARMv6 `0x70D44/0x70D48`. This remainder, rather than the original full amount, is what enters the BASE_DATA soldier and dispatch slots. If `ArmyInit` ran, its documented partial reset leaves row `+0x08=0`, so the remainder becomes the full requested value.

### BASE_DATA writes and untouched pending state

The handler reads the selected base's owner from `BASE_DATA +0x04` (ARMv7 `0x6F548`; ARMv6 `0x70D5C`). It writes the computed amount/delta to matching soldier and dispatch slots:
- Neutral owner `-1`: `BASE_DATA +0x18` soldier slot and `BASE_DATA +0x9C` dispatch slot (ARMv7 stores `0x6F5D4/0x6F5E4`; ARMv6 `0x70DE8/0x70DF8`).
- Non-neutral owner: soldier slot `BASE_DATA +0x08 + 4*owner` (ARMv7 store `0x6F588`; ARMv6 `0x70D9C`) and dispatch slot `BASE_DATA +0x8C + 4*owner` (ARMv7 `0x6F5B8`; ARMv6 `0x70DCC`). The five-word dispatch family `+0x8C..+0x9F` is identified in `BASE_DATA_NATIVE_SNAPSHOT.md`; the five pending-send words begin separately at `+0xA0`.

**Negative references:** this handler has no direct `Game +0xA698` load (its gate is `IsSallyBase`), no write to the scalar `Game +0xABB8`, and no access to the pending-send family `BASE_DATA +0xA0..+0xB3`. The provisional row's `+0x08` is the only ARMY_DATA field read/written in the Sally block. `ArmyInit` is called only after the resulting provisional count is zero; the byte A698 is cleared after that call. ABB8 can therefore remain a stale scalar after the row has been reset, as documented in the ARMY_DATA notes.

The byte `+5 != 0` route delegates to `AddSoldier`; it must not be merged with the byte `+5 == 0` path traced here. The handler's top-level `Game +0xA7E4 == 2` early return occurs before either route. `AddSoldier`'s separate selector-2 Sally adjustment is recorded in section 21 and is not executed through this command while the top-level selector-2 guard holds.

The ARMv6 and ARMv7 control flow and data effects agree. Their literal-pool differences are listed above; no scalar ABB8 clear is present in either slice.


## 31. GameSceneInit — Sally mode byte reset without a provisional-row free

Confirmed from the supplied universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). Function entries: ARMv7 `0x38034`; ARMv6 `0x391A0`.

### Initialization order

Both slices have the same ordering:
1. `GameSceneInit()` calls `Game::initBase()` first: ARMv7 `0x38048`; ARMv6 `0x391B4`.
2. It calls `WarInfo::init()` next: ARMv7 `0x38050`; ARMv6 `0x391BC`.
3. It then resets the Sally mode byte `Game +0xA698` to zero, before scroll-limit setup and the remainder of scene initialization. ARMv7 materializes the offset with `movw r5,#0xA698` at `0x38064` and stores a zero byte at `0x3807C`. ARMv6 loads `r5` from literal-pool word `0x392B4=0x0000A698` at `0x391C4` and stores a zero byte at `0x391E8`.

Adjacent raw writes, kept numeric rather than assigned undocumented meanings: `Game +0xA688=1` (ARMv7 `0x38074`, ARMv6 `0x391E4`) and `Game +0xA68C=0` (ARMv7 `0x38080`, ARMv6 `0x391EC`). After later camera/state initialization, the method calls `setDialogMode(0)` (ARMv7 `0x38128`, ARMv6 `0x39294`) and `setProcess(2)` (ARMv7 `0x38134`, ARMv6 `0x392A0`); the final `Game +0xA890=0` store is at ARMv7 `0x38138` / ARMv6 `0x392A4`.

### Direct Sally-field and cleanup classification

- `Game +0xA698`: one direct byte clear in the method in each slice, at the addresses above. There is no direct A698 read and no nonzero activation store.
- `Game +0xABB8`: no direct read or write in `GameSceneInit()` in either slice. The adjacent V6 literal pool at `0x392B0..0x392C0` contains A688, A698, A804, A890 and A624, but no ABB8 word.
- `ArmyInit`: no direct call in `GameSceneInit()`.
- `IsSallyBase`: no direct call in `GameSceneInit()`.
- Pending-send slots `BASE_DATA +0xA0..+0xB3`: no direct access in the method.

This is a **mode-byte reset**, not a proven Sally provisional-row release. The method clears A698 but does not itself call `ArmyInit(Game +0xABB8)` or clear the ABB8 scalar. Do not infer that the provisional ARMY_DATA record is freed from this flag clear alone; any such effect would need separate evidence from a callee or another lifecycle path.

### Callee boundary

The preceding `initBase()` body was checked in both slices: it directly clears `Game +0xA88C`, refreshes sorted base/army data and performs map/state initialization, but it contains no direct A698/ABB8 reference and no direct call to `IsSallyBase` or `ArmyInit`. `WarInfo::init()` was also checked in both slices; no direct A698/ABB8 reference or Sally predicate/ArmyInit call was found. This statement is limited to these function bodies; it is not a claim that every transitive helper below `initBase()` is globally free of Sally-related behavior.

### GameSceneInit direct callers

The disassembly contains eleven direct callsites in each slice. ARMv7: `0x381EC`, `0x382E8`, `0x387A0`, `0x393E0`, `0x39420`, `0x39500`, `0x39C60`, `0x3A088`, `0x3A384`, `0x3A484`, `0x3A6B0`. ARMv6: `0x3936C`, `0x39488`, `0x39950`, `0x3A5B0`, `0x3A5F0`, `0x3A6D0`, `0x3AE68`, `0x3B298`, `0x3B5AC`, `0x3B6C8`, `0x3B908`. These are xrefs only; the lifecycle effect documented here is the shared method body, not an assumption that all callers represent the same UI/game transition.

The ARMv6 and ARMv7 direct reset/order agrees. The Sally mode byte is cleared after the two initialization callees return, while the provisional-index scalar and provisional row are not directly reset by this method.


## 32. Game constructor — provisional Sally index defaults to -1

Confirmed from the supplied universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). `Scene::Game::Game()` C2 entries: ARMv7 `0x32400`, ARMv6 `0x334D0`; C1 thunks: ARMv7 `0x33BC4`, ARMv6 `0x34CB0`.

The C2 constructor explicitly initializes both the transient Sally provisional-row scalar `Game +0xABB8` and the adjacent Teleporter handoff scalar `Game +0xABBC` to `-1`:
- ARMv7: `movw r3,#0xABB8` at `0x338DC`, computes `+4` at `0x338E0`, forms `-1` in `r2` at `0x338F8`, then stores ABB8 at `0x338FC` and ABBC at `0x33904`.
- ARMv6: literal-pool word `0x34368=0x0000ABB8` is loaded at `0x349B4`; `+4` is computed at `0x349D4`, `-1` formed at `0x349E0`, then the stores are `0x349E8` (ABB8) and `0x349F0` (ABBC).

Within the Game C2 body there is no direct initialization store or read of `Game +0xA698`, no direct `ArmyInit`/`IsSallyBase` call, and no call to `GameSceneInit`. The explicit A698 zero reset is a separate `GameSceneInit` effect documented in section 31; do not infer that the Game constructor also initializes that byte.

This establishes the constructor default of the ABB8 scalar only. It does not by itself identify or free any ARMY_DATA row; runtime row reset remains the separate partial `ArmyInit` operation (see section 34 and `ARMY_DATA_NOTES.md`).


## 33. ARMY_DATA constructor and Game's thirty-row array construction

Confirmed from the supplied universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`).

### Full ARMY_DATA C2 constructor profile

C2 entries are ARMv7 `0x6B3F4` and ARMv6 `0x6CBAC`; C1 thunks are ARMv7 `0x6B43C` and ARMv6 `0x6CBF4` (each C1 thunk branches directly to its C2 body). Both slices store the same fourteen 32-bit words:

| ARMY_DATA offset | Default | ARMv7 store | ARMv6 store |
|---:|---:|---:|---:|
| `+0x00` | `-1` | `0x6B400` | `0x6CBB8` |
| `+0x04` | `-1` | `0x6B404` | `0x6CBBC` |
| `+0x08` | `0` | `0x6B408` | `0x6CBC0` |
| `+0x0C` | `-1` | `0x6B40C` | `0x6CBC4` |
| `+0x10` | `-1` | `0x6B410` | `0x6CBC8` |
| `+0x14` | `-1` | `0x6B414` | `0x6CBCC` |
| `+0x18` | `-1` | `0x6B418` | `0x6CBD0` |
| `+0x1C` | `-1` | `0x6B41C` | `0x6CBD4` |
| `+0x20` | `0` | `0x6B420` | `0x6CBD8` |
| `+0x24` | `1` | `0x6B424` | `0x6CBDC` |
| `+0x28` | `-1` | `0x6B428` | `0x6CBE0` |
| `+0x2C` | `-1` | `0x6B42C` | `0x6CBE4` |
| `+0x30` | `0` | `0x6B430` | `0x6CBE8` |
| `+0x34` | `1` | `0x6B434` | `0x6CBEC` |

C2 returns at ARMv7 `0x6B438` / ARMv6 `0x6CBF0`. The record size is `0x38` bytes (14 words). This is the complete constructor profile, not the smaller runtime `ArmyInit` reset described in section 34.

### Game C2 constructs 30 rows in three batches of ten

The `boost::array<ARMY_DATA,30>` begins at `Game +0x9D50`; each row is `0x38` bytes, giving a total extent of `30 * 0x38 = 0x690` bytes.
- ARMv7 computes the base from `Game +0x9D00` then adds `0x50` at `0x32CC8/0x32CD0`; first C1 constructor call is `0x32CE8`. The loop's ten explicit C1 calls address offsets `0x00,0x38,...,0x1F8` from the current batch base (`0x32CE8`, then `0x33A10..0x33AB0`). It advances the batch base by `560 = 10*0x38` at `0x33ABC`, compares it with `start+1680` at `0x33AC0`, and loops to `0x32CDC` at `0x33AC8` while not at the end.
- ARMv6 computes the same `Game +0x9D50` base at `0x33D98/0x33DA0`; first C1 call is `0x33DB8`. Ten explicit constructor calls address offsets `0x00,0x38,...,0x1F8` from each batch base (`0x33DB8`, then `0x34AFC..0x34B9C`). It advances by `560` at `0x34BA8`, compares with `start+1680` at `0x34BAC`, and loops to `0x33DAC` at `0x34BB4` until all three batches are complete.

Because each ARMY_DATA constructor sets `+0x00=-1`, all thirty rows begin with the native free-row sentinel; `GetFreeArmy()` can consequently return the first row before any army is allocated. This constructor-time availability must not be conflated with a later `ArmyInit()` partial reset or with the transient `Game +0xABB8` scalar.


## 34. ArmyInit — three-word partial reset and separate A800 release marker

Confirmed from the supplied universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). Function entrypoints: ARMv7 `0xF9B8`; ARMv6 `0x10390`.

### Row selection and exact writes

Both slices resolve the selected `ARMY_DATA` row through the 30-entry array at `Game +0x9D50`, stride `0x38`, then perform exactly three field writes:

| Destination | Value | ARMv7 instruction | ARMv6 instruction |
|---|---:|---:|---:|
| `ARMY_DATA[index] +0x00` | `-1` | `0xF9E0` | `0x103B8` |
| `ARMY_DATA[index] +0x04` | `-1` | `0xFA04` | `0x103D8` |
| `ARMY_DATA[index] +0x08` | `0` | `0xFA14` | `0x103EC` |

The +0x04 row store is distinct from the conditional A800 store. Exact sequence:
- ARMv7: `0xF9E0` writes row `+0x00=-1`; `0xF9E4` loads address `Game +0xA800`, `0xF9E8` reads its word, `0xF9EC` compares with the requested row index, and `0xF9F4` conditionally writes `-1` to `Game +0xA800` only on equality. It then re-resolves the row and `0xFA04` writes row `+0x04=-1`; `0xFA14` writes row `+0x08=0`.
- ARMv6: `0x103B8` writes row `+0x00=-1`; `0x103BC` loads `Game +0xA800`, `0x103C0` reads its word, `0x103C4` compares with the requested row index, and `0x103C8` conditionally writes `-1` to `Game +0xA800`. It then re-resolves the row and `0x103D8` writes row `+0x04=-1`; `0x103EC` writes row `+0x08=0`.

### Important negative findings

- The scalar compared and conditionally cleared is `Game +0xA800` (`43008` decimal), **not** the Sally provisional index `Game +0xABB8` (`43960` decimal).
- There is no direct `Game +0xABB8` read or write in `ArmyInit` in either slice. It is not cleared by the routine, even when the row is reset.
- There is no direct `Game +0xA698` read or write in `ArmyInit` in either slice. The Sally mode byte must be cleared by its caller/other lifecycle operation.
- No other ARMY_DATA word from `+0x0C` through `+0x34` is written. In particular route, progress, event and presentation words remain untouched. No reservation-mask clear occurs in this routine.
- The method does not call `IsSallyBase` or `GameSceneInit`; the only non-array side effect is the conditional `Game +0xA800` sentinel clear.

This is a three-word **runtime partial reset**, not the fourteen-word `ARMY_DATA::ARMY_DATA()` construction profile in section 33. Free-row allocation is established by `+0x00=-1`; stale trailing words after this operation are expected and cannot be interpreted as a live record without the owner sentinel and caller state.


## 35. Exhaustive direct ArmyInit census and A698 writer cross-check

Source: supplied universal Mach-O SHA-256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de. This is a direct-call (BL) census from both executable slices, not a claim about arbitrary indirect calls or runtime aliasing.

### Direct ArmyInit callsites — 24 instruction sites per slice

A complete symbol-target scan finds 24 direct calls to Scene::Game::ArmyInit(int) in ARMv7 and the same 24 in ARMv6. They group as follows:

| Caller | ARMv7 call VA(s) | ARMv6 call VA(s) | Argument / lifecycle classification |
|---|---|---|---|
| updateGameEnd() | 0x12CE0, 0x12CF0, 0x12CFC, 0x12D30, 0x12D40, 0x12D4C, 0x12D58, 0x12D64, 0x12D70, 0x12D7C, 0x12D88, 0x12D98 | 0x13720, 0x13730, 0x1373C, 0x13770, 0x13780, 0x1378C, 0x13798, 0x137A4, 0x137B0, 0x137BC, 0x137C8, 0x137D8 | Bulk end-game reset of all 30 ARMY_DATA rows; no direct A698/ABB8 access |
| ArmyVanish(int,int) | 0x15C60 | 0x16774 | Frees the row index passed to ArmyVanish; no direct A698/ABB8 access |
| updateBombItem() | 0x162AC | 0x16DCC | Sally zero-troop cleanup; section 22 |
| cancelArmy() | 0x185D8 | 0x191E0 | Sally explicit rollback; section 22 |
| BombardFunc() | 0x1C1F4 | 0x1CE6C | Sally zero-troop cleanup; section 23 |
| SetBattle() | 0x2B43C | 0x2C364 | Resets the battle's input army row; Sally SetBaseUser handoff is caller-specific; sections 8 and 27 |
| BetrayFunc() | 0x2B5B0 | 0x2C4DC | Conditional Sally provisional-row merge/reset; section 25 |
| teleportArmyArrival() | 0x2BB74 | 0x2CAB0 | Frees the separate Teleporter row selected by Game +0xABBC, not the Sally scalar +0xABB8; section 20 |
| ArmyArrival(int) | 0x2CB0C | 0x2DA84 | Frees the ordinary moving-army index passed to ArmyArrival after destination dispatch settlement |
| DamageCalculate() | 0x2EAB8, 0x2EB38 | 0x2FA64, 0x2FAE4 | Sally nonzero/zero pending settlement alternatives; section 28 |
| Script::setBaseSoldierScript() | 0x6F50C | 0x70D20 | Sally zero-result cleanup; section 30 |
| Script::expressionScript() | 0x70738 | 0x71F64 | Frees the separate row selected by Game +0xA800 when its soldier count is non-positive; not ABB8; no direct A698 access |

The 12 call instructions in updateGameEnd() are not just 12 rows: they cover every index 0..29. The function calls ArmyInit directly for indices 0, 1 and 2, then loops over indices 3..11, 12..20 and 21..29 through the remaining nine call instructions. After the row reset it writes Game +0xA890=0 and calls setProcess(11). Its body does not read or write Game +0xA698 or Game +0xABB8.

### Non-Sally caller details

- ArmyVanish() calls ArmyInit on its explicit row-index argument before its optional splash-animation work. All four direct ArmyVanish callsites in each slice are inside ArmyCarry(). ArmyCarry scans the 30 rows and matches the route tuple (row +0x0C source, +0x10 direction, +0x14 target, +0x18 chain) before calling ArmyArrival or ArmyVanish with the scanned row index. The ArmyVanish/ArmyCarry bodies have no direct A698 or ABB8 reference; the row is selected by route matching, not loaded from the Sally scalar.
- teleportArmyArrival() loads its row from Game +0xABBC, calls ArmyInit on that row, then writes +0xABBC=-1 (ARMv7 0x2BB80; ARMv6 0x2CABC). This is the separate Teleporter handoff slot. The prior Sally-to-Teleporter transfer in singleTapEndSelectItemBase is already covered by section 20.
- ArmyArrival() receives an ordinary army-row index as its function argument. The ArmyInit call follows the destination dispatch-pool update at BASE_DATA +0x8C; neither A698 nor ABB8 is directly read or written in this function. A Sally-created army can enter this routine only after it has been committed to ordinary movement by the already-documented troop/SetArmyMove path; the routine itself is not a Sally-mode reset.
- Script::expressionScript() reads the row index from Game +0xA800 immediately before the ArmyInit call (V7 0x7072C–0x70738; V6 0x71F5C–0x71F64). The branch first checks the row's +0x08 soldier count; when it is non-positive it clears the source direction reservation bit and frees the A800-selected row. A800 is the separate event-armed-row marker handled by ArmyInit section 34, not the Sally index ABB8. This handler has no direct A698/ABB8 reference.

### A698 writer coverage versus actual row reset

The direct A698 writer list in section 6 is now complete and includes both DamageCalculate stores. The direct ArmyInit census above adds several callers that do not clear A698: end-game bulk reset, ArmyVanish, ArmyArrival, and the A800 Script row release. The Teleporter arrival resets ABBC. These must not be added to the Sally-byte clear table or described as ABB8 cleanup without further evidence.

Open guard question: updateGameEnd() resets all 30 rows and then selects process 11, but does not clear A698 or ABB8. The GameScene process dispatcher reaches updateGameEnd from process 11 (ARMv7 0x38920; ARMv6 0x39AE4). This audit has not yet established which transition first enters process 11, or proved that A698 is always zero before the bulk row reset. Therefore it is confirmed that the end-game bulk reset does not clear the Sally byte; whether a live Sally mode can reach this path remains open. Do not infer either a reachable bug or an implicit flag reset.

The direct ARMv6/ARMv7 ArmyInit call census and A698 store census now agree. No unexplained direct BL ArmyInit site remains; the remaining uncertainty is the process-11 entry guard and the independent runtime/device timing questions already recorded elsewhere.


## 36. Process-9 → process-10 → process-11 transition and the Sally guard boundary

Source: the supplied universal Mach-O, SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. The same executable bytes were re-hashed from the existing project ZIP before this pass. ARMv6 and ARMv7 control flow was compared.

### Confirmed transition chain

1. The GameScene switch dispatches process 10 to `updateGameEnd()`: ARMv7 branch at `0x38920`; ARMv6 branch at `0x39AE4`. Process 11 dispatches to `updateFadeOut()`: ARMv7 `0x3892C`; ARMv6 `0x39AF0`. These are distinct adjacent switch arms.
2. The only direct process-10 setter found in the `updateGamePlay()` body is the branch after the `Game +0xA850` sentinel test. ARMv7: load `+0xA850` at `0x30E18`, compare against -1 at `0x30E20`, non--1 branch clears `ChangeBaseUser::clearQueue()` at `0x30E28–0x30E30`, writes `Game +0xA890=0` at `0x30E38–0x30E40`, and calls `setProcess(10)` at `0x30E48`. ARMv6: the equivalent load uses the literal-pool word `0xA850` at `0x31E48–0x31E50`; compare at `0x31E54`; queue clear at `0x31E58–0x31E60`; `+0xA890=0` at `0x31E64–0x31E70`; `setProcess(10)` at `0x31E78`.
3. `updateGameEnd()` then runs under process 10. After its 30-row `ArmyInit` bulk reset it writes `Game +0xA890=0` and tail-branches to `setProcess(11)`: ARMv7 `0x12D0C–0x12D24`; ARMv6 `0x1374C–0x13764`. The next GameScene dispatch is process 11 → `updateFadeOut()`.

### Sally guard boundary

- The process-9 → process-10 branch tests `Game +0xA850 == -1`; its local branch contains no read/test of `Game +0xA698`.
- The process-10 `updateGameEnd()` tail also contains no read/test or reset of `Game +0xA698` or `Game +0xABB8`; section 35 already records the full-row reset and this scalar boundary.
- **Open:** this proves the explicit transition arms do not themselves guard on A698. It does not yet prove that `+0xA850 != -1` can coexist with active Sally mode. The authoritative writers/clearers and lifecycle meaning of A850, plus the same-pass effects of `SetGameEnd`, `BombardFunc`, `updateBombItem` and `ChangeBaseUser::update/clearQueue`, still need a bounded cross-reference. Do not claim either a reachable active-Sally path or an implicit exclusion until that relation is proven.


## 37. A850 winner-state marker — direct writer census

Source: the supplied universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. The reference census below was compared in both ARM slices.

### Confirmed meaning and direct accesses

- `Game::hasWinner()` reads `Game +0xA850`, adds 1, and returns true exactly when the result is nonzero. Its native sentinel is therefore `-1` = no winner; every other stored value satisfies this predicate. ARMv7 `0xE884–0xE894`; ARMv6 `0xF1FC–0xF20C`.
- `Game::updateFadeOut()` compares `Game +0xA850` against `Game +0xA7E8` (active state index). Equality takes the result route for the applicable mode; inequality takes the GameOver route. ARMv7 `0x34DBC–0x34DD0`; ARMv6 `0x35EAC–0x35EC0`. This supports interpreting A850 as the winner/state selector, not as the Sally row index.
- On every successful `GameStart(bool)` path, both ARM slices write `-1` to A850 after the bool-dependent initialization paths converge. The `bool` argument does not bypass this store: ARMv7 branch at `0x37F44` targets the common tail at `0x3800C`, followed by the A850 store at `0x3801C`; ARMv6 branch at `0x39098` targets `0x39160`, followed by the A850 store at `0x39170`. A failed `LoadMapData` path returns before this block.
- The other identified direct writer is `Script::gameEndScript(std::string const&)`: it sign-extends command byte `+1` and stores that signed value to Game +0xA850, then calls `ScriptStackClear()`. ARMv7 `0x6E7C0–0x6E7CC`; ARMv6 `0x6FFB8–0x6FFC4`.
- The complete direct A850 cross-reference scan in these symbolised slices found the paired accesses in `hasWinner`, `turnEnd`, `updateComputer`, `updateGamePlay`, `updateFadeOut`, `GameStart`, `suspendLoad`, and `gameEndScript`. Among those, the direct stores are the GameStart reset and gameEndScript operand store; the other listed sites load/compare the value. This is a direct-reference census, not a claim about arbitrary indirect aliases.

### Relevance to the process-10 transition

The process-9 gate already documented in section 36 tests A850 != -1. The value is normally reset by GameStart, then can be set by the Script opcode-40 handler using its signed operand. The process-9 GameScene path calls `Script::EventCtrl()` before its per-process switch, but this alone does not yet prove that opcode 40 can execute while A698 is active or that the Sally row survives the rest of that update pass.

**Open:** prove or disprove the coexistence of non--1 A850 and nonzero A698 using the bounded process-9 event path. Do not equate the ability of gameEndScript to write A850 with proof that an active Sally selection can reach process 10.


## 38. Process-9 EventCtrl dispatch of opcode 40

Source: supplied universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 disassembly.

### Confirmed same-GameScene call order

- In `GameScene()`, after `updateFlagAnimation()` and `updateDialog()`, the dialog gate returns only when a dialog remains active and `Game +0xA7E4 != 5`. It then reads `Game +0xA844`. Process 8 is the sole early special-case return before EventCtrl.
- For process 9, `GameScene()` calls `Script::EventCtrl()` first, then `Script::isRun()`, and only then enters the process switch. ARMv7: EventCtrl call `0x38810`, isRun call `0x38818`, process switch `0x38834` with process-9 arm `0x38914`. ARMv6: EventCtrl call `0x39A24`, isRun call `0x39A2C`, process switch `0x39A48` with process-9 arm `0x39B28`.
- `EventCtrl()` calls `ScriptFunc()` as its first sub-operation, before MessageFunc, optional SelectFunc and the visual/effect functions. ARMv7 `0x73C08`; ARMv6 `0x75410`.
- `ScriptFunc()` does not exclude process 9. Its process-selector early returns are for 0, 18, 24 and 36; process 9 passes those checks. If the Script current stack/index `+0x108` is not -1 and the current command is eligible, the opcode jump table dispatches it.
- Opcode 40's jump-table arm calls `gameEndScript()`: ARMv7 `0x73B88–0x73B90`; ARMv6 `0x753CC–0x753D4`. `gameEndScript()` sign-extends command byte +1 into `Game +0xA850`, calls `ScriptStackClear()`, and returns 1 (ARMv7 `0x6E7C0–0x6E7D4`; ARMv6 `0x6FFB8–0x6FFCC`).
- `ScriptStackClear()` sets Script +0x108, +0x110 and +0x118 to -1 after clearing its 16 parent-stack slots (ARMv7 `0x6E79C–0x6E7AC`; ARMv6 `0x6FF94–0x6FFA4`). Thus `isRun()`, which returns true iff Script +0x108 != -1 (ARMv7 `0x6D734–0x6D740`; ARMv6 `0x6EF28–0x6EF34`), is false after opcode 40. GameScene therefore proceeds to its process-9 switch arm in that same call.
- The process-9 arm tail-branches to `updateGamePlay()`: ARMv7 `0x38914`; ARMv6 `0x39B28`. The process selector is not changed by opcode 40 itself.

### Sally boundary

**Confirmed:** no A698 test appears in the described GameScene → EventCtrl → ScriptFunc → opcode-40 → isRun path. Opcode 40 can set the A850 winner selector before the process-9 `updateGamePlay()` body runs, provided the ordinary GameScene dialog gate passes and the Script cursor points at opcode 40.

**Still Open:** whether a live active-Sally state is preserved through the subsequent `updateGamePlay()` same-pass operations before its A850 != -1 test. The next bounded step is to inspect only the actual Sally reset branches in `SetGameEnd()`, `BombardFunc()`, `updateBombItem()`, and `ChangeBaseUser::update()/clearQueue()`, in execution order. No claim is made yet that A698 is still nonzero at the final A850 branch.


## 39. Same-pass A698 cleanup audit after opcode 40

Source: the supplied universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 control-flow and direct-store comparison.

The relevant order inside process-9 `updateGamePlay()` after GameScene has dispatched opcode 40 and cleared the Script stack is: optional longTap/gauge work → `updateComputer()` → `TurnEndFunc()` → `SetGameEnd()` → `BombardFunc()` → lava animation → `updateBombItem()` → `WarInfo::update()` → `Script::isRun()` → `ChangeBaseUser::update()` → A850 test → `ChangeBaseUser::clearQueue()` and `setProcess(10)` if A850 != -1. Paired calls: ARMv7 `0x30DC4, 0x30DCC, 0x30DD4, 0x30DDC, 0x30DEC, 0x30DF8, 0x30E00, 0x30E14, 0x30E30, 0x30E48`; ARMv6 `0x31DF4, 0x31DFC, 0x31E04, 0x31E0C, 0x31E1C, 0x31E28, 0x31E30, 0x31E44, 0x31E60, 0x31E78`.

### Confirmed branch behavior of the four targeted helpers

- `SetGameEnd()` does not reference or write A698. Its paired bodies evaluate entered-state/alive-soldier conditions, set EventCheck flags and issue EventCheck calls; its result branch may select another process and show WinAnimation, but it does not call an A698 cleanup operation. The function's complete direct A698 census is negative.
- `BombardFunc()` has an outer Bombard gate: ARMv7 reads Game +0xA804 at `0x1BE54–0x1BE64` and exits on zero; ARMv6 equivalent is `0x1CACC–0x1CADC`. Its Sally cleanup path loads the row indexed by Game +0xABB8 and tests row +0x08. ARMv7 compares at `0x1C1E0–0x1C1E8`; nonzero branches around cleanup to `0x1C204`. Only zero calls ArmyInit at `0x1C1F4` and stores A698=0 at `0x1C200`. ARMv6: compare `0x1CE58–0x1CE60`, nonzero branch to `0x1CE7C`, zero path ArmyInit `0x1CE6C` and A698 zero store `0x1CE78`.
- `updateBombItem()` likewise has an outer Bomb-item gate: ARMv7 reads A806 at `0x15F3C–0x15F48`; ARMv6 `0x16A5C–0x16A68`. Its Sally cleanup compares provisional army +0x08: ARMv7 `0x16294–0x1629C`; nonzero branches to `0x162B8`. Only zero calls ArmyInit `0x162AC` and stores A698=0 at `0x162B4`. ARMv6: compare `0x16DB4–0x16DBC`, nonzero branches `0x16DD8`, zero calls ArmyInit `0x16DCC` and stores A698=0 at `0x16DD4`.
- `ChangeBaseUser::update()` and `clearQueue()` only advance/drop the popup deque's front entries and update that helper's queue cursors; their bodies do not call Game::SetBaseUser and do not read/write A698. ARMv7/ARMv6 shared addresses: update `0x9E7D0–0x9E820`; clearQueue `0x9E824–0x9E864`.

### Confirmed positive provisional-row path

`longTapGauge()` first checks A698 and returns when it is zero. While A698 is active, it resolves the selected base +0xA620 and active state +0xA7E8, computes pending amount, then writes that pending amount to provisional `ARMY_DATA[Game +0xABB8] +0x08`. ARMv7: A698 gate `0x11788–0x11798`; provisional-row write `0x11818–0x11850`. ARMv6: gate `0x12194–0x121A4`; row write `0x12224–0x1225C`. A positive pending amount therefore produces a positive provisional troop count while the Sally byte remains active.

**Static conclusion:** the four targeted post-opcode helpers do not impose an unconditional A698 reset. The two Bomb cleanup paths clear it only when their outer feature gate is active and the provisional troop count is zero; a positive provisional count takes the branch around the clear. `longTapGauge()` proves that positive provisional count is a native state while A698 is nonzero. This removes the hypothesized mandatory same-pass Sally reset at the process-9 A850 transition.

**Still Open:** this is not yet a proof that a supplied event script containing opcode 40 is actually admitted during a live Sally interval. The remaining bounded check is the process-9 `updateComputer()/TurnEndFunc()` indirect cleanup edges plus a real event-data occurrence/reachability check for opcode 40. Keep the final native overlap claim Open until that input/event path is evidenced; do not claim device/live timing.


## 40. Bundled SetGameEnd → EventCheck → opcode-40 route

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; bundled `map.dat` SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`. ARMv6 and ARMv7 control flow agree.

### Actual first-Story event record

In the first Story `map.dat` section (file range `[0x3C,0x1699)`), Script::LoadMapEvent reaches event-count byte at section offset `0x1237` (file offset `0x1273`): count 6. Event index 4 has:

- 30-byte descriptor: `0504010e0101000000000000000000000000040000000000000000000000`;
- descriptor +1 (event type) = 4;
- +6 (appearance condition) = 0, so IsEventAppear takes its immediate-success branch;
- +18 (EventCheck selector) = 4;
- +19 = 0 (state selector);
- nested-string count = 4.

Its four nested Script command records, in order, are:

| Index | Marker/opcode | Payload bytes | Raw role |
|---:|---:|---|---|
| 0 | 28 | `0A` | wait |
| 1 | 0 | `195B02000100` | message |
| 2 | 30 | `00010014` | opcode 30 command |
| 3 | 40 | `03` | gameEndScript operand 3 |

The opcode-40 nested record begins at section offset `0x150D` (file offset `0x1549`) and stores one signed command operand byte `03`. The Script opcode map and gameEndScript handler are already documented in MAP_EVENT_NOTES and lifecycle section 37; this is a real bundled command, not a synthetic fixture.

### Native admission path from SetGameEnd

`updateGamePlay()` calls `SetGameEnd()` before its final A850 test (the process-9 call order is in GAME_UPDATE_DISPATCH_NOTES.md, section 9). SetGameEnd iterates each entered-state bit in Game +0xA7EC. For state 0:

1. It requires the state-0 entered bit (bit 0) to be set.
2. It requires Game +0xA810 state-0 ruin flag to be false.
3. It calls `GetSoldier(0)` and proceeds only when the result is zero.
4. It sets the Game +0xA810 state-0 flag, then calls `EventCheck(4,4,0,0)` and `EventCheck(4,7,0,0)`.

Paired addresses for the state-0 branch:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetGameEnd entry | `0x15CA4` | `0x167B8` |
| test entered-state bit 0 | `0x15CBC` | `0x167CC` |
| read ruin flag 0 | `0x15CD8–0x15CE0` | `0x167EC–0x167F4` |
| GetSoldier(0) | `0x15CE8` | `0x167FC` |
| set ruin flag 0 | `0x15D08` | `0x1681C` |
| EventCheck(4,4,0,0) | `0x15D1C` | `0x16830` |
| EventCheck(4,7,0,0) | `0x15D34` | `0x16848` |

For type-4 EventCheck, the second argument is matched to descriptor byte +18; selector 4's CheckExtraEvent branch compares descriptor signed byte +19 with the third EventCheck argument. Therefore the bundled record above matches `EventCheck(4,4,0,0)`. Its appearance byte +6 is zero. EventCheck reserves the matching event only while `hasWinner()` is false; at this point A850 is still -1. Because the process-9 EventCtrl for this frame already ran before updateGamePlay, the newly reserved event is first advanced on a later GameScene EventCtrl call.

The event command list then reaches opcode 40, which writes signed operand `3` to Game +0xA850 and calls ScriptStackClear. Script::isRun() consequently returns false, and GameScene can dispatch process 9 to updateGamePlay in that same GameScene call. This is the concrete bundled path from SetGameEnd's state-loss check to the A850 process-10 gate.

### Sally overlap boundary

**Confirmed:** SetGameEnd has no A698 read/test/clear. Its state-0 EventCheck path is independent of Game +0xA7E8 (active state) and of the Sally provisional index. The event's commands are wait, message, opcode 30 and opcode 40; none is a Sally cleanup opcode. The existing Sally lifecycle evidence also proves that a positive provisional ARMY_DATA[ABB8].+0x08 can exist while A698 is nonzero, and the Bombard/updateBombItem A698 clears are conditional on that count being zero.

**Still Open:** this establishes a real bundled event-admission path and removes the idea that opcode 40 is only an abstract dispatch-table possibility. It does not yet prove that the *preceding* `updateComputer()` and `TurnEndFunc()` work in the same process-9 pass cannot clear Sally before SetGameEnd, or prove an actual device/runtime occurrence of the conditional state-0-loss predicate while another state has active Sally. Next bounded audit: only the indirect A698 clear edges in `updateComputer()/ComputerUseItem()/ComputerFunc()` and `TurnEndFunc()/turnEnd()`; preserve the remaining overlap as static conditional, not live capture.


## 41. GetSoldier includes every owned ARMY_DATA row, including Sally provisional rows

Paired ARMv6/ARMv7 disassembly of `Scene::Game::GetSoldier(int) const`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0x130DC` | `0x13B24` |
| BASE_DATA scan begins | `0x13128–0x13160` | `0x13B70–0x13BA8` |
| ARMY_DATA owner comparison | `0x13180–0x13188` | `0x13BC4–0x13BD0` |
| Matching ARMY_DATA +0x08 accumulation | `0x13194–0x131A0` | `0x13BD8–0x13BE8` |
| Function end / common return | `0x1344C` | `0x13E94` |

For a requested state index 0..3, GetSoldier:
1. Iterates the 100 BASE_DATA records. For each nonempty record (base-type word +0 != -1), it adds the requested state's signed soldier slot at `BASE_DATA +0x08 + 4*stateIndex`. This is not restricted to bases whose owner field equals the requested state.
2. Iterates the 30 ARMY_DATA rows. For each row whose owner word `ARMY_DATA +0x00` equals the requested state index, it adds that row's troop word `ARMY_DATA +0x08`. The comparison is against every row; no route/movement-state exclusion is applied to this summation.

The Sally activation path initializes the provisional row owner to the active state at `ARMY_DATA +0x00` and longTapGauge later writes its pending troop amount to `ARMY_DATA +0x08` (see sections 2 and 39). Therefore, when active Sally belongs to state 0 and its provisional troop amount is positive, `GetSoldier(0)` must include that amount and cannot return zero.

This is a material exclusion for the bundled first-Story event in section 40: its `SetGameEnd()` admission path requires `GetSoldier(0)==0`. That particular state-0-loss predicate cannot reserve the event while a **positive** Sally provisional army owned by state 0 exists. The result does not exclude active Sally owned by another state index; nor does it decide the zero-pending Sally-selection case. Keep those cases separate and do not generalize this arithmetic result to all game modes or event records.


## 42. AddSoldier's Sally cap reads, but never mutates, the provisional army row

`Scene::Game::AddSoldier(baseIndex,stateIndex,amount)` has a Sally-specific branch only when the mode selector `Game +0xA7E4 == 2`. When `Game +0xA698 != 0`, it reads the troop word from `ARMY_DATA[Game +0xABB8] +0x08` and includes that value when deciding whether the selected BASE_DATA soldier slot would exceed the combined 100-soldier cap.

Paired ARMv6/ARMv7 trace:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| AddSoldier entry | `0x13454` | `0x13E9C` |
| mode selector == 2 | `0x13564–0x13570` | `0x13FAC–0x13FB8` |
| read Sally A698 byte | `0x13574–0x13580` | `0x13FBC–0x13FC8` |
| read provisional index ABB8 / row +0x08 | `0x13588–0x1359C` | `0x13FD0–0x13FE4` |
| write capped BASE_DATA soldier slot | `0x135F0–0x135F4` | `0x14038–0x1403C` |
| write BASE_DATA dispatch pool +0x8C | `0x13618–0x1362C` | `0x14060–0x14074` |

The read provisional amount is an input to the cap arithmetic only. The store at ARMv7 `0x135F4` / ARMv6 `0x1403C` targets the selected BASE_DATA soldier slot, not the ARMY_DATA row. The subsequent dispatch-pool store targets BASE_DATA +0x8C. No write to `ARMY_DATA[ABB8].+0x08`, no ArmyInit call and no A698 zero store occurs in AddSoldier.

**Consequence for the active process-9 pass:** the AddSoldier calls reached from `turnEnd()` do not themselves zero the Sally provisional troop count or clear A698, even on the selector-2 Sally-aware cap path. This closes that specific indirect-clear hypothesis; it does not prove that every other operation in TurnEndFunc is Sally-neutral.


## 43. Tutorial selector-2 event path can coexist with the Sally input path

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 control-flow comparison.

### Tutorial mode selects the fixed section-11 event data

- `Scene::Game::startTutorial()` writes `Game +0xA7E4 = 2` and then calls `GameStart(false)`: ARMv7 entry `0x39C20`, store `0x39C38`, GameStart call `0x39C58`; ARMv6 entry `0x3AE28`, store `0x3AE40`, call `0x3AE60`.
- `GameStart(false)` calls `LoadMapData(true)`. The Game loader copies A7E4 to MapData +0x00; `MapData::readPackData` selector 2 chooses `map.dat`, fixed zero-based pack index 10. This is 1-based section 11, not variable map/stage index 0. The selector map and call chain are in `GAME_MAP_ZOOM_PINCH_NOTES.md`, section 8, and `DAT_FORMAT_NOTES.md`, section “MapData::readPackData — resource selector mapping”.
- This corrects the former MAP_EVENT_NOTES qualifier that actual selector-2 fixed-section selection was not established: the normal `startTutorial()` → `GameStart(false)` → `LoadMapData(true)` path proves the selection.

### Sally mode is not rejected by Tutorial mode 2

- The successful provisional-row setup in `singleTapEnd()` writes `Game +0xA698 = 1` at ARMv7 `0x30420` / ARMv6 `0x313E8`.
- The same setup then compares `Game +0xA7E4` with 2 (ARMv7 `0x3043C`); the equal branch only performs the separate +0x5018 tutorial side effect when its byte gate is set. It does not roll back A698 or reject mode 2. The A698 activation precedes that mode-specific branch.
- Therefore the native Sally activation path is present in the mode selected by `startTutorial()`; this is static control-flow evidence, not proof of a user's live interaction.

### The process-9 ItemSelect button path does not gate on A698

- `Game::touchEnd()` accepts ordinary processing only for process 9 or 15, and returns to the child-control path if Script::isRun() is true. When the ItemSelect button is down, it sets process 12 and calls `ItemSelect::show()` before entering the later map-touch branch that checks A698.
- ARMv7: process test `0x30660–0x3066C`; `isRun()` call `0x306BC`; ItemSelect button test `0x306F4`; `setProcess(12)` `0x30714`; `ItemSelect::show()` `0x30828`; only the later Sally map-touch branch reads A698 at `0x30A08`.
- ARMv6: process test `0x31644–0x31654`; `isRun()` call `0x316A4`; ItemSelect button test `0x316DC`; `setProcess(12)` `0x316FC`; `ItemSelect::show()` `0x31810`; the later Sally branch is after this item-control branch and contains the A698 test.
- The ItemSelect callback's category-5 Shield predicate requires the selected base to be occupied and owned by the active state. It has no A698 exclusion (see ITEM_SELECTION_NOTES.md, section 5).
- In `updateItemSelect()`, category 5 takes the ordinary ItemUsed/process-13 route. The Sally-specific `cancelArmy()` branch belongs to category 6 Teleporter only (ARMv7 category-6 arm `0x313B8–0x31438`; ARMv6 `0x32464–0x324E8`). The normal category-5 route itself does not cancel the provisional army.

### Timer event connection and remaining proof limit

Section 11's type-4 descriptor matches raw item ID 5 through `Game::UseItem` → `EventCheck(4,0,5,0)`; its one-command script runs timerScript with countdown mode and value 60. After TurnEndFunc decrements that timer to zero, `EventCheck(5,0,0,0)` can reserve section 11's four-command type-5 event, whose last command is opcode 40 (operand 0). Exact data/descriptor details are already in MAP_EVENT_NOTES.md around the fixed section-11 timer-event audit.

**Confirmed:** Tutorial selects the resource containing this event; Tutorial mode is not a Sally activation rejection; process-9 ItemSelect opening is not blocked by A698; Shield selection is governed by occupied/own-base eligibility; and the later selector-2 event trigger matches raw item ID 5.

**Open:** the initial Tutorial STATE_DATA inventory slot containing raw item ID 5 has not yet been established from the original initialization input. Therefore do not yet claim the full item-5 → timer → opcode-40 chain is guaranteed available to a fresh Tutorial player while Sally is active. The next task is to verify the Tutorial item inventory seed (and selected own-base precondition) from the native initialization/data path, then close only any remaining Sally-clear callback between UseItem and the timer event. No live playthrough/device timing is claimed.


## 44. Tutorial starts with empty inventories; section-11 event 3 grants Shield after the Sally-specific base-13 path

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; bundled `map.dat` from the supplied archive; paired ARMv6/ARMv7 disassembly.

### Tutorial initial state — confirmed empty item slots

- `startTutorial()` sets `Game +0xA7E4=2`, `Game +0xA7E0=0`, and `Game +0xA7E8=0`, then calls `GameStart(false)`: ARMv7 `0x39C38`, `0x39C4C`, GameStart call `0x39C58`; ARMv6 `0x3AE40`, `0x3AE54`, call `0x3AE60`.
- `Game::initState(int)` dispatches selector 2 to its Tutorial branch: ARMv7 `0x1B878`, ARMv6 `0x1C4D8`. It fills the five-int array `STATE_DATA +0x28 .. +0x3C` (end-exclusive) with -1: V7 `std::fill` call `0x1B8BC`; V6 `0x1C51C`. The no-argument `initState()` calls this initializer for indices 0, 1, 2 and 3 in both slices.
- Therefore the Tutorial state-0 item inventory starts empty; raw item ID 5 is not a starting item.

### Section-11 event 3 — conditional item-5 grant

The original `map.dat` section 11 (Tutorial's fixed selector-2 pack) has event index 3:

- Descriptor section offset `0x1418`, bytes `04020a040101000000000000000000000000040000000000000000000000`.
- Type +1 = 2 (CheckBaseEvent); rectangle start (+2,+3) = (10,4), size (+4,+5) = (1,1); appearance +6 = 0 (immediate); selector +18 = 4; auxiliary filter +19 = 4 (wildcard).
- Nested command index 3, section offset `0x1445`: marker/opcode 7, payload `00 05 01` = `itemScript(stateSelector=0,itemValue=5,control=1)`.

The native CheckBaseEvent mapping converts a linear base index to grid center `(3*(index%10)+1, 3*trunc(index/10)+1)`. The 1×1 rectangle at (10,4) therefore matches base index 13 only. Selector +18=4 matches the EventCheck descriptor filter 4, while descriptor +19=4 is wildcard for the fourth argument.

The paired `DamageCalculate(int)` caller setup is:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| DamageCalculate entry | `0x2DEFC` | `0x2EEA8` |
| compare BASE_DATA[index].owner with Game +0xA7E8 | `0x2DF38–0x2DF48` | `0x2EEE4–0x2EEF4` |
| call `IsSallyBase(index)` | `0x2DF50–0x2DF54` | `0x2EEFC–0x2EF00` |
| ArmyInit on the provisional row | `0x2EB38` | `0x2FAE4` |
| clear Game +0xA698 | `0x2EB4C` | `0x2FAF8` |
| EventCheck call | `0x2EB90` | `0x2FB3C` |

The EventCheck arguments at those calls are `EventCheck(2,4,baseIndex,BASE_DATA[baseIndex].+0x1C)`. The event's rectangle matches when `baseIndex=13`; its +19 wildcard accepts the supplied +0x1C value. The call lies in the Sally-specific DamageCalculate arm: entry first requires the base owner to equal active state A7E8 and `IsSallyBase(baseIndex)` to return true. Importantly, the same arm has already called `ArmyInit(ABB8)` and stored `A698=0` before it calls this EventCheck. This event is therefore a post-settlement inventory grant, not proof that the grant script itself runs while Sally is active.

### Opcode-7 write effect for this payload

For `00 05 01`, the handler decodes state selector 0, value 5 and positive control 1. In both slices the positive non-90 path tests the selected state's five slots; when a slot is -1 it writes the command value there and decrements the one-item control. With the Tutorial slots initially empty, the first available slot (slot 0 if no intervening inventory mutation) receives raw value 5. This is the Shield item ID used by `Game::UseItem`'s exact raw-ID EventCheck(4,0,5,0).

**Confirmed:** Tutorial's fresh inventory is empty; a bundled section-11 event can grant raw item ID 5 to state 0 after the Sally-specific DamageCalculate path for base index 13; A698 has already been cleared before that event reservation. The earlier statement that the Tutorial starting inventory itself contains Shield is withdrawn.

**Open:** whether, after the grant event finishes, selecting/using Shield while a *new* Sally preparation is active leaves A698 intact until the type-5 timer event reaches opcode 40. The next bounded task is the category-5 `UseItem`/ItemUsed tail and the process-9 AI/TurnEnd paths that precede the timer EventCheck. Do not equate the post-settlement grant with an active-Sally opcode-40 execution.


## 45. Category-5 Shield use does not cancel active Sally

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 trace.

### Item selection → ItemUsed → UseItem order

- In `updateItemSelect()`, category 5 takes the normal process-13 branch: ARMv7 `setProcess(13)` at `0x31490`, ItemUsed::show at `0x314D8`; ARMv6 `setProcess(13)` at `0x3253C`, show at `0x32584`.
- Category 6, not category 5, is the separate Teleporter branch with the A698 check and `cancelArmy()`: V7 `0x313B8–0x3143C`, V6 `0x32464–0x324E8`.
- In process 13, `updateItemUsed()` first advances ItemUsed; when it completes it calls `UseItem`: V7 `0x31250` then `0x312C8`; V6 `0x322E4` then `0x3235C`. The tutorial selector 2 does not take this function's network-only selector-5 `updateGamePlay()` re-entry.

### UseItem order for raw item ID 5

- `UseItem(state,itemId)` first calls `EventCheck(4,0,itemId,0)` before its per-category switch: ARMv7 `0x21C54`; ARMv6 `0x22A48`. Thus raw ID 5 attempts to reserve the section-11 type-4 timer event before Shield-specific effect handling.
- The item category 5 switch arm is ARMv7 `0x2221C–0x2233C`, ARMv6 `0x23010–0x23130`. It reads/updates the selected BASE_DATA effect word, calls `getShieldPositions()`, and configures the ItemEffect positions. There is no A698 or ABB8 access, no `ArmyInit` call and no `cancelArmy` call in this category-5 arm.
- The neighboring category-6 arm is separate and does not execute for raw item ID 5.

**Confirmed:** after event 3 has granted item 5 to Tutorial state 0, the category-5 Shield selection and application path contains no Sally rollback/cancel. Its UseItem EventCheck occurs before the Shield effect arm; the effect arm itself does not clear A698 or free ABB8. This closes Shield use as an immediate Sally reset edge.

**Open:** after the type-4 timer script is reserved, determine whether `updateComputer()` or `TurnEndFunc()/turnEnd()` can reset Sally before `EventCheck(5,0,0,0)` reaches the section-11 type-5 event. Keep the final process-10 transition conditional until that preceding process-9 call chain is closed.


## 46. TurnEndFunc timer-event order and turnEnd helper boundary

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 disassembly.

### TurnEndFunc timer update precedes type-5 EventCheck

- `TurnEndFunc()` entry: ARMv7 `0x25658`; ARMv6 `0x264AC`.
- After its optional logical-turn call and process-state work, it reads `Script::isTimerOn()` (V7 `0x258EC`, V6 `0x26740`). If enabled, it reads `isTimerCountUp()` (V7 `0x258FC`, V6 `0x26750`), increments or decrements the current Script timer word `+0x14`, clamps against `getTimerMax()` / zero, and stores the result (V7 `0x25968`, V6 `0x267BC`).
- It then immediately calls `Game::EventCheck(5,0,0,0)` (V7 `0x25980`, V6 `0x267D4`). This is the native type-5 timer-event poll; the call occurs before the later process-9 A850 winner gate in `updateGamePlay()`.

### turnEnd() child order; correction to the false ArmyInit lead

- `turnEnd()` entry: ARMv7 `0x1D4D8`; ARMv6 `0x1E178`.
- Its final three native helper calls are in this exact order: `turnEndBombard()` V7 `0x1D9CC` / V6 `0x1E66C`; `turnEndFort()` V7 `0x1D9D4` / V6 `0x1E674`; `turnEndGoldMine()` V7 `0x1D9DC` / V6 `0x1E67C`.
- The bounded helper bodies are: `turnEndBombard` V7 `0x1D0A8–0x1D4D4`, V6 `0x1DD3C–0x1E174`; `turnEndFort` V7 `0x1BB78–0x1BE40`, V6 `0x1C7F0–0x1CAB8`; `turnEndGoldMine` V7 `0x1B92C–0x1BB74`, V6 `0x1C5A4–0x1C7EC`.
- `turnEndFort` calls only PopupSetIn/playSe and STATE_DATA accessors for the Fort counter transfer. `turnEndGoldMine` accesses STATE_DATA type counters. `turnEndBombard` scans BASE_DATA, calls GetBombardTarget, builds CannonAnimation position vectors and calls CannonAnimation::play. None of these bounded bodies calls `ArmyInit` or `cancelArmy`; no new direct ArmyInit site is present.
- The `turnEnd()` body also calls `AddSoldier` twice, EventCheck and the above helper trio, but does not directly call ArmyInit. The selector-2 Sally-aware AddSoldier branch was already closed in section 42: it reads the provisional row for its cap but only writes BASE_DATA soldier/dispatch fields.
- Correction: the previous session message that attributed an ArmyInit call to `turnEndFort` was false. It came from an overlong disassembly slice crossing the function boundary; address `0x1C1F4` is the already-classified `BombardFunc` call site, not a Fort call. Section 35's 24 direct BL sites per slice remain consistent with the raw symbol-bounded disassembly.

### Superseded by lifecycle section 47

Section 47 closes the SetArmySpeed and updateComputer hypotheses: there are five SetArmySpeed calls per architecture, each gated by owner equality and progress >=0; the Sally row writes progress=-1. The active state is excluded from per-state ComputerFunc, other-state AI uses separate free army rows, and its audited call graph has no direct A698/ABB8/ArmyInit/cancelArmy path. See section 47.


## 47. Sally provisional row is explicitly hidden from moving-army and speed-expiry scans

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; paired ARMv6/ARMv7 disassembly.

### Fresh Sally row explicitly rewrites progress to -1

The successful provisional row setup in `singleTapEnd()` does not rely on the prior contents left by `ArmyInit()`. After selecting the free slot by ARMY_DATA owner +0x00 == -1, it explicitly writes:
- owner +0x00 = active state;
- source snapshot +0x04 = -1;
- pending troop amount +0x08 = 0;
- source BASE_DATA index +0x0C;
- **movement progress +0x1C = -1**;
- +0x28 and +0x2C = -1; +0x30 = 0.

Paired stores:
| Field | ARMv7 | ARMv6 |
|---|---:|---:|
| +0x00 owner | `0x30354` | `0x3131C` |
| +0x04 source snapshot = -1 | `0x30350` | `0x31314` |
| +0x08 pending troops = 0 | `0x3034C` | `0x31318` |
| +0x0C source base | `0x3039C` | `0x31360` |
| +0x1C progress = -1 | `0x303A4` | `0x3136C` |
| +0x28 / +0x2C = -1; +0x30=0 | `0x303A8–0x303B0` | `0x31370–0x31378` |
| A698 activation | `0x30420` | `0x313E8` |

This explicitly overwrites a stale +0x1C value that may have survived a previous partial `ArmyInit()`.

### BattleFunc skips the provisional Sally row

The first per-row gate in `BattleFunc()` requires:
1. ARMY_DATA +0x00 != -1; and
2. ARMY_DATA +0x1C >= 0.

ARMv7 addresses: owner load/compare `0x2EF64–0x2EF6C`; progress load/compare/negative branch `0x2EF70–0x2EF78`.
ARMv6: owner load/compare `0x2FF20–0x2FF28`; progress load/compare/negative branch `0x2FF2C–0x2FF34`.

Because Sally activation writes +0x1C=-1, the provisional row is skipped by BattleFunc before any ordinary moving-army processing or route/battle resolution. This means the provisional Sally army does not itself generate a BattleFunc arrival or DamageCalculate call.

### TurnEndFunc has five SetArmySpeed sites; all require a nonnegative moving row

Correction to section 46: the paired disassembly has **five**, not four, direct `SetArmySpeed(index,false)` calls per slice.

| Call | ARMv7 | ARMv6 |
|---:|---:|---:|
| 1 | `0x257E0` | `0x26634` |
| 2 | `0x25E3C` | `0x26C8C` |
| 3 | `0x25E98` | `0x26CE8` |
| 4 | `0x25EF4` | `0x26D44` |
| 5 | `0x25F50` | `0x26DA0` |

Each scan first compares the row owner with the state whose speed-up timer expired, then loads ARMY_DATA +0x1C and branches around SetArmySpeed if that progress value is negative. First paired gate: V7 owner compare `0x257B0–0x257B8`, progress check `0x257C8–0x257D0`; V6 owner compare `0x26604–0x2660C`, progress check `0x2661C–0x26624`. The same owner/progress filter is repeated by the four later unrolled cases.

`SetArmySpeed(int,bool)` is V7 `0x21964`, V6 `0x2275C`. It updates the selected ordinary army's +0x1C, +0x20 and +0x24 movement/speed fields. Its relevant stores are V7 `0x21AE4, 0x21B08, 0x21B50, 0x21B60, 0x21B9C`; V6 `0x228D8, 0x228FC, 0x22944, 0x22954, 0x22990`. It has no A698/ABB8 access, ArmyInit or cancelArmy call. The Sally row never reaches it because progress is -1.

### updateComputer after A850 is set

Paired `updateComputer()` entries: V7 `0x254F4`; V6 `0x26338`.

- Both first return when Script is active or Game +0xA87C is nonzero.
- The A850 test gates only the **no-argument** `ComputerUseItem()`: if A850 == -1, V7 calls it at `0x25534`, V6 at `0x26378`; when A850 != -1, the branch skips that call and continues into the entered-state AI loop.
- The loop still visits entered states 0..3, but skips the current state when stateIndex == Game +0xA7E8 and skips a state whose ruined flag is set. Therefore, with Sally active for the current state, its own `ComputerFunc(state)` does not execute; other entered, non-ruined states may still execute their per-state AI.
- `ComputerFunc(state)` may call ComputerMoveHead/ComputerAvoidBomb, ComputerInroad, ComputerSendArmy, ComputerRetreat and `ComputerUseItem(state,int)`. Those helpers use ordinary free army slots and do not directly access Sally A698/ABB8 or call ArmyInit/cancelArmy. The no-argument and per-state ComputerUseItem bodies likewise contain no direct A698/ABB8, ArmyInit or cancelArmy path. AI Teleporter preparation uses the separate temporary `Game +0xABBC` field, not Sally's +0xABB8.
- AI-created rows use GetFreeArmy(), whose free-slot criterion is owner +0x00 == -1. The Sally row has active owner +0x00 and is therefore not available for AI allocation.

### Consequence and remaining conditional edge

The Sally provisional row is now excluded from both BattleFunc and all five TurnEndFunc speed-expiry scans, and SetArmySpeed itself cannot clear Sally. updateComputer does not run ComputerFunc for the active Sally state; it may still run other states' AI, which uses other free army rows and has no direct Sally reset.

This closes the previously hypothesized **mandatory** TurnEndFunc/AI reset. It does not exclude a different, already-moving army from reaching the selected Sally source base: ordinary BattleFunc processing of such an incoming army can enter the Sally-specific DamageCalculate branch and clear A698 as part of battle settlement. That is a conditional combat edge, not an unconditional per-pass reset. The final A850 transition is statically reachable with A698 still active when no such incoming battle resolves and the provisional troop amount remains positive; live-device timing/state capture remains unperformed.


## 48. Complete Tutorial section-11 event census — no mandatory Sally reset before opcode 40

Source: original universal Mach-O SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`; bundled `map.dat` SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; paired ARMv6/ARMv7 disassembly.

### Exact type-2 selector-4 boundary: events 1 and 3 are post-Sally-cleanup reservations

The raw Tutorial section 11 is file range `[0x1622B,0x17856)`, section length `0x162B`. Its event-count byte at section offset `0x1314` is 11. The native-format descriptor/nested-string walk parses all 11 records and ends exactly at cursor `0x162B` with no remainder.

Event index 1 is:
- descriptor section offset `0x1375`, bytes `020207040101000000000000000000000000040000000000000000000000`;
- type 2 (CheckBaseEvent); rectangle (7,4), size 1×1; immediate appearance (+6=0); selector +18=4; auxiliary byte +19=0;
- geometry maps to BASE_DATA index 12 only;
- nested opcode 11 at command index 2 has payload `FF 17 00 00`: explicit BASE_DATA index 23, new owner/state 0, optional head-base flag 0. Script::setBaseUserScript performs the base/soldier owner transition through AddSoldier and SetBaseUser.

The only native type-2 selector-4 call site is in the Sally-specific branch of `DamageCalculate(index)`: `EventCheck(2,4,index,BASE_DATA[index].+0x1C)`, V7 `0x2EB90`, V6 `0x2FB3C`. The branch is admitted only after the method's entry checks that BASE_DATA[index].owner == Game +0xA7E8 and `IsSallyBase(index)` is true:
- V7: owner compare `0x2DF38–0x2DF48`, IsSallyBase call `0x2DF54`;
- V6: owner compare `0x2EEE4–0x2EEF4`, IsSallyBase call `0x2EF00`.

Crucially, every path that reaches this selector-4 EventCheck has already freed the Sally provisional row and written A698=0:
| Cleanup path | ARMv7 | ARMv6 |
|---|---:|---:|
| first ArmyInit | `0x2EAB8` | `0x2FA64` |
| first A698=0 store | `0x2EAC8` | `0x2FA78` |
| alternate ArmyInit | `0x2EB38` | `0x2FAE4` |
| alternate A698=0 store | `0x2EB4C` | `0x2FAF8` |
| type-2 selector-4 EventCheck | `0x2EB90` | `0x2FB3C` |

Thus event index 1 can only be reserved after Sally cleanup for a battle at base index 12. Its later opcode-11 target is base 23, not the current Sally source index 12. `SetBaseUser()` only takes its Sally SetBattle/A698-clear branch when its target passes `IsSallyBase(target)`; paired calls are V7 IsSallyBase `0x2D138`, SetBattle `0x2D174`, A698 clear `0x2D180`; V6 `0x2E0B0`, `0x2E0EC`, `0x2E0F8`. The source-index mismatch already fails that predicate, and A698 is also already zero before this script is reserved. Event 1 is not an independent active-Sally reset edge.

Event index 3 is the matching sibling case for base index 13 (lifecycle section 44): its opcode-7 Shield grant is likewise reserved only after the Sally-specific DamageCalculate cleanup. It is not an active-A698 grant.

### The remaining section-11 records

All records and their nested commands were decoded in order:

| Index | Type / selector | Base / condition mapping | Nested commands of interest | Sally effect in Tutorial selector 2 |
|---:|---|---|---|---|
| 0 | type 4 / selector 2 | immediate | waits, messages, effect, yes/no | presentation/control only |
| 1 | type 2 / selector 4 | base 12 | opcode 11 `FF 17 00 00` | SetBaseUser target 23, but event is reserved after A698 clear as above |
| 2 | type 1 | immediate | opcode 3 expressionScript payload `04 00 00 00 02 00 00 00 00 07` | writes STATE_DATA[0].+0x14 general ID = 7; does not touch A698/ABB8 |
| 3 | type 2 / selector 4 | base 13 | opcode 7 `00 05 01` | grants raw item 5 after A698 clear (section 44) |
| 4 | type 4 / selector 0 | raw item ID 5 | opcode 6 timerScript `06 00 00 00 02` | starts countdown timer |
| 5 | type 4 / selector 1 | turn-end selector | effect/wait/message/yes-no | no Sally-state write |
| 6 | type 5 / timer target 0 | timer reaches zero | wait, message, wait, opcode 40 operand 0 | sets A850; no Sally cleanup opcode |
| 7 | type 2 / selector 1 | base 22 | substitute/if/goto/opcode 10 `FF 16 00 64 00` | opcode 10 is ignored in selector 2 |
| 8 | type 2 / selector 1 | base 12 | substitute/if/goto/opcode 10 `FF 0C 00 64 00` | opcode 10 is ignored in selector 2 |
| 9 | type 2 / selector 2 | base 12 | if/substitute/if/goto/opcode 10 `FF 0C 00 64 00` | opcode 10 is ignored in selector 2 |
| 10 | type 2 / selector 2 | base 22 | if/substitute/if/goto/opcode 10 `FF 16 00 64 00` | opcode 10 is ignored in selector 2 |

The Tutorial-specific no-op is explicit at entry to `Script::setBaseSoldierScript()`: V7 `0x6F3B4` loads Game +0xA7E4 and branches directly to return when it equals 2 (`0x6F3D0–0x6F3DC)); V6 `0x70BC8` / `0x70BE4–0x70BF0`. Thus events 7–10 do not mutate a base's soldier count or the Sally provisional amount in Tutorial mode. Their opcode-5 substitute and condition/jump commands do not call the Sally rollback path.

### Final static result and remaining runtime boundary

No nested Tutorial section-11 script command supplies an unconditional A698/ABB8 clear while a new active Sally is in progress:
- events 1 and 3 are admitted by the Sally-specific DamageCalculate type-2 selector-4 call only after ArmyInit(ABB8) and A698=0;
- events 7–10 reach opcode 10, which returns without soldier mutation in selector 2;
- event 2 writes the general ID field, not A698/ABB8;
- events 0 and 5 are presentation/control sequences;
- event 4 enables the timer; event 6 contains opcode 40 but no Sally cleanup opcode.

Combined with section 47, this closes the hypothesized mandatory process-9 reset from SetArmySpeed, updateComputer AI, and the Tutorial event scripts. The remaining reset is conditional: an ordinary moving army may reach the selected Sally source and complete a battle, entering DamageCalculate's Sally-specific cleanup before the A850 gate. Zero-provisional-troop Bombard/Bomb branches are also conditional; a positive provisional count takes the branch around their clear.

**Static conclusion:** opcode 40 can write A850 and the same GameScene invocation can reach the process-9 A850 check with A698 still active, provided the Sally provisional amount remains positive and no incoming battle settles against the selected Sally source in that pass. This is a binary/data reachability result, not a live playthrough, device timing capture, or proof that a particular Tutorial run satisfies those conditions.
