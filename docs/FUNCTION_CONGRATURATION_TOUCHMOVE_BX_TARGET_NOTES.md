# Scene::Congraturation::touchMove — embedded receiver and BX slot +0x18 targets

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The original universal Mach-O and per-slice STABS catalogue were used. All five +0x18 words were read directly from the ARMv6/ARMv7 `__DATA,__const` vtables and matched to exact STABS function entries.

## 1. Method and selector routing

| Method | ARMv6 entry / size | ARMv7 entry / size |
|---|---:|---:|
| `Scene::Congraturation::touchMove(vector<pair<CGPoint,CGPoint>> const&)` | 0xD16C4 / 100 bytes | 0xCFA64 / 100 bytes |

The method reads the selector at `Congraturation+0x890`. Selector -1 returns immediately. Selectors 0–4 use the same five embedded receiver branches already established for `touchBegin` and `touchEnd`; unlike those two methods, move reads vtable slot +0x18 and tail-transfers through BX r3.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Selector load `[this+0x890]` | 0xD16C4 | 0xCFA64 |
| Selector -1 comparison | 0xD16C8 | 0xCFA68 |
| Early return for selector -1 | 0xD16CC | 0xCFA6C |
| Compare selector with 4 | 0xD16D0 | 0xCFA70 |
| Indexed branch dispatch | 0xD16D4 | 0xCFA74 |
| First branch-table entry | 0xD16DC | 0xCFA7C |
| Selected receiver vptr load | 0xD171C | 0xCFABC |
| Load vtable slot +0x18 | 0xD1720 | 0xCFAC0 |
| BX r3 | 0xD1724 | 0xCFAC4 |

The selector table and effective receiver branches are:

| Selector | Branch target V6 / V7 | Effective embedded receiver | Concrete class |
|---:|---|---|---|
| 0 | 0xD1718 / 0xCFAB8 | `Congraturation+0x04` | `Scene::RankList` |
| 1 | 0xD16F8 / 0xCFA98 | `Congraturation+0x5E8` | `Scene::TotalRank` |
| 2 | 0xD1700 / 0xCFAA0 | `Congraturation+0x688` | `Scene::AddScenario` |
| 3 | 0xD170C / 0xCFAAC | `Congraturation+0x6E0` | `Scene::AddEpilogue` |
| 4 | 0xD1714 / 0xCFAB4 | `Congraturation+0x734` | `Scene::AllSRankClear` |

For selectors greater than 4, the default branch writes a zero receiver and proceeds to the shared, unguarded vptr load; that is an invalid-state path and is not assigned a concrete class or target. The separate selector -1 sentinel returns before the branch table.

## 2. Constructor-established receiver vptrs

The five C2 child constructors and vptr stores are already documented in `docs/FUNCTION_CONGRATURATION_TOUCH_BLX_TARGET_NOTES.md`. This touchMove method chooses exactly the same embedded objects, so the established vptr address points apply without inferring any target from a different slot:

| Selector / class | Receiver offset | Installed vptr V6 / V7 |
|---:|---:|---|
| 0 — RankList | +0x04 | 0x1069B8 / 0x1049B8 |
| 1 — TotalRank | +0x5E8 | 0x106A0C / 0x104A0C |
| 2 — AddScenario | +0x688 | 0x106A60 / 0x104A60 |
| 3 — AddEpilogue | +0x6E0 | 0x106B5C / 0x104B5C |
| 4 — AllSRankClear | +0x734 | 0x106B08 / 0x104B08 |

## 3. Raw vtable slot +0x18 words

The slot address is the selected constructor-established vptr plus 0x18. The four raw bytes were read independently from the original Mach-O slice and the decoded pointer was matched to its exact STABS function entry.

| Selector / class | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Raw target V6 / V7 | Exact STABS target |
|---:|---|---|---|---|
| 0 — RankList | 0x1069D0 / 0x1049D0 | `CC 1D 0D 00` / `64 01 0D 00` | 0xD1DCC / 0xD0164 | `Scene::RankList::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |
| 1 — TotalRank | 0x106A24 / 0x104A24 | `84 31 0D 00` / `10 15 0D 00` | 0xD3184 / 0xD1510 | `Scene::TotalRank::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |
| 2 — AddScenario | 0x106A78 / 0x104A78 | `CC 37 0D 00` / `48 1B 0D 00` | 0xD37CC / 0xD1B48 | `Scene::AddScenario::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |
| 3 — AddEpilogue | 0x106B74 / 0x104B74 | `8C A1 0D 00` / `24 84 0D 00` | 0xDA18C / 0xD8424 | `Scene::AddEpilogue::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |
| 4 — AllSRankClear | 0x106B20 / 0x104B20 | `D8 9C 0D 00` / `7C 7F 0D 00` | 0xD9CD8 / 0xD7F7C | `Scene::AllSRankClear::touchMove(vector<pair<CGPoint,CGPoint>> const&)` |

All ten architecture-specific raw words (five selectors × two slices) resolve to the matching child-class touchMove methods.

## 4. Result and boundary

- `Scene::Congraturation::touchMove` is receiver-resolved for all five valid selectors.
- Its receiver map is identical to the already resolved `touchBegin/touchEnd` pair: RankList, TotalRank, AddScenario, AddEpilogue and AllSRankClear.
- All five raw +0x18 vtable words resolve to exact `touchMove` STABS entries in ARMv6 and ARMv7.
- Selector -1 returns early; selector >4 follows a null-receiver fallback into the common vptr load and is not assigned a target.
- This advances the 23-site object-vtable BX census from 9/23 to 10/23 receiver-resolved sites; 13 sites remain receiver-dependent.
- Static ARMv6/ARMv7 evidence only; no live Congraturation touch event is claimed.

## 5. Reproduction

The original archive and universal Mach-O were materialized from the project Library. The Mach-O hash matched the retained source manifest. The function entry was matched in the compressed STABS catalogue for each architecture; the five vptrs reuse the constructor-established address points recorded in the existing Congraturation begin/end note. Each `vptr+0x18` word was read from the matching slice's `__DATA,__const` section as a little-endian 32-bit pointer and matched to the exact STABS function start.
