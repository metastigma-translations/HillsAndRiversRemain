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

| State | `EventCheck(4,4,i,i)` V7 | `EventCheck(4,7,i,i)` V7 | V6 pair |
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

SetGameEnd's second call pair uses `EventCheck(4,7,i,i)` for each qualifying state. In CheckExtraEvent selector7, the external state arguments are not used; the signed anchor state is read from descriptor byte+19.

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
