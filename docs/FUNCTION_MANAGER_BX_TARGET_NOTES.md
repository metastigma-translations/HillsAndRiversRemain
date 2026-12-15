# Manager → Scene::Base BX tail-transfer targets — ARMv6 / ARMv7

Date: 2026-12-15

## Source identity and receiver domain

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- The Manager receiver is the `Scene::Base*` returned by `boost::shared_ptr<Scene::Base>::operator->()` from the scene map at `Manager+0x0C`.
- The map is populated only through `Manager::sceneFactory(int) const`, from `Manager::init()` and `Manager::startChangeScene(int)`; the five concrete factory types and constructor-backed vptrs are recorded in `docs/FUNCTION_MANAGER_VTABLE_TARGET_NOTES.md`.
- The actual vtable words below were read from the original Mach-O `__DATA,__const` section for both slices and matched by address to exact STABS function entries.

The receiver domain is therefore bounded to these five concrete scene classes:

| Factory key | Class | Vptr V6 / V7 |
|---:|---|---|
| 0 | `Scene::Boot` | `0x1058B8 / 0x1038B8` |
| 1 | `Scene::Title` | `0x105BE4 / 0x103BE4` |
| 2 | `Scene::Free` | `0x105C38 / 0x103C38` |
| 3 | `Scene::NetworkMenu` | `0x1063B8 / 0x1043B8` |
| 4 | `Scene::Game` | `0x10590C / 0x10390C` |

## 1. Eight Manager callsites and argument/guard behavior

Each method obtains the current-scene map entry by passing the address of `Manager+0x04` as the key to `unordered_map::at()`, calls `shared_ptr<Scene::Base>::operator->()`, loads the returned object's vptr and tail-transfers through the specified slot with `BX r3`.

| Owner | Entry V6 / V7 | Slot | Vptr load V6 / V7 | Slot load V6 / V7 | BX V6 / V7 |
|---|---|---:|---|---|---|
| `Manager::connectFailed()` | 0xE11F0 / 0xDF414 | +0x34 | 0xE120C / 0xDF430 | 0xE1210 / 0xDF434 | 0xE1218 / 0xDF43C |
| `Manager::connected()` | 0xE121C / 0xDF440 | +0x30 | 0xE1238 / 0xDF45C | 0xE123C / 0xDF460 | 0xE1244 / 0xDF468 |
| `Manager::setDispType(int)` | 0xE1248 / 0xDF46C | +0x3C | 0xE126C / 0xDF48C | 0xE1270 / 0xDF490 | 0xE1278 / 0xDF49C |
| `Manager::addRestoreTransaction(NSString*)` | 0xE127C / 0xDF4A0 | +0x2C | 0xE1298 / 0xDF4BC | 0xE129C / 0xDF4C0 | 0xE12A4 / 0xDF4C8 |
| `Manager::addFailedTransaction(NSString*, NSString*)` | 0xE12A8 / 0xDF4CC | +0x28 | 0xE12CC / 0xDF4EC | 0xE12D0 / 0xDF4F0 | 0xE12D8 / 0xDF4FC |
| `Manager::addCompleteTransaction(NSString*)` | 0xE12DC / 0xDF500 | +0x24 | 0xE1300 / 0xDF524 | 0xE1304 / 0xDF528 | 0xE130C / 0xDF530 |
| `Manager::touchCancel()` | 0xE1310 / 0xDF534 | +0x20 | 0xE133C / 0xDF560 | 0xE1340 / 0xDF564 | 0xE1348 / 0xDF56C |
| `Manager::touchMove(vector<pair<CGPoint,CGPoint>> const&)` | 0xE13CC / 0xDF5F0 | +0x18 | 0xE1408 / 0xDF62C | 0xE140C / 0xDF630 | 0xE1418 / 0xDF63C |

### Arguments and state guards

- `connectFailed()` and `connected()` dispatch without an additional argument.
- `setDispType(int)` saves the incoming r1 value to r4 across map lookup and restores it to r1 immediately before the virtual tail transfer.
- `addRestoreTransaction(NSString*)` resolves slot +0x2C to `restoreTransaction()`; the string argument is not forwarded to that no-argument target. The map-key setup overwrites r1 and no saved copy is restored.
- `addFailedTransaction(NSString*, NSString*)` preserves the second NSString* from r2 in r4 and restores it to r1 for `failedTransaction(NSString*)`; the first argument is not forwarded by this virtual tail call.
- `addCompleteTransaction(NSString*)` first calls `Manager::bought(NSString*)` with the input argument, then performs the scene-map lookup and dispatches no-argument `completeTransaction()`.
- `touchCancel()` dispatches only if `Manager+0x11C == -1`; otherwise it returns before map lookup.
- `touchMove(vector const&)` requires both `Manager+0x40 == 0` and `Manager+0x11C == -1`; either failed guard returns before map lookup. The vector const& is saved in r4 and restored to r1 before tail transfer.

## 2. Raw vtable targets for all five factory scene classes

For each row, the slot address equals the constructor-established vptr plus the stated offset. “Raw word” is the four little-endian bytes as stored in `__DATA,__const`; “target” is the decoded pointer and exact STABS function name.

### Slot 0x18

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058D0 / 0x1038D0` | `F8 DB 00 00 / C0 D2 00 00` | `0xDBF8 / 0xD2C0` | `Scene::Base::touchMove(std::vector<std::pair<CGPoint, CGPoint>, std::allocator<std::pair<CGPoint, CGPoint> > > const&)` |
| 1 — Title | `0x105BFC / 0x103BFC` | `14 66 05 00 / 2C 52 05 00` | `0x56614 / 0x5522C` | `Scene::Title::touchMove(std::vector<std::pair<CGPoint, CGPoint>, std::allocator<std::pair<CGPoint, CGPoint> > > const&)` |
| 2 — Free | `0x105C50 / 0x103C50` | `24 D1 05 00 / 88 BA 05 00` | `0x5D124 / 0x5BA88` | `Scene::Free::touchMove(std::vector<std::pair<CGPoint, CGPoint>, std::allocator<std::pair<CGPoint, CGPoint> > > const&)` |
| 3 — NetworkMenu | `0x1063D0 / 0x1043D0` | `0C CB 0B 00 / 74 B0 0B 00` | `0xBCB0C / 0xBB074` | `Scene::NetworkMenu::touchMove(std::vector<std::pair<CGPoint, CGPoint>, std::allocator<std::pair<CGPoint, CGPoint> > > const&)` |
| 4 — Game | `0x105924 / 0x103924` | `D8 15 02 00 / 78 08 02 00` | `0x215D8 / 0x20878` | `Scene::Game::touchMove(std::vector<std::pair<CGPoint, CGPoint>, std::allocator<std::pair<CGPoint, CGPoint> > > const&)` |

### Slot 0x20

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058D8 / 0x1038D8` | `0C DC 00 00 / D4 D2 00 00` | `0xDC0C / 0xD2D4` | `Scene::Base::touchCancel()` |
| 1 — Title | `0x105C04 / 0x103C04` | `38 65 05 00 / 64 51 05 00` | `0x56538 / 0x55164` | `Scene::Title::touchCancel()` |
| 2 — Free | `0x105C58 / 0x103C58` | `08 B7 05 00 / A8 A0 05 00` | `0x5B708 / 0x5A0A8` | `Scene::Free::touchCancel()` |
| 3 — NetworkMenu | `0x1063D8 / 0x1043D8` | `0C DC 00 00 / D4 D2 00 00` | `0xDC0C / 0xD2D4` | `Scene::Base::touchCancel()` |
| 4 — Game | `0x10592C / 0x10392C` | `78 46 01 00 / 10 3C 01 00` | `0x14678 / 0x13C10` | `Scene::Game::touchCancel()` |

### Slot 0x24

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058DC / 0x1038DC` | `10 DC 00 00 / D8 D2 00 00` | `0xDC10 / 0xD2D8` | `Scene::Base::completeTransaction()` |
| 1 — Title | `0x105C08 / 0x103C08` | `10 DC 00 00 / D8 D2 00 00` | `0xDC10 / 0xD2D8` | `Scene::Base::completeTransaction()` |
| 2 — Free | `0x105C5C / 0x103C5C` | `14 A9 05 00 / FC 92 05 00` | `0x5A914 / 0x592FC` | `Scene::Free::completeTransaction()` |
| 3 — NetworkMenu | `0x1063DC / 0x1043DC` | `10 DC 00 00 / D8 D2 00 00` | `0xDC10 / 0xD2D8` | `Scene::Base::completeTransaction()` |
| 4 — Game | `0x105930 / 0x103930` | `10 DC 00 00 / D8 D2 00 00` | `0xDC10 / 0xD2D8` | `Scene::Base::completeTransaction()` |

### Slot 0x28

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058E0 / 0x1038E0` | `14 DC 00 00 / DC D2 00 00` | `0xDC14 / 0xD2DC` | `Scene::Base::failedTransaction(NSString*)` |
| 1 — Title | `0x105C0C / 0x103C0C` | `14 DC 00 00 / DC D2 00 00` | `0xDC14 / 0xD2DC` | `Scene::Base::failedTransaction(NSString*)` |
| 2 — Free | `0x105C60 / 0x103C60` | `A4 A8 05 00 / 98 92 05 00` | `0x5A8A4 / 0x59298` | `Scene::Free::failedTransaction(NSString*)` |
| 3 — NetworkMenu | `0x1063E0 / 0x1043E0` | `14 DC 00 00 / DC D2 00 00` | `0xDC14 / 0xD2DC` | `Scene::Base::failedTransaction(NSString*)` |
| 4 — Game | `0x105934 / 0x103934` | `14 DC 00 00 / DC D2 00 00` | `0xDC14 / 0xD2DC` | `Scene::Base::failedTransaction(NSString*)` |

### Slot 0x2C

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058E4 / 0x1038E4` | `18 DC 00 00 / E0 D2 00 00` | `0xDC18 / 0xD2E0` | `Scene::Base::restoreTransaction()` |
| 1 — Title | `0x105C10 / 0x103C10` | `18 DC 00 00 / E0 D2 00 00` | `0xDC18 / 0xD2E0` | `Scene::Base::restoreTransaction()` |
| 2 — Free | `0x105C64 / 0x103C64` | `94 A6 05 00 / BC 90 05 00` | `0x5A694 / 0x590BC` | `Scene::Free::restoreTransaction()` |
| 3 — NetworkMenu | `0x1063E4 / 0x1043E4` | `18 DC 00 00 / E0 D2 00 00` | `0xDC18 / 0xD2E0` | `Scene::Base::restoreTransaction()` |
| 4 — Game | `0x105938 / 0x103938` | `18 DC 00 00 / E0 D2 00 00` | `0xDC18 / 0xD2E0` | `Scene::Base::restoreTransaction()` |

### Slot 0x30

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058E8 / 0x1038E8` | `1C DC 00 00 / E4 D2 00 00` | `0xDC1C / 0xD2E4` | `Scene::Base::connected()` |
| 1 — Title | `0x105C14 / 0x103C14` | `1C DC 00 00 / E4 D2 00 00` | `0xDC1C / 0xD2E4` | `Scene::Base::connected()` |
| 2 — Free | `0x105C68 / 0x103C68` | `34 A8 05 00 / 34 92 05 00` | `0x5A834 / 0x59234` | `Scene::Free::connected()` |
| 3 — NetworkMenu | `0x1063E8 / 0x1043E8` | `1C DC 00 00 / E4 D2 00 00` | `0xDC1C / 0xD2E4` | `Scene::Base::connected()` |
| 4 — Game | `0x10593C / 0x10393C` | `1C DC 00 00 / E4 D2 00 00` | `0xDC1C / 0xD2E4` | `Scene::Base::connected()` |

### Slot 0x34

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058EC / 0x1038EC` | `20 DC 00 00 / E8 D2 00 00` | `0xDC20 / 0xD2E8` | `Scene::Base::connectFailed()` |
| 1 — Title | `0x105C18 / 0x103C18` | `20 DC 00 00 / E8 D2 00 00` | `0xDC20 / 0xD2E8` | `Scene::Base::connectFailed()` |
| 2 — Free | `0x105C6C / 0x103C6C` | `C4 A7 05 00 / D0 91 05 00` | `0x5A7C4 / 0x591D0` | `Scene::Free::connectFailed()` |
| 3 — NetworkMenu | `0x1063EC / 0x1043EC` | `20 DC 00 00 / E8 D2 00 00` | `0xDC20 / 0xD2E8` | `Scene::Base::connectFailed()` |
| 4 — Game | `0x105940 / 0x103940` | `20 DC 00 00 / E8 D2 00 00` | `0xDC20 / 0xD2E8` | `Scene::Base::connectFailed()` |

### Slot 0x3C

| Scene factory class | Effective slot V6 / V7 | Raw word V6 / V7 | Target V6 / V7 | Exact STABS target |
|---|---|---|---|---|
| 0 — Boot | `0x1058F4 / 0x1038F4` | `2C DC 00 00 / F4 D2 00 00` | `0xDC2C / 0xD2F4` | `Scene::Base::setDispType(int)` |
| 1 — Title | `0x105C20 / 0x103C20` | `2C DC 00 00 / F4 D2 00 00` | `0xDC2C / 0xD2F4` | `Scene::Base::setDispType(int)` |
| 2 — Free | `0x105C74 / 0x103C74` | `48 22 06 00 / 20 0B 06 00` | `0x62248 / 0x60B20` | `Scene::Free::setDispType(int)` |
| 3 — NetworkMenu | `0x1063F4 / 0x1043F4` | `2C DC 00 00 / F4 D2 00 00` | `0xDC2C / 0xD2F4` | `Scene::Base::setDispType(int)` |
| 4 — Game | `0x105948 / 0x103948` | `2C DC 00 00 / F4 D2 00 00` | `0xDC2C / 0xD2F4` | `Scene::Base::setDispType(int)` |

## 3. Conclusions and boundary

- All eight Manager object-vtable BX sites are resolved across the complete five-class sceneFactory receiver domain.
- This is forty raw slot words in each architecture slice (eight slot offsets × five vtable classes), eighty architecture-specific reads total.
- The concrete targets include inherited `Scene::Base` implementations and class overrides. Free overrides all eight; Title overrides touchMove/touchCancel; NetworkMenu overrides touchMove; Game overrides touchMove/touchCancel; the other listed targets inherit Base where the raw word confirms the Base entry.
- `touchCancel` and `touchMove` are conditional dispatches, not unconditional forwards; the guard fields are recorded above.
- This resolves eight more of the 23 object-vtable BX sites and advances the receiver-resolved count from 12/23 to 20/23. Three other object-vtable BX sites remain receiver-dependent: the Boost shared-count destroy, SoundEffect get_deleter, and Scene::Base counted-implementation dispose paths.
- The independent 65/65 BLX-register classification is unchanged.

## 4. Reproduction

The original archive and universal Mach-O were materialized from the project Library. The universal binary SHA-256 matches the retained source manifest. The ARMv6 and ARMv7 `__DATA,__const` vtable address points were derived from the constructor-backed `__ZTV` symbols recorded in the Manager scene-factory note. Each of the 40 effective slot addresses per architecture was read as a little-endian 32-bit word and the resulting pointer matched to an exact `address_hex` row in `FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz`. The eight function entries and the vptr/slot/BX instruction PCs were checked against the paired disassemblies.
