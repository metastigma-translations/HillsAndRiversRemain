# map.dat section 10 — Story resource structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

Indexed header bytes `00 01 00 0D 00 00 00 3C`: version1, 13 sections, header size `0x3C`.

Section10 is zero-based section index9 / one-based section number10. File bounds `[0x12767,0x1622B)`, size `0x3AC4` (15,044 bytes), section SHA-256 `1cc6d90fae60f3dc63c4c93c8baa8bbd36c3f4c0481e808558a41d77bb155e15`.

Current-main parser implementations were followed on the original bytes: `tools/inspect_map_pack.py` 82ce90cce04eb35cfb128000328bb63e82e8e2ab; `tools/inspect_map_event_directory.py` a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d; `tools/inspect_map_events.py` 5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab. The nested decoder below uses the same signed-length, marker+payload construction as the current event parser.

## Confirmed prefix and 256-cell cursor path

- Extent factors at section offsets `0x597/0x598`: `30,30`.
- Post-span control location: `0x59B + 4 × 30 × 30 = 0x13AB`.
- Raw control byte at section offset `0x13AB` is `0x0D`: low two bits select mode1; full native prefix-record count is13.
- Prefix payload begins at `0x13AC`; mode1 uses one entry per prefix group, so 13 groups of one.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x13AC` | 0 | `0x13AD` |
| 1 | 1 | `0x13AD` | 6 | `0x13B4` |
| 2 | 2 | `0x13B4` | 8 | `0x13BD` |
| 3 | 3 | `0x13BD` | 10 | `0x13C8` |
| 4 | 4 | `0x13C8` | 6 | `0x13CF` |
| 5 | 5 | `0x13CF` | 4 | `0x13D4` |
| 6 | 6 | `0x13D4` | 10 | `0x13DF` |
| 7 | 7 | `0x13DF` | 10 | `0x13EA` |
| 8 | 8 | `0x13EA` | 12 | `0x13F7` |
| 9 | 9 | `0x13F7` | 12 | `0x1404` |
| 10 | 10 | `0x1404` | 14 | `0x1413` |
| 11 | 11 | `0x1413` | 14 | `0x1422` |
| 12 | 12 | `0x1422` | 8 | `0x142B` |

- Chained signed-BE16 table begins at section offset `0x142B`.
- First signed delta is `+328` (`0x0148`), producing initial cursor `0x1575` after the two-byte delta field.
- All 256 chained signed-BE16 reads complete. Final cursor and event-count byte offset are `0x2B45`; event count is15.
- First descriptor begins at `0x2B46`; all 15 descriptors and nested command vectors consume through exclusive section end `0x3AC4`; trailing bytes0.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x12767`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x2B46` | `0x152AD` | 12 | `00 00 00` | `5804c374600211d8dcb88b62bee3c4535844a9fe64788ad3ce43ecac3f99dc7f` |
| 1 | 1 | `0x2BAD` | `0x15314` | 145 | `00 00 00` | `0212a670be8c099e0a2a4b0ae2fe2985e05686ac71646a4071b1e025a24eb2ac` |
| 2 | 4 | `0x2EE5` | `0x1564C` | 16 | `03 01 02` | `b71a0549a612c07acd69d1f950f4b3cbc548c0bb261aef527e2a7d06c341caed` |
| 3 | 4 | `0x2F5E` | `0x156C5` | 12 | `03 01 03` | `0d4e10d0c0172849ddfbbba4215f149f92f592f161055e269b7d316ad8f46f94` |
| 4 | 4 | `0x2FC1` | `0x15728` | 12 | `03 01 04` | `eee7ce85a1294d1069d7661ec81e589000320b7918a22fff41f74a602aaad97c` |
| 5 | 4 | `0x3024` | `0x1578B` | 89 | `04 01 00` | `6999dc4a9176597e8d38dc1be73b732d8260ec332f737f3c1ea2f5990eab5d4a` |
| 6 | 4 | `0x322F` | `0x15996` | 89 | `04 02 00` | `be4e71bb3227436affd642a07b6eab1af9526b6f31a89880e2a34ca553143581` |
| 7 | 4 | `0x343A` | `0x15BA1` | 89 | `04 03 00` | `b6203c380463dd828af5287b49f9124d3ce5d9d573f3f0430644c3021d5c30a3` |
| 8 | 4 | `0x3645` | `0x15DAC` | 4 | `04 00 00` | `e2f26cffe8a5cd70ff7b5817782b977371453186ecf880900fcc3e301e212868` |
| 9 | 2 | `0x3679` | `0x15DE0` | 12 | `04 04 00` | `2617351f0bc96c2709840f2cbe43eb766d216a3e1ea612682dc68732c127e413` |
| 10 | 2 | `0x36EF` | `0x15E56` | 7 | `04 04 00` | `8ac205b08ecbf6b87fbf8de97fa046e831ed521f6053a9e260c1d61c7623f4b8` |
| 11 | 2 | `0x373E` | `0x15EA5` | 7 | `04 04 00` | `a9dd163930b090bd4b0be915417366ea26a577aaf9786823c0837517bc5127d6` |
| 12 | 2 | `0x378D` | `0x15EF4` | 7 | `04 04 00` | `d544a37b4420c20aaf80e2f2176e058138238e2384700b056aa5ba1a7fafbc42` |
| 13 | 2 | `0x37DC` | `0x15F43` | 7 | `04 04 00` | `cfd9a1005ecd515aadec8402d85f6cb3ba6a5a17861860578da58a8d795ae1d4` |
| 14 | 4 | `0x382B` | `0x15F92` | 89 | `05 04 00` | `442113fe858def4783c4f85470ea60ae9956f3d6f38e0e4df4f4d52c32dd04ec` |

Numeric event-type inventory: type0 event0; type1 event1; type4 events2–8 and14; type2 events9–13. Paired ARMv6/ARMv7 callers now confirm type4 selectors: events2–4 use selector3 / SetBattle, events5–8 selector4 / SetGameEnd, and event14 selector5 / SetBaseUser. Type2 events9–13 use selector4 / CheckBaseEvent on the ordinary DamageCalculate capture path. The raw +18..+20 bytes remain shown in the directory table as evidence, but the selector/caller mapping is independently documented below.

## Event0 — 12-command immediate type0 startup body

### Exact parse boundary

Event index0 is type0, descriptor section offset 0x2B46 / file offset 0x152AD. Its 30-byte descriptor is:

```
00 00 00 0C 01 01 00 00 00 00 00 00 00 00 00 00
00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

Descriptor +6=0 qualifies for the immediate type0 EventDataInit reservation path. The signed BE16 nested-command count after the descriptor is 00 0C = 12. The nested wire stream is section-relative [0x2B66,0x2BAD) (file [0x152CD,0x15314)), exactly ending at the event1 descriptor. It contains 59 native marker+payload bytes. SHA-256 5804c374600211d8dcb88b62bee3c4535844a9fe64788ad3ce43ecac3f99dc7f, matching the event directory row. The next descriptor is event1/type1 at section offset 0x2BAD.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | 0x2B66 | 09 03 FF 14 FF | 09 FF 14 FF | opcode9 setBaseType: explicit BASE_DATA[20], new base_type_index=-1 (cleanup/removal path) |
| 1 | 0x2B6B | 09 03 FF 31 FF | 09 FF 31 FF | opcode9: explicit BASE_DATA[49], new base_type_index=-1 |
| 2 | 0x2B70 | 09 03 FF 5A FF | 09 FF 5A FF | opcode9: explicit BASE_DATA[90], new base_type_index=-1 |
| 3 | 0x2B75 | 09 03 FF 61 FF | 09 FF 61 FF | opcode9: explicit BASE_DATA[97], new base_type_index=-1 |
| 4 | 0x2B7A | 09 03 FF 60 FF | 09 FF 60 FF | opcode9: explicit BASE_DATA[96], new base_type_index=-1 |
| 5 | 0x2B7F | 09 03 FF 47 FF | 09 FF 47 FF | opcode9: explicit BASE_DATA[71], new base_type_index=-1 |
| 6 | 0x2B84 | 25 06 01 00 08 00 23 02 | 25 01 00 08 00 23 02 | opcode37 ifScript category1: EventFlag group2/bit35 expected clear; true -> index8 |
| 7 | 0x2B8C | 23 03 01 00 0B | 23 01 00 0B | opcode35 skipGoto: configure skip target11 |
| 8 | 0x2B91 | 1F 01 02 | 1F 02 | opcode31 bgmPlayScript: Manager::playBgm(2) |
| 9 | 0x2B94 | 02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00 | 02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00 | opcode2 sentenceScript; handler ignores payload and performs Story final-stage/sole-survivor gate |
| 10 | 0x2BA8 | 1C 01 0F | 1C 0F | opcode28 waitScript value15 -> 30 EventCtrl wait-update passes, but not reached on the ordinary path |
| 11 | 0x2BAB | 2A 00 | 2A | opcode42 ScriptFuncEnd |

### Base cleanup performed by commands0–5

All six opcode9 strings use signed byte +1=-1, so signed byte +2 is the explicit BASE_DATA index. Signed byte +3=-1 selects the handler's cleanup path. In execution order the affected indices are 20, 49, 90, 97, 96 and 71.

For each selected record, the native handler:
- writes base_type_index=-1;
- sets BASE_DATA +0x1C and +0x28 to -1 and +0x30 to 0;
- if Game +0xA624 equals the removed base index, replaces that Game field with the current selected state's STATE_DATA head-base index;
- scans all four STATE_DATA records and clears references that equal the removed base index. The directly observed offsets include STATE_DATA +0x04, +0x08 and +0x10; related 10-element arrays are also reset by the same native branch.

These are six ordered cleanup operations encoded in the event body. Other related per-base/STATE_DATA cleanup fields remain numeric until their readers/writers are mapped; this trace does not relabel them as destination, transport or ownership fields.

### EventFlag branch, skip path and BGM

Command6 is ifScript(category1,target8) with operands selecting EventFlag group2/bit35 and expected state clear. The type1 ConditionCheck returns true when the selected flag is clear:
- if group2/bit35 is clear, ifScript branches directly to command8, bypassing skipGoto;
- if group2/bit35 is set, the condition is false and command7 executes, configuring absolute skip destination11 in Script +0x11C.

Opcode35 only configures the destination; it does not jump immediately. The separate Script::skip() consumes the destination if a player/system skip is actually requested. If consumed, the cursor lands on command11/ScriptFuncEnd and commands8–10 are bypassed. No live skip input is claimed.

On the ordinary non-skipped route, command8 invokes Manager::playBgm(2) via opcode31. The handler passes signed byte +1 unchanged, has no command-level gate, and does not set a Script wait state. Manager's existing current-track/guard checks still apply; the native call is confirmed, actual audible playback is not.

### Final-stage check, cursor and wait behavior

Command9 is opcode2 sentenceScript. The native handler ignores its 19 payload bytes. For Story selector Game +0xA7E4=0 it checks whether Game +0xA7E0 equals final index9; only then does it call isOwnOnlyAlive(). If exactly one of the four states has a non-ruin flag and that state equals Game +0xA7E8, it calls toEndingProcess(). This is a native predicate/call route, not proof the runtime condition is true or an assignment of a player-facing ending label.

sentenceScript increments Script +0x10C internally and returns0. The common ScriptFunc postamble increments the same cursor once more. Therefore command9 advances directly from index9 to index11 and skips the encoded wait15 at command10. If the skip target configured by command7 is actually consumed, Script::skip() lands directly at command11 instead. The waitScript at index10 is therefore not reached on either documented command path. Command11 then calls ScriptFuncEnd.

### Script+0x75C and state18 evidence boundary

This event contains no opcode18/effectScript, no tone/fade wait and no command that writes Script +0x75C. Its six opcode9 cleanup operations target BASE_DATA/STATE_DATA/Game fields; the remaining opcodes are flag check, skip target, BGM play, sentenceScript, waitScript (unreached) and ScriptFuncEnd.

The new-map loader path calls ScriptStackClear, sets the skip target to -1 and then ScriptInit before EventDataInit. ScriptInit writes -1 to Script +0x75C. Event0 itself leaves this field unchanged on its ordinary route. If a configured skip is consumed, Script::skip() calls ScriptInit again, which also restores +0x75C to -1. Thus event0 supplies no observed transition to the release modes0/1 required by the event5–7 opcode18 selector13 wait. This narrows the residual-state search to later event writers, particularly the deferred type1 event1 and any other native code that writes +0x75C. It does not yet prove event1 is the writer or that a live wait hangs.

**Confirmed static semantics:** all12 wire/native records, exact stream bounds/hash and event1 boundary; six base_type_index=-1 cleanup targets; group2/bit35-clear branch; skip destination11; BGM track2 call; sentenceScript final-index9/isOwnOnlyAlive/toEndingProcess gate; double cursor increment skipping wait15; no direct event0 writer to Script+0x75C; ScriptInit reset to -1.

**Open:** actual BASE_DATA/STATE_DATA contents and whether any cleanup branch changes Game +0xA624; group2/bit35 value; actual skip action; Manager BGM guard/current track and audible playback; sole-survivor/ending gate; event0 live execution; the remaining Script+0x75C writer/release dependency in later scripts; section9 live reachability.

## Event1 — 145-command deferred type1 startup body structural checkpoint

### Exact parse boundary

Event index1 is type1, descriptor section offset `0x2BAD` / file offset `0x15314`. Its complete 30-byte descriptor is:

```
01 01 01 0C 01 01 00 00 00 00 00 00 00 00 00 00
00 00 00 00 00 00 00 00 00 00 00 00 00 00
```

Descriptor +6=0 qualifies for the type1 appearance-success branch. The signed BE16 nested-command count immediately after the descriptor is `00 91` = 145. The nested wire stream is section-relative `[0x2BCD,0x2EE5)` (file `[0x15334,0x1564C)`), exactly ending at the event2/type4 descriptor. Across 145 wire records it contains 792 wire bytes and 647 native marker+payload bytes. The native SHA-256 is `0212a670be8c099e0a2a4b0ae2fe2985e05686ac71646a4071b1e025a24eb2ac`, matching the event directory row. The next descriptor is event2 at section offset `0x2EE5`; the parse has no gap or trailing bytes before that descriptor.

The section10 loader's already-confirmed scheduling contract applies: type1 event1 is not reserved in the immediate LoadMapEvent pass. Its index is stored in Script +0x118, then Game::RunStartScript later transfers it to the 16-slot Script queue. This is a deferred-start reservation fact, not a claim that the 145-command body executes inline with the stage-animation transition.

### Opcode census and command-index inventory (native marker bytes)

All145 records were independently decoded from the original `map.dat` wire stream and classified by the native marker byte. The resulting census sums to145 exactly; there are no unclassified marker values in this event.

| Marker | Native opcode / handler family | Count | Command indices |
|---:|---|---:|---|
| `0x00` | 0 — messageScript | 49 | 13,15,17,19,21,23,25,27,29,31,33,35,37,39,41,43,45,47,49,51,53,55,57,59,61,63,65,67,69,72,74,79,81,83,93,95,98,100,105,107,109,111,117,120,122,124,126,133,137 |
| `0x03` | 3 — expressionScript | 3 | 1,2,3 |
| `0x04` | 4 — flagScript | 2 | 130,143 |
| `0x0A` | 10 — setBaseSoldierScript | 2 | 129,142 |
| `0x12` | 18 — effectScript | 2 | 10,132 |
| `0x13` | 19 — shared advance | 2 | 11,134 |
| `0x14` | 20 — fadeScript | 4 | 90,91,113,115 |
| `0x15` | 21 — flashScript | 3 | 77,86,89 |
| `0x1B` | 27 — shared advance | 1 | 135 |
| `0x1C` | 28 — waitScript | 54 | 7,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40,42,44,46,48,50,52,54,56,60,62,64,66,68,70,73,75,78,80,82,84,87,92,94,96,99,102,106,108,110,112,116,118,121,123,125,127,131,136 |
| `0x1E` | 30 — bgmFadeScript | 5 | 58,101,104,114,138 |
| `0x1F` | 31 — bgmPlayScript | 2 | 71,119 |
| `0x20` | 32 — sePlayScript | 4 | 76,85,88,128 |
| `0x23` | 35 — skipGotoScript | 1 | 5 |
| `0x25` | 37 — ifScript | 2 | 4,141 |
| `0x26` | 38 — gotoScript | 1 | 139 |
| `0x29` | 41 — shared advance | 7 | 0,6,8,9,97,103,140 |
| `0x2A` | 42 — ScriptFuncEnd | 1 | 144 |

The native command-string lengths (marker + payload; excluding the signed wire-length byte) have this distribution: length1=9, length2=62, length3=1, length4=1, length5=7, length6=5, length7=55, length11=3, length12=2. This is a raw structure census only; it does not assign command-operand meaning beyond the native opcode dispatch table. The branch targets, EventText fields, waits, effects, flags and owner/state side effects remain subject to the handler-by-handler pass below.

## Event1 commands1–3 — expressionScript selector3 team transitions (paired native handler semantics)

### Exact command operands

The first three expressionScript records are:

| Command | Section offset | Native command bytes | Outer action | STATE_DATA row | Value source | Resolved RHS |
|---:|---:|---|---:|---:|---|---:|
| 1 | `0x2BCF` | `03 03 00 01 00 00 00 00 00 00 01` | 3 | 1 | +5=0: signed BE32 literal at +7..+10 | 1 |
| 2 | `0x2BDB` | `03 03 00 02 00 00 00 00 00 00 01` | 3 | 2 | +5=0: signed BE32 literal at +7..+10 | 1 |
| 3 | `0x2BE7` | `03 03 00 03 00 00 00 00 00 00 01` | 3 | 3 | +5=0: signed BE32 literal at +7..+10 | 1 |

All three have signed byte +4=0, so no expression prelude randomization occurs. Byte +5=0 means the BE32 at +7..+10 is used directly; GetExpressionVariable is not called. Their BE16 target at +2..+3 selects STATE_DATA rows1,2,3 respectively.

### Selector3 side effect and final write

The same native selector-3 branch is independently documented in `docs/BETRAY_FUNC_NOTES.md` and appears at paired addresses:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| expressionScript entry | `0x703A0` | `0x71BD8` |
| require resolved RHS <=3 | `0x704F8–0x70500` | `0x71D28–0x71D30` |
| read selected STATE_DATA +0x00 and compare to RHS | `0x70504–0x70524` | `0x71D34–0x71D54` |
| conditional BetrayFunc call | `0x70528–0x70530` | `0x71D58–0x71D60` |
| common final STATE_DATA team write | `0x707EC` | `0x71FDC` |

For each command, RHS1 is within the native 0..3 selector-3 range. If the selected row's existing STATE_DATA +0x00 differs from1, expressionScript invokes `Scene::Game::BetrayFunc(stateIndex,1)`; if it already equals1, that call is skipped. Both paths then reach the outer common store which writes1 to the selected STATE_DATA +0x00. Thus on the full synchronous command path these three records set team index1 on STATE_DATA rows1,2,3 in order; row0 is not targeted by these three commands.

The persistent STATE_DATA team write belongs to expressionScript's common caller path, not BetrayFunc itself. BetrayFunc performs the conditional base/garrison/army/Sally transitions documented in `docs/BETRAY_FUNC_NOTES.md`; their actual rows, soldiers, free-army availability and presentation outcomes remain dependent on the runtime snapshot. Do not equate numeric team index1 with a player-facing faction name.

These three actions return synchronously when the native branch completes. The shared ScriptFunc postamble therefore advances the cursor after each command, and all three are consumed in command order before command4's category1 EventFlag gate unless an earlier native synchronous exit/invalid input path applies. The commands themselves provide no Script+0x75C or state18 write.

**Confirmed:** all three literal RHS values and target rows; operation-3 RNG mode disabled; paired selector3 range/compare/call/common-store path; conditional BetrayFunc(state,1); final STATE_DATA rows1–3 +0x00 writes.

**Open:** initial team words and whether each BetrayFunc call is taken; exact runtime BetrayFunc base/garrison/army/Sally results; external presentation requests; any indirect writes by BetrayFunc to Script-owned effect state (the direct effectScript calls are separately traced below).

## Event1 command10 — mode2 base-point effect sets +0x75C and releases state18 (paired ARMv6/ARMv7)

### Exact command record

Event1 command10 is at section offset `0x2C09` / file offset `0x15370`. Its complete wire record and native command string are:

- wire: `12 0B 00 0B 02 02 00 00 00 00 00 01 00`
- native marker+payload (wire signed-length byte excluded): `12 00 0B 02 02 00 00 00 00 00 01 00`

The fields consumed by `Script::effectScript` are:
- command +2 = signed effect selector11;
- command +4 = signed placement mode2;
- command +5 = signed STATE_DATA index0;
- command +6 is not consumed by this mode-2 selector-11 branch;
- command +10 = signed wait flag1.

### Mode2 / selector11 native side effects

The paired handler entries are ARMv7 `0x72E64` and ARMv6 `0x746A0`. The branch compares selector11 and mode2, then:

1. Opens/loads the Script-owned YAS animation object at Script +0x7C0 when its animation texture has not yet been loaded.
2. Reads the signed state index0 from command +5, resolves `STATE_DATA[0].headBaseIndex` at STATE_DATA +0x04, then resolves that BASE_DATA row and reads its hit-test origin at BASE_DATA +0x84/+0x88.
3. Converts that point with `Scene::Game::toLocalPoint`, positions the Script-owned animation, sets it visible and calls `yas::Animation::play(1)`.
4. Explicitly writes zero to Script +0x760 and Script +0x75C.
5. Reads command +10. Because it is nonzero, writes18 to Script +0x110, increments the current event command index Script +0x10C by one, and returns1 to ScriptFunc.

Paired instruction/call sites:

| Native operation | ARMv7 | ARMv6 |
|---|---:|---:|
| effectScript entry | `0x72E64` | `0x746A0` |
| mode2 selector11 branch | `0x73094` | `0x748D0` |
| signed STATE_DATA index load from command +5 | `0x730EC` | `0x74928` |
| STATE_DATA head-base word +0x04 read | `0x73100` | `0x7493C` |
| BASE_DATA hit-test origin +0x84/+0x88 loads | `0x73114–0x73118` | `0x74948–0x74954` |
| `Game::toLocalPoint` call | `0x73128` | `0x74964` |
| animation setPosition / setVisible / play | `0x73164/0x7316C/0x73178` | `0x749A0/0x749A8/0x749B8` |
| write Script +0x760 = 0 | `0x73184` | `0x749C0` |
| write Script +0x75C = 0 | `0x73188` | `0x749C4` |
| read wait byte +10 | `0x73190` | `0x749CC` |
| write Script +0x110 = 18 | `0x731A4` | `0x749E0` |
| increment/store Script +0x10C | `0x731A8–0x731AC` | `0x749E4–0x749E8` |
| return nonzero to ScriptFunc | `0x731B4` | `0x749EC` |

This establishes a real writer for the mode field: event1 command10 changes Script +0x75C from the ScriptInit value -1 to0 before it enters wait state18. The first effect is a base-point/YAS animation path, not the generic base-cursor atlas path (+0x75C=1).

### State18 completion consumer

The same paired slices show that `Script::EventCtrl` calls ScriptFunc first and later calls EffectFunc on its ordinary update path. EffectFunc checks Script +0x110; when it equals18 it reads Script +0x75C:
- value0 calls `updateBasePointEffect()`;
- value1 calls `updateBaseCursorEffect()`;
- any other value does not take either release branch in this consumer.

EffectFunc addresses are ARMv7 `0x733A8` and ARMv6 `0x74BF0`; the value0 tail-calls are at V7 `0x733F8` and V6 `0x74C40`.

`updateBasePointEffect()` updates the same YAS animation at Script +0x7C0, calls `isPlayEnd()`, and only when playback is reported complete writes -1 to Script +0x110:
- ARMv7 entry `0x7080C`; Animation::update `0x70820`; isPlayEnd `0x70828`; conditional wait release `0x70834`.
- ARMv6 entry `0x7203C`; Animation::update `0x72050`; isPlayEnd `0x72058`; conditional wait release `0x72064`.

Therefore command10 has a complete native state transition: it establishes +0x75C=0, enters +0x110=18, and leaves ScriptFunc suspended with cursor already advanced to command11. EventCtrl's EffectFunc drives the base-point animation update and releases +0x110 only when that animation reports play-end. This is a completion gate, not a fixed wait count. EventCtrl invokes EffectFunc after ScriptFunc in the same EventCtrl call, so the first EffectFunc update is eligible after the command has installed this state; no wall-clock/frame duration is inferred.

**Confirmed:** all consumed operands, state0→head-base resolution, animation setup, writes +0x760=0 and +0x75C=0, entry to state18, internal command-cursor increment, paired EffectFunc mode0 route and paired isPlayEnd wait release.

**Open:** runtime STATE_DATA[0] head-base index and BASE_DATA animation origin; actual YAS animation duration/completion in a live session; whether the later command132 changes the mode/state (it is audited separately); any subsequent ScriptInit or skip action that may reset +0x75C after this command; section9 live reachability.

## Event1 command132 — mode2 selector23 is a synchronous no-op (paired ARMv6/ARMv7)

### Exact command record

Event1 command132 is at section offset `0x2E9D` / file offset `0x15604`.

- wire: `12 0B 00 17 02 00 04 07 00 00 00 00 00`
- native marker+payload (wire signed-length byte excluded): `12 00 17 02 00 04 07 00 00 00 00 00`

Relevant fields:
- +2 = signed effect selector23 (`0x17`);
- +4 = signed placement mode2;
- +5 = signed byte0 (but not read on this selector/mode branch);
- +6 = byte4 (not read on this selector/mode branch);
- +10 = signed wait flag0.

### Paired handler branch and negative result

Both slices dispatch marker0x12 to `Script::effectScript` (ARMv7 entry `0x72E64`, ARMv6 entry `0x746A0`). In the mode2 branch, the native handler compares the effect selector with11. Only selector11 continues into the STATE_DATA head-base / YAS animation code. Selector23 takes the branch directly to the shared wait-byte check:
- ARMv7: mode2 compare at `0x73094`; selector-not-11 branch to `0x73190`;
- ARMv6: mode2 compare at `0x748D0`; selector-not-11 branch to `0x749CC`.

At the shared wait-byte check, +10 is read as signed:
- ARMv7 `0x73190`: `cmp +10,#0`; zero branches to return-zero at `0x731B8`;
- ARMv6 `0x749CC`: `cmp +10,#0`; zero branches to return-zero at `0x749F4`.

This command therefore:
- does not enter the state18 wait;
- does not increment Script +0x10C internally;
- does not write Script +0x75C or +0x760;
- does not write Script +0x110;
- does not resolve its +5 STATE_DATA selector, read the +6 operand or start a YAS/cursor/other effect.

It returns0 synchronously, after which the common ScriptFunc postamble advances the nested-command cursor. Since command10 earlier set Script +0x75C=0 and Script +0x760=0, command132 leaves both values unchanged. It neither resets nor releases any wait state; it simply does not create one.

**Confirmed:** raw command bytes and offsets; selector23/mode2; both architecture-specific branch targets; wait-byte zero path; synchronous return and the absence of writes/effect calls on this branch.

**Open:** later command handlers or ScriptInit/skip paths that may overwrite +0x75C after command132; actual command execution and resource presentation; section9 live reachability.

## Event1 — all 49 messageScript / EventText argument tuples

### Native argument reorder

Opcode0 dispatches to `Script::messageScript(std::string const&)` and calls `Scene::Game::addEventText(int,int,int,int)` with arguments in this exact order:

`(unsigned command[+3], unsigned command[+1], signed(command[+6]), unsigned command[+4])`.

These values are copied unchanged into the four-word EventText/EventData record by the native add path. Keep the four values in this order; they are not the byte order of the command record. The downstream EventText owner uses field0 for the rendering path, field1 for message lookup/secondary name lookup, field2 for name-ID selection, and field3 for the face-atlas subrectangle calculation for name IDs <=6. These effects do not decode a localized line or speaker name by themselves.

### Exact message command inventory

All49 opcode0 records have been mapped to their native four-argument tuple. The command index and section offset point back to the event1 stream; command bytes shown here are marker+payload with the wire signed-length byte excluded.

| Command | Section offset | Native command bytes | addEventText tuple |
|---:|---:|---|---|
| 13 | `0x2C1C` | `00 01 A9 00 00 01 01` | `(0,1,1,0)` |
| 15 | `0x2C27` | `00 02 A9 00 05 01 02` | `(0,2,2,5)` |
| 17 | `0x2C32` | `00 03 1F 01 22 01 03` | `(1,3,3,34)` |
| 19 | `0x2C3D` | `00 04 A9 00 03 01 01` | `(0,4,1,3)` |
| 21 | `0x2C48` | `00 05 A9 00 05 01 02` | `(0,5,2,5)` |
| 23 | `0x2C53` | `00 06 A9 00 00 01 01` | `(0,6,1,0)` |
| 25 | `0x2C5E` | `00 07 1F 01 23 01 03` | `(1,7,3,35)` |
| 27 | `0x2C69` | `00 08 A9 00 04 01 01` | `(0,8,1,4)` |
| 29 | `0x2C74` | `00 09 1F 01 22 01 03` | `(1,9,3,34)` |
| 31 | `0x2C7F` | `00 6D A9 00 04 01 01` | `(0,109,1,4)` |
| 33 | `0x2C8A` | `00 6E A9 00 05 01 02` | `(0,110,2,5)` |
| 35 | `0x2C95` | `00 6F A9 00 04 01 01` | `(0,111,1,4)` |
| 37 | `0x2CA0` | `00 70 1F 01 23 01 03` | `(1,112,3,35)` |
| 39 | `0x2CAB` | `00 71 A9 00 04 01 01` | `(0,113,1,4)` |
| 41 | `0x2CB6` | `00 72 1F 01 23 01 03` | `(1,114,3,35)` |
| 43 | `0x2CC1` | `00 0A A9 00 05 01 02` | `(0,10,2,5)` |
| 45 | `0x2CCC` | `00 0B A9 00 00 01 01` | `(0,11,1,0)` |
| 47 | `0x2CD7` | `00 0C 1F 01 19 01 04` | `(1,12,4,25)` |
| 49 | `0x2CE2` | `00 0D 1F 01 1E 01 05` | `(1,13,5,30)` |
| 51 | `0x2CED` | `00 0E 1F 01 18 01 04` | `(1,14,4,24)` |
| 53 | `0x2CF8` | `00 0F 1F 01 22 01 03` | `(1,15,3,34)` |
| 55 | `0x2D03` | `00 10 A9 00 05 01 02` | `(0,16,2,5)` |
| 57 | `0x2D0E` | `00 11 A9 00 04 01 01` | `(0,17,1,4)` |
| 59 | `0x2D1C` | `00 12 1F 01 05 01 02` | `(1,18,2,5)` |
| 61 | `0x2D27` | `00 13 A9 00 03 01 01` | `(0,19,1,3)` |
| 63 | `0x2D32` | `00 14 1F 01 05 01 02` | `(1,20,2,5)` |
| 65 | `0x2D3D` | `00 15 1F 01 18 01 04` | `(1,21,4,24)` |
| 67 | `0x2D48` | `00 16 1F 01 08 01 02` | `(1,22,2,8)` |
| 69 | `0x2D53` | `00 17 A9 00 03 01 01` | `(0,23,1,3)` |
| 72 | `0x2D61` | `00 18 A9 00 09 01 02` | `(0,24,2,9)` |
| 74 | `0x2D6C` | `00 19 1F 01 22 01 03` | `(1,25,3,34)` |
| 79 | `0x2D84` | `00 1A 1F 01 24 01 03` | `(1,26,3,36)` |
| 81 | `0x2D8F` | `00 1B 1F 01 1D 01 05` | `(1,27,5,29)` |
| 83 | `0x2D9A` | `00 1C 1F 01 22 01 03` | `(1,28,3,34)` |
| 93 | `0x2DCF` | `00 1D A9 00 07 01 02` | `(0,29,2,7)` |
| 95 | `0x2DDA` | `00 1E A9 00 03 01 01` | `(0,30,1,3)` |
| 98 | `0x2DE7` | `00 1F A9 00 14 01 06` | `(0,31,6,20)` |
| 100 | `0x2DF2` | `00 20 1F 01 17 01 07` | `(1,32,7,23)` |
| 105 | `0x2E0B` | `00 21 A9 00 02 01 01` | `(0,33,1,2)` |
| 107 | `0x2E16` | `00 22 1F 01 07 01 02` | `(1,34,2,7)` |
| 109 | `0x2E21` | `00 23 A9 00 02 01 01` | `(0,35,1,2)` |
| 111 | `0x2E2C` | `00 24 1F 01 07 01 02` | `(1,36,2,7)` |
| 117 | `0x2E50` | `00 25 A9 00 02 01 01` | `(0,37,1,2)` |
| 120 | `0x2E5E` | `00 26 A9 00 04 01 01` | `(0,38,1,4)` |
| 122 | `0x2E69` | `00 27 1F 01 14 01 06` | `(1,39,6,20)` |
| 124 | `0x2E74` | `00 28 1F 01 17 01 07` | `(1,40,7,23)` |
| 126 | `0x2E7F` | `00 29 1F 01 15 01 08` | `(1,41,8,21)` |
| 133 | `0x2EAA` | `00 2A 5B 02 00 00 00` | `(2,42,0,0)` |
| 137 | `0x2EBA` | `00 50 5B 02 00 01 00` | `(2,80,0,0)` |

The inventory contains49 tuples: field0=0 in29 records, field0=1 in18 records, and field0=2 in2 records. The signed field2 values range from0 to8 in this event. These are native EventData arguments, not decoded text strings, speaker labels, portrait names or dialogue translations.

**Confirmed:** all49 opcode0 command positions, exact bytes and native addEventText argument order/results.

**Open:** final resource/name override resolution and actual localized text/speaker/portrait presentation; live event execution and section9 reachability.

## Event1 — all54 waitScript operands and state28 countdown contract

Opcode28 is native `Script::waitScript(std::string const&)`:
- ARMv7 entry `0x6DA08`;
- ARMv6 entry `0x6F204`.

For each wait record, the native handler reads its unsigned byte +1, increments Script +0x10C, writes28 to Script +0x110, writes `byte(+1) * 2` to Script +0x114, and returns1. The native command therefore advances the cursor before it suspends; the next nested command is not dispatched until the wait state clears.

The consumer `Script::wait()` is paired:
- ARMv7 `0x6D85C`;
- ARMv6 `0x6F054`.

When Script +0x110 equals28, each call subtracts1 from Script +0x114 and stores the decremented result. When that result is <=0, it also stores -1 to Script +0x110. ScriptFunc recognizes state28 and calls this helper instead of dispatching a new command in that same call. The command following the wait can therefore run on the next ScriptFunc/EventCtrl update after the countdown has cleared. This is measured in ScriptFunc/EventCtrl update calls, not milliseconds, rendered frames or real-world seconds.

This state28 path is distinct from event1 command10's state18 YAS-animation wait. State18 does not decrement +0x114; it is released through EffectFunc → updateBasePointEffect → Animation::isPlayEnd.

### Exact wait records

| Command | Section offset | Native command bytes | Wait argument | Stored initial countdown |
|---:|---:|---|---:|---:|
| 7 | `0x2C02` | `1C 14` | 20 | 40 |
| 12 | `0x2C19` | `1C 0A` | 10 | 20 |
| 14 | `0x2C24` | `1C 0F` | 15 | 30 |
| 16 | `0x2C2F` | `1C 05` | 5 | 10 |
| 18 | `0x2C3A` | `1C 05` | 5 | 10 |
| 20 | `0x2C45` | `1C 0A` | 10 | 20 |
| 22 | `0x2C50` | `1C 05` | 5 | 10 |
| 24 | `0x2C5B` | `1C 05` | 5 | 10 |
| 26 | `0x2C66` | `1C 0A` | 10 | 20 |
| 28 | `0x2C71` | `1C 05` | 5 | 10 |
| 30 | `0x2C7C` | `1C 05` | 5 | 10 |
| 32 | `0x2C87` | `1C 05` | 5 | 10 |
| 34 | `0x2C92` | `1C 05` | 5 | 10 |
| 36 | `0x2C9D` | `1C 05` | 5 | 10 |
| 38 | `0x2CA8` | `1C 05` | 5 | 10 |
| 40 | `0x2CB3` | `1C 05` | 5 | 10 |
| 42 | `0x2CBE` | `1C 05` | 5 | 10 |
| 44 | `0x2CC9` | `1C 0A` | 10 | 20 |
| 46 | `0x2CD4` | `1C 05` | 5 | 10 |
| 48 | `0x2CDF` | `1C 05` | 5 | 10 |
| 50 | `0x2CEA` | `1C 05` | 5 | 10 |
| 52 | `0x2CF5` | `1C 0A` | 10 | 20 |
| 54 | `0x2D00` | `1C 0A` | 10 | 20 |
| 56 | `0x2D0B` | `1C 05` | 5 | 10 |
| 60 | `0x2D24` | `1C 05` | 5 | 10 |
| 62 | `0x2D2F` | `1C 05` | 5 | 10 |
| 64 | `0x2D3A` | `1C 05` | 5 | 10 |
| 66 | `0x2D45` | `1C 0F` | 15 | 30 |
| 68 | `0x2D50` | `1C 05` | 5 | 10 |
| 70 | `0x2D5B` | `1C 0F` | 15 | 30 |
| 73 | `0x2D69` | `1C 05` | 5 | 10 |
| 75 | `0x2D74` | `1C 0A` | 10 | 20 |
| 78 | `0x2D81` | `1C 0A` | 10 | 20 |
| 80 | `0x2D8C` | `1C 05` | 5 | 10 |
| 82 | `0x2D97` | `1C 05` | 5 | 10 |
| 84 | `0x2DA2` | `1C 0A` | 10 | 20 |
| 87 | `0x2DAF` | `1C 14` | 20 | 40 |
| 92 | `0x2DCC` | `1C 0A` | 10 | 20 |
| 94 | `0x2DD7` | `1C 05` | 5 | 10 |
| 96 | `0x2DE2` | `1C 14` | 20 | 40 |
| 99 | `0x2DEF` | `1C 05` | 5 | 10 |
| 102 | `0x2E00` | `1C 0A` | 10 | 20 |
| 106 | `0x2E13` | `1C 14` | 20 | 40 |
| 108 | `0x2E1E` | `1C 0A` | 10 | 20 |
| 110 | `0x2E29` | `1C 14` | 20 | 40 |
| 112 | `0x2E34` | `1C 0A` | 10 | 20 |
| 116 | `0x2E4D` | `1C 0A` | 10 | 20 |
| 118 | `0x2E58` | `1C 0A` | 10 | 20 |
| 121 | `0x2E66` | `1C 0A` | 10 | 20 |
| 123 | `0x2E71` | `1C 0A` | 10 | 20 |
| 125 | `0x2E7C` | `1C 0A` | 10 | 20 |
| 127 | `0x2E87` | `1C 0A` | 10 | 20 |
| 131 | `0x2E9A` | `1C 14` | 20 | 40 |
| 136 | `0x2EB7` | `1C 0A` | 10 | 20 |

Frequency by original command byte: argument5 occurs25 times (initial countdown10); argument10 occurs20 times (countdown20); argument15 occurs3 times (countdown30); argument20 occurs6 times (countdown40). Total54 opcode28 records; the command-index/offset list above accounts for all54.

These are serialized wait values. Whether each is reached in a real event run depends on earlier branch/skip paths and any asynchronous state18 interruption; do not sum them into a single scenario duration or assume every wait is executed in one playthrough.

**Confirmed:** all54 command indices, native operands, initial countdowns and paired state28 decrement/release logic.

**Open:** live EventCtrl cadence and wall-clock mapping; which wait records execute under runtime EventFlag/choice paths; exact relative timing alongside message/tone/flash operations; actual live event execution and section9 reachability.

## Event1 fadeScript commands90/91/113/115 — exact fields and asynchronous state20 behavior

Opcode20 dispatches to `Script::fadeScript` (ARMv7 entry `0x6D8AC`, ARMv6 entry `0x6F0A8`). The four records have these exact native marker+payload bytes:

| Command | Section offset | Native bytes | Direction (+1) | Style (+2) | RGB (+3..+5) | Duration byte (+6) | FadeFunc target |
|---:|---:|---|---:|---:|---|---:|---:|
| 90 | `0x2DBC` | `14 00 00 CB 00 00 01` | 0 / forward | 0 | (203,0,0) | 1 | 2 update calls |
| 91 | `0x2DC4` | `14 01 00 CB 00 00 0F` | 1 / reverse | 0 | (203,0,0) | 15 | 30 update calls |
| 113 | `0x2E37` | `14 00 00 00 00 00 0F` | 0 / forward | 0 | (0,0,0) | 15 | 30 update calls |
| 115 | `0x2E45` | `14 01 00 00 00 00 0F` | 1 / reverse | 0 | (0,0,0) | 15 | 30 update calls |

The native handler writes:
- direction byte +1 → Script +0x120;
- style byte +2 → Script +0x124;
- RGB bytes +3..+5 → Script +0x128/+0x12C/+0x130 (style0 only; nonzero style clears these three channels);
- progress Script +0x134 =0;
- doubled duration byte +6 → Script +0x138;
- increments Script +0x10C itself;
- writes20 to Script +0x110 and returns1.

For style0, drawFade uses progress/duration to form alpha. Direction0 uses the forward alpha ramp `progress*255/duration`; direction1 uses the reverse ramp `255 - progress*255/duration`. Direction1 is the outgoing fade and disables the overlay at completion; direction0 is the forward overlay. The raw color channels are kept numeric; no story-specific color meaning is assigned.

### State20 does not gate subsequent command dispatch

ScriptFunc's paired early-return tests include states0,36,24,18 and the wait helper path for28/29; state20 is not an early-return state. Opcode20 increments the command cursor and returns1, ending that ScriptFunc call, but on a later EventCtrl update the dispatcher may continue to the next command while FadeFunc advances the current fade.

EventCtrl calls ScriptFunc before FadeFunc. FadeFunc runs once per EventCtrl update, increments Script +0x134 until it reaches +0x138, and at completion:
- disables the fade overlay when Script +0x120 ==1;
- clears Script +0x110 only if it is still20.

Thus state20 is a fade-progress/completion marker, not a blocking wait equivalent to state18 or state28. A later command can overwrite the fade fields or Script +0x110 before the earlier fade's target duration completes; do not assume all four serialized fade durations run uninterrupted. For command90 followed immediately by command91, command90's fade state can receive only the FadeFunc update in the EventCtrl pass where command90 is dispatched before command91 replaces the fade parameters on the next ScriptFunc pass. The actual rendered result still depends on the draw path and live update cadence; no live visual observation is claimed.

**Confirmed:** all four command bytes and offsets, direction/style/RGB/duration fields, doubled update targets, Script field stores, cursor/state return behavior, state20's nonblocking dispatch classification and FadeFunc completion logic.

**Open:** exact rendered output during actual event execution, draw/update cadence and visual asset/player-facing meaning.

## Event1 flashScript commands77/86/89 — decoded color/countdown and interleaving

Opcode21 dispatches to `Script::flashScript`:
- ARMv7 entry `0x6D92C`;
- ARMv6 entry `0x6F128`.

### Exact records and native stored RGBA

| Command | Section offset | Native marker+payload | Input RGB bytes (+1/+2/+3) | Stored RGB after native `ASR #1` | Duration (+4) | Countdown `+4 << 2` | Alpha (+5) |
|---:|---:|---|---|---|---:|---:|---:|
| 77 | `0x2D7A` | `15 FF FF FF 02 80` | (255,255,255) | (127,127,127) | 2 | 8 | 128 |
| 86 | `0x2DA8` | `15 FF FF 00 02 80` | (255,255,0) | (127,127,0) | 2 | 8 | 128 |
| 89 | `0x2DB5` | `15 CB 00 00 02 80` | (203,0,0) | (101,0,0) | 2 | 8 | 128 |

The bytes are first loaded with `LDRB` (zero-extended), then each RGB channel is shifted right by1 using the native arithmetic-shift instruction. Since the loaded byte is nonnegative, the stored value is its integer half rounded down: 255→127 and203→101. Alpha is copied unchanged.

The paired handler:
- V7: reads RGB at `0x6D938–0x6D944`, halves them at `0x6D944–0x6D94C`, loads alpha +5 at `0x6D950`, stores RGBA at Script+`0x140/+0x144/+0x148/+0x14C` at `0x6D954–0x6D960`, reads duration +4 at `0x6D96C`, advances command cursor at `0x6D970–0x6D974`, writes state21 at `0x6D978`, shifts the duration by2 at `0x6D97C` and stores countdown at `0x6D980`.
- V6: corresponding RGB loads/halves at `0x6F134–0x6F148`, alpha load `0x6F14C`, RGBA stores `0x6F150–0x6F15C`, duration load `0x6F168`, cursor advance `0x6F16C–0x6F170`, state21 write `0x6F174`, shift left2 `0x6F178`, countdown store `0x6F17C`.

All three commands therefore set Script +0x13C=8, Script +0x110=21, and advance Script +0x10C before returning1. The first draw/update path happens after the command has installed this state.

### Paired countdown and drawing consumers

`Script::EventCtrl()` calls ScriptFunc first, then MessageFunc, optional SelectFunc, ShakeFunc, MapScrollFunc, EffectFunc, FadeFunc, ToneFunc, and finally decrements the flash countdown:
- ARMv7 entry `0x73BF8`; counter decrement/clamp/store at `0x73C50–0x73C78`; conditional release of state21 at `0x73C78–0x73C84`.
- ARMv6 entry `0x7543C`; decrement/clamp/store at `0x75494–0x754B8`; conditional release of state21 at `0x754B8–0x754C8`.

The countdown logic computes `max(oldCountdown-1,0)` and stores it at Script +0x13C. If the **new** countdown equals1 and the current Script +0x110 is still21, the code subtracts22 and writes -1 to Script +0x110. Consequently, an uninterrupted state21 command reaches the state-release test on the seventh EventCtrl update (8→7→6→5→4→3→2→1); the counter is then1, and the next update clamps it to0. This count is update-call based, not elapsed milliseconds.

`Script::DrawEventCtrl()` checks the low bit of Script +0x13C and calls drawFlash only while odd:
- ARMv7 entry `0x70E9C`; +0x13C load/test and draw branch `0x70ECC–0x70EE0`.
- ARMv6 entry `0x726C8`; +0x13C load/test and draw branch `0x726F8–0x7270C`.

`drawFlash()` fills the full 320×480 logical area using the RGBA record at Script +0x140:
- ARMv7 entry `0x70D88`;
- ARMv6 entry `0x725B4`.

If the counter proceeds uninterrupted from8, positive odd values7,5,3,1 are the four draw-enabled countdown values. The native draw method is gated by parity; this does not prove a specific number of rendered frames or a wall-clock duration.

### State21 does not block the next event command

The paired ScriptFunc early-return tests are for states36/0,24 and18; states28/29 take the separate wait helper. State21 is not an early-return or wait-helper state. For an active event whose Script +0xB48 continuation byte is nonzero, the next ScriptFunc call continues the command stream while the flash countdown is still active:
- V7 ScriptFunc entry `0x73840`; state gates `0x73858–0x73888`; the general command path checks +0xB48 at `0x73BE4–0x73BF0`.
- V6 ScriptFunc entry `0x75088`; state gates `0x750A0–0x750D4`; the general +0xB48 check is `0x75428–0x75434`.

Event1 command77 is immediately followed by command78 waitScript (argument10, initial state28 countdown20); command86 is followed by command87 waitScript (argument20, initial state28 countdown40); command89 is followed by command90 fadeScript (state20). Therefore:
- On the next ScriptFunc after commands77/86, the following waitScript replaces state21 with state28. EventCtrl still decrements +0x13C after ScriptFunc, so flash countdown continues while the distinct wait28 countdown runs. At flash countdown1 the release comparison sees state28, not21, so it leaves +0x110 unchanged; the flash counter subsequently reaches0.
- After command89, command90 fadeScript can replace state21 with state20 on the next ScriptFunc call. EventCtrl still decrements +0x13C after FadeFunc; since +0x110 is no longer21, the flash-specific state21 release does not run. The flash counter reaches0 independently of the fade state.

Thus the state21 marker is a same-update completion notification for the flash only when it remains the current control state at countdown1. It is not a global event lock, and replacing it with state28 or state20 does not stop the independent +0x13C countdown/draw parity logic.

**Confirmed:** all three raw commands/offsets; byte-to-RGBA transform; countdown8; state21/cursor writes; paired EventCtrl decrement/conditional release and DrawEventCtrl odd test; paired ScriptFunc control gates; exact following event1 command types.

**Open:** actual render cadence and visible compositing with wait/fade overlays; whether every flash command is reached on a live path; actual display output and section9 stock reachability.

## Event1 BGM and SE commands — exact selectors and Manager dispatch

### BGM opcode30 — gate is exactly1, only command104 plays a track

Opcode30 `bgmFadeScript` is a misleading native name: the already-audited handler does not create a fade envelope. It reads signed command byte +1 and proceeds only when its byte value is exactly1; on that branch it passes signed byte +3 unchanged to `Manager::playBgm(int)`. Byte +2 and trailing bytes are not consumed by this handler. It returns0 synchronously and does not set a Script wait state.

| Command | Section offset | Native marker+payload | Gate +1 | Track byte +3 | Native result |
|---:|---:|---|---:|---:|---|
| 58 | `0x2D16` | `1E 00 01 00 14` | 0 | 0 | no-op; gate is not exactly1 |
| 101 | `0x2DFA` | `1E 00 01 00 14` | 0 | 0 | no-op; gate is not exactly1 |
| 104 | `0x2E05` | `1E 01 00 06 1E` | 1 | 6 | calls `Manager::playBgm(6)` |
| 114 | `0x2E3F` | `1E 00 01 06 1E` | 0 | 6 | no-op; track byte is not used |
| 138 | `0x2EC2` | `1E 00 01 00 14` | 0 | 0 | no-op; gate is not exactly1 |

The actual BGM request sequence from opcode30 therefore contains one call only: track6 at command104. Commands58,101,114 and138 do not call Manager::playBgm even when their +3 byte is6/0 because the gate is zero. No gradual volume change or fade-in/out is performed by these opcode30 records.

### BGM opcode31 — direct track argument

Opcode31 `bgmPlayScript` always passes signed command byte +1 directly to `Manager::playBgm(int)` and returns0 synchronously.

| Command | Section offset | Native bytes | Track request |
|---:|---:|---|---:|
| 71 | `0x2D5E` | `1F 05` | `Manager::playBgm(5)` |
| 119 | `0x2E5B` | `1F 01` | `Manager::playBgm(1)` |

For each call, Manager's common path ignores a request for the already-selected current track; rejects a negative track ID or nonzero Manager +0x40 guard; otherwise stops the existing stream, stores the new ID at Manager +0x3C, loads its indexed BGM resource, applies configured volume and starts repeat playback. The BGM table has ten entries (numeric indexes0..9); no player-facing track names are assigned here. Runtime availability/current track and audio playback are not observed.

### SE opcode32 — command selector maps through the 35-entry table

Opcode32 `sePlayScript` maps its signed command byte +1 through the native 35-entry jump table, then calls `Manager::playSe(mappedIndex)`. It returns0 synchronously; it does not set a Script wait state. The command selector must not be used as if it were the Manager sound-effect index.

| Command | Section offset | Native bytes | Command selector +1 | Manager::playSe index |
|---:|---:|---|---:|---:|
| 76 | `0x2D77` | `20 1B` | 27 | 20 |
| 85 | `0x2DA5` | `20 18` | 24 | 17 |
| 88 | `0x2DB2` | `20 0E` | 14 | 10 |
| 128 | `0x2E8A` | `20 19` | 25 | 18 |

The shared `Manager::playSe(int)` loads the selected SoundEffect from the manager-owned collection, applies configured effect volume and calls `SoundEffect::play(false)`; the false flag does not request looping. These are native numeric resource indexes; the sound names/assets and live playback remain Open.

### Event1 audio command summary

The body makes these synchronous audio requests in command order:
1. command71 → BGM track5;
2. command76 → SE manager index20;
3. command85 → SE manager index17;
4. command88 → SE manager index10;
5. command104 → gated BGM track6;
6. command119 → BGM track1;
7. command128 → SE manager index18.

The gated opcode30 records at58/101/114/138 contribute no request. The command table records request order in the nested list; actual audible overlap, interruption, resource availability and playback completion have not been captured.

**Confirmed:** all11 raw records and command offsets; opcode30 exact gate; BGM track requests5/6/1; SE command→Manager index mapping27→20,24→17,14→10,25→18; synchronous return and Manager repeat/non-loop flags.

**Open:** current Manager track/guard and sound-resource availability, actual BGM/SE playback/mixing, localized/resource names and live event execution.

## Event1 setBaseSoldier commands129/142 — STATE_DATA[0] head-base AddSoldier +15

### Exact command records

Both event1 opcode10 records are byte-identical:

| Command | Section offset | Native marker+payload | Selected STATE_DATA | Requested value | +5 path |
|---:|---:|---|---:|---:|---|
| 129 | `0x2E8D` | `0A 00 00 00 0F 01` | 0 | 15 | AddSoldier |
| 142 | `0x2ED6` | `0A 00 00 00 0F 01` | 0 | 15 | AddSoldier |

Opcode10 argument layout:
- +1 signed STATE_DATA selector0 (not -1);
- +2 explicit BASE_DATA index0 is ignored because +1 is not -1;
- +3..+4 signed BE16 value `0x000F` =15;
- +5 signed byte1 selects the AddSoldier branch, not the direct setBaseSoldier branch.

The handler resolves the target from `STATE_DATA[0].headBaseIndex` at STATE_DATA +0x04. If that field is -1 it logs/returns without a soldier mutation. Game +0xA7E4==2 is another early return for this script handler; section10 is Story mode with +0xA7E4==0, so that mode2 guard does not apply.

Paired native handler and call sites:
- `Script::setBaseSoldierScript`: ARMv7 `0x6F3B4`, ARMv6 `0x70BC8`.
- +5 nonzero AddSoldier call: ARMv7 `0x6F468`, ARMv6 `0x70C7C`.
- `Scene::Game::AddSoldier(int baseIndex,int state,int value)`: ARMv7 `0x13454`, ARMv6 `0x13E9C`.

The caller passes the selected BASE_DATA row's current owner_state_index as AddSoldier's state argument, not a hard-coded state0. If that owner word equals -1 (neutral), AddSoldier takes its immediate no-op return. If the base is owned by state0..3, it adds15 to that owner's current garrison slot.

### AddSoldier mutation and caps

Paired AddSoldier code reads the selected BASE_DATA owner at +0x04, then adds the requested delta to the corresponding owner soldier slot:
- states0..3 use BASE_DATA +0x08 + 4×owner;
- neutral ownership maps to BASE_DATA +0x18, but AddSoldier's native owner==-1 branch returns before the owned-garrison addition.
- the resulting per-base soldier value is clamped to at most999.
- it then calls Game::GetSoldier(owner), which sums that state's garrisons and army rows. If the resulting global owner total exceeds999, it subtracts the excess from this selected base's soldier slot, so the owner-wide aggregate remains capped at999.
- it updates the selected base's matching dispatch-pool word at BASE_DATA +0x8C + 4×owner by the change in garrison value (new base soldier slot minus the previous slot value). The pending-send words at +0xA0 onward are separate and are not the target of this update.

The native AddSoldier function contains a further Sally-specific adjustment behind `Game +0xA7E4 == 2`: it includes the provisional Sally army soldier count and caps the combined base+provisional count at100. Section10's Story mode is `Game +0xA7E4 == 0`, so that mode2 branch is not taken for these event1 commands. No live head-base index, current owner or resulting soldier total is asserted.

### Relationship to the two command positions — wire-length correction and native category1 branch

A subsequent check of the original parser output exposed a **second parsing distinction**: the byte `06` in the wire record for command141 is the signed record-length byte and is not part of the native command string. The earlier correction that treated it as opcode37 category6 was therefore itself incorrect. The native `Script::ScriptFunc` receives the marker+payload string after that wire byte is removed.

Exact records:
- wire: `25 06 01 00 8F 00 0F 80`;
- native command string: `25 01 00 8F 00 0F 80`.

The native fields are:
- command +1 = category1;
- command +2..+3 = signed BE16 target `0x008F` = command143;
- command +4..+5 = signed BE16 EventFlag bit index15;
- command +6 = `0x80`: group selector `0x80 & 0x7F = 0`, high bit1 means the expected EventFlag state is set.

Thus command141 is a real category1 EventFlag predicate, not an unsupported category. ConditionCheck performs `EventFlag(group0, bit15, operation3/flopCheck)`, then compares the returned 0/1 with the expected state encoded by +6's high bit. If group0/bit15 is set, ifScript branches to target143. If it is clear, the condition is false and the common ScriptFunc cursor increment advances sequentially to command142.

The paired native evidence for category1 is already documented in `docs/MAP_EVENT_NOTES.md`:
- ARMv7 ConditionCheck EventFlag call at `0x735C8`;
- ARMv6 call at `0x74DCC`;
- both pass operation3, group selector `byte & 0x7F`, signed BE16 bit index and then compare the result to the descriptor/command high bit.

### Raw terminal command records — wire versus native command string

These rows were re-sliced from the original archive's `map.dat`, section10, with the current parser's exact record rule: each wire record is `marker, signed_length, payload...`; the native `std::string` is `marker + payload`, with the signed-length byte removed.

| Command | Section offset | File offset | Wire record (includes length) | Native string (length removed) | Native decode |
|---:|---:|---:|---|---|---|
| 4 | `0x2BF3` | `0x1535A` | `25 06 01 00 06 00 23 02` | `25 01 00 06 00 23 02` | ifScript category1; target6; EventFlag group2/bit35 expected clear |
| 5 | `0x2BFB` | `0x15362` | `23 03 01 00 8C` | `23 01 00 8C` | skipGoto enabled; absolute skip target140 |
| 130 | `0x2E94` | `0x155FB` | `04 04 00 00 0F 01` | `04 00 00 0F 01` | EventFlag group0/bit15 set |
| 139 | `0x2EC8` | `0x1562F` | `26 02 00 8F` | `26 00 8F` | goto target143 |
| 140 | `0x2ECC` | `0x15633` | `29 00` | `29` | shared command advance |
| 141 | `0x2ECE` | `0x15635` | `25 06 01 00 8F 00 0F 80` | `25 01 00 8F 00 0F 80` | ifScript category1; target143; EventFlag group0/bit15 expected set |
| 142 | `0x2ED6` | `0x1563D` | `0A 05 00 00 00 0F 01` | `0A 00 00 00 0F 01` | setBaseSoldier: STATE_DATA[0] head base, AddSoldier +15 |
| 143 | `0x2EDD` | `0x15644` | `04 04 02 00 23 01` | `04 02 00 23 01` | EventFlag group2/bit35 set |
| 144 | `0x2EE3` | `0x1564A` | `2A 00` | `2A` | ScriptFuncEnd |

This explicit table is the authoritative interpretation layer. In particular, wire byte `06` on commands4 and141 is the record payload length, not ConditionCheck category6. The native category byte at command +1 is `01` in both records. The native parser source and original-byte SHA are identified in the source-identity section above.

The full terminal graph is therefore:

1. Command4 tests EventFlag(group2, bit35) for **clear**, with true target6. If bit35 is clear it branches to command6 and bypasses skipGoto. If bit35 is set it falls through to command5.
2. Command5 (opcode35) configures skip destination140. It does not jump immediately; the actual move requires a separate player/system `Script::skip()` request.
3. On the ordinary non-skipped route, command139 (opcode38) jumps directly to143, bypassing commands140–142.
4. If a separate skip request consumes target140, command140 (opcode41) advances to command141. Command141 then tests group0/bit15:
   - **set:** branches to143 and bypasses command142;
   - **clear:** falls through to command142.
5. Command142 is opcode10 bytes `0A 00 00 00 0F 01`: it selects STATE_DATA[0]'s current head base and requests AddSoldier +15 using that base's current owner. It is reachable only on the skip-to140 path when group0/bit15 is clear.
6. Command130 earlier sets EventFlag(group0, bit15, operation1/set) after ordinary command129. Therefore a skip requested **after** command130 has completed sees bit15 set and bypasses command142; a skip requested before command130 may reach command142 if bit15 was initially clear. This is the native duplicate-add guard; it is not proof that the skip path is actually invoked during live play.
7. Command143 (opcode4) sets EventFlag(group2, bit35, operation1), and command144 ends the Script function. Group2 non-check EventFlag operations take the native SaveData::Skip persistence tail.

The previous category6/default-true interpretation and the claim that command142 was unreachable are explicitly withdrawn. Wire-length byte `06` must not be interpreted as the opcode37 category; both commands4 and141 have native category1 after the length byte is stripped. The wire length byte is not passed to the native opcode handler; all opcode and operand interpretation must be applied to the native string after that byte is stripped.

**Confirmed:** command130's group0/bit15 set; command141's native category1/target143/bit15/expected-set fields; both category1 ConditionCheck call paths; command5 configured skip versus actual Script::skip; command142's conditional AddSoldier +15 path; command143's group2/bit35 set; command144 terminal end.

**Open:** initial group0/bit15 and group2/bit35 values; whether an actual skip request is made and when relative to command130; runtime STATE_DATA[0] head-base/owner/garrison and AddSoldier cap inputs; live event execution.


## SaveData::Skip — persistent EventFlag group2 restore into every map Script (paired ARMv6/ARMv7)

### Persistent owner and storage key

`SaveData::Skip` is one native singleton shared by the app's Script instances. Its constructor initializes:
- `boost::array<bool,40>` at object +0x00..+0x27;
- `boost::array<int,16>` at object +0x28..+0x67 (decimal offsets +40..+103).

Paired constructors:
- ARMv7 `SaveData::Skip::Skip()`: `0xE5358`;
- ARMv6: `0xE7184`.

The constructor zero-initializes both arrays. The native `Manager::Manager()` startup sequence explicitly loads the singleton after StoryStageData and Stage data and before Level/FreeMapPurchase/Achievement/NewStage:
- ARMv7 Manager constructor `0xDFC20`; Skip::instance `0xDFE98`; Skip::load `0xDFE9C`.
- ARMv6 Manager constructor `0xE1A10`; Skip::instance `0xE1C88`; Skip::load `0xE1C8C`.

This is the in-image direct `SaveData::Skip::load()` call in each slice; it is a Manager-startup load, not a per-map disk read.

`SaveData::Skip::load()` uses `NSUserDefaults standardUserDefaults`, then `dataForKey:` with the constant NSString key `direct_flag.dat`, then reads the returned NSData's `bytes`:
- ARMv7 load entry `0xE53C0`;
- ARMv6 load entry `0xE71EC`.

The CFString object for that key is at ARMv7 VA `0x1033BC`; its string bytes are at `0xFA1DC`, length `0x0F` = 15, spelling `direct_flag.dat`. This is the key passed to NSUserDefaults `forKey:`, not a loose file opened by the game and not a resource in the supplied ZIP. The original bundle has no standalone `direct_flag.dat`; the native persistence API is NSUserDefaults.

When `dataForKey:` returns nil, load returns immediately and the constructor's zero arrays remain in place. Otherwise it obtains NSData `bytes` and copies:
- byte-buffer offset +8 through +168 (40 × 32-bit integer values) into the 40 bool slots at Skip object +0;
- byte-buffer offset +168 through +232 (16 × 32-bit integers) into Skip object +40.

Paired native copy sites:
- ARMv7: +0x08/+0xA8 source bounds and object +0/+0x28 destination at `0xE5404–0xE542C`;
- ARMv6: `0xE7230–0xE7258`.

The load routine does not call NSData `length` or read/validate the first two 32-bit header words. Its non-nil data path assumes the expected serialized layout; no additional validation is claimed.

### Serialized NSData format

`SaveData::Skip::save() const` constructs a `std::vector<int>`, reserves58 entries, then appends:
1. header word1;
2. header word0;
3. all40 bool-array values, each promoted to an int entry;
4. all16 group2 int words.

It creates an NSData with `initWithBytes:length:`, where length is vector.size() × 4 = 58 × 4 = **232 bytes**. It then obtains NSUserDefaults, calls `setObject:forKey:` with that NSData and the `direct_flag.dat` CFString key, releases the NSData, obtains NSUserDefaults and calls `synchronize`.

Paired save entries:
- ARMv7 `0xE5448`;
- ARMv6 `0xE7274`.

This makes the serialized byte layout:
`[header 1][header 0][40 × int(bool)][16 × int(group2 word)]`.
The load function skips the first eight bytes rather than interpreting the header. The save routine persists both the 40 tutorial/skip booleans and the 16-word EventFlag group2 array in the same preference blob.

### EventFlag group2 write-through

The native `Script::EventFlag(group,bit,operation)` mutator copies the complete 16-word Script group2 array at Script +0x38 into Skip object +0x28 and calls `SaveData::Skip::save()` whenever group==2 and operation is not3 (flopCheck). This happens after clear/set/xor; a check does not persist.

Paired call paths:
- ARMv7 `Script::EventFlag`: `0x700C4`; group2 copy begins at `0x701A0`; save call `0x701E4`.
- ARMv6 `Script::EventFlag`: `0x718FC`; group2 copy begins at `0x719D8`; save call `0x71A1C`.

The persistence operation copies the **whole** 16-word group2 array, not just the changed bit. Group0 at Script +0x14 and group1 at +0x34 are not copied by this EventFlag save branch.

### Restore into each newly loaded map Script

The key cross-map link is in `Script::LoadMapEvent`: each map event load initializes the three EventFlag groups before descriptor appearance checks:
- group0 Script +0x14..+0x33 is zero-filled;
- group1 Script +0x34..+0x37 is zero-filled;
- group2 is populated by copying all16 words from `SaveData::Skip::instance() +0x28` (object byte offset +40) to Script +0x38..+0x77.

Paired implementation:
- ARMv7 `Script::LoadMapEvent` entry `0x74010`; group0 fill `0x74088`; group1 fill `0x740B0`; Skip singleton read `0x740D8`; 16-word group2 copy `0x740E0–0x74110`.
- ARMv6 entry `0x75854`; group0 fill `0x758CC`; group1 fill `0x758F4`; Skip singleton read `0x7591C`; group2 copy `0x75924–0x75954`.

Only after this group2 restore does LoadMapEvent call `ScriptStackClear()` and `ScriptInit()`:
- ARMv7 calls `0x741D0` / `0x741E4`;
- ARMv6 calls `0x75A14` / `0x75A28`.

Neither helper clears the three EventFlag arrays. ScriptInit resets unrelated control/effect fields (including Script +0x75C and +0x110-related state), while ScriptStackClear resets the 16-entry event queue at Script +0xC8. Thus the group2 words copied from the singleton survive initialization and are available before EventDataInit evaluates the map's event descriptors.

### Consequence for section10 Event0/Event1

This closes the cross-map persistence mechanism for bit35:
- Event0 command6 reads group2/bit35 expected clear.
- Event1 command4 reads the same group2/bit35 expected clear.
- Event1 command143 sets group2/bit35; EventFlag then writes the full 16-word array into SaveData::Skip and persists it under NSUserDefaults key `direct_flag.dat`.
- On the next map's LoadMapEvent, the saved group2 array is copied back into the new Script before Event0/Event1 appearance/condition checks. A later Event0/1 load therefore sees the stored bit35 value, unless another group2 mutation cleared/toggled it in between.

The *mechanism* is confirmed in both ARM slices. The bit's actual value when a new app session starts depends on whether NSUserDefaults already has valid data for the key; first-install/no-key behavior starts from the zero-initialized arrays. No live device preference value or user-facing meaning for bit35 is claimed.

**Confirmed:** singleton construction/init, Manager startup load call, `direct_flag.dat` NSUserDefaults key, 232-byte serialized vector layout, group2 EventFlag write-through, per-map Script group2 restore, and order relative to ScriptStackClear/ScriptInit; all paired ARMv6/ARMv7 addresses above.

**Open:** actual saved NSUserDefaults value on a particular device/session; which other Story/FreeMap event mutates group2 bit35 between section10 loads; live skip input and live event execution; localized/player-facing meaning of bit35; section9 stock reachability.

### User-requested skip input — EventText touch → Game::skip → Script::skip (paired ARMv6/ARMv7)

The configured target in Script +0x11C is consumed only through the actual Script::skip() call. The native user-facing route is now traced end to end; a configured target by itself is not a jump.

#### Dialog/embedded EventText field mapping

Scene::Game::updateDialog() passes an EventText pointer at Game +0xBCC (Game +0xBC0 plus12). Consequently:
- EventText +0x17 is Game +0xBE3, the byte tested after EventText::update().
- EventText +0x1B4 is Game +0xD80, the skip-button-enabled flag.
- EventText +0x150 is the Control::Button object used as the skip hit region.

#### Enabling the button when a message is added

Scene::Game::addEventText() asks Script::isSkipable() and stores its result in EventText +0x1B4 before it adds the EventData:
- ARMv7 Game::addEventText entry 0x146C4; Script::isSkipable call 0x14728; result store at Game +0xD80 0x14740; EventText::add call 0x14748.
- ARMv6 entry 0x15164; isSkipable call 0x151C8; result store 0x151E0; EventText::add call 0x151E8.

The button therefore becomes enabled only when Script +0x11C holds a valid skip destination. EventText::add resets EventText +0x17 to zero for the new message; it does not invent a skip destination.

#### Touch input and skip-end latch

EventText::touchBegin() checks EventText +0x1B4. If nonzero, it tests the pointer against the Control::Button at EventText +0x150 and calls Button::down() on a hit:
- ARMv7 0x84B3C: enable-byte check 0x84B54; button range 0x84B6C; down 0x84B78.
- ARMv6 0x86448: enable-byte check 0x86460; range 0x86478; down 0x86484.

On EventText::touchEnd(), the native code checks that this same +0x150 button is down and that the ending pointer remains in its range. A valid release calls EventText::skipEnd():
- ARMv7 touchEnd entry 0x84C04; button-down/range checks 0x84CE0–0x84D00; skipEnd call 0x84D08.
- ARMv6 entry 0x86510; checks 0x865E8–0x8660C; skipEnd call 0x86614.

EventText::skipEnd() enables Manager multi-tap again, writes1 to EventText +0x17 (the Game +0xBE3 latch), and clears EventText +0x1B4 (hides/disables the skip control):
- ARMv7 entry 0x82620; latch store 0x82640; enable clear 0x82644.
- ARMv6 entry 0x83EF0; latch store 0x83F10; enable clear 0x83F14.

#### Latch consumed on GameScene update

Scene::Game::updateDialog() updates the EventText object first, then reads Game +0xBE3. A nonzero value calls Game::skip():
- ARMv7 EventText::update call 0x178C0; Game +0xBE3 load 0x178C8; branch test 0x178CC; Game::skip call 0x178D8.
- ARMv6 EventText::update 0x18490; latch load 0x18498; test 0x1849C; Game::skip call 0x184A8.

#### Game::skip and the actual Script skip

Scene::Game::skip() checks Game +0xA87C (dialog mode):
- When mode==7, it calls EventText::skip() to finish/drain the visible text, then sets the dialog mode to0.
- It then calls Script::skip() unconditionally, regardless of the dialog-mode branch.

Paired sites:
- ARMv7 Game::skip entry 0x14630; mode7 compare 0x14644; EventText::skip call 0x14654; dialog mode0 store 0x1465C; Script::skip call 0x14664.
- ARMv6 entry 0x150CC; mode7 compare 0x150E0; EventText::skip call 0x150F0; dialog mode0 store 0x150F8; Script::skip call 0x15100.

The direct-xref census in both Mach-O slices found exactly one direct caller of Game::skip (updateDialog) and exactly one direct caller of EventText::skipEnd (touchEnd). Thus the supported skip request is a touch on the EventText skip button, followed by the GameScene update that consumes its latch. Script::skip() still checks Script +0x11C; if the target is -1 it does not jump. When nonnegative, the Script helper moves the nested cursor to the saved target, clears the active wait/control and target fields, restores map-view state and runs ScriptInit. No separate keyboard/controller caller was found in the direct callsite census.

### Consequence for event1 command142 timing

The Event1 command4/command5 condition determines whether a skip target and button can exist:
- If persistent group2/bit35 is clear on LoadMapEvent, command4 branches directly to command6 and bypasses command5. Script +0x11C remains -1 for this event; its messages do not expose the skip button through the addEventText path.
- If bit35 is set, command4 falls through and command5 configures target140. Event1 then emits EventText messages; Game::addEventText sees isSkipable=true and enables EventText +0x1B4, so a user can actually request the skip during those messages.
- A skip before Event1 command130 sets group0/bit15 reaches command140→141 while bit15 is still its per-map initial value (group0 is reset on LoadMapEvent); if it is clear, command141 falls through to command142 and its conditional AddSoldier +15 runs.
- Command130 sets group0/bit15 as ordinary progress advances. A skip requested after that point reaches command141 with bit15 set, branches to143 and bypasses command142.
- Without a skip request, command139 jumps to143 on the ordinary path. Both terminal routes that are actually completed reach command143 and set persistent group2/bit35.

This is static native control/input flow. It does not claim that a user presses the button at any particular point in a real playthrough, nor does it establish the current NSUserDefaults value.

### Direct EventFlag xref census

The universal Mach-O direct-call census for Script::EventFlag(int,int,int) has exactly two callsites in each slice:
- ARMv7: opcode4 flagScript call at 0x70234; category1 ConditionCheck call at 0x73580.
- ARMv6: opcode4 call at 0x71A6C; category1 call at 0x74DC8.

The opcode4 caller supplies its raw numeric group, signed BE16 bit index and operation byte, so this is the native mutation path (operation0/1/2) for event data. The ConditionCheck caller always supplies operation3/flopCheck and only reads the bit. No other direct EventFlag callsite exists in either executable slice. The group2 load into a new Script is separately performed by LoadMapEvent as documented above.

### Whole-bundle DAT scan — persistent group2 bit35

The original supplied archive was scanned across all four DAT resources using the same native prefix/directory and nested signed-length parser rules as the repository tools. Results:

| Resource DAT | Sections total | Sections fully parsed | Mode3/control7-or11 parser blockers |
|---|---:|---:|---:|
| freemap.dat | 40 | 40 | 0 |
| map.dat | 13 | 9 | 4 |
| tgs2009_map.dat | 13 | 9 | 4 |
| trial_map.dat | 12 | 8 | 4 |
| **Total** | **78** | **66** | **12** |

The 66 terminating sections contain548 event records and12,955 nested commands. The 12 blocked sections are the mode3/control0x07 or0x0B cases where the native prefix loop does not advance to termination; their event bodies are not included in this census.

Within the66 successfully parsed sections:
- The only group2/bit35 opcode4 mutation is Event1 command143 in map.dat section10, with identical command bytes in tgs2009_map.dat and trial_map.dat section10. It is EventFlag(group2,35,operation1/set).
- The matching group2/bit35 condition occurs in Event0 command6 and Event1 command4 in those same three Story resource DAT copies.
- No group2/bit35 clear or xor command, and no other EventFlag(group2,35,operation0/1/2) command, was found in any other terminating section or freemap.dat.
- This matches the native EventFlag callsite census: the only mutating helper path is opcode4 flagScript; ConditionCheck is read-only operation3.

**Evidence boundary:** no other bit35 writer is present in any of the66 parsed resource sections. The12 mode3/control7-or11 blocked sections remain unparsed, so the scan is not a claim about their inaccessible nested streams or arbitrary external NSUserDefaults edits. Event1 command143 is the only bit35 set operation found in the supplied, successfully parsed map scripts. Its persistent meaning remains numeric/inferred, not a confirmed player-facing label.

### Evidence boundary for event1 structure

**Confirmed:** descriptor bytes and type1; immediate appearance byte +6=0; signed-BE16 command count145; stream start/end, file bounds, wire/native byte totals, directory-matching native SHA; exact next descriptor event2 at 0x2EE5; all145 native marker families and every event1 command handler/operand family; complete static branch graph including command4/5, command139–144; separate wire/native bytes for all terminal commands; event0/event1 shared Script+0x75C/state18 findings; persistent SaveData::Skip group2 load/save/restore lifecycle and group2 availability to each newly loaded Script.

**Open:** saved NSUserDefaults contents/initial value of group0/bit15 and group2/bit35 on a particular device; whether and when Script::skip actually consumes the configured target; STATE_DATA[0] head-base index, BASE_DATA owner/garrison/aggregate soldier values and the conditional AddSoldier result; which other event mutates group2/bit35 between section10 loads; actual YAS animation completion and live EventCtrl/draw cadence; audible BGM/SE playback and resource availability; localized EventText text/name/portrait resolution; section9 stock reachability. No live event execution is asserted.

## Story caller and final-stage selection (paired ARMv6 / ARMv7)

**Confirmed caller contract**

- Story mode is `Game +0xA7E4 == 0`. `Game +0xA7E0` is the zero-based Story stage/map cursor; the ordinary Game-level map loader copies it to `MapData +0x04`, while the resource selector copied to `MapData +0x00` is zero for Story and selects `map.dat`. Do not conflate the two fields.
- `Game::updateResult()` treats index9 as the final Story stage. When the current cursor is index8, the final-index comparison fails, the non-final branch increments `Game +0xA7E0` to9, then calls `GameStart(false)`. `GameStart` calls `initState()` and then `LoadMapData(true)`; the ordinary loader therefore selects `map.dat`, zero-based section index9 / one-based section10.
- Paired native sites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Story selector0 gate | `0x386D8–0x386E4` | `0x39888–0x39894` |
| Read cursor / compare final index9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| Non-final branch | `0x38734` | `0x398E4` |
| Increment cursor / clear transition field | `0x38744–0x38750` | `0x398F0–0x39900` |
| Call `GameStart(false)` | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| Game-level `LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

**Confirmed StorySlot path to the same cursor**

- On the ordinary Story Result path, `Result::show()` only takes the Story save branch while the current cursor is `<= 8`; it calls `Game::createSaveData()` before the Result fade completes.
- `createSaveData()` returns for current index9. For current index8 it writes `currentStage + 1` (9) to the StorySlot word at `SaveData::Story +0x364`. The later Result-completion `updateResult()` increments the live cursor to9. Thus the persisted value9 is the next-stage cursor, not an off-by-one.
- On a later Story entry, `startStoryGame()` initializes the cursor to0, then when an active StorySlot is present it calls `loadSaveData()`; that helper copies the saved word at `+0x364` directly to `Game +0xA7E0`, without decrement. It then calls `GameStart(false)`, so an active StorySlot containing9 also selects section10.
- Paired StorySlot evidence: `Result::show()` Story/cursor gates V7 `0x53AE4–0x53AFC`, V6 `0x54E5C–0x54E74`; call to `createSaveData()` V7 `0x53B4C`, V6 `0x54EC4`; helper's final-index9 return check V7 `0x14A24–0x14A28`, V6 `0x154D0–0x154D4`; write of current+1 V7 `0x14A40/0x14A48`, V6 `0x154EC/0x154F0`; `startStoryGame()` active-slot restore calls V7 `0x3A468`, V6 `0x3B6AC`; direct StorySlot cursor restore V7 `0x14AEC`, V6 `0x1559C`.
- At cursor9 itself, the next Story Result does **not** load another map: `updateResult()` selects process21/Congraturation instead of incrementing; `createSaveData()` returns and does not store cursor10. Therefore section10 is the final Story map resource.

**Reachability boundary**

- The caller and index mapping above are **Confirmed static control flow**. They do not prove that the stock game reaches index8/section9 and then index9/section10 in a live session.
- One-based section9 is zero-based index8 and lies in the already-audited mode3/control`0x0B` blocker range (sections6–9). The native prefix counter does not reach that section's cursor bound on an in-bounds completed group, and the paired callsite census found no in-image direct bypass around the common parser. Consequently, normal progression from index8 is the exact caller route to section10, but actual reachability through the supplied stock section9 remains **Open / blocked**. No live playthrough or runtime exception is claimed.
- The final-stage YAS resource name is selected by the same zero-based cursor; section10 corresponds to the stage10 entry. This resource lookup does not by itself prove map/event runtime execution.

## Section10 type-0/type-1 startup scheduling (paired ARMv6 / ARMv7)

- The section10 event directory begins with event0/type0 (12 commands) and event1/type1 (145 commands). The Story startup census independently records one immediate type0 descriptor in map.dat section10 and confirms its `1C 0F` wait command. Both descriptor records have the zero appearance-byte value used by the native startup scheduler.
- During `Script::LoadMapEvent`, the loader initializes the Script/event state and visits descriptors in directory order. `EventDataInit` immediately reserves an eligible type0 event; an eligible type1 event is instead stored in the single pending slot `Script +0x118`. Therefore section10 event0 is reserved during the initial pass, and event1 is deferred rather than executed inline.
- For Story selector0, completion of the stage-animation handler sets process1 and calls `Script::RunStartScript()`, which releases the pending type1 event. Paired sites: ARMv7 `updateStageAnimation()` entry `0x170C0`, process1 write `0x1715C`, RunStartScript call `0x17178`; ARMv6 entry `0x17C68`, process1 write `0x17D08`, RunStartScript call `0x17D20`.
- The RunStartScript call reserves the pending event; it does not dispatch its nested commands inline. The first type1 command dispatch is on the next eligible GameScene update. The active type0 queue is ahead of this deferred type1 entry.
- This closes the **static startup scheduling/order** for event0 and event1. Event0's 12-command body is decoded in `Event0 — 12-command immediate type0 startup body`; event1's 145-command body is now independently bounded/hashed above but its opcode semantics remain Open. Neither static trace proves a live run through the section9 loader blocker.
## Section10 type-4 and type-2 trigger routing (paired ARMv6 / ARMv7)

Source identity was rechecked against the original archive (SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`), its `map.dat` (SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`) and universal Mach-O (SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`). The descriptor bytes listed here were sliced directly from section10 at the offsets in the directory table above; the native callsites were checked in both executable slices.

### Shared EventCheck and appearance rules used below

- `Scene::Game::EventCheck(eventType,descriptorByte18,predicateValue,auxiliaryValue)` forwards its four arguments unchanged to Script::EventCheck (Game wrapper V7 `0x14758`, V6 `0x15200`; Script dispatcher V7 `0x73DAC`, V6 `0x755F0`). The target scan starts at event index0, applies `IsEventAppear`, then matches signed descriptor +1 and +18. A failed type-specific predicate continues scanning. A successful candidate is reserved only if `Game::hasWinner()` is false and the normal 16-slot reservation path succeeds.
- For all section10 type4 records (events2–8 and14), descriptor +6 is zero, so `IsEventAppear` takes the immediate-success branch. Their remaining +7..+10 bytes do not impose an appearance predicate.
- For type2 records (events9–13), descriptor +6=1 and +7=1. `IsEventAppear` calls `ConditionCheck` with condition type1 and expression offset8. Category1 reads signed BE16 bit index +8..+9, uses descriptor +10 low7 bits as EventFlag group and +10 high bit as expected state, and calls `EventFlag(group,bit,3)`. Operation3 is read-only `flopCheck`: it returns1 iff the bit is set. All five records have +10=`0x00`, so they pass appearance only while group0's selected bit is clear. No names are assigned to these bits.
- The type4 selector reader is `Script::CheckExtraEvent`; the type2 reader is `Script::CheckBaseEvent`. The branch details below are paired-slice behavior, not inferred names from the raw +18 byte.

### Type4 events2–4 — selector3, SetBattle unequal-owner pair

`CheckExtraEvent` selector3 is ARMv7 `0x6F918`, ARMv6 `0x71148`. It first rejects a pair already reported by `Game::isBattled(thirdArgument,fourthArgument)`. It then reads signed descriptor bytes +19 and +20 independently; each must match either the third or fourth EventCheck argument, unless that individual byte is sentinel5 (wildcard). This selector does not use descriptor rectangle +2..+5.

`Scene::Game::SetBattle(BASE_DATA&,int)` is ARMv7 `0x2B240`, ARMv6 `0x2C168`. After looking up the ARMY_DATA row, it compares that row's owner to the selected BASE_DATA owner and skips this trigger when they are equal (V7 `0x2B26C–0x2B27C`; V6 `0x2C194–0x2C1A4`). On the unequal-owner path it calls `EventCheck(4,3,armyOwner+1,baseOwner+1)`: ARMv7 call `0x2B2AC`, ARMv6 `0x2C1D4`. The +1 values are the actual arguments; do not silently replace them with zero-based owner IDs.

| Event | Descriptor +18..+20 | Required unordered EventCheck owner pair | Corresponding zero-based owner states |
|---:|---|---|---|
| 2 | `03 01 02` | `{1,2}` | `{0,1}` |
| 3 | `03 01 03` | `{1,3}` | `{0,2}` |
| 4 | `03 01 04` | `{1,4}` | `{0,3}` |

Thus each candidate is tied to one unequal army/base owner pair and also requires that pair not already satisfy `isBattled`. The descriptor's +19/+20 values are checked against the actual SetBattle argument pair, not against event index or a guessed faction label.

### Type4 events5–8 — selector4, SetGameEnd state-loss branches

`CheckExtraEvent` selector4 is ARMv7 `0x6F978`, ARMv6 `0x711A8`. It compares signed descriptor byte +19 with EventCheck argument3; descriptor +20 is not read.

`Scene::Game::SetGameEnd()` entry is ARMv7 `0x15CA4`, ARMv6 `0x167B8`. It has four separate state blocks. For state `i=0..3`, the block requires the matching entered-state bit in Game +0xA7EC, the corresponding completion/ruin boolean Game +0xA810[i] to be false, and `GetSoldier(i)==0`. It then sets that boolean and calls `EventCheck(4,4,i,0)`, followed by the separate selector7 check `EventCheck(4,7,i,0)`. The section10 records match selector4 only; there are no section10 type4 descriptors with +18=7.

| Event | Descriptor +18..+20 | Required state | ARMv7 EventCheck(4,4,state,0) | ARMv6 EventCheck(4,4,state,0) |
|---:|---|---:|---:|---:|
| 5 | `04 01 00` | 1 | `0x15DA0` | `0x168B4` |
| 6 | `04 02 00` | 2 | `0x15E28` | `0x1693C` |
| 7 | `04 03 00` | 3 | `0x15EB0` | `0x169C4` |
| 8 | `04 00 00` | 0 | `0x15D1C` | `0x16830` |

This establishes the previously unrecorded state3 calls at V7 `0x15EB0` / V6 `0x169C4`. These are conditional native checks, not unconditional announcements: entered bit, clear state boolean, zero `GetSoldier` result, no winner and queue admission all remain gates. The table does not assign a player-facing “defeat” or “victory” meaning to the records.

### Type4 event14 — selector5, SetBaseUser guarded owner change

`CheckExtraEvent` selector5 is ARMv7 `0x6F984`, ARMv6 `0x711B4`. It reads signed descriptor byte +19 only; value4 is wildcard and +20 is not read. Event14 has +18..+20=`05 04 00`, so its selector-specific byte is a wildcard.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` entry is ARMv7 `0x2CE2C`, ARMv6 `0x2DDA4`. It validates the coordinates, looks up the BASE_DATA row, rejects the empty-row sentinel, and compares its existing owner with `newOwner`. Same-owner calls bypass the EventCheck. Only the valid, different-owner path calls `EventCheck(4,5,newOwner,0)`: ARMv7 `0x2CF38`, ARMv6 `0x2DEB0`. The call occurs before the remaining popup/ownership-transfer work in SetBaseUser. Therefore event14 is an owner-change trigger with no narrower new-owner value filter in its descriptor; it is not a generic coordinate-only event.

### Type2 events9–13 — selector4, DamageCalculate capture-base route

`Script::CheckBaseEvent` is ARMv7 `0x6FCE4`, ARMv6 `0x7151C`. It maps the third EventCheck argument (linear BASE_DATA index) to the base-cell center:
- gridX = `3 * (baseIndex % 10) + 1`;
- gridY = `3 * trunc(baseIndex / 10) + 1`.

Signed descriptor bytes +2/+3 are rectangle start X/Y; +4/+5 are width/height; both coordinates use half-open bounds. All five section10 type2 records have a 1×1 rectangle, so each selects one exact BASE_DATA center. Selector4 compares signed descriptor +19 to EventCheck argument4 unless +19=4, which is wildcard; +20 is not read. All five have +18=4 and +19=4, so their caller filter accepts any fourth argument once the exact base rectangle and appearance condition pass.

The only paired native `EventCheck(2,4,...)` callsite in these executable slices is in `Scene::Game::DamageCalculate(int)`: ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`. Its arguments are `EventCheck(2,4,baseIndex,attackerState)`. On the ordinary capture path it runs after `ItemDrop(baseIndex)` and before BASE_DATA +0x1C is cleared and before `SetBaseUser(baseIndex,attackerState)`. This branch requires the attacker coalition to remain positive while the defender coalition is eliminated. The already-documented Sally special branch can bypass the ordinary sequence; no claim is made that every capture reaches this call.

| Event | Rectangle (x,y,w,h) | Appearance condition | Exact BASE_DATA index | Native caller match |
|---:|---|---|---:|---|
| 9 | `(13,19,1,1)` | group0 bit3 must be clear | 64 | `DamageCalculate` EventCheck(2,4,64,attackerState) |
| 10 | `(4,22,1,1)` | group0 bit4 must be clear | 71 | `DamageCalculate` EventCheck(2,4,71,attackerState) |
| 11 | `(16,13,1,1)` | group0 bit5 must be clear | 45 | `DamageCalculate` EventCheck(2,4,45,attackerState) |
| 12 | `(19,10,1,1)` | group0 bit6 must be clear | 36 | `DamageCalculate` EventCheck(2,4,36,attackerState) |
| 13 | `(19,28,1,1)` | group0 bit7 must be clear | 96 | `DamageCalculate` EventCheck(2,4,96,attackerState) |

The owner/attacker argument is not constrained by these five descriptors because +19=4 is the selector4 wildcard. The event-specific appearance flag is a separate necessary condition. The check is queued before the subsequent SetBaseUser call; when that call reaches its valid owner-change branch, section10 event14 may then be queued through type4 selector5. This is native call ordering, not proof that either event actually ran in a live session.

### Routing boundary

**Confirmed static caller routing:** every section10 type4/type2 record (events2–8 and9–14) now has its matching native predicate and caller family identified in both ARM slices. For the selector values present in these records, the exact callsites are SetBattle (4,3), SetGameEnd (4,4), SetBaseUser (4,5), and DamageCalculate (2,4).

**Still open:** live values for owner pairs, `isBattled`, state entry/ruin flags, GetSoldier counts, group0 event flags, winner state and queue availability; actual execution of any trigger; all nested command bodies and their presentation/localization/meaning. Static matching does not remove the section9 mode3 loader blocker and does not establish a live transition into section10.

## Event2 — 16-command body and branch graph (paired native handler semantics)

### Exact parse boundary

The descriptor is event index2 (type4), section-relative offset `0x2EE5` / file offset `0x1564C`. Its complete 30-byte descriptor is:

```
03 04 00 0D 01 01 00 00 00 00 00 00 00 00 00 00
00 00 03 01 02 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count immediately after the descriptor at `+30..+31` is `00 10` = 16. The command wire stream begins at section offset `0x2F05` (file `0x1566C`) and ends exclusively at `0x2F5E` (file `0x156C5`), exactly the next event3 descriptor boundary. Native strings are marker+payload, excluding the signed-length wire byte. Their aggregate is 73 bytes and SHA-256 is `b71a0549a612c07acd69d1f950f4b3cbc548c0bb261aef527e2a7d06c341caed`, matching the event directory.

### Native command records

| Index | Section offset | Wire record | Native string (marker+payload) | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2F05` | `25 06 01 00 02 00 24 02` | `25 01 00 02 00 24 02` | opcode37 `ifScript`: ConditionCheck category1; branch target2; test group2 / bit36 expected clear |
| 1 | `0x2F0D` | `23 03 01 00 0F` | `23 01 00 0F` | opcode35 `skipGotoScript`: configure skip target15 |
| 2 | `0x2F12` | `1C 01 07` | `1C 07` | opcode28 `waitScript`: wait value7 → 14 EventCtrl wait-update passes |
| 3 | `0x2F15` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in; duration8 updates, black RGB, max alpha0x80, wait flag1 |
| 4 | `0x2F1E` | `1C 01 0A` | `1C 0A` | opcode28: wait value10 → 20 update passes |
| 5 | `0x2F21` | `00 06 2B A9 00 04 01 01` | `00 2B A9 00 04 01 01` | opcode0 messageScript → EventText arguments `(0,43,1,4)` |
| 6 | `0x2F29` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 7 | `0x2F2C` | `00 06 2C 1F 01 14 01 06` | `00 2C 1F 01 14 01 06` | opcode0 messageScript → EventText arguments `(1,44,6,20)` |
| 8 | `0x2F34` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 9 | `0x2F37` | `00 06 2D 1F 01 17 01 07` | `00 2D 1F 01 17 01 07` | opcode0 messageScript → EventText arguments `(1,45,7,23)` |
| 10 | `0x2F3F` | `1C 01 05` | `1C 05` | opcode28: wait value5 → 10 update passes |
| 11 | `0x2F42` | `00 06 2E 1F 01 15 01 08` | `00 2E 1F 01 15 01 08` | opcode0 messageScript → EventText arguments `(1,46,8,21)` |
| 12 | `0x2F4A` | `1C 01 0A` | `1C 0A` | opcode28: wait value10 → 20 update passes |
| 13 | `0x2F4D` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out; duration8 updates, black RGB, max alpha0x80, wait flag1 |
| 14 | `0x2F56` | `04 04 02 00 24 01` | `04 02 00 24 01` | opcode4 flagScript: EventFlag group2 / bit36 / operation1 (set) |
| 15 | `0x2F5C` | `2A 00` | `2A` | opcode42 ScriptFuncEnd; finish this Script function |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 24 02)`. Category1 calls `EventFlag(group,bit,3)`; group is byte+10 low7 bits (2), bit is signed BE16 +8..+9 (36), and operation3 is read-only `flopCheck`. The top bit of byte+10 is zero, so the condition passes exactly when group2/bit36 is clear. On true, ifScript stores target-1 and the common command-cursor increment lands at command index2; command1 is bypassed. On false, it leaves the cursor for the normal advance to command1.

Command1 configures a skip destination only on that false/flag-already-set path. Its permission byte is1 and its BE16 destination is15, stored in Script +0x11C. This is not an immediate jump: the separate `Script::skip()` operation consumes that destination only when skip is requested. If consumed, it sets the nested cursor to15, clears the wait/control and skip-target fields, restores the saved map-view position, and calls ScriptInit; command15 then dispatches ScriptFuncEnd. No claim is made here about the UI gesture that may request skip.

The ordinary path from command2 continues through the waits, tone transitions and four EventText submissions. Opcode0 `messageScript` passes `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])` to `addEventText`; these become EventData fields0..3. The known downstream roles are: field0 selects left/right/message rendering, field1 participates in message-text selection, field2 is the primary name selector, and field3 feeds the face-atlas sub-rectangle for name IDs≤6. The four exact tuples are retained above; their final localized strings and player-facing labels are **not decoded here**.

Opcode28 stores `wait_value × 2` at Script +0x114; Script::wait decrements it once per EventCtrl wait-update pass until it reaches zero. The six waits therefore encode 14, 20, 10, 10, 10 and 20 update passes respectively. They are not milliseconds or assumed rendered-frame counts.

For both tone commands, byte+7=1 enables state22 waiting. ToneFunc advances once per EventCtrl update pass over eight steps. Command3 uses direction1, so it fades the black full-screen (320×480 logical surface) overlay in to alpha0x80 and leaves it enabled at completion while releasing the wait. Command13 uses direction0, fades that overlay out over eight updates, then disables it and releases the wait.

On the normal non-skipped completion path, command14 sets the same group2/bit36 tested by command0. EventFlag operation1 is `flopSet`; the group2 mutation also takes the native EventFlag save tail that copies the 16 words at Script +0x38 to `SaveData::Skip +0x28` and calls `SaveData::Skip::save()`. This makes the bit a real saved Script flag. The command1 skip branch is therefore enabled only when the bit was already set before this event; a skip to index15 bypasses the later tone fade-out and the command14 set, while preserving the already-set bit.

**Combined with the descriptor route:** event2 is type4 / selector3 and is admitted by `SetBattle` only on the unequal-owner pair whose EventCheck +1 arguments are {1,2} (zero-based owner states {0,1}), when `isBattled` reports that pair not yet battled, no winner is active, and queue reservation succeeds. Its descriptor appearance byte +6 is zero, so there is no separate EventFlag appearance condition for this type4 event. The group2/bit36 check above belongs to the event's own first nested command, not to the descriptor admission gate.

## Event3 — 12-command body and branch graph (paired native handler semantics)

### Exact parse boundary

Event index3 is type4, descriptor section offset `0x2F5E` / file offset `0x156C5`. Its 30-byte descriptor is:

```
04 04 01 0D 01 01 00 00 01 FF FF 00 00 00 00 00
00 00 03 01 03 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 0C` = 12. The nested wire stream is section-relative `[0x2F7E,0x2FC1)` (file `[0x156E5,0x15728)`), exactly ending at the event4 descriptor. Native marker+payload strings total 55 bytes; SHA-256 `0d4e10d0c0172849ddfbbba4215f149f92f592f161055e269b7d316ad8f46f94`, matching the directory table.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2F7E` | `25 06 01 00 02 00 25 02` | `25 01 00 02 00 25 02` | opcode37 ifScript: category1, target2, test group2 / bit37 expected clear |
| 1 | `0x2F86` | `23 03 01 00 0B` | `23 01 00 0B` | opcode35 skipGoto: configure skip target11 |
| 2 | `0x2F8B` | `1C 01 07` | `1C 07` | opcode28 wait7 → 14 EventCtrl wait-update passes |
| 3 | `0x2F8E` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in, duration8, black, max alpha0x80, wait |
| 4 | `0x2F97` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 5 | `0x2F9A` | `00 06 2F A9 00 04 01 01` | `00 2F A9 00 04 01 01` | opcode0 messageScript → EventText tuple `(0,47,1,4)` |
| 6 | `0x2FA2` | `1C 01 05` | `1C 05` | opcode28 wait5 → 10 update passes |
| 7 | `0x2FA5` | `00 06 30 1F 01 1A 01 04` | `00 30 1F 01 1A 01 04` | opcode0 messageScript → EventText tuple `(1,48,4,26)` |
| 8 | `0x2FAD` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 9 | `0x2FB0` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out, duration8, black, max alpha0x80, wait |
| 10 | `0x2FB9` | `04 04 02 00 25 01` | `04 02 00 25 01` | opcode4 flagScript: EventFlag group2 / bit37 / operation1 (set) |
| 11 | `0x2FBF` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 25 02)`. Category1 calls `EventFlag(group,bit,3)`; group is2, signed BE16 bit index is37, and byte+10's high bit is zero. The condition therefore passes exactly when group2/bit37 is clear. A true result branches to command2 and bypasses command1. A false result falls through to command1, which sets skip destination11 through Script+0x11C; it does not jump immediately. The separate `Script::skip()` operation consumes that target only when skip is requested. If consumed, the cursor lands on command11 and ScriptFuncEnd closes this function.

The ordinary path executes wait14, tone fade-in over eight EventCtrl updates to black alpha0x80, wait20, then two EventText records `(0,47,1,4)` and `(1,48,4,26)`, separated by wait10; it then fades the tone overlay out over eight updates, waits for completion, sets group2/bit37 and ends the Script function. Opcode0 argument order is `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`; the tuples are EventData fields0..3, not decoded dialogue strings. Their localized text/name resources remain open.

As for event2, wait values are multiplied by2 and decremented by Script::wait once per EventCtrl wait-update pass; they are not milliseconds or assumed rendered-frame counts. Tone direction1 fades the overlay in and leaves it enabled at completion; direction0 fades out and disables it. The group2 operation1 write takes the native EventFlag save tail that copies the 16 group2 words into `SaveData::Skip +0x28` and calls `SaveData::Skip::save()`.

**Combined with the descriptor route:** event3 is type4 selector3 with descriptor +18..+20=`03 01 03`. It matches `SetBattle`'s unequal-owner EventCheck arguments {1,3}, corresponding to zero-based owner states {0,2}; `isBattled` must not report the pair already battled, no winner may be active, and queue reservation must succeed. The descriptor has +6=0, so its appearance is immediate; group2/bit37 is an internal nested-command condition, not the descriptor appearance gate.

## Event4 — 12-command body and branch graph (paired native handler semantics)

### Exact parse boundary

Event index4 is type4, descriptor section offset `0x2FC1` / file offset `0x15728`. Its 30-byte descriptor is:

```
05 04 02 0D 01 01 00 00 01 FF FF 00 00 01 00 00
00 00 03 01 04 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 0C` = 12. Its nested wire stream is section-relative `[0x2FE1,0x3024)` (file `[0x15748,0x1578B)`), exactly ending at the event5 descriptor. Native marker+payload strings total 55 bytes; SHA-256 `eee7ce85a1294d1069d7661ec81e589000320b7918a22fff41f74a602aaad97c`, matching the event directory.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x2FE1` | `25 06 01 00 02 00 26 02` | `25 01 00 02 00 26 02` | opcode37 ifScript: category1, target2, test group2 / bit38 expected clear |
| 1 | `0x2FE9` | `23 03 01 00 0B` | `23 01 00 0B` | opcode35 skipGoto: configure skip target11 |
| 2 | `0x2FEE` | `1C 01 07` | `1C 07` | opcode28 wait7 → 14 EventCtrl wait-update passes |
| 3 | `0x2FF1` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | opcode22 tone fade-in, duration8, black, max alpha0x80, wait |
| 4 | `0x2FFA` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 5 | `0x2FFD` | `00 06 32 A9 00 04 01 01` | `00 32 A9 00 04 01 01` | opcode0 messageScript → EventText tuple `(0,50,1,4)` |
| 6 | `0x3005` | `1C 01 05` | `1C 05` | opcode28 wait5 → 10 update passes |
| 7 | `0x3008` | `00 06 33 1F 01 1F 01 05` | `00 33 1F 01 1F 01 05` | opcode0 messageScript → EventText tuple `(1,51,5,31)` |
| 8 | `0x3010` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 update passes |
| 9 | `0x3013` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | opcode22 tone fade-out, duration8, black, max alpha0x80, wait |
| 10 | `0x301C` | `04 04 02 00 26 01` | `04 02 00 26 01` | opcode4 flagScript: EventFlag group2 / bit38 / operation1 (set) |
| 11 | `0x3022` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Conditional graph and state effect

Command0 is `ifScript(category=1,target=2,operands=00 26 02)`. Category1 calls `EventFlag(group,bit,3)`; group is2, bit index is38, and the expected flag-state high bit is zero. It passes only while group2/bit38 is clear. A true result branches to command2, bypassing skip configuration. If the bit is already set, execution falls through to command1, which configures skip target11 in Script+0x11C. The separate `Script::skip()` operation, not opcode35 itself, consumes the target when skip is requested; the target then lands on command11/ScriptFuncEnd.

On the ordinary path the body runs wait14, an eight-update black tone fade-in to alpha0x80, wait20, EventText tuple `(0,50,1,4)`, wait10, EventText tuple `(1,51,5,31)`, wait20, an eight-update tone fade-out, and then sets group2/bit38 before ending. The two opcode0 tuples are exact `addEventText` arguments/EventData fields0..3, not localized dialogue strings. As in events2/3, the group2 operation1 write invokes the native SaveData::Skip save tail; actual user-visible text and portrait/name resolution remain Open.

**Combined with the descriptor route:** event4 has type4 selector3, raw +18..+20=`03 01 04`. It matches `SetBattle`'s unequal-owner argument pair {1,4}, corresponding to zero-based owner states {0,3}. The pair must not already be marked battled; no winner may be active and ordinary queue reservation must succeed. Descriptor +6=0 is immediate appearance. The nested group2/bit38 test is separate from EventDataInit/IsEventAppear.

### Event5 — 89-command body, branch graph and terminal control (paired native handler semantics)

### Exact parse boundary

Event index5 is type4, descriptor section offset `0x3024` / file offset `0x1578B`. Its complete 30-byte descriptor is:

```
08 04 00 0E 01 01 00 00 01 FF FF 00 00 01 00 00
00 00 04 01 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 59` = 89. The nested wire stream is section-relative `[0x3044,0x322F)` (file `[0x157AB,0x15996)`), exactly ending at the event6 descriptor. It contains 402 native marker+payload bytes. SHA-256 `6999dc4a9176597e8d38dc1be73b732d8260ec332f737f3c1ea2f5990eab5d4a`, matching the event directory.

### Complete command index and native decode table

Wire bytes include the marker, signed-length wire byte and payload. Native strings omit only that signed-length byte, as performed by Script::LoadMapEvent.

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x3044` | `29 00` | `29` | opcode41 — shared cursor advance |
| 1 | `0x3046` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 2 | `0x3049` | `25 06 01 00 04 00 00 80` | `25 01 00 04 00 00 80` | opcode37 — if category1 target4; group0/bit0 expected1 |
| 3 | `0x3051` | `26 02 00 05` | `26 00 05` | opcode38 — goto target5 |
| 4 | `0x3055` | `25 06 01 00 08 00 01 80` | `25 01 00 08 00 01 80` | opcode37 — if category1 target8; group0/bit1 expected1 |
| 5 | `0x305D` | `00 06 59 A0 00 24 01 03` | `00 59 A0 00 24 01 03` | opcode0 — EventText [0,89,3,36] |
| 6 | `0x3065` | `04 04 00 00 02 01` | `04 00 00 02 01` | opcode4 — EventFlag group0/bit2/op1 |
| 7 | `0x306B` | `2A 00` | `2A` | opcode42 — ScriptFuncEnd |
| 8 | `0x306D` | `29 00` | `29` | opcode41 — shared cursor advance |
| 9 | `0x306F` | `25 06 01 00 0B 00 27 02` | `25 01 00 0B 00 27 02` | opcode37 — if category1 target11; group2/bit39 expected0 |
| 10 | `0x3077` | `23 03 01 00 57` | `23 01 00 57` | opcode35 — skip permission1, target87 |
| 11 | `0x307C` | `1E 04 00 01 00 1E` | `1E 00 01 00 1E` | opcode30 — bgmFade gate0, no-op |
| 12 | `0x3082` | `00 06 35 A9 00 04 01 01` | `00 35 A9 00 04 01 01` | opcode0 — EventText [0,53,1,4] |
| 13 | `0x308A` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 14 | `0x308D` | `20 01 1B` | `20 1B` | opcode32 — SE selector27 → Manager.playSe(20) |
| 15 | `0x3090` | `15 05 FF FF FF 02 80` | `15 FF FF FF 02 80` | opcode21 — flash RGB 127,127,127 alpha128 / 8 EventCtrl passes |
| 16 | `0x3097` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 17 | `0x309A` | `20 01 0E` | `20 0E` | opcode32 — SE selector14 → Manager.playSe(10) |
| 18 | `0x309D` | `15 05 CB 00 00 02 80` | `15 CB 00 00 02 80` | opcode21 — flash RGB 101,0,0 alpha128 / 8 EventCtrl passes |
| 19 | `0x30A4` | `14 06 00 00 CB 00 00 01` | `14 00 00 CB 00 00 01` | opcode20 — fade direction0 style0 RGB203,0,0 / 2 FadeFunc passes |
| 20 | `0x30AC` | `14 06 01 00 CB 00 00 06` | `14 01 00 CB 00 00 06` | opcode20 — fade direction1 style0 RGB203,0,0 / 12 FadeFunc passes |
| 21 | `0x30B4` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 22 | `0x30B7` | `00 06 36 1F 01 24 01 03` | `00 36 1F 01 24 01 03` | opcode0 — EventText [1,54,3,36] |
| 23 | `0x30BF` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 24 | `0x30C2` | `14 06 00 00 00 00 00 1E` | `14 00 00 00 00 00 1E` | opcode20 — fade direction0 style0 RGB0,0,0 / 60 FadeFunc passes |
| 25 | `0x30CA` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 26 | `0x30CD` | `14 06 01 00 00 00 00 0F` | `14 01 00 00 00 00 0F` | opcode20 — fade direction1 style0 RGB0,0,0 / 30 FadeFunc passes |
| 27 | `0x30D5` | `1C 01 14` | `1C 14` | opcode28 — wait 20 = 40 EventCtrl wait-update passes |
| 28 | `0x30D8` | `00 06 37 1F 01 24 01 03` | `00 37 1F 01 24 01 03` | opcode0 — EventText [1,55,3,36] |
| 29 | `0x30E0` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 30 | `0x30E3` | `00 06 38 A9 00 04 01 01` | `00 38 A9 00 04 01 01` | opcode0 — EventText [0,56,1,4] |
| 31 | `0x30EB` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 32 | `0x30EE` | `00 06 39 1F 01 24 01 03` | `00 39 1F 01 24 01 03` | opcode0 — EventText [1,57,3,36] |
| 33 | `0x30F6` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 34 | `0x30F9` | `00 06 3A A9 00 04 01 01` | `00 3A A9 00 04 01 01` | opcode0 — EventText [0,58,1,4] |
| 35 | `0x3101` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 36 | `0x3104` | `00 06 3B 1F 01 24 01 03` | `00 3B 1F 01 24 01 03` | opcode0 — EventText [1,59,3,36] |
| 37 | `0x310C` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 38 | `0x310F` | `00 06 3C A9 00 04 01 01` | `00 3C A9 00 04 01 01` | opcode0 — EventText [0,60,1,4] |
| 39 | `0x3117` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 40 | `0x311A` | `00 06 3D 1F 01 24 01 03` | `00 3D 1F 01 24 01 03` | opcode0 — EventText [1,61,3,36] |
| 41 | `0x3122` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 42 | `0x3125` | `20 01 09` | `20 09` | opcode32 — SE selector9 → Manager.playSe(7) |
| 43 | `0x3128` | `15 05 00 FF FF 02 80` | `15 00 FF FF 02 80` | opcode21 — flash RGB 0,127,127 alpha128 / 8 EventCtrl passes |
| 44 | `0x312F` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 45 | `0x3132` | `14 06 00 00 FF FF FF 1E` | `14 00 00 FF FF FF 1E` | opcode20 — fade direction0 style0 RGB255,255,255 / 60 FadeFunc passes |
| 46 | `0x313A` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 47 | `0x313D` | `14 06 01 00 FF FF FF 1E` | `14 01 00 FF FF FF 1E` | opcode20 — fade direction1 style0 RGB255,255,255 / 60 FadeFunc passes |
| 48 | `0x3145` | `1C 01 14` | `1C 14` | opcode28 — wait 20 = 40 EventCtrl wait-update passes |
| 49 | `0x3148` | `00 06 3E 1F 01 24 01 03` | `00 3E 1F 01 24 01 03` | opcode0 — EventText [1,62,3,36] |
| 50 | `0x3150` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 51 | `0x3153` | `00 06 3F A9 00 00 01 01` | `00 3F A9 00 00 01 01` | opcode0 — EventText [0,63,1,0] |
| 52 | `0x315B` | `1C 01 14` | `1C 14` | opcode28 — wait 20 = 40 EventCtrl wait-update passes |
| 53 | `0x315E` | `00 06 40 1F 01 11 01 0C` | `00 40 1F 01 11 01 0C` | opcode0 — EventText [1,64,12,17] |
| 54 | `0x3166` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 55 | `0x3169` | `00 06 41 A9 00 03 01 01` | `00 41 A9 00 03 01 01` | opcode0 — EventText [0,65,1,3] |
| 56 | `0x3171` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 57 | `0x3174` | `1E 04 01 00 09 1E` | `1E 01 00 09 1E` | opcode30 — bgmFade gate1 → Manager.playBgm(9) |
| 58 | `0x317A` | `00 06 42 1F 01 11 01 0C` | `00 42 1F 01 11 01 0C` | opcode0 — EventText [1,66,12,17] |
| 59 | `0x3182` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 60 | `0x3185` | `00 06 43 A9 00 00 01 01` | `00 43 A9 00 00 01 01` | opcode0 — EventText [0,67,1,0] |
| 61 | `0x318D` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 62 | `0x3190` | `00 06 44 1F 01 12 01 0C` | `00 44 1F 01 12 01 0C` | opcode0 — EventText [1,68,12,18] |
| 63 | `0x3198` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 64 | `0x319B` | `00 06 45 A9 00 02 01 01` | `00 45 A9 00 02 01 01` | opcode0 — EventText [0,69,1,2] |
| 65 | `0x31A3` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 66 | `0x31A6` | `00 06 46 1F 01 11 01 0C` | `00 46 1F 01 11 01 0C` | opcode0 — EventText [1,70,12,17] |
| 67 | `0x31AE` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 68 | `0x31B1` | `00 06 47 A9 00 02 01 01` | `00 47 A9 00 02 01 01` | opcode0 — EventText [0,71,1,2] |
| 69 | `0x31B9` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 70 | `0x31BC` | `00 06 48 1F 01 11 01 0C` | `00 48 1F 01 11 01 0C` | opcode0 — EventText [1,72,12,17] |
| 71 | `0x31C4` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 72 | `0x31C7` | `00 06 49 A9 00 01 01 01` | `00 49 A9 00 01 01 01` | opcode0 — EventText [0,73,1,1] |
| 73 | `0x31CF` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 74 | `0x31D2` | `00 06 4A 1F 01 0F 01 0C` | `00 4A 1F 01 0F 01 0C` | opcode0 — EventText [1,74,12,15] |
| 75 | `0x31DA` | `1C 01 05` | `1C 05` | opcode28 — wait 5 = 10 EventCtrl wait-update passes |
| 76 | `0x31DD` | `00 06 4B A9 00 00 01 01` | `00 4B A9 00 00 01 01` | opcode0 — EventText [0,75,1,0] |
| 77 | `0x31E5` | `1C 01 0A` | `1C 0A` | opcode28 — wait 10 = 20 EventCtrl wait-update passes |
| 78 | `0x31E8` | `16 07 01 1E 00 00 00 FF 01` | `16 01 1E 00 00 00 FF 01` | opcode22 — tone direction1 duration30 alpha255 wait1 |
| 79 | `0x31F1` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 80 | `0x31F4` | `02 12 00 4C C8 01 01 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 4C C8 01 01 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | opcode2 — sentenceScript; ignores payload, final-Story/sole-survivor gate, double cursor increment |
| 81 | `0x3208` | `1C 01 0F` | `1C 0F` | opcode28 — wait 15 = 30 EventCtrl wait-update passes |
| 82 | `0x320B` | `12 0B 00 0D 02 00 00 00 00 00 00 01 00` | `12 00 0D 02 00 00 00 00 00 00 01 00` | opcode18 — effect selector13 mode0 +5/+6=0,0 wait1 |
| 83 | `0x3218` | `1D 00` | `1D` | opcode29 — increment nested index, yield |
| 84 | `0x321A` | `14 06 00 00 00 00 00 0A` | `14 00 00 00 00 00 0A` | opcode20 — fade direction0 style0 RGB0,0,0 / 20 FadeFunc passes |
| 85 | `0x3222` | `29 00` | `29` | opcode41 — shared cursor advance |
| 86 | `0x3224` | `04 04 02 00 27 01` | `04 02 00 27 01` | opcode4 — EventFlag group2/bit39/op1 |
| 87 | `0x322A` | `28 01 00` | `28 00` | opcode40 — gameEndScript numeric result0 |
| 88 | `0x322D` | `2A 00` | `2A` | opcode42 — ScriptFuncEnd |

### Branch graph and command families

**Initial branch block (indices0–10):**

- Index0 is opcode41, the shared advance. Index1 waits for20 EventCtrl wait-update passes.
- Index2 tests category1 EventFlag group0/bit0 for expected state1; on true it branches to index4. On false it falls through to index3, whose goto target5 bypasses index4.
- Index4 tests category1 EventFlag group0/bit1 for expected state1; on true it branches to index8. On false it falls through to index5.
- Therefore index5/index6/index7 run unless **both** group0 bits0 and1 are already set. Index5 submits EventText tuple `(0,89,3,36)`; index6 sets group0/bit2; index7 is opcode42 ScriptFuncEnd (which may resume a saved parent script when one exists). Index8 is opcode41/shared advance.
- Index9 tests group2/bit39 for expected clear and branches to index11 when clear. If bit39 is already set, it falls through to index10, which configures skip destination87. The separate `Script::skip()` consumes that target only when skip is requested; opcode35 itself is not a jump. Index11 is opcode30 bgmFadeScript with gate byte0, so that invocation is a no-op.

**EventText and timed visual/audio block (indices12–79):**

- The opcode0 EventText tuples (exact `addEventText` arguments/EventData fields0..3) are: index12 `(0,53,1,4)`; 22 `(1,54,3,36)`; 28 `(1,55,3,36)`; 30 `(0,56,1,4)`; 32 `(1,57,3,36)`; 34 `(0,58,1,4)`; 36 `(1,59,3,36)`; 38 `(0,60,1,4)`; 40 `(1,61,3,36)`; 49 `(1,62,3,36)`; 51 `(0,63,1,0)`; 53 `(1,64,12,17)`; 55 `(0,65,1,3)`; 58 `(1,66,12,17)`; 60 `(0,67,1,0)`; 62 `(1,68,12,18)`; 64 `(0,69,1,2)`; 66 `(1,70,12,17)`; 68 `(0,71,1,2)`; 70 `(1,72,12,17)`; 72 `(0,73,1,1)`; 74 `(1,74,12,15)`; and 76 `(0,75,1,0)`. Together with index5, this is24 opcode0 records. The numeric tuples do not by themselves identify localized strings, voices or characters.
- Opcode28 waits are twice their byte values in EventCtrl update passes. There are33 wait commands; command index81's wait value15 is present in the stream but skipped by the double cursor increment of the following opcode2 sentenceScript at index80. Do not equate these counts with milliseconds or rendered frames.
- Opcode21 flash records: index15 stores RGB(127,127,127), index18 RGB(101,0,0), and index43 RGB(0,127,127); each has eight EventCtrl countdown passes and alpha0x80. RGB input channels are shifted right by1 and countdown is byte+4 ×4.
- Opcode20 style0 full-screen fades: index19 red forward for2 FadeFunc updates; index20 red outgoing for12; index24 black forward for60; index26 black outgoing for30; index45 white forward for60; index47 white outgoing for60; index84 black forward for20. Their wait-state duration is parameter×2 update passes. These are native direction/style/count fields, not player-facing names for transitions.
- Opcode32 sound selectors at indices14,17,42 map through the native 35-entry selector table to Manager::playSe indices20,10,7 respectively. The selector byte is not a direct sound-array index.
- Index57 is opcode30 with gate1 and signed track ID9; despite the handler name bgmFadeScript, it calls Manager::playBgm(9), stops/replaces the current stream if the Manager guard permits and starts the selected BGM in repeat mode. It does not apply a fade envelope. Index11 has gate0 and does nothing.
- Index78 is opcode22: direction1, duration30 EventCtrl updates, black RGB, max alpha0xFF, wait flag1. It fades the full-screen black tone overlay in and leaves it enabled when the wait is released.

**Final-stage check and trailing effect/termination (indices80–88):**

- Index80 is opcode2 sentenceScript. The native handler ignores all payload bytes, increments the nested cursor internally and returns0; the shared dispatcher increments it a second time. Thus the command advances from index80 to index82 and skips index81 (the encoded wait15).
- For Story selector0, sentenceScript checks that Game+0xA7E0 equals final index9, calls isOwnOnlyAlive(), and calls toEndingProcess() only when exactly one state has a non-ruin flag and that state equals Game+0xA7E8. This is a runtime predicate, not a meaning inferred from the command payload. If the Story selector/stage gate does not match, the handler still has the same double-increment cursor behavior.
- Index82 is opcode18 effectScript with signed selector13, mode0, position bytes0, and wait flag1. The audited mode0 effect branches recognize selectors10,11,16 and18–23; selector13 has no identified effect-setup branch. The command still requests state18. EffectFunc processes state18 only when Script+0x75C is0 (base-point/YAS animation) or1 (cursor-marker animation); other values do not release through either branch. LoadMapEvent's preceding ScriptInit sets +0x75C to -1, but earlier type0/type1 scripts on this map may change it before event5 executes. Therefore the selector13 wait has an unresolved dependency on the residual +0x75C value and prior event bodies; if the value is still -1 it does not take either documented release path. Do not relabel selector13 as a known effect or assert a live hang without resolving the prior Script state.
- Index83 is opcode29: increments the nested-command index and yields. Index84 is a forward style0 black fade of20 FadeFunc update passes; index85 is opcode41/shared advance.
- Index86 sets EventFlag group2/bit39 (operation1). Like the group2 writes in events2–4, it takes the native save tail: copies all16 Script words at +0x38 to SaveData::Skip +0x28 and calls SaveData::Skip::save().
- Index87 is opcode40 gameEndScript with numeric result selector0. It stores0 at Game+0xA850, calls ScriptStackClear() and returns1 from ScriptFunc. hasWinner() is true whenever Game+0xA850 is not -1. This is a terminal result-present transition with numeric value0; the player-facing meaning of result0 is not assigned here.
- Index88 is opcode42 in the serialized stream. The ordinary sequential path at index87 does not continue into it: opcode40 returns1 immediately and ScriptStackClear invalidates the active script/queue before another command dispatch. Preserve index88 as a parsed trailing record; do not claim it executes after index87.

### Descriptor/caller relationship

Event5 is type4 / selector4, raw descriptor +18..+20=`04 01 00`; it matches SetGameEnd state1 call `EventCheck(4,4,1,0)` (ARMv7 `0x15DA0`, ARMv6 `0x168B4`). Descriptor +6=0 takes the immediate appearance branch. Nested group0/group2 bits are separate Script EventFlags, not descriptor appearance conditions. The SetGameEnd caller still requires the corresponding entered-state bit, clear Game+0xA810[state1] value, GetSoldier(1)==0, no existing winner and successful queue reservation.

## Event6 — 89-command body, state2 preamble and shared event5 suffix (paired native handler semantics)

### Exact parse boundary

Event index6 is type4, descriptor section offset `0x322F` / file offset `0x15996`. Its complete 30-byte descriptor is:

```
09 04 01 0E 01 01 00 00 01 FF FF 00 00 01 00 00
00 00 04 02 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 59` = 89. The nested wire stream is section-relative `[0x324F,0x343A)` (file `[0x159B6,0x15BA1)`), exactly ending at the event7 descriptor. It contains 402 native marker+payload bytes. SHA-256 `be4e71bb3227436affd642a07b6eab1af9526b6f31a89880e2a34ca553143581`, matching the event directory.

### The seven-command preamble that differs from event5

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x324F` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 1 | `0x3252` | `00 06 31 A0 00 1A 01 04` | `00 31 A0 00 1A 01 04` | opcode0 messageScript → EventText tuple `(0,49,4,26)` |
| 2 | `0x325A` | `04 04 00 00 01 01` | `04 00 00 01 01` | opcode4 flagScript: EventFlag group0 / bit1 / operation1 (set) |
| 3 | `0x3260` | `29 00` | `29` | opcode41 shared command advance |
| 4 | `0x3262` | `25 06 01 00 06 00 00 80` | `25 01 00 06 00 00 80` | opcode37 ifScript: category1, target6, test group0 / bit0 expected set |
| 5 | `0x326A` | `26 02 00 07` | `26 00 07` | opcode38 goto target7 |
| 6 | `0x326E` | `25 06 01 00 08 00 02 80` | `25 01 00 08 00 02 80` | opcode37 ifScript: category1, target8, test group0 / bit2 expected set |
| 7 | `0x3276` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Shared command suffix — exact byte comparison against event5

A direct comparison of all 89 parsed native strings and wire records shows:

- command indices0–6 differ from event5;
- command indices7–88 (82 records) are byte-for-byte identical to event5 at the same command indices, for both native marker+payload strings and complete wire records;
- event6's shifted stream boundary is independently verified by its own descriptor count, next-descriptor end and SHA above. This is not an assumption that the two event records share a parser length.

Therefore the full shared suffix (indices7–88) uses the already-listed event5 command table and handler semantics, but it belongs to a distinct event descriptor and trigger route. The event6-specific preamble and branch conditions must be applied before entering that suffix.

The inherited suffix contains the same 23 opcode0 EventText tuples listed for event5 at their matching indices12,22,28,30,32,34,36,38,40,49,51,53,55,58,60,62,64,66,68,70,72,74 and76. Event6 adds its own earlier tuple `(0,49,4,26)` at index1, for 24 message submissions in the complete record. These are numeric EventData fields0..3, not decoded localized strings. The suffix also retains event5's group2/bit39 test and possible skip target87, wait/fade/flash/tone/audio operations, sentenceScript at index80, unresolved effectScript selector13/mode0/wait at index82, group2/bit39 set at index86 and terminal gameEndScript selector0 at index87. See Event5's command table for every shared suffix wire record and native decode.

### Event6 preamble graph and interaction with the shared suffix

- Index0 waits for20 EventCtrl wait-update passes; index1 submits EventText tuple `(0,49,4,26)`; index2 unconditionally sets EventFlag group0/bit1; index3 is the shared advance.
- Index4 tests category1 EventFlag group0/bit0 for expected state1. If bit0 is clear, the condition is false and index5 executes `goto 7`, landing on index7/ScriptFuncEnd; index6 is bypassed.
- If bit0 is set, the ifScript branch targets index6. Index6 tests group0/bit2 for expected state1. If bit2 is set, it branches to index8 and enters the shared event5 suffix. If bit2 is clear, the ordinary cursor advance reaches index7/ScriptFuncEnd.
- Thus the main suffix at index8 is reached only when **both group0 bits0 and2 are set**. Bit1 is set before this two-stage test, but is not itself tested by this preamble.
- Event5's preamble can set group0/bit2 at its index6 unless both group0 bits0 and1 were already set at event5's earlier checks. This makes the bit2 test in event6 sensitive to prior group0 Script state. This is only a static relationship: the two event triggers have distinct SetGameEnd state1/state2 admission gates, so this note does not claim that event5 necessarily ran before event6 or that a live state transition links them.
- Once index8 is reached, event6 runs the event5 suffix. In that suffix index9 tests group2/bit39 for clear; if already set it falls through to index10 and configures skip target87. Event5's ordinary path sets group2/bit39 at its index86, so if that state is present when event6 reaches index9, event6 receives the same skip configuration. The flag may also have another origin; no exclusive writer claim is made here.
- The suffix's index82 retains the unresolved opcode18 selector13/mode0/wait1 dependency on residual Script+0x75C. Since event0/type0 and event1/type1 may have acted before these type4 scripts are scheduled, the value at event6 command82 cannot be inferred from ScriptInit alone. Keep the release outcome Open.
- The inherited suffix's index87 sets Game+0xA850=0 via gameEndScript and clears ScriptStack; index88 is parsed after it but is not normal fallthrough after the handler returns1.

### Descriptor/caller relationship

Event6 is type4 / selector4, descriptor +18..+20=`04 02 00`; it matches `SetGameEnd` state2 call `EventCheck(4,4,2,0)` (ARMv7 `0x15E28`, ARMv6 `0x1693C`). Descriptor +6=0 takes the immediate appearance branch. The SetGameEnd caller still requires the entered-state bit for state2, Game+0xA810[state2] clear, GetSoldier(2)==0, no existing winner and successful queue reservation.

## Event7 — 89-command body, state3 preamble and shared event5/6 suffix (paired native handler semantics)

### Exact parse boundary

Event index7 is type4, descriptor section offset `0x343A` / file offset `0x15BA1`. Its complete 30-byte descriptor is:

```
0A 04 02 0E 01 01 00 00 01 FF FF 00 00 01 00 00
00 00 04 03 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 59` = 89. The nested wire stream is section-relative `[0x345A,0x3645)` (file `[0x15BA1,0x15D0C)`), exactly ending at the event8 descriptor. It contains 402 native marker+payload bytes. SHA-256 `b6203c380463dd828af5287b49f9124d3ce5d9d573f3f0430644c3021d5c30a3`, matching the event directory.

### The seven-command preamble that differs from event5/6

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x345A` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 1 | `0x345D` | `00 06 34 A0 00 1F 01 05` | `00 34 A0 00 1F 01 05` | opcode0 messageScript → EventText tuple `(0,52,5,31)` |
| 2 | `0x3465` | `04 04 00 00 00 01` | `04 00 00 00 01` | opcode4 flagScript: EventFlag group0 / bit0 / operation1 (set) |
| 3 | `0x346B` | `29 00` | `29` | opcode41 shared command advance |
| 4 | `0x346D` | `25 06 01 00 06 00 01 80` | `25 01 00 06 00 01 80` | opcode37 ifScript: category1, target6, test group0 / bit1 expected set |
| 5 | `0x3475` | `26 02 00 07` | `26 00 07` | opcode38 goto target7 |
| 6 | `0x3479` | `25 06 01 00 08 00 02 80` | `25 01 00 08 00 02 80` | opcode37 ifScript: category1, target8, test group0 / bit2 expected set |
| 7 | `0x3481` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Shared suffix and one differing unused BGM byte

Direct comparison against event5's 89 native strings and complete wire records shows:

- Event7 command indices0–6 differ from event5.
- Event7 command indices8–56 and58–88 are byte-for-byte identical to event5 and event6 at the same indices.
- Index7 is the same opcode42 ScriptFuncEnd record.
- Index57 has the same opcode30 bytes as event5/6 at every operand the handler reads: gate1 and signed track ID9. Its final command-string byte is `0x32` here rather than `0x1E` in event5/6; opcode30 does not read that trailing byte (it reads the gate at +1 and track ID at +3, and performs no fade). It therefore still requests Manager::playBgm(9), subject to Manager's existing guards.
- The event7 stream has its own independently verified count, next-descriptor bound and native SHA. Its shared suffix is a byte comparison, not a transfer of the event5/6 descriptor or caller meaning.

The inherited suffix contains the same 23 opcode0 EventText tuples listed under event5 at command indices12,22,28,30,32,34,36,38,40,49,51,53,55,58,60,62,64,66,68,70,72,74 and76. Event7 adds its own earlier tuple `(0,52,5,31)` at index1, for 24 message submissions. These remain numeric EventData fields0..3, not localized dialogue strings.

### Event7 preamble graph and group0-bit progression

- Index0 waits20 EventCtrl update passes; index1 submits EventText tuple `(0,52,5,31)`; index2 sets EventFlag group0/bit0; index3 is the shared advance.
- Index4 tests category1 EventFlag group0/bit1 for expected state1. If bit1 is clear, the condition is false and index5 executes goto7, landing on index7/ScriptFuncEnd. If bit1 is set, the branch targets index6.
- Index6 tests group0/bit2 for expected state1. If bit2 is set, it branches to index8 and enters the shared suffix. If bit2 is clear, the normal cursor advance reaches index7/ScriptFuncEnd.
- The main suffix at index8 is therefore reached only when **both group0 bits1 and2 are set**. This preamble itself sets bit0, not either of the two tested bits.
- Event5 can set group0/bit2 in its preamble when its initial group0 bits0/1 are not both already set. Event6 sets group0/bit1 before testing bits0 and2. Event7 sets group0/bit0 before testing bits1 and2. These are confirmed static bit operations/conditions, but the distinct SetGameEnd state1/state2/state3 callers do not prove a live chronological execution order among events5–7. Do not assign player-facing meaning to these three group0 bits.
- On entry to the shared suffix, index9 tests group2/bit39 clear and the already-set path configures skip target87. Events5/6/7 all set group2/bit39 at index86 on their ordinary full-suffix path, so a previously persisted bit39 can alter a later trigger's skip configuration; no exclusive writer or guaranteed trigger order is claimed.
- The suffix retains the unresolved opcode18 selector13/mode0/wait1 at index82 and the final opcode40 gameEndScript selector0 at index87. The release dependency on residual Script+0x75C and the non--1 winner field behavior are as documented for event5.

### Descriptor/caller relationship

Event7 is type4 / selector4, descriptor +18..+20=`04 03 00`; it matches `SetGameEnd` state3 call `EventCheck(4,4,3,0)` (ARMv7 `0x15EB0`, ARMv6 `0x169C4`). Descriptor +6=0 takes immediate appearance. The caller still requires state3's entered bit, Game+0xA810[state3] clear, GetSoldier(3)==0, no existing winner and successful queue reservation.

## Event8 — four-command state0 terminal body (paired native handler semantics)

### Exact parse boundary

Event index8 is type4, descriptor section offset `0x3645` / file offset `0x15DAC`. Its complete 30-byte descriptor is:

```
0B 04 00 0F 01 01 00 00 00 00 00 00 00 00 00 00
00 00 04 00 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 04` = 4. Its command wire stream is section-relative `[0x3665,0x3679)` (file `[0x15DCC,0x15DE0)`), exactly ending at the event9 descriptor. Native marker+payload strings total 16 bytes; SHA-256 `e2f26cffe8a5cd70ff7b5817782b977371453186ecf880900fcc3e301e212868`, matching the event directory.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x3665` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 1 | `0x3668` | `00 06 4E 5B 02 00 01 00` | `00 4E 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,78,0,0)` |
| 2 | `0x3670` | `1E 04 00 01 00 14` | `1E 00 01 00 14` | opcode30 bgmFadeScript; gate byte0, so no BGM call |
| 3 | `0x3676` | `28 01 01` | `28 01` | opcode40 gameEndScript, numeric result selector1 |

### Execution and terminal state

The four commands are strictly sequential: wait20 EventCtrl update passes, submit EventText `(2,78,0,0)`, run opcode30 with gate0 (therefore no-op), then execute opcode40 with selector1. The opcode30 suffix bytes are not evidence of a fade: with gate0 the handler does not call Manager::playBgm.

The EventText values are the exact four EventData arguments passed to addEventText; they do not reveal a localized string, voice, portrait identity or player-facing message. The numeric field0=2 is retained as a renderer selector only where the existing EventText consumer census supports it; no text is translated here.

Opcode40 stores the numeric result selector1 at Game+0xA850, calls ScriptStackClear() and returns1 from ScriptFunc. The current-script/queue state is cleared; hasWinner() is true whenever Game+0xA850 is not -1. The meaning of result value1 is not named here, and the trailing descriptor/body boundary is not treated as an additional command.

### Descriptor/caller relationship

Event8 is type4 / selector4, descriptor +18..+20=`04 00 00`; it matches `SetGameEnd` state0 call `EventCheck(4,4,0,0)` (ARMv7 `0x15D1C`, ARMv6 `0x16830`). Descriptor +6=0 takes the immediate appearance branch. The SetGameEnd caller still requires state0's entered-state bit, Game+0xA810[state0] clear, GetSoldier(0)==0, no existing winner and successful queue reservation.

## Event9 — 12-command type2 base-capture setup (paired native handler semantics)

### Exact parse boundary and descriptor gate

Event index9 is type2, descriptor section offset `0x3679` / file offset `0x15DE0`. Its complete 30-byte descriptor is:

```
0C 02 0D 13 01 01 01 01 00 03 00 00 00 00 00 00
00 00 04 04 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 0C` = 12. The nested wire stream is section-relative `[0x3699,0x36EF)` (file `[0x15E00,0x15E56)`), exactly ending at the event10 descriptor. Native marker+payload strings total 74 bytes; SHA-256 `2617351f0bc96c2709840f2cbe43eb766d216a3e1ea612682dc68732c127e413`, matching the event directory.

The descriptor rectangle is `(x=13,y=19,width=1,height=1)`. `CheckBaseEvent` maps the third EventCheck argument, BASE_DATA index64, to grid center:
- gridX = `3*(64 % 10)+1 = 13`;
- gridY = `3*trunc(64 / 10)+1 = 19`.

The one-cell rectangle therefore selects exactly BASE_DATA[64]. Descriptor +18..+20 is `04 04 00`: type2 selector4, with +19=4 the wildcard value for the fourth EventCheck argument. Appearance +6=1/+7=1 selects category1 ConditionCheck; BE16 bit index +8..+9 is3, group byte +10 is0 with expected state clear. Thus group0/bit3 must be clear when IsEventAppear evaluates the descriptor. The event's own command9 later sets this bit, making the same descriptor fail the next appearance check.

The native type2 caller remains `DamageCalculate`'s ordinary capture path: `EventCheck(2,4,baseIndex,attackerState)`, ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`. For this descriptor the matching base index is64. The EventCheck is after ItemDrop and before clearing BASE_DATA+0x1C / SetBaseUser; the Sally special branch may bypass it. This is a static trigger-route match, not a live capture observation.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x3699` | `09 03 FF 47 00` | `09 FF 47 00` | opcode9 setBaseType: explicit BASE_DATA index71, set base_type_index to0 |
| 1 | `0x369E` | `0C 07 47 00 33 00 33 01 FF` | `0C 47 00 33 00 33 01 FF` | opcode12 baseChain: source base71 dir0 → target base51 dir1; passability byte0; ArmyCarry arg6=51, arg5=-1 |
| 2 | `0x36A7` | `0C 07 47 01 52 00 52 02 FF` | `0C 47 01 52 00 52 02 FF` | opcode12 baseChain: source base71 dir1 → target base82 dir2; passability byte0; ArmyCarry arg6=82, arg5=-1 |
| 3 | `0x36B0` | `0A 05 FF 47 00 05 00` | `0A FF 47 00 05 00` | opcode10 setBaseSoldier: explicit base71, requested value5, direct-update branch (+5=0) |
| 4 | `0x36B7` | `1A 07 01 01 07 01 05 01 10` | `1A 01 01 07 01 05 01 10` | opcode26 mapWrite: selector pair (1,7) to mapReWrite |
| 5 | `0x36C2` | `09 03 FF 60 00` | `09 FF 60 00` | opcode9 setBaseType: explicit BASE_DATA index96, set base_type_index to0 |
| 6 | `0x36C7` | `0C 07 60 00 4C 00 4C 01 FF` | `0C 60 00 4C 00 4C 01 FF` | opcode12 baseChain: source base96 dir0 → target base76 dir1; passability byte0; ArmyCarry arg6=76, arg5=-1 |
| 7 | `0x36D0` | `0A 05 FF 60 00 05 00` | `0A FF 60 00 05 00` | opcode10 setBaseSoldier: explicit base96, requested value5, direct-update branch (+5=0) |
| 8 | `0x36D7` | `1A 07 01 06 09 01 05 01 10` | `1A 01 06 09 01 05 01 10` | opcode26 mapWrite: selector pair (6,9) to mapReWrite |
| 9 | `0x36E2` | `04 04 00 00 03 01` | `04 00 00 03 01` | opcode4 flagScript: EventFlag group0 / bit3 / operation1 (set) |
| 10 | `0x36E8` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 11 | `0x36EB` | `00 06 5A 5B 02 00 01 00` | `00 5A 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,90,0,0)` |

### Base type, directed links and soldier updates

- Command0 selects BASE_DATA[71] explicitly because byte+1 is signed -1 and byte+2 is71. It writes signed byte+3 (=0) to BASE_DATA[71]+0x00, the native base_type_index field. This handler does not attach a player-facing base-type name to value0.
- Command1 establishes the directed link slot BASE_DATA[71] direction0 ↔ BASE_DATA[51] direction1, with passability byte0 written to both corresponding +0x44 fields. Command2 establishes BASE_DATA[71] direction1 ↔ BASE_DATA[82] direction2, again with passability byte0. Direction values remain numeric; no compass labels are inferred.
- The two baseChain commands also have conditional old-link side effects. If the source/target slot already has a reciprocal occupied neighbor and the requested link is not unchanged, baseChainScript calls ArmyCarry before detaching the old reverse slot. With byte+7=-1 it selects ArmyArrival; byte+3 (51 or82) is copied to ARMY_DATA+0x14 only in ArmyCarry's arrival branch. If no active ARMY_DATA record matches either orientation, no army record is changed. The new link-slot writes still occur. These are native possible side effects, not a claim that event9 actually found or moved an army.
- Command3 requests five soldiers on base71 via setBaseSoldier's direct-update branch. Command7 does the same for base96. The direct branch writes the appropriate owner/neutral soldier slot and matching dispatch slot; it does not call AddSoldier. Its actual final value still depends on the current owner and IsSallyBase path: a Sally base uses provisional ARMY_DATA arithmetic and can split the requested count. No owner/Sally runtime state is asserted.
- Command5 independently sets BASE_DATA[96]+0x00 base_type_index to0. Command6 establishes directed link BASE_DATA[96] direction0 ↔ BASE_DATA[76] direction1, with passability byte0. Thus the event writes type0 to bases71 and96, makes three directed neighbor pairs (71–51, 71–82, 96–76), and requests five soldiers on bases71 and96, subject to the above native state gates.

### Scenario-9 map-chip rewrites and one-shot flag

The ScriptFunc jump table at ARMv7 `0x73840` is a 43-entry dispatch for marker values0..42. Marker `0x1A` is numeric opcode26 and dispatches to `Script::mapWriteScript`; opcode27 is the shared cursor-advance path. The corrected `MAP_EVENT_NOTES.md` now agrees with the paired Script::ScriptFunc jump table: marker `0x1A` is opcode26/mapWriteScript, while opcode27 is the shared cursor-advance path. The handler reads command string +2/+3 and forwards them unchanged to `Game::mapReWrite(int,int)`.

This map's Story cursor is `Game+0xA7E0=9`, so both command pairs use the scenario9 rewrite path:
- Command4 pair `(1,7)` creates an OverrideMapChip record in the second vector `Game+0xA3EC`; source CGRect `(32,32,224,448)`, destination CGRect `(416,960,224,448)`.
- Command8 pair `(6,9)` creates a second record in the same vector; source CGRect `(320,32,96,320)`, destination CGRect `(1216,1248,96,320)`.

These are confirmed native map-chip rectangles and container ownership; their player-facing visual meaning is not assigned here. mapWriteScript does not set a Script wait state and does not directly write BASE_DATA.

Command9 sets EventFlag group0/bit3. This is the same group/bit used by the descriptor's appearance gate, which requires bit3 clear. On the normal full body path the event therefore sets its own one-shot appearance bit before the final wait/message. Command10 waits20 update passes, then command11 submits EventText tuple `(2,90,0,0)`. The tuple is numeric and does not identify a localized message.

## Event10 — seven-command type2 base-capture setup (paired native handler semantics)

### Exact parse boundary and descriptor gate

Event index10 is type2, descriptor section offset `0x36EF` / file offset `0x15E56`. Its complete 30-byte descriptor is:

```
0D 02 04 16 01 01 01 01 00 04 00 00 00 00 00 00
00 00 04 04 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 07` = 7. The nested wire stream is section-relative `[0x370F,0x373E)` (file `[0x15E76,0x15EA5)`), exactly ending at the event11 descriptor. It contains 40 native marker+payload bytes across 7 wire records (47 wire bytes). SHA-256 `8ac205b08ecbf6b87fbf8de97fa046e831ed521f6053a9e260c1d61c7623f4b8`, matching the event directory row for event10. The next descriptor at `0x373E` is event11 (type2, seven commands); this verifies the exclusive boundary without borrowing event9's length.

The descriptor rectangle is `(x=4,y=22,width=1,height=1)`. `CheckBaseEvent` maps the third EventCheck argument, BASE_DATA index71, to:
- gridX = `3*(71 % 10)+1 = 4`;
- gridY = `3*trunc(71 / 10)+1 = 22`.

The one-cell rectangle therefore selects exactly BASE_DATA[71]. Descriptor +18..+20 is `04 04 00`: type2 selector4, with +19=4 wildcard for the fourth EventCheck argument. Appearance +6=1/+7=1 uses category1 ConditionCheck; BE16 bit index +8..+9 is4, group byte +10 is0 with expected state clear. Thus group0/bit4 must be clear when IsEventAppear evaluates the descriptor. Event10 command4 later sets that same bit, making the descriptor fail its next appearance check.

The matching native caller is `DamageCalculate`'s ordinary capture path: `EventCheck(2,4,baseIndex,attackerState)`, ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`, with this event matching base index71. The call occurs after ItemDrop and before clearing BASE_DATA+0x1C / SetBaseUser; the Sally special branch can bypass this ordinary sequence. This is a static trigger mapping, not a live capture observation.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x370F` | `09 03 FF 5A 06` | `09 FF 5A 06` | opcode9 setBaseType: explicit BASE_DATA index90, set base_type_index to6 |
| 1 | `0x3714` | `0C 07 5A 00 47 00 47 02 FF` | `0C 5A 00 47 00 47 02 FF` | opcode12 baseChain: source base90 dir0 → target base71 dir2; passability byte0; ArmyCarry arg6=71, arg5=-1 |
| 2 | `0x371D` | `0A 05 FF 5A 00 0A 00` | `0A FF 5A 00 0A 00` | opcode10 setBaseSoldier: explicit base90, requested value10, direct-update branch (+5=0) |
| 3 | `0x3724` | `1A 07 01 00 09 03 06 01 17` | `1A 01 00 09 03 06 01 17` | opcode26 mapWrite: selector pair `(0,9)` forwarded to mapReWrite |
| 4 | `0x372D` | `04 04 00 00 04 01` | `04 00 00 04 01` | opcode4 flagScript: EventFlag group0 / bit4 / operation1 (set) |
| 5 | `0x3733` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 6 | `0x3736` | `00 06 5B 5B 02 00 01 00` | `00 5B 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,91,0,0)` |

### Base mutation and chain effect

- Command0 explicitly selects BASE_DATA[90] because byte+1 is signed -1 and byte+2 is90; signed byte+3 writes base_type_index6 to BASE_DATA[90]+0x00. The native handler does not attach a player-facing base-type label to numeric value6.
- Command1 selects source BASE_DATA[90], source direction0, target BASE_DATA[71], target direction2 and passability value0. The native handler writes the two neighbor references and the matching +0x44 passability fields. Direction codes remain numeric; no compass meaning is assigned.
- The baseChain handler first inspects any existing source/target neighbor slots. If a valid reciprocal occupied link would be displaced, it can call ArmyCarry; byte+7=-1 selects its ArmyArrival branch and byte+3=71 is forwarded as the sixth ArmyCarry argument. If no active ARMY_DATA row matches either orientation, no army record is changed; the new link operations still proceed. No existing link or live army is assumed here.
- Command2 explicitly selects BASE_DATA[90] and requests soldier value10 with byte+5=0, so it takes setBaseSoldier's direct-update path rather than AddSoldier. The final per-owner/neutral slot and any Sally provisional-row adjustment depend on the current owner and IsSallyBase state; the serialized request is10, not a proven live final total.

### Scenario-9 map-chip rewrite and one-shot appearance flag

Command3 begins with native marker `0x1A`, which is opcode26 in the paired Script::ScriptFunc dispatch table; opcode27 is the shared cursor-advance path. Opcode26's mapWrite handler reads native command-string bytes +2/+3 and forwards them unchanged to `Game::mapReWrite(int,int)`. For the Story cursor `Game+0xA7E0=9`, pair `(0,9)` selects the scenario9 rewrite record already independently mapped in `MAP_EVENT_NOTES.md` and this trace: it is appended to the second OverrideMapChip vector at `Game+0xA3EC`, with source CGRect `(304,144,192,352)` and destination CGRect `(256,1216,192,352)`. This establishes native geometry/container ownership, not the player-facing visual meaning. The remaining command bytes are not additional mapWrite arguments; the handler reads only +2/+3.

Command4 sets EventFlag group0/bit4. This is the exact group/bit required clear by event10's type2 descriptor appearance condition. On the normal full body path the event therefore sets its own one-shot appearance bit before the final wait and EventText submission.

Command5 waits for20 EventCtrl wait-update passes. Command6 submits EventText tuple `(2,91,0,0)`; this is the native addEventText argument tuple/EventData fields0..3, not decoded dialogue or a speaker identity.

## Event11 — seven-command type2 base-capture setup (paired native handler semantics)

### Exact parse boundary and descriptor gate

Event index11 is type2, descriptor section offset `0x373E` / file offset `0x15EA5`. Its complete 30-byte descriptor is:

```
0E 02 10 0D 01 01 01 01 00 05 00 00 00 00 00 00
00 00 04 04 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 07` = 7. The nested wire stream is section-relative `[0x375E,0x378D)` (file `[0x15EC5,0x15EF4)`), exactly ending at the event12 descriptor. It contains 40 native marker+payload bytes across 7 wire records (47 wire bytes). SHA-256 `a9dd163930b090bd4b0be915417366ea26a577aaf9786823c0837517bc5127d6`, matching the event directory row for event11. The next descriptor at `0x378D` is event12; event11's count and end were re-derived from the original archive bytes.

The descriptor rectangle is `(x=16,y=13,width=1,height=1)`. `CheckBaseEvent` maps the third EventCheck argument, BASE_DATA index45, to:
- gridX = `3*(45 % 10)+1 = 16`;
- gridY = `3*trunc(45 / 10)+1 = 13`.

The one-cell rectangle therefore selects exactly BASE_DATA[45]. Descriptor +18..+20 is `04 04 00`: type2 selector4, with +19=4 wildcard for the fourth EventCheck argument. Appearance +6=1/+7=1 uses category1 ConditionCheck; BE16 bit index +8..+9 is5, group byte +10 is0 with expected state clear. Thus group0/bit5 must be clear when IsEventAppear evaluates the descriptor. Event11 command4 later sets that same bit, making the descriptor fail its next appearance check.

The matching native caller is `DamageCalculate`'s ordinary capture path: `EventCheck(2,4,baseIndex,attackerState)`, ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`, here matching base index45. The call occurs after ItemDrop and before clearing BASE_DATA+0x1C / SetBaseUser; the Sally special branch can bypass this ordinary sequence. This is a static trigger mapping, not a live capture observation.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x375E` | `09 03 FF 14 06` | `09 FF 14 06` | opcode9 setBaseType: explicit BASE_DATA index20, set base_type_index to6 |
| 1 | `0x3763` | `0C 07 0A 01 0A 00 14 00 FF` | `0C 0A 01 0A 00 14 00 FF` | opcode12 baseChain: source base10 dir1 → target base20 dir0; passability byte0; ArmyCarry arg6=10, arg5=-1 |
| 2 | `0x376C` | `0A 05 FF 14 00 0A 00` | `0A FF 14 00 0A 00` | opcode10 setBaseSoldier: explicit base20, requested value10, direct-update branch (+5=0) |
| 3 | `0x3773` | `1A 07 01 00 02 01 02 01 10` | `1A 01 00 02 01 02 01 10` | opcode26 mapWrite: selector pair `(0,2)` forwarded to mapReWrite |
| 4 | `0x377C` | `04 04 00 00 05 01` | `04 00 00 05 01` | opcode4 flagScript: EventFlag group0 / bit5 / operation1 (set) |
| 5 | `0x3782` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 6 | `0x3785` | `00 06 5B 5B 02 00 01 00` | `00 5B 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,91,0,0)` |

### Base mutation and chain effect

- Command0 explicitly selects BASE_DATA[20] because byte+1 is signed -1 and byte+2 is20; signed byte+3 writes base_type_index6 to BASE_DATA[20]+0x00. Numeric value6 is preserved; no player-facing base-type label is assigned.
- Command1 selects source BASE_DATA[10], source direction1, target BASE_DATA[20], target direction0 and passability value0. The native handler writes the neighbor references and matching +0x44 passability fields. Direction codes remain numeric.
- The baseChain handler inspects existing source/target neighbor slots before adding the requested pair. If a valid reciprocal occupied link would be displaced it can call ArmyCarry; byte+7=-1 chooses the ArmyArrival branch and byte+3=10 is forwarded as the sixth ArmyCarry argument. With no matching active ARMY_DATA row, no army record is changed; the link operations still proceed. No existing link or live army is assumed.
- Command2 explicitly selects BASE_DATA[20] and requests soldier value10 with byte+5=0, so it takes setBaseSoldier's direct-update path rather than AddSoldier. The final owner/neutral soldier slot and any Sally provisional-row adjustment depend on runtime owner and IsSallyBase state; the serialized request is10, not a proven live final total.

### Scenario-9 map-chip rewrite and one-shot appearance flag

Command3 begins with native marker `0x1A`, opcode26 in the paired Script::ScriptFunc dispatch table; opcode27 is the shared cursor-advance path. The mapWrite handler reads native string bytes +2/+3 and forwards them unchanged to `Game::mapReWrite(int,int)`. For Story cursor `Game+0xA7E0=9`, pair `(0,2)` selects the scenario9 rewrite record already independently mapped in `MAP_EVENT_NOTES.md`: it is appended to the second OverrideMapChip vector at `Game+0xA3EC`, with source CGRect `(16,304,96,192)` and destination CGRect `(256,384,96,192)`. This establishes native geometry/container ownership, not player-facing visual meaning. The handler reads only +2/+3; remaining bytes in this command are not extra mapWrite arguments.

Command4 sets EventFlag group0/bit5, the same group/bit required clear by event11's descriptor appearance condition. On the normal full body path this sets the event's one-shot appearance bit. Command5 waits20 EventCtrl update passes; command6 submits EventText tuple `(2,91,0,0)`. This is a numeric addEventText tuple/EventData fields0..3, not decoded dialogue or speaker identity.

## Event12 — seven-command type2 base-capture setup (paired native handler semantics)

### Exact parse boundary and descriptor gate

Event index12 is type2, descriptor section offset `0x378D` / file offset `0x15EF4`. Its complete 30-byte descriptor is:

```
0F 02 13 0A 01 01 01 01 00 06 00 00 00 00 00 00
00 00 04 04 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 07` = 7. The nested wire stream is section-relative `[0x37AD,0x37DC)` (file `[0x15F14,0x15F43)`), exactly ending at the event13 descriptor. It contains 40 native marker+payload bytes across 7 wire records (47 wire bytes). SHA-256 `d544a37b4420c20aaf80e2f2176e058138238e2384700b056aa5ba1a7fafbc42`, matching the event directory row for event12. The next descriptor at `0x37DC` is event13; the count and end were re-derived from the original archive bytes.

The descriptor rectangle is `(x=19,y=10,width=1,height=1)`. `CheckBaseEvent` maps the third EventCheck argument, BASE_DATA index36, to:
- gridX = `3*(36 % 10)+1 = 19`;
- gridY = `3*trunc(36 / 10)+1 = 10`.

The one-cell rectangle therefore selects exactly BASE_DATA[36]. Descriptor +18..+20 is `04 04 00`: type2 selector4, with +19=4 wildcard for the fourth EventCheck argument. Appearance +6=1/+7=1 uses category1 ConditionCheck; BE16 bit index +8..+9 is6, group byte +10 is0 with expected state clear. Thus group0/bit6 must be clear when IsEventAppear evaluates the descriptor. Event12 command4 later sets that same bit, making the descriptor fail its next appearance check.

The matching native caller is `DamageCalculate`'s ordinary capture path: `EventCheck(2,4,baseIndex,attackerState)`, ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`, here matching base index36. The call occurs after ItemDrop and before clearing BASE_DATA+0x1C / SetBaseUser; the Sally special branch can bypass this ordinary sequence. This is a static trigger mapping, not a live capture observation.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x37AD` | `09 03 FF 31 06` | `09 FF 31 06` | opcode9 setBaseType: explicit BASE_DATA index49, set base_type_index to6 |
| 1 | `0x37B2` | `0C 07 27 01 27 00 31 00 FF` | `0C 27 01 27 00 31 00 FF` | opcode12 baseChain: source base39 dir1 → target base49 dir0; passability byte0; ArmyCarry arg6=39, arg5=-1 |
| 2 | `0x37BB` | `0A 05 FF 31 00 0A 00` | `0A FF 31 00 0A 00` | opcode10 setBaseSoldier: explicit base49, requested value10, direct-update branch (+5=0) |
| 3 | `0x37C2` | `1A 07 01 09 04 01 02 01 10` | `1A 01 09 04 01 02 01 10` | opcode26 mapWrite: selector pair `(9,4)` forwarded to mapReWrite |
| 4 | `0x37CB` | `04 04 00 00 06 01` | `04 00 00 06 01` | opcode4 flagScript: EventFlag group0 / bit6 / operation1 (set) |
| 5 | `0x37D1` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 6 | `0x37D4` | `00 06 5B 5B 02 00 01 00` | `00 5B 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,91,0,0)` |

### Base mutation and chain effect

- Command0 explicitly selects BASE_DATA[49] because byte+1 is signed -1 and byte+2 is49; signed byte+3 writes base_type_index6 to BASE_DATA[49]+0x00. Numeric value6 is preserved; no player-facing type name is assigned.
- Command1 selects source BASE_DATA[39], source direction1, target BASE_DATA[49], target direction0 and passability value0. The native handler writes the neighbor references and matching +0x44 passability fields. Direction codes remain numeric.
- The baseChain handler inspects pre-existing source/target neighbor slots before adding the requested pair. If a valid reciprocal occupied link would be displaced it can call ArmyCarry; byte+7=-1 chooses the ArmyArrival branch and byte+3=39 is forwarded as the sixth ArmyCarry argument. With no matching active ARMY_DATA row, no army record is changed; link updates still proceed. No existing link or live army is assumed.
- Command2 explicitly selects BASE_DATA[49] and requests soldier value10 with byte+5=0, so it takes setBaseSoldier's direct-update path rather than AddSoldier. The final owner/neutral soldier slot and any Sally provisional-row adjustment depend on runtime owner and IsSallyBase state; the serialized request is10, not a proven live final total.

### Scenario-9 map-chip rewrite and one-shot appearance flag

Command3 begins with native marker `0x1A`, opcode26 in the paired Script::ScriptFunc dispatch table; opcode27 is the shared cursor-advance path. The mapWrite handler reads native string bytes +2/+3 and forwards them unchanged to `Game::mapReWrite(int,int)`. For Story cursor `Game+0xA7E0=9`, pair `(9,4)` selects the scenario9 rewrite record independently mapped in `MAP_EVENT_NOTES.md`: it is appended to the second OverrideMapChip vector at `Game+0xA3EC`, with source CGRect `(16,16,96,192)` and destination CGRect `(1696,672,96,192)`. This establishes native geometry/container ownership, not player-facing visual meaning. The handler reads only +2/+3; remaining bytes in this command are not additional mapWrite arguments.

Command4 sets EventFlag group0/bit6, the same group/bit required clear by event12's descriptor appearance condition. On the normal full body path this sets the event's one-shot appearance bit. Command5 waits20 EventCtrl update passes; command6 submits EventText tuple `(2,91,0,0)`. This is a numeric addEventText tuple/EventData fields0..3, not decoded dialogue or speaker identity.

## Event13 — seven-command type2 base-capture setup (paired native handler semantics)

### Exact parse boundary and descriptor gate

Event index13 is type2, descriptor section offset `0x37DC` / file offset `0x15F43`. Its complete 30-byte descriptor is:

```
10 02 13 1C 01 01 01 01 00 07 00 00 00 00 00 00
00 00 04 04 00 00 00 00 00 00 00 00 00 00
```

The signed BE16 nested-command count after the descriptor is `00 07` = 7. The nested wire stream is section-relative `[0x37FC,0x382B)` (file `[0x15F63,0x15F92)`), exactly ending at the event14 descriptor. It contains 40 native marker+payload bytes across 7 wire records (47 wire bytes). SHA-256 `cfd9a1005ecd515aadec8402d85f6cb3ba6a5a17861860578da58a8d795ae1d4`, matching the event directory row for event13. The next descriptor at `0x382B` is event14; count and end were re-derived from the original archive bytes.

The descriptor rectangle is `(x=19,y=28,width=1,height=1)`. `CheckBaseEvent` maps the third EventCheck argument, BASE_DATA index96, to:
- gridX = `3*(96 % 10)+1 = 19`;
- gridY = `3*trunc(96 / 10)+1 = 28`.

The one-cell rectangle therefore selects exactly BASE_DATA[96]. Descriptor +18..+20 is `04 04 00`: type2 selector4, with +19=4 wildcard for the fourth EventCheck argument. Appearance +6=1/+7=1 uses category1 ConditionCheck; BE16 bit index +8..+9 is7, group byte +10 is0 with expected state clear. Thus group0/bit7 must be clear when IsEventAppear evaluates the descriptor. Event13 command4 later sets that same bit, making the descriptor fail its next appearance check.

The matching native caller is `DamageCalculate`'s ordinary capture path: `EventCheck(2,4,baseIndex,attackerState)`, ARMv7 `0x2EB90`, ARMv6 `0x2FB3C`, here matching base index96. The call occurs after ItemDrop and before clearing BASE_DATA+0x1C / SetBaseUser; the Sally special branch can bypass this ordinary sequence. This is a static trigger mapping, not a live capture observation.

### Native command records

| Index | Section offset | Wire record | Native string | Native decode |
|---:|---:|---|---|---|
| 0 | `0x37FC` | `09 03 FF 61 06` | `09 FF 61 06` | opcode9 setBaseType: explicit BASE_DATA index97, set base_type_index to6 |
| 1 | `0x3801` | `0C 07 61 02 60 00 60 03 FF` | `0C 61 02 60 00 60 03 FF` | opcode12 baseChain: source base97 dir2 → target base96 dir3; passability byte0; ArmyCarry arg6=96, arg5=-1 |
| 2 | `0x380A` | `0A 05 FF 61 00 0A 00` | `0A FF 61 00 0A 00` | opcode10 setBaseSoldier: explicit base97, requested value10, direct-update branch (+5=0) |
| 3 | `0x3811` | `1A 07 01 07 09 02 01 01 00` | `1A 01 07 09 02 01 01 00` | opcode26 mapWrite: selector pair `(7,9)` forwarded to mapReWrite |
| 4 | `0x381A` | `04 04 00 00 07 01` | `04 00 00 07 01` | opcode4 flagScript: EventFlag group0 / bit7 / operation1 (set) |
| 5 | `0x3820` | `1C 01 0A` | `1C 0A` | opcode28 wait10 → 20 EventCtrl wait-update passes |
| 6 | `0x3823` | `00 06 5B 5B 02 00 01 00` | `00 5B 5B 02 00 01 00` | opcode0 messageScript → EventText tuple `(2,91,0,0)` |

### Base mutation and chain effect

- Command0 explicitly selects BASE_DATA[97] because byte+1 is signed -1 and byte+2 is97; signed byte+3 writes base_type_index6 to BASE_DATA[97]+0x00. Numeric value6 is preserved; no player-facing type name is assigned.
- Command1 selects source BASE_DATA[97], source direction2, target BASE_DATA[96], target direction3 and passability value0. The native handler writes the neighbor references and matching +0x44 passability fields. Direction codes remain numeric.
- The baseChain handler inspects pre-existing source/target neighbor slots before adding the requested pair. If a valid reciprocal occupied link would be displaced it can call ArmyCarry; byte+7=-1 chooses the ArmyArrival branch and byte+3=96 is forwarded as the sixth ArmyCarry argument. With no matching active ARMY_DATA row, no army record is changed; link updates still proceed. No existing link or live army is assumed.
- Command2 explicitly selects BASE_DATA[97] and requests soldier value10 with byte+5=0, so it takes setBaseSoldier's direct-update path rather than AddSoldier. The final owner/neutral soldier slot and any Sally provisional-row adjustment depend on runtime owner and IsSallyBase state; the serialized request is10, not a proven live final total.

### Scenario-9 map-chip rewrite and one-shot appearance flag

Command3 begins with native marker `0x1A`, opcode26 in the paired Script::ScriptFunc dispatch table; opcode27 is the shared cursor-advance path. The mapWrite handler reads native string bytes +2/+3 and forwards them unchanged to `Game::mapReWrite(int,int)`. For Story cursor `Game+0xA7E0=9`, pair `(7,9)` selects the scenario9 rewrite record independently mapped in `MAP_EVENT_NOTES.md`: it is appended to the second OverrideMapChip vector at `Game+0xA3EC`, with source CGRect `(240,16,256,96)` and destination CGRect `(1216,1472,256,96)`. This establishes native geometry/container ownership, not player-facing visual meaning. The handler reads only +2/+3; remaining bytes in this command are not additional mapWrite arguments.

Command4 sets EventFlag group0/bit7, the same group/bit required clear by event13's descriptor appearance condition. On the normal full body path this sets the event's one-shot appearance bit. Command5 waits20 EventCtrl wait-update passes; command6 submits EventText tuple `(2,91,0,0)`. This is a numeric addEventText tuple/EventData fields0..3, not decoded dialogue or speaker identity.

## Event14 — final 89-command type4 body structural checkpoint

### Exact parse boundary and caller descriptor

Event index14 is type4, descriptor section offset `0x382B` / file offset `0x15F92`. Its complete 30-byte descriptor is:

```
02 04 00 11 01 01 00 00 01 00 00 05 00 00 00 00
00 06 05 04 00 00 00 00 00 00 00 00 00 00
```

Descriptor +18..+20 is `05 04 00`: type4 selector5, with signed +19 value4 as the documented wildcard; +20 is not read by selector5. Event14 is therefore the previously mapped SetBaseUser owner-change candidate: the core `SetBaseUser(x,y,newOwner)` caller issues `EventCheck(4,5,newOwner,0)` only after a valid non-empty BASE_DATA row is found and its current owner differs from newOwner (paired ARMv7 call `0x2CF38`, ARMv6 `0x2DEB0`). The selector5 reader compares only signed descriptor byte +19 to the third EventCheck argument, with value4 accepting any newOwner. Descriptor +6=0 takes the immediate-success appearance branch. This is the static trigger gate; it does not assert a live ownership change.

The signed BE16 nested-command count after the descriptor is `00 59` = 89. The nested wire stream is section-relative `[0x384B,0x3AC4)` (file `[0x15FB2,0x1622B)`), exactly consuming the remainder of section10. It contains 544 native marker+payload bytes across 89 wire records (633 wire bytes). SHA-256 `442113fe858def4783c4f85470ea60ae9956f3d6f38e0e4df4f4d52c32dd04ec`, matching the event directory row. The parser ends at the exclusive section boundary; trailing bytes0.

### Native opcode census (structure only)

| Native marker/opcode | Count |
|---:|---:|
| 0 — messageScript | 8 |
| 4 — flagScript | 16 |
| 22 — toneScript | 16 |
| 37 — ifScript | 23 |
| 38 — gotoScript | 15 |
| 41 — shared cursor advance | 10 |
| 42 — ScriptFuncEnd | 1 |

This census does not yet assign the 23 category-0 predicates, the 15 goto targets, the eight EventText tuples or the sixteen EventFlag operations to player-facing story labels. Their command-index graph and operand meanings are the next bounded native body pass.

### Structural evidence boundary for event14

**Confirmed structural/native dispatch facts:** descriptor bytes and selector5 wildcard; paired SetBaseUser owner-change gate; count89; exact start/end and section-end consumption; 544 native bytes / 633 wire bytes; directory-matching SHA; opcode census above.

**Open:** all nested command operand semantics, condition-expression variables and comparisons, branch reachability, EventFlag bit/operation meanings, EventText resource resolution, tone timing/presentation, actual owner-change/newOwner values, queue/winner admission and live execution.

## Event14 — category-0 predicates and complete command graph

### Expression-variable decoding (paired native handler semantics)

The 23 opcode37 records divide into two native condition categories. Category0 uses the exact ConditionCheck expression layout:

- command-string +1 selects category0;
- +2..+3 is the absolute nested-command target;
- +4 is the first GetExpressionVariable type;
- +5..+6 is its signed BE16 argument;
- +7 is the comparison operator;
- +8 enables a second resolver only when exactly 1;
- +9 is the second resolver type and +10..+13 its signed BE32 argument when enabled; otherwise +10..+13 is an immediate signed BE32 operand.

All nine category0 records in event14 have +8=0, so they use the literal second operand; no second GetExpressionVariable lookup occurs.

The first resolver is GetExpressionVariable(type=1). Its native argument map is:
- argument0 → Game::getNeutralBaseCount();
- arguments1..4 → Game::getBaseCount(argument - 1), i.e. indices0..3.

The paired GetExpressionVariable entry points are ARMv7 0x70240 and ARMv6 0x71A78. The category0 comparison body was matched in both slices (ARMv7 0x734B8–0x73538; ARMv6 0x74CFC–0x74D80). It evaluates B op A, where A is the first resolved variable and B is the BE32 literal. Thus operator4 means literal <= variable (variable >= literal); operator5 means literal >= variable (variable <= literal). This operand order is significant.

| Command | Section offset | Native condition bytes after opcode | First resolver | Operator / literal | Equivalent predicate | True target |
|---:|---:|---|---|---|---|---:|
| 1 | 0x384D | 00 00 58 01 00 00 04 00 00 00 00 00 14 | neutral-base count | 4 / 20 | neutral-base count >= 20 | 88 |
| 5 | 0x386E | 00 00 07 01 00 03 04 00 00 00 00 00 23 | getBaseCount(2) | 4 / 35 | getBaseCount(2) >= 35 | 7 |
| 16 | 0x38BD | 00 00 12 01 00 02 04 00 00 00 00 00 23 | getBaseCount(1) | 4 / 35 | getBaseCount(1) >= 35 | 18 |
| 27 | 0x390C | 00 00 1D 01 00 04 04 00 00 00 00 00 23 | getBaseCount(3) | 4 / 35 | getBaseCount(3) >= 35 | 29 |
| 37 | 0x3953 | 00 00 27 01 00 01 04 00 00 00 00 00 14 | getBaseCount(0) | 4 / 20 | getBaseCount(0) >= 20 | 39 |
| 48 | 0x39A2 | 00 00 32 01 00 03 05 00 00 00 00 00 04 | getBaseCount(2) | 5 / 4 | getBaseCount(2) <= 4 | 50 |
| 59 | 0x39F1 | 00 00 3D 01 00 02 05 00 00 00 00 00 04 | getBaseCount(1) | 5 / 4 | getBaseCount(1) <= 4 | 61 |
| 70 | 0x3A40 | 00 00 48 01 00 04 05 00 00 00 00 00 04 | getBaseCount(3) | 5 / 4 | getBaseCount(3) <= 4 | 72 |
| 80 | 0x3A87 | 00 00 52 01 00 01 05 00 00 00 00 00 04 | getBaseCount(0) | 5 / 4 | getBaseCount(0) <= 4 | 82 |

At command1, neutral-base count >=20 branches directly to ScriptFuncEnd at command88. Otherwise the script continues to the per-index blocks. No player-facing meaning is assigned to the numeric counts.

### Category1 group0 gates

The other 14 opcode37 records are category1 and use the native EventFlag-backed ConditionCheck. Every one tests whether a selected group0 bit is set (expected state1); if true, it skips the corresponding candidate block.

| Command | Group / bit | True target | Candidate block protected |
|---:|---|---:|---|
| 3 | group0 / bit1 | 13 | high-count getBaseCount(2) block |
| 4 | group0 / bit8 | 13 | high-count getBaseCount(2) block |
| 14 | group0 / bit2 | 24 | high-count getBaseCount(1) block |
| 15 | group0 / bit9 | 24 | high-count getBaseCount(1) block |
| 25 | group0 / bit0 | 35 | high-count getBaseCount(3) block |
| 26 | group0 / bit10 | 35 | high-count getBaseCount(3) block |
| 36 | group0 / bit11 | 45 | high-count getBaseCount(0) block |
| 46 | group0 / bit1 | 56 | low-count getBaseCount(2) block |
| 47 | group0 / bit12 | 56 | low-count getBaseCount(2) block |
| 57 | group0 / bit2 | 67 | low-count getBaseCount(1) block |
| 58 | group0 / bit13 | 67 | low-count getBaseCount(1) block |
| 68 | group0 / bit0 | 78 | low-count getBaseCount(3) block |
| 69 | group0 / bit14 | 78 | low-count getBaseCount(3) block |
| 79 | group0 / bit15 | 87 | low-count getBaseCount(0) block |

### Eight candidate blocks and exact branch graph

The body is an ordered set of eight alternative message blocks following the initial neutral-base-count exit. A category1 flag being set skips that candidate. If the category0 threshold is false, the immediately following opcode38 goes to the next candidate. If the threshold is true, the block runs its tone/message/flag sequence and then jumps to command87.

| Block order | Entry | Flag bits that must be clear | Threshold | Success body | Failure / skip target |
|---|---:|---|---|---|---:|
| 1 | 3 | bits1 and8 | getBaseCount(2) >= 35 | 7–12 | 13 |
| 2 | 14 | bits2 and9 | getBaseCount(1) >= 35 | 18–23 | 24 |
| 3 | 25 | bits0 and10 | getBaseCount(3) >= 35 | 29–34 | 35 |
| 4 | 36 | bit11 | getBaseCount(0) >= 20 | 39–44 | 45 |
| 5 | 46 | bits1 and12 | getBaseCount(2) <= 4 | 50–55 | 56 |
| 6 | 57 | bits2 and13 | getBaseCount(1) <= 4 | 61–66 | 67 |
| 7 | 68 | bits0 and14 | getBaseCount(3) <= 4 | 72–77 | 78 |
| 8 | 79 | bit15 | getBaseCount(0) <= 4 | 82–86 | 87 |

The 15 opcode38 targets are exact:
- command6 → 13
- 12 → 87
- 17 → 24
- 23 → 87
- 28 → 35
- 34 → 87
- 38 → 45
- 44 → 87
- 49 → 56
- 55 → 87
- 60 → 67
- 66 → 87
- 71 → 78
- 77 → 87
- 81 → 87

The successful high/low message bodies set one group0 marker bit and clear its counterpart:
- getBaseCount(2) high: set bit8, clear bit12; low: clear bit8, set bit12;
- getBaseCount(1) high: set bit9, clear bit13; low: clear bit9, set bit13;
- getBaseCount(3) high: set bit10, clear bit14; low: clear bit10, set bit14;
- getBaseCount(0) high: set bit11, clear bit15; low: clear bit11, set bit15.

These bits remain numeric Script EventFlags. This audit does not name their story meaning, profile persistence or faction semantics. All 16 opcode4 operations here are group0 mutations. The EventFlag-specific SaveData::Skip common tail applies to group2 non-check operations, not to these group0 writes.

Every successful candidate's final goto targets command87, which is opcode41/shared advance; command88 is opcode42/ScriptFuncEnd. If no candidate succeeds, the sequential path also reaches the final ScriptFuncEnd. Thus at most one of the eight EventText blocks executes in one Script-function run. This is static branch reachability, not a claim about live base counts or flag states.

### Tone and EventText payloads

All 16 opcode22 records alternate direction1 tone fade-in and direction0 tone fade-out. Every command uses duration6, RGB(0,0,0), alpha0x80 and wait flag1. The native ToneFunc advances the six-step operation on EventCtrl update passes; do not convert this to milliseconds or rendered frames.

The eight opcode0 EventText/addEventText tuples (native EventData fields0..3) are:

| Command | Tuple |
|---:|---|
| 8 | (0,125,4,25) |
| 19 | (0,135,3,35) |
| 30 | (0,130,5,30) |
| 40 | (0,105,1,0) |
| 51 | (0,126,4,24) |
| 62 | (0,136,3,34) |
| 73 | (0,131,5,29) |
| 83 | (0,107,1,2) |

The tuples are numeric resource arguments. They do not identify localized strings, speakers, portraits or player-facing labels.

### Complete command-index inventory

All 89 native commands have been accounted for by the following disjoint groups:

| Native kind | Command indices | Count |
|---|---|---:|
| Category0 opcode37 | 1, 5, 16, 27, 37, 48, 59, 70, 80 | 9 |
| Category1 opcode37 | 3, 4, 14, 15, 25, 26, 36, 46, 47, 57, 58, 68, 69, 79 | 14 |
| opcode38 gotoScript | 6, 12, 17, 23, 28, 34, 38, 44, 49, 55, 60, 66, 71, 77, 81 | 15 |
| opcode22 toneScript | 7, 9, 18, 20, 29, 31, 39, 41, 50, 52, 61, 63, 72, 74, 82, 84 | 16 |
| opcode0 messageScript | 8, 19, 30, 40, 51, 62, 73, 83 | 8 |
| opcode4 flagScript | 10, 11, 21, 22, 32, 33, 42, 43, 53, 54, 64, 65, 75, 76, 85, 86 | 16 |
| opcode41 shared advance | 0, 2, 13, 24, 35, 45, 56, 67, 78, 87 | 10 |
| opcode42 ScriptFuncEnd | 88 | 1 |

### Descriptor/caller remains separate from the body

The outer event is type4 / selector5. SetBaseUser reaches EventCheck(4,5,newOwner,0) only for a valid non-empty BASE_DATA row whose current owner differs from newOwner (ARMv7 call 0x2CF38, ARMv6 0x2DEB0). Selector5 reads signed descriptor +19 and treats4 as wildcard. The nested category0/category1 checks above are a separate Script body decision tree; they do not replace or relax the external owner-change guard. EventCheck still requires no existing winner and successful Script reservation/queue admission.

### Evidence boundary for event14 semantics

**Confirmed static semantics:** all nine category0 predicates and their GetExpressionVariable sources; the B op A comparison order and thresholds; all14 category1 EventFlag gates; 15 goto targets; eight ordered candidate blocks and their skip/success edges; all16 group0 flag writes; all16 tone commands; eight EventText tuples; exact terminal command path.

**Open:** live neutral/per-state base counts and group0 flag values; which candidate block, if any, runs; actual owner-change/newOwner values; hasWinner and queue admission; final localized strings and visual assets; live event execution and section9 reachability.

### Evidence boundary for event13

**Confirmed static semantics:** all seven wire/native records, exact stream bounds/hash and event14 boundary; type2 rectangle/index96 mapping; group0/bit7-clear appearance gate and later bit7 set; base_type_index6 write to base97; directed neighbor link base97 direction2 ↔ base96 direction3 with passability0; conditional ArmyCarry/ArmyArrival side effect; direct soldier-value10 command; marker0x1A/opcode26 scenario9 mapWrite pair(7,9) and its OverrideMapChip geometry; wait20 and EventText tuple.

**Open:** whether the normal capture branch reaches EventCheck for the actual base96 owner/attacker values; existing reciprocal links and active armies; actual owner/Sally-base arithmetic and final soldier value on base97; localized text and visual meaning; live execution and section9 reachability.

### Evidence boundary for event12

**Confirmed static semantics:** all seven wire/native records, exact stream bounds/hash and event13 boundary; type2 rectangle/index36 mapping; group0/bit6-clear appearance gate and later bit6 set; base_type_index6 write to base49; directed neighbor link base39 direction1 ↔ base49 direction0 with passability0; conditional ArmyCarry/ArmyArrival side effect; direct soldier-value10 command; marker0x1A/opcode26 scenario9 mapWrite pair(9,4) and its OverrideMapChip geometry; wait20 and EventText tuple.

**Open:** whether the normal capture branch reaches EventCheck for the actual base36 owner/attacker values; existing reciprocal links and active armies; actual owner/Sally-base arithmetic and final soldier value on base49; localized text and visual meaning; live execution and section9 reachability.

### Evidence boundary for event11

**Confirmed static semantics:** all seven wire/native records, exact stream bounds/hash and event12 boundary; type2 rectangle/index45 mapping; group0/bit5-clear appearance gate and later bit5 set; base_type_index6 write to base20; directed neighbor link base10 direction1 ↔ base20 direction0 with passability0; conditional ArmyCarry/ArmyArrival side effect; direct soldier-value10 command; marker0x1A/opcode26 scenario9 mapWrite pair(0,2) and its OverrideMapChip geometry; wait20 and EventText tuple.

**Open:** whether the normal capture branch reaches EventCheck for the actual base45 owner/attacker values; existing reciprocal links and active armies; actual owner/Sally-base arithmetic and final soldier value on base20; localized text and visual meaning; live execution and section9 reachability.

### Evidence boundary for event10

**Confirmed static semantics:** all seven wire/native records, exact stream bounds/hash and event11 boundary; type2 rectangle/index71 mapping; group0/bit4-clear appearance gate and later bit4 set; base_type_index6 write to base90; directed neighbor link base90 direction0 ↔ base71 direction2 with passability0; conditional ArmyCarry/ArmyArrival side effect; direct soldier-value10 command; marker0x1A/opcode26 scenario9 mapWrite pair(0,9) and its OverrideMapChip geometry; wait20 and EventText tuple.

**Open:** whether the normal capture branch reaches EventCheck for the actual base71 owner/attacker values; existing reciprocal links and active armies; actual owner/Sally-base arithmetic and final soldier value at base90; localized text and visual meaning; live execution and section9 reachability.

### Evidence boundary for event9

**Confirmed static semantics:** all12 wire/native records, exact stream bounds/hash; type2 rectangle/index64 mapping; group0/bit3-clear appearance gate and later bit3 set; base_type_index0 writes to bases71/96; three directed neighbor/passability link pairs; conditional ArmyCarry/ArmyArrival path arguments; direct five-soldier update commands; marker0x1A opcode26 mapWrite dispatch and both scenario9 OverrideMapChip key/rectangle records; final wait and EventText tuple.

**Open:** whether the normal capture branch reaches EventCheck for the actual base64 owner/attacker values; reciprocal old links and active armies that may trigger ArmyCarry; actual owner/Sally-base arithmetic and final soldier values on bases71/96; localized message/visual interpretation; event execution and section9 reachability.

### Evidence boundary for event8

**Confirmed static semantics:** all four wire/native records, exact stream bounds/hash; wait, EventText tuple, gate0 BGM no-op and opcode40 numeric result1 behavior; type4 selector4 SetGameEnd/state0 caller.

**Open:** actual state0 entered/ruin/GetSoldier gates, winner/queue availability, localization and runtime presentation, result1's player-facing meaning, actual execution and section9 reachability.

### Evidence boundary for event7

**Confirmed static semantics:** all89 wire/native records, exact stream bounds/hash; the seven-command state3 preamble; required group0 bits1/2; exact shared-suffix differences including unread BGM byte; EventText tuple; selector4 SetGameEnd/state3 callsites; and inherited suffix semantics.

**Open:** runtime group0/group2 flags; actual state3 entered/ruin/GetSoldier gates, winner/queue availability; chronological execution of the state1/2/3 trigger records; whether bit39 is set before this event; residual Script+0x75C at index82; live skip input, localized messages/assets, actual execution and section9 reachability.

### Evidence boundary for event6

**Confirmed static semantics:** all89 wire/native records and exact stream bounds/hash; first-seven command preamble and its group0 bit0/bit2 branch graph; byte-for-byte equality of records7–88 with event5; added EventText tuple; selector4 SetGameEnd/state2 caller; and the inherited suffix command semantics including event5's unresolved opcode18 wait.

**Open:** runtime group0 bit0/bit1/bit2 values; actual SetGameEnd entered/ruin/GetSoldier gates, winner and queue availability; whether event5 ran and whether it set group0/bit2 or group2/bit39; actual residual Script+0x75C at suffix index82; live skip input, localized text/assets, actual execution and section9 reachability.

### Evidence boundary for event5

**Confirmed static semantics:** all89 wire/native records, exact stream boundaries/hash, branch graph, all24 EventText tuples, wait/fade/flash/tone/audio operands, opcode2 final-Story/sole-survivor check and double advance, group2 bit39 set/save, numeric game-end selector0.

**Open:** final localized text/name resources and actual visual/audio assets, runtime group0/group2 flags, state1 soldier/ruin/entered gates, winner/queue availability, previous event0/type0 and event1/type1 effects on Script+0x75C before command82, live execution of the selector13 state18 path, actual player skip input, and player-facing meaning of Game+0xA850 value0. Stock section9 reachability remains blocked.

### Evidence boundary for event4

**Confirmed static semantics:** all12 wire records and exact stream/hash, category1 group2-bit38 branch, skip target11, wait/tone behavior, EventText tuples, group2 bit set/save and ScriptFuncEnd.

**Open:** final localized text/name resolution, actual SetBattle owner/isBattled values, winner/queue availability, whether skip is requested, live execution; event5 has its separate 89-command trace, while event6 and later remain undecoded.

### Evidence boundary for event3

**Confirmed static semantics:** all12 wire records, exact stream bounds/hash, opcode mapping, category1 EventFlag condition, branch target2, skip target11, waits/tone behavior, EventText tuples, group2 bit37 set/save, and ScriptFuncEnd.

**Open:** final localized text/name resolution, actual owner pair and isBattled result, queue/winner values, whether skip is requested in a live session, actual runtime execution, and any player-facing meaning. Event4 and event5 have separate independent body traces; event6 and later remain undecoded.

### Evidence boundary for event2

**Confirmed static semantics:** all16 wire records and exact stream bounds/hash; opcode dispatch to ifScript, skipGoto, wait, tone, message, flag and ScriptFuncEnd; condition/group/bit/targets; wait and tone update-count behavior; EventText argument tuples; same-bit set/save effect; relationship between the SetBattle descriptor route and the nested condition.

**Open:** final localized text, resource/name-ID resolution for the four EventText tuples, visible timing on a live GameScene, actual owner/isBattled/winner/queue values, whether skip is requested by a player in a real session, and live execution. Events3/4 and the other event bodies remain independent and undecoded.

## Evidence boundary

**Confirmed**
- Original archive/map.dat identities, version1/13-section header, section10 bounds/hash, dimensions30×30, mode1/control0x0D, all13 prefix records, complete 256-cell chained cursor path, event count15, all descriptor offsets/types/counts/raw +18..+20 values, nested native-command hashes and exact consumption to section end.
- All 15 nested command vectors parse to exclusive offset `0x3AC4`; trailing bytes0.

**Open**
- **Open:** whether the supplied stock section9 can reach its Result/next-stage caller; actual runtime gate values and a live transition into section10.
- **Open:** actual runtime values/gates for the now-matched section10 callers (owner pairs, isBattled, entered/ruin flags, GetSoldier, group0 event flags, hasWinner and queue availability) and a live transition through the blocked section9.
- **Open:** actual contents of the NSUserDefaults key `direct_flag.dat` on a real device/session, current group0/bit15 and group2/bit35 values, and whether/when Script::skip consumes target140; event0 live BASE_DATA/STATE_DATA contents, ending/BGM gates; event14 live count/flag/owner gates and queue admission; all15 localized EventText resources and presentation; runtime base ownership/Sally/link/army values; later event streams that may mutate group2 bit35 or Script+0x75C; YAS/flash/fade/BGM/SE runtime presentation; live execution and section9 reachability.

## Next bounded native action

The section10 group2/bit35 and user-skip call-path census is completed and saved in `docs/SECTION10_BIT35_SKIP_PATH_AUDIT_NOTES.md`. The bounded archive scan found no extra bit35 writer/check among the 66 sections whose native-format records parse to exact section end; the twelve mode3 sections6–9 remain excluded. Paired ARMv6/ARMv7 callsite evidence found only the touch-request → Game::updateDialog → Game::skip → Script::skip consumer path. Current device preference contents, live skip timing and section9 stock reachability remain Open.

Continue the selected diagnostic/counterfactual section7 startup trace: event0/type0 (6 commands) and event1/type1 (64 commands). Keep the mode3/control07 stock stall and absence of a loader bypass explicit; do not claim these diagnostic records execute in the original game.
