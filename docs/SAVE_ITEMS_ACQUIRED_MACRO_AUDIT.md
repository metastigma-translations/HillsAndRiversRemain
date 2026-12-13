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

This source inventory is the first checkpoint only; the paired native caller and its argument flow are established in the subsequent sections.

## Next bounded native question

In ARMv6 and ARMv7, find the actual lookup for key `4` from the `Save` localization table; then trace the source of the integer passed to the `[num]` replacement and the final text/texture consumer. Keep this distinct from the already-documented `suspendSave/suspendLoad` serialization of STATE_DATA and Script vectors: those are persistence payload paths, not evidence that the `Save.strings` confirmation/count text is consumed.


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

**Confirmed at this checkpoint:** Save UI method → `Text::getSaveText(4)`; five-slot occupied-entry count as the numeric input; output texture sink. The concrete `localizedStringForKey:value:table:` arguments inside `Text::getSaveText`, the selector identities for the two intervening Objective-C sends, exact `[num]` replacement argument order, and any downstream draw consumer remain the next analysis step. Do not infer the result merely from the helper's name.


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