# Manager → Scene::Base vtable targets — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- All five concrete factory classes, their vtable address points and all twenty raw slot words were checked independently in both Mach-O architecture slices. Each raw word resolves to the exact architecture-matched STABS N_FUN entry.

## 1. The Manager scene map is factory-bounded

The Manager scene collection is an `unordered_map<int, shared_ptr<Scene::Base>>`, stored at `Manager+0x0C`. Its two scene-value construction paths both call `Manager::sceneFactory(int) const`:

| Caller | ARMv6 factory call | ARMv7 factory call | Map operation |
|---|---:|---:|---|
| `Manager::init()` | 0xE1F88 | 0xE0188 | initializes current scene key at `Manager+0x04` to 0, obtains `operator[]` entry, assigns returned `shared_ptr<Scene::Base>` |
| `Manager::startChangeScene(int)` | 0xE2118 | 0xE0318 | replaces the selected map entry with a newly returned factory `shared_ptr`; stores old scene key at `Manager+0x120` and new key at `Manager+0x04` |

A complete scan of both retained `__TEXT,__text` slices finds exactly these two direct callsites to `Manager::sceneFactory`. The start-game helper invoked for the Game factory branch configures the newly constructed Game object; it is not another scene-map insertion path.

The factory is a five-way switch on the integer supplied in its third argument:

| Factory key | Scene class | ARMv6 factory constructor call | ARMv7 factory constructor call |
|---:|---|---:|---:|
| 0 | `Scene::Boot` | 0xE1008 | 0xDF23C |
| 1 | `Scene::Title` | 0xE103C | 0xDF270 |
| 2 | `Scene::Free` | 0xE107C | 0xDF2B0 |
| 3 | `Scene::NetworkMenu` | 0xE10A8 | 0xDF2DC |
| 4 | `Scene::Game` | 0xE10D4 | 0xDF308 |

Factory and branch-table PCs:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| `sceneFactory` entry | 0xE0F74 | 0xDF1A8 |
| Selector comparison with 4 | 0xE0FCC | 0xDF200 |
| Indexed branch dispatch | 0xE0FD0 | 0xDF204 |
| Factory keys 0,1,2,3,4 table entries | 0xE0FD8 / 0xE0FDC / 0xE0FE0 / 0xE0FE4 / 0xE0FE8 | 0xDF20C / 0xDF210 / 0xDF214 / 0xDF218 / 0xDF21C |

This bounds the concrete dynamic Scene types that the Manager map can obtain through its two insertion paths. It avoids treating every embedded `Scene::*` vtable in the binary as a possible top-level Manager scene.

## 2. Factory constructor and vptr identities

Each factory call targets the corresponding C1 constructor thunk; the C1 thunk enters the matching C2 constructor. The listed vptr is the Itanium ABI address point, eight bytes after the `__ZTV` symbol.

| Factory key / class | C1 thunk V6 / V7 | C2 constructor V6 / V7 | `__ZTV` symbol V6 / V7 | Installed vptr address point V6 / V7 |
|---:|---|---|---|---|
| 0 — Boot | 0xEE80 / 0xE53C | 0xED40 / 0xE3FC | 0x1058B0 / 0x1038B0 | 0x1058B8 / 0x1038B8 |
| 1 — Title | 0x581BC / 0x56CA8 | 0x57C64 / 0x56768 | 0x105BDC / 0x103BDC | 0x105BE4 / 0x103BE4 |
| 2 — Free | 0x62234 / 0x60B10 | 0x61AE4 / 0x603E4 | 0x105C30 / 0x103C30 | 0x105C38 / 0x103C38 |
| 3 — NetworkMenu | 0xBCAB0 / 0xBB018 | 0xBC8C8 / 0xBAE30 | 0x1063B0 / 0x1043B0 | 0x1063B8 / 0x1043B8 |
| 4 — Game | 0x34CB0 / 0x33BC4 | 0x334D0 / 0x32400 | 0x105904 / 0x103904 | 0x10590C / 0x10390C |

## 3. Exact Manager callsites and the requested slots

The Manager gets the selected `shared_ptr<Scene::Base>` from the scene map, calls `boost::shared_ptr<Scene::Base>::operator->()`, then loads the returned object’s vptr from `[object]`. The virtual slot is loaded and invoked through `BLX`.

| Manager method | Slot | Function entry V6 / V7 | vptr load V6 / V7 | slot load V6 / V7 | BLX V6 / V7 |
|---|---:|---|---|---|---|
| `Manager::update()` | +0x08 | 0xE21A8 / 0xE03A8 | 0xE21EC / 0xE03EC | 0xE21F0 / 0xE03F0 | 0xE21F4 / 0xE03F4 |
| `Manager::draw() const` | +0x0C | 0xE11A8 / 0xDF3CC | 0xE11E0 / 0xDF404 | 0xE11E4 / 0xDF408 | 0xE11E8 / 0xDF40C |
| `Manager::touchBegin(CGPoint,CGPoint,int)` | +0x14 | 0xE141C / 0xDF640 | 0xE1474 / 0xDF698 | 0xE1480 / 0xDF6A4 | 0xE1488 / 0xDF6AC |
| `Manager::touchEnd(CGPoint,CGPoint,int)` | +0x1C | 0xE134C / 0xDF570 | 0xE13A4 / 0xDF5C8 | 0xE13B0 / 0xDF5D4 | 0xE13B8 / 0xDF5DC |

## 4. All raw slot words and concrete destinations

The words below were read from each listed vptr address in `__DATA,__const`, as little-endian 32-bit values. The target is the exact function-entry address from the same architecture’s STABS catalogue.

| Factory key / class | Virtual slot | Effective slot V6 / V7 | Raw word bytes V6 / V7 | Target V6 / V7 | Exact target |
|---:|---:|---|---|---|---|
| 0 — Boot | +0x08 | 0x1058C0 / 0x1038C0 | `40 EB 00 00` / `00 E2 00 00` | 0xEB40 / 0xE200 | `Scene::Boot::update()` |
| 0 — Boot | +0x0C | 0x1058C4 / 0x1038C4 | `50 EB 00 00` / `10 E2 00 00` | 0xEB50 / 0xE210 | `Scene::Boot::draw() const` |
| 0 — Boot | +0x14 | 0x1058CC / 0x1038CC | `E8 DB 00 00` / `B0 D2 00 00` | 0xDBE8 / 0xD2B0 | `Scene::Base::touchBegin(CGPoint,CGPoint,int)` |
| 0 — Boot | +0x1C | 0x1058D4 / 0x1038D4 | `FC DB 00 00` / `C4 D2 00 00` | 0xDBFC / 0xD2C4 | `Scene::Base::touchEnd(CGPoint,CGPoint,int)` |
| 1 — Title | +0x08 | 0x105BEC / 0x103BEC | `F4 6F 05 00` / `58 5B 05 00` | 0x56FF4 / 0x55B58 | `Scene::Title::update()` |
| 1 — Title | +0x0C | 0x105BF0 / 0x103BF0 | `BC 74 05 00` / `E4 5F 05 00` | 0x574BC / 0x55FE4 | `Scene::Title::draw() const` |
| 1 — Title | +0x14 | 0x105BF8 / 0x103BF8 | `7C 67 05 00` / `7C 53 05 00` | 0x5677C / 0x5537C | `Scene::Title::touchBegin(CGPoint,CGPoint,int)` |
| 1 — Title | +0x1C | 0x105C00 / 0x103C00 | `6C 71 05 00` / `A8 5C 05 00` | 0x5716C / 0x55CA8 | `Scene::Title::touchEnd(CGPoint,CGPoint,int)` |
| 2 — Free | +0x08 | 0x105C40 / 0x103C40 | `F8 F1 05 00` / `90 DB 05 00` | 0x5F1F8 / 0x5DB90 | `Scene::Free::update()` |
| 2 — Free | +0x0C | 0x105C44 / 0x103C44 | `68 10 06 00` / `6C F9 05 00` | 0x61068 / 0x5F96C | `Scene::Free::draw() const` |
| 2 — Free | +0x14 | 0x105C4C / 0x103C4C | `28 D7 05 00` / `70 C0 05 00` | 0x5D728 / 0x5C070 | `Scene::Free::touchBegin(CGPoint,CGPoint,int)` |
| 2 — Free | +0x1C | 0x105C54 / 0x103C54 | `C0 CB 05 00` / `54 B5 05 00` | 0x5CBC0 / 0x5B554 | `Scene::Free::touchEnd(CGPoint,CGPoint,int)` |
| 3 — NetworkMenu | +0x08 | 0x1063C0 / 0x1043C0 | `90 CB 0B 00` / `F8 B0 0B 00` | 0xBCB90 / 0xBB0F8 | `Scene::NetworkMenu::update()` |
| 3 — NetworkMenu | +0x0C | 0x1063C4 / 0x1043C4 | `58 C8 0B 00` / `C4 AD 0B 00` | 0xBC858 / 0xBADC4 | `Scene::NetworkMenu::draw() const` |
| 3 — NetworkMenu | +0x14 | 0x1063CC / 0x1043CC | `38 CB 0B 00` / `A0 B0 0B 00` | 0xBCB38 / 0xBB0A0 | `Scene::NetworkMenu::touchBegin(CGPoint,CGPoint,int)` |
| 3 — NetworkMenu | +0x1C | 0x1063D4 / 0x1043D4 | `B4 CA 0B 00` / `1C B0 0B 00` | 0xBCAB4 / 0xBB01C | `Scene::NetworkMenu::touchEnd(CGPoint,CGPoint,int)` |
| 4 — Game | +0x08 | 0x105914 / 0x103914 | `DC B9 03 00` / `6C A7 03 00` | 0x3B9DC / 0x3A76C | `Scene::Game::update()` |
| 4 — Game | +0x0C | 0x105918 / 0x103918 | `80 F9 03 00` / `58 E6 03 00` | 0x3F980 / 0x3E658 | `Scene::Game::draw() const` |
| 4 — Game | +0x14 | 0x105920 / 0x103920 | `C0 1D 02 00` / `10 10 02 00` | 0x21DC0 / 0x21010 | `Scene::Game::touchBegin(CGPoint,CGPoint,int)` |
| 4 — Game | +0x1C | 0x105928 / 0x103928 | `4C 15 03 00` / `64 05 03 00` | 0x3154C / 0x30564 | `Scene::Game::touchEnd(CGPoint,CGPoint,int)` |

## 5. Result and boundary

- The Manager map does not dispatch to an arbitrary class merely because it derives from `Scene::Base`. Its two scene-map insertion paths use the same five-way `sceneFactory`.
- Every one of the four Manager BLX slots now resolves for all five factory-created concrete scenes in ARMv6 and ARMv7: twenty raw slot words, forty architecture-specific word reads, all matched to exact STABS function entries.
- Boot inherits `Scene::Base::touchBegin/touchEnd`; Title, Free, NetworkMenu and Game provide their own begin/end handlers.
- This closes all four Manager entries at the receiver-class and raw slot-target level. It does not imply a particular runtime scene was active during a device session.
- The static 65/65 BLX-register instruction-classification count is unchanged.

## 6. Reproduction

The original archive, universal Mach-O and compressed STABS catalogue were materialized from the project Library. SHA-256 values match the retained source manifest. Manager's sceneFactory branch table and both callsites were checked in paired disassemblies. The five constructor calls were matched to exact C1/C2 STABS entries; vtable symbols identify the corresponding ABI address points. Every +0x08/+0x0C/+0x14/+0x1C word was then read from the matching slice's `__DATA,__const` and mapped by exact address to the STABS catalogue.


## Manager BX tail transfers — same factory-bounded Scene::Base receiver domain

The eight Manager non-LR BX sites use the same scene map and factory-bounded receiver set as the four BLX scene callbacks above. Each calls `unordered_map::at(Manager+0x04)` on the map at `Manager+0x0C`, obtains `Scene::Base*` via `shared_ptr::operator->()`, and then loads the indicated slot. The five scene vtables and raw target words for all eight methods (slots +0x18/+0x20/+0x24/+0x28/+0x2C/+0x30/+0x34/+0x3C) are recorded in `docs/FUNCTION_MANAGER_BX_TARGET_NOTES.md` and machine-readable `docs/FUNCTION_MANAGER_BX_TARGET_MANIFEST.json`. This keeps the BX receiver proof tied to the same five factory-created concrete classes and does not expand the dynamic type set.
