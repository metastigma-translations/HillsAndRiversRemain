# Final Boost shared-count/deleter BX target closure — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity and scope

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The original universal Mach-O was materialized from the project archive and its SHA-256 rechecked. All vtable address points and slot words below were read from the matching ARMv6/ARMv7 `__DATA,__const` sections; each decoded pointer was matched to an exact per-slice STABS N_FUN entry.
- This note closes the last three receiver-dependent sites in the **23-site object-vtable BX census**. It is separate from the independent 65/65 BLX-register instruction classification.

## 1. `boost::detail::sp_counted_base::destroy()` — six concrete control-block vtables

The exact method entries are ARMv6 `0x8418` and ARMv7 `0x7B5C`. The function receives a `sp_counted_base*`; it checks for null, loads the object's vptr, reads slot +0x04, and tail-transfers through BX:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Method entry / null test | 0x8418 | 0x7B5C |
| vptr load | 0x8420 | 0x7B64 |
| slot +0x04 load | 0x8424 | 0x7B68 |
| BX r3 | 0x8428 | 0x7B6C |

The direct caller `sp_counted_base::weak_release()` decrements the weak count at control-block +0x08; when the previous count is 1, it loads slot +0x0C and calls `destroy()`:
- ARMv6 `weak_release` entry 0x4A32C, slot load 0x4A36C, BLX 0x4A370.
- ARMv7 entry 0x49010, slot load 0x49050, BLX 0x49054.

The dynamic type at the BX is the complete control-block object, not the managed Scene/resource pointer. The Mach-O contains six concrete `sp_counted_impl_p` / `sp_counted_impl_pd` vtables; each is installed by a retained constructor specialization. The final vptr stores and raw +0x04 destructor words are:

| Concrete control-block type | C2 constructor V6 / V7 | Final vptr store V6 / V7 | `__ZTV` symbol V6 / V7 | Installed vptr V6 / V7 | +0x04 slot V6 / V7 | Raw word bytes V6 / V7 | Exact STABS target V6 / V7 |
|---|---|---|---|---|---|---|---|
| `sp_counted_impl_p<BackGroundMusic::Impl>` | 0x9040 / 0x878C | 0x916C / 0x88B8 | 0x1057EC / 0x1037EC | 0x1057F4 / 0x1037F4 | 0x1057F8 / 0x1037F8 | `C4 97 00 00 / 14 8F 00 00` | `0x97C4 / 0x8F14` — `~sp_counted_impl_p<BackGroundMusic::Impl>()` |
| `sp_counted_impl_p<SoundEffect::Impl>` | 0xA870 / 0x9FA0 | 0xA99C / 0xA0CC | 0x105838 / 0x103838 | 0x105840 / 0x103840 | 0x105844 / 0x103844 | `E0 A9 00 00 / 10 A1 00 00` | `0xA9E0 / 0xA110` — `~sp_counted_impl_p<SoundEffect::Impl>()` |
| `sp_counted_impl_p<Texture>` | 0x4AC78 / 0x4995C | 0x4AD68 / 0x49A4C | 0x1059D0 / 0x1039D0 | 0x1059D8 / 0x1039D8 | 0x1059DC / 0x1039DC | `6C 49 04 00 / 54 36 04 00` | `0x4496C / 0x43654` — `~sp_counted_impl_p<Texture>()` |
| `sp_counted_impl_p<BackGroundMusic>` | 0xE6880 / 0xE4A60 | 0xE69B4 / 0xE4B94 | 0x106C50 / 0x104C50 | 0x106C58 / 0x104C58 | 0x106C5C / 0x104C5C | `20 37 0E 00 / 0C 19 0E 00` | `0xE3720 / 0xE190C` — `~sp_counted_impl_p<BackGroundMusic>()` |
| `sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>` | 0xE6BD0 / 0xE4DAC | 0xE6C8C / 0xE4E68 | 0x106C78 / 0x104C78 | 0x106C80 / 0x104C80 | 0x106C84 / 0x104C84 | `FC 5A 0E 00 / DC 3C 0E 00` | `0xE5AFC / 0xE3CDC` — `~sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>()` |
| `sp_counted_impl_p<Scene::Base>` | 0xE3CC8 / 0xE1EB4 | 0xE3DF4 / 0xE1FE0 | 0x106CA8 / 0x104CA8 | 0x106CB0 / 0x104CB0 | 0x106CB4 / 0x104CB4 | `50 44 0E 00 / 3C 26 0E 00` | `0xE4450 / 0xE263C` — `~sp_counted_impl_p<Scene::Base>()` |

Every target is an exact function entry in the matching STABS catalogue. The constructor entries and final vptr-store PCs show the concrete class written to the control block; the table is not inferred from template names alone.

The common `sp_counted_base` vtable itself is `__ZTV` V6/V7 `0x10581C / 0x10381C`, with address point `0x105824 / 0x103824`. Its +0x04 word is `7C 8E 00 00 / C8 85 00 00` → `sp_counted_base::~sp_counted_base()` at `0x8E7C / 0x85C8`. The six C2 constructors temporarily install the base address point during base initialization and then overwrite it with their concrete derived address point before returning; the six derived tables above are the runtime receiver set.

## 2. `boost::get_deleter<sp_ms_deleter<SoundEffect>>()` — custom-deleter control block

The wrapper entries are V6 `0xE2D40` and V7 `0xE0F40`. It reads the control-block pointer from shared_ptr +0x04, returns if null, loads that control-block's vptr, reads slot +0x10, and transfers through BX:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Load shared_ptr control block `[shared_ptr+0x04]` | 0xE2D40 | 0xE0F40 |
| Null check / early return | 0xE2D44 / 0xE2D48 | 0xE0F44 / 0xE0F48 |
| Control-block vptr load | 0xE2D4C | 0xE0F4C |
| Type-info literal load | 0xE2D50 | 0xE0F50 |
| Load vptr slot +0x10 | 0xE2D54 | 0xE0F54 |
| Materialize type-info pointer | 0xE2D58 | 0xE0F58 |
| BX r3 | 0xE2D5C | 0xE0F5C |

The only retained direct callsite to this wrapper in each slice is inside `boost::make_shared<ipl::SoundEffect>(std::string const&, char const (&)[4])`:
- V6 function entry 0xE6F0C; constructs the shared_ptr at call PC 0xE6F78, then calls `get_deleter` at 0xE6FF4.
- V7 function entry 0xE50E8; constructs the shared_ptr at call PC 0xE5154, then calls `get_deleter` at 0xE51D0.

The shared_ptr constructor entries are V6 `0xE6E04` and V7 `0xE4FE0`; they call the typed `shared_count<SoundEffect*, sp_ms_deleter<SoundEffect>>` constructors at V6 `0xE6E7C` and V7 `0xE5058`. Those constructors are V6 `0xE6BD0` and V7 `0xE4DAC`. They allocate a 72-byte control block, initialize the base `sp_counted_base` portion, then install the final `sp_counted_impl_pd` address point at V6 `0xE6C8C` / V7 `0xE4E68`; the managed `SoundEffect*` is stored at control-block +0x38 at V6 `0xE6C98` / V7 `0xE4E74`.

Therefore the wrapper's receiver in this call path is exactly:
`sp_counted_impl_pd<ipl::SoundEffect*, boost::detail::sp_ms_deleter<ipl::SoundEffect>>`.

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| `__ZTV` symbol | 0x106C78 | 0x104C78 |
| Installed vptr address point | 0x106C80 | 0x104C80 |
| Effective slot +0x10 | 0x106C90 | 0x104C90 |
| Raw word bytes | `3C 2F 0E 00` | `3C 11 0E 00` |
| Decoded target | 0xE2F3C | 0xE113C |
| Exact STABS target | `sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>::get_deleter(std::type_info const&)` | same |

This is a receiver-backed resolution: the make_shared path constructs the custom-deleter shared_ptr, and the same local shared_ptr is passed to get_deleter. The class identity is proven through the C2 constructor and final vptr store.

## 3. `sp_counted_impl_p<Scene::Base>::dispose()` — five concrete Scene deleting destructors

The control-block method entries are V6 `0xE3AA0` and V7 `0xE1C8C`. It loads the managed object pointer from `controlBlock+0x38`, returns on null, then loads that managed object's vptr, slot +0x04, and BX-transfers through the concrete Scene destructor:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| Load managed object `[controlBlock+0x38]` | 0xE3AA0 | 0xE1C8C |
| Null check / return | 0xE3AA4 / 0xE3AA8 | 0xE1C90 / 0xE1C94 |
| Load managed object's vptr | 0xE3AAC | 0xE1C98 |
| Load vptr slot +0x04 | 0xE3AB0 | 0xE1C9C |
| BX r3 | 0xE3AB4 | 0xE1CA0 |

This receiver is not the control block itself. It is the original polymorphic `Scene::Base*` stored at +0x38 by `shared_count<Scene::Base>(Scene::Base*)`:
- The C2 constructor is V6 `0xE3CC8` / V7 `0xE1EB4`.
- Manager::sceneFactory calls it at V6 `0xE1150` / V7 `0xDF384`.
- It installs the control-block vptr at V6 `0xE3DF4` / V7 `0xE1FE0`.
- It stores the managed Scene pointer at control-block +0x38 at V6 `0xE3DFC` / V7 `0xE1FE8`.
- The Scene object type is bounded by the same five-way Manager factory: Boot, Title, Free, NetworkMenu and Game.

The exact raw +0x04 destructor word from each possible scene vtable is:

| Factory key | Scene class | Scene vptr V6 / V7 | Effective slot +0x04 V6 / V7 | Raw bytes V6 / V7 | Target V6 / V7 | Exact STABS target |
|---:|---|---|---|---|---|---|
| 0 | Boot | 0x1058B8 / 0x1038B8 | 0x1058BC / 0x1038BC | `84 EB 00 00 / 40 E2 00 00` | 0xEB84 / 0xE240 | `Scene::Boot::~Boot()` |
| 1 | Title | 0x105BE4 / 0x103BE4 | 0x105BE8 / 0x103BE8 | `C0 81 05 00 / AC 6C 05 00` | 0x581C0 / 0x56CAC | `Scene::Title::~Title()` |
| 2 | Free | 0x105C38 / 0x103C38 | 0x105C3C / 0x103C3C | `50 05 06 00 / 88 EE 05 00` | 0x60550 / 0x5EE88 | `Scene::Free::~Free()` |
| 3 | NetworkMenu | 0x1063B8 / 0x1043B8 | 0x1063BC / 0x1043BC | `40 D0 0B 00 / A8 B5 0B 00` | 0xBD040 / 0xBB5A8 | `Scene::NetworkMenu::~NetworkMenu()` |
| 4 | Game | 0x10590C / 0x10390C | 0x105910 / 0x103910 | `B4 4C 03 00 / C8 3B 03 00` | 0x34CB4 / 0x33BC8 | `Scene::Game::~Game()` |

All ten architecture-specific words resolve to exact destructor function starts. The five-object type set comes from the same Manager sceneFactory map proof recorded in `docs/FUNCTION_MANAGER_VTABLE_TARGET_NOTES.md`; it is not expanded to every Scene-derived embedded child vtable in the binary.

## 4. Final 23/23 object-vtable BX accounting

This closes all three remaining receiver-dependent sites in the 23-site object-vtable BX subset:

| BX owner/site | Receiver domain | Exact resolution |
|---|---|---|
| `sp_counted_base::destroy()` | six concrete Boost shared-control-block types | each vptr +0x04 is a concrete `sp_counted_impl_*` destructor |
| `boost::get_deleter<sp_ms_deleter<SoundEffect>>()` | custom `sp_counted_impl_pd<SoundEffect*, sp_ms_deleter<SoundEffect>>` | vptr +0x10 is that class's exact `get_deleter(type_info const&)` |
| `sp_counted_impl_p<Scene::Base>::dispose()` | five sceneFactory Scene classes | managed Scene vptr +0x04 is Boot/Title/Free/NetworkMenu/Game destructor |

**The object-vtable BX census is now 23/23 receiver- and target-resolved in ARMv6 and ARMv7; zero sites remain.** The separate Boost.Function manager, Boost `_mfi`, ALUT and startup BX categories are not part of this 23-site subset. The complete BLX-register instruction census remains 65/65 classified.

## 5. Reproduction

The original archive and universal Mach-O were materialized from the project Library. SHA-256 values match the retained source manifest. Six control-block vtable symbols were read from the Mach-O symbol table and their address points were confirmed by final `shared_count` constructor vptr stores. The raw +0x04 and +0x10 words were read from `__DATA,__const` and decoded as little-endian 32-bit pointers. The typed deleter receiver was verified by the `make_shared<SoundEffect>` → shared_ptr C2 → custom shared_count C2 → get_deleter call sequence. The Scene receiver for dispose() was verified through Manager::sceneFactory's Scene::Base shared_count construction, control-block +0x38 pointer storage, and the five sceneFactory vtables. Every target address was matched to the exact architecture-specific STABS catalogue.
