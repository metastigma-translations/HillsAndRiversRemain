# Save.strings key 4 — Items acquired count macro (source checkpoint)

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Resource: `Payload/国破れて山河.app/English.lproj/Save.strings`.
- File size: 201 bytes.
- Save.strings SHA-256: `6d4eb0704a8906811f8aba0312488664c63045aba8cc2ccb4fabe09a45d920a2`.
- Format: binary property list; five string entries.

## First independently confirmed fact

The exact resource entry is:

| Key | Exact value | Token bytes |
|---:|---|---|
| `4` | `Items acquired: [num]` | `[num]` = five ASCII bytes |

The other four source entries are:

| Key | Exact value |
|---:|---|
| `0` | `Save data so far?` |
| `1` | `Overwrite this saved data?` |
| `2` | `Continue without saving?` |
| `3` | `Proceed to the next stage?` |

This source inventory is paired below with the complete direct-call census, caller guards, and native argument flow.

## Persistence distinction

The separate `suspendSave/suspendLoad` serialization of STATE_DATA and Script vectors is a persistence payload path; it is not evidence that the `Save.strings` confirmation/count text is consumed.


## First confirmed native caller — Save::updateItemCount()

Paired ARMv6/ARMv7 disassembly identifies `Scene::Save::updateItemCount()` as a direct caller of `Text::getSaveText(4)`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Save::updateItemCount()` entry | `0xC1DBC` | `0xC38DC` |
| selected save-slot index read (`Save+0x36C`) | `0xC1DCC` | `0xC38EC` |
| selected `SaveData::StorySlot` lookup | `0xC1DF0` | `0xC3910` |
| item array base (`StorySlot+0x08`) | `0xC1DFC` | `0xC391C` |
| `Text::getSaveText(4)` call | `0xC1E78` | `0xC3998` |
| final `ipl::Texture::createText` call | `0xC1EDC` | `0xC39FC` |
| destination texture | `Save+0x184` | `Save+0x184` |

### Numeric argument owner

The method reads the currently selected `SaveData::StorySlot` using index `Save+0x36C` and obtains its five-integer item array at `StorySlot+0x08`. It builds the count in r4 as follows:

- item slot 0 contributes 1 when its value is not `-1`, otherwise 0;
- item slots 1, 2, 3 and 4 each contribute 1 when their value is not `-1`.

Thus the integer forwarded by this method is the number of occupied item entries in the selected StorySlot's five-slot item array, with `-1` treated as empty. This is a field-derived count, not the current save-slot number.

The count is loaded from r4 into r3 for the next Objective-C message send (V7 `0xC1E94`; V6 `0xC39B4`). The NSString returned by `Text::getSaveText(4)` is retained across the formatting/replacement sends and the result is passed to `ipl::Texture::createText` for `Save+0x184`.

**Confirmed static path:** caller, helper receiver/selector/key/value/table arguments, caller-side `%d` and `[num]` replacement order, texture creation, and draw consumer are detailed below. The remaining limitation is the runtime result of the malformed Foundation lookup; no live Foundation call or successful on-screen rendering was observed.


## Paired Text::getSaveText(int) implementation — malformed key formatter and architecture-specific fallback

The caller's input integer is saved by `Text::getSaveText(int)`, but the method does not format it into a decimal key.

### Exact helper callsites and selector/CFString identities

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Text::getSaveText(int)` entry | `0xC18A0` | `0xC33D8` |
| `[NSBundle mainBundle]` send | `0xC18C0` | `0xC33F8` |
| `[NSString stringWithFormat:]` send | `0xC18EC` | `0xC3424` |
| `localizedStringForKey:value:table:` send | `0xC1910` | `0xC3448` |
| `mainBundle` selector ref | `0x100528` | `0x102528` |
| `stringWithFormat:` selector ref | `0x1005D8` | `0x1025D8` |
| `localizedStringForKey:value:table:` selector ref | `0x1005E0` | `0x1025E0` |
| NSString class reference | `0x10072C` | `0x10272C` |
| format CFString | `0x102F9C` | `0x104F9C` |
| explicit `table:` CFString | `0x102FEC` | `0x104FEC` |
| explicit `value:` argument target | `0x1005FC` | `0x104EFC` |

The format CFString has length 28 and its exact backing text is `gameover_handicap_button.png` (V7 backing C-string VA `0xF94DC`; V6 `0xFB4DC`). It contains **no** printf conversion such as `%d`. The original integer input is placed in the variadic register for `stringWithFormat:`, but because the format has no conversion specifier, it is not interpolated. The formatted localization key remains exactly `gameover_handicap_button.png`.

The `table:` CFString has length 4 and its exact text is `Save` (V7 backing C-string VA `0xF95DC`; V6 `0xFB5DC`). Thus both slices request key `gameover_handicap_button.png` from the `Save` table, not key `4`.

### Actual fallback differs between ARM slices

- **ARMv6:** the `value:` pointer is CFString `0x104EFC`, length 19, whose backing bytes at `0xFB348` are exactly `wholebody_damon.png`.
- **ARMv7:** the `value:` pointer is `0x1005FC`, an address in `__DATA,__objc_selrefs` resolving to selector `requestProductData:`. It is not a CFString object. Do not assign it the V6 fallback's meaning.

The source `Save.strings` resource contains exactly keys `0`–`4`; it has no key `gameover_handicap_button.png`. Therefore the native helper's requested key does not match the confirmed source entry `4 = Items acquired: [num]`. The missing-key fallback arguments differ by architecture as above.

**Evidence boundary:** the helper's receiver, selector, key, `value:` and `table:` arguments are proven statically from ARMv6/ARMv7 instructions and exact CFString/section identities. No live Foundation lookup was executed. Do not claim that V6 necessarily returned the filename or that V7 completed the lookup successfully; the runtime handling of the V7 non-CFString fallback is unobserved.

## Confirmed caller-side [num] replacement and rendered texture

Despite the malformed helper key construction, `Scene::Save::updateItemCount()` separately contains a normal numeric formatting/replacement sequence after `Text::getSaveText(4)` returns.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `updateItemCount()` entry | `0xC1DBC` | `0xC38DC` |
| `NSString stringWithFormat:` send | `0xC1EA8` | `0xC39C8` |
| `%d` format CFString | `0x101F9C` | `0x103F9C` |
| `stringWithFormat:` selector ref | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` send | `0xC1EBC` | `0xC39DC` |
| replacement selector ref | `0x1005DC` | `0x1025DC` |
| exact `[num]` search-token CFString | `0x101FAC` | `0x103FAC` |
| `ipl::Texture::createText` | `0xC1EDC` | `0xC39FC` |
| destination texture | `Save+0x184` | `Save+0x184` |
| texture dimensions | `16 × 2` | `16 × 2` |

The count built in r4 by scanning the five selected StorySlot entries is passed as the variadic integer to `NSString stringWithFormat:@"%d"`. The resulting decimal NSString is then supplied as the `withString:` value; exact token `[num]` is the `of:` search argument. The helper-returned NSString is the replacement receiver. This proves the caller-side macro sequence without proving that the receiver contained the expected localized `Items acquired: [num]` template.

### Draw consumer

`Scene::Save::drawItemCount()` checks that the current save slot is valid, binds the texture at `Save+0x184`, sets its filter, and calls `ipl::Texture::draw(float,float)`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `drawItemCount()` entry | `0xC334C` | `0xC4E68` |
| `Texture::bind()` on `Save+0x184` | `0xC3374` | `0xC4E8C` |
| `Texture::filter(0x2601)` | `0xC337C` | `0xC4E98` |
| `Texture::draw(float,float)` | `0xC3394` | `0xC4EB0` |
| `Save::draw()` call to `drawItemCount()` | `0xC358C` | `0xC50AC` |

Thus the native code's static pipeline is `Save::updateItemCount` → `Text::getSaveText(4)` → caller-side `%d` formatting and `[num]` replacement → texture `Save+0x184` → `Save::drawItemCount()`. The expected key-4 source template is not the key that the helper actually requests, and the V7 fallback pointer is not a CFString. No successful user-visible rendering is claimed.

## Complete direct Text::getSaveText caller census — ARMv6 / ARMv7

A complete direct-BL search of both retained __TEXT,__text sections finds seven callsites per architecture. The input integer is constant or branch-preserved at each call as shown:

| Caller method | ARMv7 entry / call | Input | ARMv6 entry / call | Input | Immediate output sink |
|---|---:|---:|---:|---:|---|
| `Scene::Result::showIsSaveText()` | `0x505EC / 0x50628` | `0` | `0x51924 / 0x51960` | `0` | `MessageWindow::show(NSString*)` |
| `Scene::Result::updateReplaceItemScene()` | `0x52210 / 0x52268` | `0` | `0x53574 / 0x535CC` | `0` | `MessageWindow::show(NSString*)` |
| `Scene::Save::updateItemCount()` | `0xC1DBC / 0xC1E78` | `4` | `0xC38DC / 0xC3998` | `4` | `ipl::Texture::createText` → `Save+0x184` |
| `Scene::Save::updateMessageWindow()` | `0xC2D14 / 0xC2DAC` | `3` | `0xC4830 / 0xC48C8` | `3` | `MessageWindow::show(NSString*)` |
| `Scene::Save::touchEnd(CGPoint,CGPoint,int)` | `0xC3028 / 0xC3138` | `2` | `0xC4B44 / 0xC4C54` | `2` | `MessageWindow::show(NSString*)` |
| `Scene::Save::touchEnd(CGPoint,CGPoint,int)` | `0xC3028 / 0xC31D0` | `1` | `0xC4B44 / 0xC4CEC` | `1` | `MessageWindow::show(NSString*)` |
| `Scene::Save::touchEnd(CGPoint,CGPoint,int)` | `0xC3028 / 0xC3268` | `3` | `0xC4B44 / 0xC4D84` | `3` | `MessageWindow::show(NSString*)` |

### Source-key join

The original five-entry Save.strings resource maps the call inputs to:

| Integer passed to `getSaveText` | Source key | Exact source value |
|---:|---:|---|
| `0` | `0` | `Save data so far?` |
| `1` | `1` | `Overwrite this saved data?` |
| `2` | `2` | `Continue without saving?` |
| `3` | `3` | `Proceed to the next stage?` |
| `4` | `4` | `Items acquired: [num]` |

Thus every source key 0–4 has at least one direct caller in the supplied executable; keys 0 and 3 each have two. This does not make the source lookup successful: all seven callers share the same Text::getSaveText formatter described above, which builds the missing key gameover_handicap_button.png instead of converting the argument to decimal. V6 then supplies the filename fallback; V7 supplies the non-CFString selector-reference pointer. Do not equate caller presence with correct localized output.

**Census boundary:** this is a complete direct-BL inventory within the two supplied ARM text sections. It excludes hypothetical indirect/external calls and makes no live UI or Foundation-runtime claim.

## Caller-specific control-flow for Save helper keys 0–3 — paired ARM slices

All predicates below were checked against both full ARM text sections. Register offsets and field values are recorded as raw object state; no semantics are invented for the opaque flags.

### Key 2 — separate Save button / no-active-message branch

`Scene::Save::touchEnd(CGPoint,CGPoint,int)` enters the new-button path only when `Save+0x04 == -1`; otherwise it forwards the touch to `MessageWindow::touchEnd()` and returns. The new-button path tests the `Control::Button` at `Save+0x334` with `isDown()` and then `inRange(point)`. When both are true it checks `Save+0x374`:

- If `Save+0x374 == 0`, it writes `Save+0x04 = 0`, requests `Text::getSaveText(2)` (V7 `0xC3138`, V6 `0xC4C54`), and sends the returned pointer to the common `MessageWindow::show()` sink (V7 `0xC3274`, V6 `0xC4D90`).
- If `Save+0x374 != 0`, it sets byte `Save+0x381 = 1` and does not request key 2.

This describes the button/hit-test/flag predicates, not a live input event or a successful displayed prompt.

### Key 1 — selected slot, available-slot branch

In the slot-selection path, `getSlotNo(point)` must return a nonnegative index equal to the selected index stored at `Save+0x36C`. The caller then invokes `Save::isAvaiableSlot(index)`:

- If it returns nonzero and `Save+0x374 == 0`, the code sets `Save+0x04 = 1`, requests `Text::getSaveText(1)` (V7 `0xC31D0`, V6 `0xC4CEC`), and sends the result to the common `MessageWindow::show()` sink.
- If it returns nonzero but `Save+0x374 != 0`, the code invokes `Save::load()` and sets byte `Save+0x380 = 1`; it does not request key 1.

If `getSlotNo()` is negative or differs from `Save+0x36C`, execution takes the other slot-selection branch, writes the selected index and refreshes stage/item/count textures; it does not request keys 1, 2, or 3 at that point.

### Key 3 — unavailable-slot branch and confirmed-save continuation

There are two distinct direct key-3 callers:

1. In `Save::touchEnd()`, after `getSlotNo()` returns a nonnegative index equal to `Save+0x36C`, `Save::isAvaiableSlot(index)` returns zero, and `Save+0x374 == 0`, the method calls `Save::save()`, refreshes stage/item/count textures, sets `Save+0x04 = 2`, requests `Text::getSaveText(3)` (V7 `0xC3268`, V6 `0xC4D84`), then sends it through the common MessageWindow sink.
2. In `Save::updateMessageWindow()`, `Save::update()` first dispatches to it only when `Save+0x04 != -1`. The method calls `MessageWindow::update()`, then requires byte `Save+0xD0 == 0`, state `Save+0x04 == 1`, and `Save+0xDC == 1`. It then sets `Save+0x04 = -1`, calls `Save::save()`, refreshes stage/item/count textures, sets `Save+0x04 = 2`, requests key 3 (V7 `0xC2DAC`, V6 `0xC48C8`), and sends the result to `MessageWindow::show()`.

The fields `Save+0xD0`, `Save+0xDC`, and `Save+0x374` are retained as observed byte/word predicates; their broader semantic meaning is not assigned here.

### Key 0 — Result save prompt and replacement-item completion

`Text::getSaveText(0)` has two direct callers:

- `Result::showIsSaveText()` checks byte `Result+0xC94`. If it is zero, it requests key 0 (V7 `0x50628`, V6 `0x51960`) and sends the returned string to the Result-owned `MessageWindow` at `Result+0x64`. If `Result+0xC94 != 0`, it plays the sound effect and calls `FullItemMessage::show()` instead; key 0 is not requested.
- `Result::updateReplaceItemScene()` is dispatched from `Result::update()` when byte `Result+0x08 != 0`. After `ReplaceItem::update()`, it requires byte `Result+0x740 != 0`; it clears byte `Result+0x08`, then requires byte `Result+0x741 == 0`. That branch calls `Game::replaceItem()`, then `Game::createSaveData()`, writes `Result+0xC94 = 0`, requests key 0 (V7 `0x52268`, V6 `0x535CC`), and sends the result to the Result-owned MessageWindow. If `Result+0x740 == 0` or `Result+0x741 != 0`, no key-0 lookup occurs.

`Result::showIsSaveText()` is reached from three Result control paths: `updateTextWindow()` after `TextWindow::update()` reports completion (`Result+0x60 != 0`) when `Result+0xC98` is subtype 2 or 3 (V7 call `0x54030`, V6 `0x553C8`); `Result::touchEnd()` through its branch requiring `Game+0xA7E4 == 0` and `Game+0xA7E0 <= 8` (V7 tail branch `0x53E08`, V6 `0x55190`); and `Result::endAddFreeMode()` when `Game+0xA7E4 == 0` (V7 `0x53EB8`, V6 `0x55248`). These are static call conditions, not claims about which branch a user actually experienced.

### Shared output sinks and evidence boundary

The key 1/2/3 `Save::touchEnd()` and `Save::updateMessageWindow()` strings all converge on `MessageWindow::show()` (V7 `0xC3274`, V6 `0xC4D90`). Result key-0 calls use the Result-owned MessageWindow at `Result+0x64`. All seven direct calls still pass through the previously documented malformed `Text::getSaveText(int)` helper; therefore caller guards do not prove a successful localized lookup or visible prompt. The helper pointer/fallback discrepancy and key-4 count/texture path are documented above and are not repeated here.