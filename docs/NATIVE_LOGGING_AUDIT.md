# Native logging and print-call audit

This is a call-site audit of the supplied universal Mach-O executable, compared in ARMv6 and ARMv7. It records direct output calls visible in the disassembly; it does not assume that every branch is reached during normal play.

## Output API inventory

| Direct output API | ARMv7 call sites | ARMv6 call sites | Result |
|---|---:|---:|---|
| NSLog | 102 | 102 | 64 functions in each slice; same function/call-count distribution |
| fprintf | 1 | 1 | Both are in the bundled ALUT error-reporting helper |
| printf / puts | 0 / 0 | 0 / 0 | No direct call sites found |

No dedicated symbol named print/printf appears in the retained application symbol list. The application's principal diagnostic output is Objective-C NSLog. The only C stdio output call found is fprintf in __alutSetError, which formats an OpenAL/ALUT diagnostic and is not a gameplay print routine.

## Touch-dispatch diagnostics

| Class / method | ARMv7 NSLog VA | ARMv6 NSLog VA | Message / guard |
|---|---:|---:|---|
| Game::childTouchBegin | 0x145EC | 0x15084 | childTouchBegin : Invalid Scene(%d); selected child pointer is null |
| Game::childTouchMove | 0x1440C | 0x14EA0 | childTouchMove : Invalid Scene(%d); selected child pointer is null |
| Game::childTouchEnd | 0x156A0 | 0x16194 | childTouchEnd : Invalid Scene(%d); selected child pointer is null |
| Game::childTouchCancel | 0x13BF0 | 0x14654 | NSLog on the null-child branch; its format text is not separately named in the recovered C-string pool |
| Menu::childTouchBegin | 0x8ADD4 | 0x8C728 | Menu::childTouchBegin : Invalid State(%d); selected child pointer is null |
| Menu::childTouchMove | 0x8AD38 | 0x8C68C | Menu::childTouchMove : Invalid State(%d); selected child pointer is null |
| Menu::childTouchEnd | 0x8AC94 | 0x8C5E8 | Menu::childTouchEnd : Invalid State(%d); selected child pointer is null |
| Menu::childTouchCancel | 0x8ABFC | 0x8C550 | NSLog on the null-child branch; no separate Cancel format string was found in the recovered C-string pool |

These are diagnostics, not safe fallbacks. Each wrapper checks whether the selected child-object pointer is zero and calls NSLog if so. It then falls through to load the object's vtable and dispatch the event without returning or substituting another target. A null target therefore remains an invalid invariant; the log itself does not recover the event.

The three explicit Game messages and three explicit Menu messages include the current process/state integer through the %d format argument. The Cancel wrappers also log on a null target, but their string objects are not assigned an invented message name here.

## Other application logging groups

The remaining NSLog calls are distributed across these native areas:

- Device/version and static initialization: IsDeviceOSVersionContain has 15 sites; two static-destructor functions contribute two more.
- Game state, map and battle diagnostics: getScrollQuantity (3), GetColIdx, GetSoldier, GetBaseNum, SetArmyAnim, GetUpParam, GetBaseSolPow, GetUnionParam, SetArmyMove, getUserBaseCountPos, getMapFileName, initBaseType, setBattleNotify, SetBaseUser, getDestVector, updateGamePlay, GameScene and GameSceneDraw.
- Result, file and resource handling: three Result text getters, ipl::File::readAllFile (2), BuyMap::createPrice, MapData::GetBaseNum and LoadMapData.
- Script and memory diagnostics: six Script handlers/dispatcher sites and SysMemory_Get (2).
- Animation and presentation: AttackAnimation/AttackAnimationList color/scale/state helpers (5), CharacterSelect, ItemEffect, ChangeBaseUser, TeamConfig and GameOver helpers.
- Battle/result UI and persistence: sendBattleResult (2), BattleNotify icon/arrow positions, FreeMapPurchase::load (11) and save (9), Achievement/Medal text helpers, and BuyMapAll::connect.

The ARMv6 and ARMv7 slices have the same direct NSLog count and the same functions/call-count distribution. Function addresses differ according to each slice's code layout; the input-dispatch call-site pairs above were checked individually in both slices.

## Interpretation limits

- An NSLog call site proves that a diagnostic can be emitted when its branch is reached; it does not prove that the branch occurs in a normal playthrough.
- A log message describing an invalid scene/state is evidence of a guard/diagnostic path, not evidence that the object is repaired or that the event is canceled.
- fprintf in __alutSetError belongs to the audio utility error path. Do not mix it with gameplay state output.
- Absence of direct printf/puts calls does not rule out output performed inside system libraries or indirect logging helpers; the finding is limited to direct calls in these executable slices.