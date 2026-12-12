# Event::Map name-ID vector table

Last updated: 2026-12-12

## Scope and evidence status

This note records the complete mode/map-keyed `vector<int>` lookup used by `Event::Map::getNameId(mode,mapIndex,field2)`. The method body, `Event::Map` constructor, all Story/Tutorial/Epilogue creators, all 19 dedicated Free Map creators, and the shared Free Map table were compared in the ARMv6 and ARMv7 slices of the supplied universal Mach-O.

**Confirmed in both slices:** lookup control flow, mode-1 direct/fallback key selection, all registered `(mode,mapIndex)` name-ID vectors, their lengths and values, and the negative-index sentinel. The vector lookup itself performs no `field2` length check. The remaining work is to evaluate every actual opcode-0/opcode-1 EventData record against this dictionary and verify the resulting name IDs against runtime mode/map/state/general-ID combinations.

Do not confuse this integer vector dictionary with the parallel `Event::Data` message/event-record dictionary used by `getMessageId()`.

## 1. Lookup algorithm

`Event::Map::getNameId(int mode,int mapIndex,int field2) const`:

```text
if field2 < 0:
    return -1

if mode == 3:
    key = (3, 0)
else if mode == 1:
    if 0 <= mapIndex <= 8:
        key = (1, 0)
    else if mapIndex == 9:
        key = (1, 9)
    else if 29 <= mapIndex <= 36 and (0xBF & (1 << (mapIndex - 29))) != 0:
        key = (1, mapIndex)
    else if 11 <= mapIndex <= 39 and (0x14007DE1 & (1 << (mapIndex - 11))) != 0:
        key = (1, mapIndex)
    else:
        key = (1, 99)
else:
    key = (mode, mapIndex)

return nameIdVectors.at(key)[field2]
```

The two mode-1 masks are literal native bit tests, not inferred range groupings:

- `0xBF` covers Free Map indexes 29, 30, 31, 32, 33, 34 and 36. Index 35 fails this test.
- `0x14007DE1` covers indexes 11, 16, 17, 18, 19, 21, 22, 23, 24, 25, 37 and 39 in the 11–39 branch.
- Remaining valid mode-1 map indexes use shared key `(1,99)`: 10, 12–15, 20, 26–28, 35 and 38.

The branch structure above describes the intended map-index domain 0–39 established by the launch path. Do not extrapolate new resource IDs or player-facing map names from values outside that domain.

`field2 < 0` is an explicit no-name sentinel and returns -1 before dictionary lookup. For nonnegative indexes, the method obtains the vector with the map's `.at(key)` operation and then indexes its storage directly at `field2`; there is no comparison against vector length before the integer load. A portable implementation must validate the key and index rather than reproducing unchecked out-of-bounds reads.

## 2. Story name-ID vectors — mode 0

Each key is `(0,StoryStageIndex)`. The vector index is `EventData.field2`; the value is the resolved numeric name/portrait ID before the already documented `EventText::getName()` map-specific overrides.

| Key | Length | Values by `field2` index (0…n-1) |
|---|---:|---|
| `(0,0)` | 5 | `[-1, 7, 0, 1, 8]` |
| `(0,1)` | 3 | `[-1, 0, 7]` |
| `(0,2)` | 4 | `[-1, 7, 0, 10]` |
| `(0,3)` | 8 | `[-1, 2, 9, 0, 7, 3, 9, 10]` |
| `(0,4)` | 5 | `[-1, 2, 3, 0, 7]` |
| `(0,5)` | 7 | `[-1, 7, 0, 2, 3, 1, 9]` |
| `(0,6)` | 7 | `[-1, 0, 1, 2, 9, 3, 10]` |
| `(0,7)` | 7 | `[-1, 3, 10, 0, 4, 5, 7]` |
| `(0,8)` | 11 | `[-1, 1, 3, 10, 0, 6, 6, 7, 10, 5, 4]` |
| `(0,9)` | 13 | `[-1, 0, 1, 6, 4, 5, 7, 10, 8, 7, 10, 8, 3]` |

These are ten distinct Story vectors. Do not reuse the Story0 vector for other stages or derive a table row from stage number.

## 3. Tutorial and Epilogue vectors

| Mode | Key | Length | Values |
|---:|---|---:|---|
| Tutorial (2) | `(2,0)` | 2 | `[-1, 7]` |
| Epilogue (3) | `(3,0)` | 2 | `[-1, 6]` |

`getNameId()` forces mode 3 to key `(3,0)`, regardless of the passed `mapIndex`. Tutorial uses the ordinary non-mode-1 key `(2,0)`.

## 4. Free Map vectors — mode 1

These vectors are registered for **Free Map selector 1**. They are not automatically shared by Network selector 5. `Game::addEventText()` forwards the current Game mode selector and map/stage index unchanged to `EventText::show()`; the EventText path in turn passes the stored mode to `Event::Map::getNameId()`. The constructor registers no `(5,mapIndex)` name-ID keys. The Network selector-5 path through GameScene/EventCtrl/Script message dispatch to EventText is now statically confirmed in both ARM slices; the selector remains 5 and requests `(5,mapIndex)` directly. Therefore the mode-1 vectors below must not be used to claim Network name resolution. Whether any particular live Network map/session dispatches an opcode 0/1 message, and the runtime failure behavior of the absent key, remain unverified. See section 7.

### 4.1 Shared 12-entry vector

All of these keys point to the same value sequence:

```text
[-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
```

| Keys | Creator methods |
|---|---|
| `(1,0)` | `createFreeOfStory()`; shared by mode-1 map indexes 0–8 |
| `(1,9)` | `createFree09()` |
| `(1,11)` | `createFree11()` |
| `(1,16)` | `createFree16()` |
| `(1,17)` | `createFree17()` |
| `(1,18)` | `createFree18()` |
| `(1,19)` | `createFree19()` |
| `(1,21)` | `createFree21()` |
| `(1,22)` | `createFree22()` |
| `(1,23)` | `createFree23()` |
| `(1,24)` | `createFree24()` |
| `(1,25)` | `createFree25()` |
| `(1,30)` | `createFree30()` |
| `(1,32)` | `createFree32()` |
| `(1,33)` | `createFree33()` |
| `(1,34)` | `createFree34()` |
| `(1,36)` | `createFree36()` |
| `(1,37)` | `createFree37()` |
| `(1,39)` | `createFree39()` |
| `(1,99)` | `createFreeNoEvent()`; shared fallback for mode-1 map indexes with no dedicated key |

`(1,9)` and the dedicated map keys deliberately have their own entries even when their vector values equal the shared 12-entry sequence. Keep the key routing and vector contents as separate facts.

### 4.2 Two extended vectors

| Key | Creator | Length | Values |
|---|---|---:|---|
| `(1,29)` | `createFree29()` | 14 | `[-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]` |
| `(1,31)` | `createFree31()` | 13 | `[-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]` |

Dedicated keys `(1,29)` and `(1,31)` have longer vectors than the shared table. They are the only two Free Map vectors in the recovered registration set with lengths greater than 12.

## 5. Constructor registration and paired-slice addresses

`Event::Map` constructor registers the Story0–9, Tutorial, Epilogue and Free Map creator set described above. The implementation and static tables are present in both thin Mach-O slices. Method entry addresses:

| Method | ARMv7 | ARMv6 |
|---|---:|---:|
| `Event::Map::getNameId(int,int,int) const` | `0x9E754` | `0xA017C` |
| `Event::Map::getMessageId(int,int,int) const` | `0x9E840` | `0xA0268` |
| `Event::Map` constructor | `0xAB6B0` | `0xAD0D8` |
| `createTutorial()` | `0x9F0CC` | `0xA0AF4` |
| `createEpilogue()` | `0x9EDCC` | `0xA07F4` |
| `createFreeNoEvent()` | `0xA7710` | `0xA9138` |
| `createFreeOfStory()` | `0xA7F50` | `0xA9978` |
| `createFree09()` | `0xA7148` | `0xA8B70` |
| `createFree29()` | `0xA4538` | `0xA5F60` |
| `createFree31()` | `0xA3B04` | `0xA552C` |

The other Free creator addresses are available from the symbol table and follow the same two-register key insertion pattern; the key/value assignments are tabulated in section 4. Story creator addresses and their constant-backed values are:

| Story method | ARMv7 | ARMv6 | Static vector V7 | Static vector V6 |
|---|---:|---:|---:|---:|
| `createStory0()` | `0x9E93C` | `0xA0364` | `0xFE94C` | `0x10094C` |
| `createStory1()` | `0xAB2B0` | `0xACCD8` | `0xFE940` | `0x100940` |
| `createStory2()` | `0xAAE60` | `0xAC888` | `0xFE930` | `0x100930` |
| `createStory3()` | `0xAA92C` | `0xAC354` | `0xFE910` | `0x100910` |
| `createStory4()` | `0xAA3D4` | `0xABDFC` | `0xFE8FC` | `0x1008FC` |
| `createStory5()` | `0xA9D9C` | `0xAB7C4` | `0xFE8E0` | `0x1008E0` |
| `createStory6()` | `0xA9718` | `0xAB140` | `0xFE8C4` | `0x1008C4` |
| `createStory7()` | `0xA9178` | `0xAABA0` | `0xFE8A8` | `0x1008A8` |
| `createStory8()` | `0xA8B34` | `0xAA55C` | `0xFE87C` | `0x10087C` |
| `createStory9()` | `0xA8504` | `0xA9F2C` | `0xFE848` | `0x100848` |

The three tables that use stack-built vectors were reconstructed from their constructor instructions and key-pair insert arguments. The ten Story tables are constant-backed. ARMv6 and ARMv7 produce identical Story vector words and identical Free vector values/keys.

## 6. Important boundaries and safety checks for the port

- `EventData.field2` is an index into the vector selected by `(mode,mapIndex)`. It is not itself the final name ID.
- `field2 < 0` means no name (`-1`) and returns before dictionary lookup.
- A nonnegative `field2` must be checked against the selected vector length before indexing in portable code. Native `getNameId()` does not perform that bounds check.
- The value returned by this lookup is then subject to the already documented `EventText::getName(field2,field1)` map-specific overrides. Do not fold those overrides into the raw vector tables.
- `getMessageId()` uses a separate map of `Event::Data` records with a parallel key-selection routine. Its table contents and command-text meaning are not these integer name-ID vectors.
- This note recovers every registered lookup vector, but it does not yet claim every actual command in the 66 terminating DAT map sections was paired with its runtime mode/map/state and successful vector index. That join is the next task.

Original universal executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. Numeric mappings are static ARMv6/ARMv7 evidence; human-facing character names are not inferred.

## 7. Network selector 5 — common EventText path reaches unregistered dictionary keys

The Network selector-5 route is now statically closed through the common Script/EventText path in both retained executable slices; it is not merely an inference from reuse of freemap.dat.

### Entry and dispatch

- ARMv7 Scene::Game::startNetworkGame() begins at 0x39C78. It writes selector 5 to Game +0xA7E4 at 0x39C94, copies the selected FreeModeData map ID to Game +0xA7E0, and later uses the common GameStart(false)/GameSceneInit path. Resource reuse remains freemap.dat; it does not normalize the selector.
- Scene::Game::GameScene() is ARMv7 0x387C8 / ARMv6 0x3998C. Its updateDialog() early-return is bypassed when selector == 5. Unless Game +0xA844 (process) equals 8, it calls Script::EventCtrl() at ARMv7 0x38810 / ARMv6 0x399D4.
- Script::EventCtrl() is ARMv7 0x73BF8 / ARMv6 0x7543C. It invokes ScriptFunc() and MessageFunc() and the relevant update handlers. ScriptFunc dispatches opcode 0 to messageScript() and opcode 1 to generalMessageScript(); both handlers call Game::addEventText(). This proves the selector-5 GameScene path can reach the same message producer when a loaded script dispatches one of those commands. It does not claim that every Network map or every session necessarily contains/triggers such a command.

### EventText preserves selector 5

- Game::addEventText() is ARMv7 0x146C4 / ARMv6 0x15164. If process != 7, it calls EventText::show() with the current Game selector and map ID, then sets process 7. Whether or not show() is called on that invocation, it calls EventText::add().
- EventText::show() is ARMv7 0x82E60 / ARMv6 0x84748. It stores the passed selector at EventText +0x1AC and map ID at +0x1B0 without mode normalization. It then calls getMessage(100) (V7 0x82EC4; V6 0x847AC).
- EventText::add() is ARMv7 0x85004 / ARMv6 0x86914; it pushes the four-word EventData and immediately calls change(). EventText::change() is ARMv7 0x8467C / ARMv6 0x85F88; it calls getMessage(field1) before the name lookup.

### Both dictionaries lack Network keys

Event::Map::Map() constructs two independent pair-keyed tables: pair<int,int> → vector<int> for name/portrait IDs and pair<int,int> → vector<Event::Data> for message records. Constructor addresses: ARMv7 0xAB6B0; ARMv6 0xAD0D8. In both slices, the full constructor call sequence is Story 0–9, FreeNoEvent, FreeOfStory, the dedicated Free Map creators, Tutorial, and Epilogue. There is no Network creator or mode-5 registration call.

The creators populate both tables. In the ARMv7 createStory0() body, the name-vector insertion is at 0x9EC38 and the Event::Data-vector insertion is at 0x9ECFC. The paired constructor/creator sequence is mirrored in ARMv6.

- Event::Map::getNameId() (V7 0x9E754 / V6 0xA017C) returns -1 immediately only when field2 < 0. For a nonnegative field2, selector 5 bypasses the mode-1/3 special routing and forms the direct key (5,mapId), then calls the name table's unordered_map::at().
- Event::Map::getMessageId() (V7 0x9E840 / V6 0xA0268) also sends selector 5 through the generic branch and forms (5,mapId), then calls the Event::Data table's unordered_map::at(). It has no Free Map mode-1 fallback for selector 5.
- Therefore both requested keys are absent from the constructor-populated tables. In the normal EventText path, show() tries the message dictionary with field 1 = 100 immediately; later change() also resolves the message before name. A negative EventData field2 can short-circuit getNameId(), but it cannot bypass the earlier message-dictionary lookup.

**Conclusion / evidence boundary:** this is a statically confirmed native missing-key lookup path for Network selector 5 in both ARMv6 and ARMv7. Do not silently alias it to Free Map selector 1, use (1,99), or invent a mode-5 vector. No live Network session or caught runtime exception has been captured; this note establishes the exact unregistered-key access path, not an observed crash.

The 597 Free Map opcode-1 DAT records remain analyzed only under ordinary Free Map selector 1. Their symbolic general-ID formulas and the eight archive-only TGS records are unchanged; do not reinterpret those rows as Network results.


## Portable EventText name-ID lookup — implemented and CI verified — 2026-12-12

The verified mode/map vectors and key-selection rules above now have a strict portable projection in `core/events/event_name_id_lookup.hpp`.

- Story modes 0 stages 0–9, Tutorial `(2,0)`, Epilogue forced `(3,0)`, every registered Free Map creator key, and Free Map fallback `(1,99)` are represented by typed immutable vectors.
- Both literal mode-1 bit masks (`0xBF` and `0x14007DE1`) are preserved in key selection. The two extended Free Map vectors remain lengths 14 (map 29) and 13 (map 31).
- Negative `field2` returns the distinct `no_name` sentinel `-1` before dictionary key lookup. Missing key, invalid Free Map launch-domain index, and out-of-range vector index have explicit distinct statuses; no portable out-of-bounds read is performed.
- `applyEventTextNameOverride()` preserves the separate `field1` and applies the five exact native override branches from the earlier table. Raw lookup ID and final post-override ID are both returned.
- Selector 5 remains an unregistered key `(5,mapId)`; there is no alias to selector 1 and no fabricated fallback.

The projection is wired into `ScriptEventTextRuntime::resolveNameIdAt()` and `resolveCurrentNameId()`. The current selection follows `touchSeekBar()`; lookup is derived from the exact raw four-word record and stored mode/map. It does not mutate EventData records, cached raw words, or suspend snapshot layout. Through `GameEngineRuntime::eventTextRuntime()`, the engine-owned EventText object exposes the same derived resolution.

Strict tests cover every Story vector element and all 40 Free Map key routes, Tutorial/Epilogue, fallback, extended vectors, no-name sentinel, invalid/missing/out-of-range keys, all map overrides, current record, seek-bar selection, selector-5 missing key and EventText::end availability.

GitHub Actions [#2033](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917654603) passed exact main SHA `3b4b833659e71e77950473383daae93340b1ff93`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs report `[PASS] 7 EventText name-ID lookup test groups`, `[PASS] 13 Script EventText runtime tests`, and `[PASS] 43 GameEngineRuntime test groups`.

**Boundary:** this implements numeric name-ID resolution and numeric name overrides only. It does not implement `getMessageId()` / the separate `Event::Data` message dictionary, localized strings, face texture creation, or rendering. The complete message-dictionary vectors and registrations are not tabulated in this note; do not infer them from the name-ID vectors.

