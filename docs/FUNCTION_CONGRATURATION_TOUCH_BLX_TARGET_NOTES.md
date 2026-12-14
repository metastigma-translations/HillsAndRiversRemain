# Scene::Congraturation touchBegin/touchEnd — paired receiver and vtable map

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## 1. Both callbacks select an embedded receiver via Congraturation+0x890

The paired ARMv6/ARMv7 implementations of `Scene::Congraturation::touchBegin` and `touchEnd` read the same selector field at `this+0x890`. Selector -1 returns before dispatch. Selectors 0–4 use the same five-entry branch table in both methods and in both architectures. Each valid branch computes a receiver address relative to the enclosing `Scene::Congraturation` object; the receiver is not uniformly `this`.

| Selector | Effective embedded receiver | Concrete class | Constructor call V6 / V7 | Constructor vptr store V6 / V7 | Vtable address point V6 / V7 |
|---:|---|---|---|---|---|
| 0 | `this+0x04` | `Scene::RankList` | 0xD1448 / 0xCF7E8 | 0xD2B1C / 0xD0EB0 | 0x1069B8 / 0x1049B8 |
| 1 | `this+0x5E8` | `Scene::TotalRank` | 0xD1468 / 0xCF808 | 0xD33FC / 0xD177C | 0x106A0C / 0x104A0C |
| 2 | `this+0x688` | `Scene::AddScenario` | 0xD1488 / 0xCF828 | 0xD3980 / 0xD1CF8 | 0x106A60 / 0x104A60 |
| 3 | `this+0x6E0` | `Scene::AddEpilogue` | 0xD14A8 / 0xCF848 | 0xDA340 / 0xD85D4 | 0x106B5C / 0x104B5C |
| 4 | `this+0x734` | `Scene::AllSRankClear` | 0xD14C8 / 0xCF868 | 0xD9E8C / 0xD812C | 0x106B08 / 0x104B08 |

The vtable address points above are the exact values stored by the respective embedded constructors after their base-constructor calls. Their vtable symbol addresses are eight bytes earlier: V6 0x1069B0, 0x106A04, 0x106A58, 0x106B54, 0x106B00; V7 0x1049B0, 0x104A04, 0x104A58, 0x104B54, 0x104B00.

The fifth/default path is not a valid concrete receiver: selectors greater than 4 set the selected receiver register to zero before entering the shared vptr-load block. There is no null check before that load. It is recorded as an invalid-state path, not as a sixth class or a target. Selector -1 is the distinct early-return sentinel.

## 2. Callback dispatch PCs

Both methods load the selector from `[this,#0x890]`, branch through the same five-way receiver table, load the selected receiver's vptr, load the requested slot, and invoke it with `BLX r12`.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `touchEnd` entry | 0xD162C | 0xCF9CC |
| selector load | 0xD1640 | 0xCF9E0 |
| branch-table dispatch | 0xD1658 | 0xCF9F8 |
| shared vptr load | 0xD16A0 | 0xCFA40 |
| slot +0x1C load | 0xD16AC | 0xCFA4C |
| `BLX r12` | 0xD16B0 | 0xCFA50 |
| `touchBegin` entry | 0xD1728 | 0xCFAC8 |
| selector load | 0xD173C | 0xCFADC |
| branch-table dispatch | 0xD1754 | 0xCFAF4 |
| shared vptr load | 0xD179C | 0xCFB3C |
| slot +0x14 load | 0xD17A8 | 0xCFB48 |
| `BLX r12` | 0xD17AC | 0xCFB4C |

The corresponding switch arms produce receiver offsets 0x04, 0x5E8, 0x688, 0x6E0 and 0x734 for selectors 0–4 in both architectures.

## 3. Raw vtable slot words — all five valid receivers

All values below were read directly from the original Mach-O `__DATA,__const` vtable contents and independently matched to the exact STABS function-entry symbol at the raw target address.

### `touchBegin` — vtable slot +0x14

| Selector / class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|
| 0 — RankList | 0x1069CC / 0x1049CC | 0xD1DBC / 0xD0154 | `Scene::RankList::touchBegin(CGPoint,CGPoint,int)` |
| 1 — TotalRank | 0x106A20 / 0x104A20 | 0xD3174 / 0xD1500 | `Scene::TotalRank::touchBegin(CGPoint,CGPoint,int)` |
| 2 — AddScenario | 0x106A74 / 0x104A74 | 0xD37BC / 0xD1B38 | `Scene::AddScenario::touchBegin(CGPoint,CGPoint,int)` |
| 3 — AddEpilogue | 0x106B70 / 0x104B70 | 0xDA17C / 0xD8414 | `Scene::AddEpilogue::touchBegin(CGPoint,CGPoint,int)` |
| 4 — AllSRankClear | 0x106B1C / 0x104B1C | 0xD9CC8 / 0xD7F6C | `Scene::AllSRankClear::touchBegin(CGPoint,CGPoint,int)` |

### `touchEnd` — vtable slot +0x1C

| Selector / class | Effective slot V6 / V7 | Raw target V6 / V7 | Exact target |
|---|---|---|---|
| 0 — RankList | 0x1069D4 / 0x1049D4 | 0xD2BC8 / 0xD0F5C | `Scene::RankList::touchEnd(CGPoint,CGPoint,int)` |
| 1 — TotalRank | 0x106A28 / 0x104A28 | 0xD3498 / 0xD181C | `Scene::TotalRank::touchEnd(CGPoint,CGPoint,int)` |
| 2 — AddScenario | 0x106A7C / 0x104A7C | 0xD37EC / 0xD1B68 | `Scene::AddScenario::touchEnd(CGPoint,CGPoint,int)` |
| 3 — AddEpilogue | 0x106B78 / 0x104B78 | 0xDA1AC / 0xD8444 | `Scene::AddEpilogue::touchEnd(CGPoint,CGPoint,int)` |
| 4 — AllSRankClear | 0x106B24 / 0x104B24 | 0xD9CF8 / 0xD7F9C | `Scene::AllSRankClear::touchEnd(CGPoint,CGPoint,int)` |

## 4. Result and boundary

Both `Scene::Congraturation::touchBegin/touchEnd` BLX receiver routes are now resolved for every valid selector in the retained binary:

- Five constructor-backed embedded receiver classes are identified in both architecture slices.
- Each selector's effective object offset and vptr address point are established from the enclosing `Congraturation` constructor and the child constructor's actual vptr store.
- All ten raw +0x14/+0x1C slot words match exact STABS functions.
- Selector -1 returns without dispatch; selector >4 takes the invalid zero-receiver fallback and is not assigned a concrete virtual target.

This closes the two Congraturation entries in the 19-site vtable-based BLX group. The global 65/65 BLX-register classification count is unchanged; this advances concrete receiver/slot-target recovery, not instruction classification. Static ARMv6/ARMv7 evidence only; no live touch session is claimed.
