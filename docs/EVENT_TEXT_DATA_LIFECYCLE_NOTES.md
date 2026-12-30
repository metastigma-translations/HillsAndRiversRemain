# Scene::EventText::EventData lifecycle and field use

Last updated: 2026-12-12

## Scope and evidence status

This note covers the four 32-bit words in each 16-byte `Scene::EventData` record held by `Scene::EventText` at object offset `+0x04`. The complete raw-word suspend encoding is already documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10; this note does not repeat that serialization layout.

**Confirmed in ARMv6 and ARMv7:** the two record producers, the complete `add → change → render/text lookup` path, all registered `Event::Map::getNameId` vectors and their mode/map key routing, field-specific consumers, seek-bar selection, update/skip separation, and vector cleanup. Field roles below are behavioral labels, not recovered source member names. The actual DAT corpus join is now in `EVENT_NAME_ID_CORPUS_AUDIT.md`: all 839 opcode-0 records with proven runtime modes are resolved; opcode-1 records with user-selected FreeModeData generals remain symbolic except for the one section whose SetRegulation header supplies those IDs.

## 1. Record representation and lifecycle

`Scene::EventData` is a trivial four-`int32` aggregate with a 16-byte stride. No independent constructor or destructor was found. The owning vector is `EventText +0x04` (`begin/end/capacity` at `+0x04/+0x08/+0x0C`).

| Operation | ARMv7 | ARMv6 | Confirmed behavior |
|---|---:|---:|---|
| `EventText` constructor | `0x83F08` | `0x85810` | Sets vector begin/end/capacity to null; seeds the four cached raw words `+0x1D8..+0x1E4` to -1. |
| `EventText::add(int,int,int,int)` | `0x85004` | `0x86914` | Clears its transient marker, constructs one four-word record, `push_back`s 16 bytes, then calls `change(back())`. |
| `EventText::change(const EventData&)` | `0x8467C` | `0x85F88` | Selects render route, resolves text/name/face, and updates the current presentation/cache. |
| `EventText::touchSeekBar(const CGPoint&)` | `0x8496C` | `0x86278` | Selects an existing vector element by index and calls `change`; does not edit the selected record. |
| `EventText::update()` | `0x84494` | `0x85D9C` | Advances reveal/fade and the current text-page queue, not the EventData vector. |
| `EventText::draw()` | `0x83D98` | `0x856A0` | Dispatches the current dialogue rendering route using cached field 0. |
| `EventText::end()` | `0x83ED0` | `0x857D8` | Sets vector end pointer equal to begin pointer, making its logical size zero while retaining allocation capacity. |
| `EventText` destructor | `0x4EFD8` | `0x502F8` | Destroys the vector and its allocation. |

`Game::addEventText(int,int,int,int)` is the owner-facing adapter (ARMv7 `0x146C4`, ARMv6 `0x15164`). If Game process is not 7, it first calls `EventText::show(mode,mapIndex)` and sets process 7; it then imports `Script::isSkipable()` into the EventText skip flag and calls `EventText::add`. If process is already 7 it does not call `show` again. `Game::endEventScene()` (V7 `0x1469C`, V6 `0x1513C`) is the direct caller of `EventText::end()` and also resets Game dialog mode.

`EventText::show()` stores mode selector at `+0x1AC`, stores the current map/stage index at `+0x1B0` (invalidating the cached face/name key when that index changes), and sets the current record cursor `+0xCC` to the current vector size. It does not clear or reconstruct the vector. The actual emptying boundary is `end()`, not `show()`.

## 2. Four fields — confirmed behavioral roles

| EventData word | Confirmed role | Native downstream use |
|---:|---|---|
| 0 (`+0x00`) | **Dialogue render route** | Copied to `EventText +0x30`; `draw()` routes 0 to left-side rendering, 1 to right-side rendering, and other values to the ordinary message layout. |
| 1 (`+0x04`) | **Message key and secondary name-override selector** | Copied to `EventText +0x34`; passed to `getMessage()`. Also passed as the second argument to `getName()`, where map-specific branches can override the computed name ID. |
| 2 (`+0x08`) | **Name/portrait lookup key** | Passed to `Event::Map::getNameId(mode,mapIndex,field2)`; used as the name/portrait texture-cache key at `EventText +0x1E0`. |
| 3 (`+0x0C`) | **Face-atlas coordinate selector** | Passed as the first explicit argument to `getFaceCoord(field3,nameId)` to calculate a portrait texture sub-rectangle for low name IDs. For name IDs above 6, that helper uses the regular grid calculation and does not use this argument. |

Keep these names as behavioral descriptions, not C++ member names. Field 1 and field 2 are not interchangeable: field 1 chooses the message and affects special name overrides; field 2 is the primary `getNameId` selector and the cache key.

## 3. Exact change and lookup order

`change(record)` performs the following order in both slices:

1. Load field 0 and store it at `EventText +0x30`.
2. Load field 1 and store it at `EventText +0x34`.
3. Call `getMessage(field1)`. It calls `Event::Map::getMessageId(mode +0x1AC, mapIndex +0x1B0, field1)`, then resolves the localized message text and prepares the text-page queue.
4. Independently call `Event::Map::getNameId(mode +0x1AC, mapIndex +0x1B0, field2)`.
5. Compare field 2 against cached key `EventText +0x1E0`. If equal, reuse the existing name/face texture. If different, call `getName(field2,field1)`, create the name texture, and update the texture cache using the `getNameId` result.
6. Call `getFaceCoord(field3,nameId)` for the newly selected texture where the name ID is nonnegative, then pass the returned rectangle to `Texture::setCoord()`.
7. Copy all four raw words to `EventText +0x1D8/+0x1DC/+0x1E0/+0x1E4`.

Important argument order: the `change()` call is `getName(field2, field1)`, not `getName(field1, field2)`. `getName()` itself calls `getNameId()` using its **first** argument and uses the **second** argument only in the special map-specific override branches described below.

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `getMessage(int)` | `0x828F4` | `0x841C4` |
| `getName(int,int)` | `0x8276C` | `0x8403C` |
| `getFaceCoord(int,int)` | `0x820DC` | `0x839AC` |
| `EventText::change()` field/cache writes | `0x846CC–0x8491C` | `0x85FD8–0x86224` |

## 4. Map-specific name-ID overrides

`getName(first,second)` first obtains `nameId = Event::Map::getNameId(mode,mapIndex,first)`. It then applies these exact overrides:

| `Game/EventText mapIndex` | Condition on second argument (EventData field 1) | Result |
|---:|---|---:|
| 7 | second is 17 or 15 | force name ID 17 |
| 8 | second is 8 or 6 | force name ID 16 |
| 9 | computed name ID is 7 / 10 / 8 | remap to 13 / 14 / 15 respectively |
| 29 | computed name ID is 9 | remap to 12 |
| 31 | second is 115 or 113 | force name ID 15 |

All other paths use the computed `getNameId` result unchanged. These are native numeric predicates; do not infer localized character names from the numbers alone.

`getFaceCoord(field3,nameId)` has two branches. For `nameId <= 6`, it reads a small static coordinate table and combines the table entry with field 3 to form the sub-rectangle. For `nameId > 6`, it derives a regular grid location from `nameId - 7`; field 3 is not used in that branch. Both ARMv6 and ARMv7 face-coordinate tables and the low/high grid formula are now decoded in section 8. The remaining open item is the mode/map-specific getNameId result for each real EventData record, not the face-coordinate arithmetic.

## 5. Producer census — exactly two direct EventData producer paths

`Game::addEventText()` has two direct in-image callers in each retained executable slice. Both create the same four-word EventData record, but their argument expressions differ:

| EventData field | Opcode 0 `messageScript` | Opcode 1 `generalMessageScript` |
|---:|---|---|
| 0 | unsigned command byte `+3` | unsigned command byte `+3` |
| 1 | unsigned command byte `+1` | unsigned command byte `+1` + active `STATE_DATA +0x14` general ID |
| 2 | signed command byte `+6` | general ID + 1 |
| 3 | unsigned command byte `+4` | unsigned command byte `[+6 + generalId]` + `generalOffset[generalId]` |

| Producer / call | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::messageScript` → `Game::addEventText` | `0x6F6B8` | `0x70EE4` |
| `Script::generalMessageScript` → `Game::addEventText` | `0x6F70C` | `0x70F38` |

The `generalOffset` lookup is the static table already recorded in `MAP_EVENT_NOTES.md`; retain its dynamic `[+6 + generalId]` string access and do not replace it with a fixed offset. This note does not merge EventData with the 30-byte DAT event descriptor or its nested command strings: they are different structures with different lifecycles.

## 6. Non-mutating navigation and presentation

- `touchSeekBar()` uses the vector size and 16-byte stride to select a record, writes the selected index to `EventText +0xCC`, and calls `change(&records[index])`. It changes the selected record, not its contents or vector length.
- `update()` advances the current reveal/animation and the queue of text-page strings. It does not advance, rewrite, or erase the EventData vector.
- `skip()` / skip-button paths advance or discard the text-page queue and presentation state; they are not an EventData deletion operation.
- The only observed EventData logical clear is `end()`, which sets `end = begin`. `show()` sets the cursor to `vector.size()` but leaves the vector itself intact.
- `change()` mirrors all four raw words to `+0x1D8..+0x1E4`; among these four cached words, the only direct later read in the EventText implementation is `+0x1E0`, used as the field-2 name/face texture cache key. The other three are retained as last-record values but no further direct EventText consumer was identified in the traced method set.

## 7. Persistence boundary and porting rules

The EventText suspend getter/setter copies four words per EventData record in vector order. This serialization is already fully mapped in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10; no semantic conversion, clamping, or field reordering is performed by that component.

Porting rules:

- Preserve the exact 16-byte record and original four argument order.
- Keep field 1 and field 2 separate; the `getName(field2,field1)` order is significant.
- Preserve signedness at the two opcode producers: opcode 0 field 2 comes from a signed byte; the remaining source bytes are unsigned before widening.
- Keep field 3 raw. The face-atlas calculation is only partially decoded for IDs `<=6`; do not invent a default or normalize unknown values.
- Keep EventData records until `end()`; text skip/update is not record deletion.
- Preserve the raw four-word suspend round-trip unchanged.

Original universal executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. Findings are static ARMv6/ARMv7 code evidence, not live-device dialogue captures.

## 8. Face-coordinate table and producer-domain evidence

### 8.1 ARMv7 low-name-ID branch — confirmed table and arithmetic

Scene::EventText::getFaceCoord(int field3, int nameId) const is ARMv7 0x820DC. For nameId <= 6, the function indexes a seven-word table at 0xFE73C:

```text
offsetByNameId = [0, 5, 10, 15, 24, 29, 34]
delta = field3 - offsetByNameId[nameId]
x = delta % 2
y = trunc_toward_zero(delta / 2)
```

The V7 table words are identical to the first seven values of the separate 12-word generalOffset table, but it is a distinct address/use site. The output rectangle width/height constants are raw IEEE-754 binary32 0x3EFDFEFE (0.496086061000824) and 0x3E940000 (0.2890625). The method writes the computed x/y to the output rectangle and these constants to its width/height. Negative delta is possible; preserve C/C++ signed division truncation and signed remainder rather than using floor division or a positive modulo helper.

ARMv7 instructions:
- compare nameId against 6: 0x820DC;
- low branch table pointer materialization and load: 0x82138–0x8214C;
- delta = field3 - table[nameId]: 0x82154;
- signed quotient/remainder calculation: 0x82158–0x8216C;
- float constants / rectangle write: 0x82148–0x8218C;
- width/height literals: 0x82194 / 0x82198.

### 8.2 ARMv6 low-name-ID branch — same table and formula confirmed

Scene::EventText::getFaceCoord(int,int) const begins at ARMv6 0x839AC. Its low-ID branch uses the literal 0x0007CD20 at 0x83A6C and adds it to the architectural PC value 0x83A1C at the ADD instruction 0x83A14. The resulting address is **0x0010073C** (0x83A1C + 0x7CD20), not 0x0010493C. Mach-O maps 0x0010073C into ARMv6 __TEXT,__const. The seven words there are [0,5,10,15,24,29,34], exactly matching the ARMv7 table at 0xFE73C. No relocation is required: the literal is a PC-relative displacement to that table.

The V6 load/subtract/integer sequence is:
- function compare: 0x839AC;
- table literal: 0x83A6C; PC-relative ADD: 0x83A14; computed table base: 0x10073C;
- indexed table load: 0x83A18;
- delta = field3 - table[nameId]: 0x83A24;
- signed quotient/remainder calculation: 0x83A28–0x83A3C;
- float conversion/multiplication and CGRect writes: 0x83A40–0x83A5C;
- width/height literals: 0x83A64 / 0x83A68.

This closes the supposed V6/V7 table mismatch. Both slices use the same seven offsets and the same dimensions/arithmetic.

### 8.3 Unified low-ID and high-ID grid formula — ARMv6/ARMv7 confirmed

Both slices use the same output dimensions:
- width = binary32 0x3EFDFEFE (0.496086061000824);
- height = binary32 0x3E940000 (0.2890625).

The resulting CGRect is formed from one integer grid coordinate pair:

```text
if nameId <= 6:
    delta = field3 - offsetByNameId[nameId]   # [0,5,10,15,24,29,34]
else:
    delta = nameId - 7

x = trunc_remainder(delta, 2) * width
 y = trunc_toward_zero(delta / 2) * height
rect = (x, y, width, height)
```

In the low-ID branch, field 3 selects the atlas subcell relative to the name-specific base offset. In the high-ID branch, field 3 is not read; nameId-7 directly selects the regular two-column cell. The high-ID branch is confirmed at ARMv7 0x820E8–0x82134 and ARMv6 0x839B8–0x839FC; both load the same width/height constants and scale the two integer coordinates identically. Because nameId > 6, delta in that branch is nonnegative. For the low-ID branch delta can be negative, so preserve native signed division truncation and signed remainder.

### 8.4 Producer domains and lookup boundary

Opcode 0 field 3 is direct unsigned cmd[4]. The 1,550 supplied command strings produce the domain and frequency listed in MAP_EVENT_NOTES.md immediately after the opcode-1 census.

Opcode 1 field 3 is cmd[6 + STATE_DATA[state].generalId] + generalOffset[generalId]. The 605 resulting command strings have length 13. Conditional field-3 domains for general IDs 0–6 are tabulated in that census. In tgs2009_map.dat section 13, the loaded general IDs [0,10,9,8] cause six opcode-1 commands to compute dynamic indexes 16, 15, and 14, beyond the 13-byte command strings; this native read is not bounds-checked by the handler.

EventData.field2 is not itself the final nameId: Event::Map::getNameId(mode,mapIndex,field2) supplies that result. The raw command census cannot prove which records resolve to low or high name IDs. The actual field-3/nameId pairs therefore remain mode/map-lookup dependent.


## 9. Mode/map name-ID lookup cross-reference

All registered `Event::Map::getNameId(mode,mapIndex,field2)` vectors, exact values/lengths, mode-1 map-index masks, Story/Tutorial/Epilogue/Free Map keys, and ARMv6/ARMv7 creator addresses are documented in [EVENT_NAME_ID_MAPPING_NOTES.md](EVENT_NAME_ID_MAPPING_NOTES.md). The function returns -1 immediately for negative `field2`; for nonnegative values it indexes the selected vector without a native vector-length check. The raw lookup result is still followed by the map-specific overrides in section 4 of this note. The remaining open work is a complete join of actual EventData records from the 66 terminating map sections to their runtime `(mode,mapIndex,state.generalId)` lookup keys and `field2` indexes.


## 10. Actual DAT EventData name-ID corpus join

[EVENT_NAME_ID_CORPUS_AUDIT.md](EVENT_NAME_ID_CORPUS_AUDIT.md) records the current runtime-domain join: 839 opcode-0 records resolve through Story/Tutorial/Free Map vectors (838 vector reads plus one negative-index no-name result); 24 Free Map opcode-1 records are fully resolved from the section33 seeded general IDs; 573 Free Map opcode-1 records retain their exact `FreeModeData`-dependent formula. The 711 opcode-0 records outside proven runtime resource domains and eight TGS archive opcode-1 records are explicitly kept separate. Network selector5 is not aliased to mode1.

## 11. Network selector 5 — reachable EventText route and missing dictionary key

The Network call path is statically confirmed in both ARM slices, conditional on a loaded Script dispatching opcode 0 or opcode 1:

1. ARMv7 Scene::Game::startNetworkGame() at 0x39C78 sets Game +0xA7E4 = 5 at 0x39C94, retains the selected map ID at Game +0xA7E0, loads the ordinary freemap.dat section, and enters the common GameStart(false)/GameSceneInit path.
2. Game::GameScene() (V7 0x387C8 / V6 0x3998C) does not take its updateDialog() early return for selector 5. Unless Game +0xA844 == 8, it calls Script::EventCtrl() (V7 call 0x38810; V6 call 0x399D4). EventCtrl is V7 0x73BF8 / V6 0x7543C and invokes ScriptFunc/MessageFunc. ScriptFunc dispatches opcode 0 messageScript and opcode 1 generalMessageScript.
3. Both producers call Game::addEventText() (V7 0x146C4 / V6 0x15164). If the dialog process is not already 7, this passes Game +0xA7E4 and Game +0xA7E0 unchanged to EventText::show(); then EventText::add() is called in either case.
4. EventText::show() (V7 0x82E60 / V6 0x84748) stores mode/map at +0x1AC/+0x1B0 and calls getMessage(100) (V7 call 0x82EC4; V6 call 0x847AC). EventText::add() (V7 0x85004 / V6 0x86914) immediately invokes change() (V7 0x8467C / V6 0x85F88), which resolves getMessage(field1) before getName(field2,field1).
5. Both Event::Map dictionaries are constructed from the same Story/FreeMap/Tutorial/Epilogue creator family (constructor V7 0xAB6B0 / V6 0xAD0D8). There is no Network/mode-5 creator. getMessageId() and getNameId() both form direct key (5,mapId) for selector 5 and call the corresponding unordered_map::at(); only getNameId(field2 < 0) has an earlier -1 sentinel.

Thus selector 5 can reach the same dialogue path, and the first EventText::show() message lookup already requests an unregistered (5,mapId) key. This is a static native lookup hazard, not a live crash capture. The actual runtime event trigger remains conditional on the loaded map's Script/EventData path; this does not assert every Network map/session reaches an opcode-0/1 message.

See EVENT_NAME_ID_MAPPING_NOTES.md section 7 for the exact dual-table registration evidence and lookup routing. Do not reuse the mode-1 Free Map vectors for selector 5.

## Portable numeric name-ID resolution — implementation checkpoint — 2026-12-12

The EventText raw-record owner now derives its numeric name result from the already reconstructed native lookup tables:

- `resolveNameIdAt(index)` and `resolveCurrentNameId()` call the separate mode/map-keyed name-ID dictionary with record word 2 as `field2`, then apply the exact `getName(field2,field1)` overrides using record word 1 independently.
- The result preserves selected native dictionary key, raw name ID, final overridden name ID, override marker, and explicit status (resolved / no-name / missing key / invalid key / out-of-range).
- Current resolution follows the cursor selected by `addEventText()` or `touchSeekBar()`. It becomes unavailable when there is no owned current record, including after `end()`.
- All four raw words and the suspend snapshot format are unchanged. Name-ID lookup is a derived accessor, not a second serialized EventData representation.

This connects the mode/map/field1/field2 calculations to the GameEngine-owned EventText runtime. It does not resolve message strings, execute the independent Event::Data getMessageId table, create face textures, or render dialogue. The separate message dictionary lacks a complete typed data table in the current notes and remains explicit-unimplemented; do not alias it to the name-ID vectors.

CI [#2033](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917654603) passed exact main SHA `3b4b833659e71e77950473383daae93340b1ff93`; native logs show 13 EventText runtime and 7 standalone name-ID test groups.


## Numeric face-coordinate projection — implemented and CI verified — 2026-12-12

The ARMv6/ARMv7-confirmed `Scene::EventText::getFaceCoord(field3,nameId)` formula from section 8 now has a portable projection in `core/events/event_face_coordinates.hpp` and is integrated into the owned EventText runtime.

- Low IDs 0..6 use the exact offset table `[0,5,10,15,24,29,34]`; `delta = field3 - offset[nameId]`.
- High IDs greater than 6 use `delta = nameId - 7`; `field3` is not read.
- Both branches use C/C++ signed remainder and division truncated toward zero to form the two-column cell coordinates. The low-ID negative-delta behavior is retained rather than normalized by floor division or positive modulo.
- Rectangle width and height use the exact native binary32 bit patterns `0x3EFDFEFE` and `0x3E940000`.
- `ScriptEventTextRuntime::resolveFaceCoordinatesAt()` and `resolveCurrentFaceCoordinates()` consume the post-override name ID and record word 3. They distinguish `no_name` from `name_id_unavailable`; no rectangle is fabricated for either state.

The new strict standalone target has four groups for all low-ID offsets, signed negative deltas, high-ID grid positions, and exact float bits. Runtime coverage is now 17 groups, including the selected/seek-bar record path and map-29 post-override ID 12.

GitHub Actions [#2043](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48918094252) passed exact main SHA `1ff62ed79abd58e7c75df78ea60be971101b38bc`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs include 17 EventText runtime tests, 7 name-ID lookup groups, 4 face-coordinate groups, and 43 GameEngineRuntime groups.

This is numeric face-atlas rectangle selection only. It does not create/load face textures or implement localized messages, animation, or rendering. The independent `getMessageId()` Event::Data dictionary remains without a full transcribed set of message vectors in the current notes and is intentionally not guessed.

## EventText message localization connected to the SDL3 presentation host — implementation checkpoint 2026-12-30

### Native selector-to-resource mapping — confirmed in both ARM slices

The paired ARMv6/ARMv7 `Scene::EventText::getText(int,NSString*) const` function switches on the table selector and handles all six cases 0–5:

| Selector | Native table | Filename rule | ARMv7 evidence | ARMv6 evidence |
|---:|---|---|---:|---:|
| 0 | `Game` | `Game.strings` | case 0 at `0x82684`, CFString `0x101F2C` | case 0 at `0x83F54`, CFString `0x103F2C` |
| 1 | `CommonSentence` | `CommonSentence.strings` | case 1 at `0x82690`, CFString `0x1025FC` | case 1 at `0x83F60`, CFString `0x1045FC` |
| 2 | `StoryTxt%02d` | `StoryTxt{mapIndex:02}.strings` | case 2 at `0x8269C`, format CFString `0x10260C` | case 2 at `0x83F6C`, format CFString `0x10460C` |
| 3 | `FreeTxt%02d` | `FreeTxt{mapIndex-1:02}.strings` | case 3 at `0x826BC`, format CFString `0x10261C` | case 3 at `0x83F8C`, format CFString `0x10461C` |
| 4 | `Tutorial` | `Tutorial.strings` | case 4 at `0x826E8`, CFString `0x10262C` | case 4 at `0x83FB8`, CFString `0x10462C` |
| 5 | `Epilogue` | `Epilogue.strings` | case 5 at `0x826F4`, CFString `0x10263C` | case 5 at `0x83FC4`, CFString `0x10463C` |

Switch/case control flow is paired: ARMv7 entry `0x8264C` compares selector `r1` with 5 at `0x82660` and dispatches through the six entries at `0x8266C`–`0x82680`; ARMv6 entry `0x83F1C` compares at `0x83F30` and dispatches through `0x83F3C`–`0x83F50`.

**Critical selector-3 detail:** the FreeTxt path reads the current EventText map index from object offset `+0x1B0`, then subtracts one before passing the integer to `stringWithFormat:`. Exact instructions are ARMv7 `ldr r3,[r0,#0x1b0]` at `0x826BC` followed by `sub r3,r3,#1` at `0x826D8` (`01 30 43 E2`); ARMv6 the corresponding load is at `0x83F8C` and subtract is at `0x83FA8` (`01 30 43 E2`). Therefore EventText map index 32 uses `FreeTxt31.strings`, not `FreeTxt32.strings`.

The original supplied archive contains all six native filename families required by this mapping: `Game.strings`, `CommonSentence.strings`, `StoryTxtNN.strings`, `FreeTxt28/29/30/31/32/33/35.strings`, `Tutorial.strings`, and `Epilogue.strings`. The inspected `FreeTxt31.strings` is a binary plist with 23 entries; key `0` begins the native introduction (“A mysterious man appears where the negative energy gathers.”).

### Implementation added on the active PR branch

- `core/resources/event_text_localization.hpp` loads each of the six confirmed table families from `English.lproj`, including `FreeTxt{mapIndex-1:02}.strings`; numeric resource keys are converted to their decimal key strings without changing their values.
- `core/events/event_text_message_lookup.hpp` composes the existing typed Event::Data vector lookup and the resource catalog. Unknown selectors above 5, missing files, missing keys and absent message-vector entries remain separate statuses.
- `ScriptEventTextRuntime::resolveMessageAt()` and `resolveCurrentMessage()` use EventData word 1 and the runtime's already-owned mode/map context. No raw record or suspend payload layout changes.
- `FreeMapViewHost` loads the catalog and renders resolved English strings in the existing SDL3 EventText panel, retaining raw key diagnostics and wrapping long/CRLF text. The standalone viewer accepts an optional `English.lproj` path; without it, it tries the directory adjacent to `freemap.dat`.
- Regression coverage covers selector 0/1/2/3 message resolution, selectors 4/5 direct lookups, selector >5 refusal, missing localization key, default no-message, unsupported map creator, out-of-range index, current-record access, and all six directory filename paths.

### Evidence boundary

**Confirmed in paired native code:** selector-to-table identities 0–5, and the `mapIndex-1` adjustment exclusive to selector 3. Other selectors follow the switch default path and are not assigned a resource name.

**Implementation scope:** only Free Map creator 32 has a typed message vector in this branch. Other creators are reported unsupported. Selector mapping does not imply every table file is used by every map; an absent file or key remains an explicit lookup failure.

**Open / validation pending:** run the updated native regression target and SDL3 platform build at the exact PR commit; then run the viewer against the supplied archive's real `freemap.dat` and `English.lproj` to confirm that an actual loaded event displays an actual source string. This is not yet a claim of a live gameplay capture. The panel still uses SDL debug text rather than the original game's font/face texture pipeline.

### Historical-note correction

The earlier checkpoint above states that EventText did not resolve localized messages and that the message-vector dictionary was unimplemented. That statement describes the pre-integration state only; it is superseded by this checkpoint for the implemented Free Map 32 path. It remains true that other creator vectors, portrait textures and native typography are not implemented.