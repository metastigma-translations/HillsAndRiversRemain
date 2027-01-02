# Native item dialogs, inventory replacement, and Teleporter completion

This note closes the shared item-dialog state and the manual Teleporter handoff. It separates the ItemDrop inventory-full flag from the Teleporter animation-complete byte, and separates the process-15/16 text prompt from the later destination-base selection. ARMv6 and ARMv7 were compared.

## 1. Native entry points

| Method | ARMv7 VA | ARMv6 VA | Role |
|---|---:|---:|---|
| `Game::ItemDrop(int)` | `0x156E4` | `0x161DC` | Chooses and stores a base reward; opens ItemGet for the active state |
| `Game::updateDialog()` | `0x17634` | `0x18204` | Advances ItemGet, FullItemMessage, ReplaceItem, and TextWindow dialog modes |
| `Game::updateItemSelect()` | `0x312E8` | `0x32394` | Opens the Teleporter process-15/16 prompt route |
| `Game::singleTapEndSelectItemBase(CGPoint const&)` | `0x2140C` | `0x221E0` | Validates and commits the Teleporter destination |
| `Game::updateSelectItemBase()` | `0x30EC0` | `0x31F30` | Expires the deferred point tap in process 15 or 16 |
| `Game::UseItem(int,int)` | `0x21BBC` | `0x229B0` | Category dispatcher; Teleporter resets the shared ItemDrop flag |
| `Game::updateItemEffect()` | `0x30FB4` | `0x32030` | Advances the Teleporter animation and consumes completion |
| `TextWindow::touchEnd(CGPoint,CGPoint,int)` | `0xDB478` | `0xDD20C` | Marks a displayed system prompt dismissed |
| `ItemEffect::playTeleport()` | `0x9B578` | `0x9CFA8` | Clears the completion byte and starts the inbound phase |
| `ItemEffect::updateTeleport()` | `0x9BA0C` | `0x9D438` | Dispatches inbound, movement, or outbound animation phase |

## 2. Game +0xA880 is the ItemDrop inventory-full result

`ItemDrop(baseIndex)` chooses a reward tier from the three reward-code/threshold pairs in the target BASE_DATA record. It sets BASE_DATA +0x2C bit 0x01 as the one-shot ItemDrop guard, resolves the record's owner state from BASE_DATA +0x1C, and looks for the first empty item slot in that owner's five-element inventory at STATE_DATA +0x28..+0x38.

The slot search has an explicit fifth-slot/full distinction:

- An empty slot at raw index 0..4 receives the selected reward item ID from BASE_DATA +0x64+4*rewardTier.
- If all five inventory entries are occupied, the routine reaches sentinel index 5 and does not write an inventory slot.

The reward UI is opened only when the base owner is the current active state (`Game +0xA7E8`). In that case the native code plays sound effect 6, writes:
- `Game +0xA880 = 0` when a reward was inserted into a free inventory slot;
- `Game +0xA880 = 1` when all five slots were occupied and replacement is required;
- `Game +0xA884 = reward item ID` in either case.

It then calls `setDialogMode(3)` and `ItemGet::show(rewardItemID,4)`. In mode 5 it additionally calls `sendStateData()`. A reward belonging to a non-active state is stored in that faction's inventory, but does not open the active player's ItemGet dialog.

### Dialog mode 3 → 4 → 5

`Game::updateDialog()` drives this flow using the completion state of each UI subobject:

1. **Mode 3 — ItemGet.** Calls `ItemGet::update()` and waits for the completion byte at Game +0x0F30. It then reads Game +0xA880:
   - 0: set dialog mode 0; the reward already occupies a free inventory slot.
   - 1: set dialog mode 4 and call `FullItemMessage::show()`.
2. **Mode 4 — FullItemMessage.** Calls `FullItemMessage::update()` and waits for its completion byte at Game +0x1238. On completion it sets mode 5, reads the reward ID from Game +0xA884, obtains the current five-item list with `getPlayerItemList()`, and calls `ReplaceItem::show(rewardItemID,itemList)`.
3. **Mode 5 — ReplaceItem.** Calls `ReplaceItem::update()` and waits for its completion byte at Game +0x1460. If the cancellation byte at Game +0x1461 is clear, the selected raw slot at Game +0x1458 is overwritten with the new item ID from Game +0xA884. If the user canceled, the old inventory remains unchanged. The routine then sets dialog mode 0.

The UI therefore has three distinct results: item acquired directly, inventory-full warning followed by replacement, or inventory-full warning followed by cancellation. The selected slot used for replacement is the raw inventory slot, not the compact visible-list index.

### Why Teleporter UseItem writes zero to +0xA880

The category-6 branch of `Game::UseItem` also writes zero to Game +0xA880. This is a reset of the shared ItemDrop/replacement dialog state before the Teleporter effect starts. It does **not** make +0xA880 a Teleporter army field. Keep it separate from Game +0xABBC (temporary Teleporter ARMY_DATA index) and Game +0xABB8 (manual Sally army index).

## 3. Game +0x4788 is the Teleporter animation-complete byte

The ItemEffect subobject used by Game is at `Game +0x4718`. Its member byte at subobject offset +0x70 is therefore Game +0x4788.

`ItemEffect::playTeleport()` performs this initialization:
- writes 0 to `this +0x70` (Game +0x4788);
- calls `playTeleportIn()`.

The phase selector at `this +0x6C` is a three-state animation phase, not a process selector:

| this +0x6C | Phase | Animation ID | Transition |
|---:|---|---:|---|
| 0 | Inbound | 6 | On animation end, calls `playTeleportMove()` |
| 1 | Travel/movement | 12 | Updates the moving animation/position; when the two stored positions are within 1.2 units, stops it and calls `playTeleportOut()` |
| 2 | Outbound | 13 | On animation end, sets `this +0x70 = 1` and closes animation 13 |

`updateTeleport()` first checks the completion byte at +0x70. If it is nonzero, it returns without advancing another phase. Otherwise it dispatches to `updateTeleportIn`, `updateTeleportMove`, or `updateTeleportOut` according to +0x6C.

Only the outbound animation's successful `isPlayEnd()` branch sets +0x70 to 1. This is the source of the Game +0x4788 completion signal; it is not a generic dialog-complete flag and is not set at the beginning of the Teleporter effect.

### Game consumes the completion signal

In `Game::updateItemEffect()`, when the current item category is 6, the code:
1. calls `ItemEffect::updateTeleport()` on the subobject at Game +0x4718;
2. reads byte Game +0x4788;
3. when it is nonzero, calls `teleportArmyArrival()`;
4. sets the pending tap counter Game +0xA6A8 to -1;
5. switches to process 9;
6. closes the ItemEffect.

The pending ARMY_DATA row is therefore not resolved when the Teleporter animation starts or when it enters its movement phase. It is resolved after the outbound animation reports completion. The separate suspend-save fallback in `Game::suspendSave()` also calls `teleportArmyArrival()` before taking the snapshot if Game +0xABBC is still active; see [ITEM_APPLICATION_NOTES.md](ITEM_APPLICATION_NOTES.md).

## 4. Teleporter selection: process 15 versus process 16

The Teleporter category-6 branch in `Game::updateItemSelect()` distinguishes whether a manual Sally send is active and whether that source has a positive pending-send amount.

Let:
- `s = Game +0xA620` (selected source base);
- `p = BASE_DATA[s] +0xA0 + 4*(Game +0xA7E8)` (pending-send amount for the active state);
- `manual = Game byte +0xA698` (Sally/manual-send mode).

The branch outcomes are:

| Condition | Cleanup | Game process | Dialog mode |
|---|---|---:|---:|
| manual != 0 and p > 0 | Game +0xA888 = -1; keep the prepared Sally army | 16 | 9 |
| manual != 0 and p <= 0 | call `cancelArmy()`, then Game +0xA888 = -1 | 15 | 8 |
| manual == 0 | Game +0xA888 = -1; no Sally army to roll back | 15 | 8 |

Each branch obtains a system string with `Text::getSystemText(NSString*)` and displays it through `TextWindow::show(text,false)` on the TextWindow subobject at Game +0x4188. The exact two system-text keys/localized wording have not been identified and are deliberately not guessed.

### The prompt is a dismiss-only TextWindow

Dialog modes 8 and 9 share the same `updateDialog()` branch. It calls `TextWindow::update()`, then checks the completion byte at Game +0x41DC, which is TextWindow subobject +0x54. If that byte is nonzero, it sets dialog mode 0.

The TextWindow implementation confirms the interaction:
- `TextWindow::update()` is a no-op;
- `touchBegin` and `touchMove` do not select a destination or advance the item;
- `touchEnd` sets `this +0x54 = 1` and plays sound effect 26.

Thus the process-15/16 TextWindow is a message that the user dismisses with a tap. It is not the Teleporter destination picker. Destination selection occurs afterwards through the active Game process.

### Process 16: the actual Teleporter destination selection

After mode 9 is dismissed, process 16 remains the active process. `updateSelectItemBase()` advances the pending-tap counter and, after the adaptive tap threshold, calls `singleTapEndSelectItemBase(storedPoint)`.

That handler:
- resolves the clicked base through the native base-range/index lookup;
- requires the selected item ID at Game +0x10C0 to be category 6 (`itemID % 10 == 6`);
- tests each candidate destination with `IsTeleport(activeState,sourceBase,candidateBase)`;
- on a valid destination, writes its BASE_DATA index to Game +0xA888;
- transfers the prepared manual army handle from Game +0xABB8 to Game +0xABBC and clears +0xABB8;
- records the destination in the temporary ARMY_DATA row;
- subtracts the temporary army amount from the source dispatch pool, clears the source pending-send gauge, and clears the Sally/manual-send flag;
- calls `ItemUsed::show(itemID,rawInventorySlot,activeState,generalID)` and proceeds to the item-effect stage.

The destination test is the shared native `IsTeleport` helper documented in [ITEM_APPLICATION_NOTES.md](ITEM_APPLICATION_NOTES.md). A successful tap on process 16 therefore commits the target and enters the normal ItemUsed/UseItem/Teleporter animation pipeline.

### Process 15: the fallback path

After mode 8 is dismissed, process 15 uses the other branch of `updateSelectItemBase()`: the deferred point is sent to the ordinary `singleTapEnd()` handler, not `singleTapEndSelectItemBase()`. Process 15 is therefore not the Teleporter destination-selection phase. The code does not invoke `IsTeleport` from this process-specific expiry branch.

When manual Sally mode was active but the pending-send amount was non-positive, `cancelArmy()` has already rolled back the provisional army before the prompt appeared. When manual mode was inactive, no army rollback is needed. Do not equate this fallback with the process-16 successful destination path.

### SDL implementation checkpoint — process15 fallback

GameEngineRuntime::beginNativeTeleporterDestinationSelection() now branches on the owned Sally flag and source pending-send amount. With Sally inactive it enters process15/dialog8 without creating a pending item-use transaction or consuming the inventory slot. With Sally active but a nonpositive pending amount it applies the existing cancelManualArmySend() rollback, which restores the source garrison, clears the pending-send amount, performs the native partial ArmyInit writes to ARMY_DATA +0/+4/+8, and clears only the Sally mode byte +0xA698; the raw provisional handle +0xABB8 remains as written by that native cancellation path. Both branches enter the same dismiss-only process15 prompt. Regression coverage verifies item retention and the exact partial reset.

The SDL host now registers process15 separately from process16. The dismiss-only process15 prompt consumes the acknowledgement release itself; that release is not reused as a map tap. A later separate mouse/touch release starts the native deferred single-tap counter. The counter advances once per eligible process15 update and expires only when its incremented value is strictly greater than Manager FPS × 8 / 30. A second release while the old counter is still strictly below the same threshold takes the doubleTapEnd/zoom route; the cursor moves by 0.1 per native update toward scale 0.5 or 1.0, according to the native 0.75 direction gate. A single tap expires back to process9 and is routed through ordinary SDL map selection, never IsTeleport. The SDL zoom keeps the tapped graph-world focus anchored; native update cadence and scale steps are represented, but the complete UIKit singleTapEnd side effects and Game::setScrollLimit bound generation remain open. Escape cancels the wait and returns to process9 without rolling back an unrelated Sally transaction.

## 5. ARMv6/ARMv7 agreement and remaining unknowns

Both slices agree on:
- ItemDrop's BASE_DATA +0x2C bit-0 guard, five-slot empty-index search, reward-ID source, and the 0/1 meaning of Game +0xA880;
- the dialog mode-3 ItemGet → mode-4 FullItemMessage → mode-5 ReplaceItem sequence and replacement/cancel outcome;
- category-6 UseItem resetting Game +0xA880;
- Game +0x4788 being the ItemEffect +0x70 completion byte;
- Teleporter animation IDs 6, 12 and 13, phase selector +0x6C, and the outbound isPlayEnd write of +0x70 = 1;
- updateItemEffect's +0x4788 completion check, teleportArmyArrival call, pending-tap reset, process-9 return and effect close;
- the process-15/16 selection branches, positive pending-send condition, TextWindow dialog modes 8/9, and the process-16 destination commit path;
- TextWindow's no-op update/begin/move handlers and touchEnd completion flag +0x54.

Still unresolved:
- the exact localized system-text keys and wording used for modes 8 and 9;
- the design reason for retaining the different mode-15 and mode-16 prompts;
- full networking behavior beyond the already documented `sendItemUse` wrapper and mode-5 `sendStateData()` call;
- any unusual callers that might invoke UseItem outside the documented player/AI flows.

Do not turn ItemEffect update passes into seconds without the separate timing conversion, and do not collapse the ItemDrop +0xA880 flag into the Teleporter +0x4788 completion byte.


### SDL Free Map implementation — active-owner ItemGet / ReplaceItem

The Windows SDL host consumes `NativeBattleCaptureResult::itemDrop` immediately after the capture-side ItemDrop transaction succeeds. Only `activeOwnerPresentationRequested` enters the UI. The host displays the localized ItemGet name and known description; dismissing it checks the returned Game +0xA880 flag. A full inventory advances to a FullItemMessage warning, then to a five-row ReplaceItem panel populated from the active state's raw STATE_DATA inventory slots. The rows display localized names when available and otherwise stable item IDs.

Keyboard Up/Down (or Left/Right) and keys 1–5 select the raw slot. Enter confirms; Escape cancels. Mouse/touch select a row and the explicit Replace/Keep buttons complete the same paths. Confirmation calls `replaceNativeItemDropInventorySlot()`, which requires a full five-slot row, validates the owner/slot/reward, and writes only the chosen raw slot. Cancel does not invoke that helper, so the inventory remains unchanged. Pure helper tests cover slot preservation, full-inventory precondition, invalid input and cancellation; the Windows host integration test additionally drives Map32 base11 capture through ItemGet → FullItemMessage → ReplaceItem and checks the resulting inventory.

The host does not claim the original ReplaceItem GL texture/layout or exact system-text localization. It also does not implement the native online `sendStateData()` transport; a request is surfaced in status text instead of being silently treated as sent. Runtime resource loading remains loose-file-only and does not read ZIP archives.
