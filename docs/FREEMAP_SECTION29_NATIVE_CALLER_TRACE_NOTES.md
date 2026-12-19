# freemap.dat section29 — native caller and short-event trace

Date: 2026-12-19

## Source identity

- `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Section 29 bounds: `[0x39843,0x3BFAE)`, size `0x276B`; section SHA-256: `a4b2f57db41646b184124e48ba35aef454f668de7c8b8bc1371996436bac93b6`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Section-relative offsets and absolute `freemap.dat` offsets are shown below. Wire records include marker + signed-length byte + payload; native strings strip only the length byte.

## 1. Paired native trigger dispatch

| Routine | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::EventCheck` adapter | `0x14758` | `0x15200` |
| `Script::EventCheck` | `0x73DAC` | `0x755F0` |
| `Script::CheckExtraEvent` | `0x6F86C` | `0x7109C` |
| `Script::EventDataInit` | `0x73EC4` | `0x75708` |
| `Script::RunStartScript` | `0x70CD0` | `0x724FC` |
| `Script::LoadMapEvent` | `0x74010` | `0x75854` |

The Game wrapper forwards `EventCheck(eventType,descriptorByte18,predicateValue,auxiliaryValue)` unchanged to Script. Script searches matching records from index0, requiring IsEventAppear and matching descriptor byte+1 and signed byte+18. It then invokes CheckExtraEvent for type4. Only after the type-specific check succeeds does EventCheck apply Game::hasWinner and ReserveScript.

All seven section29 descriptors have byte+6=0, so IsEventAppear succeeds via its immediate branch.

### Selector4 — SetGameEnd per-state trigger

`Scene::Game::SetGameEnd()` checks each state `i=0..3`. It reaches the EventCheck pair only when Game+`0xA7EC` bit `i` is set, Game+`0xA810[i]` is still zero, and `GetSoldier(i)==0`. It sets the processed byte before making:

| State | `EventCheck(4,4,i,0)` V7 | `EventCheck(4,7,i,0)` V7 | V6 pair |
|---:|---:|---:|---|
| 0 | `0x15D1C` | `0x15D34` | `0x16830`, `0x16848` |
| 1 | `0x15DA0` | `0x15DB8` | `0x168B4`, `0x168CC` |
| 2 | `0x15E28` | `0x15E40` | `0x1693C`, `0x16954` |
| 3 | `0x15EB0` | `0x15EC8` | `0x169C4`, `0x169DC` |

CheckExtraEvent selector4 loads signed descriptor byte+19 and compares it with the third EventCheck argument. Byte+20 is not read in this branch. Section29 events0–3 are type4/selector4 with +19 values `0,2,1,3`, respectively; therefore each is the matching state-specific candidate.

### Selector5 — SetBaseUser owner-change trigger

`Scene::Game::SetBaseUser(int,int,int)` calls `EventCheck(4,5,newOwner,0)` only on the owner-change path, after comparing the existing BASE_DATA owner at +0x04 with the proposed owner:
- ARMv7 entry `0x2CE2C`, EventCheck call `0x2CF38`;
- ARMv6 EventCheck call `0x2DEB0`.

CheckExtraEvent selector5 accepts signed descriptor byte+19 equal to4 as wildcard; otherwise it must equal `newOwner`. Section29 event5 is type4/selector5 with +19=4, so it is the wildcard owner-change candidate. The shared hasWinner gate still applies. Its 99-command body remains undecoded here.

### Selector7 — SetGameEnd entry/union/ruin predicate

SetGameEnd's second call pair uses `EventCheck(4,7,i,0)` for each qualifying state; the fourth argument is the zero `GetSoldier(i)` result required by the caller gate. In CheckExtraEvent selector7, the external state arguments are not used; the signed anchor state is read from descriptor byte+19.

Section29 event6 has anchor0. The paired native code requires:
1. `isEntryState(0)` is true;
2. `isRuinState(0)` is false;
3. for every other index0..3 that is an entry state, either `IsUnion(0,index)` is true or `isRuinState(index)` is true.

This is the exact Boolean structure from ARMv6/ARMv7, not a player-facing event name.

## 2. EventDataInit scheduling — type1 event index4

Section29 event4 is the sole type1 descriptor, at section offset `0x23E5`; byte+6=0, nested count3. EventDataInit type1 stores its index into the single deferred slot Script+`0x118`; it does not immediately call ReserveScript. The later RunStartScript consumer is distinct from type4 EventCheck reservation. No live transition or presentation is claimed.

## 3. Exact short-event records

| Event | Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x22D9` | `0x3BB1C` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 0 | 1 | `0x22E2` | `0x3BB25` | `01 0C 1A 1F 01 00 01 02 02 03 02 02 02 02` | `01 1A 1F 01 00 01 02 02 03 02 02 02 02` |
| 0 | 2 | `0x22F0` | `0x3BB33` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 0 | 3 | `0x22F9` | `0x3BB3C` | `04 04 00 00 07 01` | `04 00 00 07 01` |
| 0 | 4 | `0x22FF` | `0x3BB42` | `1C 01 0A` | `1C 0A` |
| 0 | 5 | `0x2302` | `0x3BB45` | `00 06 01 5B 02 00 01 00` | `00 01 5B 02 00 01 00` |
| 0 | 6 | `0x230A` | `0x3BB4D` | `28 01 01` | `28 01` |
| 1 | 0 | `0x232D` | `0x3BB70` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 1 | 1 | `0x2336` | `0x3BB79` | `01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02` | `01 1A 1F 01 02 01 02 02 03 02 02 02 02` |
| 1 | 2 | `0x2344` | `0x3BB87` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 1 | 3 | `0x234D` | `0x3BB90` | `04 04 00 00 09 01` | `04 00 00 09 01` |
| 1 | 4 | `0x2353` | `0x3BB96` | `2A 00` | `2A` |
| 2 | 0 | `0x2375` | `0x3BBB8` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 2 | 1 | `0x237E` | `0x3BBC1` | `01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02` | `01 1A 1F 01 01 01 02 02 03 02 02 02 02` |
| 2 | 2 | `0x238C` | `0x3BBCF` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 2 | 3 | `0x2395` | `0x3BBD8` | `04 04 00 00 0A 01` | `04 00 00 0A 01` |
| 2 | 4 | `0x239B` | `0x3BBDE` | `2A 00` | `2A` |
| 3 | 0 | `0x23BD` | `0x3BC00` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 3 | 1 | `0x23C6` | `0x3BC09` | `01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02` | `01 1A 1F 01 03 01 02 02 03 02 02 02 02` |
| 3 | 2 | `0x23D4` | `0x3BC17` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 3 | 3 | `0x23DD` | `0x3BC20` | `04 04 00 00 08 01` | `04 00 00 08 01` |
| 3 | 4 | `0x23E3` | `0x3BC26` | `2A 00` | `2A` |
| 4 | 0 | `0x2405` | `0x3BC48` | `1C 01 0A` | `1C 0A` |
| 4 | 1 | `0x2408` | `0x3BC4B` | `00 06 E1 5B 02 00 01 00` | `00 E1 5B 02 00 01 00` |
| 4 | 2 | `0x2410` | `0x3BC53` | `1C 01 0A` | `1C 0A` |
| 6 | 0 | `0x274C` | `0x3BF8F` | `1C 01 0A` | `1C 0A` |
| 6 | 1 | `0x274F` | `0x3BF92` | `00 06 00 5B 02 00 01 00` | `00 00 5B 02 00 01 00` |
| 6 | 2 | `0x2757` | `0x3BF9A` | `1C 01 0A` | `1C 0A` |
| 6 | 3 | `0x275A` | `0x3BF9D` | `01 0C 0B A9 00 00 01 00 00 01 00 01 01 01` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` |
| 6 | 4 | `0x2768` | `0x3BFAB` | `28 01 00` | `28 00` |

### Event0 — type4/selector4/state0

- cmd0 opcode22 toneScript: direction1 (fade in), duration8 ToneFunc update passes, RGB=(0,0,0), maximum alpha128, wait flag1; enters Script state22 until ToneFunc reaches duration.
- cmd1 opcode1 generalMessageScript: selected STATE_DATA index is byte+4 = 0. It obtains generalId from STATE_DATA[0]+0x14 and emits `addEventText(1,26+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`.
- cmd2 opcode22: direction0 (fade out), duration8, RGB=(0,0,128), maximum alpha128, wait flag1.
- cmd3 opcode4 flagScript: group0, bit7, operation1/set.
- cmd4 opcode28 wait10 = 20 Script/EventCtrl update passes.
- cmd5 opcode0 messageScript: exact EventData tuple `(2,1,0,0)`.
- cmd6 opcode40 gameEndScript: stores signed result selector1 in Game+`0xA850` and calls ScriptStackClear. This proves the numeric write and stack clear, not a result label.

### Events1, 2 and3 — type4/selector4/states2,1,3

Each repeats the cmd0 tone-in / cmd2 tone-out pair (duration8, alpha128, wait state22). Cmd1 opcode1 selects STATE_DATA indices2,1,3 respectively, using the same dynamic generalId formula with base byte26. Cmd3 opcode4 sets group0 bits9,10,8 respectively. Cmd4 opcode42 ScriptFuncEnd ends the event scene.

### Event4 — type1 deferred body

- cmd0 opcode28 wait10 =20 update passes;
- cmd1 opcode0 emits EventData tuple `(2,225,0,0)` (field1 is raw unsigned byte 0xE1, not the wire-length byte);
- cmd2 opcode28 wait10 =20 update passes.

There is no explicit opcode42; normal end-of-list handling closes the stream. EventDataInit stores the event index in Script+0x118 after its appearance gate passes.

### Event6 — type4/selector7/anchor0

- cmd0 opcode28 wait10 =20 update passes;
- cmd1 opcode0 emits EventData tuple `(2,0,0,0)`;
- cmd2 opcode28 wait10 =20 update passes;
- cmd3 opcode1 selects STATE_DATA[0], using base byte11 and the dynamic generalId formula: `addEventText(0,11+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`;
- cmd4 opcode40 stores signed result selector0 in Game+`0xA850` and clears ScriptStack.

The opcode1 dynamic formula and numeric fields are native-confirmed; actual generalId values and localized output remain unknown.

## 4. Confirmed / inferred / open boundary

**Confirmed:** all 30 wire/native records above; SetGameEnd selector4/7 callsites and per-state gates; SetBaseUser selector5 owner-change call; type1 deferred slot; event0–3 and event6 command effects.

**Open:** event5's 99 nested commands; runtime generalId values; localized text and visual presentation; which runtime Free Map transition consumes the deferred type1 slot; user-facing labels for group0 bits7/8/9/10 and result selector0/1. Do not infer descriptor order as execution order.

## 5. Next bounded native task

Decode all99 commands of section29 event5/type4/selector5. Preserve every wire/native record, section/file offset, branch target and exact ARMv6/ARMv7 handler. Resolve ownership-change gate inputs, loops, EventText tuples, flags, waits, effects and terminal behavior without inventing user-facing labels.


## 6. Event5 / type4 / selector5 — 99-command census and first branch

Descriptor:
- section offset `0x2413`; file offset `0x3BB56`;
- `06 04 1D 02 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00`;
- signed type byte+1=4; selector byte+18=5; signed wildcard byte+19=4; nested count99.

The 99 raw records are listed below. The wire record retains marker, signed-length byte, and payload. The native string is the marker+payload consumed by Script::ScriptFunc after the length byte is removed. File offsets are absolute in the original `freemap.dat`.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2433` | `0x3BC76` | `29 00` | `29` |
| 1 | `0x2435` | `0x3BC78` | `25 0D 00 00 62 01 00 00 00 04 00 00 00 00 0F` | `25 00 00 62 01 00 00 00 04 00 00 00 00 0F` |
| 2 | `0x2444` | `0x3BC87` | `29 00` | `29` |
| 3 | `0x2446` | `0x3BC89` | `25 06 05 00 0E 00 00 00` | `25 05 00 0E 00 00 00` |
| 4 | `0x244E` | `0x3BC91` | `25 06 01 00 0E 00 07 80` | `25 01 00 0E 00 07 80` |
| 5 | `0x2456` | `0x3BC99` | `25 06 01 00 0E 00 0E 80` | `25 01 00 0E 00 0E 80` |
| 6 | `0x245E` | `0x3BCA1` | `25 0D 00 00 08 01 00 01 04 00 00 00 00 00 19` | `25 00 00 08 01 00 01 04 00 00 00 00 00 19` |
| 7 | `0x246D` | `0x3BCB0` | `26 02 00 0E` | `26 00 0E` |
| 8 | `0x2471` | `0x3BCB4` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 9 | `0x247A` | `0x3BCBD` | `01 0C 3D A9 00 00 01 01 01 01 00 01 01 01` | `01 3D A9 00 00 01 01 01 01 00 01 01 01` |
| 10 | `0x2488` | `0x3BCCB` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 11 | `0x2491` | `0x3BCD4` | `04 04 00 00 0E 01` | `04 00 00 0E 01` |
| 12 | `0x2497` | `0x3BCDA` | `04 04 00 00 15 00` | `04 00 00 15 00` |
| 13 | `0x249D` | `0x3BCE0` | `26 02 00 61` | `26 00 61` |
| 14 | `0x24A1` | `0x3BCE4` | `29 00` | `29` |
| 15 | `0x24A3` | `0x3BCE6` | `25 06 05 00 1A 03 00 00` | `25 05 00 1A 03 00 00` |
| 16 | `0x24AB` | `0x3BCEE` | `25 06 01 00 1A 00 08 80` | `25 01 00 1A 00 08 80` |
| 17 | `0x24B3` | `0x3BCF6` | `25 06 01 00 1A 00 0F 80` | `25 01 00 1A 00 0F 80` |
| 18 | `0x24BB` | `0x3BCFE` | `25 0D 00 00 14 01 00 04 04 00 00 00 00 00 19` | `25 00 00 14 01 00 04 04 00 00 00 00 00 19` |
| 19 | `0x24CA` | `0x3BD0D` | `26 02 00 1A` | `26 00 1A` |
| 20 | `0x24CE` | `0x3BD11` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 21 | `0x24D7` | `0x3BD1A` | `01 0C 3D A9 00 03 01 01 01 01 00 01 01 01` | `01 3D A9 00 03 01 01 01 01 00 01 01 01` |
| 22 | `0x24E5` | `0x3BD28` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 23 | `0x24EE` | `0x3BD31` | `04 04 00 00 0F 01` | `04 00 00 0F 01` |
| 24 | `0x24F4` | `0x3BD37` | `04 04 00 00 16 00` | `04 00 00 16 00` |
| 25 | `0x24FA` | `0x3BD3D` | `26 02 00 61` | `26 00 61` |
| 26 | `0x24FE` | `0x3BD41` | `29 00` | `29` |
| 27 | `0x2500` | `0x3BD43` | `25 06 05 00 26 03 00 00` | `25 05 00 26 03 00 00` |
| 28 | `0x2508` | `0x3BD4B` | `25 06 01 00 26 00 09 80` | `25 01 00 26 00 09 80` |
| 29 | `0x2510` | `0x3BD53` | `25 06 01 00 26 00 10 80` | `25 01 00 26 00 10 80` |
| 30 | `0x2518` | `0x3BD5B` | `25 0D 00 00 20 01 00 03 04 00 00 00 00 00 19` | `25 00 00 20 01 00 03 04 00 00 00 00 00 19` |
| 31 | `0x2527` | `0x3BD6A` | `26 02 00 26` | `26 00 26` |
| 32 | `0x252B` | `0x3BD6E` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 33 | `0x2534` | `0x3BD77` | `01 0C 3D A9 00 02 01 01 01 01 00 01 01 01` | `01 3D A9 00 02 01 01 01 01 00 01 01 01` |
| 34 | `0x2542` | `0x3BD85` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 35 | `0x254B` | `0x3BD8E` | `04 04 00 00 10 01` | `04 00 00 10 01` |
| 36 | `0x2551` | `0x3BD94` | `04 04 00 00 17 00` | `04 00 00 17 00` |
| 37 | `0x2557` | `0x3BD9A` | `26 02 00 61` | `26 00 61` |
| 38 | `0x255B` | `0x3BD9E` | `29 00` | `29` |
| 39 | `0x255D` | `0x3BDA0` | `25 06 05 00 32 03 00 00` | `25 05 00 32 03 00 00` |
| 40 | `0x2565` | `0x3BDA8` | `25 06 01 00 32 00 0A 80` | `25 01 00 32 00 0A 80` |
| 41 | `0x256D` | `0x3BDB0` | `25 06 01 00 32 00 11 80` | `25 01 00 32 00 11 80` |
| 42 | `0x2575` | `0x3BDB8` | `25 0D 00 00 2C 01 00 02 04 00 00 00 00 00 19` | `25 00 00 2C 01 00 02 04 00 00 00 00 00 19` |
| 43 | `0x2584` | `0x3BDC7` | `26 02 00 32` | `26 00 32` |
| 44 | `0x2588` | `0x3BDCB` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 45 | `0x2591` | `0x3BDD4` | `01 0C 3D A9 00 01 01 01 01 01 00 01 01 01` | `01 3D A9 00 01 01 01 01 01 00 01 01 01` |
| 46 | `0x259F` | `0x3BDE2` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 47 | `0x25A8` | `0x3BDEB` | `04 04 00 00 11 01` | `04 00 00 11 01` |
| 48 | `0x25AE` | `0x3BDF1` | `04 04 00 00 18 00` | `04 00 00 18 00` |
| 49 | `0x25B4` | `0x3BDF7` | `26 02 00 61` | `26 00 61` |
| 50 | `0x25B8` | `0x3BDFB` | `29 00` | `29` |
| 51 | `0x25BA` | `0x3BDFD` | `25 06 05 00 3E 03 00 00` | `25 05 00 3E 03 00 00` |
| 52 | `0x25C2` | `0x3BE05` | `25 06 01 00 3E 00 07 80` | `25 01 00 3E 00 07 80` |
| 53 | `0x25CA` | `0x3BE0D` | `25 06 01 00 3E 00 15 80` | `25 01 00 3E 00 15 80` |
| 54 | `0x25D2` | `0x3BE15` | `25 0D 00 00 38 01 00 01 05 00 00 00 00 00 04` | `25 00 00 38 01 00 01 05 00 00 00 00 00 04` |
| 55 | `0x25E1` | `0x3BE24` | `26 02 00 3E` | `26 00 3E` |
| 56 | `0x25E5` | `0x3BE28` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 57 | `0x25EE` | `0x3BE31` | `01 0C 4B A9 00 00 01 00 00 01 00 01 01 01` | `01 4B A9 00 00 01 00 00 01 00 01 01 01` |
| 58 | `0x25FC` | `0x3BE3F` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 59 | `0x2605` | `0x3BE48` | `04 04 00 00 0E 00` | `04 00 00 0E 00` |
| 60 | `0x260B` | `0x3BE4E` | `04 04 00 00 15 01` | `04 00 00 15 01` |
| 61 | `0x2611` | `0x3BE54` | `26 02 00 61` | `26 00 61` |
| 62 | `0x2615` | `0x3BE58` | `29 00` | `29` |
| 63 | `0x2617` | `0x3BE5A` | `25 06 05 00 4A 03 00 00` | `25 05 00 4A 03 00 00` |
| 64 | `0x261F` | `0x3BE62` | `25 06 01 00 4A 00 08 80` | `25 01 00 4A 00 08 80` |
| 65 | `0x2627` | `0x3BE6A` | `25 06 01 00 4A 00 16 80` | `25 01 00 4A 00 16 80` |
| 66 | `0x262F` | `0x3BE72` | `25 0D 00 00 44 01 00 04 05 00 00 00 00 00 04` | `25 00 00 44 01 00 04 05 00 00 00 00 00 04` |
| 67 | `0x263E` | `0x3BE81` | `26 02 00 4A` | `26 00 4A` |
| 68 | `0x2642` | `0x3BE85` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 69 | `0x264B` | `0x3BE8E` | `01 0C 4B A9 00 03 01 00 00 01 00 01 01 01` | `01 4B A9 00 03 01 00 00 01 00 01 01 01` |
| 70 | `0x2659` | `0x3BE9C` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 71 | `0x2662` | `0x3BEA5` | `04 04 00 00 0F 00` | `04 00 00 0F 00` |
| 72 | `0x2668` | `0x3BEAB` | `04 04 00 00 16 01` | `04 00 00 16 01` |
| 73 | `0x266E` | `0x3BEB1` | `26 02 00 61` | `26 00 61` |
| 74 | `0x2672` | `0x3BEB5` | `29 00` | `29` |
| 75 | `0x2674` | `0x3BEB7` | `25 06 05 00 56 03 00 00` | `25 05 00 56 03 00 00` |
| 76 | `0x267C` | `0x3BEBF` | `25 06 01 00 56 00 09 80` | `25 01 00 56 00 09 80` |
| 77 | `0x2684` | `0x3BEC7` | `25 06 01 00 56 00 17 80` | `25 01 00 56 00 17 80` |
| 78 | `0x268C` | `0x3BECF` | `25 0D 00 00 50 01 00 03 05 00 00 00 00 00 04` | `25 00 00 50 01 00 03 05 00 00 00 00 00 04` |
| 79 | `0x269B` | `0x3BEDE` | `26 02 00 56` | `26 00 56` |
| 80 | `0x269F` | `0x3BEE2` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 81 | `0x26A8` | `0x3BEEB` | `01 0C 4B A9 00 01 01 00 00 01 00 01 01 01` | `01 4B A9 00 01 01 00 00 01 00 01 01 01` |
| 82 | `0x26B6` | `0x3BEF9` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 83 | `0x26BF` | `0x3BF02` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 84 | `0x26C5` | `0x3BF08` | `04 04 00 00 17 01` | `04 00 00 17 01` |
| 85 | `0x26CB` | `0x3BF0E` | `26 02 00 61` | `26 00 61` |
| 86 | `0x26CF` | `0x3BF12` | `29 00` | `29` |
| 87 | `0x26D1` | `0x3BF14` | `25 06 05 00 62 03 00 00` | `25 05 00 62 03 00 00` |
| 88 | `0x26D9` | `0x3BF1C` | `25 06 01 00 62 00 0A 80` | `25 01 00 62 00 0A 80` |
| 89 | `0x26E1` | `0x3BF24` | `25 06 01 00 62 00 18 80` | `25 01 00 62 00 18 80` |
| 90 | `0x26E9` | `0x3BF2C` | `25 0D 00 00 5C 01 00 02 05 00 00 00 00 00 04` | `25 00 00 5C 01 00 02 05 00 00 00 00 00 04` |
| 91 | `0x26F8` | `0x3BF3B` | `26 02 00 62` | `26 00 62` |
| 92 | `0x26FC` | `0x3BF3F` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 93 | `0x2705` | `0x3BF48` | `01 0C 4B A9 00 04 01 00 00 01 00 01 01 01` | `01 4B A9 00 04 01 00 00 01 00 01 01 01` |
| 94 | `0x2713` | `0x3BF56` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 95 | `0x271C` | `0x3BF5F` | `04 04 00 00 11 00` | `04 00 00 11 00` |
| 96 | `0x2722` | `0x3BF65` | `04 04 00 00 18 01` | `04 00 00 18 01` |
| 97 | `0x2728` | `0x3BF6B` | `29 00` | `29` |
| 98 | `0x272A` | `0x3BF6D` | `2A 00` | `2A` |

### Command-class census

| Opcode | Handler / path | Count |
|---:|---|---:|
| 1 | generalMessageScript | 8 |
| 4 | flagScript | 16 |
| 22 | toneScript | 16 |
| 37 | ifScript | 33 |
| 38 | gotoScript | 15 |
| 41 | shared command-cursor advance | 10 |
| 42 | ScriptFuncEnd | 1 |
| **Total** | | **99** |

### Confirmed top-level branch

- Command1 (section offset `0x2435`) is opcode37 category0, encoded target98. Condition operands are command bytes+4..+12: first expression is `GetExpressionVariable(type=1, argument=0)` = `Game::getNeutralBaseCount()`; comparison operator4; second operand is literal15. Native category0 comparison evaluates the second resolved value `B` against first resolved value `A`, so operator4 is `B <= A`. The branch is therefore true when `15 <= neutralBaseCount`, i.e. neutral base count is at least15. A true result jumps directly to command98 ScriptFuncEnd; values below15 continue. This interpretation is based on the paired ConditionCheck implementation and the GetExpressionVariable selector map, not the ifScript name.
- Command3 (category5) tests entry-state bit0 against expected0 and branches to command14 when the predicate is true. Therefore the command block beginning at command8 is bypassed when state0 is not an entry state.
- Commands4 and5 (category1) check group0 bit7 and group0 bit14 respectively, each expecting the bit set; either true predicate branches to command14. The command block beginning at8 is therefore reached only when both bits are clear and state0 is an entry state.
- Command6 (category0) compares `GetBaseCount(state0)` with literal25 using operator4; true means `25 <= baseCount(state0)`, branching to command8. If false, command7 gotoScript routes to command14.
- First-segment outcome: only when neutralBaseCount<15, state0 is entered, group0 bits7 and14 are clear, and state0's base count is at least25 does the first tone/message/flag segment execute. No game-facing name is assigned to these flags or this segment.

### Semantic checkpoint

The complete repeated-block scan, exact SetBaseUser caller ordering, all eight state/count branches, tone/message values and two source-confirmed asymmetries are recorded in §7 below. Player-facing meaning remains Open.


### Wire-record correction — 2026-12-19

The first event5 table draft had eight opcode37 category-0 wire rows with an erroneous `0x13` length byte and one omitted payload byte. The original source records at section offsets `0x245E`, `0x24BB`, `0x2518`, `0x2575`, `0x25D2`, `0x262F`, `0x268C`, and `0x26E9` each carry length `0x0D` and a complete 13-byte payload. Command42's operator byte is also corrected from the first transcription's `0x05` to source byte `0x04`. The table above now reflects the source bytes exactly.

Independent full-table validation succeeds for all99 rows: wire byte1 equals payload length; native string is exactly marker+payload after removing the wire-length byte; and file offset equals `0x39843 + section_offset`. SHA-256 of concatenated native command strings: `c157c0a1429872e8853dfcbd31594e1651db2c0cc17f011a500ff0b4d1cfd687`.
## 7. Event5 semantic reconstruction — paired ARMv6/ARMv7

### SetBaseUser caller order

The owner-change caller is confirmed directly in both disassemblies:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | 0x2CE2C | 0x2DDA4 |
| BASE_DATA base_type_index read / -1 gate | 0x2CEE8 / 0x2CEFC–0x2CF0C | 0x2E860 / 0x2DE70–0x2DE80 |
| Existing owner read and proposed-owner comparison | 0x2CF00–0x2CF1C | 0x2DE78–0x2DE94 |
| EventCheck(4,5,newOwner,0) | 0x2CF38 | 0x2DEB0 |
| Later BASE_DATA+0x04 new-owner store | 0x2D120 | 0x2E098 |

The EventCheck path is reached only for a valid base row (base_type_index != -1) where the old owner differs from proposed newOwner. Section29 event5 has selector5 and descriptor+19=4, which is the CheckExtraEvent wildcard. The check is therefore eligible for any passed newOwner, still subject to the common hasWinner gate. EventCheck reserves the Script; it does not execute the 99-command body inline. The EventCheck call precedes the later BASE_DATA+0x04 owner store.

### ConditionCheck semantics

- Category0 compares B op A. Opcode4 is true when B<=A; opcode5 is true when B>=A.
- Expression selector type1: argument0 is GetNeutralBaseCount(); arguments1..4 are GetBaseCount(argument-1).
- Category1 checks EventFlag(group,bit,3), then compares the result with the high-bit expected value. All event5 category1 predicates use group0 and expected1; a set bit takes the ifScript branch.
- Category5 compares isEntryState(index) with expected0. A not-entered state therefore takes the ifScript branch and skips that candidate block.

### Global gate and ordered candidate blocks

Command1 tests GetNeutralBaseCount()>=15 and, when true, jumps directly to command98 ScriptFuncEnd. Otherwise the script scans the high-count candidates first (>=25), then low-count candidates (<=4). In both passes the state/count order is 0,3,2,1. Every successful candidate jumps to common command97/98, so at most one tone/message block is selected.

| Candidate | Commands | Entry-state gate | Group0 gate bits (both must be clear) | Base-count predicate | GeneralMessage state | Successful flag writes |
|---|---:|---|---|---|---:|---|
| High A | 3–13 | state0 | 7,14 | GetBaseCount(0)>=25 | 0 | set14, clear21 |
| High B | 15–25 | state3 | 8,15 | GetBaseCount(3)>=25 | 3 | set15, clear22 |
| High C | 27–37 | state2 | 9,16 | GetBaseCount(2)>=25 | 2 | set16, clear23 |
| High D | 39–49 | **state2** | 10,17 | GetBaseCount(1)>=25 | 1 | set17, clear24 |
| Low A | 51–61 | state0 | 7,21 | GetBaseCount(0)<=4 | 0 | clear14, set21 |
| Low B | 63–73 | state3 | 8,22 | GetBaseCount(3)<=4 | 3 | clear15, set22 |
| Low C | 75–85 | state2 | 9,23 | GetBaseCount(2)<=4 | 2 | clear16, set23 |
| Low D | 87–97 | state1 | 10,24 | GetBaseCount(1)<=4 | 1 | **clear16**, set24 |

The first category5/category1 checks in each candidate jump to the next candidate when the entry state is absent or either gate bit is already set. The category0 count branch selects the action block only when its threshold is met; the adjacent goto skips to the next candidate when it is not. A successful block's final goto targets command97 (shared cursor advance), then command98 ends the script. Values in the interval 5..24 satisfy neither per-state threshold.

### Source-confirmed asymmetries — preserve exactly

1. **High D entry-state mismatch:** command39 checks isEntryState(2)==0, while command42 checks GetBaseCount(1)>=25 and command45 selects STATE_DATA[1] for the general message. Do not normalize its entry-state index to1.
2. **Low D flag-write mismatch:** command95 clears group0 bit16, while High D sets bit17 and clears bit24. The preceding low candidates clear their matching high-result bits (14,15,16); the last candidate does not. Do not silently change command95 to bit17.

The first-pass gate bits7–10 are not written by this event. All flag commands are group0; the special SaveData::Skip persistence tail documented for group2 EventFlag mutations does not apply here. Their external writers/authored meaning remain Open.

### Tone and dynamic general messages

The 16 opcode22 commands form eight tone-in/out pairs. Each uses duration6 ToneFunc update passes, RGB=(0,0,0), maximum alpha128 and wait flag1. Direction1 fades in; direction0 fades out and disables the overlay at completion. The native draw path is a 320×480 rectangle; no wall-clock/frame conversion is inferred.

Eight opcode1 generalMessageScript commands occur at indices 9,21,33,45,57,69,81,93. High-pass messages use base byte61; low-pass messages use base byte75. Selected STATE_DATA indexes in each pass are 0,3,2,1. The native formula is:
addEventText(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId]),
where generalId is read dynamically from selected STATE_DATA+0x14 and generalOffset begins [0,5,10,15,24,29,34,20,21,22,23,22]. Actual generalId values and localized strings remain Open. Conditional on IDs0..6, the high-pass payload calculates field3 values [1,6,11,15,25,30,35], and low-pass [2,7,12,17,26,31,34].

### Confirmed / inferred / open

**Confirmed:** all99 event5 commands and exact wire/native records; caller/descriptor gate; global neutral-base threshold; all eight candidate predicates, target indexes, tone/message and raw flag writes; both source asymmetries.

**Inferred only:** the high/low passes may be paired count-state notifications because their flag changes partially complement each other. Their authored purpose is not established.

**Open:** runtime neutral/base counts, entry bits and group0 flags; runtime general IDs and localized text; actual branch selected during play; external writers/readers and user-facing meaning of group0 bits7–24.


### Final two command-record correction — 2026-12-19

The first table transcription incorrectly showed command97 as `26 02 00 61` (opcode0 messageScript, four wire bytes). The original source bytes are `29 00` (opcode41 shared cursor advance, two wire bytes). Consequently, command98 was also displayed two bytes late at `0x272C` / `0x3BF6F`. The corrected command98 start is `0x272A` / `0x3BF6D`; its `2A 00` record ends exactly at `0x272C`, the next event descriptor boundary. Replaying all99 original wire records from `0x2433` gives command97 at `0x2728`, command98 at `0x272A`, and final cursor `0x272C`. All preceding97 row offsets, native command strings and source stream SHA remain unchanged. The command graph already described the shared command97 advance followed by command98 ScriptFuncEnd; this correction makes the byte table agree with that control-flow analysis.

### SetGameEnd EventCheck fourth-argument correction — 2026-12-19

The earlier prose/table duplicated the state index into EventCheck argument4. Paired ARMv6/ARMv7 disassembly shows the caller preserves the `GetSoldier(i)` return as argument4 and enters the EventCheck pair only when that return is zero. Argument3 is explicitly the state index `i` (it is the value compared to descriptor byte+19 by CheckExtraEvent selector4); argument4 is `0`. The exact tuples are therefore `EventCheck(4,4,i,0)` and `EventCheck(4,7,i,0)`. This does not change the selector4 match or selector7 anchor logic; selector7 obtains its reference state from descriptor byte+19 and does not use either external state argument in its predicate. V7/V6 caller PCs remain as listed above.

### Selector7 caller-argument correction — 2026-12-19

A fresh paired disassembly check against the original executable corrects the earlier shorthand above: each eligible SetGameEnd state gate calls selector7 as EventCheck(4,7,0,0), not EventCheck(4,7,i,0). The state index i is used by the preceding selector4 call EventCheck(4,4,i,0); the subsequent selector7 call copies the already-checked GetSoldier(i)==0 result into both r3 and the stack argument. CheckExtraEvent selector7 ignores those external integer arguments and reads its signed anchor from descriptor byte+19. For section29 event6 (anchor0), the full predicate remains: entryState(0) and not ruinState(0), plus every other entered state must be unioned with0 or ruined. See the paired instruction-by-instruction correction in docs/FREEMAP_SECTION24_NATIVE_CALLER_TRACE_NOTES.md.
