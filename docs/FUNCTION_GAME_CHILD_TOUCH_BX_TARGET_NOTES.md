# Game child touch BX receiver map — ARMv6 / ARMv7

Date: 2026-12-14

## Source identity and scan method

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.
- The paired instruction paths are from the complete ARMv6 and ARMv7 disassemblies; constructor and target symbols are cross-checked against the retained STABS N_FUN catalogue.
- Raw vtable slot words were read directly from the original Mach-O `__DATA,__const` section.

## 1. Common dispatch mechanics

Both callbacks read the same Game selector field, `Game +0xA844`, compare it with 22, and use an indexed branch table.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `childTouchMove(std::vector<std::pair<CGPoint,CGPoint>> const&)` entry | 0x14D80 | 0x142EC |
| Selector field load | 0x14D8C / 0x14D90 | 0x142F8 / 0x142FC |
| Compare selector with 22 | 0x14D94 | 0x14300 |
| Indexed branch instruction | 0x14D98 | 0x14304 |
| Branch-table first entry | 0x14DA0 | 0x1430C |
| Common vptr / slot / BX tail | 0x14EA4 / 0x14EAC / 0x14EB8 | 0x14410 / 0x14418 / 0x14424 |
| `childTouchCancel()` entry | 0x14554 | 0x13AF0 |
| Selector field load | 0x1455C / 0x14560 | 0x13AF8 / 0x13AFC |
| Compare selector with 22 | 0x14564 | 0x13B00 |
| Indexed branch instruction | 0x14568 | 0x13B04 |
| Branch-table first entry | 0x14570 | 0x13B0C |
| Common vptr / slot / BX tail | 0x14658 / 0x14660 / 0x14668 | 0x13BF4 / 0x13BFC / 0x13C04 |

The move callback loads vtable slot `+0x18`, preserves the vector argument in r1, and tail-transfers through BX. The cancel callback loads slot `+0x20` and tail-transfers through BX. Both share the receiver in r4 and put that receiver in r0 as `this`.

The move common block compares r4 with zero at V6 0x14E90 / V7 0x143FC. The cancel common block compares r4 at V6 0x14644 / V7 0x13BE0. A zero receiver enters an NSLog branch and then reaches the shared vptr load; it is not a valid concrete vtable receiver and is kept as a null-sentinel path below.

## 2. Selector routes — keep Move and Cancel distinct

The indexed tables have 23 entries, selectors 0 through 22. The callbacks intentionally differ for several entries:

| Selector | childTouchMove | childTouchCancel |
|---:|---|---|
| 0 | IntroductionText at Game+0xB50; common slot +0x18 | IntroductionText at Game+0xB50; common slot +0x20 |
| 1–3 | Early return | Early return |
| 4 | Direct MapView::touchMove(...) call; no common BX | Direct MapView::touchCancel() call; no common BX |
| 5 | BaseSelectInfo at Game+0x37BC; common slot +0x18 | BaseSelectInfo at Game+0x37BC; common slot +0x20 |
| 6 | Direct Game::touchMoveSelectHeadBase(...) helper; no common BX | Early return |
| 7–8 | Early return | Early return |
| 9 | Early return | Null receiver sentinel; NSLog then common vptr-load path |
| 10 | Null receiver sentinel; NSLog then common vptr-load path | Null receiver sentinel; NSLog then common vptr-load path |
| 11 | Null receiver sentinel; NSLog then common vptr-load path | Early return |
| 12 | Early return | ItemSelect at Game+0xF38; common slot +0x20 |
| 13 | ItemSelect at Game+0xF38; common slot +0x18 | ItemUsed at Game+0x10E0; common slot +0x20 |
| 14 | ItemUsed at Game+0x10E0; common slot +0x18 | Early return |
| 15 | Early return | Null receiver sentinel; NSLog then common vptr-load path |
| 16 | Direct Game::touchMoveSelectItemBase(...) helper; no common BX | Early return |
| 17 | Menu at Game+0x1700; common slot +0x18 | Menu at Game+0x1700; common slot +0x20 |
| 18 | Result at Game+0x24DC; common slot +0x18 | Result at Game+0x24DC; common slot +0x20 |
| 19 | GameOver at Game+0x3184; common slot +0x18 | GameOver at Game+0x3184; common slot +0x20 |
| 20 | Ending at Game+0x3878; common slot +0x18 | Ending at Game+0x3878; common slot +0x20 |
| 21 | Congraturation at Game+0x38EC; common slot +0x18 | Congraturation at Game+0x38EC; common slot +0x20 |
| 22 | Early return | Early return |
| Greater than 22 | Null receiver sentinel via default branch | Null receiver sentinel via default branch |

The branch-table entries are architecture-paired:
- Move V6 table at 0x14DA0; V7 table at 0x1430C.
- Cancel V6 table at 0x14570; V7 table at 0x13B0C.

The direct MapView calls are V6 0x14E50 / 0x14610 and V7 0x143BC / 0x13BAC. The two direct Game helpers are V6 0x14E40 and 0x14E60 (branch stubs) to `touchMoveSelectHeadBase` / `touchMoveSelectItemBase`; V7 0x143AC and 0x143CC. These are not vtable tail calls.

## 3. Nine constructor-backed embedded receivers

Each selected Game-relative receiver is passed as `this` by the Game constructor to the matching C1 constructor thunk. The C2 constructor installs the class vptr at the object base; the stored vptr equals the corresponding `__ZTV` symbol address plus the Itanium ABI address-point offset of eight bytes.

| Selector(s) | Embedded class | Game field | Game C1 call V6 / V7 | C2 entry V6 / V7 | C2 vptr store V6 / V7 | `__ZTV` symbol V6 / V7 | Stored vptr V6 / V7 |
|---|---|---:|---|---|---|---|---|
| 0 | Scene::IntroductionText | +0xB50 | 0x33570 / 0x324A0 | 0x7EADC / 0x7D254 | 0x7EB5C / 0x7D2D8 | 0x105E54 / 0x103E54 | 0x105E5C / 0x103E5C |
| 13 Move; 12 Cancel | Scene::ItemSelect | +0xF38 | 0x33600 / 0x32530 | 0x89D2C / 0x88414 | 0x89DA0 / 0x88488 | 0x105EFC / 0x103EFC | 0x105F04 / 0x103F04 |
| 14 Move; 13 Cancel | Scene::ItemUsed | +0x10E0 | 0x33624 / 0x32554 | 0x8B680 / 0x89D3C | 0x8B6F8 / 0x89DB4 | 0x105F50 / 0x103F50 | 0x105F58 / 0x103F58 |
| 5 | Scene::BaseSelectInfo | +0x37BC | 0x3370C / 0x3263C | 0xAFC94 / 0xAE254 | 0xAFD04 / 0xAE2C4 | 0x1062B4 / 0x1042B4 | 0x1062BC / 0x1042BC |
| 17 | Scene::Menu | +0x1700 | 0x336A8 / 0x325D8 | 0x8D638 / 0x8BCE0 | 0x8D6AC / 0x8BD54 | 0x105FCC / 0x103FCC | 0x105FD4 / 0x103FD4 |
| 18 | Scene::Result | +0x24DC | 0x336CC / 0x325FC | 0x53738 / 0x523D4 | 0x537B0 / 0x5244C | 0x105B88 / 0x103B88 | 0x105B90 / 0x103B90 |
| 19 | Scene::GameOver | +0x3184 | 0x336EC / 0x3261C | 0xC06B8 / 0xBEBB8 | 0xC072C / 0xBEC2C | 0x1064AC / 0x1044AC | 0x1064B4 / 0x1044B4 |
| 20 | Scene::Ending | +0x3878 | 0x3374C / 0x3267C | 0xD0864 / 0xCEC14 | 0xD08E4 / 0xCEC98 | 0x106908 / 0x104908 | 0x106910 / 0x104910 |
| 21 | Scene::Congraturation | +0x38EC | 0x3376C / 0x3269C | 0xD13C8 / 0xCF768 | 0xD1438 / 0xCF7D8 | 0x10695C / 0x10495C | 0x106964 / 0x104964 |

## 4. Raw vtable slot words and concrete N_FUN targets

The following words are read from the original `__DATA,__const` vtables. Each raw word equals the exact retained STABS N_FUN entry in both architecture slices.

| Receiver | Slot | Slot address V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---:|---|---|---|
| IntroductionText | +0x18 | 0x105E74 / 0x103E74 | 0x7E850 / 0x7CFD8 | Scene::IntroductionText::touchMove(...) |
| IntroductionText | +0x20 | 0x105E7C / 0x103E7C | 0x7E318 / 0x7CAB4 | Scene::IntroductionText::touchCancel() |
| ItemSelect | +0x18 | 0x105F1C / 0x103F1C | 0x89480 / 0x87B78 | Scene::ItemSelect::touchMove(...) |
| ItemSelect | +0x20 | 0x105F24 / 0x103F24 | 0x89460 / 0x87B58 | Scene::ItemSelect::touchCancel() |
| ItemUsed | +0x18 | 0x105F70 / 0x103F70 | 0x8B2B8 / 0x89988 | Scene::ItemUsed::touchMove(...) |
| ItemUsed | +0x20 | 0x105F78 / 0x103F78 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| BaseSelectInfo | +0x18 | 0x1062D4 / 0x1042D4 | 0xAFC14 / 0xAE1D4 | Scene::BaseSelectInfo::touchMove(...) |
| BaseSelectInfo | +0x20 | 0x1062DC / 0x1042DC | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| Menu | +0x18 | 0x105FEC / 0x103FEC | 0x8D450 / 0x8BAF8 | Scene::Menu::touchMove(...) |
| Menu | +0x20 | 0x105FF4 / 0x103FF4 | 0x8C76C / 0x8AE18 | Scene::Menu::touchCancel() |
| Result | +0x18 | 0x105BA8 / 0x103BA8 | 0x52038 / 0x50CD8 | Scene::Result::touchMove(...) |
| Result | +0x20 | 0x105BB0 / 0x103BB0 | 0x53DE0 / 0x52A74 | Scene::Result::touchCancel() |
| GameOver | +0x18 | 0x1064CC / 0x1044CC | 0xC11FC / 0xBF6F0 | Scene::GameOver::touchMove(...) |
| GameOver | +0x20 | 0x1064D4 / 0x1044D4 | 0xBFED0 / 0xBE3D8 | Scene::GameOver::touchCancel() |
| Ending | +0x18 | 0x106928 / 0x104928 | 0xD06E4 / 0xCEAA4 | Scene::Ending::touchMove(...) |
| Ending | +0x20 | 0x106930 / 0x104930 | 0xD0320 / 0xCE6F4 | Scene::Ending::touchCancel() |
| Congraturation | +0x18 | 0x10697C / 0x10497C | 0xD16C4 / 0xCFA64 | Scene::Congraturation::touchMove(...) |
| Congraturation | +0x20 | 0x106984 / 0x104984 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |

The three inherited cancel slots (ItemUsed, BaseSelectInfo and Congraturation) are confirmed by the identical raw Base::touchCancel entry in both slices; no override name is guessed from class naming.

## Result and boundary

- Nine of the branch-selected concrete receiver classes are now constructor-backed and fully paired across ARMv6/ARMv7.
- Both Game child BX sites have exact vptr/slot/N_FUN targets for every non-null vtable receiver branch.
- Direct MapView/helper routes, early returns and null-sentinel routes are kept separate from vtable calls.
- Combined with the previously resolved Scene::Free receiver and the two Game dialog BX sites, five of the 23 object-vtable BX instruction sites now have complete constructor-backed target maps; 18 other receiver-dependent BX sites remain.
- Null-sentinel branches intentionally log and then continue to the common vptr load; this note records that static control-flow behavior and does not claim a live crash or successful runtime dispatch.
