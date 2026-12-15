# Scene::Free vtable targets — dispType and setDispType — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The Free vptr was confirmed from the C2 constructor's actual store instruction. Both slot words were read directly from the original `__DATA,__const` vtable and matched to exact STABS entries.

## 1. Constructor-backed Free vptr

The exact C2 constructor entries are:

| Method | ARMv6 entry / size | ARMv7 entry / size |
|---|---:|---:|
| `Scene::Free::Free()` | 0x61AE4 / 1872 bytes | 0x603E4 / 1836 bytes |

Immediately after `Scene::Base::Base()`, each constructor computes the `Scene::Free` vtable address point and stores it at the start of the Free object:

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| `__ZTVN5Scene4FreeE` symbol address | 0x105C30 | 0x103C30 |
| Address point (symbol + 8) | 0x105C38 | 0x103C38 |
| Store instruction | 0x61B54 | 0x60454 |
| Instruction bytes | `04 00 82 E4` | `04 00 82 E4` |
| Literal word used to derive ZTV base | `DC 40 0A 00` at 0x62208 | `DC 37 0A 00` at 0x60B08 |

The store is `STR r0,[r2],#4`; the constructor's `r2` is the saved `this` pointer. The computed `r0` equals the address point shown above. This establishes that the vtable read below is the actual `Scene::Free` vtable installed by its constructor, not a class-name guess.

## 2. Raw vtable slot words

| Slot | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact STABS target |
|---:|---|---|---|---|
| +0x38 | 0x105C70 / 0x103C70 | `38 22 06 00` / `14 0B 06 00` | 0x62238 / 0x60B14 | `Scene::Free::dispType() const` |
| +0x3C | 0x105C74 / 0x103C74 | `48 22 06 00` / `20 0B 06 00` | 0x62248 / 0x60B20 | `Scene::Free::setDispType(int)` |

Each raw target is an exact function-entry address in the corresponding ARMv6/ARMv7 STABS catalogue.

## 3. Four callsites and their argument/control-flow roles

| Owner / use | Slot | ARMv6 vptr / slot / BLX PCs | ARMv7 vptr / slot / BLX PCs | Argument and role |
|---|---:|---|---|---|
| `Scene::Free::update` first query | +0x38 | 0x5F588 / 0x5F590 / 0x5F594 | 0x5DF20 / 0x5DF28 / 0x5DF2C | `this` in r0; zero result branches around the second query |
| `Scene::Free::update` second query | +0x38 | 0x5F5A0 / 0x5F5A8 / 0x5F5AC | 0x5DF38 / 0x5DF40 / 0x5DF44 | `this` in r0; returned value is decremented and used in a bounded switch-like branch |
| `Scene::Free::update` setter | +0x3C | 0x5F628 / 0x5F62C / 0x5F630 | 0x5DFC0 / 0x5DFC4 / 0x5DFC8 | r1 = 0 |
| `Scene::Free::multiBuyFadeOut` setter | +0x3C | 0x5BCC8 / 0x5BCD4 / 0x5BCD8 | 0x5A634 / 0x5A640 / 0x5A644 | r1 = 3; called after `Scene::Free::initMapState()` |

The first `update` dispatch is a gate: if `dispType()` returns zero, the method branches past the second +0x38 call. If nonzero, it calls `dispType()` again and uses `result - 1` in a bounded selector branch. The later +0x3C call supplies zero. The fade-out path initializes MapState and then sets the display type to 3 through the same virtual slot.

## 4. Result and boundary

- `Scene::Free` installs the constructor-backed vptr `0x105C38 / 0x103C38` in ARMv6/ARMv7.
- Slot +0x38 resolves to `Scene::Free::dispType() const`; slot +0x3C resolves to `Scene::Free::setDispType(int)`.
- All four sites in the 19-site vtable BLX group are concrete, including both repeated +0x38 queries in `update()`.
- This does not change the global 65/65 BLX instruction-classification count. It closes the concrete receiver/slot target question for the four Free sites.
- Static ARMv6/ARMv7 evidence only; no live Free scene or UI sequence is claimed.

## 5. Reproduction

The original archive, universal Mach-O and compressed STABS catalogue were materialized from the project Library. SHA-256 values match the retained source manifest. The Free C2 constructor was matched by exact STABS entry; the vptr store and its PC-relative literal were checked in both disassemblies; both slot words were read at the corresponding address points in `__DATA,__const` and matched back to exact catalogue entries.
