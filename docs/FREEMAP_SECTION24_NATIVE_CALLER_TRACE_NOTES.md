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

**Open:** Script-local MT seed and current engine state in any specific run; which of the ten random targets is selected; initial Script+0x78[4] value and group0 flags; live BASE_DATA/ARMY_DATA conditions and the concrete overlay chips reached by the section24 FreeMap ID23 baseChain calls; the player-visible identity of numeric map ID23 and localized presentation. Ordinary mapWriteScript/mapFillScript dispatch is not Open for this mode: both are default no-ops on FreeMap ID23.



## Event0 full numeric BASE_DATA / mapWrite / mapFill tuple inventory

### Replay identity and scope

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Event0 body file interval [0x303D9,0x30EA3); section interval [0x19D9,0x24A3); 344 commands; 2,762 wire bytes; 2,418 native command-string bytes; full native SHA-256 94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf.
- All 250 target records were replayed by command index from the original marker/length/payload stream, not reconstructed from adjacent event templates.
- Each baseChainScript, mapWriteScript and mapFillScript record in this inventory is eight native bytes / nine wire bytes. The table command numbers are zero-based nested-command indices in event0; their body bounds above make them directly addressable in freemap.dat.

### Full ten-group source matrix

Format:
- Setup chain item: command index, source BASE_DATA index/direction -> target BASE_DATA index/direction, then byte+7 ArmyCarry mode.
- Cleanup chain item: command index, source BASE_DATA index/direction -> -1; all carry modes are 11.
- mapWrite/mapFill item: command index and the exact two numeric arguments passed by the opcode.
- For every setup and cleanup baseChainScript row, byte+3 repeats the source BASE_DATA index and byte+4 passability is0. In cleanup rows, byte+6 is also0. Directions are numeric slots0..3, not named compass directions.

| Group / group0 bit | Setup baseChainScript (cmd: source/direction → target/direction, mode) | Setup mapWriteScript (cmd:(key1,key2)) | Cleanup baseChainScript (cmd: source/direction → -1, mode) | Alternative mapFillScript (cmd:(key1,key2)) |
|---|---|---|---|---|
| G0 / bit0 | 7:21/0→11/1(-1); 10:34/2→33/3(-1); 13:51/3→52/2(-1); 16:3/1→13/0(-1); 19:10/0→0/1(-1) | 8:(4,5); 9:(4,6); 11:(11,10); 12:(12,10); 14:(5,16); 15:(6,16); 17:(10,2); 18:(10,3); 20:(1,2); 21:(1,3) | 205:21/0→-1(11); 207:34/2→-1(11); 209:51/3→-1(11); 211:3/1→-1(11); 213:10/0→-1(11) | 206:(4,5); 208:(11,10); 210:(5,16); 212:(10,2); 214:(1,2) |
| G1 / bit1 | 27:23/1→33/0(-1); 30:41/2→40/3(-1); 33:45/2→44/3(-1); 36:12/3→13/2(-1); 39:4/1→14/0(-1) | 28:(10,8); 29:(10,9); 31:(2,13); 32:(3,13); 34:(14,13); 35:(15,13); 37:(8,4); 38:(9,4); 40:(13,2); 41:(13,3) | 219:23/1→-1(11); 221:41/2→-1(11); 223:45/2→-1(11); 225:12/3→-1(11); 227:4/1→-1(11) | 220:(10,8); 222:(2,13); 224:(14,13); 226:(8,4); 228:(13,2) |
| G2 / bit2 | 47:32/1→42/0(-1); 50:1/3→2/2(-1); 53:44/2→43/3(-1); 56:15/1→25/0(-1); 59:30/0→20/1(-1) | 48:(7,11); 49:(7,12); 51:(5,1); 52:(6,1); 54:(11,13); 55:(12,13); 57:(16,5); 58:(16,6); 60:(1,8); 61:(1,9) | 233:32/1→-1(11); 235:1/3→-1(11); 237:44/2→-1(11); 239:15/1→-1(11); 241:30/0→-1(11) | 234:(7,11); 236:(5,1); 238:(11,13); 240:(16,5); 242:(1,8) |
| G3 / bit3 | 67:53/0→43/1(-1); 70:24/3→25/2(-1); 73:50/0→40/1(-1); 76:22/2→21/3(-1); 79:54/3→55/2(-1) | 68:(10,14); 69:(10,15); 71:(14,7); 72:(15,7); 74:(1,14); 75:(1,15); 77:(5,7); 78:(6,7); 80:(14,16); 81:(15,16) | 247:53/0→-1(11); 249:24/3→-1(11); 251:50/0→-1(11); 253:22/2→-1(11); 255:54/3→-1(11) | 248:(10,14); 250:(14,7); 252:(1,14); 254:(5,7); 256:(14,16) |
| G4 / bit4 | 87:31/3→32/2(-1); 90:5/2→4/3(11); 93:35/0→25/1(-1); 96:0/3→1/2(-1); 99:12/1→22/0(-1) | 88:(5,10); 89:(6,10); 91:(14,1); 92:(15,1); 94:(16,8); 95:(16,9); 97:(2,1); 98:(3,1); 100:(7,5); 101:(7,6) | 261:31/3→-1(11); 263:5/2→-1(11); 265:35/0→-1(11); 267:0/3→-1(11); 269:12/1→-1(11) | 262:(5,10); 264:(14,1); 266:(16,8); 268:(2,1); 270:(7,5) |
| G5 / bit5 | 107:14/2→13/3(-1); 110:42/1→52/0(-1); 113:20/3→21/2(-1); 116:34/1→44/0(-1); 119:23/3→24/2(-1) | 108:(11,4); 109:(12,4); 111:(7,14); 112:(7,15); 114:(2,7); 115:(3,7); 117:(13,11); 118:(13,12); 120:(11,7); 121:(12,7) | 275:14/2→-1(11); 277:42/1→-1(11); 279:20/3→-1(11); 281:34/1→-1(11); 283:23/3→-1(11) | 276:(11,4); 278:(7,14); 280:(2,7); 282:(13,11); 284:(11,7) |
| G6 / bit6 | 127:11/0→1/1(-1); 130:41/3→42/2(-1); 133:54/2→53/3(-1); 136:15/2→14/3(-1); 139:31/0→21/1(-1) | 128:(4,2); 129:(4,3); 131:(5,13); 132:(6,13); 134:(11,16); 135:(12,16); 137:(14,4); 138:(15,4); 140:(4,8); 141:(4,9) | 289:11/0→-1(11); 291:41/3→-1(11); 293:54/2→-1(11); 295:15/2→-1(11); 297:31/0→-1(11) | 290:(4,2); 292:(5,13); 294:(11,16); 296:(14,4); 298:(4,8) |
| G7 / bit11 | 147:45/0→35/1(-1); 150:30/1→40/0(-1); 153:2/3→3/2(-1); 156:10/1→20/0(-1); 159:33/2→32/3(-1) | 148:(16,11); 149:(16,12); 151:(1,11); 152:(1,12); 154:(8,1); 155:(9,1); 157:(1,5); 158:(1,6); 160:(8,10); 161:(9,10) | 303:45/0→-1(11); 305:30/1→-1(11); 307:2/3→-1(11); 309:10/1→-1(11); 311:33/2→-1(11) | 304:(16,11); 306:(1,11); 308:(8,1); 310:(1,5); 312:(8,10) |
| G8 / bit12 | 167:51/0→41/1(11); 170:5/1→15/0(11); 173:23/1→33/0(11); 176:30/3→31/2(11); 179:34/3→35/2(11) | 168:(4,14); 169:(4,15); 171:(16,2); 172:(16,3); 174:(10,8); 175:(10,9); 177:(2,10); 178:(3,10); 180:(14,10); 181:(15,10) | 317:51/0→-1(11); 319:5/1→-1(11); 321:23/1→-1(11); 323:30/3→-1(11); 325:34/3→-1(11) | 318:(4,14); 320:(16,2); 322:(10,8); 324:(2,10); 326:(14,10) |
| G9 / bit13 | 187:50/3→51/2(11); 190:3/3→4/2(11); 193:53/3→54/2(11); 196:34/0→24/1(11); 199:12/0→2/1(11) | 188:(2,16); 189:(3,16); 191:(11,1); 192:(12,1); 194:(11,16); 195:(12,16); 197:(13,8); 198:(13,9); 200:(7,2); 201:(7,3) | 331:50/3→-1(11); 333:3/3→-1(11); 335:53/3→-1(11); 337:34/0→-1(11); 339:12/0→-1(11) | 332:(2,16); 334:(11,1); 336:(11,16); 338:(13,8); 340:(7,2) |

### Cross-group invariants and exact exceptional modes

- All ten setup groups have five baseChainScript and ten mapWriteScript records, followed by EventFlag(group0, groupBit, operation0) at command indices [22,42,62,82,102,122,142,162,182,202]. Each operation0 clears the group's corresponding bit.
- All ten alternative blocks contain five baseChainScript and five mapFillScript records, followed by EventFlag(group0, groupBit, operation1) at indices [215,229,243,257,271,285,299,313,327,341]. Each operation1 sets the same bit.
- Each cleanup link exactly matches its setup link by source BASE_DATA index and source direction, but changes the requested target to -1. All 50 cleanup links use passability0, destination direction0, carryArg=source BASE_DATA index and ArmyCarry mode11.
- The setup ArmyCarry mode distribution is not uniform: 39 commands use -1 (ArmyArrival mode if a matching army is carried); 11 commands use 11 (ArmyVanish mode with numeric argument11 if a matching army is carried). The only setup records with mode11 are command90 (the second chain in G4), all five G8 records [167,170,173,176,179], and all five G9 records [187,190,193,196,199]. The other39 setup records use -1.
- The 50 mapFill key pairs equal positions0,2,4,6,8 (the first key in every consecutive two-key pair) of their corresponding group's ten mapWrite pairs. The other five mapWrite pairs in each group have a second key one greater in the first component or the adjacent key variant as shown; preserve the literal order and do not infer why mapFill selects the first.
- Every setup/cleanup baseChainScript command has byte+3 equal to its source index and byte+4 passability0. Every cleanup command has byte+5=-1 and byte+6=0.
- The ten setup groups remain gated by the group0 bits [0,1,2,3,4,5,6,11,12,13]; each group clears its flag after the setup block. The random selector chooses one corresponding alternative block; that block re-enables its group flag, assigns Script+0x78[4]=0, then exits to command343.
- Direction values remain numeric slots0..3. No north/east/south/west labels are inferred.

### Category-specific source integrity

All hashes below are over the concatenated native command strings in group order and ascending command-index order within each group. Wire hashes include each original marker and length byte.

| Category | Records | Native bytes | Native SHA-256 | Wire bytes | Wire SHA-256 |
|---|---:|---:|---|---:|---|
| Setup baseChainScript | 50 | 400 | 90680df5ce9f727a162f15bfe49134203ee730b91f978a1430f0ff05d21f3568 | 450 | ac89b1fb9a436762f93befdd0d44bd927d9d2f99feacb12217c013a245526b6b |
| mapWriteScript | 100 | 800 | feae6633477c9ca46cacd4f781738abf4b8e4c2225f09acf49559cc6bcdb8cef | 900 | 759acb28b184bc7bfeaddd4349b21799ad6adeb59bbce76ba9050f03d228fe76 |
| Cleanup baseChainScript | 50 | 400 | 568c756c26c0abf0fb446e9f958de274d79a6da9da78d9b931d530e22acacbb2 | 450 | bbf2e0bab936b982c0af08642e8ade73718f7df2aaadad5dcf8b70f33c442924 |
| mapFillScript | 50 | 400 | 6c5cf803f63b4399d63152e750ba2474116d3ce748f548d38b24f1205c97ec4e | 450 | e1d7cb897f0b3e0f182a41b83c7719be1847b4d8e6abf31cdbe7256265d8df85 |

The four category counts sum to250 command records: 50 setup links +100 mapWrite +50 cleanup links +50 mapFill. All250 source command records are eight native bytes / nine wire bytes. These category byte totals are consistent with the previously replayed event0 total (344 commands,2,762 wire,2,418 native), and the complete event0 SHA remains unchanged.

### Confirmed / inferred / open

**Confirmed:** all 50 setup BASE_DATA link tuples and 50 matching cleanup source/direction tuples; all 100 mapWrite numeric pairs and 50 mapFill numeric pairs; exact command indices and group/alternative membership; group flag clear/set operations; all passability values; 39/-1 versus 11/11 setup ArmyCarry mode distribution; all50 cleanup mode11 records; mapFill chooses positions0,2,4,6,8 of the matching ten-entry mapWrite sequence; all four category-specific wire/native hashes and total source replay.

**Inferred only:** the group/alternative pairing is a reusable scenario setup/cleanup configuration mechanism. Numeric pairs may be keys for map-chip/map-rewrite operations, but the authored meaning of those keys is not established by this resource.

**Open:** runtime Game+0xA7E0 selector behavior when these mapWrite/mapFill commands execute; actual BASE_DATA link occupancy and ARMY_DATA matches; whether each mode -1/11 transition reaches ArmyArrival or ArmyVanish in play; actual map-chip visual resources/texture labels and displayed Map ID.



## Section24 event5 — paired selector5 owner-change caller and complete 99-command body

### Original source and exact descriptor

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Section24 file bounds [0x2EA00,0x31355); section size 0x2955.
- Event5 descriptor: section offset 0x25CF, absolute file offset 0x30FCF; exact 30 bytes:
  07 04 03 05 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00
- Descriptor type4, selector5, signed byte+19=4, byte+20=0, appearance+6=0. The selector5 branch compares only signed descriptor byte+19; it does not read byte+20.
- Nested body section interval [0x25EF,0x28E8); file interval [0x30FEF,0x312E8); 99 commands,761 wire bytes,662 native command-string bytes.
- Native SHA-256 4f4cc7eafd8b7ecfdc2f78413fdd997ce6f01817790400fb9880bb27bb9116e8.
- Wire SHA-256 b5512fb7d96c2e0e2e8bc158196fb3bddb64758130f64fef2cc29f952d0b1db7.
- Replayed all99 marker/length/payload records from original source. Final cursor is exactly file0x312E8 / section0x28E8, the next descriptor boundary; no body remainder.

### Paired ARMv6/ARMv7 caller — SetBaseUser only on an actual valid owner change

The three-argument Scene::Game::SetBaseUser core is:
- ARMv7 entry 0x2CE2C; ARMv6 entry 0x2DDA4.
- It computes the flat BASE_DATA index from x/y, reads BASE_DATA type word+0x00 and old owner +0x04, and bypasses the notification when type == -1 or old owner equals proposed newOwner.
- On a valid row with oldOwner != newOwner, it prepares the exact call EventCheck(eventType=4, selector=5, predicate/newOwner, auxiliary=0):
  - ARMv7: setup at 0x2CF20–0x2CF34, call 0x2CF38.
  - ARMv6: setup at 0x2DE98–0x2DEAC, call 0x2DEB0.
- The call occurs before the later owner-field store at ARMv7 0x2D120 / ARMv6 0x2E098.
- The two-argument SetBaseUser wrapper used by script opcode11 is ARMv7 0x2D890 / ARMv6 0x2E824; it converts the flat index into 10×10 coordinates and tail-branches to the same three-argument owner transition.
- Therefore event5 is not a generic owner notification for every command: its caller gate requires BASE_DATA type != -1 and oldOwner != newOwner.

The type4/selector5 branch in Script::CheckExtraEvent is:
- ARMv7 selector5 branch 0x6F984: loads signed descriptor byte+19; value4 takes the success path directly; otherwise it compares the descriptor value with the caller's newOwner argument.
- ARMv6 selector5 branch 0x711B4: same signed-byte read and compare at 0x711BC, then compares against newOwner at 0x711C4.
- Since this descriptor contains +19=4, event5 matches every newOwner value accepted by the caller. Descriptor byte+20 is not read.
- After the type-specific check succeeds, the common Script::EventCheck path still checks Game::hasWinner(). Only when no winner exists does it call ReserveScript(eventIndex5). Reservation may activate or queue depending on Script+0x108; it does not execute this body inline in SetBaseUser.

### Exact 99-command control flow

All opcode37 conditions below branch to their encoded inclusive target when true. The native wrapper stores target-1 and the common command cursor increment reaches the encoded index. False conditions fall through. Opcode38 stores target-1 synchronously and the same common increment reaches its target.

**Global short-circuit, commands0–2**
- Cmd0 opcode41 is the shared cursor advance.
- Cmd1 opcode37/category0/target98 tests GetExpressionVariable(type1,arg0) against literal14 with operator4. Type1/arg0 is Game::getNeutralBaseCount(); ConditionCheck evaluates literal <= variable. Exact predicate: neutral BASE_DATA count >=14. If true, execution jumps directly to cmd98 ScriptFuncEnd; all state-specific branches are skipped.
- If the predicate is false, cmd2 opcode41 advances into the first candidate branch.

**High-count phase, commands3–50**
Each candidate requires the selected state to be entered, two group0 flags to be clear, and that state's base count to be at least22. Conditions are in priority order; a successful branch emits its message/tone and updates its flags, then goes to cmd97 so later candidates are not evaluated.

| Candidate | Entry-state gate | Group0 flags that must be clear | Base-count condition | Message state | Flags on success |
|---|---|---|---|---:|---|
| High A | cmd3: isEntryState(0)==1 | bit7 and bit14 | cmd6: GetBaseCount(0)>=22 | STATE_DATA[0] | set bit14; clear bit21 |
| High B | cmd15: isEntryState(3)==1 | bit8 and bit15 | cmd18: GetBaseCount(3)>=22 | STATE_DATA[3] | set bit15; clear bit22 |
| High C | cmd27: isEntryState(2)==1 | bit9 and bit16 | cmd30: GetBaseCount(2)>=22 | STATE_DATA[2] | set bit16; clear bit23 |
| High D | cmd39: isEntryState(2)==1 | bit10 and bit17 | cmd42: GetBaseCount(1)>=22 | STATE_DATA[1] | set bit17; clear bit24 |

For each high candidate, its category5 predicate compares isEntryState(index) with expected0; when the state is NOT entered the condition is true and the branch jumps to the next candidate. Therefore the following flag/count checks execute only when the expected state is entered. Category1 flag checks are expected-set gates that jump to the next candidate when the bit is already set; continuing through them requires the bits to be clear. Category0 thresholds use literal22 <= GetBaseCount(state).

**Source anomaly in High D:** command39 checks entry state2, while command42 counts STATE_DATA[1] and the message at command45 also selects STATE_DATA[1]. The raw source is preserved as written; do not silently change the entry-state selector to1.

**Low-count phase, commands51–97**
The low-count candidates are also priority ordered. Each requires its state to be entered, its paired two group0 flags to be clear, and base count <=3. A successful body emits tone/message and applies the low-side flag transition.

| Candidate | Entry-state gate | Group0 flags that must be clear | Base-count condition | Message state | Flags on success |
|---|---|---|---|---:|---|
| Low A | cmd51: isEntryState(0)==1 | bit7 and bit21 | cmd54: GetBaseCount(0)<=3 | STATE_DATA[0] | clear bit14; set bit21 |
| Low B | cmd63: isEntryState(3)==1 | bit8 and bit22 | cmd66: GetBaseCount(3)<=3 | STATE_DATA[3] | clear bit15; set bit22 |
| Low C | cmd75: isEntryState(2)==1 | bit9 and bit23 | cmd78: GetBaseCount(2)<=3 | STATE_DATA[2] | clear bit16; set bit23 |
| Low D | cmd87: isEntryState(1)==1 | bit10 and bit24 | cmd90: GetBaseCount(1)<=3 | STATE_DATA[1] | clear bit16; set bit24 |

Category0 low thresholds use literal3 >= GetBaseCount(state), i.e. count<=3. When no candidate passes, cmd97 opcode41 advances to cmd98.

**Source anomaly in Low D:** the state1 low branch clears group0 bit16, not bit17. High D sets bit17. This asymmetry is explicit in the command records (cmd95) and is retained; no inferred correction is applied.

### Native body pattern and message data

- Each successful branch has tone-in opcode22, generalMessage opcode1, tone-out opcode22, then the two opcode4 flag changes. The high phase uses message base byte+1=61; the low phase uses base byte+1=75.
- High message commands are 9,21,33,45 and select STATE_DATA indices0,3,2,1 respectively. Their dynamic bytes command[6..12] are [1,1,1,0,1,1,1]. For runtime generalId0..6, the fourth EventData field is [1,6,11,15,25,30,35].
- Low message commands are57,69,81,93 and select STATE_DATA indices0,3,2,1. Their dynamic bytes command[6..12] are [2,2,2,2,2,2,0]. For runtime generalId0..6, the fourth EventData field is [2,7,12,17,26,31,34].
- Opcode1 queues addEventText(0, base+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId]). The runtime generalId is STATE_DATA[state]+0x14; it is not embedded in this DAT record. The localized message selected by map coordinates/generalId remains Open.
- Tone-in and tone-out both use RGB=(0,0,0), max alpha128, duration6 ToneFunc update passes and wait flag1. Tone-in leaves the overlay enabled at full alpha; tone-out clears it when its six update passes complete.
- Cmd98 is opcode42 ScriptFuncEnd. Event5 does not write Game+0xA850 and does not contain gameEndScript.

### Confirmed / inferred / open

**Confirmed:** exact descriptor and selector5 wildcard; paired SetBaseUser/EventCheck callsites and owner-change/valid-base guards; CheckExtraEvent selector5 +19 comparison in both slices; all99 source wire/native records; body boundaries, byte totals and hashes; global neutral-base threshold; all eight candidate branch conditions, message-state selectors, flag operations, both source anomalies and terminal ScriptFuncEnd.

**Inferred only:** the high/low phases may represent per-state status notifications as base counts cross extreme thresholds. The numeric counters, flag bits and general-message keys are not assigned authored names.

**Open:** live Game mode, BASE_DATA owner/type/count, entry mask and group0 flags; which branch (if any) qualifies; actual generalId and localized EventText; rendered/audio output; displayed Map ID.


### Event5 exact 99-record wire/native source table

| Cmd | Section offset | File offset | Wire record | Native command string |
|---:|---:|---:|---|---|
| 0 | 0x25EF | 0x30FEF | 29 00 | 29 |
| 1 | 0x25F1 | 0x30FF1 | 25 0D 00 00 62 01 00 00 04 00 00 00 00 00 0E | 25 00 00 62 01 00 00 04 00 00 00 00 00 0E |
| 2 | 0x2600 | 0x31000 | 29 00 | 29 |
| 3 | 0x2602 | 0x31002 | 25 06 05 00 0E 00 00 00 | 25 05 00 0E 00 00 00 |
| 4 | 0x260A | 0x3100A | 25 06 01 00 0E 00 07 80 | 25 01 00 0E 00 07 80 |
| 5 | 0x2612 | 0x31012 | 25 06 01 00 0E 00 0E 80 | 25 01 00 0E 00 0E 80 |
| 6 | 0x261A | 0x3101A | 25 0D 00 00 08 01 00 01 04 00 00 00 00 00 16 | 25 00 00 08 01 00 01 04 00 00 00 00 00 16 |
| 7 | 0x2629 | 0x31029 | 26 02 00 0E | 26 00 0E |
| 8 | 0x262D | 0x3102D | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 9 | 0x2636 | 0x31036 | 01 0C 3D A9 00 00 01 01 01 01 00 01 01 01 | 01 3D A9 00 00 01 01 01 01 00 01 01 01 |
| 10 | 0x2644 | 0x31044 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 11 | 0x264D | 0x3104D | 04 04 00 00 0E 01 | 04 00 00 0E 01 |
| 12 | 0x2653 | 0x31053 | 04 04 00 00 15 00 | 04 00 00 15 00 |
| 13 | 0x2659 | 0x31059 | 26 02 00 61 | 26 00 61 |
| 14 | 0x265D | 0x3105D | 29 00 | 29 |
| 15 | 0x265F | 0x3105F | 25 06 05 00 1A 03 00 00 | 25 05 00 1A 03 00 00 |
| 16 | 0x2667 | 0x31067 | 25 06 01 00 1A 00 08 80 | 25 01 00 1A 00 08 80 |
| 17 | 0x266F | 0x3106F | 25 06 01 00 1A 00 0F 80 | 25 01 00 1A 00 0F 80 |
| 18 | 0x2677 | 0x31077 | 25 0D 00 00 14 01 00 04 04 00 00 00 00 00 16 | 25 00 00 14 01 00 04 04 00 00 00 00 00 16 |
| 19 | 0x2686 | 0x31086 | 26 02 00 1A | 26 00 1A |
| 20 | 0x268A | 0x3108A | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 21 | 0x2693 | 0x31093 | 01 0C 3D A9 00 03 01 01 01 01 00 01 01 01 | 01 3D A9 00 03 01 01 01 01 00 01 01 01 |
| 22 | 0x26A1 | 0x310A1 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 23 | 0x26AA | 0x310AA | 04 04 00 00 0F 01 | 04 00 00 0F 01 |
| 24 | 0x26B0 | 0x310B0 | 04 04 00 00 16 00 | 04 00 00 16 00 |
| 25 | 0x26B6 | 0x310B6 | 26 02 00 61 | 26 00 61 |
| 26 | 0x26BA | 0x310BA | 29 00 | 29 |
| 27 | 0x26BC | 0x310BC | 25 06 05 00 26 02 00 00 | 25 05 00 26 02 00 00 |
| 28 | 0x26C4 | 0x310C4 | 25 06 01 00 26 00 09 80 | 25 01 00 26 00 09 80 |
| 29 | 0x26CC | 0x310CC | 25 06 01 00 26 00 10 80 | 25 01 00 26 00 10 80 |
| 30 | 0x26D4 | 0x310D4 | 25 0D 00 00 20 01 00 03 04 00 00 00 00 00 16 | 25 00 00 20 01 00 03 04 00 00 00 00 00 16 |
| 31 | 0x26E3 | 0x310E3 | 26 02 00 26 | 26 00 26 |
| 32 | 0x26E7 | 0x310E7 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 33 | 0x26F0 | 0x310F0 | 01 0C 3D A9 00 02 01 01 01 01 00 01 01 01 | 01 3D A9 00 02 01 01 01 01 00 01 01 01 |
| 34 | 0x26FE | 0x310FE | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 35 | 0x2707 | 0x31107 | 04 04 00 00 10 01 | 04 00 00 10 01 |
| 36 | 0x270D | 0x3110D | 04 04 00 00 17 00 | 04 00 00 17 00 |
| 37 | 0x2713 | 0x31113 | 26 02 00 61 | 26 00 61 |
| 38 | 0x2717 | 0x31117 | 29 00 | 29 |
| 39 | 0x2719 | 0x31119 | 25 06 05 00 32 02 00 00 | 25 05 00 32 02 00 00 |
| 40 | 0x2721 | 0x31121 | 25 06 01 00 32 00 0A 80 | 25 01 00 32 00 0A 80 |
| 41 | 0x2729 | 0x31129 | 25 06 01 00 32 00 11 80 | 25 01 00 32 00 11 80 |
| 42 | 0x2731 | 0x31131 | 25 0D 00 00 2C 01 00 02 04 00 00 00 00 00 16 | 25 00 00 2C 01 00 02 04 00 00 00 00 00 16 |
| 43 | 0x2740 | 0x31140 | 26 02 00 32 | 26 00 32 |
| 44 | 0x2744 | 0x31144 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 45 | 0x274D | 0x3114D | 01 0C 3D A9 00 01 01 01 01 01 00 01 01 01 | 01 3D A9 00 01 01 01 01 01 00 01 01 01 |
| 46 | 0x275B | 0x3115B | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 47 | 0x2764 | 0x31164 | 04 04 00 00 11 01 | 04 00 00 11 01 |
| 48 | 0x276A | 0x3116A | 04 04 00 00 18 00 | 04 00 00 18 00 |
| 49 | 0x2770 | 0x31170 | 26 02 00 61 | 26 00 61 |
| 50 | 0x2774 | 0x31174 | 29 00 | 29 |
| 51 | 0x2776 | 0x31176 | 25 06 05 00 3E 00 00 00 | 25 05 00 3E 00 00 00 |
| 52 | 0x277E | 0x3117E | 25 06 01 00 3E 00 07 80 | 25 01 00 3E 00 07 80 |
| 53 | 0x2786 | 0x31186 | 25 06 01 00 3E 00 15 80 | 25 01 00 3E 00 15 80 |
| 54 | 0x278E | 0x3118E | 25 0D 00 00 38 01 00 01 05 00 00 00 00 00 03 | 25 00 00 38 01 00 01 05 00 00 00 00 00 03 |
| 55 | 0x279D | 0x3119D | 26 02 00 3E | 26 00 3E |
| 56 | 0x27A1 | 0x311A1 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 57 | 0x27AA | 0x311AA | 01 0C 4B A9 00 00 01 02 02 02 02 02 02 00 | 01 4B A9 00 00 01 02 02 02 02 02 02 00 |
| 58 | 0x27B8 | 0x311B8 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 59 | 0x27C1 | 0x311C1 | 04 04 00 00 0E 00 | 04 00 00 0E 00 |
| 60 | 0x27C7 | 0x311C7 | 04 04 00 00 15 01 | 04 00 00 15 01 |
| 61 | 0x27CD | 0x311CD | 26 02 00 61 | 26 00 61 |
| 62 | 0x27D1 | 0x311D1 | 29 00 | 29 |
| 63 | 0x27D3 | 0x311D3 | 25 06 05 00 4A 03 00 00 | 25 05 00 4A 03 00 00 |
| 64 | 0x27DB | 0x311DB | 25 06 01 00 4A 00 08 80 | 25 01 00 4A 00 08 80 |
| 65 | 0x27E3 | 0x311E3 | 25 06 01 00 4A 00 16 80 | 25 01 00 4A 00 16 80 |
| 66 | 0x27EB | 0x311EB | 25 0D 00 00 44 01 00 04 05 00 00 00 00 00 03 | 25 00 00 44 01 00 04 05 00 00 00 00 00 03 |
| 67 | 0x27FA | 0x311FA | 26 02 00 4A | 26 00 4A |
| 68 | 0x27FE | 0x311FE | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 69 | 0x2807 | 0x31207 | 01 0C 4B A9 00 03 01 02 02 02 02 02 02 00 | 01 4B A9 00 03 01 02 02 02 02 02 02 00 |
| 70 | 0x2815 | 0x31215 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 71 | 0x281E | 0x3121E | 04 04 00 00 0F 00 | 04 00 00 0F 00 |
| 72 | 0x2824 | 0x31224 | 04 04 00 00 16 01 | 04 00 00 16 01 |
| 73 | 0x282A | 0x3122A | 26 02 00 61 | 26 00 61 |
| 74 | 0x282E | 0x3122E | 29 00 | 29 |
| 75 | 0x2830 | 0x31230 | 25 06 05 00 56 02 00 00 | 25 05 00 56 02 00 00 |
| 76 | 0x2838 | 0x31238 | 25 06 01 00 56 00 09 80 | 25 01 00 56 00 09 80 |
| 77 | 0x2840 | 0x31240 | 25 06 01 00 56 00 17 80 | 25 01 00 56 00 17 80 |
| 78 | 0x2848 | 0x31248 | 25 0D 00 00 50 01 00 03 05 00 00 00 00 00 03 | 25 00 00 50 01 00 03 05 00 00 00 00 00 03 |
| 79 | 0x2857 | 0x31257 | 26 02 00 56 | 26 00 56 |
| 80 | 0x285B | 0x3125B | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 81 | 0x2864 | 0x31264 | 01 0C 4B A9 00 02 01 02 02 02 02 02 02 00 | 01 4B A9 00 02 01 02 02 02 02 02 02 00 |
| 82 | 0x2872 | 0x31272 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 83 | 0x287B | 0x3127B | 04 04 00 00 10 00 | 04 00 00 10 00 |
| 84 | 0x2881 | 0x31281 | 04 04 00 00 17 01 | 04 00 00 17 01 |
| 85 | 0x2887 | 0x31287 | 26 02 00 61 | 26 00 61 |
| 86 | 0x288B | 0x3128B | 29 00 | 29 |
| 87 | 0x288D | 0x3128D | 25 06 05 00 61 01 00 00 | 25 05 00 61 01 00 00 |
| 88 | 0x2895 | 0x31295 | 25 06 01 00 61 00 0A 80 | 25 01 00 61 00 0A 80 |
| 89 | 0x289D | 0x3129D | 25 06 01 00 61 00 18 80 | 25 01 00 61 00 18 80 |
| 90 | 0x28A5 | 0x312A5 | 25 0D 00 00 5C 01 00 02 05 00 00 00 00 00 03 | 25 00 00 5C 01 00 02 05 00 00 00 00 00 03 |
| 91 | 0x28B4 | 0x312B4 | 26 02 00 61 | 26 00 61 |
| 92 | 0x28B8 | 0x312B8 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 93 | 0x28C1 | 0x312C1 | 01 0C 4B A9 00 01 01 02 02 02 02 02 02 00 | 01 4B A9 00 01 01 02 02 02 02 02 02 00 |
| 94 | 0x28CF | 0x312CF | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 95 | 0x28D8 | 0x312D8 | 04 04 00 00 10 00 | 04 00 00 10 00 |
| 96 | 0x28DE | 0x312DE | 04 04 00 00 18 01 | 04 00 00 18 01 |
| 97 | 0x28E4 | 0x312E4 | 29 00 | 29 |
| 98 | 0x28E6 | 0x312E6 | 2A 00 | 2A |



## Section24 event1 — selector4 SetGameEnd state0, seven-command body

### Descriptor and paired caller route

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section offset 0x24A3; absolute file offset 0x30EA3.
- Exact 30 descriptor bytes:
  01 04 03 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 00 00 00 00 00 00 00 00 00 00 00
- Descriptor type4, selector4, signed byte+19=0, byte+20=0, appearance+6=0. Selector4 compares signed descriptor byte+19 against the third EventCheck argument (the SetGameEnd state index); byte+20 is not read.
- The paired SetGameEnd caller scans state slots0–3. For state0, the entry bit0 must be set, Game+0xA810[0] must be0, and GetSoldier(0) must be0. It then writes Game+0xA810[0]=1 before calling EventCheck(4,4,0,0).
- Caller call sites: ARMv7 0x15D1C; ARMv6 0x16830.
- CheckExtraEvent selector4 branch: ARMv7 0x6F978; ARMv6 0x711A8. It reads signed descriptor byte+19 and compares with the caller's state-index argument. Thus +19=0 selects this event for state0 only.
- After the selector match, common Script::EventCheck still checks Game::hasWinner(); when no winner exists, it reserves event index1 for later EventCtrl. The seven commands are not executed inline by SetGameEnd.

### Exact body and cursor replay

- Body section interval [0x24C3,0x24F7); absolute file interval [0x30EC3,0x30EF7).
- 7 records,52 wire bytes,45 native command-string bytes.
- Native SHA-256 c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f.
- Wire SHA-256 d30ef9eaa85124f9292012b20dad69938ab0bcc4bb251fb81df66f32983bacf3.
- The independently replayed cursor ends exactly at file0x30EF7, the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x24C3 | 0x30EC3 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 1 | 0x24CC | 0x30ECC | 01 0C 1A 1F 01 00 01 02 02 03 02 02 02 02 | 01 1A 1F 01 00 01 02 02 03 02 02 02 02 |
| 2 | 0x24DA | 0x30EDA | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 0x24E3 | 0x30EE3 | 04 04 00 00 07 01 | 04 00 00 07 01 |
| 4 | 0x24E9 | 0x30EE9 | 1C 01 0A | 1C 0A |
| 5 | 0x24EC | 0x30EEC | 00 06 01 5B 02 00 01 00 | 00 01 5B 02 00 01 00 |
| 6 | 0x24F4 | 0x30EF4 | 28 01 01 | 28 01 |

This native command-string SHA is identical to section25 event0's seven-command type4/state0 body; the section24 descriptor and source location are independent and are not borrowed from section25.

### Command effects in exact order

1. **Cmd0 — tone-in:** opcode22, selector1, duration8 ToneFunc update passes, RGB=(0,0,0), max alpha128, wait flag1. ToneFunc progresses once per EventCtrl update; after eight increments the overlay remains active at max alpha.
2. **Cmd1 — generalMessageScript:** opcode1, selected state is byte+4=0 (STATE_DATA[0]); message base byte+1=26; first EventData argument byte+3=1. The runtime generalId comes from STATE_DATA[0]+0x14, not from this DAT record. Dynamic command bytes cmd[6..12]=[2,2,3,2,2,2,2], with generalOffset[0..6]=[0,5,10,15,24,29,34], produce EventData field3 values [2,7,13,17,26,31,36] for generalId0..6. The addEventText tuple is (1,26+generalId,generalId+1,dynamicByte+generalOffset).
3. **Cmd2 — tone-out:** opcode22, selector0, duration8 ToneFunc update passes, RGB black, max alpha128, wait flag1. On completion ToneFunc clears the active overlay.
4. **Cmd3 — flag set:** opcode4 calls EventFlag(0,7,1), setting Script group0 bit7.
5. **Cmd4 — wait:** opcode28 value10; Script stores20 countdown units and state28. This is20 Script/EventCtrl update calls, not ten seconds.
6. **Cmd5 — messageScript:** opcode0 queues addEventText(byte+3,byte+1,signed(byte+6),byte+4) = (2,1,0,0).
7. **Cmd6 — gameEndScript:** opcode40 with signed byte+1=1 writes numeric value1 to Game+0xA850, then ScriptStackClear clears the active event/wait/deferred fields and all16 queued script entries. Game::hasWinner() is true for any Game+0xA850 value other than -1. The player-facing meaning of result selector1 is Open.

The stream is linear: tone-in → state0 generalMessage → tone-out → set group0 bit7 → wait10 → EventData(2,1,0,0) → gameEndScript(1). The final opcode40 clears ScriptStack; it is not merely ScriptFuncEnd.

### Confirmed / inferred / open

**Confirmed:** exact descriptor, type/selector/state0 caller match, paired caller PCs, selector4 byte+19 comparison, all seven wire/native records, exact offsets and hashes, tone parameters, dynamic state0 generalMessage formula, group0 bit7 set, wait20 update calls, EventData tuple and gameEndScript(1) result write/ScriptStackClear.

**Inferred only:** the text/result combination may represent completion of a state0 outcome. No authored narrative label is assigned.

**Open:** live entry/ruin/soldier gates; runtime STATE_DATA[0]+0x14 generalId; localized message and rendered tone/text; player-facing meaning of result1; actual match execution and displayed Map ID.



## Section24 event2 — selector4 SetGameEnd state2, five-command body

### Descriptor and paired caller route

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section offset 0x24F7; absolute file offset 0x30EF7.
- Exact 30 descriptor bytes:
  02 04 02 02 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 02 00 00 00 00 00 00 00 00 00 00
- Descriptor type4, selector4, signed byte+19=2, byte+20=0, appearance+6=0.
- Selector4 compares signed descriptor byte+19 with the third EventCheck argument, which is the SetGameEnd state index. The descriptor therefore selects state2; byte+20 is not read.
- The paired SetGameEnd state2 caller requires entry bit2 set, Game+0xA810[2]==0 and GetSoldier(2)==0. It sets Game+0xA810[2]=1 before EventCheck(4,4,2,0).
- Caller call sites: ARMv7 0x15E28; ARMv6 0x1693C.
- CheckExtraEvent selector4 branch: ARMv7 0x6F978; ARMv6 0x711A8. It compares signed descriptor byte+19 to the caller's state-index value.
- The common Script::EventCheck hasWinner gate still applies; only when no winner exists is event index2 reserved for later EventCtrl.

### Exact body and cursor replay

- Body section interval [0x2517,0x253F); absolute file interval [0x30F17,0x30F3F).
- 5 records,40 wire bytes,35 native command-string bytes.
- Native SHA-256 8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91.
- Wire SHA-256 6042be57d16e99eb23faa9d0c266fe1b73e3269401541414c2add98872e38d87.
- Independent cursor replay ends exactly at file0x30F3F, the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x2517 | 0x30F17 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 1 | 0x2520 | 0x30F20 | 01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02 | 01 1A 1F 01 02 01 02 02 03 02 02 02 02 |
| 2 | 0x252E | 0x30F2E | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 0x2537 | 0x30F37 | 04 04 00 00 09 01 | 04 00 00 09 01 |
| 4 | 0x253D | 0x30F3D | 2A 00 | 2A |

### Command effects in exact order

1. **Cmd0 — tone-in:** opcode22, selector1, duration8 ToneFunc update passes, RGB=(0,0,0), maximum alpha128, wait flag1.
2. **Cmd1 — generalMessageScript:** opcode1, selected state is byte+4=2 (STATE_DATA[2]); message base byte+1=26; first EventData argument byte+3=1. The runtime generalId comes from STATE_DATA[2]+0x14, not from this DAT record. Dynamic command bytes cmd[6..12]=[2,2,3,2,2,2,2], with generalOffset[0..6]=[0,5,10,15,24,29,34], produce EventData field3 values [2,7,13,17,26,31,36] for generalId0..6. The addEventText tuple is (1,26+generalId,generalId+1,dynamicByte+generalOffset).
3. **Cmd2 — tone-out:** opcode22, selector0, duration8 ToneFunc update passes, RGB black, maximum alpha128, wait flag1. Completion clears the active overlay.
4. **Cmd3 — flag set:** opcode4 calls EventFlag(0,9,1), setting Script group0 bit9.
5. **Cmd4 — ScriptFuncEnd:** opcode42 ends the current script function. It does not write Game+0xA850 and does not call ScriptStackClear. The already-set group0 bit9 remains as the direct command effect.

This five-command body is deliberately shorter than section24 event1's state0 path. It contains no waitScript, no messageScript and no gameEndScript/result-selector write. The state0 event1 body and state2 event2 body must not be normalized into one template.

### Confirmed / inferred / open

**Confirmed:** exact descriptor, selector4/state2 caller match, paired caller PCs, selector4 byte+19 comparison, all five wire/native records, bounds and hashes, tone parameters, state2 dynamic generalMessage formula, group0 bit9 set and terminal ScriptFuncEnd.

**Inferred only:** the tone and state2 message may be an owner/state result notification. The numeric message key and flag bit do not establish an authored faction or narrative label.

**Open:** live entry/ruin/soldier gates; runtime STATE_DATA[2]+0x14 generalId; localized message and rendered tone/text; any later result transition; displayed Map ID.

**Handoff correction:** the previous handoff line mistakenly called event2 a state1 event. The source descriptor has signed +19=2, and the paired call is EventCheck(4,4,2,0); event2 is SetGameEnd state2. State1 is event3 (descriptor +19=1).



## Section24 event3 — selector4 SetGameEnd state1, five-command body

### Descriptor and paired caller route

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section offset 0x253F; absolute file offset 0x30F3F.
- Exact 30 descriptor bytes:
  03 04 03 02 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00
- Descriptor type4, selector4, signed byte+19=1, byte+20=0, appearance+6=0. Selector4 compares signed descriptor byte+19 with the third EventCheck argument, the SetGameEnd state index; therefore this descriptor selects state1.
- The paired SetGameEnd state1 caller requires entry bit1 set, Game+0xA810[1]==0 and GetSoldier(1)==0; it sets Game+0xA810[1]=1 before EventCheck(4,4,1,0).
- Caller call sites: ARMv7 0x15DA0; ARMv6 0x168B4.
- CheckExtraEvent selector4 branch: ARMv7 0x6F978; ARMv6 0x711A8. It compares signed descriptor byte+19 with the supplied state-index argument; byte+20 is not read.
- The common Script::EventCheck hasWinner gate still applies before ReserveScript(eventIndex3).

### Exact body and cursor replay

- Body section interval [0x255F,0x2587); absolute file interval [0x30F5F,0x30F87).
- 5 records,40 wire bytes,35 native command-string bytes.
- Native SHA-256 8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64.
- Wire SHA-256 318a345dc6453a008e207712b782589e7da47a4cd3b666ef5f19f86495df21b0.
- Independent cursor replay ends exactly at file0x30F87, the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x255F | 0x30F5F | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 1 | 0x2568 | 0x30F68 | 01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02 | 01 1A 1F 01 01 01 02 02 03 02 02 02 02 |
| 2 | 0x2576 | 0x30F76 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 0x257F | 0x30F7F | 04 04 00 00 0A 01 | 04 00 00 0A 01 |
| 4 | 0x2585 | 0x30F85 | 2A 00 | 2A |

### Command effects in exact order

1. **Cmd0 — tone-in:** opcode22, selector1, duration8 ToneFunc update passes, RGB=(0,0,0), maximum alpha128, wait flag1.
2. **Cmd1 — generalMessageScript:** opcode1, selected state is byte+4=1 (STATE_DATA[1]); message base byte+1=26; first EventData argument byte+3=1. Runtime generalId comes from STATE_DATA[1]+0x14. Dynamic command bytes cmd[6..12]=[2,2,3,2,2,2,2], with generalOffset[0..6]=[0,5,10,15,24,29,34], produce EventData field3 values [2,7,13,17,26,31,36] for generalId0..6. The addEventText tuple is (1,26+generalId,generalId+1,dynamicByte+generalOffset).
3. **Cmd2 — tone-out:** opcode22, selector0, duration8 ToneFunc update passes, RGB black, maximum alpha128, wait flag1; completion clears the active overlay.
4. **Cmd3 — flag set:** opcode4 calls EventFlag(0,10,1), setting Script group0 bit10.
5. **Cmd4 — ScriptFuncEnd:** opcode42 ends the current script function. It does not write Game+0xA850 and does not call ScriptStackClear. Group0 bit10 remains set.

This is a distinct state1 five-command outcome: it shares the tone/generalMessage/flag/end shape with event2, but selects STATE_DATA[1] and bit10 rather than STATE_DATA[2] and bit9.

### Confirmed / inferred / open

**Confirmed:** exact descriptor and type4/selector4 state1 caller match; paired caller PCs; selector4 byte+19 comparison; all five source wire/native records, exact offsets and hashes; tone parameters; state1 dynamic generalMessage formula; group0 bit10 set; terminal ScriptFuncEnd.

**Inferred only:** the event may be a state1 result notification. No authored faction, display label or narrative identity is assigned.

**Open:** live entry/ruin/soldier gates; runtime STATE_DATA[1]+0x14 generalId; localized message and rendered tone/text; later result transition; displayed Map ID.



## Section24 event4 — selector4 SetGameEnd state3, five-command body

### Descriptor and paired caller route

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section offset 0x2587; absolute file offset 0x30F87.
- Exact 30 descriptor bytes:
  04 04 03 03 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 03 00 00 00 00 00 00 00 00 00 00
- Descriptor type4, selector4, signed byte+19=3, byte+20=0, appearance+6=0. Selector4 compares signed descriptor byte+19 with the third EventCheck argument, the SetGameEnd state index; therefore this descriptor selects state3.
- The paired SetGameEnd state3 caller requires entry bit3 set, Game+0xA810[3]==0 and GetSoldier(3)==0; it sets Game+0xA810[3]=1 before EventCheck(4,4,3,0).
- Caller call sites: ARMv7 0x15EB0; ARMv6 0x169C4.
- CheckExtraEvent selector4 branch: ARMv7 0x6F978; ARMv6 0x711A8. It compares signed descriptor byte+19 with the supplied state-index argument; byte+20 is not read.
- The common Script::EventCheck hasWinner gate still applies before ReserveScript(eventIndex4).

### Exact body and cursor replay

- Body section interval [0x25A7,0x25CF); absolute file interval [0x30FA7,0x30FCF).
- 5 records,40 wire bytes,35 native command-string bytes.
- Native SHA-256 36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07.
- Wire SHA-256 54d50d496168255793b8ca0c4d75ee2946156a58653c3d65c4fd6323617e9fe4.
- Independent cursor replay ends exactly at file0x30FCF, the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x25A7 | 0x30FA7 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 1 | 0x25B0 | 0x30FB0 | 01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02 | 01 1A 1F 01 03 01 02 02 03 02 02 02 02 |
| 2 | 0x25BE | 0x30FBE | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 0x25C7 | 0x30FC7 | 04 04 00 00 08 01 | 04 00 00 08 01 |
| 4 | 0x25CD | 0x30FCD | 2A 00 | 2A |

### Command effects in exact order

1. **Cmd0 — tone-in:** opcode22, selector1, duration8 ToneFunc update passes, RGB=(0,0,0), maximum alpha128, wait flag1.
2. **Cmd1 — generalMessageScript:** opcode1, selected state is byte+4=3 (STATE_DATA[3]); message base byte+1=26; first EventData argument byte+3=1. Runtime generalId comes from STATE_DATA[3]+0x14. Dynamic command bytes cmd[6..12]=[2,2,3,2,2,2,2], with generalOffset[0..6]=[0,5,10,15,24,29,34], produce EventData field3 values [2,7,13,17,26,31,36] for generalId0..6. The addEventText tuple is (1,26+generalId,generalId+1,dynamicByte+generalOffset).
3. **Cmd2 — tone-out:** opcode22, selector0, duration8 ToneFunc update passes, RGB black, maximum alpha128, wait flag1; completion clears the active overlay.
4. **Cmd3 — flag set:** opcode4 calls EventFlag(0,8,1), setting Script group0 bit8.
5. **Cmd4 — ScriptFuncEnd:** opcode42 ends the current script function. It does not write Game+0xA850 and does not call ScriptStackClear. Group0 bit8 remains set.

The five-command body mirrors the compact event2/state2 shape but selects STATE_DATA[3] and group0 bit8. No event result-selector value is written here.

### Confirmed / inferred / open

**Confirmed:** exact descriptor and type4/selector4 state3 caller match; paired caller PCs; selector4 byte+19 comparison; all five source wire/native records, exact offsets and hashes; tone parameters; state3 dynamic generalMessage formula; group0 bit8 set; terminal ScriptFuncEnd.

**Inferred only:** the event may be a state3 result notification. No authored faction, display label or narrative identity is assigned.

**Open:** live entry/ruin/soldier gates; runtime STATE_DATA[3]+0x14 generalId; localized message and rendered tone/text; later result transition; displayed Map ID.


## Section24 event6 — selector7 anchor0 caller and native predicate (2026-12-19)

### Source descriptor

- Original archive SHA-256 a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; original freemap.dat SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Descriptor section offset 0x28E8, absolute file offset 0x312E8; exact 30 bytes:
  05 04 09 03 01 01 00 00 00 00 00 00 00 00 00 00 00 00 07 00 00 00 00 00 00 00 00 00 00 00.
- Type4; selector byte+18=7; signed anchor byte+19=0; byte+20=0; nested command count5. Appearance byte+6=0.

### Paired SetGameEnd callers and exact argument correction

Both original slices were freshly disassembled from the archive executable.

- Scene::Game::SetGameEnd(): ARMv7 entry 0x15CA4; ARMv6 entry 0x167B8.
- Per-state gate for each i=0..3: Game+0xA7EC bit i must be set; Game+0xA810[i] must still be zero; GetSoldier(i) must return zero. The function then sets Game+0xA810[i]=1, calls EventCheck(4,4,i,0), and calls selector7.
- Selector7 call PCs:
  | State gate i | ARMv7 | ARMv6 |
  |---:|---:|---:|
  | 0 | 0x15D34 | 0x16848 |
  | 1 | 0x15DB8 | 0x168CC |
  | 2 | 0x15E40 | 0x16954 |
  | 3 | 0x15EC8 | 0x169DC |

**Correction to prior notes:** the selector7 call is EventCheck(4,7,0,0) for every eligible state gate, not EventCheck(4,7,i,0). The source instructions move the checked GetSoldier(i) result in r6 into both r3 and the stack argument; because the gate requires that result to equal zero, both arguments are zero. The state index i appears in the preceding selector4 call only: EventCheck(4,4,i,0).

The Game adapter forwards all four arguments unchanged (apart from converting Game* to Script*): ARMv7 0x14758..0x14774; ARMv6 0x15200..0x1521C.

### Selector7 predicate in CheckExtraEvent, paired slices

- Script::CheckExtraEvent(std::string const&,int,int,int) const: ARMv7 entry 0x6F86C, selector7 branch 0x6F9A4; ARMv6 entry 0x7109C, selector7 branch 0x711D4.
- Both dispatch on the supplied selector7, then load the signed anchor from descriptor byte+19. The selector7 branch does not use either external predicate/auxiliary integer argument and does not read descriptor byte+20.
- For section24 event6 anchor0, the Boolean condition from both slices is:
  1. isEntryState(0) must be true.
  2. isRuinState(0) must be false.
  3. For each other index j=1,2,3: if isEntryState(j) is false, that index imposes no further condition; if true, then either IsUnion(0,j) must be true or isRuinState(j) must be true. If neither union nor ruin holds, selector7 returns false.
- The anchor itself (j=0) is excluded from the union/ruin loop. This is a state-entry / union / ruin predicate, not a player-facing result label.

### EventCheck reservation boundary

- Script::EventCheck(int,int,int,int): ARMv7 0x73DAC, ARMv6 0x755F0. Type4 dispatch reaches CheckExtraEvent at V7 0x73E5C, V6 0x756A0.
- When the selector predicate returns true, both slices call Game::hasWinner() (V7 0x73E94, V6 0x756D8). A true winner blocks reservation; otherwise the matching event index is passed to ReserveScript (tail branch V7 0x73EB4, V6 0x756F8). This schedules/reserves the event; it does not execute the five-command body inline at SetGameEnd.

### Confirmed / inferred / open

**Confirmed:** exact original descriptor, selector7/anchor0, appearance byte, per-state SetGameEnd gates, all eight paired call PCs/argument forms, selector7 anchor extraction and full entry/union/ruin condition in both slices, unused external predicate/auxiliary args, Game adapter forwarding, type4 CheckExtraEvent route, hasWinner gate and ReserveScript tail.

**Inferred:** the anchor0 event appears designed to recognize an entry state0 condition in which every other entered state is either united with state0 or ruined. No authored faction/result interpretation is assigned.

**Open:** whether any of the gates/predicate hold in a live match; which SetGameEnd per-state call first reserves event6; duplicate reservation behavior for repeated eligible state gates in this specific execution; later text/visual/audio presentation and numeric result-selector meaning. The exact five-command source body is the next bounded action.


## Section24 event6 — selector7 anchor0, five-command native body (2026-12-19)

### Original descriptor and body replay

- Original Library archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Section24 file bounds: `[0x2EA00,0x31355)`, size `0x2955`; section SHA-256 `5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c`.
- Event6 descriptor section/file offset `0x28E8/0x312E8`; exact 30 bytes:
  `05 04 09 03 01 01 00 00 00 00 00 00 00 00 00 00 00 00 07 00 00 00 00 00 00 00 00 00 00 00`.
- Descriptor type4, selector byte+18=7, signed anchor byte+19=0, byte+20=0, appearance byte+6=0. Nested command count5.
- Body section interval `[0x2908,0x2927)`, absolute file interval `[0x31308,0x31327)`. Five records total31 wire bytes /26 native bytes.
- Wire SHA-256 `cec4f12a834317ea641fee765474d17389629e319869120ea2464fe5f20b122e`; native SHA-256 `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9`.
- Independent source cursor replay ends at section offset `0x2927`, exactly the following event7 descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x2908 | 0x31308 | 1C 01 0A | 1C 0A |
| 1 | 0x290B | 0x3130B | 00 06 00 5B 02 00 01 00 | 00 00 5B 02 00 01 00 |
| 2 | 0x2913 | 0x31313 | 1C 01 0A | 1C 0A |
| 3 | 0x2916 | 0x31316 | 01 0C 0B A9 00 00 01 00 00 01 00 01 01 01 | 01 0B A9 00 00 01 00 00 01 00 01 01 01 |
| 4 | 0x2924 | 0x31324 | 28 01 00 | 28 00 |

The concatenated wire/native streams are byte-for-byte identical to section28 event7 and section29 event6 (both independently documented selector7/anchor0 records). Their source contexts and file offsets are different; this identity is used only to corroborate handler semantics, not to substitute section24's source bounds or hashes.

### Opcode dispatch and paired native handlers

The original universal Mach-O was disassembled independently for both architectures. `Script::EventCtrl` calls `Script::ScriptFunc` and `MessageFunc` once per event-control pass:

| Routine / dispatch | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::EventCtrl` | 0x73BF8 | 0x7543C |
| `Script::ScriptFunc` | 0x73840 | 0x75088 |
| opcode0 `messageScript` dispatch call | 0x73974 | 0x751B8 |
| opcode1 `generalMessageScript` dispatch call | 0x73984 | 0x751C8 |
| opcode28 `waitScript` dispatch call | 0x73AE4 | 0x75328 |
| opcode40 `gameEndScript` dispatch call | 0x73B90 | 0x753D4 |
| `Script::waitScript` | 0x6DA08 | 0x6F204 |
| `Script::messageScript` | 0x6F6E0 | 0x70F0C |
| `Script::generalMessageScript` | 0x6F654 | 0x70E80 |
| `Script::gameEndScript` | 0x6E7B0 | 0x6FFA8 |
| `Script::ScriptStackClear` | 0x6E68C | 0x6FE84 |
| `Scene::Game::addEventText` | 0x146C4 | 0x15164 |

The dispatcher is the same opcode mapping in both slices. The four body opcodes route to the handlers shown above; no opcode42/ScriptFuncEnd is present.

### Exact execution effects in source order

1. **Cmd0 — wait:** opcode28, argument10. `waitScript` stores `10 << 1 = 20` at Script+0x114, sets Script+0x110=28 and advances Script+0x10C. While state28 is active, `Script::wait()` decrements +0x114 once per EventCtrl/ScriptFunc pass; at zero it sets +0x110=-1. This is20 update passes, not ten seconds. Paired wait routine PCs: V7 0x6D85C, V6 0x6F054.
2. **Cmd1 — messageScript:** command fields read by the handler produce `Scene::Game::addEventText(2,0,0,0)`: argument1 is cmd[3]=2; argument2 cmd[1]=0; argument3 signed cmd[6]=0; argument4 cmd[4]=0. Native cmd[2]=0x5B is not read by this handler and is not assigned a meaning here. Handler clears Script+0x110 to0 and advances +0x10C.
3. **Cmd2 — wait:** a second independent wait10, therefore another20 EventCtrl/ScriptFunc countdown passes.
4. **Cmd3 — generalMessageScript:** cmd[4]=0 selects `STATE_DATA[0]`; cmd[1]=11 is the message base; cmd[3]=0 is the first `addEventText` argument. The runtime generalId `g` is read from `STATE_DATA[0]+0x14`, not stored in this DAT record. The handler emits:
   `addEventText(0, 11+g, g+1, cmd[6+g] + generalOffset[g])`.
   Dynamic bytes cmd[6..12] are `[0,1,0,1,1,1,1]`. The previously paired/audited generalOffset table is `[0,5,10,15,24,29,34]`; for g=0..6 the computed fourth arguments are `[0,6,10,16,25,30,35]`. The actual runtime g and localized/rendered text are not recovered by this DAT body.
5. **Cmd4 — gameEndScript:** opcode40 (0x28), signed cmd[1]=0. Both handlers store numeric0 to `Game+0xA850`, then call `ScriptStackClear`.

### Exact ScriptStackClear writes and negative findings

Both slices reset all16 integer queue slots at `Script+0xC8..+0x104` to -1, then write -1 to:
- `Script+0x108` (active script index/state owner);
- `Script+0x110` (script wait/state);
- `Script+0x118` (deferred start-script slot).

The audited function contains no store to `Script+0x10C` or `Script+0x114`; do not describe the command pointer or wait countdown as explicitly cleared by this function. Event6 ends via gameEndScript/ScriptStackClear, not opcode42. This body has no tone command, no flagScript and no direct ScriptFuncEnd.

### Confirmed / inferred / open

**Confirmed:** original archive/DAT/section identity; exact event6 descriptor and five wire/native records; body boundaries, counts and both hashes; exact cursor boundary; identity with section28 event7 and section29 event6 command streams; paired ARMv6/ARMv7 opcode dispatch; two wait20 countdowns; message tuple (2,0,0,0); generalMessage STATE_DATA[0]/base11 formula and dynamic bytes; numeric Game+0xA850=0; precise ScriptStackClear queue and state writes; absence of writes to +0x10C/+0x114 and absence of opcode42.

**Inferred only:** the event body produces two timed pauses, two EventText additions, then ends the active script with numeric result selector0. The selector's authored meaning is not established by the numeric write.

**Open:** runtime generalId; localized EventText payload and presentation; whether the selector7 anchor0 predicate succeeds in any live match; which per-state caller first reserves event6; whether any repeated selector7 caller reaches a duplicate-reservation path; live screen/map identity and player-facing meaning of result0.


## Section24 event7 — deferred type1 start and automatic script end (2026-12-19)

### Original descriptor/body replay

- Original Library archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Section24 file bounds `[0x2EA00,0x31355)`, size `0x2955`; section SHA-256 `5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c`.
- Event7 descriptor section/file offset `0x2927/0x3127`; exact30 bytes:
  `06 01 05 02 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`.
- Descriptor type byte+1=1; appearance byte+6=0; index7 in LoadMapEvent's descriptor loop; following signed BE16 nested-command count=3.
- Body section interval `[0x2947,0x2955)`, absolute file interval `[0x31347,0x31355)`; 3 records,14 wire bytes/11 native bytes.
- Wire SHA-256 `26d04e0872d39359e4ad0e80a1cbb772719d7ae381525f89a06514f12aec4a4b`; native SHA-256 `88d57596876c45c245494a4f47d7d01225b36b9ca712954c1c285cc69c38f711`. Cursor replay ends exactly at the section end/file offset `0x31355`.

| Cmd | Section offset | File offset | Wire record | Native command |
|---:|---:|---:|---|---|
| 0 | 0x2947 | 0x31347 | 1C 01 0A | 1C 0A |
| 1 | 0x294A | 0x3134A | 00 06 DE 5B 02 00 01 00 | 00 DE 5B 02 00 01 00 |
| 2 | 0x2952 | 0x31352 | 1C 01 0A | 1C 0A |

### Deferred scheduling: LoadMapEvent → EventDataInit → Script+0x118

The original ARMv7 and ARMv6 executable slices were independently disassembled.

| Routine / operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::LoadMapEvent(std::string const&,int)` entry | 0x74010 | 0x75854 |
| EventDataInit call from the descriptor loop | 0x74324 | 0x75B68 |
| `Script::EventDataInit(int)` entry | 0x73EC4 | 0x75708 |
| type1 branch | 0x73F34 | 0x75778 |
| `Script::IsEventAppear(int)` call for type1 | 0x73F3C | 0x75780 |
| conditional store of descriptor index to Script+0x118 | 0x73F44 | 0x75788 |

- LoadMapEvent copies the current 30-byte descriptor to the Script event table, then calls EventDataInit with the current loop index. The index is held in the loop counter (V7 stack slot `sp+0x2C`; paired V6 loop has the same role). Event7 therefore passes integer7.
- EventDataInit reads the signed type byte at descriptor+1. Type0 calls IsEventAppear and immediately calls ReserveScript on success. **Type1 is different:** it calls IsEventAppear, and if true stores the event index directly into the single deferred slot `Script+0x118`; the type1 branch contains no ReserveScript call.
- IsEventAppear V7 entry `0x73C90` / V6 `0x754D4` reads signed descriptor byte+6. If it equals zero, it returns true immediately (V7 `0x73CC0`, V6 `0x75504`) without reaching ConditionCheck. Section24 event7 has +6=0, so its appearance gate takes this unconditional-success fast path.
- Section24 has one type1 descriptor, event7. Thus the single deferred slot is written with7 during LoadMapEvent; no second type1 descriptor in this section overwrites it during the same parse. This is the map-load scheduling step, not body execution.

### Deferred consumer: RunStartScript

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::RunStartScript()` entry | 0x70CD0 | 0x724FC |
| load Script+0x118 | 0x70CD8 | 0x72504 |
| test against -1 | 0x70CE0 | 0x7250C |
| `ReserveScript(index)` call if slot != -1 | 0x70CE8 | 0x72514 |
| clear Script+0x118 to -1 | 0x70CF0 | 0x7251C |
| write byte1 to Script+0xB48 | 0x70CF8 | 0x72524 |

Exact behavior in both slices:
1. Read the pending index from +0x118.
2. If it is -1, skip ReserveScript and leave the slot untouched.
3. Otherwise call ReserveScript(index), then write -1 to +0x118.
4. In either branch, write byte1 to +0xB48 and return.

RunStartScript does not itself execute the event's commands inline. ReserveScript starts the event immediately only if Script+0x108==-1; otherwise it writes the index into the first free one of the16 queue slots (+0xC8..+0x104). This is separate from EventCheck type4 reservation.

### RunStartScript call sites and caller-side gates

RunStartScript has multiple Game transition callers; the slot-consumer has no single hard-wired “after map load” call.

- `Scene::Game::toStartAnimation()`: V7 call PC `0x151C4`, V6 `0x15C9C`. It calls RunStartScript only when `Game+0xA7E4 == 1`.
- `Scene::Game::updateStageAnimation()`: V7 `0x17178`, V6 `0x17D20`. After the stage animation countdown expires and the animation is closed/disposed, it calls unless `Game+0xA7E4 == 5`.
- `Scene::Game::updateMapView()`: V7 `0x17288`, V6 `0x17E38`. Its branch is reached for process `Game+0xA7E4` equal1 or5; it then requires `Game+0xA7E0-29` in0..7 and the corresponding bit in mask `0xBF` to be set before calling.
- `Scene::Game::updateFadeIn()`: V7 call `0x173A0` when `Game+0xA7E4==3`, V6 `0x17F5C`; another call V7 `0x173E4` / V6 `0x17FA0` occurs when it equals2.
- Additional direct calls are in the suspend-load path: V7 `0x392BC,0x394AC,0x39534,0x39630`; V6 `0x3A48C,0x3A67C,0x3A704,0x3A838`. These are recovery/resume call sites, not evidence that the section24 event7 body necessarily executes on every one of them.

For the directly disassembled toStartAnimation path, Script+0x118 is consumed only after the caller sees Game+0xA7E4==1. The other Game transition paths above provide separate opportunities to consume a pending type1 slot. No claim is made about which caller is reached first in a live section24 match.

### Three-command body and implicit ScriptFuncEnd

| Cmd | Opcode | Native handler / exact effect |
|---:|---|---|
| 0 | 28 (`waitScript`), argument10 | Stores20 at Script+0x114 (`10 << 1`), sets Script+0x110=28 and advances Script+0x10C. |
| 1 | 0 (`messageScript`) | Handler arguments resolve to `Scene::Game::addEventText(2,222,0,0)`. Native cmd[1]=0xDE supplies222; cmd[3]=2; signed cmd[6]=0; cmd[4]=0. cmd[2]=0x5B is not read by messageScript and is not assigned a meaning here. |
| 2 | 28 (`waitScript`), argument10 | A second independent20-countdown wait, again storing20 at +0x114 and state28 at +0x110. |

- Paired handler addresses were already confirmed from the same original slices: `Script::waitScript` V7 `0x6DA08` / V6 `0x6F204`; `Script::wait()` V7 `0x6D85C` / V6 `0x6F054`; `Script::messageScript` V7 `0x6F6E0` / V6 `0x70F0C`; `Scene::Game::addEventText` V7 `0x146C4` / V6 `0x15164`.
- Each wait stores `10 << 1 = 20`; while Script+0x110==28, Script::wait decrements +0x114 once per EventCtrl/ScriptFunc pass, and on zero sets +0x110=-1. These are countdown passes, not seconds.
- There is **no explicit opcode42/ScriptFuncEnd, no opcode40/gameEndScript, and no Game+0xA850 result write** in this body.
- Reaching the end of the three-command vector invokes ScriptFuncEnd automatically. ScriptFunc V7 `0x73840` / V6 `0x75088` compares the incremented Script+0x10C command index with the event command count; when index is not less than count, it branches to ScriptFuncEnd (V7 tail `0x73BD8..0x73BE0`; V6 `0x7541C..0x75424`). Event7 has count3; after the second wait advances the pointer to3, vector exhaustion takes this path. This is a native interpreter end-of-stream transition, not a fourth DAT command.
- ScriptFuncEnd V7 `0x70D00` / V6 `0x7252C` sets Script+0x198=0, +0x108=-1 and +0x110=-1. If queue slot0 is populated, it calls ReserveScript on that entry, shifts the remaining15 entries left and clears slot15 to -1; it then calls `Scene::Game::endEventScene()`. It does not call ScriptStackClear, and it does not explicitly write +0x118, +0x10C or +0x114.

### Confirmed / inferred / open

**Confirmed:** original archive/DAT/section identity; exact event7 descriptor, type1 and appearance bytes; descriptor loop index7; exact three wire/native records, bounds, cursor boundary and hashes; paired LoadMapEvent/EventDataInit type1 path; IsEventAppear byte+6==0 fast path; deferred index write to Script+0x118; paired RunStartScript conditional ReserveScript and slot clear; +0xB48=1 write; direct Game caller sites and the listed gates; ReserveScript immediate-vs-queue path; two wait20 countdowns; message tuple (2,222,0,0); automatic end-of-vector ScriptFuncEnd and its paired writes/queue-drain/endEventScene behavior.

**Inferred only:** the data defines a delayed two-pause event-text sequence that is staged at map load and offered to the script scheduler later. No authored meaning is assigned to message value222, cmd byte0x5B, the section identity as a player-visible map, or any result/ending.

**Open:** which RunStartScript caller actually consumes event7 first in a live match; runtime pending-slot value if other subsystems write it; whether it is reserved immediately or queued at that time; queue contention and game-state-dependent caller reachability; localized EventText payload and presentation; any player-facing meaning of message ID222.


## Section24 event5 — selector5 wildcard owner-change caller and source stream (2026-12-19)

### Original descriptor and bounded 99-record stream

- Original Library archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Section24 file bounds [0x2EA00,0x31355), size0x2955, SHA-256 5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c.
- Event5 descriptor section/file offset 0x25CF/0x30FCF; exact30 bytes:
  07 04 03 05 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00.
- Descriptor type4, selector byte+18=5, signed anchor/wildcard byte+19=4, byte+20=0, appearance byte+6=0. Following signed BE16 nested-command count=99.
- Body section interval [0x25EF,0x28E8), absolute file interval [0x30FEF,0x312E8); exactly99 records, 761 wire bytes and 662 native command-string bytes.
- Wire SHA-256 b5512fb7d96c2e0e2e8bc158196fb3bddb64758130f64fef2cc29f952d0b1db7.
- Native SHA-256 4f4cc7eafd8b7ecfdc2f78413fdd997ce6f01817790400fb9880bb27bb9116e8.
- Independent parsing from the original archive ends exactly at section offset0x28E8, the next event6 descriptor.
- Native opcode frequency: opcode0x25 ×33; 0x16 ×16; 0x04 ×16; 0x26 ×15; 0x29 ×10; 0x01 ×8; 0x2A ×1. These are counts only; opcode semantics remain to be verified below.

### Paired SetBaseUser caller and exact owner-change gate

Fresh disassembly from the original universal Mach-O confirms the same path in both slices:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::SetBaseUser(int,int,int)` entry | 0x2CE2C | 0x2DDA4 |
| compare existing `BASE_DATA+0x04` owner with proposed owner | 0x2CF0C–0x2CF1C | 0x2DE84–0x2DE94 |
| verify `BASE_DATA` type-index field is not -1 | 0x2CEF8–0x2CF08 | 0x2DE70–0x2DE80 |
| setup `EventCheck(4,5,newOwner,0)` | 0x2CF20–0x2CF34 | 0x2DE98–0x2DEAC |
| EventCheck call | 0x2CF38 | 0x2DEB0 |
| later owner store to `BASE_DATA+0x04` on this transition path | 0x2D120 | 0x2E098 |

- The base-row type index is loaded before the check; if it is -1, the owner-change event call is skipped.
- The current owner at BASE_DATA+0x04 is compared with the proposed newOwner. If equal, EventCheck is skipped. If different and the type index is valid, SetBaseUser prepares type4/selector5 and forwards newOwner as EventCheck argument3 with argument4=0.
- The EventCheck is before the later owner write at V7 0x2D120 / V6 0x2E098. The trigger therefore observes a valid base row and its old owner while receiving the proposed new owner.
- EventCheck/CheckExtraEvent then applies its ordinary type4 matching and hasWinner/reservation gates; the SetBaseUser call does not execute this body inline.

### Paired CheckExtraEvent selector5 predicate

- `Script::CheckExtraEvent(std::string const&,int,int,int) const`: ARMv7 entry0x6F86C / ARMv6 entry0x7109C.
- Selector5 dispatch branch: ARMv7 0x6F984; ARMv6 0x711B4.
- Both slices sign-extend descriptor byte+19, compare it with4, and return true immediately when equal. Otherwise they compare that signed byte with the caller's newOwner argument and return equality.
- Exact relevant instructions:
  - V7 0x6F984–0x6F990: load descriptor pointer, LDRSB byte+19, CMP #4, BEQ true.
  - V7 0x6F994–0x6F9A0: compare signed descriptor byte with saved third argument; return boolean equality.
  - V6 0x711B4–0x711C0: same byte+19 / compare4 / wildcard true.
  - V6 0x711C4–0x711D0: compare signed byte with saved third argument; return boolean equality.
- Descriptor byte+20 is not read by this selector5 branch.
- Section24 event5 uses +19=4, so it is a wildcard owner-change candidate for every proposed newOwner accepted by the SetBaseUser caller. The shared Script::EventCheck hasWinner gate still decides whether it can be reserved.

### Confirmed / inferred / open

**Confirmed:** original archive and DAT hashes; section SHA/bounds; exact descriptor bytes and type4/selector5/+19=4; 99 nested commands, exact body/file offsets, byte totals, cursor end and both stream hashes; opcode-frequency census; paired SetBaseUser entry/call PCs; valid-base/type and changed-owner gates; argument tuple (4,5,newOwner,0); pre-owner-store call order; paired selector5 signed-byte wildcard/equality predicate and unused +20.

**Inferred only:** the event is eligible on a valid base-owner change regardless of the new owner value because the descriptor uses wildcard4. The eventual 99-command sequence may encode a broad transition/owner notification, but its data values have no assigned authored names.

**Open:** opcode0x25/0x26/0x29 semantics and exact runtime mutations; branch conditions/thresholds, dynamic STATE_DATA/generalId inputs, actual reserved/queued event state, exact visible/audio/localized output, and any player-facing meaning.


### Section24 event5 — paired ScriptFunc opcode dispatch correction (2026-12-19)

The byte dispatcher was traced directly in both original architecture slices. It indexes the jump table with the command's first native byte (no +1 adjustment):

| Native opcode byte | Decimal | ARMv7 dispatch target / handler | ARMv6 dispatch target / handler |
|---|---:|---|---|
| 0x25 | 37 | table slot 0x73954 → 0x73B58 → ifScript call 0x73B60 (handler 0x737AC) | slot 0x75198 → 0x7539C → ifScript call 0x753A4 (handler 0x74FF4) |
| 0x26 | 38 | slot 0x73958 → 0x73B68 → gotoScript call 0x73B70 (handler 0x6E138) | slot 0x7519C → 0x753AC → gotoScript call 0x753B4 (handler 0x6F934) |
| 0x27 | 39 | slot 0x7395C → 0x73B78 → randomGotoScript call 0x73B80 (handler 0x6E0F0) | slot 0x751A0 → 0x753BC → randomGotoScript call 0x753C4 (handler 0x6F8EC) |
| 0x28 | 40 | slot 0x73960 → 0x73B88 → gameEndScript call 0x73B90 | slot 0x751A4 → 0x753CC → gameEndScript call 0x753D4 |
| 0x29 | 41 | slot 0x73964 → common command-index advance at 0x73BB8; no opcode-specific handler | slot 0x751A8 → common command-index advance at 0x753FC; no opcode-specific handler |
| 0x2A | 42 | slot 0x73968 → ScriptFuncEnd tail at 0x73BD8..0x73BE0 | slot 0x751AC → ScriptFuncEnd tail at 0x7541C..0x75424 |

This corrects the earlier offset-shift shorthand in which the control-flow handlers were labelled one opcode too low. In this binary, section24 event5's 0x25 commands are **ifScript**, its 0x26 commands are **gotoScript**, its 0x29 records are command-index-only pass-throughs, and final 0x2A is ScriptFuncEnd.

- ifScript reads the signed condition type from native command byte+1. If ConditionCheck returns true it reads the 16-bit target at command offset2, stores target-1 into Script+0x10C, then the dispatcher increments the command index once. On false it leaves the pointer unchanged and the common dispatcher step advances to the following command.
- gotoScript reads the 16-bit target at command offset1, stores target-1 into Script+0x10C and returns false; the common dispatcher step advances to that target.
- Both ARM slices use this same dispatch mapping. Event5 has33 × ifScript (0x25),15 × gotoScript (0x26),10 × pass-through (0x29), and one explicit ScriptFuncEnd (0x2A). Do not reinterpret its 0x26 records as randomGotoScript; randomGoto is 0x27 and does not occur in this body.


### Section24 event5 — paired ConditionCheck semantics (2026-12-19)

The original ConditionCheck and GetExpressionVariable implementations were disassembled from both architecture slices. Event5 uses condition families 0,1 and5; the same field offsets and Boolean results are present in ARMv7 and ARMv6.

| Routine / branch | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::ConditionCheck` entry | 0x73408 | 0x74C50 |
| condition family0 numeric comparator | 0x73444 | 0x74C8C |
| condition family1 EventFlag query | 0x7353C | 0x74D84 |
| condition family5 EntryState query | 0x7370C | 0x74F54 |
| `Script::GetExpressionVariable(char,int)` | 0x70240 | 0x71A78 |
| `Script::EventFlag(int,int,int)` | 0x700C4 | 0x718FC |
| `Script::ifScript(std::string const&)` | 0x737AC | 0x74FF4 |

#### Family0 — signed integer expression comparator

- `ifScript` passes condition type from native command byte+1, command string, fixed data offset4, and its fourth argument. `ConditionCheck` uses that offset to read signed family byte at cmd[4], BE16 variable argument at cmd[5..6], signed comparator at cmd[7], signed RHS-mode byte at cmd[8], and BE32 RHS at cmd[10..13].
- LHS is `GetExpressionVariable(cmd[4], BE16(cmd+5))`.
- If cmd[8]==1, RHS is `GetExpressionVariable(cmd[9], BE32(cmd+10))`; otherwise RHS is the BE32 literal at cmd[10..13].
- Critical operand order: the ARM code compares RHS in r0 against LHS in r8 (`CMP(RHS,LHS)`), not LHS against RHS. Comparator values are therefore: 0 = RHS==LHS; 1 = RHS!=LHS; 2 = RHS<LHS (equivalent LHS>RHS); 3 = RHS>LHS (equivalent LHS<RHS); 4 = RHS<=LHS (equivalent LHS>=RHS); 5 = RHS>=LHS (equivalent LHS<=RHS). Relational branches use signed ARM comparisons.
- Event5's nine family0 tests all have RHS mode0 and literal RHS, so there is no second expression lookup. Correct source-derived thresholds: cmd1 `neutralBaseCount>=14` short-circuits to cmd98; cmds6/18/30/42 require the selected `getBaseCount` to be `>=22`; cmds54/66/78/90 require it to be `<=3`. The body continues past cmd1 only when neutral count is below14.

#### Event5 family1 expression variable — GetExpressionVariable family byte1

The paired GetExpressionVariable switch proves:
- family1, argument0 calls `Scene::Game::getNeutralBaseCount()`;
- family1, arguments1..4 call `Scene::Game::getBaseCount(argument-1)`;
- any other argument in family1 returns0.
No team/faction name is inferred from numeric getBaseCount indices0..3.

#### Family1 — EventFlag query

- `ConditionCheck` reads BE16 flag index at cmd[4..5], takes category as cmd[6] & 0x7F and invokes `EventFlag(category,index,3)`; op3 is `flopCheck` in both slices.
- It compares the returned bit (0/1) with cmd[6] >> 7. Event5's condition records all contain cmd[6]=0x80, so they test whether category0/index is currently set.
- This is a query only; family1 condition records do not mutate a flag. Mutations come later through opcode0x04/flagScript.

#### Family5 — EntryState equality

- `ConditionCheck` reads state index cmd[4], calls `Scene::Game::isEntryState(index)`, and returns whether that result equals cmd[5].
- Every event5 family5 record has expected byte cmd[5]=0. Therefore its `ifScript` jump occurs exactly when the indexed state is not an entry state; it falls through only when the state is an entry state.

**Confirmed:** paired ARMv6/ARMv7 routine addresses and matching operand interpretation; all comparator selectors; family1 expression mapping; family1 EventFlag test semantics; family5 EntryState equality and event5 expected value0.

**Open:** dynamic runtime values of neutral/base counts and event flags in an actual SetBaseUser-triggered match; exact fourth ifScript argument provenance beyond the inspected current-script slot; whether any particular block is reached live.


### Section24 event5 — complete branch graph, ToneFunc, EventText and flag effects (2026-12-19)

This section consolidates the exact 99-command graph after correcting the CMP operand order described above. All details below were checked against the original native command records and the paired ARMv6/ARMv7 handlers.

#### Global gate and priority order

- Cmd0 is native opcode0x29 (no opcode-specific operation; normal command-index advance).
- Cmd1 is `ifScript`, condition family0, target98, LHS `getNeutralBaseCount()`, RHS literal14, comparator4. Because the machine code performs `CMP(RHS,LHS)`, selector4 means RHS<=LHS. Thus **cmd1 is true when neutralBaseCount>=14**, and branches directly to explicit `ScriptFuncEnd` at cmd98. The remaining graph is considered only when neutralBaseCount<14.
- Cmd2 is another 0x29 pass-through.
- The eight candidates are evaluated in source order. Each candidate has an entry-state equality guard, two “flag already set” guards, then its count threshold. The first candidate that passes all guards executes its six-command effect body. Every body A–G ends with `gotoScript(97)`; H falls through to cmd97. Therefore a single invocation executes **at most one** body.
- If no candidate qualifies, execution reaches cmd97 (0x29 pass-through), then cmd98 (explicit 0x2A ScriptFuncEnd).

| Candidate | Guard command indices | State required | Group0 flags that must both be clear | Count expression | Effect body | Next candidate |
|---|---:|---:|---|---|---:|---:|
| A | 3–6 | entry state0 | 7,14 | getBaseCount(0)>=22 | 8–13 | 14 |
| B | 15–18 | entry state3 | 8,15 | getBaseCount(3)>=22 | 20–25 | 26 |
| C | 27–30 | entry state2 | 9,16 | getBaseCount(2)>=22 | 32–37 | 38 |
| D | 39–42 | entry state2 | 10,17 | getBaseCount(1)>=22 | 44–49 | 50 |
| E | 51–54 | entry state0 | 7,21 | getBaseCount(0)<=3 | 56–61 | 62 |
| F | 63–66 | entry state3 | 8,22 | getBaseCount(3)<=3 | 68–73 | 74 |
| G | 75–78 | entry state2 | 9,23 | getBaseCount(2)<=3 | 80–85 | 86 |
| H | 87–90 | entry state1 | 10,24 | getBaseCount(1)<=3 | 92–96 | 97 |

Exact branch destinations, to preserve command-index semantics:

| Candidate | Entry guard true target | Flag guard targets | Count guard true target | Count false `gotoScript` |
|---|---:|---:|---:|---:|
| A | 14 | 14,14 | 8 | 14 (cmd7) |
| B | 26 | 26,26 | 20 | 26 (cmd19) |
| C | 38 | 38,38 | 32 | 38 (cmd31) |
| D | 50 | 50,50 | 44 | 50 (cmd43) |
| E | 62 | 62,62 | 56 | 62 (cmd55) |
| F | 74 | 74,74 | 68 | 74 (cmd67) |
| G | 86 | 86,86 | 80 | 86 (cmd79) |
| H | 97 | 97,97 | 92 | 97 (cmd91) |

- The entry-state condition is `isEntryState(state)==0`; because the ifScript takes its jump when the condition is true, a state which is **not** entered skips the candidate. A candidate falls through only when its required state is entered.
- Each flag condition tests `EventFlag(0,index,3)` against expected1. A set flag takes the jump and skips the candidate; therefore both tested flags must be clear for the count check to run.
- Count condition selector4 means `literal22<=getBaseCount(index)`, equivalent to count>=22. Selector5 means `literal3>=getBaseCount(index)`, equivalent to count<=3.
- The next-candidate `gotoScript` is taken only when the count condition is false. If true, the ifScript target enters the effect body directly.
- Source anomaly D/high is retained exactly: entry guard uses state2, while count expression and message use index/state1. Source anomaly H/low is retained exactly: it clears group0 flag16, not17.

#### Tone command and ToneFunc paired behavior

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::toneScript(std::string const&)` | 0x6D990 | 0x6F18C |
| `Script::ToneFunc()` | 0x70960 | 0x72184 |
| `Script::EventCtrl()` call to ToneFunc | 0x73C4C | 0x75490 |

- `toneScript` copies native command fields to Script: byte+1 → +0x150 (mode); byte+2 → +0x154 (duration); bytes+3,+4,+5 → +0x158,+0x15C,+0x160 (RGB); byte+6 → +0x164 (alpha); it resets progress +0x168 to0.
- If signed byte+7 is nonzero (all16 event5 tone records use1), the handler increments Script+0x10C and sets Script+0x110=22, yielding a wait state for ToneFunc completion.
- EventCtrl invokes ToneFunc once per EventCtrl call in both slices. ToneFunc does nothing when mode is -1 or progress is already at/above duration; otherwise it increments +0x168 by1. On reaching duration, mode0 is reset to -1 at +0x150, and if Script+0x110==22 the wait state is reset to -1. Mode1 is not reset to -1 by this function.
- Each event5 effect body uses two commands with duration6, RGB=(0,0,0), alpha128 and wait1: first mode1, then mode0. Thus each is a six-ToneFunc-invocation progression; this is not a wall-clock duration claim.
- At completion ToneFunc also has a separate conditional call to `Scene::Game::toEndEpilogueMode()` when Game+0xA7E4==3. Whether that branch can occur on this event5 owner-change route is Open; no claim is made that it occurs in a live match.

#### GeneralMessage command fields and exact EventText tuples

- `Script::generalMessageScript(std::string const&)`: ARMv7 0x6F654; ARMv6 0x70E80. Both slices resolve `STATE_DATA[cmd[4]]`, read runtime generalId `g=STATE_DATA[cmd[4]]+0x14`, and call `Scene::Game::addEventText(cmd[3],cmd[1]+g,g+1,cmd[6+g]+generalOffset[g])`.
- The already independently recovered `generalOffset[0..6]` table is `[0,5,10,15,24,29,34]`. The bytes at cmd[2]=0xA9 and cmd[5]=1 are not consumed by this handler; no meaning is assigned here.
- The eight message records all use first addEventText argument cmd[3]=0. Their exact parameters are:

| Bodies | Message command indices | STATE_DATA index (cmd[4]) | Base (cmd[1]) | Dynamic cmd[6..12] | Fourth EventText argument for g=0..6 |
|---|---|---:|---:|---|---|
| A–D | 9,21,33,45 | 0,3,2,1 | 61 (0x3D) | [1,1,1,0,1,1,1] | [1,6,11,15,25,30,35] |
| E–H | 57,69,81,93 | 0,3,2,1 | 75 (0x4B) | [2,2,2,2,2,2,0] | [2,7,12,17,26,31,34] |

For any runtime `g` in the table's indexed range, the generated tuple is respectively:
- A–D: `addEventText(0,61+g,g+1,([1,1,1,0,1,1,1][g])+generalOffset[g])`.
- E–H: `addEventText(0,75+g,g+1,([2,2,2,2,2,2,0][g])+generalOffset[g])`.

The actual runtime g, localized string, and rendered EventText are not embedded in this DAT stream.

#### Exact group0 flag writes after each selected message

`flagScript` paired entries are ARMv7 0x701FC / ARMv6 0x71A34; `EventFlag` entries are ARMv7 0x700C4 / ARMv6 0x718FC. Opcode0x04 passes category byte, BE16 index and operation byte to EventFlag. Operation0 calls flopClear; operation1 flopSet; operation2 flopXor; operation3 flopCheck.

| Candidate | First flag command | Second flag command | Net intended command operations |
|---|---|---|---|
| A | cmd11: EventFlag(0,14,1) | cmd12: EventFlag(0,21,0) | set14; clear21 |
| B | cmd23: EventFlag(0,15,1) | cmd24: EventFlag(0,22,0) | set15; clear22 |
| C | cmd35: EventFlag(0,16,1) | cmd36: EventFlag(0,23,0) | set16; clear23 |
| D | cmd47: EventFlag(0,17,1) | cmd48: EventFlag(0,24,0) | set17; clear24 |
| E | cmd59: EventFlag(0,14,0) | cmd60: EventFlag(0,21,1) | clear14; set21 |
| F | cmd71: EventFlag(0,15,0) | cmd72: EventFlag(0,22,1) | clear15; set22 |
| G | cmd83: EventFlag(0,16,0) | cmd84: EventFlag(0,23,1) | clear16; set23 |
| H | cmd95: EventFlag(0,16,0) | cmd96: EventFlag(0,24,1) | clear16; set24 |

All these writes use category0 and indices7–24; operation values above are directly taken from the body records. The only post-body jump is the explicit cmd13/25/37/49/61/73/85 to command97 for candidates A–G; H ends directly at cmd97. Cmd97 is a 0x29 pass-through, and cmd98 is the explicit 0x2A ScriptFuncEnd.

### Confirmed / inferred / open boundary for the complete event5 body

**Confirmed:** all99 original commands and hashes; paired ARMv6/ARMv7 opcode dispatch; all eight branch conditions with correct RHS/LHS operand order; exact branch targets and priority; getNeutralBaseCount/getBaseCount mapping; both per-state guard anomalies; tone command fields and ToneFunc progress/wait behavior; all eight generalMessage field sets and EventText formulas; every group0 set/clear operation; explicit terminal ScriptFuncEnd and absence of gameEndScript/Game+0xA850 write.

**Inferred only:** the data has two threshold bands and appears to move paired group0 flags in opposing directions after an EventText/tone sequence. These patterns do not establish authored names for the statuses, factions, messages, or map.

**Open:** whether the selector5 wildcard candidate is reserved in a live SetBaseUser owner change; actual neutral/base counts and group0 flags; which candidate is first to qualify; STATE_DATA generalId values; whether Game+0xA7E4==3 reaches ToneFunc's epilogue path; localized EventText and visual presentation; player-facing meaning.


## Section24 event0 — FreeMap pack selector, actual map ID and split map-overlay routes (2026-12-19)

### Distinguish the two Game fields

The paired original `Scene::Game::startFreeGame(FreeModeData const&)` functions set two different values:

| Field / meaning | ARMv7 | ARMv6 | Source |
|---|---:|---:|---|
| `Game+0xA7E4 = 1` — select FreeMap resource pack | store at 0x3A0F8 | store at 0x3B324 | constant1 |
| `Game+0xA7E0 = FreeModeData[0]` — actual FreeMap map ID | store at 0x3A10C | store at 0x3B334 | first field of FreeModeData |
| validate map ID `<=39` | compare at 0x3A118 | compare at 0x3B340 | original assert path |

- ARMv7 `startFreeGame` entry: 0x3A0D8. ARMv6 entry: 0x3B300.
- The FreeMap loader has40 indexed DAT sections corresponding to actual map IDs0..39. Thus one-based section24 resolves to zero-based actual map ID23.
- `Game+0xA7E4` is the resource selector, not the selected map ID. `Game+0xA7E0` is the ID.
- `LoadMapData(bool)` copies these into `MapData+0x00` (pack selector) and `MapData+0x04` (section/map ID). Selector1 dispatches to `freemap.dat`, and the +4 value selects its indexed section. The event0 data in this note is therefore loaded from FreeMap ID23.

### Ordinary mapWrite/mapFill opcodes are no-ops for ID23

- Event0 command8 native bytes: `1A 01 04 05 01 01 01 8F`; it is `mapWriteScript(4,5)`. The neighboring command9 is `mapWriteScript(4,6)`. These numeric arguments are passed unchanged to the two-argument Game map-rewrite switch.
- `Scene::Game::mapReWrite(int,int)` recognizes only map IDs `5,7,9,18,19,20,21,26,30,33,36,39`; ID23 goes to the default no-mutation return in both architecture paths. Consequently **all100 ordinary opcode26/mapWriteScript commands in section24 event0 are no-ops on this selected map ID**, irrespective of their key pairs.
- `Scene::Game::mapFill(int,int)` has active scenario branches only for IDs `20,29,35,39`; ID23 takes its default no-mutation path. Consequently **all50 ordinary opcode25/mapFillScript commands in event0 are no-ops** on ID23.
- These conclusions concern only the ordinary two-argument presentation commands. They do not mean the event0 script or its base-chain operations are inert.

### The active ID23 path is inside baseChainScript

Paired `Script::baseChainScript(std::string const&)` handlers:
- ARMv7 entry0x71FB4; ARMv6 entry0x737D4.
- They update reciprocal `BASE_DATA` neighbor links and passability fields as described in `docs/MAP_EVENT_NOTES.md`. Selected detach/add operations also call the distinct overload `Scene::Game::mapReWrite(int x,int y,int mapKind,bool removeExisting)`.
- The overload itself requires `Game+0xA7E4==1` and `Game+0xA7E0==23`. Its paired entry addresses are ARMv7 0x2A23C and ARMv6 0x2B124.
- Four callsites, each paired by the matching command path:

| baseChain operation | ARMv7 call PC | ARMv6 call PC | bool argument | mapKind source |
|---|---:|---:|---:|---|
| Remove an existing reciprocal link from the source-side detach | 0x72120 | 0x73940 | true (1) | GetChain(oldNeighbor,sourceBase) reverse direction |
| Remove an existing reciprocal link from target-side detach | 0x7226C | 0x73A8C | true (1) | GetChain(oldTargetNeighbor,targetBase) reverse direction |
| Add the new target-side overlay | 0x7235C | 0x73B7C | false (0) | command byte+6, target direction |
| Add the new source-side overlay | 0x7244C | 0x73C6C | false (0) | command byte+2, source direction |

- Exact verified call PCs in the four paired paths are V7 `0x72120,0x7226C,0x7235C,0x7244C` and V6 `0x73940,0x73A8C,0x73B7C,0x73C6C`. The first two calls are in the old-link detach routes; the last two are in the new-link add routes.
- For each call, x/y are copied from the relevant `BASE_DATA+0x7C/+0x80` map-coordinate fields, with the original direction-dependent -1 adjustment preserved in the caller. The third argument is a numeric direction/mapKind; the fourth is the removeExisting flag.
- The overload's paired dispatcher accepts only mapKind1 or3:
  - mapKind1 selects the vertical static rewrite map and second live `OverrideMapChip` vector at Game+0xA3EC.
  - mapKind3 selects the horizontal static rewrite map and first live vector at Game+0xA3E0.
  - mapKind0 or2 falls outside both branches and changes neither vector.
- `removeExisting=true` removes the keyed chip only if it exists. `false` appends the static record only if the key is absent. This is separate from the ordinary two-byte `mapWriteScript` handler and its scenario whitelist.
- For setup command7 (`BASE_DATA[21]/dir0 -> BASE_DATA[11]/dir1)), the new target-side add requests mapKind1 (vertical); the source-side mapKind0 is outside the overload's two supported orientations. For setup command10 (`BASE_DATA[34]/dir2 -> BASE_DATA[33]/dir3)), the target-side add requests mapKind3 (horizontal); the source-side mapKind2 is outside the supported orientations. Old reciprocal links, if present, can independently request removals using the reverse direction returned by GetChain.
- The event0 numeric inventory already lists every baseChain/mapWrite/mapFill tuple and category hash. No duplicated tuple inventory is added here.

### Confirmed / inferred / open

**Confirmed:** paired FreeMap startup writes and ID bound; one-based section24 to actual FreeMap ID23 mapping; LoadMapData pack-selector/section-index separation; ordinary mapWrite/mapFill no-op whitelists for ID23; paired baseChain handler entries and four mapReWrite overload callsites; selector1 vertical/selector3 horizontal vector mapping; removeExisting behavior; exact setup command7/command10 direction operands.

**Inferred only:** the event0 data combines core BASE_DATA link changes with a separate optional overlay-chip presentation update. Numeric direction slots remain unnamed; no displayed map name is assigned to ID23.

**Open:** exact live values in BASE_DATA coordinate fields +0x7C/+0x80; which old reciprocal links exist when each command runs; which overlay records are actually inserted/removed in a run; random branch selection and initial event state; any human-facing identity for map ID23.


## Section24 event0 command10 — BASE_DATA[34]/dir2 to BASE_DATA[33]/dir3 (2026-12-19)

### Exact command and preconditions

- Zero-based nested command index10; body section offset0x1A23, absolute file offset0x30423.
- Wire record: `0C 07 22 02 22 00 21 03 FF`.
- Native command: `0C 22 02 22 00 21 03 FF`.
- Decoded fields: source BASE_DATA index34; source direction2; ArmyCarry argument6=34; passability value0; target BASE_DATA index33; target direction3; ArmyCarry mode=-1.
- Handler entries: `Script::baseChainScript` V7 0x71FB4 / V6 0x737D4.
- The initial source slot is `BASE_DATA[34]+0x34+4*2`. If it is -1, there is no prior source edge to detach. If occupied, `GetChain(oldNeighbor,34)` must find a reciprocal reverse direction before the old edge is processed.
- If target index33 already equals that old source neighbor, the unchanged-link exit is taken before the target-side replacement path. Otherwise an old reciprocal edge, if present, is carried/detached as detailed below.

### Old-edge detach and ArmyCarry

For an existing reciprocal edge on either side:
1. `GetChain(oldNeighbor,base)` returns the reverse direction only when the old neighbor's BASE_DATA record is occupied and its corresponding neighbor slot points back.
2. The matching `ArmyCarry` call is made with the old directed link tuple. For the source-side old edge: `ArmyCarry(34,2,oldNeighbor,reverseDirection,-1,34)`. For the target-side old edge: `ArmyCarry(33,3,oldTargetNeighbor,reverseDirection,-1,34)`.
3. If an active ARMY_DATA row matches either orientation, mode -1 takes the ArmyArrival branch; the sixth argument34 is copied to `ARMY_DATA+0x14` before `ArmyArrival(armyIndex)`. If there is no matching active row, ArmyCarry makes no army-record change.
4. The old reciprocal BASE_DATA neighbor slot is set to -1. The source-side path calls the ID23 overlay remover at V7 0x72120 / V6 0x73940; the target-side path calls it at V7 0x7226C / V6 0x73A8C. Both pass `removeExisting=true`, with mapKind from the returned reverse direction. Directions1/3 can remove a vertical/horizontal chip; 0/2 fall outside the overload's two supported map kinds and do not mutate a vector.
5. The detach-specific coordinates come from the old neighbor's `BASE_DATA+0x7C/+0x80` fields, subject to the direction-dependent coordinate adjustment in the caller.

These are conditional old-link effects. The DAT bytes do not establish which old links or active armies exist at runtime.

### New reciprocal edge and passability writes

Provided the unchanged-link exit is not taken, the requested pair is established:
- `BASE_DATA[33]+0x34+4*3 = 34`.
- `BASE_DATA[34]+0x34+4*2 = 33`.
- `BASE_DATA[33]+0x44+4*3 = 0`.
- `BASE_DATA[34]+0x44+4*2 = 0`.

### ID23 overlay result for the new pair

The caller rechecks `Game+0xA7E4==1`, `Game+0xA7E0==23`, and the relevant base index != -1 before each special overlay call.

- Target-side call: V7 0x7235C / V6 0x73B7C; arguments are target-base map coordinates from `BASE_DATA[33]+0x7C/+0x80`, `mapKind=3` (command byte+6), `removeExisting=false`. Direction3 is not one of the caller's coordinate-adjustment cases (2 or0), so the supplied coordinates are unchanged. The overload therefore selects the **horizontal** static map and first live `OverrideMapChip` vector at Game+0xA3E0; if this key is absent it appends the static record, and if already present it leaves the vector unchanged.
- Source-side call: V7 0x7244C / V6 0x73C6C; it passes `mapKind=2` (command byte+2) and `removeExisting=false`. The ID23 overload accepts only mapKind1 or3, so kind2 produces no vector mutation.

Thus the new requested relation always attempts a horizontal ID23 overlay insertion at the target base's coordinate key, subject to the special-mode/map-ID/base-index gates and duplicate-key rule. It does not insert a second overlay for the source direction2.

### Confirmed / inferred / open

**Confirmed:** exact original command bytes/offset and all operands; paired handler entry and all four map-rewrite call sites; old-link reciprocal tests and unchanged-link exit; exact old/new ArmyCarry tuples and mode -1 arrival behavior; reciprocal BASE_DATA writes and both passability writes; target-side mapKind3 horizontal insertion semantics and source-side mapKind2 no-op.

**Inferred only:** the command expresses a directed slot relation between numeric base34/dir2 and base33/dir3 and can update the separate horizontal overlay when run on FreeMap ID23. The numeric base and direction values are not given authored names.

**Open:** runtime old-neighbor indices/reverse directions; whether any matching armies exist; actual coordinate key in BASE_DATA[33]; whether its horizontal chip already exists; whether the owner/event scheduling path reaches this command in a live run; player-visible interpretation.


## Section24 event0 command13 — BASE_DATA[51]/dir3 to BASE_DATA[52]/dir2 (2026-12-19)

### Exact command and operands

- Zero-based event0 command13; section offset0x1A3E, absolute file offset0x3043E.
- Wire record: `0C 07 33 03 33 00 34 02 FF`.
- Native command: `0C 33 03 33 00 34 02 FF`.
- Source BASE_DATA index51, source direction3; ArmyCarry argument6=51; passability value0; target BASE_DATA index52, target direction2; ArmyCarry mode=-1.

### Conditional detach of prior links

- Source slot examined: `BASE_DATA[51]+0x34+4*3`. If it names an old neighbor and `GetChain(oldNeighbor,51)` verifies the reciprocal link, the handler calls `ArmyCarry(51,3,oldNeighbor,reverseDirection,-1,51)`, clears the old reciprocal slot and may remove its matching ID23 overlay at V7 0x72120 / V6 0x73940.
- Target slot examined: `BASE_DATA[52]+0x34+4*2`. If it names an old neighbor with a verified reciprocal link, the handler calls `ArmyCarry(52,2,oldTargetNeighbor,reverseDirection,-1,51)`, clears the old reciprocal slot and may remove its matching ID23 overlay at V7 0x7226C / V6 0x73A8C.
- In both paths, ArmyCarry acts only if a matching active ARMY_DATA row exists. Mode -1 selects ArmyArrival and argument6=51 is copied to ARMY_DATA+0x14 before that call. Missing/non-reciprocal BASE_DATA links do not cause the handler to invent a reverse link.
- If the requested target base52 already equals the existing source neighbor, the unchanged-link exit bypasses the detach/rebuild sequence.

### New reciprocal link and overlay

Provided the unchanged-link exit is not taken:
- `BASE_DATA[52]+0x34+4*2 = 51`.
- `BASE_DATA[51]+0x34+4*3 = 52`.
- `BASE_DATA[52]+0x44+4*2 = 0`.
- `BASE_DATA[51]+0x44+4*3 = 0`.

For FreeMap ID23, the new-link overlay calls are gated by `Game+0xA7E4==1`, `Game+0xA7E0==23` and the relevant base index != -1:
- Target-side: V7 0x7235C / V6 0x73B7C; `mapKind=2` (target direction). The overload supports only kinds1 and3, so this call does not mutate an overlay vector.
- Source-side: V7 0x7244C / V6 0x73C6C; `mapKind=3`, `removeExisting=false`, with coordinates read from `BASE_DATA[51]+0x7C/+0x80`. Direction3 triggers no coordinate decrement in the caller. The overload selects the horizontal static rewrite map and first vector Game+0xA3E0; it appends the keyed chip only when that coordinate key is absent.

Thus command13 attempts the horizontal overlay insertion at the **source** base51 coordinate key, while its target direction2 is outside the overload's two supported orientations. Any removals caused by pre-existing reciprocal links remain runtime-dependent.

### Confirmed / inferred / open

**Confirmed:** exact source bytes/offset and all operands; paired old/new map-rewrite call PCs; exact old/new BASE_DATA slots and passability writes; ArmyCarry tuples and mode -1 branch; direction3 horizontal source-side append; direction2 target-side no-op.

**Inferred only:** the data defines the directed numeric relation51/dir3 ↔ 52/dir2 and requests one horizontal overlay chip for base51 when the command reaches its new-link path.

**Open:** old reciprocal neighbors and active Army records; BASE_DATA[51] map coordinates and whether the corresponding chip already exists; whether the owner/event branch reaches command13 in a live run; player-visible identity.


## Section24 event0 — all 50 setup baseChainScript ID23 overlay requests (2026-12-19)

The original 50 setup records in the already verified numeric tuple inventory were replayed against the paired four-argument mapReWrite overload. For every setup command, exactly one of its source/target direction values is in the accepted set {1,3}; the other is 0 or2 and causes no overlay-vector mutation.

- Direction/mapKind1 → vertical static map → Game+0xA3EC.
- Direction/mapKind3 → horizontal static map → Game+0xA3E0.
- If the special ID23 gates pass and the new-link path is not bypassed as unchanged, the accepted side calls with `removeExisting=false`: append its static chip only when that coordinate key is absent.
- Across all50 setup records, the requested additions comprise24 vertical and26 horizontal chip-key attempts; 22 are target-side and28 source-side.
- These are potential operations encoded by the event0 setup records, not proof that all50 happen in one playthrough. Runtime BASE_DATA coordinate values, existing map-vector keys, link state and branch reachability remain unknown.

| group / flag bit | Setup command → one accepted side | group / flag bit | Setup command → one accepted side |
|---|---|---|---|
| G0 / 0 | 7:T11/V; 10:T33/H; 13:S51/H; 16:S3/V; 19:T0/V | G5 / 5 | 107:T13/H; 110:S42/V; 113:S20/H; 116:S34/V; 119:S23/H |
| G1 / 1 | 27:S23/V; 30:T40/H; 33:T44/H; 36:S12/H; 39:S4/V | G6 / 6 | 127:T1/V; 130:S41/H; 133:T53/H; 136:T14/H; 139:T21/V |
| G2 / 2 | 47:S32/V; 50:S1/H; 53:T43/H; 56:S15/V; 59:T20/V | G7 / 11 | 147:T35/V; 150:S30/V; 153:S2/H; 156:S10/V; 159:T32/H |
| G3 / 3 | 67:T43/V; 70:S24/H; 73:T40/V; 76:T21/H; 79:S54/H | G8 / 12 | 167:T41/V; 170:S5/V; 173:S23/V; 176:S30/H; 179:S34/H |
| G4 / 4 | 87:S31/H; 90:T4/H; 93:T25/V; 96:S0/H; 99:S12/V | G9 / 13 | 187:S50/H; 190:S3/H; 193:S53/H; 196:T24/V; 199:T2/V |

Notation: `Tn` = target BASE_DATA index n; `Sn` = source BASE_DATA index n; `V` = vertical mapKind1; `H` = horizontal mapKind3. The direction remains a numeric slot; no compass words are assigned.

The50 cleanup records have target=-1, passability0, mode11. They do not request new overlay additions. If the source link and reciprocal link exist, the handler's detach path may call ArmyCarry with mode11 (ArmyVanish) and remove an existing overlay using the dynamically returned reverse direction. Thus cleanup overlay removals cannot be enumerated as a fixed kind from the cleanup command's source-direction byte alone.


## Section24 event0 command16 — BASE_DATA[3]/dir1 to BASE_DATA[13]/dir0 (2026-12-19)

- Command index16; section/file offset0x1A59/0x30459.
- Wire: `0C 07 03 01 03 00 0D 00 FF`; native: `0C 03 01 03 00 0D 00 FF`.
- Fields: source base3, source direction1, ArmyCarry arg6=3, passability0, target base13, target direction0, mode=-1.
- If the old source/target slots contain reciprocal links and the requested target is not the unchanged-link case, the existing-edge paths use `ArmyCarry(3,1,oldNeighbor,reverseDirection,-1,3)` and/or `ArmyCarry(13,0,oldTargetNeighbor,reverseDirection,-1,3)`; mode-1 selects ArmyArrival only when a matching active army exists. Old reciprocal BASE_DATA slots are then cleared and old overlays may be removed by reverse mapKind.
- New pair writes: `BASE_DATA[13]+0x34+4*0 = 3`; `BASE_DATA[3]+0x34+4*1 = 13`; both corresponding `+0x44) passability slots receive0.
- The target-side new overlay call uses mapKind0 and is a no-op. The source-side call V7 0x7244C / V6 0x73C6C uses mapKind1, `removeExisting=false`, and coordinates from `BASE_DATA[3]+0x7C/+0x80`. It attempts to append the **vertical** ID23 static chip to Game+0xA3EC if that key is absent.
- Confirmed source bytes, slots, ArmyCarry tuples, paired overlay call semantics; Open old neighbor/army state, source coordinate key, duplicate-key state and live reachability.

## Section24 event0 command19 — BASE_DATA[10]/dir0 to BASE_DATA[0]/dir1 (2026-12-19)

- Command index19; section/file offset0x1A74/0x30474.
- Wire: `0C 07 0A 00 0A 00 00 01 FF`; native: `0C 0A 00 0A 00 00 01 FF`.
- Fields: source base10, source direction0, ArmyCarry arg6=10, passability0, target base0, target direction1, mode=-1.
- Conditional old-edge handling is identical at the generic handler boundary: valid reciprocal source/target links are carried with `ArmyCarry(10,0,oldNeighbor,reverseDirection,-1,10)` and/or `ArmyCarry(0,1,oldTargetNeighbor,reverseDirection,-1,10)`; any matching active army takes ArmyArrival, old reciprocal slots are cleared, and old overlay removal depends on the returned reverse direction.
- New pair writes: `BASE_DATA[0]+0x34+4*1 = 10`; `BASE_DATA[10]+0x34+4*0 = 0`; both corresponding `+0x44) passability slots receive0.
- The source-side new overlay request has mapKind0 and is a no-op. The target-side call V7 0x7235C / V6 0x73B7C uses mapKind1, `removeExisting=false`, and coordinates from `BASE_DATA[0]+0x7C/+0x80`; it attempts to append the **vertical** ID23 static chip to Game+0xA3EC only if the coordinate key is absent.
- Confirmed source bytes, reciprocal slots, ArmyCarry tuple, passability writes and paired vertical-add call. Runtime old links, armies, BASE_DATA[0] coordinates, duplicate-key state and reachability remain Open.


## Section24 event0 commands22–46 — G0 close, G1 flag gate and five G1 baseChain operations (2026-12-19)

### Close G0 and test G1 admission

| Cmd | Section offset | File offset | Wire record | Native command | Confirmed effect |
|---:|---:|---:|---|---|---|
| 22 | 0x1A8F | 0x3048F | `04 04 00 00 00 00` | `04 00 00 00 00` | `EventFlag(group0,bit0,op0)`: clear G0 bit0 |
| 23 | 0x1A95 | 0x30495 | `29 00` | `29` | Shared command-index advance |
| 24 | 0x1A97 | 0x30497 | `29 00` | `29` | Shared command-index advance |
| 25 | 0x1A99 | 0x30499 | `25 06 01 00 1B 00 01 80` | `25 01 00 1B 00 01 80` | ifScript: `EventFlag(group0,bit1,flopCheck)==1`; true target27 |
| 26 | 0x1AA1 | 0x304A1 | `26 02 00 2C` | `26 00 2C` | gotoScript target44 if cmd25 condition is false |

For command25, ifScript's BE16 jump target is at native bytes+2..+3 and equals27. ConditionCheck's type1 payload begins at native byte+4: BE16 bit index is1, selector byte is0x80 (group=0, expected state1). A set G0 bit1 enters G1; a clear bit1 falls through command26 and jumps to command44, skipping commands27–42. This is the same condition layout documented in `MAP_EVENT_NOTES.md` and independently present in the selector5 family1 guards.

### G1 — exact five base-chain commands and overlay side

Every command below uses passability0 and ArmyCarry mode-1. For a changed link, any old reciprocal source/target links are processed conditionally through GetChain and ArmyCarry; a matching active army follows ArmyArrival, old reciprocal slots are cleared, and any old overlay removal depends on the reverse direction returned by GetChain. The requested new neighbor slots and passability fields are then written. The table isolates the exact new pair and the supported ID23 overlay insertion.

| Cmd | Section / file | Native command | New directed pair | New overlay attempt for ID23 |
|---:|---|---|---|---|
| 27 | 0x1AA5 / 0x304A5 | `0C 17 01 17 00 21 00 FF` | BASE_DATA[23]/dir1 → BASE_DATA[33]/dir0 | Source side: mapKind1, vertical, keyed by BASE_DATA[23] coordinates; target kind0 no-op |
| 30 | 0x1AC0 / 0x304C0 | `0C 29 02 29 00 28 03 FF` | BASE_DATA[41]/dir2 → BASE_DATA[40]/dir3 | Target side: mapKind3, horizontal, keyed by BASE_DATA[40] coordinates; source kind2 no-op |
| 33 | 0x1ADB / 0x304DB | `0C 2D 02 2D 00 2C 03 FF` | BASE_DATA[45]/dir2 → BASE_DATA[44]/dir3 | Target side: mapKind3, horizontal, keyed by BASE_DATA[44] coordinates; source kind2 no-op |
| 36 | 0x1AF6 / 0x304F6 | `0C 0C 03 0C 00 0D 02 FF` | BASE_DATA[12]/dir3 → BASE_DATA[13]/dir2 | Source side: mapKind3, horizontal, keyed by BASE_DATA[12] coordinates; target kind2 no-op |
| 39 | 0x1B11 / 0x30511 | `0C 04 01 04 00 0E 00 FF` | BASE_DATA[4]/dir1 → BASE_DATA[14]/dir0 | Source side: mapKind1, vertical, keyed by BASE_DATA[4] coordinates; target kind0 no-op |

For each row, with source index S/direction dS and target index T/direction dT, the new link writes are:
- `BASE_DATA[T]+0x34+4*dT = S`;
- `BASE_DATA[S]+0x34+4*dS = T`;
- both corresponding `BASE_DATA+0x44+4*direction` passability values are set to0.

The supported side calls use `removeExisting=false`: if the keyed record is already present in its selected live vector, no duplicate is appended; otherwise the matching static ID23 record is appended. Vertical uses the second vector +0xA3EC; horizontal uses the first vector +0xA3E0.

### Interleaved ordinary mapWrite commands and end-of-G1 flag

- Cmd28: `mapWriteScript(10,8)`; cmd29: `mapWriteScript(10,9)`.
- Cmd31/32: `mapWriteScript(2,13)` / `mapWriteScript(3,13)`.
- Cmd34/35: `mapWriteScript(14,13)` / `mapWriteScript(15,13)`.
- Cmd37/38: `mapWriteScript(8,4)` / `mapWriteScript(9,4)`.
- Cmd40/41: `mapWriteScript(13,2)` / `mapWriteScript(13,3)`.
- All ten ordinary mapWrite commands are no-ops because the selected actual map ID is23 and the two-argument mapReWrite switch has no ID23 branch.
- Cmd42 (section0x1B2C/file0x3052C, wire `04 04 00 00 01 00`, native `04 00 00 01 00`) calls `EventFlag(0,1,0)`, clearing G1's flag bit1 after its five baseChain and ten ordinary mapWrite records.
- Cmd43/44 are both native opcode0x29 shared advances.
- Cmd45 tests group0 bit2 with ifScript type1 and branches true to cmd47. Cmd46 is gotoScript target64 when bit2 is not set; the next group is therefore admitted only by the next group0 flag.

### Confirmed / inferred / open

**Confirmed:** all exact command bytes, indices and offsets22–46; flag clear/test arguments and branch targets; all five G1 source/target indices and direction slots; all ten mapWrite pairs and their ID23 no-op dispatch; five possible overlay insertions (three horizontal, two vertical); all new reciprocal link/passability writes; G1 bit1 clear and next bit2 gate.

**Inferred only:** G1 is a second conditional setup group selected by group0 bit1; the five directed pairs are encoded as a bundle. No named terrain/direction or player-facing meaning is assigned.

**Open:** whether G0 bit1 is set when event0 reaches cmd25; live old-neighbor and ARMY_DATA contents; actual BASE_DATA coordinates and existing overlay keys; whether any of the five candidate chips is inserted or whether old chips are removed on this run.


## Section24 event0 commands47–66 — G2 flag gate and five baseChain operations (2026-12-19)

### G2 admission

- Cmd45 (section0x1B36/file0x30536) wire `25 06 01 00 2F 00 02 80`, native `25 01 00 2F 00 02 80`: ifScript condition family1 checks `EventFlag(group0,bit2,flopCheck)==1`. Its target is command47.
- Cmd46 (section0x1B3E/file0x3053E) wire `26 02 00 40`, native `26 00 40`: gotoScript target64 when bit2 is not set.
- Thus G2 executes only when group0 bit2 is set.

### G2 five links and exact ID23 overlay sides

All five use passability0 and ArmyCarry mode-1. Old reciprocal detach/ArmyArrival behavior is conditional on the old BASE_DATA slots, GetChain reverse-link proof and matching active ARMY_DATA row. On the non-unchanged new-link path, both reciprocal neighbor slots are written, and both matching +0x44 directional passability fields receive0.

| Cmd | Section / file | Native bytes | New pair | Accepted new overlay side |
|---:|---|---|---|---|
| 47 | 0x1B42 / 0x30542 | `0C 20 01 20 00 2A 00 FF` | BASE_DATA[32]/dir1 → BASE_DATA[42]/dir0 | Source32, mapKind1 vertical |
| 50 | 0x1B5D / 0x3055D | `0C 01 03 01 00 02 02 FF` | BASE_DATA[1]/dir3 → BASE_DATA[2]/dir2 | Source1, mapKind3 horizontal |
| 53 | 0x1B78 / 0x30578 | `0C 2C 02 2C 00 2B 03 FF` | BASE_DATA[44]/dir2 → BASE_DATA[43]/dir3 | Target43, mapKind3 horizontal |
| 56 | 0x1B93 / 0x30593 | `0C 0F 01 0F 00 19 00 FF` | BASE_DATA[15]/dir1 → BASE_DATA[25]/dir0 | Source15, mapKind1 vertical |
| 59 | 0x1BAE / 0x305AE | `0C 1E 00 1E 00 14 01 FF` | BASE_DATA[30]/dir0 → BASE_DATA[20]/dir1 | Target20, mapKind1 vertical |

For each row, let source index S/direction dS and target index T/direction dT. New reciprocal writes are `BASE_DATA[T]+0x34+4*dT=S` and `BASE_DATA[S]+0x34+4*dS=T`; the two corresponding `+0x44+4*direction` passability values are0. The accepted map overlay call uses `removeExisting=false` and the selected base's +0x7C/+0x80 coordinates. If that keyed static chip exists, no duplicate is appended; otherwise it is added to the relevant vector (vertical +0xA3EC, horizontal +0xA3E0). The opposite side's mapKind0 or2 is unsupported by the ID23 overload and makes no vector mutation.

- Interleaved mapWrite pairs are cmd48/49 (7,11)/(7,12), cmd51/52 (5,1)/(6,1), cmd54/55 (11,13)/(12,13), cmd57/58 (16,5)/(16,6), and cmd60/61 (1,8)/(1,9). All ten are default no-ops on actual FreeMap ID23.
- Cmd62 (section0x1BC9/file0x305C9, wire `04 04 00 00 02 00`, native `04 00 00 02 00`) clears `EventFlag(group0,bit2)`.
- Cmd63/64 are shared opcode0x29 advances.
- Cmd65 tests group0 bit3, true target67; cmd66 is gotoScript target84 when bit3 is clear. The next group is therefore separately flag-gated.

### Confirmed / inferred / open

**Confirmed:** commands45–66 original bytes/offsets and gate targets; G2 five directed link operands; reciprocal +0x34 and passability +0x44 writes; five possible overlay insertions (three vertical, two horizontal); all ten mapWrite no-op pairs for ID23; G2 bit2 clear and next bit3 gate.

**Inferred only:** G2 is another bundle of five conditional link changes admitted by group0 bit2. Numeric base/direction operands remain unnamed.

**Open:** live bit2 state; old neighbor links/reverse directions and army rows; coordinate keys and existing chips; whether the five link/overlay operations are reached in a live execution.


## Section24 event0 commands67–86 — G3 flag gate and five baseChain operations (2026-12-19)

### G3 admission and closing flag

- Cmd65 tests `EventFlag(group0,bit3,flopCheck)==1`; true target67. Cmd66 is gotoScript target84 when bit3 is clear. G3 is therefore admitted only by group0 bit3.
- Cmd82 (section0x1C66/file0x30666) wire `04 04 00 00 03 00`, native `04 00 00 03 00`: clear `EventFlag(group0,bit3)`.
- Cmd83/84 are shared opcode0x29 advances. Cmd85 tests group0 bit4 and jumps to87 if set; cmd86 goes to104 if bit4 is clear.

### G3 five directed links and supported ID23 overlay side

All five records have passability0 and ArmyCarry mode-1. Their old-link detaches and ArmyArrival effects are conditional; new link writes are reciprocal in BASE_DATA and write0 to both directional passability fields.

| Cmd | Section / file | Native bytes | New pair | Accepted new overlay side |
|---:|---|---|---|---|
| 67 | 0x1BDF / 0x305DF | `0C 35 00 35 00 2B 01 FF` | BASE_DATA[53]/dir0 → BASE_DATA[43]/dir1 | Target43, mapKind1 vertical |
| 70 | 0x1BFA / 0x305FA | `0C 18 03 18 00 19 02 FF` | BASE_DATA[24]/dir3 → BASE_DATA[25]/dir2 | Source24, mapKind3 horizontal |
| 73 | 0x1C15 / 0x30615 | `0C 32 00 32 00 28 01 FF` | BASE_DATA[50]/dir0 → BASE_DATA[40]/dir1 | Target40, mapKind1 vertical |
| 76 | 0x1C30 / 0x30630 | `0C 16 02 16 00 15 03 FF` | BASE_DATA[22]/dir2 → BASE_DATA[21]/dir3 | Target21, mapKind3 horizontal |
| 79 | 0x1C4B / 0x3064B | `0C 36 03 36 00 37 02 FF` | BASE_DATA[54]/dir3 → BASE_DATA[55]/dir2 | Source54, mapKind3 horizontal |

For each row, source S/direction dS and target T/direction dT lead to:
- `BASE_DATA[T]+0x34+4*dT=S`;
- `BASE_DATA[S]+0x34+4*dS=T`;
- both corresponding `BASE_DATA+0x44+4*direction` passability values become0.

The accepted overlay side calls the four-argument ID23 mapReWrite overload with `removeExisting=false`, using that side's BASE_DATA +0x7C/+0x80 coordinates. A key already present is not duplicated; otherwise vertical mapKind1 adds to Game+0xA3EC and horizontal mapKind3 to Game+0xA3E0. The opposite side's mapKind0 or2 is a no-op in this overload.

- Interleaved ordinary mapWrite pairs: cmd68/69 (10,14)/(10,15), cmd71/72 (14,7)/(15,7), cmd74/75 (1,14)/(1,15), cmd77/78 (5,7)/(6,7), cmd80/81 (14,16)/(15,16). All ten are no-ops on actual FreeMap ID23.
- This G3 group contains five mode-1/ArmyArrival-capable links, no mode11/ArmyVanish command.

### Confirmed / inferred / open

**Confirmed:** commands65–86 exact gate, clear and advance behavior; five link tuples and all corresponding reciprocal/passability writes; five possible ID23 overlay requests (two vertical, three horizontal); ten mapWrite no-op pairs; all five ArmyCarry modes are -1.

**Inferred only:** G3 is admitted by group0 bit3 and encodes a five-link update bundle. Numeric indices and directions are not assigned names.

**Open:** live bit3 value; old reciprocal links and active Army rows; actual BASE_DATA coordinates and duplicate overlay keys; whether any operation is reached in a live execution.


## Section24 event0 commands87–106 — G4 flag gate and first ArmyVanish-mode link (2026-12-19)

### G4 admission

- Cmd85 checks `EventFlag(group0,bit4,flopCheck)==1`; true target87. Cmd86 is gotoScript target104 if bit4 is clear.
- Cmd102 (section0x1D03/file0x30703), wire `04 04 00 00 04 00`, native `04 00 00 04 00`, clears `EventFlag(group0,bit4)`.
- Cmd103/104 are shared opcode0x29 advances. Cmd105 tests group0 bit5 and branches true to107; cmd106 goes to124 if bit5 is clear.

### G4 five requested BASE_DATA links

| Cmd | Section / file | Native bytes | New directed pair | ArmyCarry mode | Accepted new overlay |
|---:|---|---|---|---:|---|
| 87 | 0x1C7C / 0x3067C | `0C 1F 03 1F 00 20 02 FF` | BASE_DATA[31]/dir3 → BASE_DATA[32]/dir2 | -1 | Source31, mapKind3 horizontal |
| 90 | 0x1C97 / 0x30697 | `0C 05 02 05 00 04 03 0B` | BASE_DATA[5]/dir2 → BASE_DATA[4]/dir3 | 11 | Target4, kind3 = horizontal |
| 93 | 0x1CB2 / 0x306B2 | `0C 23 00 23 00 19 01 FF` | BASE_DATA[35]/dir0 → BASE_DATA[25]/dir1 | -1 | Target25, vertical |
| 96 | 0x1CCD / 0x306CD | `0C 00 03 00 00 01 02 FF` | BASE_DATA[0]/dir3 → BASE_DATA[1]/dir2 | -1 | Source0, horizontal |
| 99 | 0x1CE8 / 0x306E8 | `0C 0C 01 0C 00 16 00 FF` | BASE_DATA[12]/dir1 → BASE_DATA[22]/dir0 | -1 | Source12, vertical |

Direction2/0 on the opposite side is not supported by the ID23 four-argument overlay overload and makes no new-vector change. The accepted mapKind3 side inserts to horizontal vector Game+0xA3E0; kind1 inserts to vertical vector Game+0xA3EC.

For every command, when the unchanged-link exit is not taken, the requested reciprocal writes are:
- `BASE_DATA[target]+0x34+4*targetDir = source`;
- `BASE_DATA[source]+0x34+4*sourceDir = target`;
- both associated `BASE_DATA+0x44+4*direction` passability values receive0.

For old reciprocal links, the usual conditional GetChain/ArmyCarry/detach processing applies. **The mode11 exception at cmd90 is materially different:** when the old link and a matching active ARMY_DATA row exist, `ArmyCarry(5,2,oldNeighbor,reverseDirection,11,5)` or its target-side equivalent takes the non--1 branch and calls `ArmyVanish(armyIndex,11)`, not ArmyArrival. The general native helper can add its splash effect for a positive vanish argument. If no matching active army exists, no Army record is changed. Old reciprocal BASE_DATA slots are still cleared, and any ID23 overlay removal depends on the dynamic reverse direction from GetChain.

- Ordinary mapWrite pairs: cmd88/89 (5,10)/(6,10), cmd91/92 (14,1)/(15,1), cmd94/95 (16,8)/(16,9), cmd97/98 (2,1)/(3,1), cmd100/101 (7,5)/(7,6). All ten are no-ops on actual FreeMap ID23.
- G4's overlay-side distribution: three horizontal attempts (cmd87,90,96), two vertical attempts (cmd93,99).

### Confirmed / inferred / open

**Confirmed:** commands85–106 source bytes/offsets and gate targets; all five numeric link pairs; mode11 at cmd90 versus mode-1 at the other four; mode11's ArmyVanish route and possible splash; all requested reciprocal/passability writes; all five accepted overlay sides and ten ordinary mapWrite no-ops; G4 bit4 clear and next bit5 gate.

**Inferred only:** G4 contains a single deliberate ArmyVanish-mode edge embedded among four ArmyArrival-mode edges. This is a distinction in native operation, not a named unit or story action.

**Open:** whether cmd90 finds an existing reciprocal edge or matching active army; its runtime ArmyVanish/splash occurrence; all old-link states, coordinates, duplicate keys and live group4 reachability.

## Section24 event0 commands107–126 — G5 flag gate and five baseChain operations (2026-12-19)

### G5 admission and end-of-group flags

- Cmd105 checks EventFlag(group0,bit5,flopCheck)==1; true target107. Cmd106 is gotoScript target124 when bit5 is clear.
- Cmd122 (section0x1DA0/file0x307A0), wire 04 04 00 00 05 00, native 04 00 00 05 00, clears group0 bit5 with EventFlag(0,5,0).
- Cmd123/124 are shared advances. Cmd125 checks group0 bit6 and branches true to127; cmd126 goes to144 if bit6 is clear.

### G5 five directed links and ID23 overlay requests

All five records have passability0 and ArmyCarry mode-1. Old reciprocal links, if present and verified by GetChain, use the normal ArmyArrival branch only when an active matching ARMY_DATA row exists. A changed requested pair writes both BASE_DATA neighbor slots and both passability fields.

| Cmd | Section / file | Native bytes | New pair | Accepted overlay side |
|---:|---|---|---|---|
| 107 | 0x1D19 / 0x30719 | 0C 0E 02 0E 00 0D 03 FF | BASE_DATA[14]/dir2 → BASE_DATA[13]/dir3 | Target13, mapKind3 horizontal |
| 110 | 0x1D34 / 0x30734 | 0C 2A 01 2A 00 34 00 FF | BASE_DATA[42]/dir1 → BASE_DATA[52]/dir0 | Source42, mapKind1 vertical |
| 113 | 0x1D4F / 0x3074F | 0C 14 03 14 00 15 02 FF | BASE_DATA[20]/dir3 → BASE_DATA[21]/dir2 | Source20, mapKind3 horizontal |
| 116 | 0x1D6A / 0x3076A | 0C 22 01 22 00 2C 00 FF | BASE_DATA[34]/dir1 → BASE_DATA[44]/dir0 | Source34, mapKind1 vertical |
| 119 | 0x1D85 / 0x30785 | 0C 17 03 17 00 18 02 FF | BASE_DATA[23]/dir3 → BASE_DATA[24]/dir2 | Source23, mapKind3 horizontal |

For each row, new link writes are BASE_DATA[target]+0x34+4*targetDir=source and BASE_DATA[source]+0x34+4*sourceDir=target; both corresponding +0x44+4*direction passability fields become0. The accepted side is gated by FreeMap ID23 and the relevant base index !=-1; it calls the ID23 overload with removeExisting=false and the selected base's map coordinates. A duplicate coordinate key is not appended again. Unsupported opposite-side kinds0/2 do not touch either vector.

- Interleaved mapWrite pairs: cmd108/109 (11,4)/(12,4), cmd111/112 (7,14)/(7,15), cmd114/115 (2,7)/(3,7), cmd117/118 (13,11)/(13,12), cmd120/121 (11,7)/(12,7). All ten are no-ops on FreeMap ID23.
- G5 new overlay-side distribution: three horizontal attempts (107,113,119) and two vertical (110,116).
- No mode11 ArmyVanish operation occurs in G5; all five ArmyCarry modes are -1.

### Confirmed / inferred / open

Confirmed: commands105–126 raw bytes/offsets and gate targets; five link tuples and both neighbor/passability writes; all ten mapWrite no-op pairs for ID23; three possible horizontal and two possible vertical overlay insertions; G5 bit5 clear and following bit6 gate; ArmyCarry mode-1 for all five.

Inferred only: G5 is the five-link group admitted by group0 bit5. Numeric base/direction operands remain unlabelled.

Open: whether bit5 is set; runtime old links, armies, coordinates and overlay duplicate keys; whether any operation is reached in a live execution.
## Section24 event0 commands127–146 — G6 flag gate and five baseChain operations (2026-12-19)

### G6 admission and closing flag

- Cmd125 checks EventFlag(group0,bit6,flopCheck)==1; true target127. Cmd126 is gotoScript target144 when bit6 is clear.
- Cmd142 (section0x1E3D/file0x3083D), wire 04 04 00 00 06 00, native 04 00 00 06 00, clears group0 bit6 via EventFlag(0,6,0).
- Cmd143/144 are shared advances. Cmd145 checks group0 bit11 and branches true to147; cmd146 goes to164 if bit11 is clear. Group numbering therefore skips from bit6 to bit11 after G6.

### G6 five directed links and ID23 overlay requests

All five commands use passability0 and ArmyCarry mode-1. Old reciprocal link detach/carry effects remain conditional on GetChain and active ARMY_DATA matches. If the requested pair is not unchanged, the handler writes both reciprocal BASE_DATA neighbor slots and both associated +0x44 directional passability fields to0.

| Cmd | Section / file | Native bytes | New pair | Accepted overlay side |
|---:|---|---|---|---|
| 127 | 0x1DB6 / 0x307B6 | 0C 0B 00 0B 00 01 01 FF | BASE_DATA[11]/dir0 → BASE_DATA[1]/dir1 | Target1, mapKind1 vertical |
| 130 | 0x1DD1 / 0x307D1 | 0C 29 03 29 00 2A 02 FF | BASE_DATA[41]/dir3 → BASE_DATA[42]/dir2 | Source41, mapKind3 horizontal |
| 133 | 0x1DEC / 0x307EC | 0C 36 02 36 00 35 03 FF | BASE_DATA[54]/dir2 → BASE_DATA[53]/dir3 | Target53, mapKind3 horizontal |
| 136 | 0x1E07 / 0x30807 | 0C 0F 02 0F 00 0E 03 FF | BASE_DATA[15]/dir2 → BASE_DATA[14]/dir3 | Target14, mapKind3 horizontal |
| 139 | 0x1E22 / 0x30822 | 0C 1F 00 1F 00 15 01 FF | BASE_DATA[31]/dir0 → BASE_DATA[21]/dir1 | Target21, mapKind1 vertical |

The accepted side requests insertion with removeExisting=false under the FreeMap selector1/mapID23/base-index gates. mapKind1 uses the vertical static table and Game+0xA3EC; mapKind3 uses the horizontal static table and Game+0xA3E0. The opposite kind0/2 side is a no-op. An already-present coordinate key is not duplicated.

- Interleaved mapWrite pairs: cmd128/129 (4,2)/(4,3), cmd131/132 (5,13)/(6,13), cmd134/135 (11,16)/(12,16), cmd137/138 (14,4)/(15,4), cmd140/141 (4,8)/(4,9). All ten are default no-ops on FreeMap ID23.
- G6 overlay-side distribution: two vertical attempts (127,139), three horizontal (130,133,136).
- All five G6 baseChain commands use ArmyCarry mode-1; no ArmyVanish mode11 occurs in this group.

### Confirmed / inferred / open

Confirmed: G6 gate bit6 and false skip target144; five source/target/direction tuples and exact bytes/offsets; reciprocal BASE_DATA and passability writes; five possible overlay requests and their vertical/horizontal sides; ten ID23 mapWrite no-op pairs; flag6 clear and next bit11 gate; ArmyCarry mode-1 across all five.

Inferred only: G6 is admitted by group0 bit6 and is another five-link numeric setup bundle.

Open: live bit6/bit11 values; runtime reciprocal links and active armies; coordinate keys and duplicate chips; actual G6 branch reachability.
## Section24 event0 commands147–166 — G7 flag gate and five baseChain operations (2026-12-19)

### G7 admission and closing flag

- Cmd145 tests EventFlag(group0,bit11,flopCheck)==1; true target147. Cmd146 is gotoScript target164 when bit11 is clear.
- Cmd162 (section0x1EDA/file0x308DA), wire 04 04 00 00 0B 00, native 04 00 00 0B 00, clears group0 bit11 via EventFlag(0,11,0).
- Cmd163/164 are shared advances. Cmd165 tests group0 bit12 and branches true to167; cmd166 goes to184 when bit12 is clear.

### G7 five directed links and ID23 overlay requests

All five commands use passability0 and ArmyCarry mode-1. The usual conditional old-link path applies: only reciprocal old links returned by GetChain are detached, and only a matching active ARMY_DATA row reaches ArmyArrival.

| Cmd | Section / file | Native bytes | New pair | Accepted overlay side |
|---:|---|---|---|---|
| 147 | 0x1E53 / 0x30853 | 0C 2D 00 2D 00 23 01 FF | BASE_DATA[45]/dir0 → BASE_DATA[35]/dir1 | Target35, mapKind1 vertical |
| 150 | 0x1E6E / 0x3086E | 0C 1E 01 1E 00 28 00 FF | BASE_DATA[30]/dir1 → BASE_DATA[40]/dir0 | Source30, mapKind1 vertical |
| 153 | 0x1E89 / 0x30889 | 0C 02 03 02 00 03 02 FF | BASE_DATA[2]/dir3 → BASE_DATA[3]/dir2 | Source2, mapKind3 horizontal |
| 156 | 0x1EA4 / 0x308A4 | 0C 0A 01 0A 00 14 00 FF | BASE_DATA[10]/dir1 → BASE_DATA[20]/dir0 | Source10, mapKind1 vertical |
| 159 | 0x1EBF / 0x308BF | 0C 21 02 21 00 20 03 FF | BASE_DATA[33]/dir2 → BASE_DATA[32]/dir3 | Target32, mapKind3 horizontal |

For each pair S/dS → T/dT, new-link writes are BASE_DATA[T]+0x34+4*dT=S and BASE_DATA[S]+0x34+4*dS=T, plus passability0 at both corresponding +0x44 directional fields. The accepted mapKind1/3 side requests removeExisting=false under the FreeMap selector1/mapID23/base-index gates; it uses that base's +0x7C/+0x80 coordinates, and appends only if the coordinate key is absent. The opposite kind0/2 call makes no overlay-vector change.

- Interleaved mapWrite pairs: cmd148/149 (16,11)/(16,12), cmd151/152 (1,11)/(1,12), cmd154/155 (8,1)/(9,1), cmd157/158 (1,5)/(1,6), cmd160/161 (8,10)/(9,10). All ten are no-ops on FreeMap ID23.
- G7 overlay-side distribution: three vertical attempts (147,150,156) and two horizontal (153,159).
- All five G7 ArmyCarry modes are -1; no ArmyVanish mode11 appears in this group.

### Confirmed / inferred / open

Confirmed: commands145–166 exact source bytes/offsets and gate targets; five directed link operands and reciprocal/passability writes; all ten mapWrite no-op pairs for ID23; three possible vertical and two possible horizontal overlay insertions; bit11 clear and next bit12 gate; mode-1 across all five links.

Inferred only: G7 is the five-link setup bundle guarded by group0 bit11.

Open: runtime bit11/12 values; existing reciprocal links and active armies; BASE_DATA coordinate keys/duplicate overlays; whether any G7 command is executed in a live run.
## Section24 event0 commands167–186 — G8 flag gate and five ArmyVanish-mode links (2026-12-19)

### G8 admission and closing flag

- Cmd165 checks EventFlag(group0,bit12,flopCheck)==1; true target167. Cmd166 is gotoScript target184 when bit12 is clear.
- Cmd182 (section0x1F77/file0x30977), wire 04 04 00 00 0C 00, native 04 00 00 0C 00, clears group0 bit12 via EventFlag(0,12,0).
- Cmd183/184 are shared advances. Cmd185 checks group0 bit13 and branches true to187; cmd186 goes to204 if bit13 is clear.

### G8 five directed links and mode11 ArmyVanish path

Every G8 baseChain command has passability0 and ArmyCarry mode11, not -1. When the old reciprocal edge and a matching active ARMY_DATA row exist, the non--1 mode makes ArmyCarry call ArmyVanish(armyIndex,11); because the vanish argument is positive, the helper's splash-effect branch is eligible. If no matching active army exists, no ARMY record is changed. Old reciprocal BASE_DATA slots are still detached when GetChain confirms the reverse link.

| Cmd | Section / file | Native bytes | New pair | Accepted overlay side |
|---:|---|---|---|---|
| 167 | 0x1EF0 / 0x308F0 | 0C 33 00 33 00 29 01 0B | BASE_DATA[51]/dir0 → BASE_DATA[41]/dir1 | Target41, mapKind1 vertical |
| 170 | 0x1F0B / 0x3090B | 0C 05 01 05 00 0F 00 0B | BASE_DATA[5]/dir1 → BASE_DATA[15]/dir0 | Source5, mapKind1 vertical |
| 173 | 0x1F26 / 0x30926 | 0C 17 01 17 00 21 00 0B | BASE_DATA[23]/dir1 → BASE_DATA[33]/dir0 | Source23, mapKind1 vertical |
| 176 | 0x1F41 / 0x30941 | 0C 1E 03 1E 00 1F 02 0B | BASE_DATA[30]/dir3 → BASE_DATA[31]/dir2 | Source30, mapKind3 horizontal |
| 179 | 0x1F5C / 0x3095C | 0C 22 03 22 00 23 02 0B | BASE_DATA[34]/dir3 → BASE_DATA[35]/dir2 | Source34, mapKind3 horizontal |

For each pair S/dS → T/dT, new-link writes are BASE_DATA[T]+0x34+4*dT=S and BASE_DATA[S]+0x34+4*dS=T, plus0 to both associated +0x44 directional passability fields. The supported kind1 or kind3 side calls the FreeMap ID23 overload with removeExisting=false and the selected base's map-coordinate key; it appends only if the key is absent. Kind0/2 on the opposite side does not touch either vector.

- Interleaved mapWrite pairs: cmd168/169 (4,14)/(4,15), cmd171/172 (16,2)/(16,3), cmd174/175 (10,8)/(10,9), cmd177/178 (2,10)/(3,10), cmd180/181 (14,10)/(15,10). All ten are no-ops on actual FreeMap ID23.
- G8 overlay distribution: three vertical attempts (167,170,173), two horizontal (176,179).
- The ArmyCarry argument6 value remains the source base index in each record; mode11 is the independent ArmyVanish selector.

### Confirmed / inferred / open

Confirmed: G8 bit12 admission/clear and next bit13 gate; five exact link tuples/bytes/offsets; reciprocal BASE_DATA and passability writes; all five ArmyCarry modes11 and resulting conditional ArmyVanish(,11) path; three vertical and two horizontal possible ID23 overlay insertions; ten mapWrite no-op pairs.

Inferred only: G8 is a five-link update bundle whose army-carry behavior differs from groups using mode-1.

Open: whether any old edge has an active army and invokes ArmyVanish/splash; live coordinates and duplicate overlay keys; bit12/13 state and live G8 reachability.
## Section24 event0 commands187–203 — G9, final group gate and random cleanup dispatch (2026-12-19)

### G9 admission and flag close

- Cmd185 tests EventFlag(group0,bit13,flopCheck)==1; true target187. Cmd186 is gotoScript target204 when bit13 is clear.
- Cmd202 (section0x2014/file0x30A14), wire 04 04 00 00 0D 00, native 04 00 00 0D 00, clears group0 bit13.
- Cmd203 is the final randomGotoScript dispatcher. It is reached only after G9's five baseChain operations, interleaved mapWrite no-ops, and bit13 clear.

### G9 five directed links — every ArmyCarry mode is11

Every G9 baseChain command uses passability0 and mode11. Thus any matching active army on an old reciprocal edge takes ArmyVanish(armyIndex,11), not ArmyArrival; the positive vanish argument can reach the helper's splash branch. No matching active ARMY_DATA row means no Army record mutation. Reciprocal BASE_DATA link detach/add still follows the generic handler.

| Cmd | Section / file | Native bytes | New pair | Accepted overlay side |
|---:|---|---|---|---|
| 187 | 0x1F8D / 0x3098D | 0C 32 03 32 00 33 02 0B | BASE_DATA[50]/dir3 → BASE_DATA[51]/dir2 | Source50, mapKind3 horizontal |
| 190 | 0x1FA8 / 0x309A8 | 0C 03 03 03 00 04 02 0B | BASE_DATA[3]/dir3 → BASE_DATA[4]/dir2 | Source3, mapKind3 horizontal |
| 193 | 0x1FC3 / 0x309C3 | 0C 35 03 35 00 36 02 0B | BASE_DATA[53]/dir3 → BASE_DATA[54]/dir2 | Source53, mapKind3 horizontal |
| 196 | 0x1FDE / 0x309DE | 0C 22 00 22 00 18 01 0B | BASE_DATA[34]/dir0 → BASE_DATA[24]/dir1 | Target24, mapKind1 vertical |
| 199 | 0x1FF9 / 0x309F9 | 0C 0C 00 0C 00 02 01 0B | BASE_DATA[12]/dir0 → BASE_DATA[2]/dir1 | Target2, mapKind1 vertical |

For each pair S/dS → T/dT, new-link writes are BASE_DATA[T]+0x34+4*dT=S and BASE_DATA[S]+0x34+4*dS=T, plus0 to both associated +0x44 directional passability fields. The supported kind3/kind1 side requests a FreeMap ID23 overlay insertion using the selected base's +0x7C/+0x80 coordinates and removeExisting=false; duplicate keys are not appended. The opposite kind2/0 side is unsupported and has no vector effect.

- Interleaved mapWrite pairs: cmd188/189 (2,16)/(3,16), cmd191/192 (11,1)/(12,1), cmd194/195 (11,16)/(12,16), cmd197/198 (13,8)/(13,9), cmd200/201 (7,2)/(7,3). All ten ordinary mapWrite commands are no-ops on actual FreeMap ID23.
- G9 overlay distribution is three horizontal attempts (187,190,193) and two vertical (196,199).
- All five G9 ArmyCarry modes are11; this is the second complete mode11 group after G8.

### Command203 random selection among ten cleanup alternatives

- Exact command203 is at section0x201A/file0x30A1A. Wire bytes: 27 15 0A 00 CC 00 DA 00 E8 00 F6 01 04 01 12 01 20 01 2E 01 3C 01 4A. Native string: 27 0A 00 CC 00 DA 00 E8 00 F6 01 04 01 12 01 20 01 2E 01 3C 01 4A.
- Opcode0x27 (decimal39) reads bound10 and the signed-BE16 target table: [204,218,232,246,260,274,288,302,316,330].
- ARMv7 randomGotoScript uses Script-local RNG receiver0x108BC8 and operator at0x3EC68; ARMv6 uses receiver0x10ABC8 and operator0x3FF9C. Each call consumes one Script-local MT19937 output, shifts right4, then applies unsigned modulo10. This is modulo reduction, not rejection sampling; do not claim mathematically equal probabilities.
- The selected target is converted to target-1 in Script+0x10C; the common dispatcher increment resumes at the exact encoded block start. The random command is synchronous and does not add a wait state.
- Each target is one of the ten cleanup block starts already enumerated in the source matrix. It selects a cleanup alternative; no human-readable map-region or displayed-map label is established.

### Confirmed / inferred / open

Confirmed: G9 gate bit13 and false target204; five exact mode11 link records; reciprocal/passability write semantics; three horizontal and two vertical possible overlay insertions; mapWrite no-op pairs; group bit13 clear; exact random command bytes, bound, all ten target indices, Script-local RNG receivers and modulo-reduction algorithm.

Inferred only: G8/G9 are ArmyVanish-mode variants among ten conditional setup bundles, and command203 chooses one of ten cleanup blocks after G9 executes. No semantic names are assigned to those options.

Open: whether bit13 is set; whether any old links contain an active army and produce ArmyVanish/splash; live coordinates/duplicate overlay keys; actual random seed/state and selected cleanup target in a particular run; which cleanup block later executes.
## Section24 event0 commands204–343 — ten cleanup alternatives and terminal path (2026-12-19)

### Shared 14-command cleanup-block shape

Every block begins at its listed entry with one shared opcode0x29 advance, followed by five repetitions of:
1. opcode0x0C baseChainScript with a source BASE_DATA index/direction, target=-1, passability0 and mode11;
2. opcode0x19 mapFillScript with a numeric two-byte key pair.

After the five pairs, opcode0x04 flagScript sets one group0 bit (operation1); the next opcode0x03 expressionScript action6/operation0 writes immediate0 to Script+0x78[4]. The first nine alternatives then goto command343; the tenth falls through directly to command343, the explicit opcode0x2A ScriptFuncEnd.

### Ten branch targets and exact terminal commands

| Alternative | Entry target | Five cleanup baseChain commands | Five mapFill commands | Set group0 bit | Reset Script+0x78[4] | Exit |
|---:|---:|---|---|---:|---:|---|
| G0 | 204 | 205,207,209,211,213 | 206,208,210,212,214 | 0 at215 | 216 | goto343 at217 |
| G1 | 218 | 219,221,223,225,227 | 220,222,224,226,228 | 1 at229 | 230 | goto343 at231 |
| G2 | 232 | 233,235,237,239,241 | 234,236,238,240,242 | 2 at243 | 244 | goto343 at245 |
| G3 | 246 | 247,249,251,253,255 | 248,250,252,254,256 | 3 at257 | 258 | goto343 at259 |
| G4 | 260 | 261,263,265,267,269 | 262,264,266,268,270 | 4 at271 | 272 | goto343 at273 |
| G5 | 274 | 275,277,279,281,283 | 276,278,280,282,284 | 5 at285 | 286 | goto343 at287 |
| G6 | 288 | 289,291,293,295,297 | 290,292,294,296,298 | 6 at299 | 300 | goto343 at301 |
| G7 | 302 | 303,305,307,309,311 | 304,306,308,310,312 | 11 at313 | 314 | goto343 at315 |
| G8 | 316 | 317,319,321,323,325 | 318,320,322,324,326 | 12 at327 | 328 | goto343 at329 |
| G9 | 330 | 331,333,335,337,339 | 332,334,336,338,340 | 13 at341 | 342 | fall through to343 |

The cleanup chain operands, including all 50 source indices/directions, are in the full event0 numeric tuple inventory above. Each cleanup record uses target=-1, passability0 and mode11; each corresponding group uses exactly the five source/direction slots from its setup group.

### Native effects of the cleanup chain and mapFill commands

- baseChainScript target=-1 requests removal of the selected source neighbor slot. It clears the source BASE_DATA neighbor field at +0x34+4*sourceDirection and writes command byte+4 (zero) to its +0x44 passability-rule field. If GetChain finds a reciprocal link, ArmyCarry is called using mode11; a matching active army follows ArmyVanish(armyIndex,11), while no matching active row causes no army-record change. The reciprocal neighbor slot is cleared as part of the confirmed detach path.
- When the reciprocal reverse direction is1 or3, the ID23 mapReWrite overload can remove the corresponding keyed vertical/horizontal overlay with removeExisting=true. Reverse directions0/2 do not select either supported overlay vector. This removal depends on actual GetChain output, not merely the cleanup command's source-direction byte.
- All 50 interleaved mapFillScript commands are no-ops on actual FreeMap ID23 because the ordinary two-argument mapFill dispatcher has active branches only for map IDs20,29,35,39. Their numeric key pairs are preserved in the full tuple inventory, but no fill mutation occurs for ID23.
- Each flagScript terminal command uses group0, its listed bit, operation1; it therefore sets that bit after the selected cleanup group's five chain/mapFill pairs.
- Every selected alternative resets Script+0x78[4] to immediate0. This reset is the same action6/operation0 assignment proven for commands216 and342 earlier; it does not read or increment the previous slot value.

### Entry into cleanup and random/fallback distinction

- Cmd186 is gotoScript target204 when the final setup flag bit13 is not set. This path enters cleanup alternative G0 directly and bypasses cmd203 randomGotoScript.
- When bit13 is set, G9 executes, cmd202 clears bit13, then cmd203 performs one Script-local MT draw and chooses one of the ten target indices [204,218,232,246,260,274,288,302,316,330].
- The first nine targets terminate with gotoScript343. Target330 is the final alternative and its reset command342 is followed immediately by cmd343 ScriptFuncEnd.
- Each cleanup block sets its corresponding group0 bit after removing links, so the selected group bit is re-armed; this is a native bit mutation, not evidence by itself of a visible phase or map name.

### Confirmed / inferred / open

Confirmed: all ten target block starts, exact 14-command layout, each block's five cleanup baseChain and five mapFill command indices, group0 flag set index, action6 reset index and exit; all cleanup records' target=-1/passability0/mode11; conditional ArmyVanish and overlay-removal rules; mapFill no-op on ID23; cmd186 fallback to204 and cmd203 random target list.

Inferred only: cleanup alternatives correspond structurally to the ten setup groups and re-arm the selected group's bit after link removal. No authored purpose is assigned to these variants.

Open: which alternative is selected from a given Script-local MT state; whether the reciprocal links/armies/overlay keys exist at runtime; initial group0 bits and Script+0x78[4] value; whether a later event pass consumes the re-armed group bit.
### Independent all-100 BASE_DATA pair replay — setup/cleanup identity (2026-12-19)

The original event0 body was reparsed by wire-length cursor from the archive and all100 opcode0x0C records were split by target field:

- 50 setup records have target byte not equal to0xFF; 50 cleanup records have target byte0xFF.
- Each ten-command group pair (setup group G0..G9, cleanup block G0..G9) was compared in source order. All five `(source BASE_DATA index, source direction)` pairs match exactly between its setup and cleanup records for every one of the ten groups. There are zero mismatches.
- Every cleanup record also has passability0 and mode11. Therefore cleanup removes the same five directed source slots selected by the corresponding setup bundle, but uses the ArmyVanish path on any matching old active army.
- Setup mode distribution across all50: 39 records use signed mode-1; 11 use mode11 (the single G4 command90 plus all five G8 and all five G9 records). Cleanup mode distribution: 50/50 mode11.
- Independent source census: 100 baseChain,50 mapFill,100 mapWrite. All 250 original offsets/operands are represented in the existing full tuple inventory.
- Supported setup overlay attempts are exactly24 mapKind1/vertical and26 mapKind3/horizontal; exactly28 are from the source side and22 from the target side. This count follows the unique supported direction (one of source/target in {1,3}) for each of the50 setup tuples.

**Confirmed:** all50 setup source/direction tuples have an exact corresponding cleanup tuple in the same group; setup/cleanup counts and mode distributions above; full opcode census. This is a source-data invariant and does not assert that a random cleanup block necessarily matches the group most recently applied in a live run.
## Section24 event0 — first-execution state, fresh load versus suspend restore (2026-12-27)

This closes the previously open first-execution initialization question without re-decoding the section24 event0 body. The existing command/caller trace above remains the source for event behavior; this checkpoint adds only the previously open native construction, initialization and restore paths.

### Fresh Game/Script construction

- Scene::Game::Game() constructs the Script base at the Game subobject offset already recorded in the constructor audit: ARMv7 call PC 0x32480; ARMv6 call PC 0x33550.
- Script::Script() is ARMv7 0x710DC (492 bytes) and ARMv6 0x72908 (492 bytes). Its constructor body does not initialize the eight-word EventFlag array at Script+0x14..+0x30 or the twenty-word expression/substitution array at Script+0x78..+0xC4. These fields must not be assumed zero merely because a fresh Script object was constructed.
- Script::ScriptInit() is ARMv7 0x6D814 / ARMv6 0x6F00C. Its complete 72-byte body writes other Script fields and calls ShakeInit(); it does not write either of the two arrays above.
- Script::ScriptStackClear() clears the active/pending script stack and queue, not the EventFlag array or the expression array.

### Native fresh-map initialization

The normal load chain is GameStart(...) → Game::LoadMapData(true) → MapData::LoadMapData(bool) → Script::LoadMapEvent(...). The paired callers are:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| GameStart(bool) entry | 0x37F10 | 0x39064 |
| GameStart calls LoadMapData(true) | 0x37F34 | 0x39088 |
| MapData::LoadMapData(bool) calls Script::LoadMapEvent | 0x6D0F0 | 0x6E8B4 |
| Script::LoadMapEvent(...) entry | 0x74010 | 0x75854 |

Before the event descriptor loop, LoadMapEvent performs three explicit zero-fills:

1. [Script+0x14, Script+0x34): eight int32 words, the complete boost::array<int,8> EventFlag storage. The std::fill<int*,int> call is at ARMv7 0x74088, ARMv6 0x758CC; the fill value is zero.
2. [Script+0x34, Script+0x38): one separate int32 word, also zeroed (ARMv7 fill call 0x740B0; ARMv6 0x758F4). This word is outside the eight-word EventFlag array.
3. [Script+0x78, Script+0xC8): all twenty int32 expression/substitution slots, including slot4 at Script+0x88. The zero-fill call is ARMv7 0x740CC, ARMv6 0x75910.

Only after these fills does this function call ScriptStackClear (ARMv7 0x741D0, ARMv6 0x75A14) and ScriptInit (ARMv7 0x741E4, ARMv6 0x75A28), then parse and submit event descriptors. Thus, on a fresh normal map load, both the EventFlag storage and all twenty expression slots are confirmed zero before any section24 event is scheduled.

### Values that may change before the first turnEnd

The initial zero state is not a claim that the EventFlag word remains zero for the entire first turn:

- Section24 event1 sets group0 bit7; event2 sets bit9; event3 sets bit10; event4 sets bit8.
- Section24 event5 is reserved by the valid-base owner-change path. Its already documented body can set/clear group0 bits14–17 and21–24 depending on entry-state and base-count predicates. It can therefore change EventFlag group0 before the first turnEnd if its trigger/body runs.
- Section24 event6 has no flagScript operation. Event7 is the deferred type1 wait/message/wait sequence and has no flagScript or expressionScript operation.
- The eight-word EventFlag bank is accessed through EventFlag(int,int,int). The only direct call sites in the paired call-site catalogue are flagScript (ARMv7 0x70234, ARMv6 0x71A6C) and ConditionCheck (ARMv7 0x73580, ARMv6 0x74DC8). The latter invokes the check operation; mutations are made by flagScript's set/clear/xor operations.
- The twenty-word expression array is indexed by GetExpressionVariable/substituteScript readers and written by expressionScript. Its only direct caller is Script::ScriptFunc() (ARMv7 call PC 0x739A4; ARMv6 0x751E8). In the already decoded section24 event corpus, event0 is the only body with opcode3/expressionScript; event5's family0 predicate reads Game::getNeutralBaseCount(), not the Script substitution array. Therefore, on the fresh section24 path, slot4 remains zero until event0's own first opcode increments it. This conclusion is static and section-local; it does not claim a live gameplay capture.

### Suspend-load is a separate overwrite path

The native suspend path deliberately reinitializes the map first and restores the Script snapshot afterwards:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| suspendLoad() calls GameStart(true) | 0x38AE0 | 0x39CB0 |
| GameStart(true) calls LoadMapData(true) | 0x37F34 | 0x39088 |
| suspendLoad() calls Script::setSuspendSaveData(int*) | 0x3926C | 0x3A43C |
| Script::setSuspendSaveData(int*) entry | 0x70F34 | 0x72760 |

The existing 72-word Script suspend component stores the eight EventFlag words at +0x14..+0x30 and all twenty expression words at +0x78..+0xC4. The setter restores those same ranges; expression slot4 is local array word4 (snapshot word35), not recomputed from zero. Therefore a resume load replaces the fresh-map zeros with the saved values. Do not apply the fresh-load zero conclusion to suspend-resume.

### Result

- Confirmed — fresh map: EventFlag storage (eight words) and expression slots0–19 are zeroed by LoadMapEvent on both ARMv6 and ARMv7 before event descriptors are submitted.
- Confirmed — first event0 expression state: no other section24 event body writes the expression array; on a fresh section24 load, slot4 is zero when event0 first begins, then event0 command1 increments it. Suspend restore is the explicit exception.
- Confirmed — EventFlag group0 at load: its starting value is zero. Its value at the later first turnEnd is runtime-dependent because section24 events1–5 can change group0 under their native trigger and branch gates.
- Confirmed — suspend: both arrays are restored from the saved Script component after GameStart(true)/map loading; their restored values may be nonzero.
- Open: no live first-turn match capture is claimed. Exact branch outcomes and the group0 word at a particular first turnEnd depend on actual gameplay state and event scheduling.