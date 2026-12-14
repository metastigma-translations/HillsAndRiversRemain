# Scene::Menu child-touch BX receiver and target map

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## 1. Selector and constructor-backed receiver map

Both `Scene::Menu::childTouchMove()` and `childTouchCancel()` read the selector at **Menu+0xDC4**, subtract one, and branch over raw selector values 1–5. The same branch table is used by Menu's begin/end touch handlers.

| Selector | Effective receiver | Concrete class | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Vtable symbol V6 / V7 | Stored vptr V6 / V7 |
|---:|---|---|---|---|---|---|
| 1 | Menu+0xB80 | Scene::MessageWindow | 0x8D6FC / 0x8BDA4 | 0x68A2C / 0x672C8 | 0x105CE4 / 0x103CE4 | 0x105CEC / 0x103CEC |
| 2 | Menu+0xB80 | Scene::MessageWindow | 0x8D6FC / 0x8BDA4 | 0x68A2C / 0x672C8 | 0x105CE4 / 0x103CE4 | 0x105CEC / 0x103CEC |
| 3 | Menu+0x04 | Scene::Config | 0x8D6BC / 0x8BD64 | 0x91928 / 0x8FFA4 | 0x106074 / 0x104074 | 0x10607C / 0x10407C |
| 4 | Menu+0x290 | Scene::Explain | 0x8D6DC / 0x8BD84 | 0x939D4 / 0x92048 | 0x1060E8 / 0x1040E8 | 0x1060F0 / 0x1040F0 |
| 5 | Menu+0xB80 | Scene::MessageWindow | 0x8D6FC / 0x8BDA4 | 0x68A2C / 0x672C8 | 0x105CE4 / 0x103CE4 | 0x105CEC / 0x103CEC |

Menu itself installs the base vptr before constructing the embedded objects: C2 entry V6/V7 0x8D638/0x8BCE0; vptr store 0x8D6AC/0x8BD54; ZTV symbol 0x105FCC/0x103FCC; stored address point 0x105FD4/0x103FD4.

The child constructor calls pass the exact embedded receiver addresses:
- Config: this = Menu+0x04.
- Explain: this = Menu+0x290.
- MessageWindow: this = Menu+0xB80.

Selectors 0 or greater than 5 produce a null receiver sentinel, log through `_NSLog`, then reach the common vptr-load block. These invalid routes are not concrete receivers and receive no vtable target.

## 2. childTouchMove — slot +0x18

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry | 0x8C62C | 0x8ACD8 |
| Selector load from Menu+0xDC4 | 0x8C638 | 0x8ACE4 |
| Selected receiver vptr load | 0x8C690 | 0x8AD3C |
| Vtable slot load [vptr+0x18] | 0x8C698 | 0x8AD44 |
| BX r3 | 0x8C6A4 | 0x8AD50 |

The raw slot words in Mach-O `__DATA,__const` equal exact retained STABS function entries:

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|---|
| 1, 2, 5 | MessageWindow | 0x105D04 / 0x103D04 | 0x68D20 / 0x675BC | Scene::MessageWindow::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 3 | Config | 0x106094 / 0x104094 | 0x91FF8 / 0x90674 | Scene::Config::touchMove(vector<pair<CGPoint,CGPoint>> const&) |
| 4 | Explain | 0x106108 / 0x104108 | 0x938D4 / 0x91F48 | Scene::Explain::touchMove(vector<pair<CGPoint,CGPoint>> const&) |

## 3. childTouchCancel — slot +0x20

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry | 0x8C4F4 | 0x8ABA0 |
| Selector load from Menu+0xDC4 | 0x8C4FC | 0x8ABA8 |
| Selected receiver vptr load | 0x8C554 | 0x8AC00 |
| Vtable slot load [vptr+0x20] | 0x8C55C | 0x8AC08 |
| BX r3 | 0x8C564 | 0x8AC10 |

| Selector | Receiver class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|---|
| 1, 2, 5 | MessageWindow | 0x105D0C / 0x103D0C | 0x68520 / 0x66DB8 | Scene::MessageWindow::touchCancel() |
| 3 | Config | 0x10609C / 0x10409C | 0x90FEC / 0x8F66C | Scene::Config::touchCancel() |
| 4 | Explain | 0x106110 / 0x104110 | 0x92BB8 / 0x9122C | Scene::Explain::touchCancel() |

## 4. Result and boundary

Both Menu object-vtable BX sites are resolved across every valid selector branch in ARMv6 and ARMv7:
- childTouchMove dispatches through the selected MessageWindow, Config or Explain vtable slot +0x18.
- childTouchCancel dispatches through the corresponding slot +0x20.
- Selectors 1/2/5 share MessageWindow at Menu+0xB80; selector 3 uses Config at +0x04; selector 4 uses Explain at +0x290.
- Invalid selector values retain the null-sentinel diagnostic path and are not assigned a concrete vtable class.

The six concrete target words, not class-name assumptions, establish all destinations. Static binary evidence only; no live touch session is claimed.
