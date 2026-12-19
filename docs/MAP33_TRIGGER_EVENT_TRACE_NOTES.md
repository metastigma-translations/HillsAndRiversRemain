# Map 33 triggered-event native trace

Source: original universal executable (ARMv6 + ARMv7) and original `freemap.dat`.

Original `freemap.dat`:
- SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`
- Size: 329,995 bytes
- Map ID 33 is section 34, byte range `[0x438F2,0x45550)`, size `0x1C5E`.

This note keeps numeric event types/selectors/flags numeric. It does not import Map32's startup flags or event-script conclusions.

## 1. Confirmed section and event directory

- Mode 0, control byte `0x0C), at section offset `0x0C7F`; 12 prefix entries.
- All 256 chained signed-BE16 cursor reads finish at event-count offset `0x1866`; the count is 5.
- All five event records parse to section end `0x1C5E`; trailing bytes: 0.

| Event | Descriptor section offset / file offset | Type | Raw 30-byte descriptor | +6 | +18 | +19 s8 | +20 s8 | Nested count |
|---:|---|---:|---|---:|---:|---:|---:|---:|
| 0 | `0x1867 / 0x45159` | 0 | `00000a050101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 6 |
| 1 | `0x18B0 / 0x451A2` | 1 | `01010b050101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 36 |
| 2 | `0x1992 / 0x45284` | 4 | `02040a060101000000000000000000000000040000000000000000000000` | 0 | 4 | 0 | 0 | 7 |
| 3 | `0x19E0 / 0x452D2` | 4 | `03040b060101000000000000000000000000040100000000000000000000` | 0 | 4 | 1 | 0 | 45 |
| 4 | `0x1AE9 / 0x453DB` | 4 | `04040a070101000001000005000000000006050400000000000000000000` | 0 | 5 | 4 | 0 | 51 |

The three type-4 descriptors pass their appearance gate unconditionally (+6=0). Their native selector routes are:
- Events 2 and 3: selector4. `Scene::Game::SetGameEnd()` calls `EventCheck(4,4,state,0)` for states0..3. Selector4 compares signed descriptor byte +19 exactly with the third argument. Thus event2 (+19=0) is the state0 candidate and event3 (+19=1) is the state1 candidate. The paired SetGameEnd call sites are in `MAP32_TRIGGER_EVENT_TRACE_NOTES.md` §2.3 and use the same common native caller in both slices. Argument4 is the `GetSoldier(state)` result, which is zero at the gate.
- Event4: selector5. Selector5 reads signed byte +19 only; value4 is wildcard and +20 is not read. The confirmed old-owner-different branch in `Scene::Game::SetBaseUser` calls `EventCheck(4,5,newOwner,0)` (V7 entry/compare/call `0x2CE2C/0x2CF10/0x2CF38`; V6 `0x2DDA4/0x2DE88/0x2DEB0`). Event4 therefore matches this native trigger when ownership changes, subject to normal EventCheck queue/winner handling.

The type-0/type-1 startup pair is deliberately not interpreted here. EventDataInit's general type-0/type-1 scheduling is documented in `MAP_EVENT_NOTES.md`, but Map33-specific startup payloads and follow-on order still require their own caller/consumer trace.

## 2. Event2 — seven-command selector4/state0 script

Descriptor: section `0x1992`, file `0x45284`. Nested strings begin at section `0x19B2`, file `0x452A4`; the 46-byte raw stream ends at section `0x19E0`, immediately before event3. Raw-record SHA-256:
`0a80ea3bc0d37b2023d01de7bdfbd2e67e27fc00de8cdcaa444b46b1f36f6a89`.

| Index | Section/file offset | Raw command | Confirmed native action |
|---:|---|---|---|
| 0 | `0x19B2 / 0x452A4` | `16 01 08 00 00 00 80 01` | Opcode22 tone: enable overlay, duration 8 EventCtrl update passes, RGBA=(0,0,0,128), wait requested. |
| 1 | `0x19BB / 0x452AD` | `00 1E A9 00 1A 01 05` | Opcode0 EventText tuple `(0,30,5,26)`. |
| 2 | `0x19C3 / 0x452B5` | `16 00 08 00 00 00 80 01` | Opcode22 tone fade/disable path, duration 8 update passes, wait requested. |
| 3 | `0x19CC / 0x452BE` | `1C 0A` | Opcode28 wait: 10×2 = 20 EventCtrl wait-update passes. |
| 4 | `0x19CF / 0x452C1` | `00 01 5B 02 00 01 00` | Opcode0 EventText tuple `(2,1,0,0)`. |
| 5 | `0x19D7 / 0x452C9` | `1E 00 01 00 1E` | Opcode30 bgmFadeScript: gate byte +1 is 0, so it returns without changing BGM; later bytes are ignored. |
| 6 | `0x19DD / 0x452CF` | `28 01` | Opcode40 gameEndScript stores signed result selector 1 at Game+0xA850, clears ScriptStack and exits ScriptFunc immediately. |

Confirmed command end: opcode40 at index6 exits the current ScriptFunc call; it does not fall through to any following event command. Numeric result1 and the EventText tuples are not assigned localized/game-facing names here.

## 3. Event3 — 45-command selector4/state1 script

Descriptor: section `0x19E0`, file `0x452D2`. Commands start at section `0x1A00`, file `0x452F2`; stream length 233 bytes and SHA-256:
`9b5d6650feb6b8af8dd41f77ff017a8c6729dfc8759e8db0dc0f4d432a728355`.
The parser reaches section offset `0x1AE9`, exactly the next descriptor.

### 3.1 Confirmed control gate

- Index0: `1C 0A` — 20 EventCtrl wait-update passes.
- Index1: `00 00 5B 02 00 01 00` — EventText tuple `(2,0,0,0)`.
- Index2: `1E 00 01 00 1E` — opcode30 gate +1=0; no BGM change.
- Index3: `25 01 00 05 00 35 02` — opcode37 ifScript, category1, encoded target5. Category1 operands are bit index `0x0035=53`, selector byte `0x02`: EventFlag group2 bit53 is compared with expected state clear (high bit is zero).
- Index4: `23 01 00 2B` — opcode35 skipGoto configures skip target43; it is reached only when the preceding bit53-clear condition is false (bit53 is set). The command configures a skip target but does not execute the skip by itself.
- Index5: `1F 02` — opcode31 bgmPlay track selector2.
- Index6: `1C 0A` — 20 EventCtrl wait-update passes.
- Index7: `20 18` — opcode32 SE selector24, which maps to Manager SoundEffect index17.
- Index8: `15 FF FF 00 02 80` — opcode21 flash; stored RGB=(127,127,0), alpha128, countdown 8 EventCtrl passes.
- Index9: `1C 0A` — 20 wait-update passes.
- Index10: `20 0E` — opcode32 SE selector14, maps to SoundEffect index10.
- Index11: `15 CB 00 00 02 80` — opcode21 flash; RGB=(101,0,0), alpha128, countdown 8 EventCtrl passes.
- Index12: `1C 0A` — 20 wait-update passes.

The event3 branch gate is therefore a repeat-sensitive skip configuration: when group2 bit53 is clear, the condition jumps directly to index5 and bypasses the skip-target setup at index4; when the bit is set, execution falls through index4 and configures target43. The later script itself sets group2 bit53 at index42. This is an observed state-dependent pattern; the player-facing intent of bit53 is not named.

### 3.2 Remaining command sequence, structurally decoded

After index12, the remaining records are:

| Index range | Confirmed records |
|---|---|
| 13, 15, 17, 19, 21, 23, 25, 27, 29, 31 | Ten opcode0 EventText records with numeric tuples `(0,126,5,26)`, `(1,127,6,31)`, `(1,128,7,34)`, `(0,129,5,26)`, `(0,130,6,29)`, `(1,131,7,34)`, `(0,132,5,26)`, `(0,133,6,30)`, `(1,134,7,34)`, `(0,135,6,29)`. |
| 14, 16, 18, 20, 22, 24, 26, 28, 30 | Opcode28 waits with arguments 5 or 10; each argument becomes 10 or 20 EventCtrl wait-update passes. |
| 32 | Opcode28 wait10 (20 update passes). |
| 33 | Opcode20 fade: direction0, style0, black RGB, duration15×2=30 FadeFunc update passes. |
| 34 | Opcode28 wait10 (20 update passes). |
| 35 | Opcode20 fade: direction1, style0, black RGB, duration30 FadeFunc update passes. |
| 36 | Opcode28 wait10 (20 update passes). |
| 37 | EventText tuple `(0,136,6,29)`. |
| 38 | Opcode28 wait10 (20 update passes). |
| 39 | EventText tuple `(1,137,7,34)`. |
| 40 | Opcode28 wait5 (10 update passes). |
| 41 | Opcode30 bgmFadeScript gate +1=0; no BGM change. |
| 42 | Opcode4 EventFlag(group2, bit53, set). |
| 43 | Opcode40 gameEndScript result selector0; clears ScriptStack and exits the current ScriptFunc call. |
| 44 | Opcode42 ScriptFuncEnd is present in the raw list but is not reached after opcode40 exits. |

**Confirmed:** all 45 command records parse. In the actual linear stream, the only conditional branch before index13 is the bit53 test described above; its target5 stays within the parsed stream. Opcode40 at index43 terminates ScriptFunc before index44.

**Open:** precise timing/presentation of tones/flashes/fades in a live frame loop; localized EventText text; semantic label of result0 and group2 bit53; whether a player actually requests skip43 after it is configured.

## 4. Event4 — complete 51-command selector5 script

Descriptor: section `0x1AE9`, file `0x453DB`; selector5, signed +19=4 wildcard, +20=0. Command stream starts at section `0x1B09`, file `0x453FB`; 341 bytes; SHA-256:
`21b670a8997bd18ee1b5633d67262c5177d39f46fd4aff4b3931cfd427d79311`.
It is not the Map32 event4 stream (SHA-256 `4965cdd078d23a1c34bc3c2f06970a7db4bea9255cd0edfc660614e871701326`).

### 4.1 Complete control-flow graph

Opcode37 ifScript stores target-1 on a true condition; ScriptFunc's common cursor increment then resumes at the encoded target. Opcode38 gotoScript follows the same target-1/common-increment convention. Category-1 conditions use the documented (BE16 bit index, selector byte) format; byte 0x80 means group0, expected set. Every category-1 predicate below uses a valid group0 bit.

1. Command1: GetExpressionVariable(type1,arg0), neutral-base count, with operator4 evaluating literal17 <= count (count >=17). True → command50, opcode42 ScriptFuncEnd. False → command2.
2. Command3: group0 bit13 expected set. True → command13. False → command4.
3. Command4: group0 bit14 expected set. True → command13. False → command5.
4. Command5: GetExpressionVariable(type1,arg1), state0 base count, with operator4 evaluating 27 <= count (count >=27). True → command7. False → command6 then goto13.
5. Command16: group0 bit10 expected set. True → command26. False → command17.
6. Command17: group0 bit17 expected set. True → command26. False → command18.
7. Command18: GetExpressionVariable(type1,arg2), state1 base count, with operator4 evaluating 20 <= count (count >=20). True → command20. False → command19 then goto26.
8. Command27: group0 bit7 expected set. True → command37. False → command28.
9. Command28: group0 bit21 expected set. True → command37. False → command29.
10. Command29: GetExpressionVariable(type1,arg1), state0 base count, with operator5 evaluating 4 >= count (count <=4). True → command31. False → command30 then goto37.
11. Command40: group0 bit10 expected set. True → command49. False → command41.
12. Command41: group0 bit24 expected set. True → command49. False → command42.
13. Command42: GetExpressionVariable(type1,arg2), state1 base count, with operator5 evaluating 4 >= count (count <=4). True → command44. False → command43 then goto49.

All category-0 thresholds and variable arguments were decoded from command bytes. GetExpressionVariable type1 arg0 is neutral-base count, arg1 is base count for state0, and arg2 is base count for state1.

### 4.2 Branch bodies and mutations

| Branch body | Commands | Confirmed effects before convergence |
|---|---:|---|
| A | 7–12 | Tone-in (6 EventCtrl passes), EventText (0,65,5,25), tone-out, set group0 bit14, clear group0 bit21, goto49. |
| B | 20–25 | Tone-in, EventText (0,66,6,30), tone-out, set group0 bit17, clear group0 bit24, goto49. |
| C | 31–36 | Tone-in, EventText (0,79,5,26), tone-out, clear group0 bit14, set group0 bit21, goto49. |
| D | 44–49 | Tone-in, EventText (1,80,6,31), tone-out, clear group0 bit16, set group0 bit24, then shared opcode41 advance. |
| E | 37–43 | Three opcode41 advances; test group0 bit10, then bit24, then literal4 >= state1 base count (operator5, count <=4). If all three checks fail, goto49 without the D-body mutations. |

All four tone-in/out pairs use toneScript direction1/direction0, duration6 and alpha128; the native tone update runs for six EventCtrl passes on each effect. EventText tuples retain the numeric four-field ordering from messageScript. No localized names are inferred.

### 4.3 Full raw command index / offset / bytes

| Index | Section offset | File offset | Raw command string |
|---:|---:|---:|---|
| 0 | 0x1B09 | 0x453FB | 29 |
| 1 | 0x1B0B | 0x453FD | 25 00 00 32 01 00 00 04 00 00 00 00 11 |
| 2 | 0x1B1A | 0x4540C | 29 |
| 3 | 0x1B1C | 0x4540E | 25 01 00 0D 00 07 80 |
| 4 | 0x1B24 | 0x45416 | 25 01 00 0D 00 0E 80 |
| 5 | 0x1B2C | 0x4541E | 25 00 00 07 01 00 01 04 00 00 00 00 1B |
| 6 | 0x1B3B | 0x4542D | 26 00 0D |
| 7 | 0x1B3F | 0x45431 | 16 01 06 00 00 00 80 01 |
| 8 | 0x1B48 | 0x4543A | 00 41 A9 00 19 01 05 |
| 9 | 0x1B50 | 0x45442 | 16 00 06 00 00 00 80 01 |
| 10 | 0x1B59 | 0x4544B | 04 00 00 0E 01 |
| 11 | 0x1B5F | 0x45451 | 04 00 00 15 00 |
| 12 | 0x1B65 | 0x45457 | 26 00 31 |
| 13 | 0x1B69 | 0x4545B | 29 |
| 14 | 0x1B6B | 0x4545D | 29 |
| 15 | 0x1B6D | 0x4545F | 29 |
| 16 | 0x1B6F | 0x45461 | 25 01 00 1A 00 0A 80 |
| 17 | 0x1B77 | 0x45469 | 25 01 00 1A 00 11 80 |
| 18 | 0x1B7F | 0x45471 | 25 00 00 14 01 00 02 04 00 00 00 00 14 |
| 19 | 0x1B8E | 0x45480 | 26 00 1A |
| 20 | 0x1B92 | 0x45484 | 16 01 06 00 00 00 80 01 |
| 21 | 0x1B9B | 0x4548D | 00 42 A9 00 1E 01 06 |
| 22 | 0x1BA3 | 0x45495 | 16 00 06 00 00 00 80 01 |
| 23 | 0x1BAC | 0x4549E | 04 00 00 11 01 |
| 24 | 0x1BB2 | 0x454A4 | 04 00 00 18 00 |
| 25 | 0x1BB8 | 0x454AA | 26 00 31 |
| 26 | 0x1BBC | 0x454AE | 29 |
| 27 | 0x1BBE | 0x454B0 | 25 01 00 25 00 07 80 |
| 28 | 0x1BC6 | 0x454B8 | 25 01 00 25 00 15 80 |
| 29 | 0x1BCE | 0x454C0 | 25 00 00 1F 01 00 01 05 00 00 00 00 04 |
| 30 | 0x1BDD | 0x454CF | 26 00 25 |
| 31 | 0x1BE1 | 0x454D3 | 16 01 06 00 00 00 80 01 |
| 32 | 0x1BEA | 0x454DC | 00 4F A9 00 1A 01 05 |
| 33 | 0x1BF2 | 0x454E4 | 16 00 06 00 00 00 80 01 |
| 34 | 0x1BFB | 0x454ED | 04 00 00 0E 00 |
| 35 | 0x1C01 | 0x454F3 | 04 00 00 15 01 |
| 36 | 0x1C07 | 0x454F9 | 26 00 31 |
| 37 | 0x1C0B | 0x454FD | 29 |
| 38 | 0x1C0D | 0x454FF | 29 |
| 39 | 0x1C0F | 0x45501 | 29 |
| 40 | 0x1C11 | 0x45503 | 25 01 00 31 00 0A 80 |
| 41 | 0x1C19 | 0x4550B | 25 01 00 31 00 18 80 |
| 42 | 0x1C21 | 0x45513 | 25 00 00 2C 01 00 02 05 00 00 00 00 04 |
| 43 | 0x1C30 | 0x45522 | 26 00 31 |
| 44 | 0x1C34 | 0x45526 | 16 01 06 00 00 00 80 01 |
| 45 | 0x1C3D | 0x4552F | 00 50 A9 00 1F 01 06 |
| 46 | 0x1C45 | 0x45537 | 16 00 06 00 00 00 80 01 |
| 47 | 0x1C4E | 0x45540 | 04 00 00 10 00 |
| 48 | 0x1C54 | 0x45546 | 04 00 00 18 01 |
| 49 | 0x1C5A | 0x4554C | 29 |
| 50 | 0x1C5C | 0x4554E | 2A |

### 4.4 Confirmed / inferred / open

**Confirmed**
- Every one of the 51 command records parses and is included in the raw stream hash above.
- The command graph is forward-only and acyclic; all branch targets and goto destinations are the indices listed in §4.1.
- If 17 <= neutral-base count (operator4, count >=17), the script ends at command50. Otherwise its subsequent path is selected by group0 bits13/14, bit10/bit17, bit7/bit21, and base-count thresholds for states0/1.
- All non-short-circuit paths converge at command49→50 or branch directly to command50. It does not contain Map32's category13 infinite loop.
- Event4 command bodies mutate only the listed group0 bits; no command sets the Map33 group2 bit53 used by event3.

**Inferred**
- The numeric group0 flags gate and re-arm several mutually exclusive presentation branches; their player-facing names and design meaning remain unknown.

**Open**
- Actual state/base counts and group0 values at the moment event4 is selected; therefore which presentation branch executes in a live playthrough.
- The localized content and exact visual meaning of the four EventText tuples, tone effects and numeric result fields.
- Whether any external scene consumer changes/overrides the selected game state after the current event ends.

## 5. Map33 startup pair — type0 immediate and type1 deferred

### 5.1 Native scheduling and actual order

Map33 is Free Map ID33 / freemap.dat section34. Its event0 record has type byte +1=0 and event1 has +1=1; both have appearance byte +6=0, so IsEventAppear takes its unconditional-success branch.

EventDataInit runs while LoadMapEvent initializes the event list:
- Event0/type0 calls ReserveScript(0) immediately. It is the first entry submitted to the Script event queue.
- Event1/type1 stores index1 in the separate single word Script+0x118; it is not queued or executed at that moment.

Map ID33 belongs to the confirmed Free Map IDs29–34 path. Game::updateMapView later calls RunStartScript before the toStartAnimation/start-YAS route (ARMv7 call site 0x17288; ARMv6 0x17E38). RunStartScript reads Script+0x118, calls ReserveScript(1), clears +0x118 to -1, sets Script+0xB48=1, and returns; it does not dispatch the nested commands inline. Because event0 was already reserved during EventDataInit, event1 is appended behind event0.

GameScene invokes Script::EventCtrl before its process-handler switch (except the process-8 early path). While Script::isRun() is true, the ordinary process transition is gated. Therefore Map33's queue order is event0 then event1; both startup scripts drain before the subsequent toStartAnimation/YAS path for this map family. The later RunStartScript call inside toStartAnimation sees +0x118 already -1 and does not enqueue event1 again. The generic paired scheduling and GameScene ordering are documented in GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md under “Confirmed: actual Free Map type-0/type-1 ordering for map IDs 29–36”.

### 5.2 Event0 — six-command immediate script

Descriptor: section 0x1867 / file 0x45159; raw descriptor `00000a050101000000000000000000000000000000000000000000000000`; nested count6; first command section 0x1887 / file 0x45179.

| Index | Section/file offset | Raw command | Native decode |
|---:|---|---|---|
| 0 | 0x1887 / 0x45179 | 25 01 00 02 00 34 02 | Opcode37 ifScript category1, target2; condition EventFlag(group2, bit52, check) expected clear. |
| 1 | 0x188F / 0x45181 | 23 01 00 05 | Opcode35 skipGoto configures skip target5; reached only when bit52 is set. |
| 2 | 0x1894 / 0x45186 | 1F 02 | Opcode31 bgmPlayScript track selector2. |
| 3 | 0x1897 / 0x45189 | 02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00 | Opcode2 sentenceScript; handler does not read the payload. |
| 4 | 0x18AB / 0x4519D | 1C 0F | Opcode28 waitScript(15), if reached. |
| 5 | 0x18AE / 0x451A0 | 2A | Opcode42 ScriptFuncEnd. |

The ifScript operands encode bit index0x0034=52 and selector byte0x02: group2, expected state clear. When bit52 is clear, the true branch resumes at command2 and bypasses command1. When bit52 is set, execution falls through command1 and configures Script+0x11C target5; skipGoto only configures a target and does not itself jump.

After the BGM selector2 request, command3 sentenceScript executes in Free Map selector1. Native sentenceScript increments Script+0x10C itself, returns0, and the common ScriptFunc postamble increments it a second time (ARMv7 postamble 0x73B94–0x73BC0; ARMv6 0x753D8–0x75404). Starting at index3, the double advance moves directly to index5, so waitScript(15) at index4 is skipped. Command5 ends the immediate event. This is a second example of the sentenceScript double-advance; its payload bytes remain unused.

### 5.3 Event1 — 36-command deferred script

Descriptor: section 0x18B0 / file 0x451A2; raw descriptor `01010b050101000000000000000000000000000000000000000000000000`; nested count36; first command section0x18D0 / file0x451C2.

Command0 repeats the group2-bit52-clear test from event0. If clear, it branches to command2 and bypasses the skip-target setup. If set, command1 (opcode35) configures skip target35. Command2 is opcode41, which advances once into the wait/message sequence.

| Index | Section/file offset | Raw command | Native decode |
|---:|---|---|---|
| 0 | 0x18D0 / 0x451C2 | 25 01 00 02 00 34 02 | ifScript category1, target2; EventFlag(group2,bit52,check) expected clear. |
| 1 | 0x18D8 / 0x451CA | 23 01 00 23 | skipGoto enable1, target35. |
| 2 | 0x18DD / 0x451CF | 29 | Opcode41 shared cursor advance. |
| 3 | 0x18DF / 0x451D1 | 1C 0A | waitScript(10) = 20 EventCtrl wait-update passes. |
| 4 | 0x18E2 / 0x451D4 | 00 6F A9 00 18 01 05 | EventText tuple (0,111,5,24). |
| 5 | 0x18EA / 0x451DC | 1C 05 | waitScript(5) = 10 update passes. |
| 6 | 0x18ED / 0x451DF | 00 70 1F 01 1D 01 06 | EventText tuple (1,112,6,29). |
| 7 | 0x18F5 / 0x451E7 | 1C 0A | waitScript(10) = 20 update passes. |
| 8 | 0x18F8 / 0x451EA | 00 71 A9 00 18 01 05 | EventText tuple (0,113,5,24). |
| 9 | 0x1900 / 0x451F2 | 1C 05 | waitScript(5) = 10 update passes. |
| 10 | 0x1903 / 0x451F5 | 00 72 1F 01 1D 01 06 | EventText tuple (1,114,6,29). |
| 11 | 0x190B / 0x451FD | 1C 05 | waitScript(5) = 10 update passes. |
| 12 | 0x190E / 0x45200 | 00 73 A9 00 18 01 05 | EventText tuple (0,115,5,24). |
| 13 | 0x1916 / 0x45208 | 1C 05 | waitScript(5) = 10 update passes. |
| 14 | 0x1919 / 0x4520B | 00 74 1F 01 1D 01 06 | EventText tuple (1,116,6,29). |
| 15 | 0x1921 / 0x45213 | 1C 05 | waitScript(5) = 10 update passes. |
| 16 | 0x1924 / 0x45216 | 00 75 A9 00 18 01 05 | EventText tuple (0,117,5,24). |
| 17 | 0x192C / 0x4521E | 1C 05 | waitScript(5) = 10 update passes. |
| 18 | 0x192F / 0x45221 | 00 76 1F 01 1E 01 06 | EventText tuple (1,118,6,30). |
| 19 | 0x1937 / 0x45229 | 1C 05 | waitScript(5) = 10 update passes. |
| 20 | 0x193A / 0x4522C | 00 77 A9 00 18 01 05 | EventText tuple (0,119,5,24). |
| 21 | 0x1942 / 0x45234 | 1C 05 | waitScript(5) = 10 update passes. |
| 22 | 0x1945 / 0x45237 | 00 78 1F 01 1E 01 06 | EventText tuple (1,120,6,30). |
| 23 | 0x194D / 0x4523F | 1C 05 | waitScript(5) = 10 update passes. |
| 24 | 0x1950 / 0x45242 | 00 79 A9 00 18 01 05 | EventText tuple (0,121,5,24). |
| 25 | 0x1958 / 0x4524A | 1C 05 | waitScript(5) = 10 update passes. |
| 26 | 0x195B / 0x4524D | 00 7A 1F 01 1E 01 06 | EventText tuple (1,122,6,30). |
| 27 | 0x1963 / 0x45255 | 1C 05 | waitScript(5) = 10 update passes. |
| 28 | 0x1966 / 0x45258 | 00 7B A9 00 18 01 05 | EventText tuple (0,123,5,24). |
| 29 | 0x196E / 0x45260 | 1C 05 | waitScript(5) = 10 update passes. |
| 30 | 0x1971 / 0x45263 | 00 7C 1F 01 1E 01 06 | EventText tuple (1,124,6,30). |
| 31 | 0x1979 / 0x4526B | 1C 0F | waitScript(15) = 30 update passes. |
| 32 | 0x197C / 0x4526E | 00 7D 5B 02 1E 01 00 | EventText tuple (2,125,0,30). |
| 33 | 0x1984 / 0x45276 | 1E 00 01 00 14 | opcode30 bgmFadeScript gate +1=0; no BGM change. |
| 34 | 0x198A / 0x4527C | 04 02 00 34 01 | opcode4 flagScript: EventFlag(group2,bit52,set). |
| 35 | 0x1990 / 0x45282 | 2A | opcode42 ScriptFuncEnd. |

**Correction:** event1 index34 is a real write of group2 bit52=1. Event0 only reads the bit; event1 both reads it at index0 and sets it at index34. The group2 EventFlag mutation invokes the native SaveData::Skip/direct_flag persistence tail. The repeat/skip pattern is therefore local to this Map33 startup pair: on a fresh clear bit, both scripts bypass skipGoto; after event1 completes, bit52 is set and a later revisit configures skip targets5 and35. Treat “revisit/skip-enable” as an inference about intent, not a confirmed player-facing label.

### 5.4 Order and effect summary

1. LoadMapEvent parses five records. Event0 (type0) is reserved immediately; event1 (type1) is stored in Script+0x118.
2. Free Map ID33 follows the IDs29–34 updateMapView path: its RunStartScript caller reserves deferred event1 after event0, so the actual Script queue order is event0 then event1.
3. Event0 checks group2 bit52; it may configure skip target5; requests BGM selector2; sentenceScript double-advances across waitScript(15); then ScriptFuncEnd.
4. Event1 checks the same bit52; it may configure skip target35; then emits 15 numeric EventText records interspersed with the listed waits; ends with group2 bit52 set and ScriptFuncEnd.
5. Both startup scripts complete before the map's later toStartAnimation/YAS route on the IDs29–34 path. The additional RunStartScript call in toStartAnimation finds +0x118 already -1 and does not enqueue a duplicate.

**Confirmed:** all 42 (6+36) command records parse from the original section; all field offsets and command payloads are tabled; immediate/deferred queue order and the actual map-family caller path are documented in paired-architecture GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md.

**Inferred:** group2 bit52 is a persistent first-visit/revisit marker whose set state enables skip configuration. The native mutation and its persistence are Confirmed; the semantic label and original design intent remain Open.

**Open:** localized text for EventText tuples (0,111..124,5/6,24/29/30) and (2,125,0,30); live UI order/timing; whether a player invokes the configured skip target on a revisit.
