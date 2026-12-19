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

The per-state SetGameEnd loop reaches EventCheck only when the corresponding Game+0xA7EC entry bit is set, Game+0xA810[i] is not already processed, and GetSoldier(i)==0. It sets the processed byte and calls EventCheck(4,4,i,i), then EventCheck(4,7,i,i).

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

SetGameEnd supplies EventCheck(4,7,i,i) for each eligible state index. The selector7 implementation uses the descriptor's anchor0, not those external index arguments.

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

All other 99-command native strings are byte-identical by index. The common branch graph and presentation/flag sequence therefore transfer structurally, but the numeric thresholds are map-specific and must not be copied from section29. Section28 event4 still needs its own full source-byte/branch table before that comparison can be considered a finished command trace.

## 4. Confirmed / inferred / open

**Confirmed:** all section28 event descriptors, selector routing and the 30 short command records; selector1's turnEnd wildcard sentinel0x270F; type1 deferred slot; SetGameEnd/SetBaseUser/turnEnd caller arguments.

**Open:** event4's 99-command map-specific thresholds and complete branch table; event5's 33-command selector1 body; exact authored meaning of the selector1 body, event6 startup transition and numeric group0/result values; live runtime counts/flags/generalIds and localized text.

## 5. Next bounded native task

Decode section28 event5/type4/selector1's 33 commands against the confirmed turnEnd caller and exact opcode handlers. Then complete the map-specific 99-command event4 selector5 threshold table, preserving its section28 values14/21 instead of section29's15/25. Keep numeric event/flag meanings unlabelled until resource or caller evidence supports a name.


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
