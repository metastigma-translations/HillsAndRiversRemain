# Free Map startup Script event traces — map IDs 29 and 35

Date: 2026-12-17

## Source identity and method

All event descriptors and nested command strings in this note were reparsed from the original archive member Payload/国破れて山河.app/freemap.dat:

- SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089
- Size: 329,995 bytes
- 40 indexed sections; section numbers are 1-based; Game map ID = section number - 1.
- Parsing used the repository's inspect_map_pack.py, inspect_map_event_directory.py, and inspect_map_events.py wire layouts.
- Script command indices are zero-based. Opcode 37 and opcode 38 store target-1 because ScriptFunc applies the shared cursor increment after the handler returns. Targets shown below are the actual next command indices.

The surrounding startup route and paired ARMv6/ARMv7 native caller PCs are recorded in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md. Opcode/condition layouts and ARM caller evidence are in MAP_EVENT_NOTES.md.

## 1. Map ID 29 — resource section 30

### Section and event selection

- File section bounds: [0x3BFAE, 0x3DBAC); section size 0x1BFE.
- Script event-count byte: section offset 0x161E; event count 14.
- Event index 1 is type 0 (immediate) at section offset 0x1711 / file offset 0x3D6BF. It has six nested commands.
- Event index 0 is type 1 (deferred) at section offset 0x161F / file offset 0x3D5CD. It has 38 nested commands.
- The type-0 event is immediately passed to ReserveScript during EventDataInit. The type-1 index is stored in Script+0x118 and released by RunStartScript from updateMapView before toStartAnimation. Thus event index 1 is queued before event index 0, even though its descriptor index is greater.

### 1.1 Immediate event index 1 — complete six-command trace

Descriptor bytes:
`010013000101000000000000000000000000000000000000000000000000`

Nested commands:

| Index | Raw command | Decode |
|---:|---|---|
| 0 | `25 01 00 02 00 2B 02` | ifScript category 1, target 2; EventFlag group 2, bit 43, operation 3/check; expected flag state 0 |
| 1 | `23 01 00 05` | skipGoto enabled; configure Script+0x11C target 5 |
| 2 | `1F 02` | bgmPlayScript track selector 2 |
| 3 | `02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF 00 00 00 00 00` | sentenceScript; command payload is not read |
| 4 | `1C 0F` | waitScript(15) |
| 5 | `2A` | ScriptFuncEnd |

Command 0 calls ConditionCheck category 1. The condition payload is BE16 bit index 0x002B=43 and selector byte 0x02: low seven bits select EventFlag group 2, high bit encodes expected state 0. Native call: EventFlag(2,43,3), where operation 3 is read-only flopCheck.

- If bit 43 is clear, the condition is true and ifScript branches directly to command 2, bypassing skipGoto.
- If bit 43 is set, the condition is false and command 1 runs, configuring Script+0x11C target 5. This is a skip-target write, not an immediate branch.
- Command 2 requests BGM selector 2.
- Command 3 is sentenceScript. In Free Map selector 1 it skips the Story-only ending check. It increments Script+0x10C itself and returns 0; the common ScriptFunc postamble increments it again. Starting at index 3, execution advances directly to index 5, so waitScript(15) at index 4 is skipped.
- Command 5 ends the immediate event.

Therefore this type-0 event does not create a 15-pass delay in Free Map ID 29. Its confirmed effects are the conditional skip-target write and the BGM selector-2 request. The player-facing meaning of bit 43, and whether the transient target 5 is consumed by external skip input before event completion, are not assigned here.

### 1.2 Deferred event index 0 — complete 38-command trace

Descriptor bytes:
`000114000101000000000000000000000000000000000000000000000000`

Event type is 1, appearance byte +6 is zero, and there are 38 nested commands. EventDataInit stores index 0 in Script+0x118; updateMapView's RunStartScript call releases it behind the already-reserved type-0 event index 1.

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `25 01 00 02 00 2B 02` | ifScript category 1; target 2; EventFlag(2,43,3) == 0 |
| 1 | `23 01 00 25` | skipGoto enabled; configure target 37 |
| 2 | `29` | marker 41; shared cursor advance |
| 3 | `1C 0A` | waitScript(10) |
| 4 | `12 00 0B 02 02 00 00 00 00 01 00` | effectScript selector 11, mode 2, STATE_DATA index 0, wait flag 0 |
| 5 | `13 00` | marker 19; shared cursor advance |
| 6 | `1C 0A` | waitScript(10) |
| 7 | `00 6F A9 00 0A 01 0C` | messageScript → addEventText(0,111,12,10) |
| 8 | `1C 05` | waitScript(5) |
| 9 | `00 70 1F 01 16 01 0D` | messageScript → addEventText(1,112,13,22) |
| 10 | `1C 05` | waitScript(5) |
| 11 | `00 71 A9 00 0A 01 0C` | messageScript → addEventText(0,113,12,10) |
| 12 | `1C 05` | waitScript(5) |
| 13 | `00 72 1F 01 16 01 0D` | messageScript → addEventText(1,114,13,22) |
| 14 | `1C 05` | waitScript(5) |
| 15 | `00 73 A9 00 0A 01 0C` | messageScript → addEventText(0,115,12,10) |
| 16 | `1C 0A` | waitScript(10) |
| 17 | `18 FF 06 08 08 00 01` | mapScrollScript; explicit matrix coordinate (6,8) |
| 18 | `1C 0A` | waitScript(10) |
| 19 | `12 00 0B 02 00 06 08 00 00 01 01` | effectScript selector 11, mode 0, matrix (6,8), wait flag 1 |
| 20 | `1C 0A` | waitScript(10) |
| 21 | `00 79 A9 00 0A 01 0C` | messageScript → addEventText(0,121,12,10) |
| 22 | `1C 0A` | waitScript(10) |
| 23 | `18 00 13 19 08 00 01` | mapScrollScript; STATE_DATA selector 0, use STATE_DATA[0]+0x04 head-base |
| 24 | `1C 0A` | waitScript(10) |
| 25 | `00 7A A9 00 0A 01 0C` | messageScript → addEventText(0,122,12,10) |
| 26 | `1C 05` | waitScript(5) |
| 27 | `1C 0A` | waitScript(10) |
| 28 | `00 74 1F 01 16 01 0D` | messageScript → addEventText(1,116,13,22) |
| 29 | `1C 0F` | waitScript(15) |
| 30 | `18 FF 03 04 08 00 01` | mapScrollScript; explicit matrix coordinate (3,4) |
| 31 | `1C 0A` | waitScript(10) |
| 32 | `00 75 5B 02 00 01 00` | messageScript → addEventText(2,117,0,0) |
| 33 | `1C 05` | waitScript(5) |
| 34 | `18 00 0A 0D 08 00 01` | mapScrollScript; STATE_DATA selector 0, use STATE_DATA[0]+0x04 head-base |
| 35 | `1E 00 01 00 14` | bgmFadeScript; gate byte +1 is 0, so handler returns without a BGM change |
| 36 | `04 02 00 2B 01` | flagScript → EventFlag(2,43,1), set bit 43 |
| 37 | `2A` | ScriptFuncEnd |

### 1.3 Deferred-event behavior and state transitions

**Skip gate**

Command 0 uses exactly the same group-2 bit 43 check as the preceding type-0 event. If bit 43 is clear, it branches directly to command 2 and does not configure a skip target. If bit 43 is set, command 1 enables skip and stores target 37, which is the terminal ScriptFuncEnd command. Thus on a repeat visit, a skip request can terminate this entire 38-command deferred event.

**Effects and map scrolling**

- Command 4 uses effect selector 11 / placement mode 2 / state index 0. The native effect path resolves STATE_DATA[0]+0x04 to its head-base and starts the corresponding animation; wait flag 0 means the command does not enter Script control state 18.
- Command 17 scrolls to the BASE_DATA row whose matrix coordinate is (6,8), using the explicit-coordinate selector -1.
- Command 19 starts effect selector 11 at matrix coordinate (6,8), mode 0, and sets wait flag 1. Native effectScript enters Script control state 18; the next nested command is not executed until the effect completion path clears that state.
- Commands 23 and 34 select STATE_DATA index 0 and therefore scroll to its current main head-base. The remaining bytes in those two command strings are not used in that selector branch.
- Command 30 scrolls to explicit matrix coordinate (3,4).
- MapScroll uses a fixed 0.06 map-view units per MapScrollFunc update pass. Its wait state 24 is distance/completion-driven; it is not a fixed duration in milliseconds.

**EventText arguments**

Opcode 0 forwards its four values in the native order addEventText(byte[+3], byte[+1], signed(byte[+6]), byte[+4]). The nine numeric EventData tuples are the values in the command table. Their localized text/portrait interpretation is deliberately not inferred from the numeric tuple alone.

**BGM command correction**

Command 35 is named bgmFadeScript, but the native handler acts only when command string byte +1 equals exactly 1. This resource has +1=0, so the handler is a no-op; it does not request track 0 or track 20 and does not create a fade.

**Terminal persistent flag**

Command 36 is opcode 4 with group 2, bit 43, operation 1 (set). For group 2, a non-check EventFlag operation copies all sixteen group-2 words into SaveData::Skip+0x28 and calls SaveData::Skip::save(). Thus this command sets the same bit that command 0 in both map-29 startup events tests, and it persists through the native direct_flag.dat preference save path.

### 1.4 Reconstructed first-visit / repeat-visit behavior

The event-order plus flag-reader/writer evidence supports this bounded conclusion:

1. On a load where group-2 bit 43 is clear, the immediate type-0 event index 1 and deferred type-1 event index 0 both bypass their skipGoto commands.
2. The deferred event runs its 38-command path, including waits, base-target effects, map scrolling, and the nine EventText records.
3. Its final command sets group-2 bit 43 and saves the whole group-2 array.
4. On a later load where the persisted bit is set, the same early ifScript checks in both events no longer take their clear-flag branches; their skipGoto commands configure targets 5 and 37 respectively.

**Inferred only:** bit 43 therefore behaves as a persistent completion/skip-enable marker for this map-29 startup event pair. Its original design name and player-facing label remain Open. The evidence proves the stored/read values and resulting skip-target configuration, not the intended narrative terminology.

### 1.5 Command timing and event order

EventDataInit reserves type-0 event index 1 immediately. Type-1 event index 0 is stored in Script+0x118. updateMapView directly calls RunStartScript for the mask-selected map-29 path; this appends event index 0 behind the existing type-0 event. Consequently:

- Type-0 event index 1 gets its first EventCtrl opportunity first.
- Deferred type-1 event index 0 becomes the next queued event after the immediate event completes.
- Only after the Script queue drains can updatePreEvent proceed to toStartAnimation and b_start_001.yas.

waitScript(N) stores 2N and decrements it once per Script wait-update pass. Count these as Script/EventCtrl update passes, not as seconds or guaranteed rendered frames. mapScroll and effectScript use their own completion control states and are not represented by the fixed wait values.

## 2. Map ID 35 — section 36 cross-reference

Map ID 35 remains documented in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md with all 27 nested commands of deferred type-1 event index 5.

Its complete recovered behavior is different from map 29:

- Section 36 has no immediate type-0 event.
- Its only type-1 startup event is index 5.
- It executes four state-gated conversion loops: for every entered STATE_DATA state 0–3, convert all exact item values 0 into value 1.
- It then waits 10, emits EventText numeric tuple (2,217,0,0), waits 10, and reaches the event-list boundary.
- Because the 0xBF routing sends map ID 35 through BaseSelectInfo, this type-1 event is first reserved by toStartAnimation after neutral HQ selection, and process 8 holds EventCtrl until b_start_001.yas ends.

## 3. Confirmed / inferred / open boundary

- **Confirmed:** all 38 nested commands in map-29 deferred event index 0 have been parsed and decoded; the file bounds, descriptor, command bytes and EventData tuples are recorded above.
- **Confirmed:** map-29 type-0 event index 1 is immediately reserved and runs before deferred type-1 event index 0.
- **Confirmed:** map-29 deferred event sets group-2 bit 43 with opcode 4; the native group-2 persistence tail saves it to SaveData::Skip.
- **Inferred:** bit 43 functions as a repeat-visit completion/skip-enable marker because both startup events check it before configuring their skip targets and the deferred event sets it on completion.
- **Open:** player-facing name/meaning of group-2 bit 43; localized text and portrait interpretation of the nine EventText tuples; live timing and actual rendered presentation.


## 3. Map ID 30 — section 31 (first structural checkpoint)

**Source:** original `freemap.dat`, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`, 329,995 bytes. Game map ID 30 maps to 1-based section 31.

**Confirmed section and native-format event directory:**

- Section file bounds: `[0x3DBAC, 0x3F4FF)`; size `0x1953`.
- Post-span data end / control-byte offset: `0x0BEF`; control byte `0x0C` selects native mode 0 with twelve prefix entries.
- Prefix records end at section offset `0x0C68`; the 256 chained signed-BE16 cursor reads end at event-count offset `0x15EE` (file offset `0x3F19A`).
- Event-count byte is `6`. The native-format parser consumes the complete section through `0x1953`; trailing bytes: zero.
- Event index 1 is type 0, descriptor at section offset `0x1637` / file offset `0x3F1E3`, with six nested commands.
- Event index 2 is type 1, descriptor at section offset `0x1680` / file offset `0x3F22C`, with 31 nested commands.

**Confirmed first-command predicate (both records):**

- Both event command 0 strings are `25 01 00 02 00 2D 02`.
- Under the already-decoded native opcode-37 / ConditionCheck / EventFlag layout, this is category-1 `ifScript`, target command 2, checking EventFlag group 2, bit 45, operation 3 (read-only check), expected clear.
- The immediate event's command 1 is `23 01 00 05`; the deferred event's command 1 is `23 01 00 1E`. These are skipGoto configuration strings with raw targets 5 and 30 respectively; the actual skip behavior is kept separate from the ifScript branch.

This checkpoint establishes the section/event structure and the two records' shared bit-45 predicate only. It does **not** assign a player-facing meaning to bit 45, claim it is shared with map 29's bit 43, or infer the full first-visit/repeat-visit behavior. The full command-by-command decode is the next bounded action.



### 3.1 Immediate type-0 event index 1 — six-command execution

Descriptor bytes:
`010000000101000000000000000000000000000000000000000000000000`

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `25 01 00 02 00 2D 02` | `ifScript`, category 1, target 2; EventFlag(group 2, bit 45, operation 3/check) expects clear |
| 1 | `23 01 00 05` | `skipGotoScript`: enable and configure target 5 |
| 2 | `1F 02` | `bgmPlayScript`: request BGM track selector 2 |
| 3 | `02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF 00 00 00 00 00` | `sentenceScript`; command operands are not read |
| 4 | `1C 0F` | `waitScript(15)` |
| 5 | `2A` | `ScriptFuncEnd` |

Command 0 branches to command 2 when bit 45 is clear, bypassing skipGoto. When bit 45 is set, the condition is false and command 1 configures Script+0x11C target 5. This is a configured skip destination, not an unconditional branch.

Command 2 requests track selector 2. Command 3 is synchronous in the Free selector: `sentenceScript` increments Script+0x10C internally, skips the Story-only ending branch because Game+0xA7E4 is Free mode, and returns 0; the common ScriptFunc postamble increments the cursor a second time. Thus the current index advances from 3 to 5, so command 4 (`waitScript(15)`) is not executed. Command 5 ends the immediate event.

### 3.2 Deferred type-1 event index 2 — all 31 commands

Descriptor bytes:
`020101000101000000000000000000000000000000000000000000000000`

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `25 01 00 02 00 2D 02` | `ifScript`, category 1, target 2; EventFlag(group 2, bit 45, operation 3/check) expects clear |
| 1 | `23 01 00 1E` | `skipGotoScript`: enable and configure target 30 |
| 2 | `29` | Marker 41; shared command-cursor advance, no dedicated handler |
| 3 | `1C 0A` | `waitScript(10)` |
| 4 | `12 00 0B 02 02 00 00 00 00 01 00` | `effectScript`: selector 11, mode 2, signed STATE_DATA index 0, wait flag 0 |
| 5 | `13 00` | Marker 19; shared command-cursor advance, no dedicated handler |
| 6 | `1C 0A` | `waitScript(10)` |
| 7 | `00 6F 1F 01 17 01 0B` | `addEventText(1,111,11,23)` |
| 8 | `1C 05` | `waitScript(5)` |
| 9 | `00 70 A9 00 13 01 04` | `addEventText(0,112,4,19)` |
| 10 | `1C 05` | `waitScript(5)` |
| 11 | `00 71 1F 01 17 01 0B` | `addEventText(1,113,11,23)` |
| 12 | `1C 05` | `waitScript(5)` |
| 13 | `00 72 A9 00 13 01 04` | `addEventText(0,114,4,19)` |
| 14 | `1C 05` | `waitScript(5)` |
| 15 | `00 73 1F 01 17 01 0B` | `addEventText(1,115,11,23)` |
| 16 | `1C 05` | `waitScript(5)` |
| 17 | `00 74 A9 00 10 01 04` | `addEventText(0,116,4,16)` |
| 18 | `1C 0F` | `waitScript(15)` |
| 19 | `00 75 1F 01 17 01 0B` | `addEventText(1,117,11,23)` |
| 20 | `1C 05` | `waitScript(5)` |
| 21 | `00 76 A9 00 0F 01 04` | `addEventText(0,118,4,15)` |
| 22 | `1C 0A` | `waitScript(10)` |
| 23 | `00 77 1F 01 17 01 0B` | `addEventText(1,119,11,23)` |
| 24 | `1C 0F` | `waitScript(15)` |
| 25 | `12 00 12 00 00 02 00 00 00 01 01` | `effectScript`: selector 18, mode 0, matrix coordinate (2,0), wait flag 1 |
| 26 | `1C 0A` | `waitScript(10)` |
| 27 | `00 78 5B 02 17 01 00` | `addEventText(2,120,0,23)` |
| 28 | `1E 00 01 00 14` | `bgmFadeScript`; gate byte +1 is 0, so no BGM change occurs |
| 29 | `04 02 00 2D 01` | `flagScript` → EventFlag(group 2, bit 45, operation 1/set) |
| 30 | `2A` | `ScriptFuncEnd` |

**EventText payloads.** The ten numeric tuples, in execution order, are:
`(1,111,11,23)`, `(0,112,4,19)`, `(1,113,11,23)`, `(0,114,4,19)`, `(1,115,11,23)`, `(0,116,4,16)`, `(1,117,11,23)`, `(0,118,4,15)`, `(1,119,11,23)`, `(2,120,0,23)`.
They are native `addEventText` arguments, not localized text or assumed speaker labels.

**Effect selector 11 / mode 2.** Command 4 resolves STATE_DATA[0]+0x04 to the current head-base and starts the base-point YAS effect. Its wait flag is zero, so it does not enter Script control state 18.

**Effect selector 18 / mode 0.** Command 25 uses unsigned matrix coordinates (2,0). Native mode 0 recognises selectors 18–23 as the generic base-cursor effect path: it resolves a local marker position, appends that position to the vector at Script+0x76C, lazily loads `base_flash.png`, sets Script+0x75C=1 and stores subtype selector-17=1 at Script+0x768. The nonzero wait flag sets Script+0x110=18. EventCtrl then dispatches to updateBaseCursorEffect; its counter at Script+0x760 clears the marker vector and releases the wait when it exceeds 60 calls. The update also toggles Script+0x764 when Game+0xA690 is divisible by 10. The six atlas source cells are now resolved from the original ARMv7 draw routine and the recovered 512x256 `base_flash.png`: selectors18..23 map to 128x128 source origins (128,0), (256,0), (384,0), (0,128), (128,128) and (256,128). The wait remains update-call-driven, not a fixed number of milliseconds or rendered frames. The wait is update-call-driven, not a fixed number of milliseconds or rendered frames.

**No map-scroll command.** None of the 31 strings has opcode 24 (`mapScrollScript`). The two position/effect operations are opcode 18 commands at indices 4 and 25; the latter is selector 18, not a map-scroll instruction.

**BGM gate.** Command 28 is opcode 30. Its signed byte +1 is zero, while the native handler acts only for exactly 1; therefore the command is a no-op despite its `bgmFadeScript` name.

### 3.3 Event-flag read/write relationship and bounded visit inference

Both startup events read EventFlag group 2 bit 45 using operation 3 (check, no mutation). The deferred event's command 29 writes that same group/bit using operation 1 (set). The native EventFlag common tail saves any group-2 operation other than check: it copies the sixteen group-2 words into `SaveData::Skip+0x28` and calls `SaveData::Skip::save()` (the `direct_flag.dat` path).

Combined with the already-confirmed Free Map startup route, map ID 30 follows the type-0-first order: EventDataInit reserves type-0 event index 1 immediately; type-1 event index 2 is held in Script+0x118 and released by RunStartScript from updateMapView behind the active type-0 event.

- **Confirmed:** on a clear bit 45, both ifScript predicates branch to command 2, bypassing their skipGoto configuration. The deferred event's terminal mutation sets and saves bit 45.
- **Confirmed:** when bit 45 is set, both predicates fail and their respective skipGoto commands configure targets 5 and 30; each target is its event's ScriptFuncEnd command. Script::skip() consumes such a configured target only when a skip request occurs.
- **Inferred:** bit 45 functions as a persistent completion/skip-enable marker for the map-30 startup event pair. The source does not establish a player-facing name or prove that a live player actually requested the skip.
- **Open:** localized text/speaker interpretation of the ten EventText tuples; the visual/game-facing name of selector-18 atlas cell 1; live presentation and wall-clock timing.

### 3.4 Map 29 comparison — only data-proven differences

Map 30 has the same high-level type-0-first / deferred-type-1 route as map 29, but the per-map state and command payload differ:

- Map 29 checks and sets group-2 bit 43; map 30 checks and sets group-2 bit 45. Each map's own reader/writer relationship is proven; equality of their player-facing purpose is not.
- Map 29's deferred type-1 event has 38 commands and configures skip target 37. Map 30 has 31 commands and target 30.
- Map 29 uses effect selector 11 plus three opcode-24 map-scroll commands. Map 30 uses selector 11 for its initial state-0 base-point effect, then selector 18 at matrix coordinate (2,0) with the state-18 cursor effect wait; it has no opcode-24 map-scroll command.
- Map 29 has nine EventText tuples; map 30 has ten, with all numeric arguments retained above. No localized names are inferred from the tuple values.


## 4. Map ID 31 — section 32 (first structural checkpoint)

**Source:** same original `freemap.dat` archive member and SHA-256 recorded above. Game map ID 31 maps to 1-based section 32.

**Confirmed section and event directory:**

- Section file bounds: `[0x3F4FF,0x416F1)`; size `0x21F2`.
- Post-span data end / control-byte offset: `0x13AB`; control byte `0x0D` selects native mode 1 with thirteen prefix entries.
- Prefix records end at section offset `0x1431`; 256 chained signed-BE16 cursor reads end at event-count offset `0x1EAF` (file offset `0x413AE`).
- Event-count byte is `6`. The parser consumes the complete section through `0x21F2`; trailing bytes: zero.
- Event index 0: type 2, 38 nested commands, descriptor at section offset `0x1EB0` / file offset `0x413AF`.
- Event index 1: type 1, 42 nested commands, descriptor at section offset `0x1FA0` / file offset `0x4149F`.
- Event index 2: type 0, six nested commands, descriptor at section offset `0x20A4` / file offset `0x415A3`.
- Event indexes 3, 4 and 5 are type 4 with 7, 10 and 10 nested commands respectively.

This is a structural checkpoint only. The type-0/type-1 descriptor indices are reversed relative to map30; event indices must not be mistaken for execution order. The type-2 and type-4 records are not yet classified as part of startup. No flag meaning is assigned at this stage.


### 4.1 Native itemScript behavior — paired ARMv6 / ARMv7 confirmation

The first five commands of deferred event index 1 are opcode 7 and use the exact same native handler:

| Slice | `Script::itemScript(std::string const&)` entry | Function return |
|---|---:|---:|
| ARMv7 | `0x6EB8C` | `0x6F0E8` |
| ARMv6 | `0x70390` | `0x708EC` |

The instruction bodies have matching basic-block order and register/control flow; corresponding PCs in this function are offset by `+0x804` from ARMv7 to ARMv6. Argument extraction is at ARMv7 `0x6EBA8–0x6EBC4` / ARMv6 `0x703AC–0x703C8`; the signed control-byte test is at ARMv7 `0x6EBC8–0x6EBE4` / ARMv6 `0x703CC–0x703E8`.

Confirmed command semantics from the native branches:

- String byte +1 is a signed STATE_DATA selector. Selector 4 loops over states 0–3; any other value selects only that state.
- String byte +2 is the signed item value.
- String byte +3 is a signed count/control. Zero returns without modifying inventory.
- For a positive control, the handler scans the five integers at `STATE_DATA +0x28` from slot 0 through slot 4. It writes the item value into the first slot containing the empty sentinel `-1`, decreases the remaining positive count, and continues only while a positive remainder remains. It never replaces an occupied slot; when there is no free slot, the add cannot be completed.
- For a negative control, the handler scans the same five slots in order for exact equality with the requested item value. Each match is cleared to `-1` and the negative remainder moves one step toward zero. It stops when the requested number of matches has been removed or the five slots have been checked.
- The special value 90 has a separate path; a positive control logs an error and returns. None of the five map-31 item values uses that special value.

The positive insertion path is ARMv7 `0x6ECAC` onward / ARMv6 `0x704B0` onward. The negative exact-match/clear path begins ARMv7 `0x6EC18` / ARMv6 `0x7041C`. Within those paths, each of the five slot indices is checked in sequence; the corresponding instruction sequence is structurally identical between the slices.

**Consequence for map ID 31:** commands 0–4 each request one insertion into STATE_DATA[0]'s five-slot inventory, in this exact order: item value 0, 2, 3, 7, 5. Each goes to the first currently empty slot; if the state has no empty slot, that command does not overwrite an existing item. The pre-event inventory contents are not inferred here.

### 4.2 Immediate type-0 event index 2 — six-command execution

Descriptor bytes:
`080015000101000000000000000000000000000000000000000000000000`

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x20C4` | `25 01 00 02 00 2F 02` | `ifScript`, category 1, target 2; EventFlag(group 2, bit 47, operation 3/check) expects clear |
| 1 | `0x20CC` | `23 01 00 05` | `skipGotoScript`: enable and configure target 5 |
| 2 | `0x20D1` | `29` | Marker 41; shared command-cursor advance |
| 3 | `0x20D3` | `02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `sentenceScript`; handler does not read the command operands |
| 4 | `0x20E7` | `1C 0F` | `waitScript(15)` |
| 5 | `0x20EA` | `2A` | `ScriptFuncEnd` |

When bit 47 is clear, command 0 branches to index 2 and bypasses the skipGoto configuration. When bit 47 is set, the condition is false and command 1 configures skip target 5. Command 2 is a marker/no-op. In the Free Map selector, sentenceScript does not take its Story-only ending branch; it increments Script+0x10C itself and the common ScriptFunc postamble increments it again. Starting at index 3, execution therefore advances directly to index 5 and does not execute waitScript(15). There is no BGM command in this immediate event.

### 4.3 Deferred type-1 event index 1 — all 42 commands

Descriptor bytes:
`070116000101000000000000000000000000000000000000000000000000`

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x1FC0` | `07 00 00 01` | `itemScript`: STATE_DATA 0, item value 0, count +1 |
| 1 | `0x1FC5` | `07 00 02 01` | `itemScript`: STATE_DATA 0, item value 2, count +1 |
| 2 | `0x1FCA` | `07 00 03 01` | `itemScript`: STATE_DATA 0, item value 3, count +1 |
| 3 | `0x1FCF` | `07 00 07 01` | `itemScript`: STATE_DATA 0, item value 7, count +1 |
| 4 | `0x1FD4` | `07 00 05 01` | `itemScript`: STATE_DATA 0, item value 5, count +1 |
| 5 | `0x1FD9` | `25 01 00 07 00 2F 02` | `ifScript`, category 1, target 7; EventFlag(group 2, bit 47, operation 3/check) expects clear |
| 6 | `0x1FE1` | `23 01 00 29` | `skipGotoScript`: enable and configure target 41 |
| 7 | `0x1FE6` | `29` | Marker 41; shared command-cursor advance |
| 8 | `0x1FE8` | `1C 0A` | `waitScript(10)` |
| 9 | `0x1FEB` | `12 00 0B 02 02 00 00 00 00 00 01 00` | `effectScript`: selector 11, mode 2, STATE_DATA index 0, wait flag 1 |
| 10 | `0x1FF8` | `13 00` | Marker 19; shared command-cursor advance |
| 11 | `0x1FFB` | `1C 0A` | `waitScript(10)` |
| 12 | `0x1FFE` | `00 6F 1F 01 15 01 09` | `addEventText(1,111,9,21)` |
| 13 | `0x2006` | `1C 05` | `waitScript(5)` |
| 14 | `0x2009` | `00 70 A9 00 05 01 02` | `addEventText(0,112,2,5)` |
| 15 | `0x2011` | `1C 0A` | `waitScript(10)` |
| 16 | `0x2014` | `00 71 1F 01 15 01 0C` | `addEventText(1,113,12,21)` |
| 17 | `0x201C` | `1C 05` | `waitScript(5)` |
| 18 | `0x201F` | `00 72 A9 00 05 01 02` | `addEventText(0,114,2,5)` |
| 19 | `0x2027` | `1C 05` | `waitScript(5)` |
| 20 | `0x202A` | `00 73 1F 01 15 01 0C` | `addEventText(1,115,12,21)` |
| 21 | `0x2032` | `1C 05` | `waitScript(5)` |
| 22 | `0x2035` | `00 74 A9 00 05 01 02` | `addEventText(0,116,2,5)` |
| 23 | `0x203D` | `1C 05` | `waitScript(5)` |
| 24 | `0x2040` | `00 75 1F 01 15 01 09` | `addEventText(1,117,9,21)` |
| 25 | `0x2048` | `1C 05` | `waitScript(5)` |
| 26 | `0x204B` | `00 76 A9 00 05 01 02` | `addEventText(0,118,2,5)` |
| 27 | `0x2053` | `1C 05` | `waitScript(5)` |
| 28 | `0x2056` | `00 77 1F 01 15 01 09` | `addEventText(1,119,9,21)` |
| 29 | `0x205E` | `1C 05` | `waitScript(5)` |
| 30 | `0x2061` | `00 78 A9 00 05 01 02` | `addEventText(0,120,2,5)` |
| 31 | `0x2069` | `1C 0F` | `waitScript(15)` |
| 32 | `0x206C` | `18 FF 08 00 08 00 01` | `mapScrollScript`: explicit matrix coordinate (8,0), selector -1 |
| 33 | `0x2074` | `1C 0A` | `waitScript(10)` |
| 34 | `0x2077` | `12 00 0B 02 00 08 00 00 00 00 01 01` | `effectScript`: selector 11, mode 0, matrix coordinate (8,0), wait flag 1 |
| 35 | `0x2084` | `1C 0A` | `waitScript(10)` |
| 36 | `0x2087` | `00 79 5B 02 17 01 00` | `addEventText(2,121,0,23)` |
| 37 | `0x208F` | `1C 0A` | `waitScript(10)` |
| 38 | `0x2092` | `18 00 1C 01 08 00 01` | `mapScrollScript`: selector 0, scroll to STATE_DATA[0]'s current head-base |
| 39 | `0x209A` | `29` | Marker 41; shared command-cursor advance |
| 40 | `0x209C` | `04 02 00 2F 01` | `flagScript` → EventFlag(group 2, bit 47, operation 1/set) |
| 41 | `0x20A2` | `2A` | `ScriptFuncEnd` |

The eleven numeric EventText argument tuples, in execution order, are:
`(1,111,9,21)`, `(0,112,2,5)`, `(1,113,12,21)`, `(0,114,2,5)`, `(1,115,12,21)`, `(0,116,2,5)`, `(1,117,9,21)`, `(0,118,2,5)`, `(1,119,9,21)`, `(0,120,2,5)`, and `(2,121,0,23)`. These are native EventData arguments, not localized lines or assumed speaker labels.

**Effect paths:** command 9 is selector 11/mode 2 targeting STATE_DATA[0]'s current head-base. Unlike map30's corresponding effect command, byte +10 is 1, so it enters Script control state 18 and waits for the base-point YAS animation to finish. Command 34 is selector 11/mode 0 at matrix coordinate (8,0), also with wait flag 1; it likewise waits for its base-point YAS animation. Command 32 first scrolls to the explicit (8,0) matrix coordinate; command 38 later scrolls to STATE_DATA[0]'s current head-base. No generic selector-18 cursor atlas effect occurs in this map31 deferred event.

**Wait counters:** waitScript arguments are 10, 10, 5, 10, 5, 5, 5, 5, 5, 5, 5, 15, 10, 10, 10 at command indices 8, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 35, 37 respectively. Native waitScript stores twice the argument and decrements once per Script/EventCtrl wait-update pass; these values are not seconds or guaranteed rendered frames.

### 4.4 Startup order, flag persistence and bounded interpretation

The native startup path already established for the Free Map range 29–34 and 36 applies to map ID 31: the 0xBF mask has bit 2 set for ID31. updateMapView takes the process-1 Script continuation and calls RunStartScript. EventDataInit has already reserved type-0 event index 2 immediately, while it stores deferred type-1 event index 1 in Script+0x118. RunStartScript releases that deferred event behind the immediate type-0 event. Thus **event index 2 runs before event index 1**, despite the lower descriptor index of type 1.

The type-2 record at event index 0 and type-4 records at indexes 3–5 are not part of this immediate/deferred startup pair. The native EventCheck dispatch distinguishes event types 2 (CheckBaseEvent) and 4 (CheckExtraEvent); do not merge these triggered-event records into the startup queue without an independent caller trace.

**Flag gate and terminal write:**

- Both startup events check the same EventFlag group 2, bit 47, operation 3 (read-only check), expected clear.
- In the immediate type-0 event, clear → branch to command 2 and bypass skipGoto; set → configure skip target 5.
- In the deferred type-1 event, the five itemScript additions occur first, before its bit check at command 5. Clear → branch to command 7 and bypass skipGoto; set → command 6 configures skip target 41.
- Command 40 sets EventFlag(group 2, bit 47, operation 1). The group-2 native common tail persists its sixteen words through SaveData::Skip/direct_flag.dat.
- Opcode 35 only configures Script+0x11C. The actual jump occurs later only when Script::skip() receives a skip request; it is not an automatic branch. Therefore a set bit enables the respective configured skip destinations but does not, by itself, skip the event.

**Inferred:** bit 47 behaves as a persistent completion/skip-enable marker for this map-31 startup event pair. The player-facing name of the bit and whether an actual skip request is made remain Open. The first five inventory writes are confirmed as ordered attempts to add values 0, 2, 3, 7 and 5 to STATE_DATA[0], but the pre-event contents of that inventory and the localized names of those item IDs are not assigned here.


## 5. Map ID 32 — section 33 (first structural checkpoint)

**Source:** original `freemap.dat` with SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`. Game map ID 32 maps to 1-based section 33.

**Confirmed native section/event directory:**

- Section file bounds: `[0x416F1,0x438F2)`; size `0x2201`.
- The two dimension factors at section offset `0x597` are 21 and 21. Native post-span data-end is `0x0C7F`; control byte `0x0C` selects mode 0 and twelve prefix records.
- Prefix records run from `0x0C80` through `0x0CF8`; the 256 chained signed-BE16 cursor reads start at `0x0CF8`. First read: offset `0x0CF8`, delta +26, next cursor `0x0D14`. Last read: offset `0x1622`, delta 0, next cursor `0x1624`.
- Event-count byte is at section offset `0x1624` (file offset `0x42D15`), value 16. The parser consumes all records through section offset `0x2201`; trailing bytes: zero.

| Event index | Type byte | Descriptor section offset | Descriptor file offset | Nested commands |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x1625` | `0x42D16` | 12 |
| 1 | 1 | `0x168A` | `0x42D7B` | 29 |
| 2 | 4 | `0x1752` | `0x42E43` | 16 |
| 3 | 4 | `0x17D2` | `0x42EC3` | 23 |
| 4 | 4 | `0x1869` | `0x42F5A` | 51 |
| 5 | 3 | `0x19DE` | `0x430CF` | 28 |
| 6 | 3 | `0x1AC0` | `0x431B1` | 28 |
| 7 | 4 | `0x1BA2` | `0x43293` | 9 |
| 8 | 3 | `0x1C05` | `0x432F6` | 28 |
| 9 | 3 | `0x1CE7` | `0x433D8` | 28 |
| 10 | 2 | `0x1DC9` | `0x434BA` | 9 |
| 11 | 2 | `0x1E21` | `0x43512` | 9 |
| 12 | 3 | `0x1E79` | `0x4356A` | 28 |
| 13 | 3 | `0x1F5B` | `0x4364C` | 28 |
| 14 | 3 | `0x203D` | `0x4372E` | 28 |
| 15 | 3 | `0x211F` | `0x43810` | 28 |

This is a structural checkpoint. Event0 is type0 and event1 is type1; their startup order must be derived from the native reservation/deferred-release path, not assumed solely from their descriptor indices. The other fourteen records are kept separate until their native EventCheck/trigger path is relevant. No flag semantics are assigned here.


### 5.1 Immediate type-0 event index 0 — twelve commands

Descriptor bytes:
`02000b0c0101000000000000000000000000000000000000000000000000`

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x1645` | `04 00 00 01 01` | `flagScript` → EventFlag(group 0, bit 1, operation 1/set) |
| 1 | `0x164B` | `04 00 00 02 01` | `flagScript` → EventFlag(group 0, bit 2, operation 1/set) |
| 2 | `0x1651` | `04 00 00 03 01` | `flagScript` → EventFlag(group 0, bit 3, operation 1/set) |
| 3 | `0x1657` | `04 00 00 04 01` | `flagScript` → EventFlag(group 0, bit 4, operation 1/set) |
| 4 | `0x165D` | `29` | Marker 41; shared command-cursor advance |
| 5 | `0x165F` | `29` | Marker 41; shared command-cursor advance |
| 6 | `0x1661` | `25 01 00 08 00 31 02` | `ifScript`, category 1, target 8; EventFlag(group 2, bit 49, operation 3/check) expects clear |
| 7 | `0x1669` | `23 01 00 0B` | `skipGotoScript`: enable and configure target 11 |
| 8 | `0x166E` | `1F 02` | `bgmPlayScript`: request BGM track selector 2 |
| 9 | `0x1671` | `02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `sentenceScript`; handler does not read the command operands |
| 10 | `0x1685` | `1C 0F` | `waitScript(15)` |
| 11 | `0x1688` | `2A` | `ScriptFuncEnd` |

Commands 0–3 set four distinct bits in EventFlag group 0, in order: 1, 2, 3 and 4. These are group-0 flag writes, not the group-2 persistent-save path described below.

Command 6 tests group-2 bit 49. If clear, it branches directly to command 8, bypassing skipGoto. If set, the condition is false and command 7 configures skip target 11. The skip target is only consumed after a separate Script::skip() request; skipGoto does not automatically end the event.

Command 8 requests BGM selector 2. In the Free Map selector, command 9 sentenceScript increments Script+0x10C internally and the common ScriptFunc postamble increments it again, so execution advances directly to command 11 and does not execute waitScript(15). There are no additional BGM commands in this immediate event.

### 5.2 Deferred type-1 event index 1 — all 29 commands

Descriptor bytes:
`01010b0d0101000000000000000000000000000000000000000000000000`

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x16AA` | `25 01 00 02 00 31 02` | `ifScript`, category 1, target 2; EventFlag(group 2, bit 49, operation 3/check) expects clear |
| 1 | `0x16B2` | `23 01 00 1C` | `skipGotoScript`: enable and configure target 28 |
| 2 | `0x16B7` | `29` | Marker 41; shared command-cursor advance |
| 3 | `0x16B9` | `1C 0A` | `waitScript(10)` |
| 4 | `0x16BC` | `00 6F 1F 01 18 01 05` | `addEventText(1,111,5,24)` |
| 5 | `0x16C4` | `1C 05` | `waitScript(5)` |
| 6 | `0x16C7` | `00 70 A9 00 22 01 07` | `addEventText(0,112,7,34)` |
| 7 | `0x16CF` | `1C 0A` | `waitScript(10)` |
| 8 | `0x16D2` | `00 71 1F 01 18 01 05` | `addEventText(1,113,5,24)` |
| 9 | `0x16DA` | `1C 05` | `waitScript(5)` |
| 10 | `0x16DD` | `00 72 A9 00 22 01 07` | `addEventText(0,114,7,34)` |
| 11 | `0x16E5` | `1C 05` | `waitScript(5)` |
| 12 | `0x16E8` | `00 73 1F 01 18 01 05` | `addEventText(1,115,5,24)` |
| 13 | `0x16F0` | `1C 05` | `waitScript(5)` |
| 14 | `0x16F3` | `00 74 A9 00 22 01 07` | `addEventText(0,116,7,34)` |
| 15 | `0x16FB` | `1C 05` | `waitScript(5)` |
| 16 | `0x16FE` | `00 75 1F 01 18 01 05` | `addEventText(1,117,5,24)` |
| 17 | `0x1706` | `1C 0F` | `waitScript(15)` |
| 18 | `0x1709` | `18 FF 03 02 08 00 01` | `mapScrollScript`: explicit matrix coordinate (3,2), selector -1 |
| 19 | `0x1711` | `1C 0A` | `waitScript(10)` |
| 20 | `0x1714` | `12 00 12 00 00 01 01 00 00 00 00 01` | `effectScript`: selector 18, mode 0, matrix coordinate (1,1), wait flag 0 |
| 21 | `0x1721` | `12 01 12 00 00 05 01 00 00 00 01 01` | `effectScript`: selector 18, mode 0, matrix coordinate (5,1), wait flag 1 |
| 22 | `0x172E` | `1C 0A` | `waitScript(10)` |
| 23 | `0x1731` | `00 76 5B 02 17 01 00` | `addEventText(2,118,0,23)` |
| 24 | `0x1739` | `1C 0A` | `waitScript(10)` |
| 25 | `0x173C` | `18 00 1C 01 08 00 01` | `mapScrollScript`: selector 0, scroll to STATE_DATA[0]'s current head-base |
| 26 | `0x1744` | `1E 00 01 00 14` | `bgmFadeScript`; gate byte +1 is 0, so no BGM change occurs |
| 27 | `0x174A` | `04 02 00 31 01` | `flagScript` → EventFlag(group 2, bit 49, operation 1/set) |
| 28 | `0x1750` | `2A` | `ScriptFuncEnd` |

The eight numeric EventText argument tuples, in execution order, are:
`(1,111,5,24)`, `(0,112,7,34)`, `(1,113,5,24)`, `(0,114,7,34)`, `(1,115,5,24)`, `(0,116,7,34)`, `(1,117,5,24)`, and `(2,118,0,23)`. These are native EventData arguments, not localized lines or assumed speaker labels.

**Selector-18 effect sequence:** command 20 adds a generic base-cursor marker at matrix coordinate (1,1) with wait flag 0. Command 21 adds a second marker at (5,1), then with wait flag 1 enters Script control state 18. The selector-18 mode-0 handler stores both marker positions in the Script+0x76C vector, uses the generic base-cursor effect path (`base_flash.png`, Script+0x75C=1, subtype selector-17=1), and the EventCtrl update waits until its >60-call completion threshold clears the vector and releases state 18. Thus the wait is attached to the second command and covers the pending pair of cursor positions; neither command is a map-scroll instruction.

Command 18 independently performs a map scroll to explicit matrix coordinate (3,2). Command 25 later scrolls to the current STATE_DATA[0] head-base. The two scroll commands and two cursor-effect positions are separate operations.

WaitScript arguments are 10, 5, 10, 5, 5, 5, 5, 15, 10, 10 and 10 at indexes 3, 5, 7, 9, 11, 13, 15, 17, 19, 22 and 24. Native waitScript stores twice the argument and decrements once per Script/EventCtrl wait-update pass; these values are not seconds or guaranteed rendered frames.

### 5.3 Startup ordering and group-2 completion/skip gate

Map ID 32 is in the set-bit branch of FreeMap mask 0xBF (offset 3). EventDataInit runs across the descriptor list: event index 0 (type 0) passes its immediate-appearance check and is reserved directly; event index 1 (type 1) passes its appearance check but is stored in Script+0x118. RunStartScript later releases that deferred event behind the immediate type-0 event. Therefore **type-0 event index 0 executes before type-1 event index 1**.

The startup read/write pair is specific to EventFlag group 2, bit 49:
- Type-0 command 6 and type-1 command 0 both check operation 3 (read-only), expecting the bit clear.
- When the bit is clear, the two ifScript predicates branch past their skipGoto commands (to indexes 8 and 2 respectively).
- When the bit is set, the predicates fall through and the events configure skip targets 11 and 28.
- Type-1 command 27 sets EventFlag(group 2, bit 49, operation 1). The group-2 EventFlag common tail copies all sixteen group-2 words into SaveData::Skip+0x28 and calls SaveData::Skip::save().

The two skipGoto commands configure Script+0x11C; they do not themselves jump. Script::skip() consumes the configured target only after a separate skip request. **Inferred:** bit 49 is a persistent map-32 startup completion/skip-enable marker, not an automatic event-suppression flag. The four group-0 bits set by the first event (1–4) are separate script flags; no player-facing meanings are assigned to them here.

**Open:** the consumers and wider persistence of group-0 bits 1–4; localized names/speaker meanings of the eight EventText tuples; live presentation/timing. The base_flash selector-to-cell mapping is confirmed and connected to SDL; physical Windows presentation parity remains unverified. Do not equate group-2 bit49's meaning with map29 bit43, map30 bit45 or map31 bit47.


### 5.4 Startup group-0 flags gate eight BattleFunc area-event records

The four group-0 mutations in immediate event index0 have direct native consumers in the same section: eight type-3 descriptors (event indexes 5, 6, 8, 9, 12, 13, 14 and 15). This relationship is established by matching their descriptor predicates to the already cross-checked native `IsEventAppear → ConditionCheck(category 1) → EventFlag(operation 3)` path, then matching the type-3 EventCheck caller to the native `CheckAreaEvent` implementation.

**Appearance predicate for the eight records.** All eight descriptors have type byte +1 = 3, appearance byte +6 = 1, condition category byte +7 = 1, and condition payload:
- signed BE16 at descriptor +8..+9 = the bit index;
- byte +10 = `0x80`, i.e. low seven bits group 0 and high bit expected state 1.

ConditionCheck category 1 calls EventFlag(group, bitIndex, operation 3/check) and compares the returned bit with byte +10's high bit. Therefore each of these records passes IsEventAppear only when its indicated group-0 bit is set.

**Exact event-to-startup-flag and area mapping:**

| Event index | Group-0 bit required set | Descriptor +2/+3 | CheckAreaEvent anchor args (+2−1,+3−1) | Size (+4×+5) | Owner filter (+19) |
|---:|---:|---:|---:|---:|---:|
| 5 | 1 | (17,19) | (16,18) | 1×1 chip | 0 |
| 6 | 2 | (15,19) | (14,18) | 1×1 chip | 0 |
| 8 | 1 | (17,19) | (16,18) | 1×1 chip | 1 |
| 9 | 2 | (15,19) | (14,18) | 1×1 chip | 1 |
| 12 | 3 | (5,19) | (4,18) | 1×1 chip | 0 |
| 13 | 3 | (5,19) | (4,18) | 1×1 chip | 1 |
| 14 | 4 | (3,19) | (2,18) | 1×1 chip | 0 |
| 15 | 4 | (3,19) | (2,18) | 1×1 chip | 1 |

All eight have descriptor +18 = 0 and +20 = 0. The type-3 EventCheck call uses descriptorByte18=0. The paired owner-filter records share the same area anchor and same required flag, but use owner filters 0 and 1 separately. The table keeps descriptor coordinates and the values actually passed to getEventPos distinct; it does not rename these coordinates as screen positions.

**Runtime caller and type-3 predicate:**

- `Scene::Game::BattleFunc` iterates the 30 ARMY_DATA rows and calls `EventCheck(3,0,armyIndex,0)` for the current loop index. The paired direct call sites are ARMv7 `0x2F174` and ARMv6 `0x30130`.
- `Scene::Game::EventCheck` forwards those arguments to Script::EventCheck. GetTargetEvent filters through IsEventAppear, then matches event type 3 and descriptor byte +18 = 0.
- The type-3 branch calls `Script::CheckAreaEvent(eventIndex,armyIndex)`: ARMv7 body `0x6FB18`, ARMv6 `0x7134C`.
- CheckAreaEvent computes the event anchor with `getEventPos(descriptor[+2]-1, descriptor[+3]-1)`, obtains the current interpolated `Game::GetArmyPoint(armyIndex)`, and tests whether that point lies inside the descriptor width/height rectangle measured in chip dimensions.
- It then checks descriptor +19 against `Game::getArmyUser(armyIndex)`; value 4 is the wildcard, but these eight records use filters 0 or 1. On a qualified path it stores the event attribution with `setArmyEvent(armyIndex,eventIndex)` and `setEventArmy(armyIndex)`. A geometry/owner miss clears army-event attribution and returns false. +20 duplicate suppression is zero in all eight records.

**Confirmed startup-to-trigger connection:** immediate startup commands set group-0 bits 1, 2, 3 and 4 before the deferred type-1 event runs. Those are exactly the four distinct bits required by the eight type-3 descriptors' IsEventAppear checks. Once the ordinary BattleFunc area scan evaluates them, the records can be considered for moving armies in their respective one-chip areas, separated by owner filter 0/1.

**Boundaries:** this proves the static eligibility gate and the native spatial/owner trigger. It does not prove that a live army actually enters a coordinate, that a queued script is presented to the player, or the localized/game-facing names of the eight events. The type-3 nested command bodies are decoded separately from the descriptor trigger and remain the next analysis target if their in-game effects are needed. No player-facing meaning is assigned to group-0 bits 1–4.


### 5.5 Eight type-3 area scripts — shared 28-command template

The eight type-3 records (event indexes 5, 6, 8, 9, 12, 13, 14 and 15) were compared as raw nested-command byte strings. Each contains exactly 28 commands. Only command indexes **9, 17, 26 and 27** differ. Indexes 9/17/26 vary only the STATE_DATA selector (0 or 1); index 27 varies only the group-0 bit cleared.

| Event index | Required group-0 bit | Descriptor owner filter (+19) | generalMessage state at 9/17/26 | Final clear |
|---:|---:|---:|---:|---|
| 5 | 1 | 0 | 0 | group0 bit1 |
| 6 | 2 | 0 | 0 | group0 bit2 |
| 8 | 1 | 1 | 1 | group0 bit1 |
| 9 | 2 | 1 | 1 | group0 bit2 |
| 12 | 3 | 0 | 0 | group0 bit3 |
| 13 | 3 | 1 | 1 | group0 bit3 |
| 14 | 4 | 0 | 0 | group0 bit4 |
| 15 | 4 | 1 | 1 | group0 bit4 |

The owner-filter pairs (5/8, 6/9, 12/13, 14/15) are byte-identical templates apart from those four parameter positions. The selected STATE_DATA row matches the descriptor owner filter.

#### Full raw command list — event index 5 reference template

Offsets are section-relative. Event5 descriptor begins at `0x19DE`; its commands begin at `0x19FE`.

| Index | Offset | Raw command |
|---:|---:|---|
| 0 | `0x19FE` | `03 06 00 0B 03 00 00 00 00 00 64` |
| 1 | `0x1A0A` | `25 00 00 1B 06 00 0B 03 00 00 00 00 00 4B` |
| 2 | `0x1A19` | `27 06 00 03 00 03 00 03 00 0B 00 0B 00 14` |
| 3 | `0x1A28` | `29` |
| 4 | `0x1A2A` | `1C 0A` |
| 5 | `0x1A2D` | `00 87 5B 02 00 01 00` |
| 6 | `0x1A35` | `1C 05` |
| 7 | `0x1A38` | `03 05 00 01 02 00 00 00 00 00 03` |
| 8 | `0x1A44` | `1C 05` |
| 9 | `0x1A47` | `01 8A A9 00 00 01 02 02 02 04 02 02 02` |
| 10 | `0x1A55` | `26 00 1B` |
| 11 | `0x1A59` | `29` |
| 12 | `0x1A5B` | `1C 0A` |
| 13 | `0x1A5E` | `00 88 5B 02 00 01 00` |
| 14 | `0x1A66` | `1C 05` |
| 15 | `0x1A69` | `03 05 00 01 02 00 00 00 00 00 05` |
| 16 | `0x1A75` | `1C 05` |
| 17 | `0x1A78` | `01 8A A9 00 00 01 04 04 02 02 02 02 02` |
| 18 | `0x1A86` | `1C 0A` |
| 19 | `0x1A89` | `26 00 1B` |
| 20 | `0x1A8D` | `29` |
| 21 | `0x1A8F` | `1C 0A` |
| 22 | `0x1A92` | `00 89 5B 02 00 01 00` |
| 23 | `0x1A9A` | `1C 05` |
| 24 | `0x1A9D` | `03 05 00 01 02 00 00 00 00 00 07` |
| 25 | `0x1AA9` | `1C 05` |
| 26 | `0x1AAC` | `01 8A A9 00 00 01 02 02 02 04 02 02 02` |
| 27 | `0x1ABA` | `04 00 00 01 00` |

For the other seven records, commands 0–8, 10–16 and 18–25 match this template byte-for-byte. The three generalMessage commands (9/17/26) have only byte +4 changed to state 0 or 1. Command27 has only its BE16 bit index changed to 1, 2, 3 or 4.

#### Random gate and route selection

Command0 is opcode3 expressionScript, outer selector6, Script integer slot11, mode3 and literal100. The common expression parser therefore calls `Common::Random(101)` and selector6 assigns the result to Script+0x78[11]. Paired sites: expressionScript ARMv7 `0x703A0` / ARMv6 `0x71BD8`; selector6 assignment branch ARMv7 `0x7077C` / ARMv6 `0x71FA8`.

Command1 is opcode37 ifScript, category0, target27. It evaluates expression variable type6 / argument11 (Script+0x78[11]) with operator3 (greater-than) against literal75. If the random value is 76–100, control jumps directly to command27 and clears the gate flag without EventText or troop addition. Values 0–75 continue to command2.

Command2 is opcode39 randomGoto, bound6, candidate BE16 targets [3,3,3,11,11,20]. Handler ARMv7 `0x6E0F0` / ARMv6 `0x6F8EC` selects one target entry and lands on that target after the common cursor increment. The encoded multiplicities are 3/6, 2/6 and 1/6 respectively; these are table weights, not measured RNG frequencies.

#### Three execution branches

- Target3: wait10 → message tuple (2,135,0,0) → wait5 → expression action5 adds 3 soldiers to the current EventArmy → wait5 → generalMessage for selected state → goto27.
- Target11: wait10 → message tuple (2,136,0,0) → wait5 → add 5 soldiers to current EventArmy → wait5 → generalMessage → wait10 → goto27.
- Target20: wait10 → message tuple (2,137,0,0) → wait5 → add 7 soldiers to current EventArmy → wait5 → generalMessage → falls through to command27.

The opcode0 native argument order is `addEventText(byte[+3], byte[+1], signed(byte[+6]), byte[+4])`; command byte +5 is not used. This is why the three payloads resolve to (2,135,0,0), (2,136,0,0) and (2,137,0,0).

#### What the three troop-add operations mutate

Commands7/15/24 are opcode3 expressionScript outer selector5, BE16 subselector1, operation2/add, with literal RHS 3, 5 and 7. The selector5 native branch uses the current event-army index at Game+0xA800 and modifies that ARMY_DATA row's +0x08 soldier count. It does not create an army and does not add STATE_DATA inventory items.

Paired native outer-selector-5 sites: ARMv7 `0x70578` / ARMv6 `0x71DA8`. The selected row is in the 30-record array at Game+0x9D50, stride0x38. The native operation caps the row intermediate at 999 and then calls Game::GetSoldier(owner) (ARMv7 `0x130DC` / ARMv6 `0x13B24`), which totals occupied BASE_DATA soldiers and ARMY_DATA soldiers for that owner. If the owner total is at least 1000, the current event army is reduced by the excess above999. When the resulting current-row count is <=0, the source-base direction reservation bit for that owner is cleared and ArmyInit(currentEventArmy) runs. The current-event-army value is set by the successful CheckAreaEvent path described in section 5.4.

#### Dynamic generalMessage data

Each opcode1 generalMessageScript command selects STATE_DATA row 0 or 1 and reads its +0x14 field as `generalId`. It submits:
`addEventText(0, 138 + generalId, generalId + 1, command[6 + generalId] + generalOffset[generalId])`.
The first eight generalOffset words are [0,5,10,15,24,29,34,20]. The general ID is runtime state; no localized text or specific name is inferred here. The native command string is 13 bytes, while the handler's dynamic byte index is left exactly as implemented in the original binary rather than padded or normalized in this analysis.

#### One-shot gate clear and implicit end

Command27 is opcode4 flagScript and clears group0 bit1/2/3/4 according to its event pair. Since both owner-filter descriptors for each bit share that same IsEventAppear condition, a completed event script disables both variants until a later writer sets the bit again. If command1 takes the >75 branch, the bit is still cleared without EventText or troop addition. **Inferred from the branch graph:** each group0 bit gates a one-shot spatial-event opportunity shared by its owner0/owner1 pair.

No one of the eight 28-command lists contains opcode42 ScriptFuncEnd. After command27, the common cursor increment advances to index28, equal to the list length; ScriptFunc ends the event and calls ScriptFuncEnd through its normal end-of-list path. The lists terminate by length, not an explicit opcode42.

#### Absent command classes

None of the eight scripts contains opcode18 effectScript, opcode22 toneScript, opcode24 mapScrollScript, opcode25 mapFillScript or opcode26 mapWriteScript. They do not perform map-fill, map-rewrite, tone or explicit effect operations.
