# Scene::Explain child-touch BLX receiver and target map — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity and method

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- Both methods, all five child C2 constructors and all ten raw virtual target addresses were matched to the architecture-specific STABS N_FUN catalogue. The vtable words were read directly from the original Mach-O `__DATA,__const` section.

## 1. Function entries and selector dispatch

| Method | ARMv6 entry / size | ARMv7 entry / size |
|---|---:|---:|
| `Scene::Explain::childTouchBegin(CGPoint, CGPoint, int)` | 0x929C4 / 144 bytes | 0x91038 / 144 bytes |
| `Scene::Explain::childTouchEnd(CGPoint, CGPoint, int)` | 0x92AB0 / 144 bytes | 0x91124 / 144 bytes |

Both methods read the raw selector from `Explain+0x8E4`, compare it with 5, and use the same six-way branch table plus an out-of-range default. This is a raw selector; it is not decremented.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Begin selector load | 0x929D8 | 0x9104C |
| Begin compare with 5 | 0x929E4 | 0x91058 |
| Begin indexed branch | 0x929E8 | 0x9105C |
| Begin branch-table first entry | 0x929F0 | 0x91064 |
| End selector load | 0x92AC4 | 0x91138 |
| End compare with 5 | 0x92AD0 | 0x91144 |
| End indexed branch | 0x92AD4 | 0x91148 |
| End branch-table first entry | 0x92ADC | 0x91150 |

The receiver selection is identical for begin and end:

| Raw selector | Effective receiver | Concrete class |
|---:|---|---|
| 0, 1, or any value greater than 5 | `Explain+0x04` | `Scene::ExplainOverview` |
| 2 | `Explain+0x9C` | `Scene::ExplainRule` |
| 3 | `Explain+0x134` | `Scene::ExplainControl` |
| 4 | `Explain+0x1E0` | `Scene::ExplainMode` |
| 5 | `Explain+0x28C` | `Scene::ExplainSpecialBase` |

Important negative result: the default and selectors 0/1 do **not** create a null receiver. They select the embedded ExplainOverview at +0x04. This differs from Menu's invalid-selector diagnostic/null path. No zero-receiver fallback is present in these two methods.

## 2. Constructor-backed vptrs

The C2 constructor entry below is the exact STABS function start. The adjacent constructor-call PC is the call made by the owning Explain constructor for the embedded child. The store instruction writes the address point into the selected child object; the address point is eight bytes after the `__ZTV` symbol.

| Concrete class | Explain field | Parent constructor call V6 / V7 | C2 constructor entry V6 / V7 | vptr store V6 / V7 | `__ZTV` symbol V6 / V7 | Stored vptr V6 / V7 |
|---|---:|---|---|---|---|---|
| ExplainOverview | +0x04 | 0x939E4 / 0x92058 | 0xC9054 / 0xC74EC | 0xC90C8 / 0xC7560 | 0x106654 / 0x104654 | 0x10665C / 0x10465C |
| ExplainRule | +0x9C | 0x93A04 / 0x92074 | 0xCBF98 / 0xCA3E8 | 0xCC00C / 0xCA45C | 0x1067B4 / 0x1047B4 | 0x1067BC / 0x1047BC |
| ExplainControl | +0x134 | 0x93A24 / 0x92094 | 0xC9CC8 / 0xC8150 | 0xC9D3C / 0xC81C4 | 0x1066AC / 0x1046AC | 0x1066B4 / 0x1046B4 |
| ExplainMode | +0x1E0 | 0x93A44 / 0x920B4 | 0xCA990 / 0xC8E04 | 0xCAA04 / 0xC8E78 | 0x106704 / 0x104704 | 0x10670C / 0x10470C |
| ExplainSpecialBase | +0x28C | 0x93A64 / 0x920D8 | 0xCB828 / 0xC9C88 | 0xCB89C / 0xC9CFC | 0x10675C / 0x10475C | 0x106764 / 0x104764 |

The store PCs above were checked as actual `STR r1,[r2]` instructions in each slice, immediately after the constructor computes the address point as the ZTV base plus eight bytes. The parent constructor calls pass the matching embedded offsets listed in the second column.

## 3. Raw vtable slot words and exact targets

The common virtual dispatch loads the selected receiver's vptr, loads the requested slot, then invokes it through `BLX r9`. Begin reads `+0x14`; end independently reads `+0x1C`.

| Operation | Receiver class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|---|
| Begin +0x14 | ExplainOverview | 0x106670 / 0x104670 | `34 8D 0C 00` / `D4 71 0C 00` | 0xC8D34 / 0xC71D4 | `Scene::ExplainOverview::touchBegin(CGPoint, CGPoint, int)` |
| Begin +0x14 | ExplainRule | 0x1067D0 / 0x1047D0 | `78 BC 0C 00` / `D0 A0 0C 00` | 0xCBC78 / 0xCA0D0 | `Scene::ExplainRule::touchBegin(CGPoint, CGPoint, int)` |
| Begin +0x14 | ExplainControl | 0x1066C8 / 0x1046C8 | `00 95 0C 00` / `90 79 0C 00` | 0xC9500 / 0xC7990 | `Scene::ExplainControl::touchBegin(CGPoint, CGPoint, int)` |
| Begin +0x14 | ExplainMode | 0x106720 / 0x104720 | `D8 A6 0C 00` / `4C 8B 0C 00` | 0xCA6D8 / 0xC8B4C | `Scene::ExplainMode::touchBegin(CGPoint, CGPoint, int)` |
| Begin +0x14 | ExplainSpecialBase | 0x106778 / 0x104778 | `90 AC 0C 00` / `FC 90 0C 00` | 0xCAC90 / 0xC90FC | `Scene::ExplainSpecialBase::touchBegin(CGPoint, CGPoint, int)` |
| End +0x1C | ExplainOverview | 0x106678 / 0x104678 | `48 8D 0C 00` / `E8 71 0C 00` | 0xC8D48 / 0xC71E8 | `Scene::ExplainOverview::touchEnd(CGPoint, CGPoint, int)` |
| End +0x1C | ExplainRule | 0x1067D8 / 0x1047D8 | `8C BC 0C 00` / `E4 A0 0C 00` | 0xCBC8C / 0xCA0E4 | `Scene::ExplainRule::touchEnd(CGPoint, CGPoint, int)` |
| End +0x1C | ExplainControl | 0x1066D0 / 0x1046D0 | `44 93 0C 00` / `D4 77 0C 00` | 0xC9344 / 0xC77D4 | `Scene::ExplainControl::touchEnd(CGPoint, CGPoint, int)` |
| End +0x1C | ExplainMode | 0x106728 / 0x104728 | `A8 A6 0C 00` / `1C 8B 0C 00` | 0xCA6A8 / `0xC8B1C` | `Scene::ExplainMode::touchEnd(CGPoint, CGPoint, int)` |
| End +0x1C | ExplainSpecialBase | 0x106780 / 0x104780 | `B0 AF 0C 00` / `1C 94 0C 00` | 0xCAFB0 / 0xC941C | `Scene::ExplainSpecialBase::touchEnd(CGPoint, CGPoint, int)` |

Exact callback PCs:

| Operation | vptr load V6 / V7 | slot load V6 / V7 | BLX V6 / V7 |
|---|---|---|---|
| Begin | 0x92A30 / 0x910A4 | 0x92A3C / 0x910B0 | 0x92A40 / 0x910B4 |
| End | 0x92B1C / 0x91190 | 0x92B28 / 0x9119C | 0x92B2C / 0x911A0 |

All twenty word reads (five begin slots and five end slots in each architecture) resolve to exact function-entry addresses in the matching STABS catalogue. No destination is inferred from the separately recovered move/cancel slots +0x18/+0x20.

## 4. Result and boundary

- Both Explain child-touch BLX sites now have exact receivers for every selector value: Overview is the default receiver for 0/1/>5; selectors 2–5 select Rule, Control, Mode and SpecialBase.
- Five embedded child constructors write their own vptrs in each architecture; all ten raw begin/end slot words resolve to the corresponding child-class STABS methods.
- The previous Explain child-touch BX note remains authoritative for move/cancel slots +0x18/+0x20. Those words were not reused to infer begin/end.
- The global 65/65 BLX-register instruction-classification count is unchanged; this closes concrete receiver/slot recovery for both Explain child-touch sites.
- Static ARMv6/ARMv7 evidence only; no live touch session is claimed.

## 5. Reproduction

The original archive, universal Mach-O and compressed function catalogue were materialized from the project Library. SHA-256 values match the retained source manifest. Each C2 constructor entry was matched by exact symbol name/address in the STABS catalogue; each vptr store was confirmed in the disassembly; each slot word was read from the corresponding architecture's `__DATA,__const` and matched back to the catalogue.
