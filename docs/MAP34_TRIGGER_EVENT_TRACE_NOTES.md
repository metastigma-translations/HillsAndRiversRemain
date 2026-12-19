# Map 34 / section 35 — native event trace

Source resource: original `freemap.dat`, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`, 329,995 bytes. Original executable behavior is cross-referenced against paired ARMv6/ARMv7 native notes; do not infer semantics from symbol names alone.

## 1. Section and event directory

- Game Map ID 34 is 1-based DAT section35.
- Section bounds `[0x45550,0x4707B)`, size `0x1B2B`.
- Prefix mode0/control `0x0C`; 12 prefix entries with lengths `[0,6,8,12,8,6,4,10,12,14,14,14]`.
- Prefix table starts at section offset `0x0FEC`; first signed BE16 value is 26.
- All 256 chained signed-BE16 cursor reads finish at section offset `0x17F0`; event count is 5.
- All five event records parse exactly to section end `0x1B2B`; trailing bytes 0.

| Event | Descriptor section/file offset | Type | Raw 30-byte descriptor | +6 | +18 selector | signed +19 | signed +20 | Nested commands |
|---:|---|---:|---|---:|---:|---:|---:|---:|
| 0 | `0x17F1 / 0x46D41` | 0 | `000012010101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 6 |
| 1 | `0x183A / 0x46D8A` | 1 | `010112020101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 45 |
| 2 | `0x1957 / 0x46EA7` | 4 | `020412030101000000000000000000000000040000000000000000000000` | 0 | 4 | 0 | 0 | 7 |
| 3 | `0x19A5 / 0x46EF5` | 4 | `030413030101000000000000000000000000040100000000000000000000` | 0 | 4 | 1 | 0 | 19 |
| 4 | `0x1A26 / 0x46F76` | 4 | `040412050101000001000005000000000006050400000000000000000000` | 0 | 5 | 4 | 0 | 51 |

**Parser boundary reminder:** a nested wire record is `marker:u8, signed_length:s8, payload[length]`. Native command strings contain `marker + payload`; the signed-length header is not command byte +1. All command hashes and opcodes below use the resulting string, not the wire header.

Command stream checksums:

| Event | Wire bytes | Wire-record SHA-256 | Concatenated native command strings SHA-256 |
|---:|---:|---|---|
| 0 | 41 | `2c315aa7ce296d55bf399dd853519d6395faab3b4577f24fa827b703facf28dd` | `bc178bcd858f29bdc48c88f8fa57e5f548acc1ad7561b403d54fa652710fc989` |
| 1 | 253 | `4067b5b6fb5fa023155f816a82c0b6629ca912a5c60300702f70aec804bcec92` | `606c0a47c87fad59587c3be59750b058c28c6700f208d31b115d561871694041` |
| 2 | 46 | `1ad33b81d6a9b7444ea6954ed14c5c7e3327cb19dbf397aa752dc5a7a3b2666e` | `46d405190c7afd9d0635d26cb9315d24f9233616abc0add2f7a021743fe30aae` |
| 3 | 97 | `94a00c9d7fdc58f8ee494037197fcb0a287019e0a52d66161c312e8bc897ebd4` | `02f82c08d510ac61bd641ad8f7f0835878607c0db59dd7d38cf8860c1d889d3e` |
| 4 | 229 | `dde77cc4fc180ab35a9f1593db64998352cfd263bbcf5156b398bceddeebcdb7` | `44e20b772c4b029391fa5e96466fa717c9f744424ec775487dfe7198871bfcdc` |

## 2. Trigger routing for type-4 records

Events2/3 are selector4 records. `SetGameEnd()` calls `EventCheck(4,4,state,0)` across state slots0..3. Selector4 compares signed descriptor byte +19 exactly against EventCheck argument3, so event2 (+19=0) is selected for state0 and event3 (+19=1) for state1. EventCheck argument4 is the `GetSoldier(state)` return and is zero under SetGameEnd's caller gate.

Event4 is selector5. Selector5 reads signed byte +19 only; value4 is wildcard and +20 is not read. The confirmed SetBaseUser owner-change path calls `EventCheck(4,5,newOwner,0)`. Paired call PCs reused from the native caller audit: ARMv7 SetBaseUser entry/old-owner compare/EventCheck call `0x2CE2C/0x2CF10/0x2CF38`; ARMv6 `0x2DDA4/0x2DE88/0x2DEB0`. Event4 is therefore the Map34 type-4 candidate for a real ownership transfer, subject to EventCheck queue/winner handling.

The common selector dispatch is documented in `MAP32_TRIGGER_EVENT_TRACE_NOTES.md` §2.1 and §2.3/§2.7. Event4 is not inferred to be a SetGameEnd event merely because its type byte is 4.

## 3. Event0 — six-command immediate startup script

Descriptor section `0x17F1`, file `0x46D41`; nested strings begin section `0x1811`, file `0x46D61`.

| Index | Section/file offset | Native command string | Decode |
|---:|---|---|---|
| 0 | `0x1811 / 0x46D61` | `25 01 00 02 00 36 02` | Opcode37 ifScript category1, target2; EventFlag group2 bit54 expected clear. |
| 1 | `0x1819 / 0x46D69` | `23 01 00 05` | Opcode35 skipGoto: enable1, target5. Reached when bit54 is set. |
| 2 | `0x181E / 0x46D6E` | `1F 02` | Opcode31 requests BGM track2. |
| 3 | `0x1821 / 0x46D71` | `02 00 6E C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 sentenceScript; handler does not read the command payload. |
| 4 | `0x1835 / 0x46D85` | `1C 0F` | Opcode28 waitScript(15), if reached. |
| 5 | `0x1838 / 0x46D88` | `2A` | Opcode42 ScriptFuncEnd. |

Category1 operands encode BE16 bit index `0x0036=54` and selector byte `0x02` (group2, expected state clear). If bit54 is clear, ifScript branches directly to command2. If set, it falls through and command1 configures Script+0x11C skip target5; skipGoto configures a target and does not jump immediately.

On Free Map selector1, sentenceScript increments Script+0x10C itself, returns0, and the common ScriptFunc postamble increments it again (ARMv7 postamble `0x73B94–0x73BC0`; ARMv6 `0x753D8–0x75404`). Starting at command3, the double advance skips command4 waitScript(15) and reaches command5. Event0 therefore does not impose that 15-value wait on this path.

## 4. Event1 — 45-command deferred startup script

Descriptor section `0x183A`, file `0x46D8A`; nested strings begin section `0x185A`, file `0x46DAA`.

### 4.1 Complete command sequence

| Index | Section offset | Command string | Native decode |
|---:|---:|---|---|
| 0 | `0x185A` | `25010002003602` | ifScript category1 target2; group2 bit54 expected clear. |
| 1 | `0x1862` | `2301002c` | skipGoto enable1, target44 (when bit54 is set). |
| 2 | `0x1867` | `29` | Opcode41 cursor advance. |
| 3 | `0x1869` | `1c0a` | Wait20 EventCtrl passes. |
| 4 | `0x186C` | `12000b0202000000000101` | effectScript: selector11, placement mode2, STATE_DATA index0, wait flag1; plays the state0 head-base YAS and waits for completion. |
| 5 | `0x1879` | `1c0a` | Wait20 passes. |
| 6 | `0x187C` | `006fa900050102` | EventText tuple `(0,111,2,5)`. |
| 7 | `0x1884` | `1c05` | Wait10 passes. |
| 8 | `0x1887` | `00701f01150109` | EventText tuple `(1,112,9,21)`. |
| 9 | `0x188F` | `1c05` | Wait10. |
| 10 | `0x1892` | `0071a900050102` | EventText tuple `(0,113,2,5)`. |
| 11 | `0x189A` | `1c0a` | Wait20. |
| 12 | `0x189D` | `160108000000ff01` | Tone fade-in; duration8 ToneFunc passes, RGB0/0/255, alpha255, wait enabled. |
| 13 | `0x18A6` | `1c0a` | Wait20. |
| 14 | `0x18A9` | `18ff0307ff0001` | MapScroll to explicit matrix coordinate `(3,7)`; enters state24 until target reached. |
| 15 | `0x18B1` | `160008000000ff01` | Tone fade-out, duration8, wait enabled. |
| 16 | `0x18BA` | `1c0a` | Wait20. |
| 17 | `0x18BD` | `0072a900050102` | EventText `(0,114,2,5)`. |
| 18 | `0x18C5` | `1c05` | Wait10. |
| 19 | `0x18C8` | `00731f01140108` | EventText `(1,115,8,20)`. |
| 20 | `0x18D0` | `1c05` | Wait10. |
| 21 | `0x18D3` | `0074a900050102` | EventText `(0,116,2,5)`. |
| 22 | `0x18DB` | `1c05` | Wait10. |
| 23 | `0x18DE` | `00751f01140108` | EventText `(1,117,8,20)`. |
| 24 | `0x18E6` | `1c05` | Wait10. |
| 25 | `0x18E9` | `0076a900050102` | EventText `(0,118,2,5)`. |
| 26 | `0x18F1` | `1c05` | Wait10. |
| 27 | `0x18F4` | `00771f01140108` | EventText `(1,119,8,20)`. |
| 28 | `0x18FC` | `1c05` | Wait10. |
| 29 | `0x18FF` | `0078a900050102` | EventText `(0,120,2,5)`. |
| 30 | `0x1907` | `1c05` | Wait10. |
| 31 | `0x190A` | `00791f01140108` | EventText `(1,121,8,20)`. |
| 32 | `0x1912` | `1c05` | Wait10. |
| 33 | `0x1915` | `007aa900150109` | EventText `(0,122,9,21)`. |
| 34 | `0x191D` | `1c05` | Wait10. |
| 35 | `0x1920` | `007ba900050102` | EventText `(0,123,2,5)`. |
| 36 | `0x1928` | `1c05` | Wait10. |
| 37 | `0x192B` | `007c1f01140108` | EventText `(1,124,8,20)`. |
| 38 | `0x1933` | `1c0f` | Wait30. |
| 39 | `0x1936` | `18 00 00 08 00 03` | MapScroll to STATE_DATA[0]'s head base; enters state24 until target reached. |
| 40 | `0x193E` | `1c0a` | Wait20. |
| 41 | `0x1941` | `007d5b021e0100` | EventText `(2,125,0,30)`. |
| 42 | `0x1949` | `1e00010014` | Opcode30 bgmFadeScript gate byte +1=0: no BGM change. |
| 43 | `0x194F` | `0402003601` | Opcode4 flagScript: set EventFlag group2 bit54; this invokes native group2 SaveData::Skip persistence tail. |
| 44 | `0x1955` | `2a` | Opcode42 ScriptFuncEnd. |

All EventText tuples above use the native opcode0 argument order `(cmd[+3],cmd[+1],s8(cmd[+6]),cmd[+4])`. Wait values are multiplied by two and count EventCtrl update passes; mapScroll/effect/tone states release through their own consumers, not fixed wall-clock durations.

### 4.2 Shared first-visit/revisit condition

Event1 command0 repeats the group2-bit54-clear check from event0. If bit54 is clear, it branches directly to command2 and bypasses skip-target configuration. If bit54 is set, command1 configures Script skip target44, but execution continues through the sequence unless a separate skip request consumes that target. Command43 then sets group2 bit54 and the native group2 flag-write tail saves the 16-word group2 array through SaveData::Skip.

### 4.3 Actual execution order

Event0/type0 is reserved immediately during EventDataInit. Event1/type1 is stored in Script+0x118 and released later by RunStartScript. Map ID34 belongs to the confirmed Free Map IDs29–34 route: Game::updateMapView calls RunStartScript before toStartAnimation; RunStartScript reserves event1 behind event0. Both startup scripts therefore drain in queue order **event0 then event1**, before the later `b_start_001.yas` start animation. The generic paired caller PCs are documented in `GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md` (updateMapView RunStartScript V7 `0x17288`, V6 `0x17E38`). The later RunStartScript in toStartAnimation observes +0x118 already cleared and does not enqueue event1 again.

**Inferred:** group2 bit54 is a persistent first/revisit marker whose set state enables skip-target configuration. The read, set, and persistence are Confirmed; the player-facing label and design intent are not.

## 5. Event2 — seven-command selector4/state0 script

Descriptor section `0x1957`, file `0x46EA7`; selector4/+19=0, so the SetGameEnd caller selects this event for state0.

| Index | Section/file offset | Command string | Decode |
|---:|---|---|---|
| 0 | `0x1977 / 0x46EC7` | `1601080000008001` | Tone fade-in, duration8, RGB0/0/128, alpha1, wait. |
| 1 | `0x1980 / 0x46ED0` | `001ba900070102` | EventText `(0,27,2,7)`. |
| 2 | `0x1988 / 0x46ED8` | `1600080000008001` | Tone fade-out, duration8, wait. |
| 3 | `0x1991 / 0x46EE1` | `1c0a` | Wait20. |
| 4 | `0x1994 / 0x46EE4` | `00015b02000100` | EventText `(2,1,0,0)`. |
| 5 | `0x199C / 0x46EEC` | `1e0001001e` | bgmFadeScript gate +1=0; no BGM change. |
| 6 | `0x19A2 / 0x46EF2` | `2801` | gameEndScript result1; ScriptStackClear, immediate ScriptFunc exit. |

## 6. Event3 — nineteen-command selector4/state1 script

Descriptor section `0x19A5`, file `0x46EF5`; selector4/+19=1, selected by SetGameEnd for state1. Raw command stream length97, hash as recorded in §1.

| Index | Section offset | Command string | Decode |
|---:|---:|---|---|
| 0 | `0x19C5` | `1c0a` | Wait20. |
| 1 | `0x19C8` | `00005b02000100` | EventText `(2,0,0,0)`. |
| 2 | `0x19D0` | `1e0001001e` | bgmFadeScript gate0, no BGM change. |
| 3 | `0x19D6` | `25010005003702` | ifScript category1, target5; group2 bit55 expected clear. |
| 4 | `0x19DE` | `23010011` | skipGoto enabled, target17; configures skip only when bit55 is set. |
| 5 | `0x19E3` | `1f02` | BGM track2. |
| 6 | `0x19E6` | `1c0a` | Wait20. |
| 7 | `0x19E9` | `007ea900050102` | EventText `(0,126,2,5)`. |
| 8 | `0x19F1` | `1c05` | Wait10. |
| 9 | `0x19F4` | `007f1f01150109` | EventText `(1,127,9,21)`. |
| 10 | `0x19FC` | `1c05` | Wait10. |
| 11 | `0x19FF` | `0080a900050102` | EventText `(0,128,2,5)`. |
| 12 | `0x1A07` | `1c05` | Wait10. |
| 13 | `0x1A0A` | `00811f01150109` | EventText `(1,129,9,21)`. |
| 14 | `0x1A12` | `1c0a` | Wait20. |
| 15 | `0x1A15` | `1e00010014` | bgmFadeScript gate0, no BGM change. |
| 16 | `0x1A1B` | `0402003701` | Set EventFlag group2 bit55; group2 persistence tail runs. |
| 17 | `0x1A21` | `2800` | gameEndScript result0, clears ScriptStack and exits. |
| 18 | `0x1A24` | `2a` | ScriptFuncEnd is present after opcode40 but is not reached through this path. |

If bit55 is clear, command3 branches to command5 and bypasses skipGoto. If bit55 is set, command4 configures skip target17, but execution continues through commands5–16 absent a separate skip request. Command16 sets bit55 persistently; opcode40 result0 exits before command18. The marker appears to distinguish first/repeat presentation; intent remains inferred.

## 7. Event4 — 51-command selector5 owner-change script

Descriptor section `0x1A26`, file `0x46F76`; selector5/+19=4 wildcard; called from SetBaseUser owner-change path. Wire length229; wire hash `dde77cc4fc180ab35a9f1593db64998352cfd263bbcf5156b398bceddeebcdb7`; native command-string SHA `44e20b772c4b029391fa5e96466fa717c9f744424ec775487dfe7198871bfcdc`.

### 7.1 Control-flow graph

Opcode37 ifScript true branches use target-1 then ScriptFunc's shared increment, so encoded targets below are the actual next command indexes. Opcode38 goto uses the same convention.

1. Command1: category0 expression `GetExpressionVariable(type1,arg0)` (neutral-base count); operator4 tests literal17 <= count (count >=17). True → command50 end; false → command2.
2. Command3: group0 bit7 expected set. True → command13; false → command4.
3. Command4: group0 bit14 expected set. True → command13; false → command5.
4. Command5: `GetExpressionVariable(type1,arg1)` (state0 base count); operator4 tests literal26 <= count (count >=26). True → command7; false → command6 then goto13.
5. Commands7–12: tone-in duration6/alpha128; EventText `(0,62,2,6)`; tone-out; set group0 bit14; clear group0 bit21; goto49.
6. Commands13–26 are fourteen opcode41 shared cursor advances.
7. Command27: group0 bit7 expected set. True → command37; false → command28.
8. Command28: group0 bit21 expected set. True → command37; false → command29.
9. Command29: operator5 tests literal4 >= state0 base count (state0 count <=4). True → command31; false → command30 then goto37.
10. Commands31–36: tone-in duration6/alpha128; EventText `(0,76,2,7)`; tone-out; clear group0 bit14; set group0 bit21; goto49.
11. Commands37–49 are thirteen opcode41 cursor advances; command50 is opcode42 ScriptFuncEnd.

The graph is forward-only and acyclic. It has no Map32-style category13 loop. All category-1 flag selectors are valid group0 (`0x80` expected set); category0 uses neutral/base counts and numeric comparison operators.

### 7.2 Branch interpretation and raw index summary

| Path | Predicate | Result |
|---|---|---|
| Short-circuit | neutral-base count >=17 (literal17 <= count) | command50 end; no tone/EventText/flag writes. |
| First presentation branch | bit7 clear, bit14 clear, state0 base count >=26 (literal26 <= count) | commands7–12; set bit14, clear bit21. |
| Later presentation branch | initial guards do not short-circuit; bit7 clear, bit21 clear, state0 base count <=4 (literal4 >= count) | commands31–36; clear bit14, set bit21. |
| Other paths | a tested bit is set or base-count threshold fails | only opcode41 advances to the end; no presentation branch writes. |

Commands0–6 have section offsets/file offsets `1A46/46F96`, `1A48/46F98`, `1A57/46FA7`, `1A59/46FA9`, `1A61/46FB1`, `1A69/46FB9`, `1A78/46FC8`. Commands7–12 occupy `1A7C–1AA2`; commands13–26 are one-byte `29` records at `1AA6–1AC0`; commands27–30 occupy `1AC2–1AE1`; commands31–36 occupy `1AE5–1B0B`; commands37–49 are one-byte `29` records at `1B0F–1B27`; command50 opcode42 is at `1B29` (file `0x47079`). The full native command index and byte sequence are preserved by the concatenated command SHA and the source resource hash above.

**Confirmed:** all five records and all 124 nested commands parse to the end of the section; all four type-4 scripts are covered; Event4 branch graph is acyclic. The only direct group0 writes in event4 are set14/clear21 or clear14/set21.

**Inferred:** group2 bits54/55 appear to be first/revisit markers controlling whether skip destinations are configured. The native reads/writes and group2 persistence path are Confirmed; no player-facing names are assigned.

**Open:** localized text behind EventText tuples; exact visual contents of effect selector11 YAS asset; live UI sequence and timing; actual state/base counts/flag bits when type4 events run; design intent for the numeric group bits.
