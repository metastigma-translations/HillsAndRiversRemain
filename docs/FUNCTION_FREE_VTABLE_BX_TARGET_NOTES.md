# Scene::Free restoreTransaction BX target

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Function-catalogue SHA-256: f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

## 1. Constructor establishes the concrete receiver vptr

The STABS catalogue identifies the matching constructors and their sizes:

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| Scene::Free::Free() entry | 0x61AE4 | 0x603E4 |
| Constructor stores vptr | 0x61B54 | 0x60454 |
| __ZTVN5Scene4FreeE symbol | 0x105C30 | 0x103C30 |
| Stored vptr value | 0x105C38 | 0x103C38 |

In each constructor, the Scene::Base::Base() call is followed by a PC-relative materialization of the exact __ZTVN5Scene4FreeE address, an addition of 8 bytes to select the Itanium ABI vtable address point, and a store of that address into the new object at [this]. Therefore the object whose Scene::Free::restoreTransaction() method executes with its implicit this in r0 has the Scene::Free vtable established by this constructor.

Relevant paired constructor instructions:

- ARMv6: 0x61B40 loads the PC-relative vtable displacement; 0x61B4C forms the vtable symbol address; 0x61B50 adds 8; 0x61B54 stores the resulting vptr into the object.
- ARMv7: 0x60444 loads the PC-relative vtable displacement; 0x6044C forms the vtable symbol address; 0x60450 adds 8; 0x60454 stores the resulting vptr into the object.

## 2. BX instruction reads one exact vtable slot

The complete paired Scene::Free::restoreTransaction() bodies are 12 bytes in each slice:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry | 0x5A694 | 0x590BC |
| Load this->vptr | 0x5A694 | 0x590BC |
| Load vptr + 0x24 | 0x5A698 | 0x590C0 |
| BX r3 | 0x5A69C | 0x590C4 |

The two data words at the actual vptr-relative slot address are:

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| vptr | 0x105C38 | 0x103C38 |
| slot offset | +0x24 | +0x24 |
| effective slot address | 0x105C5C | 0x103C5C |
| vtable symbol-relative address | +0x2C | +0x2C |
| raw little-endian slot word | 0x0005A914 | 0x000592FC |
| exact STABS function | Scene::Free::completeTransaction() | Scene::Free::completeTransaction() |

Both raw slot values equal exact retained N_FUN function-entry addresses for Scene::Free::completeTransaction().

## 3. Result

The BX at Scene::Free::restoreTransaction() is not an unresolved receiver-vtable target. The constructor establishes the Scene::Free vptr, and slot +0x24 resolves to Scene::Free::completeTransaction() in both architecture slices.

This closes one of the 23 object-vtable BX sites. The remaining vtable sites still require their own receiver-construction/object-origin evidence; this single fixed-class result is not generalized to Manager's shared_ptr<Scene::Base> receivers or child-object arrays.
