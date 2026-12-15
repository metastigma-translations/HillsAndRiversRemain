# Scene::Game child-touch BLX receiver and target map — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The two slice disassemblies were read from the retained universal Mach-O. Constructor entries and all 18 target addresses were matched against the exact per-architecture STABS N_FUN catalogue rows. Vtable words were read directly from `__DATA,__const`, as little-endian 32-bit values.

## 1. Function entries and dispatch mechanics

| Method | ARMv6 entry / size | ARMv7 entry / size |
|---|---:|---:|
| `Scene::Game::childTouchBegin(CGPoint, CGPoint, int)` | 0x14F1C / 432 | 0x14484 / 428 |
| `Scene::Game::childTouchEnd(CGPoint, CGPoint, int)` | 0x16034 / 424 | 0x15540 / 420 |

Both methods read the raw selector from `Game+0xA844`, compare it with 22, and use an indexed branch table. ARMv6 loads the field offset through a literal word (0xA844 at V6 literal-pool words 0x150C4 and 0x161D4); ARMv7 materializes the same offset with `MOVW #0xA844`. The selector is not decremented.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Begin field read `[Game+0xA844]` | 0x14F48 | 0x144A4 |
| Begin compare with 22 | 0x14F4C | 0x144B4 |
| Begin indexed branch | 0x14F50 | 0x144B8 |
| Begin first table entry | 0x14F58 | 0x144C0 |
| Begin selected receiver vptr load | 0x15088 | 0x145F0 |
| Begin slot `+0x14` load | 0x150A0 | 0x1460C |
| Begin `BLX` | 0x150AC | 0x14614 |
| End field read `[Game+0xA844]` | 0x16060 | 0x15560 |
| End compare with 22 | 0x16064 | 0x15570 |
| End indexed branch | 0x16068 | 0x15574 |
| End first table entry | 0x16074 | 0x1557C |
| End selected receiver vptr load | 0x16198 | 0x156A4 |
| End slot `+0x1C` load | 0x161B0 | 0x156C0 |
| End `BLX` | 0x161BC | 0x156C8 |

The vtable call receiver is placed in the first argument register as `this`. The begin callback reads slot `+0x14`; end independently reads slot `+0x1C`.

## 2. Selector routes — virtual, direct and non-dispatch paths kept distinct

The receiver-bearing virtual routes are the same in begin and end:

| Raw selector | Effective Game-relative receiver | Concrete class |
|---:|---:|---|
| 0 | `Game+0xB50` | `Scene::IntroductionText` |
| 5 | `Game+0x37BC` | `Scene::BaseSelectInfo` |
| 12 | `Game+0xF38` | `Scene::ItemSelect` |
| 13 | `Game+0x10E0` | `Scene::ItemUsed` |
| 17 | `Game+0x1700` | `Scene::Menu` |
| 18 | `Game+0x24DC` | `Scene::Result` |
| 19 | `Game+0x3184` | `Scene::GameOver` |
| 20 | `Game+0x3878` | `Scene::Ending` |
| 21 | `Game+0x38EC` | `Scene::Congraturation` |

The other branch outcomes are not virtual targets:

| Selector(s) | `childTouchBegin` | `childTouchEnd` |
|---:|---|---|
| 1–3 | Early return | Early return |
| 4 | Direct `MapView::touchBegin` call | Direct `MapView::touchEnd` call |
| 6 | Writes input values to Game +0xA628 and +0xA62C; no virtual call | Direct `Game::touchEndSelectHeadBase` call |
| 7–8 | Early return | Early return |
| 9–10 | Zero receiver → diagnostic → shared vptr-load block | Zero receiver → diagnostic → shared vptr-load block |
| 11 | Early return | Early return |
| 14 | Early return | Early return |
| 15 | Zero receiver → diagnostic → shared vptr-load block | Zero receiver → diagnostic → shared vptr-load block |
| 16 | Direct `Game::touchBeginSelectItemBase` call | Direct `Game::touchEndSelectItemBase` call |
| 22 | Early return | Early return |
| >22 | Zero-receiver fallback → diagnostic → shared vptr-load block | Early return |

This difference is important: begin's selector-6 branch stores the two incoming coordinate words at Game +0xA628/+0xA62C, while end's selector-6 branch calls `touchEndSelectHeadBase`. Selector 4 and selector 16 are direct calls in both methods and must not be assigned vtable slot words.

For selectors 9, 10 and 15, the common dispatch block logs a null receiver and continues to the vptr load; that load is not guarded. Begin's out-of-range default (>22) takes the same zero-receiver fallback. End's out-of-range default (>22) exits through the method tail instead. These are static control-flow facts only; no live invalid-selector event or crash is claimed.

## 3. Constructor-backed vptrs

The following C2 constructor entries are exact STABS function starts. The listed store PCs write the vptr address point into the corresponding selected embedded object. Each address point is eight bytes after its `__ZTV` symbol.

| Receiver class | Game field | C2 constructor V6 / V7 | vptr store V6 / V7 | `__ZTV` V6 / V7 | Stored vptr V6 / V7 |
|---|---:|---|---|---|---|
| IntroductionText | +0xB50 | 0x7EADC / 0x7D254 | 0x7EB5C / 0x7D2D8 | 0x105E54 / 0x103E54 | 0x105E5C / 0x103E5C |
| ItemSelect | +0xF38 | 0x89D2C / 0x88414 | 0x89DA0 / 0x88488 | 0x105EFC / 0x103EFC | 0x105F04 / 0x103F04 |
| ItemUsed | +0x10E0 | 0x8B680 / 0x89D3C | 0x8B6F8 / 0x89DB4 | 0x105F50 / 0x103F50 | 0x105F58 / 0x103F58 |
| BaseSelectInfo | +0x37BC | 0xAFC94 / 0xAE254 | 0xAFD04 / 0xAE2C4 | 0x1062B4 / 0x1042B4 | 0x1062BC / 0x1042BC |
| Menu | +0x1700 | 0x8D638 / 0x8BCE0 | 0x8D6AC / 0x8BD54 | 0x105FCC / 0x103FCC | 0x105FD4 / 0x103FD4 |
| Result | +0x24DC | 0x53738 / 0x523D4 | 0x537B0 / 0x5244C | 0x105B88 / 0x103B88 | 0x105B90 / 0x103B90 |
| GameOver | +0x3184 | 0xC06B8 / 0xBEBB8 | 0xC072C / 0xBEC2C | 0x1064AC / 0x1044AC | 0x1064B4 / 0x1044B4 |
| Ending | +0x3878 | 0xD0864 / 0xCEC14 | 0xD08E4 / 0xCEC98 | 0x106908 / 0x104908 | 0x106910 / 0x104910 |
| Congraturation | +0x38EC | 0xD13C8 / 0xCF768 | 0xD1438 / 0xCF7D8 | 0x10695C / 0x10495C | 0x106964 / 0x104964 |

## 4. Raw begin/end vtable words and exact STABS targets

Every value below was read at the listed effective slot address in the original `__DATA,__const` section. Each target address resolves to one exact function-entry row in the architecture-matched STABS catalogue.

| Receiver class | Slot | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact target |
|---|---:|---|---|---|---|
| IntroductionText | +0x14 | 0x105E70 / 0x103E70 | `F8 E2 07 00` / `94 CA 07 00` | 0x7E2F8 / 0x7CA94 | `Scene::IntroductionText::touchBegin(CGPoint, CGPoint, int)` |
| IntroductionText | +0x1C | 0x105E78 / 0x103E78 | `78 E5 07 00` / `0C CD 07 00` | 0x7E578 / 0x7CD0C | `Scene::IntroductionText::touchEnd(CGPoint, CGPoint, int)` |
| BaseSelectInfo | +0x14 | 0x1062D0 / 0x1042D0 | `D8 FB 0A 00` / `98 E1 0A 00` | 0xAFBD8 / 0xAE198 | `Scene::BaseSelectInfo::touchBegin(CGPoint, CGPoint, int)` |
| BaseSelectInfo | +0x1C | 0x1062D8 / 0x1042D8 | `9C FB 0A 00` / `5C E1 0A 00` | 0xAFB9C / 0xAE15C | `Scene::BaseSelectInfo::touchEnd(CGPoint, CGPoint, int)` |
| ItemSelect | +0x14 | 0x105F18 / 0x103F18 | `14 A5 08 00` / `FC 8B 08 00` | 0x8A514 / 0x88BFC | `Scene::ItemSelect::touchBegin(CGPoint, CGPoint, int)` |
| ItemSelect | +0x1C | 0x105F20 / 0x103F20 | `00 9F 08 00` / `E8 85 08 00` | 0x89F00 / 0x885E8 | `Scene::ItemSelect::touchEnd(CGPoint, CGPoint, int)` |
| ItemUsed | +0x14 | 0x105F6C / 0x103F6C | `A8 B2 08 00` / `78 99 08 00` | 0x8B2A8 / 0x89978 | `Scene::ItemUsed::touchBegin(CGPoint, CGPoint, int)` |
| ItemUsed | +0x1C | 0x105F74 / 0x103F74 | `BC B2 08 00` / `8C 99 08 00` | 0x8B2BC / 0x8998C | `Scene::ItemUsed::touchEnd(CGPoint, CGPoint, int)` |
| Menu | +0x14 | 0x105FE8 / 0x103FE8 | `00 C8 08 00` / `AC AE 08 00` | 0x8C800 / 0x8AEAC | `Scene::Menu::touchBegin(CGPoint, CGPoint, int)` |
| Menu | +0x1C | 0x105FF0 / 0x103FF0 | `20 D0 08 00` / `CC B6 08 00` | 0x8D020 / 0x8B6CC | `Scene::Menu::touchEnd(CGPoint, CGPoint, int)` |
| Result | +0x14 | 0x105BA4 / 0x103BA4 | `08 21 05 00` / `A8 0D 05 00` | 0x52108 / 0x50DA8 | `Scene::Result::touchBegin(CGPoint, CGPoint, int)` |
| Result | +0x1C | 0x105BAC / 0x103BAC | `A8 4F 05 00` / `20 3C 05 00` | 0x54FA8 / 0x53C20 | `Scene::Result::touchEnd(CGPoint, CGPoint, int)` |
| GameOver | +0x14 | 0x1064C8 / 0x1044C8 | `30 FF 0B 00` / `38 E4 0B 00` | 0xBFF30 / 0xBE438 | `Scene::GameOver::touchBegin(CGPoint, CGPoint, int)` |
| GameOver | +0x1C | 0x1064D0 / 0x1044D0 | `CC 0B 0C 00` / `C8 F0 0B 00` | 0xC0BCC / 0xBF0C8 | `Scene::GameOver::touchEnd(CGPoint, CGPoint, int)` |
| Ending | +0x14 | 0x106924 / 0x104924 | `F8 02 0D 00` / `CC E6 0C 00` | 0xD02F8 / 0xCE6CC | `Scene::Ending::touchBegin(CGPoint, CGPoint, int)` |
| Ending | +0x1C | 0x10692C / 0x10492C | `84 06 0D 00` / `48 EA 0C 00` | 0xD0684 / 0xCEA48 | `Scene::Ending::touchEnd(CGPoint, CGPoint, int)` |
| Congraturation | +0x14 | 0x106978 / 0x104978 | `28 17 0D 00` / `C8 FA 0C 00` | 0xD1728 / 0xCFAC8 | `Scene::Congraturation::touchBegin(CGPoint, CGPoint, int)` |
| Congraturation | +0x1C | 0x106980 / 0x104980 | `2C 16 0D 00` / `CC F9 0C 00` | 0xD162C / 0xCF9CC | `Scene::Congraturation::touchEnd(CGPoint, CGPoint, int)` |

## 5. Result and boundary

- Nine concrete embedded receiver classes are now constructor-backed for Game begin/end in both ARM slices.
- All 18 raw begin/end slot words resolve to the corresponding child-class method entry; no target is inferred from class names or from a neighbouring slot.
- Direct MapView/helper calls, selector-6's begin-only coordinate write, early-return branches and null-receiver branches remain separate from virtual dispatch.
- The Game begin/end pair is now concrete for every branch that reaches the common BLX block. Static binary evidence only; no live touch session is claimed.
- The global 65/65 BLX-register instruction-classification count is unchanged; this work advances receiver/slot-target recovery.

## 6. Reproduction

The original archive, universal Mach-O and compressed STABS catalogue were materialized from the project Library. SHA-256 checks match the retained source manifest. The nine C2 constructor addresses were confirmed as exact STABS function starts; their vptr-store instructions were read from the paired disassemblies. The corresponding `vptr+0x14/+0x1C` words were read directly from each slice's `__DATA,__const` section, then matched by exact `address_hex` to the STABS catalogue.
