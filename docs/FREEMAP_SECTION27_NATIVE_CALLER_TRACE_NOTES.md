# freemap.dat section27 — native caller and event1 command trace

Date: 2026-12-19

## Source identity and exact boundaries

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section27 / zero-based index26; file bounds [0x35A22,0x379F3); section size 0x1FD1; section SHA-256 e2fb9e3dff76b82cd79c5250522231ee5ace00a0a47a5351ac09169e5c8cbdea.
- Event1 descriptor: section offset 0x1BE1, file offset 0x37603; raw 30-byte descriptor:

  04 04 00 02 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00

- Type +1 =4; selector +18 =5; signed byte+19=4; appearance byte+6=0; nested count91.
- Event1 body: section interval [0x1C01,0x1EBA); file interval [0x37623,0x378DC); wire bytes697; native command-string bytes606; concatenated native string SHA-256 0e1876636e54cd25b1b83dc7e9223345b0b83e0af96fa80212ad71704e7d0112.
- Each wire record is marker + one-byte payload length + payload; native string is exactly marker + payload after removing the length byte. Chaining all91 wire lengths from 0x1C01 reaches 0x1EBA exactly.

## 1. Paired ARMv6/ARMv7 EventCheck and caller routing

### Shared dispatch and exact parameter mapping

| Routine | ARMv7 | ARMv6 |
|---|---:|---:|
| Scene::Game::EventCheck adapter | 0x14758 | 0x15200 |
| Script::EventCheck | 0x73DAC | 0x755F0 |
| Script::CheckExtraEvent | 0x6F86C | 0x7109C |
| Scene::Game::SetGameEnd | 0x15CA4 | 0x167B8 |
| Scene::Game::SetBaseUser(int,int,int) | 0x2CE2C | 0x2DDA4 |

The Game wrapper forwards all four EventCheck arguments unchanged to the embedded Script object at Game+4. Script::EventCheck searches from event index0 with GetTargetEvent(0,eventType,descriptorByte18); it then invokes CheckExtraEvent for event type4. Only when that predicate succeeds does it apply Game::hasWinner(); if no winner is present it calls ReserveScript(eventIndex). This reserves the event for later Script/EventCtrl processing; the nested body is not executed inline inside SetGameEnd or SetBaseUser.

Argument mapping:
- EventCheck argument1 becomes event type (+1 match).
- Argument2 becomes descriptor selector byte+18.
- Argument3 is the selector predicate value compared with descriptor byte+19 by CheckExtraEvent selectors4/5.
- Argument4 is forwarded on the stack as an auxiliary argument; it is not the state index for SetGameEnd. In SetGameEnd it is the GetSoldier(i) return, zero under the caller gate.

### Selector4 — SetGameEnd per-state caller

On both slices SetGameEnd scans state slots0..3. For each state i it reaches the calls only when:
1. Game+A7EC entry-state bit i is set;
2. Game+A810[i] is zero (isRuinState(i)==false);
3. GetSoldier(i)==0.

It then sets Game+A810[i] to1 (the same byte read by isRuinState(i)) before calling EventCheck(4,4,i,0) and EventCheck(4,7,i,0).

| State index | Selector4 call V7 | Selector4 call V6 | Selector7 call V7 | Selector7 call V6 |
|---:|---:|---:|---:|---:|
| 0 | 0x15D1C | 0x16830 | 0x15D34 | 0x16848 |
| 1 | 0x15DA0 | 0x168B4 | 0x15DB8 | 0x168CC |
| 2 | 0x15E28 | 0x1693C | 0x15E40 | 0x16954 |
| 3 | 0x15EB0 | 0x169C4 | 0x15EC8 | 0x169DC |

The paired assembly explicitly passes i in argument3 and the zero GetSoldier return in argument4. State0's first sequence reuses the return register because both values are0; the state1–3 sequences explicitly load i into argument3. This is why the exact generic tuple is (4,4,i,0) / (4,7,i,0), not (4,4,i,i) / (4,7,i,i).

In CheckExtraEvent selector4, the native path loads signed descriptor byte+19 and compares it with argument3. Section27 selector4 descriptors therefore route:
- event0, +19=0 -> state0;
- event2, +19=2 -> state2;
- event3, +19=3 -> state3;
- event4, +19=1 -> state1.

All four have appearance byte+6=0, so their IsEventAppear check succeeds unconditionally when examined.

### Selector5 — SetBaseUser owner-change caller

SetBaseUser first resolves the selected BASE_DATA row. On both architectures it:
1. rejects/branches away when BASE_DATA+0 (base type) is -1;
2. reads existing owner at BASE_DATA+4 and compares it with proposed newOwner;
3. only when oldOwner differs does it call EventCheck(4,5,newOwner,0);
4. later writes newOwner to BASE_DATA+4.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | 0x2CE2C | 0x2DDA4 |
| old/new owner compare | 0x2CF0C–0x2CF1C | 0x2DE84–0x2DE94 |
| EventCheck call | 0x2CF38 | 0x2DEB0 |
| BASE_DATA+4 new-owner store | 0x2D120 | 0x2E098 |

CheckExtraEvent selector5 reads only signed descriptor byte+19: value4 is an unconditional wildcard for this selector; otherwise it must equal EventCheck argument3 (newOwner); descriptor+20 is not read. Section27 event1 has selector5 and +19=4, so it is the wildcard owner-change event for a valid BASE_DATA record whose owner actually changes. EventCheck still requires hasWinner()==false before reservation.

### Selector7 — SetGameEnd anchor predicate

Section27 event5 has type4, selector7, descriptor+19=0. Selector7's native CheckExtraEvent branch ignores the external state index/auxiliary arguments and uses the signed descriptor+19 value as its anchor state.

Paired ARMv6/ARMv7 instructions require: (1) isEntryState(anchor) true; (2) isRuinState(anchor) false; (3) for every other entered state j=0..3, either IsUnion(anchor,j) is true or isRuinState(j) is true. For section27's anchor0 this means state0 must be entered and non-ruined; each other entered state must be in state0's union or already ruined.

The caller ordering adds an exact interaction: SetGameEnd sets the current state's Game+A810[i] ruin byte to1 before its selector7 EventCheck call. Consequently the selector7 check made by the state0 caller cannot pass, because anchor0 has just become ruined. Calls made after processing state1,2 or3 can only pass while anchor0 remains entered and non-ruined, and when all other entered states satisfy the union-or-ruin predicate. This is a static consequence of the caller/callee instructions, not a claim that a particular live playthrough reached the event.

## 2. Event1 / type4 / selector5 — 91-command body

### Complete original wire/native command table

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x1C01 | 0x37623 | 29 00 | 29 |
| 1 | 0x1C03 | 0x37625 | 25 0D 00 00 5A 01 00 00 04 00 00 00 00 00 0C | 25 00 00 5A 01 00 00 04 00 00 00 00 00 0C |
| 2 | 0x1C12 | 0x37634 | 29 00 | 29 |
| 3 | 0x1C14 | 0x37636 | 25 06 01 00 0D 00 07 80 | 25 01 00 0D 00 07 80 |
| 4 | 0x1C1C | 0x3763E | 25 06 01 00 0D 00 0E 80 | 25 01 00 0D 00 0E 80 |
| 5 | 0x1C24 | 0x37646 | 25 0D 00 00 07 01 00 01 04 00 00 00 00 00 17 | 25 00 00 07 01 00 01 04 00 00 00 00 00 17 |
| 6 | 0x1C33 | 0x37655 | 26 02 00 0D | 26 00 0D |
| 7 | 0x1C37 | 0x37659 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 8 | 0x1C40 | 0x37662 | 01 0C 3D A9 00 00 01 01 01 01 00 01 01 01 | 01 3D A9 00 00 01 01 01 01 00 01 01 01 |
| 9 | 0x1C4E | 0x37670 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 10 | 0x1C57 | 0x37679 | 04 04 00 00 0E 01 | 04 00 00 0E 01 |
| 11 | 0x1C5D | 0x3767F | 04 04 00 00 15 00 | 04 00 00 15 00 |
| 12 | 0x1C63 | 0x37685 | 26 02 00 59 | 26 00 59 |
| 13 | 0x1C67 | 0x37689 | 29 00 | 29 |
| 14 | 0x1C69 | 0x3768B | 25 06 01 00 18 00 08 80 | 25 01 00 18 00 08 80 |
| 15 | 0x1C71 | 0x37693 | 25 06 01 00 18 00 0F 80 | 25 01 00 18 00 0F 80 |
| 16 | 0x1C79 | 0x3769B | 25 0D 00 00 12 01 00 04 04 00 00 00 00 00 17 | 25 00 00 12 01 00 04 04 00 00 00 00 00 17 |
| 17 | 0x1C88 | 0x376AA | 26 02 00 18 | 26 00 18 |
| 18 | 0x1C8C | 0x376AE | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 19 | 0x1C95 | 0x376B7 | 01 0C 3D A9 00 03 01 01 01 01 00 01 01 01 | 01 3D A9 00 03 01 01 01 01 00 01 01 01 |
| 20 | 0x1CA3 | 0x376C5 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 21 | 0x1CAC | 0x376CE | 04 04 00 00 0F 01 | 04 00 00 0F 01 |
| 22 | 0x1CB2 | 0x376D4 | 04 04 00 00 16 00 | 04 00 00 16 00 |
| 23 | 0x1CB8 | 0x376DA | 26 02 00 59 | 26 00 59 |
| 24 | 0x1CBC | 0x376DE | 29 00 | 29 |
| 25 | 0x1CBE | 0x376E0 | 25 06 01 00 23 00 09 80 | 25 01 00 23 00 09 80 |
| 26 | 0x1CC6 | 0x376E8 | 25 06 01 00 23 00 10 80 | 25 01 00 23 00 10 80 |
| 27 | 0x1CCE | 0x376F0 | 25 0D 00 00 1D 01 00 03 04 00 00 00 00 00 17 | 25 00 00 1D 01 00 03 04 00 00 00 00 00 17 |
| 28 | 0x1CDD | 0x376FF | 26 02 00 23 | 26 00 23 |
| 29 | 0x1CE1 | 0x37703 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 30 | 0x1CEA | 0x3770C | 01 0C 3D A9 00 02 01 01 01 01 00 01 01 01 | 01 3D A9 00 02 01 01 01 01 00 01 01 01 |
| 31 | 0x1CF8 | 0x3771A | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 32 | 0x1D01 | 0x37723 | 04 04 00 00 10 01 | 04 00 00 10 01 |
| 33 | 0x1D07 | 0x37729 | 04 04 00 00 17 00 | 04 00 00 17 00 |
| 34 | 0x1D0D | 0x3772F | 26 02 00 59 | 26 00 59 |
| 35 | 0x1D11 | 0x37733 | 29 00 | 29 |
| 36 | 0x1D13 | 0x37735 | 25 06 01 00 2E 00 0A 80 | 25 01 00 2E 00 0A 80 |
| 37 | 0x1D1B | 0x3773D | 25 06 01 00 2E 00 11 80 | 25 01 00 2E 00 11 80 |
| 38 | 0x1D23 | 0x37745 | 25 0D 00 00 28 01 00 02 04 00 00 00 00 00 17 | 25 00 00 28 01 00 02 04 00 00 00 00 00 17 |
| 39 | 0x1D32 | 0x37754 | 26 02 00 2E | 26 00 2E |
| 40 | 0x1D36 | 0x37758 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 41 | 0x1D3F | 0x37761 | 01 0C 3D A9 00 01 01 01 01 01 00 01 01 01 | 01 3D A9 00 01 01 01 01 01 00 01 01 01 |
| 42 | 0x1D4D | 0x3776F | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 43 | 0x1D56 | 0x37778 | 04 04 00 00 11 01 | 04 00 00 11 01 |
| 44 | 0x1D5C | 0x3777E | 04 04 00 00 18 00 | 04 00 00 18 00 |
| 45 | 0x1D62 | 0x37784 | 26 02 00 59 | 26 00 59 |
| 46 | 0x1D66 | 0x37788 | 29 00 | 29 |
| 47 | 0x1D68 | 0x3778A | 25 06 01 00 39 00 07 80 | 25 01 00 39 00 07 80 |
| 48 | 0x1D70 | 0x37792 | 25 06 01 00 39 00 15 80 | 25 01 00 39 00 15 80 |
| 49 | 0x1D78 | 0x3779A | 25 0D 00 00 33 01 00 01 05 00 00 00 00 00 04 | 25 00 00 33 01 00 01 05 00 00 00 00 00 04 |
| 50 | 0x1D87 | 0x377A9 | 26 02 00 39 | 26 00 39 |
| 51 | 0x1D8B | 0x377AD | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 52 | 0x1D94 | 0x377B6 | 01 0C 4B A9 00 00 01 02 02 02 02 02 02 00 | 01 4B A9 00 00 01 02 02 02 02 02 02 00 |
| 53 | 0x1DA2 | 0x377C4 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 54 | 0x1DAB | 0x377CD | 04 04 00 00 0E 00 | 04 00 00 0E 00 |
| 55 | 0x1DB1 | 0x377D3 | 04 04 00 00 15 01 | 04 00 00 15 01 |
| 56 | 0x1DB7 | 0x377D9 | 26 02 00 59 | 26 00 59 |
| 57 | 0x1DBB | 0x377DD | 29 00 | 29 |
| 58 | 0x1DBD | 0x377DF | 25 06 01 00 44 00 08 80 | 25 01 00 44 00 08 80 |
| 59 | 0x1DC5 | 0x377E7 | 25 06 01 00 44 00 16 80 | 25 01 00 44 00 16 80 |
| 60 | 0x1DCD | 0x377EF | 25 0D 00 00 3E 01 00 04 05 00 00 00 00 00 04 | 25 00 00 3E 01 00 04 05 00 00 00 00 00 04 |
| 61 | 0x1DDC | 0x377FE | 26 02 00 44 | 26 00 44 |
| 62 | 0x1DE0 | 0x37802 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 63 | 0x1DE9 | 0x3780B | 01 0C 4B A9 00 03 01 02 02 02 02 02 02 00 | 01 4B A9 00 03 01 02 02 02 02 02 02 00 |
| 64 | 0x1DF7 | 0x37819 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 65 | 0x1E00 | 0x37822 | 04 04 00 00 0F 00 | 04 00 00 0F 00 |
| 66 | 0x1E06 | 0x37828 | 04 04 00 00 16 01 | 04 00 00 16 01 |
| 67 | 0x1E0C | 0x3782E | 26 02 00 59 | 26 00 59 |
| 68 | 0x1E10 | 0x37832 | 29 00 | 29 |
| 69 | 0x1E12 | 0x37834 | 25 06 01 00 4F 00 09 80 | 25 01 00 4F 00 09 80 |
| 70 | 0x1E1A | 0x3783C | 25 06 01 00 4F 00 17 80 | 25 01 00 4F 00 17 80 |
| 71 | 0x1E22 | 0x37844 | 25 0D 00 00 49 01 00 03 05 00 00 00 00 00 04 | 25 00 00 49 01 00 03 05 00 00 00 00 00 04 |
| 72 | 0x1E31 | 0x37853 | 26 02 00 4F | 26 00 4F |
| 73 | 0x1E35 | 0x37857 | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 74 | 0x1E3E | 0x37860 | 01 0C 4B A9 00 02 01 02 02 02 02 02 02 00 | 01 4B A9 00 02 01 02 02 02 02 02 02 00 |
| 75 | 0x1E4C | 0x3786E | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 76 | 0x1E55 | 0x37877 | 04 04 00 00 10 00 | 04 00 00 10 00 |
| 77 | 0x1E5B | 0x3787D | 04 04 00 00 17 01 | 04 00 00 17 01 |
| 78 | 0x1E61 | 0x37883 | 26 02 00 59 | 26 00 59 |
| 79 | 0x1E65 | 0x37887 | 29 00 | 29 |
| 80 | 0x1E67 | 0x37889 | 25 06 01 00 59 00 0A 80 | 25 01 00 59 00 0A 80 |
| 81 | 0x1E6F | 0x37891 | 25 06 01 00 59 00 18 80 | 25 01 00 59 00 18 80 |
| 82 | 0x1E77 | 0x37899 | 25 0D 00 00 54 01 00 02 05 00 00 00 00 00 04 | 25 00 00 54 01 00 02 05 00 00 00 00 00 04 |
| 83 | 0x1E86 | 0x378A8 | 26 02 00 59 | 26 00 59 |
| 84 | 0x1E8A | 0x378AC | 16 07 01 06 00 00 00 80 01 | 16 01 06 00 00 00 80 01 |
| 85 | 0x1E93 | 0x378B5 | 01 0C 4B A9 00 01 01 02 02 02 02 02 02 00 | 01 4B A9 00 01 01 02 02 02 02 02 02 00 |
| 86 | 0x1EA1 | 0x378C3 | 16 07 00 06 00 00 00 80 01 | 16 00 06 00 00 00 80 01 |
| 87 | 0x1EAA | 0x378CC | 04 04 00 00 10 00 | 04 00 00 10 00 |
| 88 | 0x1EB0 | 0x378D2 | 04 04 00 00 18 01 | 04 00 00 18 01 |
| 89 | 0x1EB6 | 0x378D8 | 29 00 | 29 |
| 90 | 0x1EB8 | 0x378DA | 2A 00 | 2A |

### Opcode census

| Opcode | Handler | Count |
|---:|---|---:|
| 1 | generalMessageScript | 8 |
| 4 | flagScript | 16 |
| 22 | toneScript | 16 |
| 37 | ifScript | 25 |
| 38 | gotoScript | 15 |
| 41 | shared command-cursor advance | 10 |
| 42 | ScriptFuncEnd | 1 |
| **Total** | | **91** |

### Confirmed branch graph

Global short-circuit: cmd1 is category0 ifScript; it resolves GetExpressionVariable(type1,arg0)=GetNeutralBaseCount(), compares against literal12 using operator4, and branches to cmd90 when true. ConditionCheck category0 evaluates B op A, so operator4 tests literal<=counter. The branch is true exactly when neutralBaseCount>=12. If neutralBaseCount<12, dispatch continues at cmd2.

High-count candidate scan, priority order state0,3,2,1. Each candidate checks two group0 EventFlag bits; if either is set, it branches to the next candidate. It then checks GetBaseCount(state)>=23; if false, the explicit goto skips to the next candidate. If true, it executes tone-in / dynamic generalMessage / tone-out / flag updates, then jumps to common cmd89.

| Candidate | Gate commands (bit checks) | Count command | Predicate and action target | Presentation/message command | Group0 writes |
|---|---|---|---|---|---|
| High A / state0 | cmd3 bit7, cmd4 bit14 -> skip13 | cmd5 | baseCount(0)>=23 -> cmd7; else cmd6->13 | cmd8, base61, state0 | set14; clear21 |
| High B / state3 | cmd14 bit8, cmd15 bit15 -> skip24 | cmd16 | baseCount(3)>=23 -> cmd18; else cmd17->24 | cmd19, base61, state3 | set15; clear22 |
| High C / state2 | cmd25 bit9, cmd26 bit16 -> skip35 | cmd27 | baseCount(2)>=23 -> cmd29; else cmd28->35 | cmd30, base61, state2 | set16; clear23 |
| High D / state1 | cmd36 bit10, cmd37 bit17 -> skip46 | cmd38 | baseCount(1)>=23 -> cmd40; else cmd39->46 | cmd41, base61, state1 | set17; clear24 |

Low-count candidate scan, same state priority0,3,2,1. Each candidate checks two group0 EventFlag bits; if either is set, it branches to the next candidate. It then checks GetBaseCount(state)<=4; if false, the explicit goto skips to the next candidate. If true, it executes the paired tone/message/flag update, then jumps to common cmd89.

| Candidate | Gate commands (bit checks) | Count command | Predicate and action target | Presentation/message command | Group0 writes |
|---|---|---|---|---|---|
| Low A / state0 | cmd47 bit7, cmd48 bit21 -> skip57 | cmd49 | baseCount(0)<=4 -> cmd51; else cmd50->57 | cmd52, base75, state0 | clear14; set21 |
| Low B / state3 | cmd58 bit8, cmd59 bit22 -> skip68 | cmd60 | baseCount(3)<=4 -> cmd62; else cmd61->68 | cmd63, base75, state3 | clear15; set22 |
| Low C / state2 | cmd69 bit9, cmd70 bit23 -> skip79 | cmd71 | baseCount(2)<=4 -> cmd73; else cmd72->79 | cmd74, base75, state2 | clear16; set23 |
| Low D / state1 | cmd80 bit10, cmd81 bit24 -> skip89 | cmd82 | baseCount(1)<=4 -> cmd84; else cmd83->89 | cmd85, base75, state1 | **clear16**; set24 |

The native ifScript condition categories in this91-command stream are only0 and1. There is no category5 isEntryState predicate anywhere in event1. This differs from section28/29's 99-command selector5 bodies, each of which has one entry-state gate per candidate and eight additional category-5 ifScript commands.

A successful candidate branches to common cmd89 (opcode41 shared advance), then cmd90 (opcode42 ScriptFuncEnd). Therefore later candidates are not evaluated after a successful presentation block. If no high or low candidate passes its flags/count threshold, the flow also reaches cmd89/cmd90. Counts5..22 pass neither the >=23 nor <=4 count predicate for a given state.

### Tone, dynamic general-message, and flag handlers

- The16 opcode22 commands form eight tone-in/out pairs. Each uses duration6 ToneFunc update passes, RGB=(0,0,0), maximum alpha128 and wait flag1. Direction1 fades in; direction0 fades out and disables the tone overlay at completion. No wall-clock or rendered-frame conversion is made.
- The eight opcode1 commands are cmd8,19,30,41 (high pass, base byte61) and cmd52,63,74,85 (low pass, base byte75). Selected STATE_DATA indexes are0,3,2,1 in each pass.
- generalMessageScript reads generalId dynamically from selected STATE_DATA+0x14 and submits addEventText(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId]). The generalOffset table is [0,5,10,15,24,29,34,20,21,22,23,22]. Runtime general IDs/localized text remain Open.
- All opcode4 flag commands use group0 (Script+0x14); none uses group2's SaveData::Skip persistence tail.

### Exact source asymmetry

Low D / state1 command87 clears group0 bit16, whereas the corresponding High D block sets bit17 and clears bit24. The preceding low candidates clear their matching high-result bits14,15,16; Low D instead repeats bit16 rather than clearing17. Preserve this original byte value; do not normalize it to a pattern.


## 3. Five short type4 event bodies — exact source bytes and effects

All five short event streams were replayed from the original section27 bytes. Wire records are marker + one-byte payload length + payload; native strings are marker + payload. File offsets use section base `0x35A22`. Each event's chained wire lengths end at the next descriptor/body boundary.

### Complete wire/native table

| Event | Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---:|---|---|
| 0 | 0 | 0x1BAD | 0x375CF | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 0 | 1 | 0x1BB6 | 0x375D8 | 01 0C 1A 1F 01 00 01 02 02 03 02 02 02 02 | 01 1A 1F 01 00 01 02 02 03 02 02 02 02 |
| 0 | 2 | 0x1BC4 | 0x375E6 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 0 | 3 | 0x1BCD | 0x375EF | 04 04 00 00 07 01 | 04 00 00 07 01 |
| 0 | 4 | 0x1BD3 | 0x375F5 | 1C 01 0A | 1C 0A |
| 0 | 5 | 0x1BD6 | 0x375F8 | 00 06 01 5B 02 00 01 00 | 00 01 5B 02 00 01 00 |
| 0 | 6 | 0x1BDE | 0x37600 | 28 01 01 | 28 01 |
| 2 | 0 | 0x1EDA | 0x378FC | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 2 | 1 | 0x1EE3 | 0x37905 | 01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02 | 01 1A 1F 01 02 01 02 02 03 02 02 02 02 |
| 2 | 2 | 0x1EF1 | 0x37913 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 2 | 3 | 0x1EFA | 0x3791C | 04 04 00 00 09 01 | 04 00 00 09 01 |
| 2 | 4 | 0x1F00 | 0x37922 | 2A 00 | 2A |
| 3 | 0 | 0x1F22 | 0x37944 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 3 | 1 | 0x1F2B | 0x3794D | 01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02 | 01 1A 1F 01 03 01 02 02 03 02 02 02 02 |
| 3 | 2 | 0x1F39 | 0x3795B | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 3 | 0x1F42 | 0x37964 | 04 04 00 00 08 01 | 04 00 00 08 01 |
| 3 | 4 | 0x1F48 | 0x3796A | 2A 00 | 2A |
| 4 | 0 | 0x1F6A | 0x3798C | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 4 | 1 | 0x1F73 | 0x37995 | 01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02 | 01 1A 1F 01 01 01 02 02 03 02 02 02 02 |
| 4 | 2 | 0x1F81 | 0x379A3 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 4 | 3 | 0x1F8A | 0x379AC | 04 04 00 00 0A 01 | 04 00 00 0A 01 |
| 4 | 4 | 0x1F90 | 0x379B2 | 2A 00 | 2A |
| 5 | 0 | 0x1FB2 | 0x379D4 | 1C 01 0A | 1C 0A |
| 5 | 1 | 0x1FB5 | 0x379D7 | 00 06 00 5B 02 00 01 00 | 00 00 5B 02 00 01 00 |
| 5 | 2 | 0x1FBD | 0x379DF | 1C 01 0A | 1C 0A |
| 5 | 3 | 0x1FC0 | 0x379E2 | 01 0C 0B A9 00 00 01 00 00 01 00 01 01 01 | 01 0B A9 00 00 01 00 00 01 00 01 01 01 |
| 5 | 4 | 0x1FCE | 0x379F0 | 28 01 00 | 28 00 |

### Event0 — selector4 / state0 / seven commands

- cmd0 opcode22 toneScript: direction1, duration8 ToneFunc update calls, RGB=(0,0,0), max alpha128, wait flag1. It starts fade-in and waits in Script state22.
- cmd1 opcode1 generalMessageScript: selected STATE_DATA index is command byte+4 = 0; base field is byte+1 = 26; first EventData argument is byte+3 = 1. The native handler obtains runtime generalId from STATE_DATA[0]+0x14 and submits the dynamic tuple `(1,26+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`. generalId and resolved localized output remain Open.
- cmd2 opcode22: direction0 fade-out, duration8 ToneFunc calls, RGB=(0,0,0), max alpha128, wait flag1. ToneFunc clears the overlay at completion and releases state22.
- cmd3 opcode4 flagScript: group0 bit7 operation1/set.
- cmd4 opcode28 wait value10: stores20 Script/EventCtrl wait-update passes.
- cmd5 opcode0 messageScript: exact EventData tuple `(2,1,0,0)`.
- cmd6 opcode40 gameEndScript: stores signed result selector1 in Game+`0xA850` and calls ScriptStackClear. This is the native result value, not a decoded result label.

### Events2, 3 and4 — selector4 / states2, 3 and1 / five commands each

Each has the same five-operation shape:
1. opcode22 fade-in, duration8, black RGB, alpha128, wait flag1;
2. opcode1 dynamic general message using base byte26 and selected STATE_DATA index;
3. opcode22 fade-out with the same duration/colour/alpha/wait;
4. opcode4 EventFlag group0 set;
5. opcode42 ScriptFuncEnd.

Exact differences:

| Event | Selector4 state (+19) | generalMessage STATE_DATA | Group0 bit set | Terminal |
|---:|---:|---:|---:|---|
| 2 | 2 | 2 | 9 | ScriptFuncEnd |
| 3 | 3 | 3 | 8 | ScriptFuncEnd |
| 4 | 1 | 1 | 10 | ScriptFuncEnd |

The generalMessage second/third/fourth arguments are dynamic from that selected state's `+0x14` generalId: `(1,26+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`. These scripts do not write the Game winner/result field; they finish the active event and allow ScriptFuncEnd's normal queued-script promotion.

### Event5 — selector7 / anchor state0 / five commands

- cmd0 opcode28 wait value10 =20 Script/EventCtrl update passes.
- cmd1 opcode0 messageScript submits EventData tuple `(2,0,0,0)`.
- cmd2 opcode28 wait value10 =20 update passes.
- cmd3 opcode1 generalMessageScript selects STATE_DATA[0], base byte11 and first EventData argument0. It submits `(0,11+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`; runtime generalId and localized output remain Open.
- cmd4 opcode28 wait value0: it still enters wait state28, but stores a countdown of0. On the next eligible `Script::wait()` call the value is decremented to -1 and state28 is cleared; ordinary ScriptFunc command-limit handling then ends the event because the cursor has reached the five-command limit. There is no explicit opcode42 in this stream and this is not a gameEndScript result write.

### Caller/order and evidence boundary

- Events0,2,3,4 are selector4 records submitted by SetGameEnd per-state caller with exact `EventCheck(4,4,state,0)` tuples.
- Event5 is the selector7 anchor0 record. The CheckExtraEvent predicate and its SetGameEnd caller interaction are in §1 above. The state0 SetGameEnd call has already set Game+A810[0]=1 before EventCheck, so that particular selector7 candidate cannot satisfy anchor0 non-ruined; selector7 reservation is only potentially available on a later state1–3 call where anchor0 still qualifies.
- The raw descriptor index order is not event execution order. EventCheck's GetTargetEvent chooses the first matching record for a particular type/selector/predicate; only an actually passing caller reserves it. No descriptor list is asserted to be executed as a linear sequence.
- No live gameplay, actual runtime branch, current group0 flags, base counts, generalIds, audio audibility, rendered text or authored flag labels are claimed.
- Source byte totals for these five event streams: 27 command records, 203 wire bytes and 176 native command bytes. Event-specific SHA values and bounds remain in `FREEMAP_SECTION27_STRUCTURAL_NOTES.md`.

## 4. Confirmed / inferred / open boundary

**Confirmed:** all six type4 descriptors pass unconditional IsEventAppear (+6=0); selector4 events0/2/3/4 map to SetGameEnd state0/2/3/1 with tuples (4,4,state,0); selector5 event1 is the SetBaseUser owner-change wildcard4 record; selector7 event5 uses anchor0; event1 all91 wire/native records, offsets, lengths, native SHA, opcode census, branch graph and numeric thresholds/flags. Event1 contains no isEntryState/category5 conditions.

**Open:** actual runtime base counts, neutral count, entry/ruin flags, group0 flag values and selected branch; runtime generalId values and localized/dialogue text; rendered timing and whether any event was seen in a playthrough; player-facing meaning of group0 flag bits7–24.

## 5. Next bounded native task

Audit original freemap.dat section coverage against completed native event traces. Select one next structurally terminating section without an existing caller/body trace, then trace its type4 callers before decoding payloads. Do not assign a Map ID by section index alone.