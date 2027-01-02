# Native item application and Teleporter resolution

This note follows an accepted ItemSelect choice through the ItemUsed display, Game::UseItem category dispatcher, Teleporter effect process, and eventual army resolution. It keeps selection, item-count consumption, effect animation, and actual troop arrival as separate native steps. ARMv6 and ARMv7 were compared.

## 1. Native entry points

| Method | ARMv7 VA | ARMv6 VA | Role |
|---|---:|---:|---|
| `ItemUsed::show(int,int,int,int)` | `0x89EB0` | `0x8B7F4` | Stores item/slot/state/general and prepares the display |
| `ItemUsed::update()` | `0x8995C` | `0x8B28C` | Advances the display completion counter |
| `ItemUsed::touchBegin/Move/End()` | `0x89978/0x89988/0x8998C` | `0x8B2A8/0x8B2B8/0x8B2BC` | No-op handlers in this component |
| `Game::updateItemUsed()` | `0x31228` | `0x322BC` | Consumes the completion flag and calls UseItem |
| `Game::UseItem(int,int)` | `0x21BBC` | `0x229B0` | Applies the selected category |
| `Game::updateItemEffect()` | `0x30FB4` | `0x32030` | Updates the active effect and handles completion |
| `Game::IsTeleport(int,int,int) const` | `0x10298` | `0x10C74` | Validates a Teleporter source/destination pair |
| `Game::teleportArmyArrival()` | `0x2BAC4` | `0x2CA00` | Resolves the temporary Teleporter army at its destination |
| `Game::suspendSave(bool)` | `0x2BBAC` | `0x2CAEC` | Flushes a pending temporary Teleporter army before snapshotting |
| `Game::sendItemUse(int,int) const` | `0xD7008` | `0xD8D44` | Network-session singleton accessor wrapper |

## 2. ItemUsed is a timed presentation stage

`ItemUsed` is stored at `Game +0x10E0`. The four arguments passed by `Game::updateItemSelect()` are:

1. item ID;
2. original inventory-slot index;
3. state index;
4. that state's general/character ID from `STATE_DATA +0x14`.

`ItemUsed::show()` stores those values in the ItemUsed subobject:

| ItemUsed offset | Game-relative offset | Stored value |
|---:|---:|---|
| `+0xF0` | `+0x11D0` | Completion byte, reset to 0 |
| `+0xF4` | `+0x11D4` | Update counter, reset to 0 |
| `+0xF8` | `+0x11D8` | Item ID |
| `+0xFC` | `+0x11DC` | Original inventory slot |
| `+0x100` | `+0x11E0` | State index |
| `+0x104` | `+0x11E4` | General/character ID |

The method also loads the item name and localized message, prepares the item texture, selects a face texture using the supplied general ID, and plays sound effect 7. These are presentation operations; no item effect is applied by `show()` itself.

The three ItemUsed touch callbacks are no-op methods. The display is advanced by `ItemUsed::update()`, not by tapping an OK button inside this component.

`ItemUsed::update()` increments +0xF4 once per call. It stores the new count and sets +0xF0 to 1 only when the new count is **strictly greater than 30**. Since `show()` starts the count at zero, completion is signaled on the 31st reached ItemUsed update. This is an update-pass count, not a proven number of seconds.

## 3. Game consumes the selected inventory slot before applying the item

`Game::updateItemUsed()`:
1. In mode 5, first calls `updateGamePlay()`.
2. Calls `ItemUsed::update()`.
3. Returns while `Game +0x11D0` is still zero.
4. Reads the temporary army index at `Game +0xABBC`, the item state at `Game +0x11E0`, and the original inventory slot at `Game +0x11DC`.
5. Applies this exact inventory-slot clearing condition:

```
clearInventorySlot =
    (Game +0xABBC == -1) ||
    (itemState != Game +0xA7E8)
```

When the condition is true, the code writes -1 to:
`STATE_DATA[itemState] +0x28 + 4*originalSlot`.

When `Game +0xABBC != -1` **and** the ItemUsed state is the current active state, this clearing write is skipped. The code does not change the stored slot index to the compact visible-list index; it uses the original five-slot index.

6. Calls `Game::UseItem(itemID, itemState)`.
7. If Game mode is 5, then calls `sendStateData()`.

The temporary index +0xABBC is therefore part of the native consumption decision. Its role as a temporary ARMY_DATA index is traced in section 6; the exact product-design reason for retaining the active-state inventory item in that one condition is not established by this branch alone.

## 4. UseItem dispatches by category and records the use

`Game::UseItem(itemID,stateIndex)` begins by computing the item category as `itemID % 10`. Before the category switch it calls exactly `EventCheck(4,0,itemID,0)` (ARMv7 call setup 0x21C44–0x21C54; ARMv6 0x22A38–0x22A48). The third argument is the raw itemID; stateIndex is not passed to this event check. It then increments the per-state item-use counter:

`STATE_DATA[stateIndex] +0x84 + 4*(itemID % 10)`.

The native category switch is:

| Category | Item | ARMv7 branch | ARMv6 branch |
|---:|---|---:|---:|
| 0–3 | Speed-up, Battle, Offense, Defense | `0x21CD4` | `0x22AC8` |
| 4 | Hold | `0x21EA4` | `0x22C98` |
| 5 | Shield | `0x2221C` | `0x23010` |
| 6 | Teleporter | `0x22340` | `0x23134` |
| 7 | Bomb | `0x223E0` | `0x231D4` |
| 8 | Field HQ | `0x22454` | `0x23248` |
| 9 | Draft | `0x22500` | `0x232F4` |

The first category group and the separate branches use the existing item-effect state described in [GAMEPLAY_STRINGS_REFERENCE.md](GAMEPLAY_STRINGS_REFERENCE.md). The focus of this note is category 6, whose actual troop resolution is delayed until the Teleporter effect completes.



### UseItem's item-triggered type-4 event

The ARMv7 setup loads the original first parameter from the saved stack slot into r3, sets r1=4 and r2=0, places zero in the fourth stack argument, then calls EventCheck. ARMv6 performs the same setup. In source-level argument order this is EventCheck(4,0,itemID,0), not a check keyed by stateIndex or by itemID modulo 10.

This distinction matters for the bundled fixed section-11 descriptor documented in MAP_EVENT_NOTES.md: its type-4 byte +18 is 0 and byte +19 is 5, so Extra Event selector 0 matches raw itemID == 5 exactly. ItemID 5 belongs to category 5 (Shield), but another tier with the same category, such as raw ID 15, does not satisfy this exact descriptor comparison. This is native call/data matching; it does not prove that the fixed selector-2 section is selected during an ordinary live session.

## 5. Teleporter destination validation

The native helper `IsTeleport(stateIndex,sourceBase,destinationBase)` is called both from AI item-use logic and from the manual item/army route. ARMv6 and ARMv7 have the same predicates:

1. The destination BASE_DATA record must be occupied: `BASE_DATA[destination] +0x00 != -1`.
2. Source and destination indices must differ.
3. If destination owner `BASE_DATA[destination] +0x04` equals `stateIndex`, the helper returns true immediately.
4. Otherwise, destination `BASE_DATA +0x1C` must equal -1; a non--1 active-attacker marker rejects the neutral destination.
5. The remaining destination-owner test returns true only for owner -1 (neutral); another faction's base is rejected.

Thus the code accepts a friendly destination after the occupied/distinct checks without testing its +0x1C marker in that branch. A neutral destination is accepted only when its +0x1C marker is -1. Do not simplify the helper to “any base that is not in battle”: the native friendly and neutral branches have different predicates.

The UI availability check remains the separate `IsItemUse` predicate documented in [ITEM_SELECTION_NOTES.md](ITEM_SELECTION_NOTES.md). `IsTeleport` is the source/destination route check; it is not the ItemSelect icon-availability callback.

## 6. The Teleporter effect and its source/target positions

The category-6 branch of `Game::UseItem`:
- resets the shared ItemDrop inventory-full/replacement flag at `Game +0xA880` to zero (its producer and consumer are documented in [ITEM_DIALOG_NOTES.md](ITEM_DIALOG_NOTES.md));
- compares the supplied item state with the currently active state at `Game +0xA7E8`;
- when the item state is active, uses the currently selected source base at `Game +0xA620`;
- otherwise, obtains the source base from `STATE_DATA[stateIndex] +0x1C`;
- obtains the destination base from `Game +0xA888`;
- takes the two map positions from the BASE_DATA position pair at `+0x84/+0x88`;
- calls `ItemEffect::setTeleportPosition(sourcePosition,destinationPosition)` and `ItemEffect::playTeleport()`.

This category branch starts the visual effect; it does not itself call `AddSoldier` or `SetBattle`. The temporary army is resolved later by `teleportArmyArrival()`.

The active-state/non-active-state source choice mirrors the source field used by the AI Teleporter preparation path, while `Game +0xA888` is the destination selected for the pending use. `Game +0xA880` is not Teleporter state: it records whether ItemDrop found a free inventory slot or requires replacement; see [ITEM_DIALOG_NOTES.md](ITEM_DIALOG_NOTES.md).

## 7. Temporary Teleporter army: Game +0xABBC

`Game +0xABBC` is an optional index into the 30-record ARMY_DATA array, not the manual Sally index at `Game +0xABB8`.

Two distinct paths populate it:

- **Computer item-use:** `ComputerUseItem` obtains a free army slot, validates the state's Teleporter source/destination through `IsTeleport`, stores the free index in `Game +0xABBC`, and initializes the corresponding ARMY_DATA row.
- **Manual Sally/Teleporter path:** after its Teleporter destination checks pass, the Game code copies the prepared index from `Game +0xABB8` into `Game +0xABBC`, sets `Game +0xABB8` to -1, and continues configuring that temporary ARMY_DATA row for the chosen destination.

This is why the two adjacent Game fields must not be conflated: +0xABB8 is the Sally/manual-send temporary slot; +0xABBC is the temporary Teleporter-resolution slot.

## 8. Teleporter arrival applies troops or starts a battle

`Game::teleportArmyArrival()` loads the ARMY_DATA row at `Game +0xABBC`:
- +0x00: army owner/state;
- +0x08: army soldier amount;
- +0x14: destination BASE_DATA index.

It compares the destination's owner with the army owner:

- Same owner: directly calls `AddSoldier(destination,armyOwner,amount)`.
- Different owner but `IsUnion(armyOwner,destinationOwner)` true: also directly calls `AddSoldier`.
- Otherwise, if destination `BASE_DATA +0x1C` is not -1: the native path also calls `AddSoldier`.
- Otherwise (different non-union owner and destination +0x1C == -1): calls `SetBattle(destinationBase,temporaryArmyIndex)`.

On the AddSoldier path, the code first sets the temporary ARMY_DATA +0x08 amount to zero, then calls AddSoldier. Both the AddSoldier and SetBattle paths finish by calling `ArmyInit(temporaryArmyIndex)` and setting `Game +0xABBC = -1`.

Keep the +0x1C predicate exact: only the different-owner/non-union branch consults it, and its -1 case is the branch that starts SetBattle. The code does not route every enemy destination through the same battle path.

## 9. Animation completion and suspend-save fallback

`Game::updateItemEffect()` handles category-6 Teleporter as a separate effect-update branch. It calls `ItemEffect::updateTeleport()` on the ItemEffect subobject at `Game +0x4718`. Its byte at subobject +0x70 (Game +0x4788) starts at zero in `playTeleport()` and becomes one only when outbound YAS animation 13 reports `isPlayEnd()`. When this completion byte becomes nonzero, `updateItemEffect()`:
1. calls `teleportArmyArrival()`;
2. clears the pending tap counter `Game +0xA6A8`;
3. sets process 9;
4. closes the Teleporter effect.

This function is reached in the process-14 ItemEffect stage. The corresponding ARMv6 branch has the same checks and ordering.

There is also a suspend fallback. `suspendSave(bool)` checks `Game +0xABBC`; if it is not -1, it writes -1 to the saved copy of that field and calls `teleportArmyArrival()` before copying the Game's large BASE_DATA/ARMY_DATA state into the snapshot. The in-memory temporary army is therefore resolved before the snapshot is captured; the saved snapshot does not retain an outstanding +0xABBC temporary index.

The two direct native callsites to `teleportArmyArrival()` in each slice are the process-14 effect completion path and `suspendSave()`.

## 10. sendItemUse and mode-5 state sync

`Game::sendItemUse(int,int) const` has the same tiny body in both architectures: it calls `Network::Session::instance()` and returns. Its two arguments are not forwarded to a send method in this function body. Do not claim that this method itself transmits an item-use packet based only on its name.

Separately, `Game::updateItemUsed()` calls `sendStateData()` after `UseItem` when `Game +0xA7E4 == 5`. This is a different call and is retained as a distinct mode-5 synchronization path.

## 11. Cross-slice agreement and remaining unknowns

ARMv6 and ARMv7 agree on:
- ItemUsed's +0xF0/+0xF4 completion timer and +0xF8/+0xFC/+0x100/+0x104 argument storage;
- the no-op ItemUsed touch handlers and strict >30 update-pass completion test;
- the Game::updateItemUsed inventory-removal condition involving +0xABBC and the active-state comparison;
- UseItem's EventCheck, per-category use counter, and 0–9 dispatch table;
- IsTeleport's occupied/distinct/friendly/neutral predicates;
- the Teleporter source/destination coordinate setup;
- +0xABB8 → +0xABBC transfer for the manual path, and AI allocation into +0xABBC;
- teleportArmyArrival's AddSoldier/SetBattle selection and ArmyInit/+0xABBC cleanup;
- process-14 completion and suspendSave fallback calls to teleportArmyArrival.

Still unresolved:
- the exact localized system-text keys/wording used by the process-15/16 Teleporter prompts (their branch and dismissal choreography is in [ITEM_DIALOG_NOTES.md](ITEM_DIALOG_NOTES.md));
- the complete internal packet/network behavior around the Session singleton and mode-5 sendStateData;
- whether any uncommon caller reaches UseItem outside the documented player/AI flows.

Do not turn item effect update counts into seconds without the separate native timing conversion.


## 10. Shield item application and Sally boundary

For raw item ID 5, `Game::UseItem` calls `EventCheck(4,0,5,0)` before category dispatch (ARMv7 `0x21C54`, ARMv6 `0x22A48`). The category-5 Shield arm then configures the selected BASE_DATA effect and Shield ItemEffect positions (V7 `0x2221C–0x2233C`, V6 `0x23010–0x23130`). It does not read or write A698/ABB8 and does not call ArmyInit or cancelArmy. The separate category-6 Teleporter route owns the Sally-aware cancellation; do not generalize it to Shield. See GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 45.

The timer event is reserved before Shield's own visual/effect branch. Whether active Sally remains intact through subsequent process-9 updateComputer/TurnEndFunc passes is still open.


## 11. Current Windows SDL item-use integration — manual items and ordinary AI process13

The active implementation branch now connects the practical manual item path from the generated Free Map inventory through process 13:

- GameEngineRuntime::beginNativeItemUse(state, rawSlot, selectedBase) is the manual entry: it requires the active faction, the original typed/raw slot to be populated, a connected item category, and the existing nativeIsItemUse() predicate. The separate beginNativeComputerItemUse(selection) entry accepts only a successful parameterless ComputerUseItem candidate for a non-active state, revalidates the original slot, selected General, target and native availability, then starts the same process13/ItemUsed path. Speed-up and Draft require a complete native ARMY_DATA owner. Category6 is excluded from both ordinary starts and retains its separate Teleporter handoff.
- The Free Map viewer opens the manual inventory with U. Up/Down walks the original five slots; Enter starts the selected item; Escape closes the list. AI ordinary items arrive from the automatic updateComputer selection pass and use a compact AI State/item label over the same 31-pass presentation. Item names use the existing item-localization catalog with an Item ID fallback. This is a working SDL-side interface, not the original UIKit/ItemSelect art.
- Process 13 advances advanceNativeItemUsedPass() once per Game update. It retains the item ID, original raw slot, state and General ID. Native ItemUsed completion uses the strict newCounter > 30 test, so the 31st update pass is the completion point; the UI progress is explicitly update passes, not seconds.
- At completion, the engine applies the exact raw-slot clear condition (Game +0xABBC == -1) || (itemState != Game +0xA7E8), then calls the native type-4 EventCheck(4,0,itemID,0), increments the per-category counter at STATE_DATA +0x84 + 4*(itemID % 10), and runs the connected effect branch.
- Ordinary categories 0–3 apply 600 + 300*tier, capped at 1800, to the matching process-pass timer at STATE_DATA +0x3C[category]. Category 0 (Speed-up) recalculates moving same-owner armies through SetArmySpeed(index,false); it does not reset route progress. Battle/Offense/Defense counters are consumed by the existing DamageCalculate logic.
- Shield category5 applies the lesser of 1800 and the previous BASE_DATA +0x30 value plus 900 + 300*tier to the selected occupied base owned by the active state. The duration is a per-base process-pass barrier, not STATE_DATA +0x3C[5]. Shield IDs5/15/25 share the category5 usage counter; its ItemEffect presentation is now wired through selector11 (`e_bloc_002.yas` / `effect_003.png`) and the native Shield base-position list.
- Draft category9 invokes the existing native AddSoldier(targetBase,state,10 + 5*tier) path for item IDs9/19/29. The full 30-row ARMY_DATA table is mandatory for GetSoldier's faction-wide cap calculation. Native per-base/faction caps and the dispatch-pool delta are preserved; the SDL completion text reports the actual net garrison increase after those limits.
- The ten native category-use counters at STATE_DATA +0x84..+0xA8 are initialized to 13 by STATE_DATA::STATE_DATAC2Ev in both ARM slices; StateDataRuntime owns that typed block and hydrates/exports it with a complete raw record.
- Ordinary AI categories selected by the parameterless ComputerUseItem pass also enter this process13 stage. The typed Free Map STATE_DATA projection provides the confirmed +0x18=-1, +0x1C=-1 and +0x24=120*(4-difficulty) defaults, with Normal difficulty1 on the current SDL startup. The full raw 0xAC image is still absent; unknown bytes are not zero-filled. AI category6 now has a per-state target-preparation pass before the parameterless candidate pass on the following update: it chooses source and destination from BASE_DATA using GetSolPow/IsTeleport and writes selected slot +0x18, source +0x1C and destination +0x20. The later no-argument pass consumes this state and the separate AI transaction creates a temporary ARMY_DATA row, debits source garrison/dispatch under Game +0xABBC, and reuses the 31-pass ItemUsed/process13 and process14 arrival pipeline. The full raw 0xAC STATE_DATA image is still absent; the narrow +0x20 live owner is not a fabricated complete record.
- If a required input is unavailable, the viewer reports the failure and offers Escape to cancel the diagnostic attempt; it does not claim the native effect completed.

Manual U-inventory use is connected for categories0–5,7,8,9; manual category6 is connected for the active Sally process16 destination flow documented separately. Ordinary AI candidates from the no-argument ComputerUseItem pass now enter the same process13/31-pass stage for non-active states, and the engine applies the exact raw-slot clear condition, type-4 EventCheck, per-category counter and connected effect. AI category6's separate GetFreeArmy/IsTeleport/temporary ARMY_DATA +0xABBC transaction and per-state source/destination writer are connected and tested with complete native snapshots. The Free Map host still does not import the complete raw STATE_DATA 0xAC image. Per-state AI preselection now composes native order through all branches: Hold, category3/2/1 combat bonus, accelerated Hold (`Random(100) < 5*GetArmy(state)` when +0x4C is zero), category9 then8, Shield5, Bomb7 and Teleporter6. Earlier +0x18 choices block every later GetItemIndex lookup. This establishes modeled mixed-inventory priority; it does not claim complete raw STATE_DATA or presentation parity. The SDL ItemUsed overlay approximates the native timed stage and does not yet reproduce its portrait/item texture/sound presentation. Free Map still lacks the complete raw STATE_DATA image, but the AI selection fields +0x18/+0x1C/+0x24 now have exact typed defaults and suspend/raw projections; unrelated raw bytes remain unavailable and are not fabricated.


## 12. AI ComputerUseItem category-6 Teleporter path

The non-active AI branch does not use the manual Sally process16 destination prompt. `ComputerUseItem()` already has the candidate; the no-argument selection pass now feeds a dedicated `GameEngineRuntime::beginNativeComputerTeleporterItemUse()` transaction. It reads source BASE_DATA index from `STATE_DATA +0x1C` and destination from `STATE_DATA +0x20`, revalidates `IsItemUse` and the shared `IsTeleport` predicates, computes the native `GetTotalSoldier` amount, allocates the first free ARMY_DATA row, writes owner/soldier/source/destination and the native `-3` progress sentinel, debits source garrison and dispatch pool, stores the index in Game `+0xABBC`, sets `+0xA888` to the destination and starts process13.

The shared 31-pass ItemUsed stage clears the original inventory slot for the non-active AI state and moves into process14. The same Teleporter effect/arrival owner resolves the army through AddSoldier or SetBattle, performs ArmyInit cleanup and clears `+0xABBC`. It does not reuse manual Sally's `+0xABB8` provisional slot or `Game +0xA620` source.

The transfer amount uses the destination owner/battle-attacker coalition from `GetTotalSoldier`: non-neutral destination `max(1,min(trunc(selected-state garrison/2),total battle-attacker coalition))`; neutral destination `max(1,min(trunc(3*neutral population/2),trunc(selected-state garrison/3)))`. The total adds the owner garrison and every other faction accepted by native `IsUnion`; unknown team data is not treated as an empty coalition.

Regression verifies both the complete path and a fail-closed case where `STATE_DATA +0x20` is unavailable. The latter must not invent a destination, allocate ARMY_DATA or debit the source. **Current live Free Map limitation:** fresh typed STATE_DATA still initializes +0x1C and +0x20 as unavailable, but the per-state AI cadence pass now owns the category6 writer and populates both only when the item, source, destination and required map inputs are valid. The full raw 0xAC image is not synthesized. The native preselection branches ahead of category6 are now connected in ARMv6/ARMv7 order, including accelerated Hold by `GetArmy(state)`, categories9/8, Shield5 and Bomb7. The full raw 0xAC STATE_DATA image and presentation/interactive playthrough remain unverified.
