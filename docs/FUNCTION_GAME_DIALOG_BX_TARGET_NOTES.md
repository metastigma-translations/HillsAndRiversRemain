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

## 2. Five constructor-backed receiver branches

For selectors 4, 5, 6, 7, and 8/9, the branch-computed Game-relative receiver exactly matches the corresponding object address passed to its constructor in Game::Game(). The constructors set the concrete class vptr (vtable symbol +8). The raw vtable slots below were read directly from the original Mach-O __DATA,__const and each target address matches the retained STABS function catalogue.

| Selector | Game field | Concrete receiver | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Vtable symbol V6 / V7 | vptr V6 / V7 |
|---:|---:|---|---|---|---|---|
| 4 | +0xDB4 | Scene::EventMessageWindow | 0x335C0 / 0x324F0 | 0xDB854 / 0xD9AE0 | 0x106BA8 / 0x104BA8 | 0x106BB0 / 0x104BB0 |
| 5 | +0xBC4 | Scene::EventText | 0x335A0 / 0x324D0 | 0x8588C / 0x83FA8 | 0x105EA8 / 0x103EA8 | 0x105EB0 / 0x103EB0 |
| 6 | +0x11E8 | Scene::FullItemMessage | 0x33644 / 0x32574 | 0xCE0C8 / 0xCC4C4 | 0x106860 / 0x104860 | 0x106868 / 0x104868 |
| 7 | +0x123C | Scene::ReplaceItem | 0x33664 / 0x32594 | 0xCEF38 / 0xCD31C | 0x1068B4 / 0x1048B4 | 0x1068BC / 0x1048BC |
| 8 or 9 | +0x4188 | Scene::TextWindow | 0x3378C / 0x326BC | 0xDD888 / 0xDBAF8 | 0x106BFC / 0x104BFC | 0x106C04 / 0x104C04 |

### 2.1 dialogTouchMove — slot +0x18

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---:|---|---|---|---|
| 4 | EventMessageWindow | 0x106BC8 / 0x104BC8 | 0xDB75C / 0xD99E8 | Scene::EventMessageWindow::touchMove(...) |
| 5 | EventText | 0x105EC8 / 0x103EC8 | 0x8635C / 0x84A50 | Scene::EventText::touchMove(...) |
| 6 | FullItemMessage | 0x106880 / 0x104880 | 0xCDDE0 / 0xCC1E0 | Scene::FullItemMessage::touchMove(...) |
| 7 | ReplaceItem | 0x1068D4 / 0x1048D4 | 0xCEE04 / 0xCD1E8 | Scene::ReplaceItem::touchMove(...) |
| 8 or 9 | TextWindow | 0x106C1C / 0x104C1C | 0xDD1EC / 0xDB458 | Scene::TextWindow::touchMove(...) |

### 2.2 dialogTouchCancel — slot +0x20

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---:|---|---|---|---|
| 4 | EventMessageWindow | 0x106BD0 / 0x104BD0 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 5 | EventText | 0x105ED0 / 0x103ED0 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 6 | FullItemMessage | 0x106888 / 0x104888 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 7 | ReplaceItem | 0x1068DC / 0x1048DC | 0xCE66C / 0xCCA60 | Scene::ReplaceItem::touchCancel() |
| 8 or 9 | TextWindow | 0x106C24 / 0x104C24 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |

The four repeated Base::touchCancel slot values are genuine inherited entries in each concrete vtable; they are not inferred from the class name. ReplaceItem has its own override in slot +0x20.

## 3. Explicit unresolved selector-3 receiver

Selector 3 branches to Game +0xE90 in both dialog methods:

- ARMv6 dialogTouchMove 0xF624; dialogTouchCancel 0xF774.
- ARMv7 dialogTouchMove 0xEC9C; dialogTouchCancel 0xEDE4.

The Game constructor separately invokes Scene::ItemGet::ItemGet() at Game +0xE9C (V6 call 0x335E0; V7 call 0x32510). The selected receiver location +0xE90 and that constructor destination +0xE9C differ by 0x0C. The current evidence does not establish that the word at Game +0xE90 points to the ItemGet object at +0xE9C, nor prove another concrete receiver. Consequently selector 3 is left unresolved and no ItemGet vtable is assigned to it.

## Result and boundary

Five of six selector branches (4, 5, 6, 7 and 8/9) are constructor-backed and their slot +0x18 / +0x20 destinations are read directly from both original Mach-O vtable sets. Selector 3 remains an explicit unknown pending the writer/owner of Game +0xE90. This is static binary evidence, not an observed touch session. It partially resolves two of the 23 object-vtable BX instruction sites but does not reduce the count of wholly receiver-dependent BX sites until selector 3's branch is resolved.


## Selector-3 receiver: all four Game dialog touch callbacks share Game+0xE90

The same selector dispatch pattern is present in all four Game dialog touch callbacks. For selector 3 each passes the address `Game +0xE90` as the receiver, reads the object's first word as a vptr, then dispatches one touch slot:

| Callback | ARMv6 entry / slot load / dispatch | ARMv7 entry / slot load / dispatch | Vtable slot |
|---|---|---|---:|
| `dialogTouchBegin` | `0xF530 / 0xF5D4 / 0xF5D8` (BLX r9) | `0xEBAC / 0xEC50 / 0xEC54` (BLX r9) | +0x14 |
| `dialogTouchMove` | `0xF5F0 / 0xF670 / 0xF674` (BX r3) | `0xEC68 / 0xECE8 / 0xECEC` (BX r3) | +0x18 |
| `dialogTouchEnd` | `0xF680 / 0xF724 / 0xF728` (BLX r9) | `0xECF4 / 0xED98 / 0xED9C` (BLX r9) | +0x1C |
| `dialogTouchCancel` | `0xF740 / 0xF7C0 / 0xF7C4` (BX r3) | `0xEDB0 / 0xEE30 / 0xEE34` (BX r3) | +0x20 |

The two direct ItemGet operations elsewhere in Game use a different receiver address: `Game+0xE9C`. In paired code, `Game::Game()` passes `Game+0xE9C` to `Scene::ItemGet::ItemGet()` (V6 call `0x335E0`, V7 `0x32510`); `Game::drawDialog()`, `Game::updateDialog()`, and `Game::ItemDrop()` also add 0xC before calling `ItemGet::draw()`, `update()`, and `show()`. `Scene::ItemGet::ItemGet()` writes its own vptr at the supplied `this` (V6 `0x99480`, V7 `0x97AC4`).

This confirms two different address roles: the selector-3 touch receiver is `Game+0xE90`, while the directly invoked `ItemGet` member object is `Game+0xE9C`. It does **not** establish that the vptr stored at E90 is an ItemGet vtable or that E90 is an alias/base view of the E9C object. The selector-3 concrete vtable target remains open; matching slot offsets alone are not accepted as proof.

## Explicit Game+0xE90 reference census

A paired full-disassembly search for the native ARM immediate `ADD ..., #3728` (0xE90) finds exactly **12 sites per slice**. They divide into four selector-3 dialog-touch receiver uses and eight direct ItemGet member-object uses:

| Role | ARMv6 sites | ARMv7 sites | Receiver / operation |
|---|---|---|---|
| Dialog touch vtable receiver | 0xF580, 0xF624, 0xF6D0, 0xF774 | 0xEBFC, 0xEC9C, 0xED44, 0xEDE4 | `Game+0xE90`; reads vptr and calls slots +0x14/+0x18/+0x1C/+0x20 |
| ItemDrop | 0x163C4 | 0x158CC | adds +0xC, then calls `ItemGet::show()` with `this=Game+0xE9C` |
| Game::drawDialog | 0x17B6C | 0x16FD0 | adds +0xC, then calls `ItemGet::draw()` with `this=Game+0xE9C` |
| Game::updateDialog | 0x1829C | 0x176CC | adds +0xC, then calls `ItemGet::update()` with `this=Game+0xE9C` |
| Game constructor | 0x335D0 | 0x32500 | computes `Game+0xE90+0xC`, then calls `ItemGet::ItemGet()` |
| Game destructor normal / exceptional paths | 0x33370, 0x3338C, 0x35A3C, 0x35A58 | 0x322A0, 0x322BC, 0x34950, 0x3496C | each adds +0xC, then calls `ItemGet::~ItemGet()` at `Game+0xE9C` |

Within this complete direct-immediate xref set, **no instruction writes to the receiver storage at `Game+0xE90`**. The ItemGet constructor writes its vptr at its actual `this=Game+0xE9C` (V6 `0x99480`, V7 `0x97AC4`). This is a bounded negative result for the explicit +0xE90 xrefs only; it does not exclude a bulk copy, aliased base pointer, or helper-mediated write elsewhere in the program.

Consequently the next selector-3 investigation is restricted to finding the writer/owner of the vptr-bearing object at E90 through indirect aliases or bulk initialization. Do not equate it with the distinct ItemGet object at E9C.

## Candidate ItemGet vtable signature — confirmed slot data, receiver identity still open

The embedded `Scene::ItemGet` constructor independently establishes the following vptrs at the **ItemGet object** supplied as `this = Game+0xE9C`:

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| `Scene::ItemGet::ItemGet()` C2 entry | 0x99410 | 0x97A54 |
| C1 thunk | 0x99530 | 0x97B74 |
| vtable symbol | 0x10620C | 0x10420C |
| vtable address point / stored vptr | 0x106214 | 0x104214 |
| constructor vptr store | 0x99480 | 0x97AC4 |

Raw words in the original `__DATA,__const` vtable were independently read and matched to exact STABS function entries:

| Slot | Effective address V6 / V7 | Raw target V6 / V7 | STABS target V6 / V7 |
|---:|---|---|---|
| +0x14 | 0x106228 / 0x104228 | 0x99284 / 0x978CC | `Scene::ItemGet::touchBegin(CGPoint,CGPoint,int)` |
| +0x18 | 0x10622C / 0x10422C | 0x99294 / 0x978DC | `Scene::ItemGet::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |
| +0x1C | 0x106230 / 0x104230 | 0x99534 / 0x97B78 | `Scene::ItemGet::touchEnd(CGPoint,CGPoint,int)` |
| +0x20 | 0x106234 / 0x104234 | 0xDC0C / 0xD2D4 | `Scene::Base::touchCancel()` |

**The four ItemGet slots match the selector-3 Game dialog callback shape exactly**: begin/move/end/cancel use +0x14/+0x18/+0x1C/+0x20 in both ARM slices. This is a confirmed static *vtable-signature match*.

It is **not** proof that selector 3's object at `Game+0xE90` has the ItemGet vptr stored for the separate embedded member at `Game+0xE9C`. The current explicit xref census shows ItemGet construction and direct member operations use +0xE9C, while the four selector-3 callbacks dereference +0xE90. A pointer/base-subobject alias or another writer has not been demonstrated. Keep the concrete selector-3 BX destination unassigned until that receiver identity is proven.
