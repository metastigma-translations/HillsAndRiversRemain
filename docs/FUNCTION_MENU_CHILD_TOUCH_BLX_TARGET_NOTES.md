# Scene::Menu child-touch BLX receiver and target map — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- Raw slot words below were read from the original `__DATA,__const` section in each fat-Mach-O slice and matched by exact address to the retained STABS N_FUN catalogue.

## 1. Selector routing is shared by begin and end

The paired function catalogue identifies:

| Method | ARMv6 entry | ARMv7 entry | Size per slice |
|---|---:|---:|---:|
| `Scene::Menu::childTouchBegin(CGPoint, CGPoint, int)` | 0x8C6AC | 0x8AD58 | 192 bytes |
| `Scene::Menu::childTouchEnd(CGPoint, CGPoint, int)` | 0x8C56C | 0x8AC18 | 192 bytes |

Both functions load `Menu+0xDC4`, subtract one, compare the result with four, and use the same five-entry PC-relative branch table. The receiver branches are identical:

| Raw selector | Effective receiver | Concrete class |
|---:|---|---|
| 1, 2, 5 | `Menu+0xB80` | `Scene::MessageWindow` |
| 3 | `Menu+0x04` | `Scene::Config` |
| 4 | `Menu+0x290` | `Scene::Explain` |
| 0 or >5 | null sentinel | invalid selector path |

Architecture-paired selector and branch PCs:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Begin selector load | 0x8C6C8 | 0x8AD74 |
| Begin branch-table dispatch | 0x8C6E0 | 0x8AD8C |
| End selector load | 0x8C588 | 0x8AC34 |
| End branch-table dispatch | 0x8C5A0 | 0x8AC4C |

On the invalid path, the selector branch writes zero to the receiver register. The function emits the `_NSLog` diagnostic and then continues into the common vptr load; the vptr load is not guarded. This records static control flow only and does not claim a live invalid-selector event.

## 2. Vptr provenance and begin/end slot targets

The selected embedded constructors establish these vptr address points (the same constructor-backed values used by the already-resolved Menu move/cancel map):

| Concrete receiver | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Stored vptr V6 / V7 |
|---|---|---|---|
| `Scene::MessageWindow` | 0x8D6FC / 0x8BDA4 | 0x68A2C / 0x672C8 | 0x105CEC / 0x103CEC |
| `Scene::Config` | 0x8D6BC / 0x8BD64 | 0x91928 / 0x8FFA4 | 0x10607C / 0x10407C |
| `Scene::Explain` | 0x8D6DC / 0x8BD84 | 0x939D4 / 0x92048 | 0x1060F0 / 0x1040F0 |

The common dispatch sequence loads the selected object's vptr from `[receiver]`. Begin then loads `[vptr+0x14]` and invokes it through `BLX r12`; end independently loads `[vptr+0x1C]` and invokes it through `BLX r12`.

| Operation | Receiver | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Raw target V6 / V7 | Exact STABS target |
|---|---|---|---|---|---|
| Begin `+0x14` | MessageWindow | 0x105D00 / 0x103D00 | `40 85 06 00` / `D8 6D 06 00` | 0x68540 / 0x66DD8 | `Scene::MessageWindow::touchBegin(CGPoint, CGPoint, int)` |
| Begin `+0x14` | Config | 0x106090 / 0x104090 | `1C 10 09 00` / `9C F6 08 00` | 0x9101C / 0x8F69C | `Scene::Config::touchBegin(CGPoint, CGPoint, int)` |
| Begin `+0x14` | Explain | 0x106104 / 0x104104 | `54 36 09 00` / `C8 1C 09 00` | 0x93654 / 0x91CC8 | `Scene::Explain::touchBegin(CGPoint, CGPoint, int)` |
| End `+0x1C` | MessageWindow | 0x105D08 / 0x103D08 | `30 8B 06 00` / `CC 73 06 00` | 0x68B30 / 0x673CC | `Scene::MessageWindow::touchEnd(CGPoint, CGPoint, int)` |
| End `+0x1C` | Config | 0x106098 / 0x104098 | `D4 1B 09 00` / `50 02 09 00` | 0x91BD4 / 0x90250 | `Scene::Config::touchEnd(CGPoint, CGPoint, int)` |
| End `+0x1C` | Explain | 0x10610C / 0x10410C | `74 34 09 00` / `E8 1A 09 00` | 0x93474 / 0x91AE8 | `Scene::Explain::touchEnd(CGPoint, CGPoint, int)` |

Exact callback PCs:

| Operation | Selected vptr load | Slot load | BLX r12 | ARMv7 equivalents |
|---|---:|---:|---:|---|
| Begin | V6 0x8C72C | V6 0x8C744 | V6 0x8C750 | 0x8ADD8 / 0x8ADF4 / 0x8ADFC |
| End | V6 0x8C5EC | V6 0x8C604 | V6 0x8C610 | 0x8AC98 / 0x8ACB4 / 0x8ACBC |

Every raw word matched exactly one function-entry address in the per-architecture STABS catalogue. No begin/end destination is inferred from the separate move/cancel slots.

## 3. Result and boundary

- Both Menu begin/end BLX routes now have constructor-backed receiver selection for every valid selector.
- Six raw +0x14/+0x1C vtable words resolve to six exact STABS function entries in both ARM slices.
- The pre-existing Menu BX note remains the source for move/cancel slots +0x18/+0x20; those values are not reused as evidence for begin/end.
- Invalid selector routing remains a null-receiver static path; no runtime crash or successful callback is claimed.
- This closes the two Menu entries in the 19-site vtable-based BLX group at the concrete receiver/slot-target level; the global 65/65 BLX instruction-classification count is unchanged.

## 4. Reproduction

The source archive, Mach-O, and compressed function catalogue were materialized from the project Library. SHA-256 values above match the retained `FUNCTION_CATALOG_MANIFEST.json`. The two architecture slices were parsed from the fat header; each slot address was translated through its slice's `__DATA,__const` section, read as a little-endian 32-bit word, and matched to the exact `address_hex` row for that architecture in `FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz`.
