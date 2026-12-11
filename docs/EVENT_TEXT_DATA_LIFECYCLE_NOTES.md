# Scene::EventText::EventData lifecycle and field use

Last updated: 2026-12-12

## Scope and evidence status

This note covers the four 32-bit words in each 16-byte `Scene::EventData` record held by `Scene::EventText` at object offset `+0x04`. The complete raw-word suspend encoding is already documented in `GAME_SUSPEND_STATE_SERIALIZATION_NOTES.md`, section 10; this note does not repeat that serialization layout.

**Confirmed in ARMv6 and ARMv7:** the two record producers, the complete `add → change → render/text lookup` path, field-specific consumers, seek-bar selection, update/skip separation, and vector cleanup. Field roles below are behavioral labels, not recovered source member names. The fourth field's portrait-atlas sub-coordinate mapping and the full producer value domain remain open.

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

`getFaceCoord(field3,nameId)` has two branches. For `nameId <= 6`, it reads a small static coordinate table and combines the table entry with field 3 to form the sub-rectangle. For `nameId > 6`, it derives a regular grid location from `nameId - 7`; field 3 is not used in that branch. The ARMv7 face-coordinate table and raw opcode producer domains are now decoded in section 8. The ARMv6 pointer discrepancy, map-dependent final name-ID pairs, and full high-ID VFP grid scaling remain Open; see section 8.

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

### 8.2 ARMv6 low-name-ID pointer discrepancy — confirmed, semantic table unresolved

Scene::EventText::getFaceCoord(int,int) const begins at ARMv6 0x839AC. Its low-ID branch has the same compare, subtraction, signed quotient/remainder sequence and the same width/height literals. However, the literal at 0x83A6C is 0x0007CD20; add r1,pc,r9 at 0x83A14 therefore forms pointer 0x0010493C.

Mach-O section mapping confirms:
- 0x0010493C lies in ARMv6 __DATA,__cfstring (section starts 0x0010370C); the words at this address are CFString objects (0, 0x7C8, pointer-like 0xFA8BC, length 0x19, ...), not the V7 seven-entry integer table.
- The ARMv6 __TEXT,__const section separately contains the expected sequence [0,5,10,15,24,29,34] beginning at 0x0010073C, but the getFaceCoord() literal does not point there.
- No relocation is present on the literal that redirects this computed address to 0x0010073C.

This is a confirmed V6/V7 binary discrepancy. It is not safe to silently substitute the V7 table into the ARMv6 behavior or to call it an intentional bug without more evidence. Preserve the observed V6 address and raw section contents as an Open compatibility question.

### 8.3 Producer domains and lookup boundary

Opcode 0 field 3 is direct unsigned cmd[4]. The 1,550 supplied command strings produce the domain and frequency listed in MAP_EVENT_NOTES.md immediately after the opcode-1 census.

Opcode 1 field 3 is cmd[6 + STATE_DATA[state].generalId] + generalOffset[generalId]. The 605 resulting command strings have length 13. Conditional field-3 domains for general IDs 0–6 are tabulated in that census. In tgs2009_map.dat section 13, the loaded general IDs [0,10,9,8] cause six opcode-1 commands to compute dynamic indexes 16, 15, and 14, beyond the 13-byte command strings; this native read is not bounds-checked by the handler.

EventData.field2 is not itself the final nameId: Event::Map::getNameId(mode,mapIndex,field2) supplies that result. The nameId <= 6 branch uses the table above in ARMv7, while nameId > 6 uses a separate regular-grid calculation from nameId - 7; its complete VFP pitch/scale formula is not yet reduced. The actual field-3/nameId pairs therefore remain mode/map-lookup dependent.
