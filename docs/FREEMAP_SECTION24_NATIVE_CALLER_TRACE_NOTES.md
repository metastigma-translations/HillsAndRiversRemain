# freemap.dat section24 — native selector1 caller trace

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section24 / zero-based index23.
- File bounds: [0x2EA00,0x31355); size0x2955.
- Section SHA-256: 5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6.
- Structural directory, all eight descriptors and nested body hashes are in FREEMAP_SECTION24_STRUCTURAL_NOTES.md.

## Event0 descriptor — exact selector1 sentinel

- Descriptor section offset 0x19B9; absolute file offset 0x303B9.
- Exact30 bytes:
  00 04 09 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 01 27 0F 00 00 00 00 00 00 00 00 00.
- Event type byte+1 = 4.
- Rectangle bytes +2..+5 = (9,0,1,1); appearance +6=0.
- Selector byte+18 = 1.
- Signed BE16 at +19..+20 = 0x270F. This is the shared selector1 unconditional wildcard sentinel.
- Nested body begins at section offset0x19D9 / file0x303D9; 344 commands; body ends at section0x24A3 / file0x30EA3. Wire bytes2762; native command-string bytes2418; native SHA-256 94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf.

## Paired ARMv6/ARMv7 caller — Scene::Game::turnEnd

The type4 selector1 branch in Script::CheckExtraEvent is:
- ARMv7 branch address 0x6F8B0;
- ARMv6 branch address 0x710E0.

It reads the signed BE16 word at descriptor+19..+20 using FileManager::GetBuffTo2Byte. It returns true immediately when the word is0x270F; otherwise it compares the word for equality with Game::getTurnCount(), which reads Game+0xA7F8. The third EventCheck argument is not used by this selector1 branch. Selector0 is separate and compares signed descriptor byte+19 with EventCheck argument3.

Both executable slices show that Scene::Game::turnEnd() calls:
- EventCheck(eventType=4, selector=1, argument3=0, argument4=0);
- ARMv7 call setup 0x1D540–0x1D550, call site0x1D550;
- ARMv6 setup 0x1E1DC–0x1E1F0, call site0x1E1F0.

This call occurs before turnEnd increments Game+0xA7F8. The ordinary selector1 branch would therefore compare against the pre-increment turn count, but section24 event0's0x270F sentinel bypasses that comparison. Therefore any turnEnd invocation reaches this descriptor's selector predicate, independently of the current numeric turn count, provided the event is scanned and the common EventCheck continuation permits reservation.

## Reservation order and execution boundary

After CheckExtraEvent returns true, Script::EventCheck applies Game::hasWinner(). If a winner already exists, it does not reserve the event. Otherwise it calls ReserveScript(eventIndex=0).

ReserveScript is conditional on Script+0x108:
- if no script is active (+0x108==-1), it directly initializes this as the active script (+0x10C=0, +0x110=-1, +0x11C=-1, +0x108=0);
- if a script is active, it scans the sixteen slots at Script+0xC8 and writes event index0 into the first -1 slot. This queue path has no duplicate-index guard;
- if the active event exists and all sixteen slots are occupied, its separate fallback path applies.

The reservation does not execute the 344-command body inline in turnEnd. Normal Script/EventCtrl processing dispatches it later. The exact active/queue branch and whether a turnEnd call occurred during a live match are runtime questions.

## Confirmed / inferred / open

**Confirmed:** event0 descriptor bytes and exact +19..+20 sentinel0x270F; selector1 CheckExtraEvent semantics in both slices; only described turnEnd call tuple and call PCs; turnEnd checks before turn-counter increment; common hasWinner gate; ReserveScript direct-active vs queue behavior; event0 body size/bounds/native hash.

**Inferred only:** because the descriptor uses the unconditional sentinel, this event is eligible for reservation at every turnEnd while the event list is loaded, if the common winner gate passes. It is not proof that the body actually ran in a particular playthrough or that duplicate reservations were present.

**Open:** whether turnEnd reaches the event in a particular process/match; winner state at that call; active Script+0x108 and queue occupancy; actual 344-command branch path, messages, effects and terminal result; player-facing Map ID.

## Next bounded native task

Decode all344 original section24 event0 wire/native command records directly from freemap.dat, replay the cursor to0x24A3, map every ifScript/goto branch and command handler in paired ARMv6/ARMv7, and retain every source asymmetry. Do not copy adjacent-section event bodies or infer the displayed Map ID.



## Event0 command-prefix proof — records0–7

The first eight nested command strings were replayed directly from the original freemap.dat body at section offset0x19D9. Exact record offsets and bytes:

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x19D9 | 0x303D9 | 29 00 | 29 |
| 1 | 0x19DB | 0x303DB | 03 0A 06 00 04 01 00 00 00 00 00 01 | 03 06 00 04 01 00 00 00 00 00 01 |
| 2 | 0x19E7 | 0x303E7 | 25 0D 00 00 04 06 00 04 00 00 00 00 00 02 | 25 00 00 04 06 00 04 00 00 00 00 02 |
| 3 | 0x19F6 | 0x303F6 | 26 02 01 57 | 26 01 57 |
| 4 | 0x19FA | 0x303FA | 29 00 | 29 |
| 5 | 0x19FC | 0x303FC | 25 06 01 00 07 00 00 80 | 25 01 00 07 00 00 80 |
| 6 | 0x1A04 | 0x30404 | 26 02 00 18 | 26 00 18 |
| 7 | 0x1A08 | 0x30408 | 0C 07 15 00 15 00 0B 01 FF | 0C 15 00 15 00 0B 01 FF |

### Confirmed command semantics

- Cmd0 opcode41 is the shared nested-command cursor advance.
- Cmd1 opcode3 expressionScript: action selector6, Script+0x78 array index4, operation1/add, value-source selector0, signed BE32 literal1. It increments the existing Script+0x78[4] value by1. This is not an assignment and does not imply the old value was zero.
- Cmd2 opcode37 ifScript has category0, encoded inclusive branch target4, expression variable type6 / argument4, operator0 (equal), second-expression selector0 and signed BE32 literal2. GetExpressionVariable(type6,arg4) reads Script+0x78[4]; the exact predicate is therefore Script+0x78[4] == 2. If true, execution resumes at cmd4 and skips cmd3; if false, it falls through to cmd3.
- Cmd3 opcode38 gotoScript has inclusive target343. If cmd2 is false (slot4 is not2), cmd3 stores target-1 and the common cursor increment jumps directly to command343, terminating the event through ScriptFuncEnd.
- Cmd4 opcode41 is the shared cursor advance reached only when cmd2 is true.
- Cmd5 opcode37 ifScript has category1 and target7. Its flag payload tests group0 bit0 and expects the bit set. If true, execution resumes at cmd7 and runs the first five-base setup block; if false, it falls through to cmd6.
- Cmd6 opcode38 gotoScript has inclusive target24. On the group0-bit0-clear path it skips commands7–23 and resumes at command24, the next gate/advance boundary.
- Cmd7 is opcode12 baseChainScript. Its native string has source BASE_DATA index21, source direction0, ArmyCarry byte+3=21, passability value0, target BASE_DATA index11, target direction1, and byte+7=-1 (ArmyArrival mode if a matching army is carried).

### Why these branches are confirmed

- The opcode3/action6 branch table and 20-slot Script+0x78 lookup are documented in MAP_EVENT_NOTES.md: action6 at byte+1 uses the BE16 selector+2 as the array index; operation byte+4=1 adds; literal source selector+5=0 takes signed BE32 from bytes+7..+10.
- GetExpressionVariable type6 accepts indices0..19 and reads Script+0x78[index]; type6/arg4 is therefore not a map variable or STATE_DATA value.
- ConditionCheck category0 operator0 is exact equality. Its two expression operands resolve as B op A; equality is symmetric.
- Category1 calls EventFlag(groupSelector,bitIndex,operation3/flopCheck) and compares the returned bit state with the high bit of the selector byte. Here groupSelector=0, bitIndex=0, expected state=1.
- Opcode26 forwards its two unsigned bytes unchanged to Game::mapReWrite(x,y).
- Opcode12 baseChainScript uses byte+1 as source BASE_DATA index, +2 as source direction, +3/+7 as ArmyCarry arguments, +4 passability, +5 target index, +6 target direction.

**Correction to preliminary reading:** the event body begins with opcode41 at cmd0, then cmd1 expression action6, and cmd2 category0 ifScript. There is no category13 command in this initial prefix. Cmd1 really executes before cmd2; cmd2 conditionally skips only cmd3.

**Evidence boundary:** these first8 command strings, offsets, expression reads and two conditional goto branches are Confirmed. Incoming Script+0x78[4], group0 bit0, BASE_DATA[21]/[11] state, and any matching ARMY_DATA entry are runtime state and remain Open.


## Explicit event0 prefix opcode correction — 2026-12-19

A preliminary reading misclassified commands3 and6 as opcode26 mapWriteScript. This was wrong: the original DAT records begin with byte0x26 (decimal opcode38, gotoScript), not byte0x1A (decimal opcode26). Correct native strings are cmd3 `26 01 57` and cmd6 `26 00 18`. Their inclusive targets are343 and24 respectively. Consequently:
- if Script+0x78[4] after cmd1 is not2, cmd2 falls through to cmd3 and jumps to cmd343, ending the event;
- if it equals2, cmd2 branches to cmd4, then cmd5 checks group0 bit0;
- if bit0 is set, cmd5 enters the first base-chain group at cmd7;
- if bit0 is clear, cmd5 falls through to cmd6 and skips that group to cmd24.
No mapReWrite(1,87) or mapReWrite(0,24) occurs in this initial prefix. This correction supersedes the earlier prose and both wire/native table rows above; offsets and record lengths are unchanged.


 
## Event0 full 344-command structure and branch layout

### Independent source identity / cursor replay

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Section24 event0 body: section interval `[0x19D9,0x24A3)`; absolute file interval `[0x303D9,0x30EA3)`.
- 344 nested command strings; 2,762 wire bytes; 2,418 native command-string bytes; native concatenation SHA-256 `94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf`.
- Record replay from each marker/length/payload ends exactly at section offset `0x24A3), the next event descriptor boundary.

### Opcode census — exact counts

| Native opcode | Handler | Count |
|---:|---|---:|
| 3 | expressionScript | 11 |
| 4 | flagScript | 20 |
| 12 | baseChainScript | 100 |
| 25 | mapFillScript | 50 |
| 26 | mapWriteScript | 100 |
| 37 | ifScript | 11 |
| 38 | gotoScript | 20 |
| 39 | ten-target dispatch (randomGotoScript family) | 1 |
| 41 | shared command advance | 30 |
| 42 | ScriptFuncEnd | 1 |
| **Total** | | **344** |

All 344 record marker/length fields were replayed from the original source. Opcode census sums exactly344 and the final command ends at0x24A3.

### Prefix conditions

The first eight commands are in the preceding prefix proof; the control graph is:

- cmd1 increments Script+0x78[4] by1.
- cmd2 tests Script+0x78[4] == 2. True jumps to cmd4 and continues. False falls to cmd3 goto343, ending the event.
- cmd5 tests group0 bit0 for expected-set. True jumps to cmd7. False falls to cmd6 goto24, skipping the whole group0 setup block.
- The previous prefix reading that called cmd3/cmd6 mapWrite is explicitly corrected above; both are opcode38 gotos.

### Phase A — ten flag-gated base-chain setup groups

The ten 16-command core groups begin at command indices:
`[7,27,47,67,87,107,127,147,167,187]`.

Their group0 flag bits, in corresponding order, are:
`[0,1,2,3,4,5,6,11,12,13]`.

For each group starting at `S`:
- five opcode12 baseChainScript commands occur at `S,S+3,S+6,S+9,S+12`;
- ten opcode26 mapWriteScript commands occur at `S+1,S+2,S+4,S+5,S+7,S+8,S+10,S+11,S+13,S+14`;
- command `S+15` is opcode4 flagScript `EventFlag(group0, groupBit, 0)`, clearing that group's flag.

The nine inter-group gate tails are:
- after group0: cmds23/24 shared advances; cmd25 checks group0 bit1 set (true→27), cmd26 goto44 if false;
- after group1: cmds43/44 advances; cmd45 checks bit2 set (true→47), cmd46 goto64 if false;
- after group2: cmds63/64 advances; cmd65 checks bit3 set (true→67), cmd66 goto84 if false;
- after group3: cmds83/84 advances; cmd85 checks bit4 set (true→87), cmd86 goto104 if false;
- after group4: cmds103/104 advances; cmd105 checks bit5 set (true→107), cmd106 goto124 if false;
- after group5: cmds123/124 advances; cmd125 checks bit6 set (true→127), cmd126 goto144 if false;
- after group6: cmds143/144 advances; cmd145 checks bit11 set (true→147), cmd146 goto164 if false;
- after group7: cmds163/164 advances; cmd165 checks bit12 set (true→167), cmd166 goto184 if false;
- after group8: cmds183/184 advances; cmd185 checks bit13 set (true→187), cmd186 goto204 if false.
Group9 (start187) ends at cmd202; cmd203 is the ten-target selector.

Thus group0's inclusion is controlled by the special prefix test at cmd5, and groups1–9 are each admitted only when their next corresponding group0 flag is set. Each included group clears its flag after the five chain/ten map-write operations. This is the literal source control flow; it does not prove which flags were set in a live map.

### Phase B — ten alternative branch bodies

Command203 is opcode39 with count10 and ten signed-BE16 inclusive command-index targets:
`[204,218,232,246,260,274,288,302,316,330]`.

Each target begins a 14-command alternative block. For a block beginning at `T`:
- `T` is opcode41 shared advance;
- five opcode12 baseChainScript records alternate with five opcode25 mapFillScript records at `T+1..T+10`;
- `T+11` is opcode4 EventFlag(group0,bit,1), setting the corresponding flag bit from the same ten-bit sequence `[0,1,2,3,4,5,6,11,12,13]`;
- `T+12` is opcode3 expressionScript action6, index4, operation0 with literal0 (exact raw operation/value; semantic effect on slot4 remains subject to the expression action-6 operation table);
- for blocks0–8, `T+13` is opcode38 gotoScript target343; the tenth block at target330 reaches cmd343 directly, where opcode42 ScriptFuncEnd ends the event.

The exact command target and flag map is:

| Variant | Target command | Flag bit set | Exit |
|---:|---:|---:|---|
| 0 | 204 | 0 | cmd217 goto343 |
| 1 | 218 | 1 | cmd231 goto343 |
| 2 | 232 | 2 | cmd245 goto343 |
| 3 | 246 | 3 | cmd259 goto343 |
| 4 | 260 | 4 | cmd273 goto343 |
| 5 | 274 | 5 | cmd287 goto343 |
| 6 | 288 | 6 | cmd301 goto343 |
| 7 | 302 | 11 | cmd315 goto343 |
| 8 | 316 | 12 | cmd329 goto343 |
| 9 | 330 | 13 | cmd343 ScriptFuncEnd |

This gives a 50-record baseChain / 50-record mapFill pool across the ten alternatives, with a matching group0 flag set and common slot4-expression record in every alternative. The command carries ten distinct targets; exact random source, distribution and selection state must come from the opcode39 native handler before any probabilistic claim.

### Confirmed / inferred / open

**Confirmed:** all344 record lengths and body boundaries; exact opcode counts; cmd1/cmd2 prefix expression and target; cmd3/cmd6 are gotos to343/24; group start indices, 5 baseChain +10 mapWrite per group, group0 flag clear at each group end, nine category1 group0 flag gates and their exact targets; cmd203 target count/indices; ten 14-command branch intervals and per-variant opcode layout; matching flag bits and goto/end exits.

**Open:** exact per-command numeric BASE_DATA/mapWrite/mapFill tuple inventory for all100 baseChain,100 mapWrite and50 mapFill records; opcode39 RNG algorithm/source and selection distribution; expression action6 operation0 precise effect; live Script+0x78[4]/group0 flag values; actual selected branch; runtime base/army availability; rendered effects and displayed Map ID.



## Event0 opcode39 RNG selection and expression action6 operation0 — paired ARMv6/ARMv7 proof

### Command203 — exact source record and ten targets

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Event0 command203: section offset 0x201A; file offset 0x30A1A.
- Exact wire record:
  27 15 0A 00 CC 00 DA 00 E8 00 F6 01 04 01 12 01 20 01 2E 01 3C 01 4A
- Exact native command string (wire marker retained, length byte removed):
  27 0A 00 CC 00 DA 00 E8 00 F6 01 04 01 12 01 20 01 2E 01 3C 01 4A
- Opcode byte 0x27=39; bound byte +1=10; ten signed-BE16 entries at +2,+4,...,+20:
  [204,218,232,246,260,274,288,302,316,330].
- These are the ten exact block starts already independently mapped by the 344-command branch graph. Each alternative block terminates at command343 (options0–8 by goto343; option9 directly at ScriptFuncEnd).

### Script::randomGotoScript — paired native body

| Item | ARMv7 | ARMv6 |
|---|---:|---:|
| Entry | 0x6E0F0 | 0x6F8EC |
| Read bound u8 from command+1 | 0x6E10C | 0x6F908 |
| Build local RNG receiver | 0x6E108 | 0x6F904 |
| Call Common::Random::operator()(int) | 0x6E110 | 0x6F90C |
| Compute (randomIndex+1)*2 | 0x6E114–0x6E11C | 0x6F910–0x6F918 |
| Read signed BE16 target with GetBuffTo2Byte | 0x6E120 | 0x6F91C |
| Subtract1 and store Script+0x10C | 0x6E124–0x6E128 | 0x6F920–0x6F924 |

Both implementations:
1. Load the command std::string pointer and preserve the Script receiver.
2. Read unsigned byte+1 as the bound (10 for this event).
3. Call the local Common::Random operator once.
4. Calculate byte offset 2 * (returnedIndex + 1) and read that signed BE16 from the command string.
5. Subtract one and store to Script+0x10C. The common ScriptFunc postamble increments +0x10C once, so dispatch resumes at the encoded inclusive command target.
6. Return0 synchronously; opcode39 does not start a Script wait state.

### The RNG object is Script-local, not Game-local

The ARM PC-relative literal/load pairs in randomGotoScript establish the actual Common::Rand receiver:
- ARMv7 at 0x6E0FC loads literal word 0x0009AAB8 from 0x6E134. The add at 0x6E108 uses ARM PC=0x6E110, yielding receiver 0x108BC8.
- ARMv6 at 0x6F8F8 loads literal word 0x0009B2BC from 0x6F930. The add at 0x6F904 uses ARM PC=0x6F90C, yielding receiver 0x10ABC8.
- These are the Script translation-unit-local Common::Rand objects independently listed in BATTLE_RNG_STREAM_NOTES.md §2; they are not the Game stream at V7 0x104EF0 / V6 0x106EF0.
- The Script-local object is also used by Script::ShakeFunc and Script::expressionScript; these callsites share this Script MT stream. The stream is independently seeded by its own static initializer using time(0); equal timestamps across distinct local RNG objects are possible. No live seed/state capture is claimed.

### Common::Random — exact bound/draw/reduction contract in both slices

- ARMv7 operator entry: 0x3EC68.
- ARMv6 operator entry: 0x3FF9C.
- Both first compare signed bound n with zero. When n<=0 they return0 immediately without calling the MT engine.
- When n>0 they call Boost MT19937 exactly once, shift the returned uint32 right by4, then call unsigned modulo with n: (output >> 4) % n.
- For this command n=10, so one raw Script-local MT output is consumed and the selected index is the modulo result0..9.
- This is modulo reduction, not rejection sampling or a mathematically unbiased bounded-integer distribution. Do not claim equal-probability choices. The modulo behavior itself is part of native compatibility.
- The engine operator and Common::Random body are structurally identical across ARMv6/ARMv7; only the VAs differ as listed above.

### Event0 reset commands — action6 operation0 is an assignment

The 344-command source contains two identical reset records:
- command216 at section offset0x2093 / file offset0x30A93;
- command342 at section offset0x2495 / file offset0x30E95.

Both have native command string:
  03 06 00 04 00 00 00 00 00 00 00

Decoded fields:
- opcode3 expressionScript;
- outer action selector6;
- destination index BE16=4 (Script+0x78[4]);
- signed operation byte+4=0;
- source selector byte+5=0, so RHS is immediate signed BE32 at bytes+7..+10;
- immediate RHS=0.

The paired expressionScript action6 path proves the mutation:
- ARMv7 Script::expressionScript entry0x703A0; outer action6 branch0x7077C; destination range guard 0..19 at0x7077C–0x70780; operation0 dispatches to0x707A4, obtains the selected boost::array<int,20> element at Script+0x78, loads the resolved RHS, and reaches the common store at0x707EC–0x707F0.
- ARMv6 entry0x71BD8; action6 branch0x71FA8; destination range guard0..19 at0x71FA8–0x71FAC; operation0 dispatches to0x71FD0, obtains the selected array element, loads the immediate RHS and reaches the common store at0x72018–0x7201C.
- Therefore operation0 writes the resolved RHS directly. For both event0 reset records, the exact effect is Script+0x78[4] = 0. The previous value is not read and is irrelevant to the store.
- Operation1 is the separate add path; operation2 is subtract; operation3 also stores an assigned value but its RHS is randomized before the outer action/operation dispatch. That pre-randomization occurs only when command signed byte+4 equals3; it does not occur in these operation0 records.

### Resulting event0 path through each alternative

Every selected block executes its command+12 reset record before leaving the block:
- target204 → reset cmd216 → goto343;
- target218 → reset cmd230 → goto343;
- target232 → reset cmd244 → goto343;
- target246 → reset cmd258 → goto343;
- target260 → reset cmd272 → goto343;
- target274 → reset cmd286 → goto343;
- target288 → reset cmd300 → goto343;
- target302 → reset cmd314 → goto343;
- target316 → reset cmd328 → goto343;
- target330 → reset cmd342 → command343 ScriptFuncEnd.

Thus after a selected alternative finishes, Script+0x78[4] is zero, regardless of its prior value. This does not establish the slot's initial value before event0; the initial increment/test still depends on runtime state.

### Confirmed / inferred / open

**Confirmed:** original cmd203 wire/native bytes, bound10 and all ten BE16 target indices; paired V7/V6 randomGotoScript instruction sequence and offsets; the actual Script-local Common::Rand receivers; paired Common::Random n<=0 early return and positive-bound MT draw/shift/modulo; two action6 reset command locations and raw bytes; exact operation0 assignment to Script+0x78[4]=0; every alternative resets this slot before its terminal exit.

**Inferred only:** the ten alternatives encode ten candidate map-layout variants. They are distinct numeric data/branch alternatives; no human-readable map-region or displayed Map ID is assigned.

**Open:** Script-local MT seed and current engine state in any specific run; which target is selected at runtime; initial Script+0x78[4] value and group0 flags; live BASE_DATA/ARMY_DATA conditions; visual meaning of mapFill/mapWrite pairs and player-visible result.
