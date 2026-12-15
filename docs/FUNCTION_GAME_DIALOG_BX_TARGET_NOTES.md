# Game dialog touch BX branch targets — ARMv6 / ARMv7

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## 1. Paired selector dispatch

Both methods read the same selector field, Game +0xA87C, subtract 3, and dispatch table entries for selectors 3..9. The selected receiver pointer is then dereferenced for its vptr; the final operation is a vtable slot load and BX.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| dialogTouchMove entry | 0xF5F0 | 0xEC68 |
| dialogTouchMove selector load | 0xF5F4 | 0xEC6C |
| selector field offset | +0xA87C (literal at 0xF67C) | +0xA87C (MOVW at 0xEC68) |
| dialogTouchMove vptr / slot / BX | 0xF66C / 0xF670 / 0xF674 | 0xECE4 / 0xECE8 / 0xECEC |
| dialogTouchCancel entry | 0xF740 | 0xEDB0 |
| dialogTouchCancel selector load | 0xF744 | 0xEDB4 |
| selector field offset | +0xA87C (literal at 0xF7CC) | +0xA87C (MOVW at 0xEDB0) |
| dialogTouchCancel vptr / slot / BX | 0xF7BC / 0xF7C0 / 0xF7C4 | 0xEE2C / 0xEE30 / 0xEE34 |

The move method loads vptr slot +0x18. The cancel method loads vptr slot +0x20. A null receiver branches to BX LR before dereferencing.

## 2. Six constructor-backed receiver branches

For selectors 3, 4, 5, 6, 7, and 8/9, the branch-computed Game-relative receiver resolves to a constructor-backed object in Game::Game(). The corrected selector map is: 3 ItemGet, 4 FullItemMessage, 5 ReplaceItem, 6 EventMessageWindow, 7 EventText, 8/9 TextWindow. EventText's effective receiver is Game+0xBCC (intermediate +0xBC0 then +0x0C), not Game+0xBC4. The constructors set the concrete class vptr (vtable symbol +8). The raw vtable slots below were read directly from the original Mach-O __DATA,__const and each target address matches the retained STABS function catalogue.

| Selector | Game field | Concrete receiver | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Vtable symbol V6 / V7 | vptr V6 / V7 |
|---:|---:|---|---|---|---|---|
| 3 | +0xE90 then +0x0C (= +0xE9C) | Scene::ItemGet | 0x335E0 / 0x32510 | 0x99480 / 0x97AC4 | 0x10620C / 0x10420C | 0x106214 / 0x104214 |
| 4 | +0x11C0 then +0x28 (= +0x11E8) | Scene::FullItemMessage | 0x33644 / 0x32574 | 0xCE0C8 / 0xCC4C4 | 0x106860 / 0x104860 | 0x106868 / 0x104868 |
| 5 | +0x1200 then +0x3C (= +0x123C) | Scene::ReplaceItem | 0x33664 / 0x32594 | 0xCEF38 / 0xCD31C | 0x1068B4 / 0x1048B4 | 0x1068BC / 0x1048BC |
| 6 | +0xDB0 then +0x04 (= +0xDB4) | Scene::EventMessageWindow | 0x335C0 / 0x324F0 | 0xDB854 / 0xD9AE0 | 0x106BA8 / 0x104BA8 | 0x106BB0 / 0x104BB0 |
| 7 | +0xBC0 then +0x0C (= +0xBCC) | Scene::EventText | 0x335A0 / 0x324D0 | 0x8588C / 0x83FA8 | 0x105EA8 / 0x103EA8 | 0x105EB0 / 0x103EB0 |
| 8 or 9 | +0x4188 | Scene::TextWindow | 0x3378C / 0x326BC | 0xDD888 / 0xDBAF8 | 0x106BFC / 0x104BFC | 0x106C04 / 0x104C04 |

### 2.1 dialogTouchMove — slot +0x18

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---:|---|---|---|---|
| 3 | ItemGet | 0x10622C / 0x10422C | 0x99294 / 0x978DC | Scene::ItemGet::touchMove(...) |
| 4 | FullItemMessage | 0x106880 / 0x104880 | 0xCDDE0 / 0xCC1E0 | Scene::FullItemMessage::touchMove(...) |
| 5 | ReplaceItem | 0x1068D4 / 0x1048D4 | 0xCEE04 / 0xCD1E8 | Scene::ReplaceItem::touchMove(...) |
| 6 | EventMessageWindow | 0x106BC8 / 0x104BC8 | 0xDB75C / 0xD99E8 | Scene::EventMessageWindow::touchMove(...) |
| 7 | EventText | 0x105EC8 / 0x103EC8 | 0x8635C / 0x84A50 | Scene::EventText::touchMove(...) |
| 8 or 9 | TextWindow | 0x106C1C / 0x104C1C | 0xDD1EC / 0xDB458 | Scene::TextWindow::touchMove(...) |

### 2.2 dialogTouchCancel — slot +0x20

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---:|---|---|---|---|
| 3 | ItemGet | 0x106234 / 0x104234 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 4 | FullItemMessage | 0x106888 / 0x104888 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 5 | ReplaceItem | 0x1068DC / 0x1048DC | 0xCE66C / 0xCCA60 | Scene::ReplaceItem::touchCancel() |
| 6 | EventMessageWindow | 0x106BD0 / 0x104BD0 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 7 | EventText | 0x105ED0 / 0x103ED0 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 8 or 9 | TextWindow | 0x106C24 / 0x104C24 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |

The four repeated Base::touchCancel slot values are genuine inherited entries in each concrete vtable; they are not inferred from the class name. ReplaceItem has its own override in slot +0x20.

## 3. Selector 3 receiver resolved: intermediate +0xE90 then +0x0C

Selector 3 does not dereference Game+0xE90 directly. In each of the four dialog touch callbacks, the branch first adds 0xE90 to the Game base, then performs a second ADD of 0x0C before loading the receiver's vptr. The final receiver is therefore exactly **Game+0xE9C**, the embedded ItemGet object constructed by Game::Game().

| Callback | ARMv6: ADD +0xE90 / ADD +0x0C / vptr load / slot load / dispatch | ARMv7: ADD +0xE90 / ADD +0x0C / vptr load / slot load / dispatch | Slot |
|---|---|---|---:|
| dialogTouchBegin | 0xF580 / 0xF598 / 0xF5C8 / 0xF5D4 / 0xF5D8 | 0xEBFC / 0xEC14 / 0xEC44 / 0xEC50 / 0xEC54 | +0x14 |
| dialogTouchMove | 0xF624 / 0xF63C / 0xF66C / 0xF670 / 0xF674 | 0xEC9C / 0xECB4 / 0xECE4 / 0xECE8 / 0xECEC | +0x18 |
| dialogTouchEnd | 0xF6D0 / 0xF6E8 / 0xF718 / 0xF724 / 0xF728 | 0xED44 / 0xED5C / 0xED8C / 0xED98 / 0xED9C | +0x1C |
| dialogTouchCancel | 0xF774 / 0xF78C / 0xF7BC / 0xF7C0 / 0xF7C4 | 0xEDE4 / 0xEDFC / 0xEE2C / 0xEE30 / 0xEE34 | +0x20 |

The next instruction after the second ADD reads the vptr at [Game+0xE9C]. Game::Game() passes precisely this address as this to Scene::ItemGet::ItemGet() (V6 call 0x335E0; V7 0x32510), and the ItemGet constructor stores its vptr at V6 0x99480 / V7 0x97AC4. The ItemGet constructor-established vptr identity is therefore proven, not inferred from the matching slot layout.

## Result and boundary

All six selector branches (3, 4, 5, 6, 7 and 8/9) are now constructor-backed. Selector 3 resolves through the intermediate Game+0xE90 plus 0x0C adjustment to the embedded Scene::ItemGet at Game+0xE9C. Both Game dialog BX instruction sites therefore have concrete vtable targets for every selector branch in the retained binary.


## Selector-3 receiver: the +0xE90 intermediate resolves to ItemGet at +0xE9C

The four selector-3 callback paths all use the same two-step address calculation:

1. ADD receiver, Game, #3728 forms the intermediate address Game+0xE90.
2. ADD receiver, receiver, #12 advances to Game+0xE9C.
3. The next LDR [receiver] loads the ItemGet vptr stored there by Scene::ItemGet::ItemGet().

Thus +0xE90 is an intermediate offset in the address expression, not a standalone receiver or pointer field.

The raw vtable words at the actual ItemGet vptr were independently read from the original Mach-O and matched to exact STABS function entries:

| Slot | Effective address V6 / V7 | Raw target V6 / V7 | STABS target V6 / V7 |
|---:|---|---|---|
| +0x14 | 0x106228 / 0x104228 | 0x99284 / 0x978CC | Scene::ItemGet::touchBegin(CGPoint,CGPoint,int) |
| +0x18 | 0x10622C / 0x10422C | 0x99294 / 0x978DC | Scene::ItemGet::touchMove(...) |
| +0x1C | 0x106230 / 0x104230 | 0x99534 / 0x97B78 | Scene::ItemGet::touchEnd(...) |
| +0x20 | 0x106234 / 0x104234 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |

## Explicit +0xE90 intermediate-offset census

A paired full-disassembly search finds exactly **12 ADD instructions per slice** with immediate 3728 (0xE90). These are intermediate address calculations, not dereferences or stores of a standalone Game+0xE90 field. All 12 sites subsequently add 0x0C, producing the effective embedded ItemGet address **Game+0xE9C**.

| Role | ARMv6 ADD +0xE90 | ARMv7 ADD +0xE90 | Follow-on use |
|---|---|---|---|
| Game dialog touch callbacks (four) | 0xF580, 0xF624, 0xF6D0, 0xF774 | 0xEBFC, 0xEC9C, 0xED44, 0xEDE4 | Each adds +0x0C before vptr load; slots +0x14/+0x18/+0x1C/+0x20 |
| ItemDrop | 0x163C4 | 0x158CC | Adds +0x0C, calls ItemGet::show() |
| Game::drawDialog | 0x17B6C | 0x16FD0 | Adds +0x0C, calls ItemGet::draw() |
| Game::updateDialog | 0x1829C | 0x176CC | Adds +0x0C, calls ItemGet::update() |
| Game constructor | 0x335D0 | 0x32500 | Adds +0x0C, calls ItemGet::ItemGet() |
| Game destructor normal / exceptional paths | 0x33370, 0x3338C, 0x35A3C, 0x35A58 | 0x322A0, 0x322BC, 0x34950, 0x3496C | Adds +0x0C, calls ItemGet::~ItemGet() |

The constructor stores the ItemGet vptr at the effective address Game+0xE9C. Consequently, the four dialog-touch sites and the eight constructor/member/destructor sites all refer to the same embedded ItemGet subobject address. There is no separate E90 receiver field and no outstanding search for an E90 alias/bulk writer.

## ItemGet vtable identity — resolved

The ItemGet object is constructed at the final address Game+0xE9C. Its constructor writes the vptr there (V6 0x99480; V7 0x97AC4). The four vtable slots +0x14/+0x18/+0x1C/+0x20 contain the begin/move/end/Base-cancel targets listed above. The selector-3 callback code computes the same final address by adding +0xE90 and then +0x0C before dereferencing the vptr. This closes the receiver identity and resolves selector 3 as Scene::ItemGet in both architecture slices.

Static ARMv6/ARMv7 code and data evidence; no live touch session is claimed.


## BLX vtable targets: dialogTouchBegin / dialogTouchEnd, selector 3

The BLX-register dispatch sites in the paired vtable census use the same selector-3 receiver calculation proven above: intermediate `Game+0xE90`, then `+0x0C`, giving the constructor-backed `Scene::ItemGet` object at `Game+0xE9C`.

| Callback | ARMv6 slot load / BLX | ARMv7 slot load / BLX | Vtable slot | Effective slot V6 / V7 | Raw target V6 / V7 | Resolved STABS target |
|---|---|---|---:|---|---|---|
| `dialogTouchBegin` | `0xF5D4 / 0xF5D8` | `0xEC50 / 0xEC54` | +0x14 | `0x106228 / 0x104228` | `0x99284 / 0x978CC` | `Scene::ItemGet::touchBegin(CGPoint,CGPoint,int)` |
| `dialogTouchEnd` | `0xF724 / 0xF728` | `0xED98 / 0xED9C` | +0x1C | `0x106230 / 0x104230` | `0x99534 / 0x97B78` | `Scene::ItemGet::touchEnd(CGPoint,CGPoint,int)` |

These are exact selector-3 slot words. They do not imply that every other selector branch in the begin/end handlers has the same class or vtable; those target words remain selector-specific.


## BLX begin/end receiver selection — all selector branches

`dialogTouchBegin` and `dialogTouchEnd` use the same selector field `Game+0xA87C` and select their receiver per branch. The constructor-backed receiver/vptr map is:

| Selector | Effective Game-relative receiver | Concrete class | Vptr V6 / V7 |
|---|---|---|---|
| 3 | `Game+0xE90 + 0x0C = Game+0xE9C` | `Scene::ItemGet` | `0x106214 / 0x104214` |
| 4 | `Game+0x11E8` | `Scene::FullItemMessage` | `0x106868 / 0x104868` |
| 5 | `Game+0x123C` | `Scene::ReplaceItem` | `0x1068BC / 0x1048BC` |
| 6 | `Game+0xDB4` | `Scene::EventMessageWindow` | `0x106BB0 / 0x104BB0` |
| 7 | `Game+0xBCC` (intermediate `+0xBC0`, then `+0x0C`) | `Scene::EventText` | `0x105EB0 / 0x103EB0` |
| 8 or 9 | `Game+0x4188` | `Scene::TextWindow` | `0x106C04 / 0x104C04` |

**Receiver boundary:** `Game+0x4188` is the TextWindow receiver for selectors 8/9 only. It is not a universal or shared receiver for these handlers. The common selector field chooses among the six branch-specific receiver objects above.

The two BLX target words recovered in this note are selector-3-only: slot `+0x14` resolves to `ItemGet::touchBegin`, and slot `+0x1C` resolves to `ItemGet::touchEnd`. The branch receiver classes above are constructor-backed, but this note does not infer their begin/end slot contents from the ItemGet entries.


## Corrected selector routing for both Game dialog BX sites

A re-check of the original Game C2 constructor and both paired branch tables found that the earlier selector labels 4–7 were rotated. The constructor calls prove EventText at Game+0xBCC, EventMessageWindow at +0xDB4, FullItemMessage at +0x11E8 and ReplaceItem at +0x123C. The corrected selector order and the matching raw move/cancel targets are the tables in sections 2.1 and 2.2 above. This correction supersedes the earlier selector-to-class order in this file. The independently resolved begin/end +0x14/+0x1C slot words are in `docs/FUNCTION_GAME_DIALOG_BLX_TARGET_NOTES.md`.
