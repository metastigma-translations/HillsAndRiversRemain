# freemap.dat section25 — native caller trace

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section25 / zero-based index24; file bounds [0x31355,0x33776); section SHA-256 a7781a9ca0f6767aca56699ae5e6799718d9bfde851be4a3143539554a8dadb7.
- The 17-descriptor structural inventory and per-event body bounds/hashes are in FREEMAP_SECTION25_STRUCTURAL_NOTES.md.
- No displayed Map ID is assigned from the section index.

## 1. Confirmed paired ARMv6/ARMv7 caller matrix

| Section25 event | Type | Selector | Signed descriptor +19 | Caller route | Exact native condition |
|---:|---:|---:|---:|---|---|
| 0 | 4 | 4 | 0 | Scene::Game::SetGameEnd state0 | entry bit0 set, A810[0]==0, GetSoldier(0)==0 |
| 1 | 4 | 4 | 2 | Scene::Game::SetGameEnd state2 | entry bit2 set, A810[2]==0, GetSoldier(2)==0 |
| 2 | 4 | 4 | 1 | Scene::Game::SetGameEnd state1 | entry bit1 set, A810[1]==0, GetSoldier(1)==0 |
| 3 | 4 | 4 | 3 | Scene::Game::SetGameEnd state3 | entry bit3 set, A810[3]==0, GetSoldier(3)==0 |
| 4 | 4 | 5 | 4 | Scene::Game::SetBaseUser | selected BASE_DATA valid and oldOwner != newOwner; selector5 +19=4 wildcard |

All five caller-targeted records have descriptor appearance byte +6=0. IsEventAppear therefore takes its immediate-success branch if the relevant EventCheck scans the descriptor.

### Selector4 — SetGameEnd

Both ARM slices scan the four state entries in index order0,1,2,3. Per state i:
1. Test Game+0xA7EC entry bit i.
2. Test Game+0xA810[i] ruin byte; skip if nonzero.
3. Call GetSoldier(i); skip if nonzero.
4. Set Game+0xA810[i]=1.
5. Call EventCheck(4,4,i,0), then EventCheck(4,7,i,0).

The fourth EventCheck argument is not another copy of i. It is the GetSoldier(i) return retained in r6; the branch gate has already established that it equals zero. Selector4 compares signed descriptor byte +19 to argument3, the state index.

Paired selector4 call sites (ARMv7 / ARMv6):
- state0: 0x15D1C / 0x16830;
- state1: 0x15DA0 / 0x168B4;
- state2: 0x15E28 / 0x1693C;
- state3: 0x15EB0 / 0x169C4.

Section25's descriptor order is state0, state2, state1, state3; this is descriptor storage order only. It does not impose event execution order because SetGameEnd's per-state calls search by selector and descriptor+19 equality.

### Selector5 — SetBaseUser

Both executable slices enter the three-coordinate implementation:
- ARMv7 SetBaseUser(int,int,int): 0x2CE2C;
- ARMv6: 0x2DDA4.

They resolve the selected BASE_DATA row, read base_type_index and reject/branch away when it is -1. They read owner_state_index at BASE_DATA+0x04, compare it with the requested newOwner, and invoke EventCheck only when the values differ:
- ARMv7 compare 0x2CF0C–0x2CF1C; EventCheck 0x2CF38; owner store 0x2D120.
- ARMv6 compare 0x2DE84–0x2DE94; EventCheck 0x2DEB0; owner store 0x2E098.

The exact arguments at both call sites are EventCheck(4,5,newOwner,0). For selector5, CheckExtraEvent reads signed descriptor byte +19; value4 is an unconditional wildcard. Descriptor +20 is not read. Therefore section25 event4 matches any newOwner value, but only on a valid BASE_DATA record whose owner actually changes. EventCheck's normal hasWinner() gate still applies before reservation.

### Event-directory positions and event4 descriptor

Section25 event4:
- descriptor section offset 0x1E7B; absolute file offset 0x331D0;
- raw descriptor (30 bytes):
  04 04 00 02 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00
- type byte +1=4; selector byte +18=5; signed +19=4; +20=0; appearance +6=0; nested command count91.
- native body [0x1E9B,0x2154), absolute file interval [0x331F0,0x334A9), 697 wire bytes,606 native bytes; concatenated native SHA-256 b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc.

## 2. Source comparison against section27 event1

The two streams each have91 native command strings. Direct comparison of the original freemap.dat bytes shows82 byte-identical records and exactly nine different command strings:

| Command index | Section25 native string | Section27 native string | Changed semantic field |
|---:|---|---|---|
| 1 | 25 00 00 5A 01 00 00 04 00 00 00 00 0B | 25 00 00 5A 01 00 00 04 00 00 00 00 0C | global neutral-base threshold 11 vs12 |
| 5 | 25 00 00 07 01 00 01 04 00 00 00 00 15 | 25 00 00 07 01 00 01 04 00 00 00 00 17 | state0 high threshold21 vs23 |
| 16 | 25 00 00 12 01 00 04 04 00 00 00 00 15 | 25 00 00 12 01 00 04 04 00 00 00 00 17 | state3 high threshold21 vs23 |
| 27 | 25 00 00 1D 01 00 03 04 00 00 00 00 15 | 25 00 00 1D 01 00 03 04 00 00 00 00 17 | state2 high threshold21 vs23 |
| 38 | 25 00 00 28 01 00 02 04 00 00 00 00 15 | 25 00 00 28 01 00 02 04 00 00 00 00 17 | state1 high threshold21 vs23 |
| 49 | 25 00 00 33 01 00 01 05 00 00 00 00 03 | 25 00 00 33 01 00 01 05 00 00 00 00 04 | state0 low threshold3 vs4 |
| 60 | 25 00 00 3E 01 00 04 05 00 00 00 00 03 | 25 00 00 3E 01 00 04 05 00 00 00 00 04 | state3 low threshold3 vs4 |
| 71 | 25 00 00 49 01 00 03 05 00 00 00 00 03 | 25 00 00 49 01 00 03 05 00 00 00 00 04 | state2 low threshold3 vs4 |
| 82 | 25 00 00 54 01 00 02 05 00 00 00 00 03 | 25 00 00 54 01 00 02 05 00 00 00 00 04 | state1 low threshold3 vs4 |

The common structure is a lead only: the native branch graph and state/flag predicates must be decoded from the section25 operands and the paired condition/ifScript handlers before the event semantics are considered complete.


## 4. Event4 — complete 91-command type4/selector5 source trace

### Full original wire/native command table

- Descriptor: section offset `0x1E7B` / absolute file offset `0x331D0`; type4, selector5, signed +19=4 wildcard, +20=0, appearance +6=0.
- Body: section `[0x1E9B,0x2154)`; file `[0x331F0,0x334A9)`; 91 records,697 wire bytes,606 native command-string bytes.
- Native concatenation SHA-256: `b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc`.
- Wire rows below are reconstructed as marker + signed-length byte + payload from the native string bytes. Every length field agrees with the record size; all absolute offsets are section base `0x31355` + section-relative cursor.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x1E9B` | `0x331F0` | `29 00` | `29` |
| 1 | `0x1E9D` | `0x331F2` | `25 0D 00 00 5A 01 00 00 04 00 00 00 00 00 0B` | `25 00 00 5A 01 00 00 04 00 00 00 00 00 0B` |
| 2 | `0x1EAC` | `0x33201` | `29 00` | `29` |
| 3 | `0x1EAE` | `0x33203` | `25 06 01 00 0D 00 07 80` | `25 01 00 0D 00 07 80` |
| 4 | `0x1EB6` | `0x3320B` | `25 06 01 00 0D 00 0E 80` | `25 01 00 0D 00 0E 80` |
| 5 | `0x1EBE` | `0x33213` | `25 0D 00 00 07 01 00 01 04 00 00 00 00 00 15` | `25 00 00 07 01 00 01 04 00 00 00 00 00 15` |
| 6 | `0x1ECD` | `0x33222` | `26 02 00 0D` | `26 00 0D` |
| 7 | `0x1ED1` | `0x33226` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 8 | `0x1EDA` | `0x3322F` | `01 0C 3D A9 00 00 01 01 01 01 00 01 01 01` | `01 3D A9 00 00 01 01 01 01 00 01 01 01` |
| 9 | `0x1EE8` | `0x3323D` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 10 | `0x1EF1` | `0x33246` | `04 04 00 00 0E 01` | `04 00 00 0E 01` |
| 11 | `0x1EF7` | `0x3324C` | `04 04 00 00 15 00` | `04 00 00 15 00` |
| 12 | `0x1EFD` | `0x33252` | `26 02 00 59` | `26 00 59` |
| 13 | `0x1F01` | `0x33256` | `29 00` | `29` |
| 14 | `0x1F03` | `0x33258` | `25 06 01 00 18 00 08 80` | `25 01 00 18 00 08 80` |
| 15 | `0x1F0B` | `0x33260` | `25 06 01 00 18 00 0F 80` | `25 01 00 18 00 0F 80` |
| 16 | `0x1F13` | `0x33268` | `25 0D 00 00 12 01 00 04 04 00 00 00 00 00 15` | `25 00 00 12 01 00 04 04 00 00 00 00 00 15` |
| 17 | `0x1F22` | `0x33277` | `26 02 00 18` | `26 00 18` |
| 18 | `0x1F26` | `0x3327B` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 19 | `0x1F2F` | `0x33284` | `01 0C 3D A9 00 03 01 01 01 01 00 01 01 01` | `01 3D A9 00 03 01 01 01 01 00 01 01 01` |
| 20 | `0x1F3D` | `0x33292` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 21 | `0x1F46` | `0x3329B` | `04 04 00 00 0F 01` | `04 00 00 0F 01` |
| 22 | `0x1F4C` | `0x332A1` | `04 04 00 00 16 00` | `04 00 00 16 00` |
| 23 | `0x1F52` | `0x332A7` | `26 02 00 59` | `26 00 59` |
| 24 | `0x1F56` | `0x332AB` | `29 00` | `29` |
| 25 | `0x1F58` | `0x332AD` | `25 06 01 00 23 00 09 80` | `25 01 00 23 00 09 80` |
| 26 | `0x1F60` | `0x332B5` | `25 06 01 00 23 00 10 80` | `25 01 00 23 00 10 80` |
| 27 | `0x1F68` | `0x332BD` | `25 0D 00 00 1D 01 00 03 04 00 00 00 00 00 15` | `25 00 00 1D 01 00 03 04 00 00 00 00 00 15` |
| 28 | `0x1F77` | `0x332CC` | `26 02 00 23` | `26 00 23` |
| 29 | `0x1F7B` | `0x332D0` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 30 | `0x1F84` | `0x332D9` | `01 0C 3D A9 00 02 01 01 01 01 00 01 01 01` | `01 3D A9 00 02 01 01 01 01 00 01 01 01` |
| 31 | `0x1F92` | `0x332E7` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 32 | `0x1F9B` | `0x332F0` | `04 04 00 00 10 01` | `04 00 00 10 01` |
| 33 | `0x1FA1` | `0x332F6` | `04 04 00 00 17 00` | `04 00 00 17 00` |
| 34 | `0x1FA7` | `0x332FC` | `26 02 00 59` | `26 00 59` |
| 35 | `0x1FAB` | `0x33300` | `29 00` | `29` |
| 36 | `0x1FAD` | `0x33302` | `25 06 01 00 2E 00 0A 80` | `25 01 00 2E 00 0A 80` |
| 37 | `0x1FB5` | `0x3330A` | `25 06 01 00 2E 00 11 80` | `25 01 00 2E 00 11 80` |
| 38 | `0x1FBD` | `0x33312` | `25 0D 00 00 28 01 00 02 04 00 00 00 00 00 15` | `25 00 00 28 01 00 02 04 00 00 00 00 00 15` |
| 39 | `0x1FCC` | `0x33321` | `26 02 00 2E` | `26 00 2E` |
| 40 | `0x1FD0` | `0x33325` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 41 | `0x1FD9` | `0x3332E` | `01 0C 3D A9 00 01 01 01 01 01 00 01 01 01` | `01 3D A9 00 01 01 01 01 01 00 01 01 01` |
| 42 | `0x1FE7` | `0x3333C` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 43 | `0x1FF0` | `0x33345` | `04 04 00 00 11 01` | `04 00 00 11 01` |
| 44 | `0x1FF6` | `0x3334B` | `04 04 00 00 18 00` | `04 00 00 18 00` |
| 45 | `0x1FFC` | `0x33351` | `26 02 00 59` | `26 00 59` |
| 46 | `0x2000` | `0x33355` | `29 00` | `29` |
| 47 | `0x2002` | `0x33357` | `25 06 01 00 39 00 07 80` | `25 01 00 39 00 07 80` |
| 48 | `0x200A` | `0x3335F` | `25 06 01 00 39 00 15 80` | `25 01 00 39 00 15 80` |
| 49 | `0x2012` | `0x33367` | `25 0D 00 00 33 01 00 01 05 00 00 00 00 00 03` | `25 00 00 33 01 00 01 05 00 00 00 00 00 03` |
| 50 | `0x2021` | `0x33376` | `26 02 00 39` | `26 00 39` |
| 51 | `0x2025` | `0x3337A` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 52 | `0x202E` | `0x33383` | `01 0C 4B A9 00 00 01 02 02 02 02 02 02 00` | `01 4B A9 00 00 01 02 02 02 02 02 02 00` |
| 53 | `0x203C` | `0x33391` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 54 | `0x2045` | `0x3339A` | `04 04 00 00 0E 00` | `04 00 00 0E 00` |
| 55 | `0x204B` | `0x333A0` | `04 04 00 00 15 01` | `04 00 00 15 01` |
| 56 | `0x2051` | `0x333A6` | `26 02 00 59` | `26 00 59` |
| 57 | `0x2055` | `0x333AA` | `29 00` | `29` |
| 58 | `0x2057` | `0x333AC` | `25 06 01 00 44 00 08 80` | `25 01 00 44 00 08 80` |
| 59 | `0x205F` | `0x333B4` | `25 06 01 00 44 00 16 80` | `25 01 00 44 00 16 80` |
| 60 | `0x2067` | `0x333BC` | `25 0D 00 00 3E 01 00 04 05 00 00 00 00 00 03` | `25 00 00 3E 01 00 04 05 00 00 00 00 00 03` |
| 61 | `0x2076` | `0x333CB` | `26 02 00 44` | `26 00 44` |
| 62 | `0x207A` | `0x333CF` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 63 | `0x2083` | `0x333D8` | `01 0C 4B A9 00 03 01 02 02 02 02 02 02 00` | `01 4B A9 00 03 01 02 02 02 02 02 02 00` |
| 64 | `0x2091` | `0x333E6` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 65 | `0x209A` | `0x333EF` | `04 04 00 00 0F 00` | `04 00 00 0F 00` |
| 66 | `0x20A0` | `0x333F5` | `04 04 00 00 16 01` | `04 00 00 16 01` |
| 67 | `0x20A6` | `0x333FB` | `26 02 00 59` | `26 00 59` |
| 68 | `0x20AA` | `0x333FF` | `29 00` | `29` |
| 69 | `0x20AC` | `0x33401` | `25 06 01 00 4F 00 09 80` | `25 01 00 4F 00 09 80` |
| 70 | `0x20B4` | `0x33409` | `25 06 01 00 4F 00 17 80` | `25 01 00 4F 00 17 80` |
| 71 | `0x20BC` | `0x33411` | `25 0D 00 00 49 01 00 03 05 00 00 00 00 00 03` | `25 00 00 49 01 00 03 05 00 00 00 00 00 03` |
| 72 | `0x20CB` | `0x33420` | `26 02 00 4F` | `26 00 4F` |
| 73 | `0x20CF` | `0x33424` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 74 | `0x20D8` | `0x3342D` | `01 0C 4B A9 00 02 01 02 02 02 02 02 02 00` | `01 4B A9 00 02 01 02 02 02 02 02 02 00` |
| 75 | `0x20E6` | `0x3343B` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 76 | `0x20EF` | `0x33444` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 77 | `0x20F5` | `0x3344A` | `04 04 00 00 17 01` | `04 00 00 17 01` |
| 78 | `0x20FB` | `0x33450` | `26 02 00 59` | `26 00 59` |
| 79 | `0x20FF` | `0x33454` | `29 00` | `29` |
| 80 | `0x2101` | `0x33456` | `25 06 01 00 59 00 0A 80` | `25 01 00 59 00 0A 80` |
| 81 | `0x2109` | `0x3345E` | `25 06 01 00 59 00 18 80` | `25 01 00 59 00 18 80` |
| 82 | `0x2111` | `0x33466` | `25 0D 00 00 54 01 00 02 05 00 00 00 00 00 03` | `25 00 00 54 01 00 02 05 00 00 00 00 00 03` |
| 83 | `0x2120` | `0x33475` | `26 02 00 59` | `26 00 59` |
| 84 | `0x2124` | `0x33479` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 85 | `0x212D` | `0x33482` | `01 0C 4B A9 00 01 01 02 02 02 02 02 02 00` | `01 4B A9 00 01 01 02 02 02 02 02 02 00` |
| 86 | `0x213B` | `0x33490` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 87 | `0x2144` | `0x33499` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 88 | `0x214A` | `0x3349F` | `04 04 00 00 18 01` | `04 00 00 18 01` |
| 89 | `0x2150` | `0x334A5` | `29 00` | `29` |
| 90 | `0x2152` | `0x334A7` | `2A 00` | `2A` |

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

### Confirmed branch graph and source thresholds

The shared ConditionCheck category0 comparator evaluates B op A: operator4 is true when the literal second operand is <= the first resolved counter; operator5 is true when the literal second operand is >= the first resolved counter. For these source rows, the variable is the relevant neutral/base count and the literal is the final command byte.

- Command1: category0, operator4, neutral-base count, literal11; true iff GetNeutralBaseCount() >= 11; true target90 (ScriptFuncEnd), so the body short-circuits when the count is at least11.
- High-count commands5,16,27,38: category0/operator4, state counters in order0,3,2,1; each literal21. Predicates are GetBaseCount(state) >= 21.
- Low-count commands49,60,71,82: category0/operator5, state counters in order0,3,2,1; each literal3. Predicates are GetBaseCount(state) <= 3.

**High-count candidate priority order 0,3,2,1.** Each candidate first performs two category1 group0 flag checks. The command operands specify expected flag value1, so a set bit makes ifScript branch to the skip target. The candidate reaches its count test only when both bits are clear.

| Candidate | Gate commands / bits | Skip target | Count command | Predicate / true target | False goto | Action window |
|---|---|---:|---:|---|---|---:|
| High A / state0 | cmd3 bit7; cmd4 bit14 | 13 | cmd5 | baseCount(0)>=21 →7 | cmd6→13 | 7–12 |
| High B / state3 | cmd14 bit8; cmd15 bit15 | 24 | cmd16 | baseCount(3)>=21 →18 | cmd17→24 | 18–23 |
| High C / state2 | cmd25 bit9; cmd26 bit16 | 35 | cmd27 | baseCount(2)>=21 →29 | cmd28→35 | 29–34 |
| High D / state1 | cmd36 bit10; cmd37 bit17 | 46 | cmd38 | baseCount(1)>=21 →40 | cmd39→46 | 40–45 |

**Low-count candidate priority order 0,3,2,1.** Each candidate uses its corresponding low-result pair. A set gate bit branches past that candidate. If both gates are clear, its state count is tested against3.

| Candidate | Gate commands / bits | Skip target | Count command | Predicate / true target | False goto | Action window |
|---|---|---:|---:|---|---|---:|
| Low A / state0 | cmd47 bit7; cmd48 bit21 | 57 | cmd49 | baseCount(0)<=3 →51 | cmd50→57 | 51–56 |
| Low B / state3 | cmd58 bit8; cmd59 bit22 | 68 | cmd60 | baseCount(3)<=3 →62 | cmd61→68 | 62–67 |
| Low C / state2 | cmd69 bit9; cmd70 bit23 | 79 | cmd71 | baseCount(2)<=3 →73 | cmd72→79 | 73–78 |
| Low D / state1 | cmd80 bit10; cmd81 bit24 | 89 | cmd82 | baseCount(1)<=3 →84 | cmd83→89 | 84–88 |

Branch targets are encoded in inclusive command-index form. Opcode37 stores target-1 into Script+0x10C; the common dispatcher subsequently increments the cursor. The true branch therefore resumes at the raw target shown above. Opcode38 stores its raw target-1 then relies on the same common increment.

The source-specific goto commands are:
- skip/count-failure: cmd6→13, cmd17→24, cmd28→35, cmd39→46, cmd50→57, cmd61→68, cmd72→79, cmd83→89;
- successful action exit: cmd12→89, cmd23→89, cmd34→89, cmd45→89, cmd56→89, cmd67→89, cmd78→89.
- Common tail: cmd89 opcode41 advances the active command cursor; cmd90 opcode42 calls ScriptFuncEnd.

A successful high or low candidate branches through the same cmd89/cmd90 tail, so later candidates are not tested. If no candidate passes, the final low-D failure path also reaches cmd89/cmd90. Counts4..20 satisfy neither the high threshold>=21 nor low threshold<=3 for a given state.

### Action-block operations

- Tone: the16 opcode22 commands form eight fade-in/fade-out pairs. Each uses duration6 ToneFunc update calls, RGB=(0,0,0), max alpha128 and wait flag1. Direction1 fades in; direction0 fades out and clears the overlay at completion. This is update-call count, not seconds.
- General messages: opcode1 commands8,19,30,41 are the high-count actions with message base61 and selected STATE_DATA indexes0,3,2,1. Commands52,63,74,85 are low-count actions with base75 and selected STATE_DATA indexes0,3,2,1. The native handler reads generalId from selected STATE_DATA+0x14 and submits the dynamic addEventText tuple documented in the shared handler note; runtime IDs and localized output remain Open.
- Group0 flag writes:
  - High A: set14, clear21.
  - High B: set15, clear22.
  - High C: set16, clear23.
  - High D: set17, clear24.
  - Low A: clear14, set21.
  - Low B: clear15, set22.
  - Low C: clear16, set23.
  - Low D: clear16, set24.
  All16 opcode4 commands mutate Script group0. The final low-D clear of bit16 repeats the previous low-C high-result bit rather than clearing bit17; preserve this source anomaly.

### Relationship to section27 event1

The complete native strings are byte-identical at82/91 indexes. The only differing records are:
- cmd1 global neutral threshold11 vs section27's12;
- cmds5,16,27,38 high thresholds21 vs section27's23;
- cmds49,60,71,82 low thresholds3 vs section27's4.

No other event command operands, category/flag gate bytes, state selectors, presentation settings, goto targets, common-exit cursor advances or ScriptFuncEnd bytes differ. This is now a source-byte and native-handler-confirmed shared branch graph, with section25-specific thresholds.

### Confirmed / inferred / open

**Confirmed:** all91 original wire/native records and offsets; replayed final cursor0x2154;697 wire/606 native bytes; concatenated SHA; opcode census; all ConditionCheck categories/operators/literals;25 ifScript branches and all targets;15 gotos; eight candidate windows and flag gates; eight general-message/tone actions; all flag writes and common exit. The branch graph is the same as section27 event1; section25's nine different command strings alter only the thresholds.

**Inferred only:** the high/low result pairs may represent paired notifications for each state/count regime. The resource bytes and native callers establish the mechanics but not their authored narrative labels.

**Open:** live branch reached in play; actual base counts/group0 flags/general IDs; resolved localized strings/portraits; rendered/audio result; type2 records and deferred type1 presentation; displayed Map ID.



## 5. Section25 type2/selector4 — exact CheckBaseEvent caller and descriptor matching

### Complete type2 EventCheck callsite census — paired ARMv6/ARMv7

A complete direct-call scan of both executable disassemblies finds eleven Game::EventCheck sites with eventType=2. The selector is the second call argument (r2); the third argument is a linear BASE_DATA index or record-derived value; the fourth is selector-specific auxiliary data.

| Caller | ARMv7 PC | ARMv6 PC | Selector (+18 filter) | Third argument | Fourth argument |
|---|---:|---:|---:|---|---|
| SetNewHead | 0x149CC | 0x15474 | 5 | STATE_DATA[state].headBase | state index |
| ComputerMoveHead | 0x196BC | 0x1A2F8 | 5 | selected BASE_DATA index | state index |
| turnEnd — head base | 0x1D7CC | 0x1E46C | 1 | STATE_DATA[state].headBase | state index |
| turnEnd — Field HQ target | 0x1D8AC | 0x1E54C | 1 | STATE_DATA[state]+0x10 | 0 |
| SetArmyMove | 0x22E28 | 0x23C2C | 2 | STATE_DATA[state]+0x0C | state index |
| SetBattle | 0x2B2D8 | 0x2C200 | 3 | value loaded from caller object +0x14 | packed two-nibble value |
| DamageCalculate — Sally-base branch | 0x2EB90 | 0x2FB3C | **4** | original BASE_DATA index | BASE_DATA[index]+0x1C |
| DamageCalculate — owner filter | 0x2EBC4 | 0x2FB70 | 6 | original BASE_DATA index | saved BASE_DATA[index]+0x1C |
| DamageCalculate — head-base completion | 0x2EC08 | 0x2FBB4 | 5 | original BASE_DATA index | saved BASE_DATA[index]+0x1C |
| BattleFunc — before ArmyArrival | 0x2F1D8 | 0x30194 | 2 | ARMY_DATA[armyIndex]+0x14 | 0 |
| SetComputerBase | 0x2F7A0 | 0x30768 | 5 | selected head-base index | state index |

There are also nearby EventCheck calls that must not be misclassified as type2:
- SetBattle's other call is eventType4 / selector3 (V7 0x2B2AC; V6 0x2C1D4).
- The army-animation completion caller uses eventType4 / selector6 (V7 0x303E0; V6 0x313A8).
- BattleFunc's other nearby call is eventType3 / selector0 (V7 0x2F174; V6 0x30130).

**Negative caller result:** among all eleven eventType2 call sites in each executable, the only one with selector argument4 is the Sally-base branch in DamageCalculate at V7 0x2EB90 / V6 0x2FB3C. The remaining ten use selectors1,2,3,5 or6. Section25's type2 descriptors all have selector byte+18=4, so they cannot be selected by those other ten sites.

### The unique selector4 path — DamageCalculate

Paired ARMv6/ARMv7 disassembly shows the branch gate at the start of DamageCalculate:

1. The input base index is preserved at stack +0x08.
2. The routine resolves BASE_DATA[index] and reads owner_state_index at BASE_DATA+0x04.
3. It compares that owner with Game+0xA7E8 (the active state). On inequality it branches around the special path.
4. It calls Game::IsSallyBase(index); a false result also branches around the special path.
5. After the branch-specific battle bookkeeping and ItemDrop(index), but before clearing BASE_DATA+0x1C, it loads the current word at BASE_DATA+0x1C and makes the type2 selector4 call.

The exact instruction setup is:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| DamageCalculate entry | 0x2DEFC | 0x2EEA8 |
| owner compare with Game+0xA7E8 | 0x2DF38–0x2DF48 | 0x2EEE4–0x2EEF4 |
| IsSallyBase call | 0x2DF54 | 0x2EF00 |
| EventCheck selector4 call | 0x2EB90 | 0x2FB3C |

Immediately before the EventCheck call:
- r1 = 2 (event type);
- r2 = 4 (descriptor selector);
- r3 = [sp,#0x08] (the original BASE_DATA index);
- [sp] = r4, where r4 was loaded from [BASE_DATA[index]+0x1C].

Therefore the exact call is `EventCheck(2,4,baseIndex,BASE_DATA[baseIndex]+0x1C)`. The fourth argument is auxiliary data, not the owner or state index. The routine reads BASE_DATA+0x1C again after EventCheck, sets that field to -1, then continues to SetBaseUser and the other selector6/selector5 checks. Section25's selector4 test therefore sees the pre-clear +0x1C value.

This is static caller/dataflow evidence. It does not show that a given section25 base satisfied the owner/IsSallyBase gate in an actual playthrough, nor assign a gameplay name to BASE_DATA+0x1C.

### CheckBaseEvent selector4 and rectangle mapping

The paired callee bodies are:
- ARMv7 `Script::CheckBaseEvent`: 0x6FCE4–0x700BC;
- ARMv6: 0x7151C–0x718F4.

Both slices first transform the third EventCheck argument, a linear BASE_DATA index `i`, into the center point of its 3×3 logical cell:
- gridX = `3*(i % 10)+1`;
- gridY = `3*trunc(i / 10)+1` (signed division truncates toward zero).

The signed rectangle bytes at descriptor +2,+3,+4,+5 are startX,startY,width,height. Both coordinates must satisfy half-open bounds:
- startX <= gridX < startX+width;
- startY <= gridY < startY+height.

Only after the rectangle matches does the handler switch on descriptor +18. For selector4, both architectures load signed descriptor byte +19:
- value4 immediately succeeds as wildcard;
- otherwise it must equal the fourth EventCheck argument;
- descriptor byte +20 is not read by this selector4 branch.

Thus each section25 one-cell rectangle below names exactly one linear BASE_DATA index:

| Event index | Descriptor section offset | Absolute file offset | Rectangle (x,y,w,h) | Matched BASE_DATA index | Descriptor +19 | Required auxiliary value |
|---:|---:|---:|---|---:|---:|---|
| 5 | 0x2154 | 0x334A9 | (19,19,1,1) | 66 | 4 | wildcard — any value |
| 7 | 0x2206 | 0x3355B | (25,10,1,1) | 38 | 0 | 0 |
| 8 | 0x2261 | 0x335B6 | (7,1,1,1) | 2 | 0 | 0 |
| 9 | 0x22BC | 0x33611 | (4,19,1,1) | 61 | 0 | 0 |
| 10 | 0x2317 | 0x3366C | (7,1,1,1) | 2 | 2 | 2 |
| 11 | 0x233D | 0x33692 | (7,1,1,1) | 2 | 3 | 3 |
| 12 | 0x2363 | 0x336B8 | (25,10,1,1) | 38 | 1 | 1 |
| 13 | 0x2389 | 0x336DE | (4,19,1,1) | 61 | 1 | 1 |
| 14 | 0x23AF | 0x33704 | (7,1,1,1) | 2 | 1 | 1 |
| 15 | 0x23D5 | 0x3372A | (25,10,1,1) | 38 | 2 | 2 |
| 16 | 0x23FB | 0x33750 | (4,19,1,1) | 61 | 3 | 3 |

Every row is type2 / selector4, has appearance byte +6=0 and descriptor byte+20=0. The selector4 callee ignores +20.

### First-match behavior and possible matches

EventCheck/CheckBaseEvent begins at event index0 and scans descriptors in stored order, continuing after a rectangle or selector predicate fails. For the one selector4 caller, the descriptor-level match set is therefore:

- BASE_DATA[66]: event5 is a wildcard for any auxiliary value.
- BASE_DATA[38]: event7 for aux0; event12 for aux1; event15 for aux2. There is no section25 selector4 descriptor for aux3 at this rectangle.
- BASE_DATA[2]: event8 for aux0; event14 for aux1; event10 for aux2; event11 for aux3.
- BASE_DATA[61]: event9 for aux0; event13 for aux1; event16 for aux3. There is no section25 selector4 descriptor for aux2 at this rectangle.

These are static descriptor/caller matches. They do not prove that the selected BASE_DATA record is a Sally base, has the relevant owner, contains a particular +0x1C value, or was reached in play. EventCheck still applies the ordinary hasWinner() gate after CheckBaseEvent succeeds and before reservation.

### Confirmed / inferred / open

**Confirmed:** all eleven type2 EventCheck call sites and their selectors in both executable slices; exactly one selector4 type2 caller (DamageCalculate); the owner/IsSallyBase gate; exact r0–r3/stack argument sources; ordering before BASE_DATA+0x1C is cleared; identical selector4 rectangle/auxiliary semantics in CheckBaseEvent; all eleven section25 descriptor rectangles and their linear base indices.

**Inferred only:** the three bases 2,38,61 and the single base66 wildcard rectangle are likely authored for distinct Sally-base result/owner conditions. The binary/resource bytes establish only their numeric behavior, not the intended narrative labels.

**Open:** whether any of the four qualifying BASE_DATA indices is configured as a Sally base during an actual map run; runtime values at BASE_DATA+0x1C; which event body is reserved; actual presentation and localized output; semantics of the event bodies themselves.

## 8. Next bounded native task

Decode section25 event5 (the first type2/selector4 wildcard at BASE_DATA index66) directly from its seven original command records, then preserve its exact native effects and compare its purpose only against what the opcode handlers prove. Do not assign player-facing meaning to the numeric event or base index.

## 7. Confirmed / inferred / open

**Confirmed:** all section25 selector4/selector5 type4 callers; all eleven type2 caller sites and their selectors; only DamageCalculate supplies selector4 and its fourth argument is BASE_DATA+0x1C; all eleven type2/selector4 descriptors' rectangles and auxiliary match values; event4 full91-command body and branch graph.

**Inferred only:** high/low result pairs may represent paired count-state notifications. The resource bytes and native callers establish the mechanics but not their authored narrative labels.

**Open:** runtime type2 caller reachability and BASE_DATA+0x1C values; type2 event bodies; type1 event6 presentation; localized generalId resolution, visible/audio result and displayed Map ID.

## 6. Next bounded native task

Audit the remaining section25 type2 CheckBaseEvent caller paths against the exact selector/+19/+20 descriptor predicates and identify the first caller that can select events5/7–16. Do not decode unrelated nested bodies until their callers and arguments are proven.
