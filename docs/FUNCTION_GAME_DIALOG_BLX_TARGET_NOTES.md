# Scene::Game dialogTouchBegin / dialogTouchEnd — all selector-specific vtable targets

Date: 2026-12-15

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The original universal Mach-O was re-extracted from the project archive; its SHA-256 matches the retained binary identity above. The paired STABS catalogue was checked against every target address listed here.
- The six receiver classes and all twelve per-slice raw slot words were independently checked in both ARMv6 and ARMv7. Words were read directly from the matching slice's `__DATA,__const`, as little-endian 32-bit values; each target address equals an exact STABS function start.

## 1. Selector dispatch and corrected receiver order

Both functions read the raw selector from `Game+0xA87C`, subtract 3, and dispatch table entries for selectors 3 through 9. Both use the same receiver map; selectors outside that range return without reaching the virtual call.

| Raw selector | Effective receiver | Concrete class |
|---:|---|---|
| 3 | `Game+0xE90` then `+0x0C` = `Game+0xE9C` | `Scene::ItemGet` |
| 4 | `Game+0x11C0` then `+0x28` = `Game+0x11E8` | `Scene::FullItemMessage` |
| 5 | `Game+0x1200` then `+0x3C` = `Game+0x123C` | `Scene::ReplaceItem` |
| 6 | `Game+0xDB0` then `+0x04` = `Game+0xDB4` | `Scene::EventMessageWindow` |
| 7 | `Game+0xBC0` then `+0x0C` = `Game+0xBCC` | `Scene::EventText` |
| 8 or 9 | `Game+0x4100` then `+0x88` = `Game+0x4188` | `Scene::TextWindow` |

**Correction to the previous receiver map:** selectors 4–7 had their class labels rotated. The constructor callsites in `Scene::Game::Game()` and the branch arithmetic prove the ordering above. In particular, EventText's effective object offset is `+0xBCC`, not `+0xBC4`; the constructor computes `+0xBC0` and then adds `+0x0C`. The old labels must not be used.

### 1.1 Paired begin selector PCs

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Function entry | 0xF530 | 0xEBAC |
| Load selector `Game+0xA87C` | 0xF550 | 0xEBC4 |
| Subtract 3 | 0xF554 | 0xEBD0 |
| Compare with 6 | 0xF558 | 0xEBD4 |
| Indexed branch dispatch | 0xF55C | 0xEBD8 |
| First branch-table entry | 0xF564 | 0xEBE0 |
| Common receiver vptr load | 0xF5C8 | 0xEC44 |
| Common slot `+0x14` load | 0xF5D4 | 0xEC50 |
| `BLX` | 0xF5D8 | 0xEC54 |
| Out-of-range return branch | 0xF560 | 0xEBDC |
| Method return path | 0xF5DC | 0xEC58 |

Begin branch-table destinations:

| Selector | ARMv6 branch target | ARMv7 branch target |
|---:|---:|---:|
| 3 | 0xF580 | 0xEBFC |
| 4 | 0xF5A0 | 0xEC1C |
| 5 | 0xF5AC | 0xEC28 |
| 6 | 0xF588 | 0xEC04 |
| 7 | 0xF594 | 0xEC10 |
| 8 or 9 | 0xF5B8 | 0xEC34 |

### 1.2 Paired end selector PCs

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Function entry | 0xF680 | 0xECF4 |
| Load selector `Game+0xA87C` | 0xF6A0 | 0xED0C |
| Subtract 3 | 0xF6A4 | 0xED18 |
| Compare with 6 | 0xF6A8 | 0xED1C |
| Indexed branch dispatch | 0xF6AC | 0xED20 |
| First branch-table entry | 0xF6B4 | 0xED28 |
| Common receiver vptr load | 0xF718 | 0xED8C |
| Common slot `+0x1C` load | 0xF724 | 0xED98 |
| `BLX` | 0xF728 | 0xED9C |
| Out-of-range return branch | 0xF6B0 | 0xED24 |
| Method return path | 0xF72C | 0xEDA0 |

End branch-table destinations:

| Selector | ARMv6 branch target | ARMv7 branch target |
|---:|---:|---:|
| 3 | 0xF6D0 | 0xED44 |
| 4 | 0xF6F0 | 0xED64 |
| 5 | 0xF6FC | 0xED70 |
| 6 | 0xF6D8 | 0xED4C |
| 7 | 0xF6E4 | 0xED58 |
| 8 or 9 | 0xF708 | 0xED7C |

The two branch tables independently encode the same receiver mapping. They do not use a fixed universal receiver.

## 2. Game constructor provenance and installed vptrs

The receiver addresses below are derived from the actual `Scene::Game::Game()` constructor arguments. The listed child constructor C2 entry and the parent constructor's BL-to-C1 thunk are recorded separately. Each stored vptr is the Itanium ABI address point, eight bytes after its `__ZTV` symbol.

| Selector | Receiver class / Game offset | Game-constructor C1 callsite V6 / V7 | Child C1 thunk V6 / V7 | Child C2 entry V6 / V7 | vptr store V6 / V7 | `__ZTV` V6 / V7 | Installed vptr V6 / V7 |
|---:|---|---|---|---|---|---|---|
| 3 | ItemGet / +0xE90 then +0x0C = +0xE9C | 0x335E0 / 0x32510 | 0x99530 / 0x97B74 | 0x99410 / 0x97A54 | 0x99480 / 0x97AC4 | 0x10620C / 0x10420C | 0x106214 / 0x104214 |
| 4 | FullItemMessage / +0x11C0 then +0x28 = +0x11E8 | 0x33644 / 0x32574 | 0xCE130 / 0xCC52C | 0xCE058 / 0xCC454 | 0xCE0C8 / 0xCC4C4 | 0x106860 / 0x104860 | 0x106868 / 0x104868 |
| 5 | ReplaceItem / +0x1200 then +0x3C = +0x123C | 0x33664 / 0x32594 | 0xCF0A0 / 0xCD484 | 0xCEEC4 / 0xCD2A8 | 0xCEF38 / 0xCD31C | 0x1068B4 / 0x1048B4 | 0x1068BC / 0x1048BC |
| 6 | EventMessageWindow / +0xDB0 then +0x04 = +0xDB4 | 0x335C0 / 0x324F0 | 0xDB8B8 / 0xD9B44 | 0xDB7E4 / 0xD9A70 | 0xDB854 / 0xD9AE0 | 0x106BA8 / 0x104BA8 | 0x106BB0 / 0x104BB0 |
| 7 | EventText / +0xBC0 then +0x0C = +0xBCC | 0x335A0 / 0x324D0 | 0x85A7C / 0x84174 | 0x85810 / 0x83F08 | 0x8588C / 0x83FA8 | 0x105EA8 / 0x103EA8 | 0x105EB0 / 0x103EB0 |
| 8 or 9 | TextWindow / +0x4100 then +0x88 = +0x4188 | 0x3378C / 0x326BC | 0xDD8FC / 0xDBB6C | 0xDD818 / 0xDBA88 | 0xDD888 / 0xDBAF8 | 0x106BFC / 0x104BFC | 0x106C04 / 0x104C04 |

The two-step address calculations are important: selector 3's ItemGet and selector 7's EventText are not located at the first immediate offset alone. In particular, EventText's constructor receives `Game+0xBCC`; its intermediate `+0xBC0` expression is followed by `+0x0C`.

## 3. Raw begin slot +0x14 words and exact targets

The selected object's vptr is loaded at the common dispatch block. Begin reads vptr+0x14 and invokes the word via `BLX`.

| Selector | Receiver class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact STABS target |
|---:|---|---|---|---|---|
| 3 | ItemGet | 0x106228 / 0x104228 | `84 92 09 00` / `CC 78 09 00` | 0x99284 / 0x978CC | `Scene::ItemGet::touchBegin(CGPoint, CGPoint, int)` |
| 4 | FullItemMessage | 0x10687C / 0x10487C | `D0 DD 0C 00` / `D0 C1 0C 00` | 0xCDDD0 / 0xCC1D0 | `Scene::FullItemMessage::touchBegin(CGPoint, CGPoint, int)` |
| 5 | ReplaceItem | 0x1068D0 / 0x1048D0 | `8C E6 0C 00` / `80 CA 0C 00` | 0xCE68C / 0xCCA80 | `Scene::ReplaceItem::touchBegin(CGPoint, CGPoint, int)` |
| 6 | EventMessageWindow | 0x106BC4 / 0x104BC4 | `70 B7 0D 00` / `FC 99 0D 00` | 0xDB770 / 0xD99FC | `Scene::EventMessageWindow::touchBegin(CGPoint, CGPoint, int)` |
| 7 | EventText | 0x105EC4 / 0x103EC4 | `48 64 08 00` / `3C 4B 08 00` | 0x86448 / 0x84B3C | `Scene::EventText::touchBegin(CGPoint, CGPoint, int)` |
| 8 or 9 | TextWindow | 0x106C18 / 0x104C18 | `DC D1 0D 00` / `48 B4 0D 00` | 0xDD1DC / 0xDB448 | `Scene::TextWindow::touchBegin(CGPoint, CGPoint, int)` |

## 4. Raw end slot +0x1C words and exact targets

End independently reads vptr+0x1C. No begin slot or sibling class is used as a substitute.

| Selector | Receiver class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact STABS target |
|---:|---|---|---|---|---|
| 3 | ItemGet | 0x106230 / 0x104230 | `34 95 09 00` / `78 7B 09 00` | 0x99534 / 0x97B78 | `Scene::ItemGet::touchEnd(CGPoint, CGPoint, int)` |
| 4 | FullItemMessage | 0x106884 / 0x104884 | `00 DE 0C 00` / `00 C2 0C 00` | 0xCDE00 / 0xCC200 | `Scene::FullItemMessage::touchEnd(CGPoint, CGPoint, int)` |
| 5 | ReplaceItem | 0x1068D8 / 0x1048D8 | `00 FC 0C 00` / `E4 DF 0C 00` | 0xCFC00 / 0xCDFE4 | `Scene::ReplaceItem::touchEnd(CGPoint, CGPoint, int)` |
| 6 | EventMessageWindow | 0x106BCC / 0x104BCC | `20 B7 0D 00` / `AC 99 0D 00` | 0xDB720 / 0xD99AC | `Scene::EventMessageWindow::touchEnd(CGPoint, CGPoint, int)` |
| 7 | EventText | 0x105ECC / 0x103ECC | `10 65 08 00` / `04 4C 08 00` | 0x86510 / 0x84C04 | `Scene::EventText::touchEnd(CGPoint, CGPoint, int)` |
| 8 or 9 | TextWindow | 0x106C20 / 0x104C20 | `0C D2 0D 00` / `78 B4 0D 00` | 0xDD20C / 0xDB478 | `Scene::TextWindow::touchEnd(CGPoint, CGPoint, int)` |

All twelve target addresses in each architecture slice match an exact STABS N_FUN function entry. These are twelve raw words per architecture, twenty-four reads total across ARMv6/ARMv7.

## 5. Result and boundary

- Both BLX sites now have exact receivers and raw begin/end targets for all six selector branches.
- The actual selector order is 3 ItemGet, 4 FullItemMessage, 5 ReplaceItem, 6 EventMessageWindow, 7 EventText, 8/9 TextWindow.
- EventText's object is at Game+0xBCC; Game+0xBC0 is only the intermediate constructor/branch expression.
- Selectors outside 3..9 branch to the method return and do not reach the common vptr load or BLX.
- Selector 8/9 uses Game+0x4188 only; this receiver is not universal.
- This closes the last branch-specific raw targets in the 19-site vtable-based BLX census. It does not change the separate 65/65 BLX-register instruction-classification count.
- Static binary evidence only; no live dialog touch event is claimed.

## 6. Reproduction

The original archive and universal Mach-O were materialized from the project Library. The Mach-O hash matched the retained source manifest. The two architecture slices were disassembled with LLVM objdump. For each target slot, the effective slot address was computed from the constructor-established vptr plus +0x14/+0x1C; the four raw bytes were read directly from the relevant `__DATA,__const` section as a little-endian 32-bit word. Each decoded address was matched to the `address_hex` of an exact function entry in `FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz`. Game C2 constructor branch arithmetic and child C1/C2 STABS entries establish the receiver offsets and installed vptrs.
