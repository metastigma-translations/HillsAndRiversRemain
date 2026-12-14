# Scene::Explain child-touch BX receiver and target map

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## 1. Selector and constructor-backed receiver map

All four Explain child-touch callbacks read the selector at **Explain+0x8E4** and use the same branch table. The valid range is raw selectors 0–5; selector values greater than 5 take the same fallback receiver as selectors 0 and 1.

| Raw selector | Effective receiver | Concrete class | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Vtable symbol V6 / V7 | Stored vptr V6 / V7 |
|---|---|---|---|---|---|---|
| 0, 1, or >5 | Explain+0x04 | Scene::ExplainOverview | 0x939E4 / 0x92058 | 0xC90C8 / 0xC7560 | 0x106654 / 0x104654 | 0x10665C / 0x10465C |
| 2 | Explain+0x9C | Scene::ExplainRule | 0x93A04 / 0x92074 | 0xCC00C / 0xCA45C | 0x1067B4 / 0x1047B4 | 0x1067BC / 0x1047BC |
| 3 | Explain+0x134 | Scene::ExplainControl | 0x93A24 / 0x92094 | 0xC9D3C / 0xC81C4 | 0x1066AC / 0x1046AC | 0x1066B4 / 0x1046B4 |
| 4 | Explain+0x1E0 | Scene::ExplainMode | 0x93A44 / 0x920B4 | 0xCAA04 / 0xC8E78 | 0x106704 / 0x104704 | 0x10670C / 0x10470C |
| 5 | Explain+0x28C | Scene::ExplainSpecialBase | 0x93A64 / 0x920D8 | 0xCB89C / 0xC9CFC | 0x10675C / 0x10475C | 0x106764 / 0x104764 |

The owning `Scene::Explain::Explain()` constructor establishes the base vptr and then calls all five nested constructors with the corresponding embedded `this` offsets. The nested constructors write each receiver's own vptr; the addresses above are the actual stored vptrs, not inferred class-layout assumptions.

## 2. childTouchMove — slot +0x18

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry / selector load | 0x92A54 | 0x910C8 |
| Selected receiver vptr load | 0x92AA4 | 0x91118 |
| Vtable slot load [vptr+0x18] | 0x92AA8 | 0x9111C |
| BX r3 | 0x92AAC | 0x91120 |

The raw slot words in Mach-O `__DATA,__const` equal exact retained STABS function entries:

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|---|
| 0, 1, or >5 | ExplainOverview | 0x106674 / 0x104674 | 0xC8D44 / 0xC71E4 | Scene::ExplainOverview::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 2 | ExplainRule | 0x1067D4 / 0x1047D4 | 0xCBC88 / 0xCA0E0 | Scene::ExplainRule::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 3 | ExplainControl | 0x1066CC / 0x1046CC | 0xC9B04 / 0xC7F88 | Scene::ExplainControl::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 4 | ExplainMode | 0x106724 / 0x104724 | 0xCA7B8 / 0xC8C28 | Scene::ExplainMode::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 5 | ExplainSpecialBase | 0x10677C / 0x10477C | 0xCACA0 / 0xC910C | Scene::ExplainSpecialBase::touchMove(vector<pair<CGPoint,CGPoint>> const&) |

## 3. childTouchCancel — slot +0x20

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry / selector load | 0x92B40 | 0x911B4 |
| Selected receiver vptr load | 0x92B90 | 0x91204 |
| Vtable slot load [vptr+0x20] | 0x92B94 | 0x91208 |
| BX r3 | 0x92B98 | 0x9120C |

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|---|
| 0, 1, or >5 | ExplainOverview | 0x10667C / 0x10467C | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 2 | ExplainRule | 0x1067DC / 0x1047DC | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |
| 3 | ExplainControl | 0x1066D4 / 0x1046D4 | 0xC9364 / 0xC77F4 | Scene::ExplainControl::touchCancel() |
| 4 | ExplainMode | 0x10672C / 0x10472C | 0xC9FC4 / 0xC8444 | Scene::ExplainMode::touchCancel() |
| 5 | ExplainSpecialBase | 0x106784 / 0x104784 | 0xDC0C / 0xD2D4 | Scene::Base::touchCancel() |

The repeated Base::touchCancel words are inherited entries read directly from the concrete vtables. They are not inferred from the class hierarchy.

## 4. Other Explain touch handlers and slot boundary

The begin and end callbacks use the same Explain+0x8E4 receiver selection:
- `childTouchBegin` BLX: V6 0x92A40 / V7 0x910B4; slot +0x14.
- `childTouchEnd` BLX: V6 0x92B2C / V7 0x911A0; slot +0x1C.

This note establishes the receiver class for those BLX sites, but does **not** assign their +0x14/+0x1C slot contents. The raw words recovered above are specifically BX move slot +0x18 and cancel slot +0x20.

## Result and boundary

Both Explain object-vtable BX instruction sites are fully resolved across every selector route: selectors 0/1/>5 → ExplainOverview; 2 → ExplainRule; 3 → ExplainControl; 4 → ExplainMode; 5 → ExplainSpecialBase. The constructor-backed vptrs and raw +0x18/+0x20 slot words identify all ten move/cancel destinations in ARMv6 and ARMv7.

The receiver class for Explain begin/end BLX dispatch is also constructor-backed through the same selector table; their distinct +0x14/+0x1C slot words remain a separate unresolved target question. Static binary evidence only; no live touch session is claimed.
