# freemap.dat section28 — native caller and short-event trace

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- One-based section28 / zero-based index27; file bounds `[0x379F3,0x39843)`; size `0x1E50`.
- Section SHA-256: `741e77d6e4c9b9996588c7dbc6509a28d9bf4a3ba391dbc312c7dfa723b10341`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

The resource-index relationship observed in neighboring entries maps section30 to Map ID29, section31 to ID30, etc.; section28 would therefore correspond to Map ID27. Treat that label as an index-derived inference until a runtime/UI selection directly ties the section to the displayed map.

## 1. Paired native selector routes

| Native caller / check | ARMv7 | ARMv6 | Section28 match |
|---|---:|---:|---|
| Scene::Game::EventCheck adapter | 0x14758 | 0x15200 | forwards all four arguments |
| Script::EventCheck | 0x73DAC | 0x755F0 | filters descriptor type and byte+18 selector |
| Script::CheckExtraEvent | 0x6F86C | 0x7109C | type4 selector predicates |
| Script::EventDataInit | 0x73EC4 | 0x75708 | reserves/defer-schedules type0/type1 startup |
| Script::RunStartScript | 0x70CD0 | 0x724FC | consumes deferred type1 slot |
| Script::LoadMapEvent | 0x74010 | 0x75854 | loads eight descriptor records |

### Selector4 — SetGameEnd

The per-state SetGameEnd loop reaches EventCheck only when the corresponding Game+0xA7EC entry bit is set, Game+0xA810[i] is not already processed, and GetSoldier(i)==0. It sets the processed byte and calls EventCheck(4,4,i,0), then EventCheck(4,7,i,0).

Section28 events0–3 have descriptor+18=4 and descriptor+19 values0,2,1,3, respectively; they match the four state-indexed selector4 calls:
- V7 selector4 call PCs: 0x15D1C, 0x15DA0, 0x15E28, 0x15EB0.
- V6 equivalents: 0x16830, 0x168B4, 0x1693C, 0x169C4.

CheckExtraEvent selector4 compares signed descriptor byte+19 with the third EventCheck argument; byte+20 is not read in that branch.

### Selector5 — SetBaseUser

Section28 event4 is type4 / selector5 / descriptor+19=4, the wildcard value. It is the same owner-change route already traced for section29:
- SetBaseUser V7 entry0x2CE2C; EventCheck(4,5,newOwner,0) call0x2CF38.
- V6 entry0x2DDA4; EventCheck call0x2DEB0.
- The call is taken only when the base row's type index is not -1 and its current owner differs from newOwner. The EventCheck call occurs before the later owner write to BASE_DATA+0x04 (V7 0x2D120; V6 0x2E098).
- CheckExtraEvent selector5 accepts descriptor+19==4 as wildcard. The shared hasWinner gate still applies.

### Selector1 — turnEnd

Section28 event5 is type4 / selector1. Its signed 16-bit word at descriptor+19..+20 is `0x270F`, the native wildcard sentinel. The real caller is Scene::Game::turnEnd:
- V7 call setup for EventCheck(4,1,0,0): 0x1D540–0x1D550.
- V6 call setup: 0x1E1DC–0x1E1F0.

This EventCheck occurs before the caller increments Game+0xA7F8. CheckExtraEvent selector1 normally compares the signed BE16 descriptor word with getTurnCount(); sentinel0x270F passes unconditionally. EventCheck still applies the hasWinner gate and reserves the matching Script rather than executing the body inline. This proves an unconditional descriptor match on the turnEnd caller path, not a live playthrough occurrence.

### Selector7 — SetGameEnd entry/union/ruin predicate

Section28 event7 is type4 / selector7 with descriptor+19 anchor0. As in section29, CheckExtraEvent selector7 requires:
1. isEntryState(0) true;
2. isRuinState(0) false;
3. for every other entered state, either IsUnion(0,index) true or isRuinState(index) true.

SetGameEnd supplies EventCheck(4,7,i,0) for each eligible state index; the fourth argument is the `GetSoldier(i)` return, which is zero at the call gate. The selector7 implementation uses the descriptor's anchor0, not those external index arguments.

### Deferred type1 event index6

Section28 event6 is the sole type1 descriptor, with appearance byte+6=0 and three commands. EventDataInit stores its index into the single deferred Script+0x118 slot; it does not immediately ReserveScript. The actual Free Map transition and presentation are not claimed as live observations.

All eight descriptors have appearance byte+6=0, so IsEventAppear takes its immediate-success branch. EventCheck's later type-specific, hasWinner and reservation gates still apply.

## 2. Exact short-event command records

Wire strings include marker + signed-length byte + payload. Native strings are marker + payload after removing the wire-length byte. Section offsets are relative to section28; file offsets are absolute in the original freemap.dat.

| Event | Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x18A7` | `0x3929A` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 0 | 1 | `0x18B0` | `0x392A3` | `01 0C 1A 1F 01 00 01 02 02 03 02 02 02 02` | `01 1A 1F 01 00 01 02 02 03 02 02 02 02` |
| 0 | 2 | `0x18BE` | `0x392B1` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 0 | 3 | `0x18C7` | `0x392BA` | `04 04 00 00 07 01` | `04 00 00 07 01` |
| 0 | 4 | `0x18CD` | `0x392C0` | `1C 01 0A` | `1C 0A` |
| 0 | 5 | `0x18D0` | `0x392C3` | `00 06 01 5B 02 00 01 00` | `00 01 5B 02 00 01 00` |
| 0 | 6 | `0x18D8` | `0x392CB` | `28 01 01` | `28 01` |
| 1 | 0 | `0x18FB` | `0x392EE` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 1 | 1 | `0x1904` | `0x392F7` | `01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02` | `01 1A 1F 01 02 01 02 02 03 02 02 02 02` |
| 1 | 2 | `0x1912` | `0x39305` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 1 | 3 | `0x191B` | `0x3930E` | `04 04 00 00 09 01` | `04 00 00 09 01` |
| 1 | 4 | `0x1921` | `0x39314` | `2A 00` | `2A` |
| 2 | 0 | `0x1943` | `0x39336` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 2 | 1 | `0x194C` | `0x3933F` | `01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02` | `01 1A 1F 01 01 01 02 02 03 02 02 02 02` |
| 2 | 2 | `0x195A` | `0x3934D` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 2 | 3 | `0x1963` | `0x39356` | `04 04 00 00 0A 01` | `04 00 00 0A 01` |
| 2 | 4 | `0x1969` | `0x3935C` | `2A 00` | `2A` |
| 3 | 0 | `0x198B` | `0x3937E` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 3 | 1 | `0x1994` | `0x39387` | `01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02` | `01 1A 1F 01 03 01 02 02 03 02 02 02 02` |
| 3 | 2 | `0x19A2` | `0x39395` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 3 | 3 | `0x19AB` | `0x3939E` | `04 04 00 00 08 01` | `04 00 00 08 01` |
| 3 | 4 | `0x19B1` | `0x393A4` | `2A 00` | `2A` |
| 6 | 0 | `0x1E03` | `0x397F6` | `1C 01 0A` | `1C 0A` |
| 6 | 1 | `0x1E06` | `0x397F9` | `00 06 E0 5B 02 00 01 00` | `00 E0 5B 02 00 01 00` |
| 6 | 2 | `0x1E0E` | `0x39801` | `1C 01 0A` | `1C 0A` |
| 7 | 0 | `0x1E31` | `0x39824` | `1C 01 0A` | `1C 0A` |
| 7 | 1 | `0x1E34` | `0x39827` | `00 06 00 5B 02 00 01 00` | `00 00 5B 02 00 01 00` |
| 7 | 2 | `0x1E3C` | `0x3982F` | `1C 01 0A` | `1C 0A` |
| 7 | 3 | `0x1E3F` | `0x39832` | `01 0C 0B A9 00 00 01 00 00 01 00 01 01 01` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` |
| 7 | 4 | `0x1E4D` | `0x39840` | `28 01 00` | `28 00` |

### Event0 — selector4/state0

- cmd0 toneScript fades in: direction1, duration8 ToneFunc passes, RGB=(0,0,0), max alpha128, wait flag1.
- cmd1 generalMessageScript selects STATE_DATA[0], base message byte26, field0=1; dynamic generalId is read from STATE_DATA[0]+0x14.
- cmd2 toneScript fades out: direction0, duration8, RGB=(0,0,0), max alpha128, wait flag1.
- cmd3 flagScript sets group0 bit7.
- cmd4 wait10 is 20 Script/EventCtrl update passes.
- cmd5 messageScript queues EventData tuple (2,1,0,0).
- cmd6 gameEndScript writes result selector1 to Game+0xA850 and clears the Script stack.

### Events1, 2 and3 — selector4/states2,1,3

Each has tone-in / generalMessageScript / tone-out / group0 flag set / ScriptFuncEnd:
- event1 selects STATE_DATA[2] and sets group0 bit9;
- event2 selects STATE_DATA[1] and sets group0 bit10;
- event3 selects STATE_DATA[3] and sets group0 bit8.

Their tone commands use the same duration8, black RGB, max alpha128 and wait state22 as event0.

### Event6 — deferred type1

- cmd0 wait10 = 20 Script/EventCtrl update passes;
- cmd1 messageScript queues EventData tuple (2,224,0,0); field1 is raw unsigned byte0xE0;
- cmd2 wait10 = 20 update passes.

### Event7 — selector7/anchor0

- cmd0 wait10 =20 update passes;
- cmd1 messageScript queues EventData tuple (2,0,0,0);
- cmd2 wait10 =20 update passes;
- cmd3 generalMessageScript selects STATE_DATA[0] using base message byte11 and the dynamic generalId field;
- cmd4 gameEndScript writes result selector0 to Game+0xA850 and clears Script stack.

Dynamic generalId values, localized messages, actual rendered/audio presentation and live branch selection remain Open. Group0 flag mutations do not use the group2-specific SaveData::Skip persistence tail.

## 3. Long-body comparison with section29

Section28 event4 is also a 99-command type4/selector5 wildcard SetBaseUser script. Its concatenated native-command SHA-256 is `5bb6bef1a42dd2a17c7d2c230e7abe916f9ba8600131a9407ba134c3b4d432a8`. A source-byte comparison against section29 event5 (SHA `c157c0a1429872e8853dfcbd31594e1651db2c0cc17f011a500ff0b4d1cfd687`) found exactly five native-string byte differences:
- command1: section28 neutral-base threshold14; section29 threshold15;
- commands6,18,30,42: section28 high count threshold21; section29 threshold25.

The remaining 94 of 99 native command strings are byte-identical by index; the five differing strings are exactly the threshold operands listed below. The full section28 wire/native table and branch graph are recorded in §7. The common branch graph and presentation/flag sequence therefore transfer structurally, but the numeric thresholds are map-specific and must not be copied from section29. Section28 event4 still needs its own full source-byte/branch table before that comparison can be considered a finished command trace.

## 4. Confirmed / inferred / open

**Confirmed:** all section28 event descriptors, selector routing and the 30 short command records; selector1's turnEnd wildcard sentinel0x270F; type1 deferred slot; SetGameEnd/SetBaseUser/turnEnd caller arguments.

**Open:** exact authored meaning of the selector1 and selector5 scripts; event6 deferred-start transition for a concrete runtime selection; numeric group0/result meanings; live runtime counts/flags/generalIds and localized text. Section28 event4's 99-command branch graph and map-specific thresholds are confirmed in §7.

## 5. Next bounded native task

Audit the original freemap.dat section/event coverage against existing completed notes, structural inventories and valid event-directory parser results. Select one next structurally terminating section whose native caller/event payload has not already been traced. Do not infer a displayed Map ID from section number without supporting loader/runtime evidence.


## 6. Event5 / type4 / selector1 — 33-command turnEnd script

### Descriptor and caller gate

- Descriptor section offset `0x1CCC`; file offset `0x396BF`; descriptor bytes:
  `05 04 39 02 01 01 00 00 00 00 00 05 00 00 00 00 00 01 27 0F 00 00 00 00 00 00 00 00 00 00`.
- Descriptor type byte+1=4; selector byte+18=1; signed BE16 word at +19..+20=`0x270F`; nested command count33.
- Original event stream is `[0x1CEC,0x1DE3)`, all33 commands, no trailing bytes.
- The selector1 caller is `Scene::Game::turnEnd()`, which issues `EventCheck(4,1,0,0)` before incrementing Game+`0xA7F8`: ARMv7 setup0x1D540–0x1D550; ARMv6 0x1E1DC–0x1E1F0. CheckExtraEvent selector1 compares the descriptor's signed BE16 threshold with `getTurnCount()`, except sentinel `0x270F`, which passes unconditionally. EventCheck still applies hasWinner and ReserveScript. The nested script is scheduled, not run inline in turnEnd.

### Exact wire/native command records

Wire record = marker + payload-length byte + payload. Native string = marker + payload after removing exactly the length byte. Absolute file offset = `0x379F3 + section offset`.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x1CEC` | `0x396DF` | `03 0A 06 00 04 01 00 00 00 00 00 01` | `03 06 00 04 01 00 00 00 00 00 01` |
| 1 | `0x1CF8` | `0x396EB` | `25 0D 00 00 03 06 00 04 00 00 00 00 00 00 03` | `25 00 00 03 06 00 04 00 00 00 00 00 00 03` |
| 2 | `0x1D07` | `0x396FA` | `2A 00` | `2A` |
| 3 | `0x1D09` | `0x396FC` | `27 09 04 00 04 00 0B 00 13 00 1A` | `27 04 00 04 00 0B 00 13 00 1A` |
| 4 | `0x1D14` | `0x39707` | `29 00` | `29` |
| 5 | `0x1D16` | `0x39709` | `12 0B 00 10 00 00 01 01 00 00 00 00 01` | `12 00 10 00 00 01 01 00 00 00 00 01` |
| 6 | `0x1D23` | `0x39716` | `0A 05 FF 00 00 01 00` | `0A FF 00 00 01 00` |
| 7 | `0x1D2A` | `0x3971D` | `0A 05 FF 01 00 01 00` | `0A FF 01 00 01 00` |
| 8 | `0x1D31` | `0x39724` | `0A 05 FF 0A 00 01 00` | `0A FF 0A 00 01 00` |
| 9 | `0x1D38` | `0x3972B` | `03 0A 06 00 04 00 00 00 00 00 00 00` | `03 06 00 04 00 00 00 00 00 00 00` |
| 10 | `0x1D44` | `0x39737` | `2A 00` | `2A` |
| 11 | `0x1D46` | `0x39739` | `29 00` | `29` |
| 12 | `0x1D48` | `0x3973B` | `12 0B 00 10 00 00 03 03 00 00 00 00 01` | `12 00 10 00 00 03 03 00 00 00 00 01` |
| 13 | `0x1D55` | `0x39748` | `0A 05 FF 16 00 01 00` | `0A FF 16 00 01 00` |
| 14 | `0x1D5C` | `0x3974F` | `0A 05 FF 17 00 01 00` | `0A FF 17 00 01 00` |
| 15 | `0x1D63` | `0x39756` | `0A 05 FF 20 00 01 00` | `0A FF 20 00 01 00` |
| 16 | `0x1D6A` | `0x3975D` | `0A 05 FF 21 00 01 00` | `0A FF 21 00 01 00` |
| 17 | `0x1D71` | `0x39764` | `03 0A 06 00 04 00 00 00 00 00 00 00` | `03 06 00 04 00 00 00 00 00 00 00` |
| 18 | `0x1D7D` | `0x39770` | `2A 00` | `2A` |
| 19 | `0x1D7F` | `0x39772` | `29 00` | `29` |
| 20 | `0x1D81` | `0x39774` | `12 0B 00 10 00 00 05 04 00 00 00 00 01` | `12 00 10 00 00 05 04 00 00 00 00 01` |
| 21 | `0x1D8E` | `0x39781` | `0A 05 FF 23 00 01 00` | `0A FF 23 00 01 00` |
| 22 | `0x1D95` | `0x39788` | `0A 05 FF 2D 00 01 00` | `0A FF 2D 00 01 00` |
| 23 | `0x1D9C` | `0x3978F` | `0A 05 FF 2C 00 01 00` | `0A FF 2C 00 01 00` |
| 24 | `0x1DA3` | `0x39796` | `03 0A 06 00 04 00 00 00 00 00 00 00` | `03 06 00 04 00 00 00 00 00 00 00` |
| 25 | `0x1DAF` | `0x397A2` | `2A 00` | `2A` |
| 26 | `0x1DB1` | `0x397A4` | `29 00` | `29` |
| 27 | `0x1DB3` | `0x397A6` | `12 0B 00 10 00 00 07 05 00 00 00 00 01` | `12 00 10 00 00 07 05 00 00 00 00 01` |
| 28 | `0x1DC0` | `0x397B3` | `0A 05 FF 2E 00 01 00` | `0A FF 2E 00 01 00` |
| 29 | `0x1DC7` | `0x397BA` | `0A 05 FF 2F 00 01 00` | `0A FF 2F 00 01 00` |
| 30 | `0x1DCE` | `0x397C1` | `0A 05 FF 39 00 01 00` | `0A FF 39 00 01 00` |
| 31 | `0x1DD5` | `0x397C8` | `03 0A 06 00 04 00 00 00 00 00 00 00` | `03 06 00 04 00 00 00 00 00 00 00` |
| 32 | `0x1DE1` | `0x397D4` | `2A 00` | `2A` |

- Concatenated native-command SHA-256: `8967ec7300a38d3fd3561fb00d58b63680bedff418002eceedaebd4d0684774a`.
- The source section's 33 records consume exactly through section offset `0x1DE3`.

### Confirmed counter and branch logic

1. **Command0 — action6 on Script integer array slot4.** Opcode3 expressionScript uses action selector6, BE16 array index4, and source selector0 with literal value1; byte+4 is1, which means add. It performs `Script[+0x78][4] += 1`. Paired handlers: ARMv7 0x703A0; ARMv6 0x71BD8.
2. **Command1 — exact-equality gate.** Opcode37 category0, branch target3, compares `GetExpressionVariable(type6,arg4)` (Script integer array slot4) to literal3 with operator0 (equality). If slot4 equals3, branch to command3; otherwise normal fall-through reaches command2 ScriptFuncEnd. The category0 comparison handler is ARMv7 0x737AC / ARMv6 0x74FF4; `GetExpressionVariable` type6 indexes the 20-element integer array beginning at Script+0x78.
3. **Command2 — ScriptFuncEnd.** Ends the current event when the counter is not exactly3; the counter value is retained.
4. **Command3 — random branch selection.** Opcode39 uses a bound of4 and four signed BE16 target indices `[4,11,19,26]`. The native handler draws one index using Common::Random, loads the corresponding target, subtracts1, and relies on the common dispatcher increment to arrive at the selected target. Paired handler addresses: ARMv7 0x6E0F0; ARMv6 0x6F8EC. The chosen branch is therefore one of four distinct command blocks; no branch label or authored intent is inferred.
5. Every block's final action6 command assigns Script integer array slot4 to literal0 (byte+4=0). This resets the script-side counter only after the selected branch's effect/base commands. The following opcode42 ends the script.

The exact predicate is equality to3, not `>=3`. If the array slot reaches a value other than3, the script ends without taking one of the four branches; do not silently replace this with a >= comparison. The constructor/initial runtime value and any external writers of Script integer-array slot4 remain separate questions. If its initial value is0 and each eligible reserved script executes once, the third execution reaches the random branch, but this is a conditional calculation, not a live playthrough cadence claim.

### Four random branches

| Random target | Leading shared advance | Effect command | Effect path | Explicit BASE_DATA indexes set to soldier value1 | Counter reset | End |
|---:|---:|---:|---|---|---:|---:|
| 4 | 4 | 5 | `playLava(1,1)` | 0, 1, 10 | 9 | 10 |
| 11 | 11 | 12 | `playLava(3,3)` | 22, 23, 32, 33 | 17 | 18 |
| 19 | 19 | 20 | `playLava(5,4)` | 35, 45, 44 | 24 | 25 |
| 26 | 26 | 27 | `playLava(7,5)` | 46, 47, 57 | 31 | 32 |

#### Effect command contract

Each opcode18 native string has:
- byte+2 = selector16;
- byte+4 = placement mode0 (direct map coordinates);
- bytes+5/+6 = the coordinates in the table;
- signed byte+10 =0, so no Script state18 wait is requested.

Paired `effectScript`: ARMv7 0x72E64, ARMv6 0x746A0. The selector16/mode0 branch calls `Script::playLava(x,y)` at ARMv7 0x72FE8 / ARMv6 0x74824. The command therefore starts the native Lava effect at that grid point but does not hold the nested script for its completion.

#### Soldier-setting command contract

Each opcode10 native string is `0A FF <base-index> 00 01 00`:
- byte+1=-1 selects the explicit BASE_DATA index in byte+2;
- BE16 bytes+3/+4 =1 is the requested soldier value;
- byte+5=0 selects the direct bounded setter path (not the AddSoldier delegation path).

Paired `setBaseSoldierScript`: ARMv7 0x6F3B4 / ARMv6 0x70BC8. The direct path retains the native `Game+0xA7E4 == 2` early return and Sally-base provisional-row handling; therefore this command-level description does not claim that every target record receives a simple +1 in every possible mode/runtime state. When the path proceeds, the field family is selected by the BASE_DATA row's current owner: neutral soldier slot +0x18/dispatch +0x9C, or owner-specific soldier slot +0x08+4*owner/dispatch +0x8C+4*owner. The pending-send words at +0xA0..+0xB3 are distinct.

#### Branch command grouping

- Branch target4: cmd4 shared advance; cmd5 effect; cmd6–8 set bases0,1,10; cmd9 reset; cmd10 end.
- Branch target11: cmd11 shared advance; cmd12 effect; cmd13–16 set bases22,23,32,33; cmd17 reset; cmd18 end.
- Branch target19: cmd19 shared advance; cmd20 effect; cmd21–23 set bases35,45,44; cmd24 reset; cmd25 end.
- Branch target26: cmd26 shared advance; cmd27 effect; cmd28–30 set bases46,47,57; cmd31 reset; cmd32 end.

The opcode18 call has no wait flag, and the opcode10 commands use the direct setter path with their mode guard. There are no EventText commands, EventFlag writes, or BGM/SE commands in this 33-command body.

### Confirmed / inferred / open boundary

**Confirmed from original DAT bytes plus paired ARMv6/ARMv7 handlers**
- Type4/selector1/sentinel0x270F is the turnEnd candidate.
- Script integer array slot4 increments once per execution; only exact value3 branches to random selection.
- Random selection has four targets and uses the native random helper; each target contains one Lava-coordinate command, three/four explicit base-soldier commands, a counter reset and end.
- Effect selector16/mode0 calls playLava at the four numeric coordinates; the effect command does not request state18 wait.
- Opcode10 commands request value1 for explicit BASE_DATA indexes and use the direct bounded setter path.

**Open**
- Initial runtime value of Script+0x78[4] and any other writers to this slot.
- Runtime RNG state/branch selection; whether reservations execute once per eligible turnEnd and resulting displayed-turn cadence.
- Actual BASE_DATA owners/types at those indices, Sally/provisional branches, selected Game mode and whether the early no-op guard applies.
- The authored/player-facing purpose of each Lava coordinate and base set.


## 7. Event4 / type4 / selector5 — 99-command SetBaseUser script

### Source identity and exact bounds

- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- One-based section28 / zero-based index27; section SHA-256 `741e77d6e4c9b9996588c7dbc6509a28d9bf4a3ba391dbc312c7dfa723b10341`.
- Event index4 descriptor: section offset `0x19B3`, absolute file offset `0x393A6`; type4, selector5 at descriptor+18, descriptor+19 wildcard4, appearance byte+6=0, nested count99.
- Command stream: section-relative `[0x19D3,0x1CCC)`; absolute file interval `[0x393C6,0x396BF)`; 761 wire bytes and 662 native command-string bytes; SHA-256 of concatenated native strings `5bb6bef1a42dd2a17c7d2c230e7abe916f9ba8600131a9407ba134c3b4d432a8`.
- The table below was generated by rebasing the independently source-validated section29 table by the exact section-start delta, then replacing the five payload bytes verified against original section28. Each wire row is marker + one-byte payload length + payload; native string is exactly marker + payload after removing the length byte. All99 wire-length fields, native-string reconstructions, absolute offsets and stream endpoints are validated.

### Complete source-byte command table

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x19D3` | `0x393C6` | `29 00` | `29` |
| 1 | `0x19D5` | `0x393C8` | `25 0D 00 00 62 01 00 00 00 04 00 00 00 00 0E` | `25 00 00 62 01 00 00 00 04 00 00 00 00 0E` |
| 2 | `0x19E4` | `0x393D7` | `29 00` | `29` |
| 3 | `0x19E6` | `0x393D9` | `25 06 05 00 0E 00 00 00` | `25 05 00 0E 00 00 00` |
| 4 | `0x19EE` | `0x393E1` | `25 06 01 00 0E 00 07 80` | `25 01 00 0E 00 07 80` |
| 5 | `0x19F6` | `0x393E9` | `25 06 01 00 0E 00 0E 80` | `25 01 00 0E 00 0E 80` |
| 6 | `0x19FE` | `0x393F1` | `25 0D 00 00 08 01 00 01 04 00 00 00 00 00 15` | `25 00 00 08 01 00 01 04 00 00 00 00 00 15` |
| 7 | `0x1A0D` | `0x39400` | `26 02 00 0E` | `26 00 0E` |
| 8 | `0x1A11` | `0x39404` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 9 | `0x1A1A` | `0x3940D` | `01 0C 3D A9 00 00 01 01 01 01 00 01 01 01` | `01 3D A9 00 00 01 01 01 01 00 01 01 01` |
| 10 | `0x1A28` | `0x3941B` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 11 | `0x1A31` | `0x39424` | `04 04 00 00 0E 01` | `04 00 00 0E 01` |
| 12 | `0x1A37` | `0x3942A` | `04 04 00 00 15 00` | `04 00 00 15 00` |
| 13 | `0x1A3D` | `0x39430` | `26 02 00 61` | `26 00 61` |
| 14 | `0x1A41` | `0x39434` | `29 00` | `29` |
| 15 | `0x1A43` | `0x39436` | `25 06 05 00 1A 03 00 00` | `25 05 00 1A 03 00 00` |
| 16 | `0x1A4B` | `0x3943E` | `25 06 01 00 1A 00 08 80` | `25 01 00 1A 00 08 80` |
| 17 | `0x1A53` | `0x39446` | `25 06 01 00 1A 00 0F 80` | `25 01 00 1A 00 0F 80` |
| 18 | `0x1A5B` | `0x3944E` | `25 0D 00 00 14 01 00 04 04 00 00 00 00 00 15` | `25 00 00 14 01 00 04 04 00 00 00 00 00 15` |
| 19 | `0x1A6A` | `0x3945D` | `26 02 00 1A` | `26 00 1A` |
| 20 | `0x1A6E` | `0x39461` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 21 | `0x1A77` | `0x3946A` | `01 0C 3D A9 00 03 01 01 01 01 00 01 01 01` | `01 3D A9 00 03 01 01 01 01 00 01 01 01` |
| 22 | `0x1A85` | `0x39478` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 23 | `0x1A8E` | `0x39481` | `04 04 00 00 0F 01` | `04 00 00 0F 01` |
| 24 | `0x1A94` | `0x39487` | `04 04 00 00 16 00` | `04 00 00 16 00` |
| 25 | `0x1A9A` | `0x3948D` | `26 02 00 61` | `26 00 61` |
| 26 | `0x1A9E` | `0x39491` | `29 00` | `29` |
| 27 | `0x1AA0` | `0x39493` | `25 06 05 00 26 03 00 00` | `25 05 00 26 03 00 00` |
| 28 | `0x1AA8` | `0x3949B` | `25 06 01 00 26 00 09 80` | `25 01 00 26 00 09 80` |
| 29 | `0x1AB0` | `0x394A3` | `25 06 01 00 26 00 10 80` | `25 01 00 26 00 10 80` |
| 30 | `0x1AB8` | `0x394AB` | `25 0D 00 00 20 01 00 03 04 00 00 00 00 00 15` | `25 00 00 20 01 00 03 04 00 00 00 00 00 15` |
| 31 | `0x1AC7` | `0x394BA` | `26 02 00 26` | `26 00 26` |
| 32 | `0x1ACB` | `0x394BE` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 33 | `0x1AD4` | `0x394C7` | `01 0C 3D A9 00 02 01 01 01 01 00 01 01 01` | `01 3D A9 00 02 01 01 01 01 00 01 01 01` |
| 34 | `0x1AE2` | `0x394D5` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 35 | `0x1AEB` | `0x394DE` | `04 04 00 00 10 01` | `04 00 00 10 01` |
| 36 | `0x1AF1` | `0x394E4` | `04 04 00 00 17 00` | `04 00 00 17 00` |
| 37 | `0x1AF7` | `0x394EA` | `26 02 00 61` | `26 00 61` |
| 38 | `0x1AFB` | `0x394EE` | `29 00` | `29` |
| 39 | `0x1AFD` | `0x394F0` | `25 06 05 00 32 03 00 00` | `25 05 00 32 03 00 00` |
| 40 | `0x1B05` | `0x394F8` | `25 06 01 00 32 00 0A 80` | `25 01 00 32 00 0A 80` |
| 41 | `0x1B0D` | `0x39500` | `25 06 01 00 32 00 11 80` | `25 01 00 32 00 11 80` |
| 42 | `0x1B15` | `0x39508` | `25 0D 00 00 2C 01 00 02 04 00 00 00 00 00 15` | `25 00 00 2C 01 00 02 04 00 00 00 00 00 15` |
| 43 | `0x1B24` | `0x39517` | `26 02 00 32` | `26 00 32` |
| 44 | `0x1B28` | `0x3951B` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 45 | `0x1B31` | `0x39524` | `01 0C 3D A9 00 01 01 01 01 01 00 01 01 01` | `01 3D A9 00 01 01 01 01 01 00 01 01 01` |
| 46 | `0x1B3F` | `0x39532` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 47 | `0x1B48` | `0x3953B` | `04 04 00 00 11 01` | `04 00 00 11 01` |
| 48 | `0x1B4E` | `0x39541` | `04 04 00 00 18 00` | `04 00 00 18 00` |
| 49 | `0x1B54` | `0x39547` | `26 02 00 61` | `26 00 61` |
| 50 | `0x1B58` | `0x3954B` | `29 00` | `29` |
| 51 | `0x1B5A` | `0x3954D` | `25 06 05 00 3E 03 00 00` | `25 05 00 3E 03 00 00` |
| 52 | `0x1B62` | `0x39555` | `25 06 01 00 3E 00 07 80` | `25 01 00 3E 00 07 80` |
| 53 | `0x1B6A` | `0x3955D` | `25 06 01 00 3E 00 15 80` | `25 01 00 3E 00 15 80` |
| 54 | `0x1B72` | `0x39565` | `25 0D 00 00 38 01 00 01 05 00 00 00 00 00 04` | `25 00 00 38 01 00 01 05 00 00 00 00 00 04` |
| 55 | `0x1B81` | `0x39574` | `26 02 00 3E` | `26 00 3E` |
| 56 | `0x1B85` | `0x39578` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 57 | `0x1B8E` | `0x39581` | `01 0C 4B A9 00 00 01 00 00 01 00 01 01 01` | `01 4B A9 00 00 01 00 00 01 00 01 01 01` |
| 58 | `0x1B9C` | `0x3958F` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 59 | `0x1BA5` | `0x39598` | `04 04 00 00 0E 00` | `04 00 00 0E 00` |
| 60 | `0x1BAB` | `0x3959E` | `04 04 00 00 15 01` | `04 00 00 15 01` |
| 61 | `0x1BB1` | `0x395A4` | `26 02 00 61` | `26 00 61` |
| 62 | `0x1BB5` | `0x395A8` | `29 00` | `29` |
| 63 | `0x1BB7` | `0x395AA` | `25 06 05 00 4A 03 00 00` | `25 05 00 4A 03 00 00` |
| 64 | `0x1BBF` | `0x395B2` | `25 06 01 00 4A 00 08 80` | `25 01 00 4A 00 08 80` |
| 65 | `0x1BC7` | `0x395BA` | `25 06 01 00 4A 00 16 80` | `25 01 00 4A 00 16 80` |
| 66 | `0x1BCF` | `0x395C2` | `25 0D 00 00 44 01 00 04 05 00 00 00 00 00 04` | `25 00 00 44 01 00 04 05 00 00 00 00 00 04` |
| 67 | `0x1BDE` | `0x395D1` | `26 02 00 4A` | `26 00 4A` |
| 68 | `0x1BE2` | `0x395D5` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 69 | `0x1BEB` | `0x395DE` | `01 0C 4B A9 00 03 01 00 00 01 00 01 01 01` | `01 4B A9 00 03 01 00 00 01 00 01 01 01` |
| 70 | `0x1BF9` | `0x395EC` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 71 | `0x1C02` | `0x395F5` | `04 04 00 00 0F 00` | `04 00 00 0F 00` |
| 72 | `0x1C08` | `0x395FB` | `04 04 00 00 16 01` | `04 00 00 16 01` |
| 73 | `0x1C0E` | `0x39601` | `26 02 00 61` | `26 00 61` |
| 74 | `0x1C12` | `0x39605` | `29 00` | `29` |
| 75 | `0x1C14` | `0x39607` | `25 06 05 00 56 03 00 00` | `25 05 00 56 03 00 00` |
| 76 | `0x1C1C` | `0x3960F` | `25 06 01 00 56 00 09 80` | `25 01 00 56 00 09 80` |
| 77 | `0x1C24` | `0x39617` | `25 06 01 00 56 00 17 80` | `25 01 00 56 00 17 80` |
| 78 | `0x1C2C` | `0x3961F` | `25 0D 00 00 50 01 00 03 05 00 00 00 00 00 04` | `25 00 00 50 01 00 03 05 00 00 00 00 00 04` |
| 79 | `0x1C3B` | `0x3962E` | `26 02 00 56` | `26 00 56` |
| 80 | `0x1C3F` | `0x39632` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 81 | `0x1C48` | `0x3963B` | `01 0C 4B A9 00 01 01 00 00 01 00 01 01 01` | `01 4B A9 00 01 01 00 00 01 00 01 01 01` |
| 82 | `0x1C56` | `0x39649` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 83 | `0x1C5F` | `0x39652` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 84 | `0x1C65` | `0x39658` | `04 04 00 00 17 01` | `04 00 00 17 01` |
| 85 | `0x1C6B` | `0x3965E` | `26 02 00 61` | `26 00 61` |
| 86 | `0x1C6F` | `0x39662` | `29 00` | `29` |
| 87 | `0x1C71` | `0x39664` | `25 06 05 00 62 03 00 00` | `25 05 00 62 03 00 00` |
| 88 | `0x1C79` | `0x3966C` | `25 06 01 00 62 00 0A 80` | `25 01 00 62 00 0A 80` |
| 89 | `0x1C81` | `0x39674` | `25 06 01 00 62 00 18 80` | `25 01 00 62 00 18 80` |
| 90 | `0x1C89` | `0x3967C` | `25 0D 00 00 5C 01 00 02 05 00 00 00 00 00 04` | `25 00 00 5C 01 00 02 05 00 00 00 00 00 04` |
| 91 | `0x1C98` | `0x3968B` | `26 02 00 62` | `26 00 62` |
| 92 | `0x1C9C` | `0x3968F` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 93 | `0x1CA5` | `0x39698` | `01 0C 4B A9 00 04 01 00 00 01 00 01 01 01` | `01 4B A9 00 04 01 00 00 01 00 01 01 01` |
| 94 | `0x1CB3` | `0x396A6` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 95 | `0x1CBC` | `0x396AF` | `04 04 00 00 11 00` | `04 00 00 11 00` |
| 96 | `0x1CC2` | `0x396B5` | `04 04 00 00 18 01` | `04 00 00 18 01` |
| 97 | `0x1CC8` | `0x396BB` | `29 00` | `29` |
| 98 | `0x1CCA` | `0x396BD` | `2A 00` | `2A` |

### Opcode census

| Opcode | Handler | Count |
|---:|---|---:|
| 1 | generalMessageScript | 8 |
| 4 | flagScript | 16 |
| 22 | toneScript | 16 |
| 37 | ifScript | 33 |
| 38 | gotoScript | 15 |
| 41 | shared command-cursor advance | 10 |
| 42 | ScriptFuncEnd | 1 |
| **Total** | | **99** |

### Native caller and reservation gate

Section28 event4 has the same selector5 wildcard descriptor as section29 event5: descriptor+19=4. In both ARM slices, `Scene::Game::SetBaseUser` invokes `EventCheck(4,5,newOwner,0)` only when the selected BASE_DATA row is valid (`base_type_index != -1`) and its existing owner differs from the proposed `newOwner`. The call occurs before the later BASE_DATA+0x04 write:
- ARMv7 SetBaseUser entry `0x2CE2C`; EventCheck `0x2CF38`; owner store `0x2D120`.
- ARMv6 SetBaseUser entry `0x2DDA4`; EventCheck `0x2DEB0`; owner store `0x2E098`.

The shared EventCheck hasWinner gate still applies. It reserves the script; it does not dispatch the 99 nested commands inline inside SetBaseUser.

### Confirmed branch graph and section28-specific thresholds

The 94 native command strings that are byte-identical to section29 event5 have the same opcode operands and therefore the same branch graph. Only five command strings differ, all in category-0 literal thresholds:

| Command | Section28 literal | Section29 literal | Native predicate in section28 | Branch target |
|---:|---:|---:|---|---:|
| 1 | 14 | 15 | GetNeutralBaseCount() >= 14 | 98 (ScriptFuncEnd) |
| 6 | 21 | 25 | GetBaseCount(0) >= 21 | 8 |
| 18 | 21 | 25 | GetBaseCount(3) >= 21 | 20 |
| 30 | 21 | 25 | GetBaseCount(2) >= 21 | 32 |
| 42 | 21 | 25 | GetBaseCount(1) >= 21 | 44 |

ConditionCheck category0 evaluates B op A. These commands use expression type1 for the counter (argument0 = neutral count; arguments1..4 = base counts0..3), operator4 and a literal RHS, so `literal <= counter` is true exactly when `counter >= literal`. The four high thresholds are therefore21, not the section29 value25.

Apart from the first short-circuit at command1, the script tests four high-count candidates in state order0,3,2,1 (all `GetBaseCount(state) >= 21`), then four low-count candidates in the same order (all `GetBaseCount(state) <= 4`). A successful candidate branches to shared command97 then command98/end. No successful candidate falls through into a later block, so at most one presentation block is selected. For any one state, counts5..20 satisfy neither its high nor low predicate.

| Candidate | Commands | Entry-state gate | Group0 gate bits (both must be clear) | Base-count predicate | GeneralMessage state | Successful flag writes |
|---|---:|---|---|---:|---:|---|
| High A | 3–13 | state0 | 7,14 | GetBaseCount(0) >= 21 | 0 | set14, clear21 |
| High B | 15–25 | state3 | 8,15 | GetBaseCount(3) >= 21 | 3 | set15, clear22 |
| High C | 27–37 | state2 | 9,16 | GetBaseCount(2) >= 21 | 2 | set16, clear23 |
| High D | 39–49 | **state2** | 10,17 | GetBaseCount(1) >= 21 | 1 | set17, clear24 |
| Low A | 51–61 | state0 | 7,21 | GetBaseCount(0) <= 4 | 0 | clear14, set21 |
| Low B | 63–73 | state3 | 8,22 | GetBaseCount(3) <= 4 | 3 | clear15, set22 |
| Low C | 75–85 | state2 | 9,23 | GetBaseCount(2) <= 4 | 2 | clear16, set23 |
| Low D | 87–97 | state1 | 10,24 | GetBaseCount(1) <= 4 | 1 | **clear16**, set24 |

For each candidate, category5 compares `isEntryState(index)` with expected0: when the state is not entered, the conditional branch skips that candidate. The following two category1 tests check group0 EventFlag bits with expected-set semantics; if either bit is already set, the branch also skips the candidate. Only when the entry-state predicate passes and both bits are clear does the category0 base-count threshold choose whether the action block is entered.

### Tone, dynamic message and flag handlers

- The 16 opcode22 commands form eight tone-in/out pairs. Each uses duration6 ToneFunc update passes, RGB=(0,0,0), maximum alpha128 and wait flag1. Direction1 fades in; direction0 fades out and disables the overlay at completion. The native draw path is a 320×480 rectangle; no wall-clock/frame conversion is inferred.
- Eight opcode1 generalMessageScript commands occur at indices 9,21,33,45,57,69,81,93. High-pass messages use base byte61; low-pass messages use base byte75. Selected STATE_DATA indexes in each pass are 0,3,2,1.
- The generalMessage handler reads `generalId` dynamically from the selected STATE_DATA+0x14 and submits:
  `addEventText(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId])`.
  The 12-word generalOffset table is `[0,5,10,15,24,29,34,20,21,22,23,22]`. Actual generalId values and localized strings remain Open.
- All sixteen opcode4 flag commands use group0 (Script+0x14), the 256-bit flag array. This does not invoke the group2-specific SaveData::Skip persistence tail.

### Exact source asymmetries — preserve, do not normalize

1. **High D entry-state mismatch:** command39 checks `isEntryState(2)==0`, while command42 checks `GetBaseCount(1)>=21` and command45 selects STATE_DATA[1] for the general message. This is the original data/code combination; do not normalize the entry-state index to1.
2. **Low D flag-write mismatch:** command95 clears group0 bit16, while High D sets bit17 and clears bit24. The preceding low candidates clear their matching high-result bits (14,15,16); the last candidate does not. Do not silently change command95 to bit17.

The first-pass gate bits7–10 are not written by this event. All flags remain numeric; the archive/binary do not establish player-facing names for them.

### Confirmed / inferred / open

**Confirmed:** all99 wire/native records and exact stream bounds; source stream SHA; SetBaseUser selector5 wildcard caller; global neutral-base threshold14; all eight candidate predicates, target indexes, dynamic message operands, tone settings and flag writes; both source asymmetries. The branch graph is the same as section29 event5 because the native strings are identical at 94 of 99 command indices.

**Inferred only:** the high/low passes may be paired count-state notifications because the flag changes partially complement one another. Their authored purpose is not established.

**Open:** runtime neutral/base counts, entry bits and group0 flags; runtime general IDs and localized text; actual branch selected during play; external writers/readers and user-facing meaning of group0 bits7–24.

## 8. Next bounded native task

Audit the original `freemap.dat` section/event coverage against the existing completed notes, structural inventories and valid event-directory parser results. Identify one next structurally terminating section whose native caller/event payload has not already been traced. Do not infer Map ID from section number without supporting runtime or loader evidence.


### Selector7 caller-argument correction — 2026-12-19

A fresh paired disassembly check against the original executable corrects the earlier shorthand above: each eligible SetGameEnd state gate calls selector7 as EventCheck(4,7,0,0), not EventCheck(4,7,i,0). The state index i is used by the preceding selector4 call EventCheck(4,4,i,0); the subsequent selector7 call copies the already-checked GetSoldier(i)==0 result into both r3 and the stack argument. CheckExtraEvent selector7 ignores those external integer arguments and reads its signed anchor from descriptor byte+19. For section28 event7 (anchor0), the full predicate remains: entryState(0) and not ruinState(0), plus every other entered state must be unioned with0 or ruined. See the paired instruction-by-instruction correction in docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md.
