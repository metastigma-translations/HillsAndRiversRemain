# Native item inventory, selection, and availability rules

This note separates three stages that are easy to conflate:

1. the five item IDs stored for a faction;
2. the ItemSelect interface, which filters/greys unavailable choices and records a selected slot;
3. the Game follow-up, which moves to ItemUsed or to a special Teleporter target-selection path.

The availability rules are native Game logic and are shared with computer-controlled item selection. They are not just visual UI rules. ARMv6 and ARMv7 were compared.

## 1. Native entry points

| Method | ARMv7 VA | ARMv6 VA | Role |
|---|---:|---:|---|
| `Game::getPlayerItemList() const` | `0x14BA0` | `0x15660` | Copies the active faction's five inventory slots |
| `Game::IsItemUse(int itemID,int stateIndex,int baseIndex) const` | `0x19A94` | `0x1A6D4` | Shared item-availability predicate |
| `Game::touchEndSelectItemBase(...)` | `0x15254` | `0x15D34` | Opens ItemSelect for an item target/base-selection flow |
| `Game::touchEnd(...)` | `0x30564` | `0x3154C` | Opens ItemSelect from the regular Game touch route |
| `ItemSelect::show(Game const&)` | `0x88F94` | `0x8A8B8` | Resets and populates the item-selection control |
| `Game::updateItemSelect()` | `0x312E8` | `0x32394` | Consumes the selection-complete flag and advances Game process |

The addresses are function entry VAs from the retained executable slices. The item category names are cross-checked against the supplied English `Item.strings` resource; the exact eligibility predicates below come from native instructions, not from help text.

## 2. Five inventory slots

`getPlayerItemList()` reads the active state index from `Game +0xA7E8`, indexes the four-element STATE_DATA array, and copies the five consecutive integers from:

```
STATE_DATA[state] + 0x28
STATE_DATA[state] + 0x2C
STATE_DATA[state] + 0x30
STATE_DATA[state] + 0x34
STATE_DATA[state] + 0x38
```

The copied range is `[+0x28, +0x3C)`: five 32-bit item IDs. `-1` is the empty-slot sentinel. It is not a sixth inventory category.

The ItemSelect object keeps this vector at `ItemSelect +0x160`. Its visible item count ignores every `-1` slot. When the interface displays a compact list of non-empty items, `calcItemIndex(compactIndex)` converts the visible index back to the original five-slot index. The selected slot therefore remains an inventory-slot index, not a renumbered visible-list index.

## 3. ItemSelect state and presentation

Relevant ItemSelect members (offsets from the ItemSelect subobject, ARMv7 layout):

| Member offset | Use |
|---:|---|
| `+0x15C` | Selection-complete flag consumed by `Game::updateItemSelect()` |
| `+0x160` | Five-element inventory vector |
| `+0x188` | Selected item ID |
| `+0x18C` | Selected raw inventory slot |
| `+0x198` | `boost::function<bool(int)>` availability callback |
| `+0x0EC`, `+0x124` | Two Control::Button objects used by the selector |

The ItemSelect subobject is stored by Game at `Game +0xF38`; these fields consequently appear at Game-relative offsets such as `+0x1094`, `+0x1098`, `+0x10C0`, `+0x10C4`, and `+0x10D0`.

### Open/reset sequence

`ItemSelect::show()`:
- clears the completion flag at +0x15C;
- sets the scale value at +0x190 to 1.0;
- sets selected ID, selected raw slot and the related selection field to -1;
- obtains the active inventory through `Game::getPlayerItemList()`;
- calls `createNames()`, `createButton()`, and `defaultSelect()`.

`defaultSelect()` selects the first non-empty raw inventory slot and calls `updateItem(itemID)`. It does **not** call the availability predicate before setting that initial highlight. The drawing and touch paths separately query the predicate, so an initially highlighted item may still be drawn disabled and may not respond to selection.

`updateItem(itemID)` obtains the item's name and detailed text from `Object::Item::name()` and `Object::Item::text()`, then creates the two text textures. The text resources are the same item-name/description resources described in [GAMEPLAY_STRINGS_REFERENCE.md](GAMEPLAY_STRINGS_REFERENCE.md).

### Availability display and touch gate

`drawItems()` skips empty `-1` entries. For each non-empty ID it invokes the callback at ItemSelect +0x198:
- true: draws the item icon using the normal presentation path;
- false: draws the icon through the disabled/grey color path.

The touch-begin and touch-end selection paths also call the same predicate before accepting an item. A grey item is therefore not merely an informational decoration: the Game callback prevents it from being selected through these ItemSelect paths.

The two Button objects have distinct hit regions and both can set the selection-complete flag. The native trace establishes the flag and selection-field writes; this note deliberately does not assign localized labels such as “OK”, “Back” or “Cancel” to the controls without a verified resource/visual mapping.

## 4. The callback is Scene::Game::IsItemUse

Both Game callsites install a bound member-function callback into ItemSelect +0x198. The member-pointer type is:

```
bool (Scene::Game::*)(int itemID, int stateIndex, int baseIndex) const
```

The binding captures:
- `stateIndex = Game +0xA7E8` (current active state);
- `baseIndex = Game +0xA624` (currently selected base);
- the remaining placeholder argument is supplied by ItemSelect as the item ID.

Therefore the callback exposed to ItemSelect as `bool(int)` evaluates:

```
Game::IsItemUse(itemID, activeState, selectedBase)
```

The two setup paths use the same binding and arguments:
- `touchEndSelectItemBase`: ARMv7 bind call `0x1538C`, callback assignment `0x153F0`, then `ItemSelect::show` at `0x1545C`; ARMv6 bind call `0x15E6C`, assignment `0x15ED0`, show at `0x15F38`.
- `touchEnd`: ARMv7 bind call `0x30758`, assignment `0x307BC`, then show at `0x30828`; ARMv6 bind call `0x31740`, assignment `0x317A4`, show at `0x31810`.

The same `IsItemUse` method is called directly from the `ComputerUseItem` AI routines. The rule is therefore shared between human-facing item selection and computer item-use logic.

## 5. Native IsItemUse rules

The method computes the item category as `itemID % 10`. The item tier is encoded by the tens digit; the category names are the base IDs 0–9 in `Item.strings`.

| Category | Item | Native availability condition |
|---:|---|---|
| 0 | Speed-up | Always true in this predicate |
| 1 | Battle | Always true in this predicate |
| 2 | Offense | Always true in this predicate |
| 3 | Defense | Always true in this predicate |
| 4 | Hold | Always true in this predicate |
| 5 | Shield | Chosen base is occupied (`BASE_DATA +0x00 != -1`) and owned by `stateIndex` |
| 6 | Teleporter | Two branches depending on whether `stateIndex` is the current active state; see below |
| 7 | Bomb | Chosen base is occupied; the faction has no pending Bomb target (`STATE_DATA +0x08 == -1`); base owner differs from `stateIndex`; and `IsUnion(baseOwner,stateIndex)` is false |
| 8 | Field HQ | Chosen base is occupied; Field HQ target is unused (`STATE_DATA +0x10 == -1`); base owner equals `stateIndex`; and the base is not the faction's primary head base (`STATE_DATA +0x04`) |
| 9 | Draft | Chosen base is occupied and owned by `stateIndex` |

For categories 5 and 9, the predicate checks only occupied + own base. It does not impose an additional soldier-count threshold here. Category 8 requires the target to be a different friendly base from the primary head base.

### Teleporter's active-state and non-active-state branches

This distinction is important: the predicate uses different troop storage depending on whether the requested state is the currently active state.

**When `stateIndex == Game +0xA7E8`:**
- It scans the complete 100-record BASE_DATA array, not only the first ten bases.
- The ARMv7 implementation is unrolled in blocks of ten BASE_DATA records; the outer pointer advances by ten record strides until the end of the array.
- For any base whose owner at `BASE_DATA +0x04` equals `stateIndex`, it tests that base's dispatch-pool slot at `BASE_DATA +0x8C + 4*stateIndex`.
- It returns true as soon as one such base has a dispatch-pool value **greater than 1**. If no qualifying base exists after all 100 records, it returns false.

**When `stateIndex != Game +0xA7E8`:**
- It checks only the supplied `baseIndex`.
- That base must be occupied and owned by `stateIndex`.
- Its ordinary soldier-count slot at `BASE_DATA +0x08 + 4*stateIndex` must be **greater than 1**.

Do not collapse these into one generic “has more than one soldier” condition: the active-state path reads the dispatch pool across all friendly bases, while the non-active-state path reads the soldier count on the selected base.

### Bomb and Field HQ state dependencies

Bomb availability is tied to `STATE_DATA +0x08`, the pending Bomb target index. Its eligibility also checks that the chosen target is not owned by the using faction and does not pass `IsUnion`. The predicate returns the inverse of `IsUnion`; preserve that call rather than replacing it with a hard-coded enemy-owner test.

Field HQ availability is tied to `STATE_DATA +0x10`, the current Field HQ target. The target must be unused, and the chosen base must be friendly but different from the primary HQ at `STATE_DATA +0x04`.

The meanings and per-turn effects of those two STATE_DATA fields are documented in [GAMEPLAY_STRINGS_REFERENCE.md](GAMEPLAY_STRINGS_REFERENCE.md) and [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md).

## 6. What happens after the user selects an item

A selection in ItemSelect is not itself item application. `ItemSelect::touchEnd()` sets the completion flag at +0x15C; the Game's `updateItemSelect()` consumes it on the next applicable update.

The observed follow-up sequence is:

1. Game calls `ItemSelect::update()`.
2. If the ItemSelect completion flag at Game +0x1094 is still clear, the method returns.
3. If the selected item ID at Game +0x10C0 is negative, Game clears the pending tap counter `Game +0xA6A8` and returns to process 9.
4. For ordinary item categories, Game stores the selected base index from `Game +0xA624` into `Game +0xA888`, changes to process 13, and calls `ItemUsed::show(itemID, selectedInventorySlot, activeState, STATE_DATA[activeState] +0x14)`. The fourth argument is the active state's general/character ID.
5. In Game mode 5, after showing ItemUsed, the Game code also calls `sendItemUse(itemID, -1)`.

Teleporter (category 6) has a distinct branch while manual Sally/send mode at `Game +0xA698` is active. The Game examines the selected source base's pending-send amount for the active state:
- if the pending amount is positive, it clears the target at `Game +0xA888`, enters process 16, displays a system text window, and sets dialog mode 9;
- if the pending amount is non-positive, it first calls `cancelArmy()`, then clears the target, enters process 15, displays a system text window, and sets dialog mode 8.

When Sally/send mode is not active, Teleporter also takes the process-15/dialog-mode-8 route. The exact branch and dismissal sequence for both prompts, including the distinction between process 15 fallback and process 16 destination selection, is now documented in [ITEM_DIALOG_NOTES.md](ITEM_DIALOG_NOTES.md). The localized system-text keys/wording remain unidentified. The subsequent `ItemUsed`/Teleporter effect and arrival are documented in [ITEM_APPLICATION_NOTES.md](ITEM_APPLICATION_NOTES.md).

## 7. Cross-slice agreement and limits

ARMv6 and ARMv7 agree on:
- the five-slot inventory source at STATE_DATA +0x28..+0x38 and the `-1` empty sentinel;
- the `IsItemUse(itemID,stateIndex,baseIndex)` category dispatch and availability conditions;
- the active Teleporter scan over all 100 BASE_DATA records, its ten-record unrolled grouping, and the dispatch-pool >1 test;
- the non-active Teleporter selected-base/soldier-count >1 test;
- Bomb pending-target/ownership/union checks and Field HQ unused-target/friendly-non-head-base checks;
- both ItemSelect opening callsites binding the same active-state and selected-base values;
- ItemSelect's availability callback being used by icon drawing and touch selection;
- the separation between ItemSelect completion and the later ItemUsed/Game process.

The subsequent ItemUsed/UseItem/Teleporter application path is reconstructed in [ITEM_APPLICATION_NOTES.md](ITEM_APPLICATION_NOTES.md), including the timed display, inventory-slot consumption condition, shared IsTeleport destination gate, temporary +0xABBC army, animation completion, and AddSoldier/SetBattle arrival resolution. [ITEM_DIALOG_NOTES.md](ITEM_DIALOG_NOTES.md) now resolves Game +0xA880 as the ItemDrop free-slot/replacement flag, Game +0x4788 as the ItemEffect outbound-animation completion byte, and the full process-15/16 TextWindow-to-destination-selection choreography. The remaining item-specific gap is the exact localized wording of the two system prompts. This note still does not assign unverified labels to every ItemSelect button or convert internal item counters into seconds.


## 8. ItemSelect opening while Sally is active

ARMv6/ARMv7 `Game::touchEnd()` control flow confirms that the ItemSelect button branch is reached in process 9 or 15 after the Script-idle test. It sets process 12 and calls `ItemSelect::show()` before the later map-touch branch reads `Game +0xA698` and routes active Sally input through `singleTapEnd()`.

Paired addresses:
- ARMv7: process test `0x30660–0x3066C`, Script::isRun `0x306BC`, ItemSelect button `0x306F4`, `setProcess(12)` `0x30714`, ItemSelect::show `0x30828`; later Sally gate `0x30A08`.
- ARMv6: process test `0x31644–0x31654`, Script::isRun `0x316A4`, ItemSelect button `0x316DC`, `setProcess(12)` `0x316FC`, ItemSelect::show `0x31810`; later Sally gate occurs after that button branch.

Thus A698 does not itself prevent opening the inventory selector. Shield (raw item ID 5, category 5) remains selectable only when the callback's selected base is occupied and owned by the active state; the category-5 predicate contains no Sally exclusion. The category-5 selection advances to ItemUsed/process 13. The distinct Sally-aware Teleporter cancellation is category 6 and must not be generalized to Shield. Actual raw item ID 5 presence in the Tutorial starting inventory is a separate unresolved input; this note does not assume it.


## 9. Tutorial raw item ID 5 provenance

The fresh Tutorial inventory does **not** contain a pre-seeded Shield. `startTutorial()` selects A7E4=2 and A7E8=0; selector-2 `initState(int)` fills each state's five item slots at STATE_DATA +0x28..+0x3C with -1 (paired ARMv7 `0x1B878–0x1B8BC`, ARMv6 `0x1C4D8–0x1C51C`).

Raw item ID 5 is instead conditionally granted by Tutorial section-11 event index 3. Its CheckBaseEvent descriptor is a 1×1 rectangle centered on base index 13, with immediate appearance and selector +18=4/+19=4 wildcard; its nested opcode-7 payload is `00 05 01` (state 0, value 5, positive one-item control). The event is reserved through the Sally-specific `DamageCalculate` EventCheck path; that branch has already called ArmyInit(ABB8) and cleared A698 before the EventCheck. Exact paired call addresses and bytes are in GAME_SALLY_MODE_LIFECYCLE_AUDIT.md section 44 and MAP_EVENT_NOTES.md.

Thus the bundled event grants the Shield after the Sally-specific base-13 resolution; it is not present at fresh Tutorial initialization and does not demonstrate that the grant itself occurs with A698 active. See the lifecycle note for the remaining check of later Shield use during a new active Sally preparation.


## 10. Shield category-5 application preserves active Sally

Paired ARMv6/ARMv7 disassembly confirms that raw item ID 5 follows the normal category-5 path to process 13 / ItemUsed, not the category-6 Teleporter path. `updateItemUsed()` calls `UseItem` after the ItemUsed update completes (V7 `0x312C8`, V6 `0x3235C`). `UseItem` first calls `EventCheck(4,0,itemId,0)` (V7 `0x21C54`, V6 `0x22A48`), then enters the category-5 Shield arm (V7 `0x2221C–0x2233C`, V6 `0x23010–0x23130`). That arm updates the selected base effect and configures Shield positions; it has no A698/ABB8 access, ArmyInit or cancelArmy call. The Sally-aware cancelArmy path is category 6 Teleporter only (section 8).

The Tutorial path therefore can attempt the section-11 Shield timer EventCheck without Shield itself cancelling an already active Sally. Whether A698 survives the following process-9 AI/TurnEnd callbacks remains the next open gate.


## 9. AI Teleporter is not the manual process-15/16 selector route

For a non-active AI state, category 6 is selected by the parameterless `ComputerUseItem()` candidate pass and proceeds directly into its AI-specific temporary-army preparation. It reads source `STATE_DATA +0x1C` and destination `+0x20`, calls `GetFreeArmy`/`IsTeleport`, writes the AI temporary row under Game `+0xABBC`, debits source garrison/dispatch and starts process13. After the 31st ItemUsed update, the common Teleporter effect enters process14 for arrival. This is separate from the manual ItemSelect path above: an active Sally send uses `+0xABB8`, process16 and the user-selected destination; a non-Sally manual fallback uses process15/dialog mode8. The per-state category6 target writer is now connected: it chooses the source and destination and writes +0x18/+0x1C/+0x20; the subsequent parameterless pass consumes the candidate on the next update. This uses a narrow typed owner when no raw STATE_DATA image exists, not a synthetic complete record. The paired ARMv6/ARMv7 AI preselection order is now composed through all branches: Hold, category3/2/1 combat bonus, accelerated Hold (`Random(100) < 5*GetArmy(state)` when the +0x4C effect counter is zero), category9 then8, Shield5, Bomb7 and Teleporter6. Each later lookup is naturally blocked by an earlier +0x18 selection. The category9/8 target is the selected owned MakeBaseList row itself; Bomb uses the shared strongest-power accumulator and native direction3 fallback when own GetSolPow wins. Full raw 0xAC STATE_DATA import and full live playthrough remain separate limitations.
