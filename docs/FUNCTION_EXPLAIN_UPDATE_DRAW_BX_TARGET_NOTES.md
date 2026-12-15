# Scene::Explain::update / draw — selector-specific receiver and vtable BX targets

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- Receiver construction/vptr stores are the same five embedded Explain child objects already established in `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BLX_TARGET_NOTES.md`. This work reads separate +0x08/+0x0C slots directly from each vtable and matches every word to the architecture-matched STABS catalogue.

## 1. Function entries and receiver selection

| Method | ARMv6 entry / size | ARMv7 entry / size | Slot |
|---|---:|---:|---:|
| `Scene::Explain::update()` | 0x935F8 / 92 bytes | 0x91C6C / 92 bytes | +0x08 |
| `Scene::Explain::draw() const` | 0x9384C / 136 bytes | 0x91EC0 / 136 bytes | +0x0C |

Both methods read `Explain+0x8E4`, compare the raw selector against 5 and use the same receiver branch set:

| Raw selector | Effective receiver | Concrete class |
|---:|---|---|
| 0, 1, or any value greater than 5 | `Explain+0x04` | `Scene::ExplainOverview` |
| 2 | `Explain+0x9C` | `Scene::ExplainRule` |
| 3 | `Explain+0x134` | `Scene::ExplainControl` |
| 4 | `Explain+0x1E0` | `Scene::ExplainMode` |
| 5 | `Explain+0x28C` | `Scene::ExplainSpecialBase` |

The default path is a concrete Overview object, not a null receiver. Both methods have the same default behavior as `Explain::changePage` and the Explain child-touch callback paths.

### 1.1 update() dispatch

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Load selector `Explain+0x8E4` | 0x935F8 | 0x91C6C |
| Compare with 5 | 0x935FC | 0x91C70 |
| Indexed branch dispatch | 0x93600 | 0x91C74 |
| First branch-table entry | 0x93608 | 0x91C7C |
| Selected receiver vptr load | 0x93648 | 0x91CBC |
| Load vtable slot +0x08 | 0x9364C | 0x91CC0 |
| BX r3 | 0x93650 | 0x91CC4 |

The branch table maps selectors 0/1/default>5 to Overview (+0x04), selector 2 to Rule (+0x9C), 3 to Control (+0x134), 4 to Mode (+0x1E0), and 5 to SpecialBase (+0x28C).

### 1.2 draw() dispatch

Before selecting the child draw target, `Scene::Explain::draw() const` calls the enclosing scene's `drawBackground()`, `drawFrame()` and `drawButton()`. It then reads the same selector and chooses the same five embedded receivers.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Load selector `Explain+0x8E4` | 0x9386C | 0x91EE0 |
| Compare with 5 | 0x93870 | 0x91EE4 |
| Indexed branch dispatch | 0x93874 | 0x91EE8 |
| First branch-table entry | 0x9387C | 0x91EF0 |
| Selected receiver vptr load | 0x938C4 | 0x91F38 |
| Load vtable slot +0x0C | 0x938C8 | 0x91F3C |
| BX r3 | 0x938D0 | 0x91F44 |

The draw default branch for selectors 0/1/>5 selects Overview at +0x04; selectors 2–5 use the same Rule/Control/Mode/SpecialBase offsets as update().

## 2. Constructor-established vptrs

The five C2 constructors write their own vptr address points at the embedded receiver offsets below. Full parent constructor calls, child C2 entries and vptr-store PCs are recorded in `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BLX_TARGET_NOTES.md`; these are repeated here to connect each raw +0x08/+0x0C word to its concrete receiver.

| Selector route | Concrete class | Effective receiver | Installed vptr V6 / V7 |
|---:|---|---|---|
| 0/1/default>5 | ExplainOverview | Explain+0x04 | 0x10665C / 0x10465C |
| 2 | ExplainRule | Explain+0x9C | 0x1067BC / 0x1047BC |
| 3 | ExplainControl | Explain+0x134 | 0x1066B4 / 0x1046B4 |
| 4 | ExplainMode | Explain+0x1E0 | 0x10670C / 0x10470C |
| 5 | ExplainSpecialBase | Explain+0x28C | 0x106764 / 0x104764 |

## 3. Raw update() slot +0x08 words

The raw words were read directly at vptr+0x08 from each architecture's `__DATA,__const` section.

| Selector route / class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Raw target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0/1/default>5 — ExplainOverview | 0x106664 / 0x104664 | `30 8D 0C 00` / `D0 71 0C 00` | 0xC8D30 / 0xC71D0 | `Scene::ExplainOverview::update()` |
| 2 — ExplainRule | 0x1067C4 / 0x1047C4 | `74 BC 0C 00` / `CC A0 0C 00` | 0xCBC74 / 0xCA0CC | `Scene::ExplainRule::update()` |
| 3 — ExplainControl | 0x1066BC / 0x1046BC | `7C 94 0C 00` / `0C 79 0C 00` | 0xC947C / 0xC790C | `Scene::ExplainControl::update()` |
| 4 — ExplainMode | 0x106714 / 0x104714 | `DC A0 0C 00` / `5C 85 0C 00` | 0xCA0DC / 0xC855C | `Scene::ExplainMode::update()` |
| 5 — ExplainSpecialBase | 0x10676C / 0x10476C | `8C AC 0C 00` / `F8 90 0C 00` | 0xCAC8C / 0xC90F8 | `Scene::ExplainSpecialBase::update()` |

## 4. Raw draw() slot +0x0C words

The draw method uses the same receiver table but reads slot +0x0C, not +0x08.

| Selector route / class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Raw target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0/1/default>5 — ExplainOverview | 0x106668 / 0x104668 | `30 90 0C 00` / `C8 74 0C 00` | 0xC9030 / 0xC74C8 | `Scene::ExplainOverview::draw() const` |
| 2 — ExplainRule | 0x1067C8 / 0x1047C8 | `74 BF 0C 00` / `C4 A3 0C 00` | 0xCBF74 / 0xCA3C4 | `Scene::ExplainRule::draw() const` |
| 3 — ExplainControl | 0x1066C0 / 0x1046C0 | `D8 9A 0C 00` / `5C 7F 0C 00` | 0xC9AD8 / 0xC7F5C | `Scene::ExplainControl::draw() const` |
| 4 — ExplainMode | 0x106718 / 0x104718 | `8C A7 0C 00` / `FC 8B 0C 00` | 0xCA78C / 0xC8BFC | `Scene::ExplainMode::draw() const` |
| 5 — ExplainSpecialBase | 0x106770 / 0x104770 | `EC B7 0C 00` / `4C 9C 0C 00` | 0xCB7EC / 0xC9C4C | `Scene::ExplainSpecialBase::draw() const` |

All twenty architecture-specific slot reads (five update targets and five draw targets in each slice) match exact STABS function entries.

## 5. Result and boundary

- Both Explain object-vtable BX sites are now receiver-resolved for all selector values.
- update() uses slot +0x08; draw() uses slot +0x0C. Both select the same five constructor-backed embedded classes.
- Selector 0/1/>5 uses ExplainOverview at Explain+0x04, not a null fallback.
- draw() first invokes the parent Explain background, frame and button drawing methods, then dispatches the selected embedded child's draw() method.
- This advances the 23-site object-vtable BX census by two sites, from 10/23 to 12/23 resolved; 11 receiver-dependent sites remain.
- Static ARMv6/ARMv7 evidence only; no live Explain scene is claimed.

## 6. Reproduction

The original archive, universal Mach-O and compressed STABS catalogue were materialized from the project Library. SHA-256 values match the retained source manifest. The two functions' branch arithmetic and dispatch instructions were read from the paired ARMv6/ARMv7 disassemblies. The five constructor-established vptrs were reused from the independent Explain child constructor audit. Each +0x08/+0x0C raw word was read from the slice's `__DATA,__const` section, then matched by exact address to an STABS N_FUN entry.
