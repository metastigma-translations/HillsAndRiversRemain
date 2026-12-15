# Scene::Explain::changePage — selector-specific show() vtable targets and button-index guard

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- All receiver vptrs, raw `+0x40` slot words and called function entries below were independently checked in both ARM slices. Slot contents were read directly from `__DATA,__const`, not inferred from neighbouring touch slots.

## 1. Method and change gate

The exact STABS function entries are:

| Method | ARMv6 entry / size | ARMv7 entry / size |
|---|---:|---:|
| `Scene::Explain::changePage(int)` | 0x93374 / 200 bytes | 0x919E8 / 200 bytes |

The method first reads the current selector at `Explain+0x8E4` and compares it with the requested integer argument. If they are equal, it returns immediately before writing the field, dispatching a child method, or changing the navigation-button states.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Current selector load | 0x9337C | 0x919F0 |
| Compare current selector to argument | 0x93384 | 0x919F8 |
| Equal-selector early return | 0x93388 | 0x919FC |
| Store requested selector at Explain+0x8E4 | 0x9338C | 0x91A00 |

## 2. Receiver selection and virtual `show()` dispatch

After storing a changed selector, the method compares the requested raw selector with 5 and uses the same five-way receiver map as Explain child-touch begin/end:

| Raw selector | Effective receiver | Concrete class |
|---:|---|---|
| 0, 1, or any value greater than 5 | `Explain+0x04` | `Scene::ExplainOverview` |
| 2 | `Explain+0x9C` | `Scene::ExplainRule` |
| 3 | `Explain+0x134` | `Scene::ExplainControl` |
| 4 | `Explain+0x1E0` | `Scene::ExplainMode` |
| 5 | `Explain+0x28C` | `Scene::ExplainSpecialBase` |

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Compare selector with 5 | 0x93390 | 0x91A04 |
| Indexed branch dispatch | 0x93394 | 0x91A08 |
| First branch-table entry | 0x9339C | 0x91A10 |
| Selected receiver vptr load | 0x933E4 | 0x91A58 |
| Load vtable slot +0x40 | 0x933F0 | 0x91A64 |
| `BLX r1` | 0x933F4 | 0x91A68 |

The out-of-range selector path does not choose a null receiver. It selects the default ExplainOverview at +0x04, just like selectors 0 and 1.

### Raw slot +0x40 words

Each word below was read at the listed vptr address and matched to the exact STABS function start.

| Selector / receiver | Slot address V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact target |
|---|---|---|---|---|
| 0/1/>5 — ExplainOverview | 0x10669C / 0x10469C | `70 8F 0C 00` / `10 74 0C 00` | 0xC8F70 / 0xC7410 | `Scene::ExplainOverview::show()` |
| 2 — ExplainRule | 0x1067FC / 0x1047FC | `B4 BE 0C 00` / `0C A3 0C 00` | 0xCBEB4 / 0xCA30C | `Scene::ExplainRule::show()` |
| 3 — ExplainControl | 0x1066F4 / 0x1046F4 | `F4 96 0C 00` / `84 7B 0C 00` | 0xC96F4 / 0xC7B84 | `Scene::ExplainControl::show()` |
| 4 — ExplainMode | 0x10674C / 0x10474C | `F8 A2 0C 00` / `78 87 0C 00` | 0xCA2F8 / 0xC8778 | `Scene::ExplainMode::show()` |
| 5 — ExplainSpecialBase | 0x1067A4 / 0x1047A4 | `54 B2 0C 00` / `C0 96 0C 00` | 0xCB254 / 0xC96C0 | `Scene::ExplainSpecialBase::show()` |

All ten slot words across ARMv6/ARMv7 match the exact corresponding `show()` function start. This resolves the previous “unknown method at slot +0x40” boundary for the Explain page-change call.

## 3. Post-dispatch navigation-button sequence

After the selected child's `show()` returns, `changePage` obtains the six-button array at `Explain+0x714` and calls `Control::Button::up()` on each element in order. The six calls are:

| Order | Object address | ARMv6 call PC | ARMv7 call PC |
|---:|---|---:|---:|
| 0 | Explain+0x714 | 0x93400 | 0x91A70 |
| 1 | Explain+0x74C | 0x93408 | 0x91A78 |
| 2 | Explain+0x784 | 0x93410 | 0x91A80 |
| 3 | Explain+0x7BC | 0x93418 | 0x91A88 |
| 4 | Explain+0x7F4 | 0x93420 | 0x91A90 |
| 5 | Explain+0x82C | 0x93428 | 0x91A98 |

The `Control::Button::up()` target is V6 0xD40D8 / V7 0xD2434. The method then reloads the selector from `Explain+0x8E4`, calls `boost::array<Control::Button,6>::operator[](selector)`, and calls `Control::Button::down()` on the returned element.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Reload stored selector | 0x93428 | 0x91A9C |
| `boost::array<Control::Button,6>::operator[]` call | 0x93430 | 0x91AA4 |
| `Control::Button::down()` call | 0x93434 | 0x91AA8 |

The operator[] entries are exact STABS starts: V6 0x93CA4 (76 bytes), V7 0x92318 (80 bytes). They compute the element stride as `64*index - 8*index = 56*index`, matching the 56-byte button object layout.

## 4. Out-of-range button-index assertion

The `boost::array<Control::Button,6>::operator[]` implementation performs its own bounds check:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Compare index with 5 | 0x93CAC | 0x92320 |
| Branch to valid indexing path for index <=5 | 0x93CB0 | 0x92324 |
| `___assert_rtn` call on index >5 | 0x93CD0 | 0x92344 |
| Source line passed as argument | 121 | 121 |

Both architecture slices pass the same assertion strings to `___assert_rtn`:

| Argument | ARMv6 string address / text | ARMv7 string address / text |
|---|---|---|
| Function | 0xFA720 — `operator[]` | 0xF8720 — `operator[]` |
| File | 0xF7B9C — `/Library/boost_1_46_1/boost/array.hpp` | 0xF5B9C — `/Library/boost_1_46_1/boost/array.hpp` |
| Expression | 0xF7BC4 — `i < N && "out of range"` | 0xF5BC8 — `i < N && "out of range"` |

This establishes an important static boundary in `changePage`: a selector greater than 5 first selects ExplainOverview and invokes `ExplainOverview::show()`, but the method subsequently passes that unchanged selector into the six-element button array. The array's own `operator[]` then calls `___assert_rtn` for index >5. Thus the default receiver branch is not, by itself, a safe normalization of the selector. No runtime assertion or crash is claimed; this is the exact static path and assertion contract in the retained binary.

## 5. Result and boundary

- `Scene::Explain::changePage(int)` is now resolved for all five valid page selectors: slot +0x40 calls the corresponding concrete child `show()` method.
- Selector unchanged returns before any dispatch or button updates.
- A changed selector calls the selected child `show()`, raises all six navigation buttons, then lowers the indexed current button.
- Selector >5 falls back to ExplainOverview for the show dispatch but reaches the exact Boost.Array out-of-range assertion when indexing the six-button array.
- All findings are static ARMv6/ARMv7 evidence. No live UI action is claimed.

## 6. Reproduction

The original archive, universal Mach-O and compressed STABS catalogue were materialized from the project Library. SHA-256 values match the retained source manifest. The vptr+0x40 slot words were read directly from `__DATA,__const` and mapped to exact STABS function starts. The assertion function/file/expression strings were resolved from the ARMv6/ARMv7 literal pools into each slice's `__TEXT,__cstring`.
