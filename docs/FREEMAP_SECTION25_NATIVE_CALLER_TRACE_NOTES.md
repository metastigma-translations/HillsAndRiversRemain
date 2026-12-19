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


## 3. Event4 — complete 91-command type4/selector5 source trace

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



## 4. Section25 type2/selector4 — exact CheckBaseEvent caller and descriptor matching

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


## 5. Event5 — complete seven-command type2/selector4 wildcard body

### Source identity and exact command records

- Descriptor: section offset `0x2154`, file offset `0x334A9`; type2, selector4, rectangle `(19,19,1,1)`, signed descriptor+19=4 wildcard, +20=0, appearance+6=0.
- The CheckBaseEvent rectangle resolves to BASE_DATA index66. The unique eventType2/selector4 caller is DamageCalculate, with predicate index66 and auxiliary `BASE_DATA[66]+0x1C); the +19 wildcard accepts any auxiliary value. The caller still requires owner==active state and IsSallyBase(index)==true, and EventCheck later requires hasWinner()==false. This is a static candidate trigger, not proof it occurred in play.
- Body section interval `[0x2174,0x21A8)`; absolute file interval `[0x334C9,0x334FD)`; 7 records, 52 wire bytes, 45 native command-string bytes.
- Concatenated native string SHA-256: `a165eb73fae7ea6843d970939b264ae0a1c91e0eee7bb709454085d9215c4d46`.
- The table reproduces the original wire records and the native string after removing the per-record length byte. Chaining the seven record lengths reaches exactly `0x21A8), the next event descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2174` | `0x334C9` | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` |
| 1 | `0x217D` | `0x334D2` | `01 0C 1A A9 00 00 01 00 00 00 00 00 00 00` | `01 1A A9 00 00 01 00 00 00 00 00 00 00` |
| 2 | `0x218B` | `0x334E0` | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` |
| 3 | `0x2194` | `0x334E9` | `04 04 00 00 00 01` | `04 00 00 00 01` |
| 4 | `0x219A` | `0x334EF` | `1C 01 0A` | `1C 0A` |
| 5 | `0x219D` | `0x334F2` | `00 06 88 5B 02 00 01 00` | `00 88 5B 02 00 01 00` |
| 6 | `0x21A5` | `0x334FA` | `28 01 01` | `28 01` |

### Command semantics

1. **cmd0 — opcode22 tone-in:** selector/direction1; duration8 ToneFunc update calls; RGB=(0,0,0); maximum alpha128; wait flag1. It sets Script state22 and yields until ToneFunc reaches the duration.
2. **cmd1 — opcode1 generalMessageScript:** byte+4 selects STATE_DATA[0]. The handler reads its runtime generalId from STATE_DATA[0]+0x14 and submits:
   `addEventText(0, 26+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId])`.
   The native command bytes at offsets +6..+12 are all zero; the dynamic index and localized output remain runtime-dependent/Open. Command byte+2 (0xA9) is not read by this handler.
3. **cmd2 — opcode22 tone-out:** selector/direction0; duration8 ToneFunc update calls; RGB=(0,0,0); maximum alpha128; wait flag1. On completion ToneFunc clears the overlay and releases state22.
4. **cmd3 — opcode4 flagScript:** EventFlag group0, bit0, operation1/set. This sets numeric Script group0 bit0; no player-facing label is established.
5. **cmd4 — opcode28 waitScript:** wait value10; Script stores 20 countdown units and state28. Script::wait decrements once per eligible ScriptFunc/EventCtrl update call until the countdown reaches zero; this is not a wall-clock duration.
6. **cmd5 — opcode0 messageScript:** exact `addEventText` tuple from the native handler is `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4]) = (2,136,0,0)`. Command bytes +2=0x5B and +5=1 are not consumed by this handler. No user-facing text/name is assigned.
7. **cmd6 — opcode40 gameEndScript:** signed byte+1=1 is stored to Game+0xA850. The handler then calls ScriptStackClear, clearing the active event, wait state and all16 queued script slots. Game::hasWinner() returns true whenever Game+0xA850 != -1, so value1 asserts the native winner/result-present state; the specific meaning of result selector1 remains Open.

### Flow and evidence boundary

The event executes in this command order. Both tone operations use wait-state22 and complete through ToneFunc's duration counter; opcode28 adds a 20-update wait after the group0 flag set. The final opcode40 does not return through ScriptFuncEnd: it writes the result value and clears the whole ScriptStack.

**Confirmed:** all seven original wire/native records, per-command offsets, 52/45 byte totals, native SHA, type2/selector4 wildcard descriptor, BASE_DATA[66] rectangle, every handler argument/effect and terminal stack-clear behavior.

**Open:** whether BASE_DATA[66] is an active-owner Sally base during play; its runtime +0x1C value; generalId and resolved dialogue; whether the winner/result selector1 is reached in a real match; the player-facing meaning of bit0 and result1.


## 6. Event7 — complete ten-command type2/selector4 body for BASE_DATA[38]

### Source identity and exact command records

- Descriptor: section offset `0x2206`, absolute file offset `0x3355B`; type2, selector4, rectangle `(25,10,1,1)), signed +19=0, +20=0, appearance +6=0.
- The one-cell rectangle resolves to BASE_DATA index38. The unique eventType2/selector4 caller is DamageCalculate, passing `(2,4,38,BASE_DATA[38]+0x1C)`; this descriptor matches only when the auxiliary value is0. The caller additionally requires owner==active state and IsSallyBase(38), and EventCheck requires hasWinner()==false. No live execution is claimed.
- Body section interval `[0x2226,0x2261)`; absolute file interval `[0x3357B,0x335B6)`; ten commands,59 wire bytes,49 native command-string bytes.
- Concatenated native string SHA-256: `093e766653cf70a6a5cadf7e67099de01b2e1db64fc925851269a54b9af53fc1`.
- Every wire length is checked and the final record ends at `0x2261), exactly the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2226` | `0x3357B` | `1C 01 0A` | `1C 0A` |
| 1 | `0x2229` | `0x3357E` | `04 04 00 00 02 01` | `04 00 00 02 01` |
| 2 | `0x222F` | `0x33584` | `25 06 01 00 04 00 01 80` | `25 01 00 04 00 01 80` |
| 3 | `0x2237` | `0x3358C` | `26 02 00 05` | `26 00 05` |
| 4 | `0x223B` | `0x33590` | `25 06 01 00 06 00 03 80` | `25 01 00 06 00 03 80` |
| 5 | `0x2243` | `0x33598` | `2A 00` | `2A` |
| 6 | `0x2245` | `0x3359A` | `00 06 89 5B 02 00 01 00` | `00 89 5B 02 00 01 00` |
| 7 | `0x224D` | `0x335A2` | `1C 01 0A` | `1C 0A` |
| 8 | `0x2250` | `0x335A5` | `01 0C 0B A9 00 00 01 00 00 01 00 01 01 01` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` |
| 9 | `0x225E` | `0x335B3` | `28 01 00` | `28 00` |

### Confirmed branch graph

1. **cmd0 — opcode28 wait:** native `1C 0A`; wait value10 becomes a countdown of20 Script/EventCtrl update calls.
2. **cmd1 — opcode4 flag:** native `04 00 00 02 01`; EventFlag(group0,bit2,operation1), so group0 bit2 is set unconditionally when this command is reached.
3. **cmd2 — opcode37 ifScript:** category1 flag check, target command4; payload reads group0 bit1 and compares its state with expected-set (top bit of final byte is1). If bit1 is set, execution resumes at cmd4; otherwise it falls through to cmd3.
4. **cmd3 — opcode38 goto:** target command5. This is the bit1-clear path and skips the second flag check, action message and terminal result write, landing at ScriptFuncEnd cmd5.
5. **cmd4 — opcode37 ifScript:** category1 flag check, target command6; payload checks group0 bit3 with expected-set semantics. If bit3 is set, execution resumes at cmd6; otherwise it falls through to cmd5.
6. **cmd5 — opcode42 ScriptFuncEnd:** ends this event without writing Game+0xA850.
7. **cmd6 — opcode0 messageScript:** native `00 89 5B 02 00 01 00`; handler arguments are `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4]) = (2,137,0,0)`. The other payload bytes are not assigned a player-facing meaning.
8. **cmd7 — opcode28 wait:** wait value10, another20 Script/EventCtrl update-call countdown.
9. **cmd8 — opcode1 generalMessageScript:** byte+4 selects STATE_DATA[0], base byte+1=11, first EventData argument byte+3=0. It submits `addEventText(0,11+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`; runtime generalId and resolved localized output remain Open.
10. **cmd9 — opcode40 gameEndScript:** signed byte+1=0 is stored in Game+0xA850; ScriptStackClear then clears active/wait/deferred state and all16 queued script slots. Game::hasWinner() is true for any value other than -1, so the handler establishes the winner/result-present state with numeric value0. The player-facing meaning of result0 is Open.

Both ifScript conditions are required to enter the message/result path. The earlier flag write to bit2 happens before either check and remains set even if bit1 or bit3 is clear. If bit1 is clear, cmd3 goes directly to cmd5. If bit1 is set but bit3 is clear, cmd4 falls through to cmd5. Only when both bit1 and bit3 are already set does the script reach cmd6, wait, generalMessage and gameEndScript(0).

### Evidence boundary

**Confirmed:** all ten wire/native records, exact offsets and SHA; group0 bit2 set; both category1 checks and branch targets; both failure paths terminate at cmd5; successful-path EventData tuple and generalMessage formula; gameEndScript(0) result write and full ScriptStack clear.

**Open:** runtime values of group0 bits1/3; whether BASE_DATA[38] passes the DamageCalculate owner/IsSallyBase gate; BASE_DATA[38]+0x1C at call time; runtime generalId, localized output, actual branch taken and player-facing meaning of result0.


## 7. Event8 — complete ten-command type2/selector4 body for BASE_DATA[2]

### Source identity and exact command records

- Descriptor: section offset `0x2261`, absolute file offset `0x335B6`; type2, selector4, rectangle `(7,1,1,1)), signed +19=0, +20=0, appearance +6=0.
- The one-cell rectangle resolves to BASE_DATA index2. The unique eventType2/selector4 caller is DamageCalculate, passing `(2,4,2,BASE_DATA[2]+0x1C)`; this descriptor matches only when the auxiliary value is0. The caller additionally requires owner==active state and IsSallyBase(2), and EventCheck requires hasWinner()==false. No live execution is claimed.
- Body section interval `[0x2281,0x22BC)`; absolute file interval `[0x335D6,0x33611)`; ten commands,59 wire bytes,49 native command-string bytes.
- Concatenated native string SHA-256: `a683c8f0dfe9fe20c6dbc378c14898c548fbfcfa11712d23094908a11cbe2f26`.
- Every wire length is checked and the final record ends at `0x22BC), exactly the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2281` | `0x335D6` | `1C 01 0A` | `1C 0A` |
| 1 | `0x2284` | `0x335D9` | `04 04 00 00 03 01` | `04 00 00 03 01` |
| 2 | `0x228A` | `0x335DF` | `25 06 01 00 04 00 01 80` | `25 01 00 04 00 01 80` |
| 3 | `0x2292` | `0x335E7` | `26 02 00 05` | `26 00 05` |
| 4 | `0x2296` | `0x335EB` | `25 06 01 00 06 00 02 80` | `25 01 00 06 00 02 80` |
| 5 | `0x229E` | `0x335F3` | `2A 00` | `2A` |
| 6 | `0x22A0` | `0x335F5` | `00 06 89 5B 02 00 01 00` | `00 89 5B 02 00 01 00` |
| 7 | `0x22A8` | `0x335FD` | `1C 01 0A` | `1C 0A` |
| 8 | `0x22AB` | `0x33600` | `01 0C 0B A9 00 00 01 00 00 01 00 01 01 01` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` |
| 9 | `0x22B9` | `0x3360E` | `28 01 00` | `28 00` |

### Confirmed branch graph

1. **cmd0 — opcode28 wait:** native `1C 0A`; wait value10 becomes20 Script/EventCtrl update calls.
2. **cmd1 — opcode4 flag:** native `04 00 00 03 01`; EventFlag(group0,bit3,operation1), so group0 bit3 is set before either condition check.
3. **cmd2 — opcode37 ifScript:** category1 flag check, target command4; reads group0 bit1 and compares it with expected-set (top bit of the final byte is1). If bit1 is set, execution resumes at cmd4; otherwise it falls through to cmd3.
4. **cmd3 — opcode38 goto:** target command5. This is the bit1-clear path and skips the second flag check, action message and terminal result write, landing at ScriptFuncEnd cmd5.
5. **cmd4 — opcode37 ifScript:** category1 flag check, target command6; checks group0 bit2 with expected-set semantics. If bit2 is set, execution resumes at cmd6; otherwise it falls through to cmd5.
6. **cmd5 — opcode42 ScriptFuncEnd:** ends the current event without writing Game+0xA850.
7. **cmd6 — opcode0 messageScript:** native `00 89 5B 02 00 01 00`; handler arguments are `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4]) = (2,137,0,0)`.
8. **cmd7 — opcode28 wait:** wait value10, another20 Script/EventCtrl update-call countdown.
9. **cmd8 — opcode1 generalMessageScript:** byte+4 selects STATE_DATA[0], base byte+1=11, first EventData argument byte+3=0. It submits `addEventText(0,11+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`. Runtime generalId and resolved localized output remain Open. The source bytes for dynamic `cmd[6+generalId]` at generalId0..6 are `[0,0,1,0,1,1,1]`.
10. **cmd9 — opcode40 gameEndScript:** signed byte+1=0 is stored in Game+0xA850; ScriptStackClear then clears active/wait/deferred state and all16 queued script slots. Game::hasWinner() is true for any value other than -1, so it establishes winner/result-present state with numeric value0. The player-facing meaning of result0 remains Open.

Both ifScript conditions are required to enter the message/result path. The earlier flag write to bit3 happens before either gate and remains set even if bit1 or bit2 is clear. If bit1 is clear, cmd3 goes directly to cmd5. If bit1 is set but bit2 is clear, cmd4 falls through to cmd5. Only when both bit1 and bit2 are already set does the script reach cmd6, wait, generalMessage and gameEndScript(0).

### Relationship to event7

Event7 and event8 share the ten-command control-flow shape and message/result path, but they are not byte-identical:
- event7 sets group0 bit2 and requires bits1 and3 to be set;
- event8 sets group0 bit3 and requires bits1 and2 to be set.
- Both successful paths submit EventData tuple (2,137,0,0), wait10, use STATE_DATA[0]/base11 generalMessage, then gameEndScript(0).
Preserve this asymmetry; do not normalize the pair into one event body.

### Evidence boundary

**Confirmed:** all ten wire/native records, exact offsets and SHA; group0 bit3 set; both category1 checks and target indexes; both failure paths end at cmd5; successful-path EventData tuple, generalMessage formula and dynamic bytes; gameEndScript(0) result write and complete ScriptStack clear.

**Open:** runtime values of group0 bits1/2; whether BASE_DATA[2] passes the DamageCalculate owner/IsSallyBase gate; BASE_DATA[2]+0x1C at call time; runtime generalId/localized output, actual branch and player-facing meaning of result0.


## 8. Event9 — complete ten-command type2/selector4 body for BASE_DATA[61]

### Source identity and exact command records

- Descriptor: section offset `0x22BC`, absolute file offset `0x33611`; type2, selector4, rectangle `(4,19,1,1)), signed +19=0, +20=0, appearance +6=0.
- The one-cell rectangle resolves to BASE_DATA index61. DamageCalculate is the only type2/selector4 caller and passes `(2,4,61,BASE_DATA[61]+0x1C)`; this descriptor matches only if the auxiliary value is0. The caller also requires owner==active state and IsSallyBase(61), and EventCheck requires hasWinner()==false. No live execution is claimed.
- Body section interval `[0x22DC,0x2317)`; absolute file interval `[0x33631,0x3366C)`; ten commands,59 wire bytes,49 native command-string bytes.
- Concatenated native string SHA-256: `66480e6795bd99bae7c63e1d8821136025fd1f47a612f7af5eacbdc302870828`.
- Every wire length is checked and the final record ends at `0x2317), exactly the next descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x22DC` | `0x33631` | `1C 01 0A` | `1C 0A` |
| 1 | `0x22DF` | `0x33634` | `04 04 00 00 01 01` | `04 00 00 01 01` |
| 2 | `0x22E5` | `0x3363A` | `25 06 01 00 04 00 02 80` | `25 01 00 04 00 02 80` |
| 3 | `0x22ED` | `0x33642` | `26 02 00 05` | `26 00 05` |
| 4 | `0x22F1` | `0x33646` | `25 06 01 00 06 00 03 80` | `25 01 00 06 00 03 80` |
| 5 | `0x22F9` | `0x3364E` | `2A 00` | `2A` |
| 6 | `0x22FB` | `0x33650` | `00 06 89 5B 02 00 01 00` | `00 89 5B 02 00 01 00` |
| 7 | `0x2303` | `0x33658` | `1C 01 0A` | `1C 0A` |
| 8 | `0x2306` | `0x3365B` | `01 0C 0B A9 00 00 01 00 00 01 00 01 01 01` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` |
| 9 | `0x2314` | `0x33669` | `28 01 00` | `28 00` |

### Confirmed branch graph

1. **cmd0 — opcode28 wait:** native `1C 0A`; wait value10 becomes20 Script/EventCtrl update calls.
2. **cmd1 — opcode4 flag:** native `04 00 00 01 01`; EventFlag(group0,bit1,operation1), so group0 bit1 is set before either condition check.
3. **cmd2 — opcode37 ifScript:** category1 flag check, target cmd4; reads group0 bit2 and expects it to be set. If bit2 is set, execution resumes at cmd4; otherwise it falls through to cmd3.
4. **cmd3 — opcode38 goto:** target cmd5. This is the bit2-clear path and skips the second flag check, message and result write, landing at ScriptFuncEnd cmd5.
5. **cmd4 — opcode37 ifScript:** category1 flag check, target cmd6; reads group0 bit3 and expects it to be set. If bit3 is set, execution resumes at cmd6; otherwise it falls through to cmd5.
6. **cmd5 — opcode42 ScriptFuncEnd:** ends the current event without writing Game+0xA850.
7. **cmd6 — opcode0 messageScript:** native `00 89 5B 02 00 01 00`; handler arguments `(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4]) = (2,137,0,0)`.
8. **cmd7 — opcode28 wait:** wait value10, another20 Script/EventCtrl update-call countdown.
9. **cmd8 — opcode1 generalMessageScript:** byte+4 selects STATE_DATA[0], base byte+1=11, first EventData argument byte+3=0. It submits `addEventText(0,11+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId])`. Runtime generalId and resolved localized output remain Open.
10. **cmd9 — opcode40 gameEndScript:** signed byte+1=0 is stored in Game+0xA850; ScriptStackClear clears active/wait/deferred state and all16 queued script slots. Game::hasWinner() is true for any value other than -1, so it establishes winner/result-present state with numeric value0. The player-facing meaning of result0 remains Open.

Both ifScript conditions are required to enter the message/result path. The earlier flag write to bit1 happens before the two checks and remains set even when either condition fails. A clear bit2 goes through cmd3 to cmd5; a set bit2 but clear bit3 falls through from cmd4 to cmd5. Only when both bit2 and bit3 are already set does the script reach cmd6, wait, generalMessage and gameEndScript(0).

### Relationship to events7 and8

The three one-cell events for BASE_DATA indices38,2 and61 share the same ten-command control-flow pattern and successful message/result tail, but set/test a rotated three-bit pair:

| Event | BASE_DATA index | Bit set first | Required already-set gates | Result on success |
|---:|---:|---:|---|---:|
| 7 | 38 | group0 bit2 | bits1 and3 | gameEndScript(0) |
| 8 | 2 | group0 bit3 | bits1 and2 | gameEndScript(0) |
| 9 | 61 | group0 bit1 | bits2 and3 | gameEndScript(0) |

Do not infer a player-facing meaning for these numeric bits or the apparent pairing. The native source proves only the set/check/result behavior.

### Evidence boundary

**Confirmed:** all ten wire/native records, exact offsets and SHA; group0 bit1 set; both category1 checks and branch targets; both failure paths end at cmd5; successful-path EventData tuple and generalMessage formula; gameEndScript(0) result write and complete ScriptStack clear.

**Open:** runtime values of group0 bits2/3; whether BASE_DATA[61] passes the DamageCalculate owner/IsSallyBase gate; BASE_DATA[61]+0x1C at call time; runtime generalId/localized output, actual branch and player-facing meaning of result0.


## 9. Event10 — one-command type2/selector4 clear of group0 bit3

### Original source identity

- The source archive `HillsAndRiversRemain-original.zip` has SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`, matching the original archive hash in the retained clone manifest.
- Extracted `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`, matching the source identity used throughout the section25/26 notes.
- Event10 descriptor at section offset `0x2317`, file offset `0x3366C`; exact 30 bytes:
  `0A 02 07 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 02 00 00 00 00 00 00 00 00 00 00`.
- Descriptor type2, selector4, rectangle `(7,1,1,1)` → BASE_DATA index2; signed +19=2; +20=0; appearance +6=0.
- The unique type2/selector4 caller is `DamageCalculate`, which passes `EventCheck(2,4,2,BASE_DATA[2]+0x1C)`. CheckBaseEvent requires the rectangle/index2 and exact auxiliary equality +19=2. The caller additionally requires owner==active state and `IsSallyBase(2)`; EventCheck requires `hasWinner()==false`. This is a static candidate path, not proof it executed in a match.

### Complete single-command record

| Command | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x2337` | `0x3368C` | `04 04 00 00 03 00` | `04 00 00 03 00` |

- Body interval: section `[0x2337,0x233D)`; file `[0x3368C,0x33692)`.
- Wire extent6 bytes; native command string5 bytes.
- Native-string SHA-256: `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`.
- The wire and native hashes differ by design: the wire record includes the one-byte length field; the native string drops that byte. The native hash above matches the structural event10 row.

### Native handler path and exact mutation

Opcode4 dispatches to `Script::flagScript(std::string const&)`:
- ARMv7 entry: `0x701FC`;
- ARMv6 entry: `0x71A34`.

Both implementations read and pass these command-string operands unchanged to `Script::EventFlag(group,bitIndex,operation)`:
- byte+1 = signed group0;
- bytes+2..+3 = signed BE16 bit index3;
- byte+4 = signed operation0.

The shared `EventFlag` implementation is ARMv7 `0x700C4` / ARMv6 `0x718FC`. Its group0 storage is the 256-bit flag array at Script+0x14. Operation0 calls `flopClear`; therefore event10 synchronously **clears group0 bit3**. It does not set/toggle/check the bit, does not queue EventText, and does not change Game+0xA850. The handler returns synchronously to ScriptFunc; there is no wait or second command in this body.

### Relationship to the earlier one-cell scripts

Event8 maps to BASE_DATA[2] with auxiliary0 and sets group0 bit3. Event10 maps to the same BASE_DATA[2] rectangle with auxiliary2 and clears group0 bit3. Their effects are exact inverses on that one group0 bit, but their auxiliary predicates differ and the archive does not establish a narrative interpretation for the two branches. Event11 and event14 also contain this identical native clear-bit3 command under their own descriptor matches.

**Confirmed:** original archive and freemap hashes; exact event10 descriptor and one wire/native command; BASE_DATA[2]/aux2 descriptor match; paired flagScript/EventFlag entry addresses; operation0=flopClear; group0 bit3 is cleared.

**Open:** whether BASE_DATA[2] satisfies owner/IsSallyBase and auxiliary==2 at runtime; current group0 bit3 state; whether this event is reached before or after event8; any player-facing meaning for bit3 or the numeric auxiliary value.


## 10. Event11 — one-command type2/selector4 clear of group0 bit3, auxiliary3

### Original descriptor and body

- Descriptor at section offset `0x233D`, file offset `0x33692`; raw 30 bytes:
  `0B 02 07 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 03 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(7,1,1,1)` resolves to BASE_DATA[2]; signed descriptor+19=3; +20=0; appearance+6=0. The selector4 CheckBaseEvent branch requires the fourth EventCheck argument to equal3; +20 is not read.
- The unique type2/selector4 caller is DamageCalculate and passes `EventCheck(2,4,2,BASE_DATA[2]+0x1C)`. The static descriptor match therefore requires +0x1C==3, in addition to the caller's owner==active-state and IsSallyBase(2) gates and EventCheck's hasWinner()==false gate. Runtime reachability is not claimed.
- Body section `[0x235D,0x2363)`; file `[0x336B2,0x336B8)`; one six-byte wire record and one five-byte native command string.
- Wire record: `04 04 00 00 03 00`.
- Native string: `04 00 00 03 00`.
- Native-string SHA-256: `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`; this is identical to event10's native body hash. Wire SHA-256: `e31549197b87b9789e0489e1c6d34292eb92d93e511bbfe0534093b1d8cdece8`.

### Native mutation

The command is opcode4 `flagScript`, whose operands are group0, signed BE16 bit3, operation0. In both executable slices:
- ARMv7 flagScript `0x701FC`; ARMv6 `0x71A34`.
- ARMv7 EventFlag `0x700C4`; ARMv6 `0x718FC`.

Operation0 is `flopClear`; event11 synchronously clears Script group0 bit3. It has no second command, wait, EventText call, or Game+0xA850 mutation.

### Relationship to event10

Event10 and event11 have different descriptors but byte-identical native command strings:
- event10: same BASE_DATA[2] rectangle, auxiliary value2;
- event11: same BASE_DATA[2] rectangle, auxiliary value3;
- both execute `EventFlag(0,3,0)` and clear group0 bit3.

This proves two distinct auxiliary-value branches converge on the same mutation. It does not establish which auxiliary values occur in play or assign a narrative name to them.

**Confirmed:** exact descriptor and body bytes/offsets; BASE_DATA[2]/aux3 match; paired native flagScript/EventFlag handlers; operation0=flopClear; event10/event11 body identity.

**Open:** whether BASE_DATA[2] passes owner/IsSallyBase at runtime; actual +0x1C value; group0 bit3's incoming state; event reachability/order and any player-facing meaning.


## 11. Event12 — one-command type2/selector4 clear of group0 bit2

### Original descriptor and body

- Descriptor at section offset `0x2363`, file offset `0x336B8`; raw 30 bytes:
  `0C 02 19 0A 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(25,10,1,1)` resolves to BASE_DATA index38; signed descriptor+19=1; +20=0; appearance+6=0. The selector4 CheckBaseEvent branch requires the fourth EventCheck argument to equal1; +20 is not read.
- The unique type2/selector4 caller is DamageCalculate and passes `EventCheck(2,4,38,BASE_DATA[38]+0x1C)`. The static descriptor match therefore requires +0x1C==1, in addition to the caller's owner==active-state and IsSallyBase(38) gates and EventCheck's hasWinner()==false gate. Runtime reachability is not claimed.
- Body section `[0x2383,0x2389)`; file `[0x336D8,0x336DE)`; one six-byte wire record and one five-byte native command string.
- Wire record: `04 04 00 00 02 00`.
- Native string: `04 00 00 02 00`.
- Native-string SHA-256: `1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89`; wire SHA-256: `e893196375ba4570cf9b55e9acf5bd7e1465a37bf51f77f4e964632814e0fa06`.

### Native mutation

The command is opcode4 `flagScript`, whose arguments are group0, signed BE16 bit2, operation0. Paired ARMv6/ARMv7 entries remain:
- flagScript: V7 `0x701FC`, V6 `0x71A34`;
- EventFlag: V7 `0x700C4`, V6 `0x718FC`.

Operation0 is `flopClear`; event12 synchronously clears Script group0 bit2.

### Relationship to events7 and10–11

Event7 maps to BASE_DATA[38] with auxiliary0 and sets group0 bit2. Event12 maps to the same rectangle with auxiliary1 and clears bit2. Events10/11 clear group0 bit3 at BASE_DATA[2] for auxiliary2/3. These are distinct descriptor matches and exact state mutations; no broader scenario meaning is inferred.

**Confirmed:** exact descriptor/body bytes, BASE_DATA[38]/aux1 match, paired opcode4/EventFlag semantics, operation0=flopClear, and the single bit2 clear.

**Open:** runtime owner/IsSallyBase state and +0x1C value; group0 bit2 incoming value; execution order and whether this branch is reached; player-facing meaning.


## 12. Event13 — one-command type2/selector4 clear of group0 bit1

### Original descriptor and body

- Descriptor at section offset `0x2389`, file offset `0x336DE`; raw 30 bytes:
  `0D 02 04 13 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(4,19,1,1)` resolves to BASE_DATA index61; signed descriptor+19=1; +20=0; appearance+6=0. The selector4 CheckBaseEvent branch requires the fourth EventCheck argument to equal1; +20 is not read.
- DamageCalculate passes `EventCheck(2,4,61,BASE_DATA[61]+0x1C)`. The static descriptor match therefore requires +0x1C==1, plus the owner==active-state and IsSallyBase(61) caller gates and EventCheck's hasWinner()==false gate. Runtime reachability is not claimed.
- Body section `[0x23A9,0x23AF)`; file `[0x336FE,0x33704)`; one six-byte wire record and one five-byte native command string.
- Wire: `04 04 00 00 01 00`.
- Native: `04 00 00 01 00`.
- Native-string SHA-256: `b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792`; wire SHA-256: `f9e15c087d55cd375895dab849800517b05212eb7a079514ca5ba9446dfb022c`.

### Native mutation

Opcode4 `flagScript` passes group0, signed BE16 bit1, operation0 to `EventFlag`. In both slices operation0 is `flopClear`:
- flagScript: ARMv7 `0x701FC`, ARMv6 `0x71A34`;
- EventFlag: ARMv7 `0x700C4`, ARMv6 `0x718FC`.

Therefore event13 synchronously clears Script group0 bit1.

### Relationship to event9

Event9 maps to BASE_DATA[61] with auxiliary0 and sets group0 bit1 after its own gate sequence; event13 matches the same one-cell rectangle only for auxiliary1 and clears bit1. This establishes distinct selector4 auxiliary branches with opposite operations on one flag; it does not establish that the clear path is a completion/undo of event9 in a live match.

**Confirmed:** exact descriptor/body bytes, BASE_DATA[61]/aux1 match, paired flagScript/EventFlag path, operation0=flopClear, group0 bit1 clear.

**Open:** owner/IsSallyBase caller gate, runtime +0x1C==1, incoming group0 bit1 state, actual ordering/reachability, player-facing meaning.


## 13. Event14 — one-command type2/selector4 clear of group0 bit3, auxiliary1

### Original descriptor and body

- Descriptor at section offset `0x23AF`, file offset `0x33704`; raw 30 bytes:
  `0E 02 07 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(7,1,1,1)` resolves to BASE_DATA index2; signed descriptor+19=1; +20=0; appearance+6=0. CheckBaseEvent requires the fourth EventCheck argument to equal1; +20 is not read.
- DamageCalculate passes `EventCheck(2,4,2,BASE_DATA[2]+0x1C)`. The static descriptor match therefore requires +0x1C==1, plus the active-owner/IsSallyBase(2) caller gates and EventCheck's hasWinner()==false gate. Runtime reachability is not claimed.
- Body section `[0x23CF,0x23D5)`; file `[0x33724,0x3372A)`; one six-byte wire record and one five-byte native command string.
- Wire: `04 04 00 00 03 00`.
- Native: `04 00 00 03 00`.
- Native-string SHA-256: `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`; wire SHA-256: `e31549197b87b9789e0489e1c6d34292eb92d93e511bbfe0534093b1d8cdece8`.

### Native mutation

Opcode4 `flagScript` passes group0, signed BE16 bit3 and operation0 to `EventFlag`. In ARMv7/ARMv6:
- flagScript: `0x701FC / 0x71A34`;
- EventFlag: `0x700C4 / 0x718FC`.

Operation0 is `flopClear`; event14 synchronously clears Script group0 bit3.

### Relationship to events8,10 and11

These event bodies are byte-identical but have different caller predicates:
- event8 sets group0 bit3 for BASE_DATA[2]/aux0;
- event14 clears group0 bit3 for BASE_DATA[2]/aux1;
- event10 clears group0 bit3 for BASE_DATA[2]/aux2;
- event11 clears group0 bit3 for BASE_DATA[2]/aux3.

The native data proves four distinct auxiliary branches for the same base rectangle and same bit, with one set path and three clear paths. It does not prove which auxiliary values occur during play or why.

**Confirmed:** exact descriptor/body bytes and offsets; BASE_DATA[2]/aux1 match; paired opcode4/EventFlag semantics; operation0=flopClear; identical body to events10/11.

**Open:** owner/IsSallyBase path and +0x1C runtime value; incoming bit3 state; actual branch order/reachability; player-facing meaning.


## 14. Event15 — one-command type2/selector4 clear of group0 bit2, auxiliary2

### Original descriptor and body

- Descriptor at section offset `0x23D5`, file offset `0x3372A`; raw 30 bytes:
  `0F 02 19 0A 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 02 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(25,10,1,1)` resolves to BASE_DATA index38; signed descriptor+19=2; +20=0; appearance+6=0. Selector4 requires the fourth EventCheck argument to equal2; +20 is not read.
- DamageCalculate passes `EventCheck(2,4,38,BASE_DATA[38]+0x1C)`. The static descriptor match therefore requires +0x1C==2, plus active-owner/IsSallyBase(38) and hasWinner()==false gates. Runtime reachability is not claimed.
- Body section `[0x23F5,0x23FB)`; file `[0x3374A,0x33750)`; one six-byte wire record and one five-byte native command string.
- Wire: `04 04 00 00 02 00`.
- Native: `04 00 00 02 00`.
- Native-string SHA-256: `1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89`; wire SHA-256: `e893196375ba4570cf9b55e9acf5bd7e1465a37bf51f77f4e964632814e0fa06`.

### Native mutation

Opcode4 `flagScript` passes group0, signed BE16 bit2, operation0 to `EventFlag`. Paired ARMv6/ARMv7 addresses:
- flagScript: V7 `0x701FC`, V6 `0x71A34`;
- EventFlag: V7 `0x700C4`, V6 `0x718FC`.

Operation0 is `flopClear`; event15 synchronously clears Script group0 bit2.

### Relationship to events7 and12

Event7 maps to BASE_DATA[38] with auxiliary0 and sets group0 bit2. Events12 and15 match the same base rectangle at auxiliary1 and2 and both clear that bit using byte-identical native command strings. These are separate descriptor conditions; do not infer a live order or authored purpose.

**Confirmed:** exact descriptor/body bytes, BASE_DATA[38]/aux2 match, paired flagScript/EventFlag semantics, operation0=flopClear, body identity with event12.

**Open:** owner/IsSallyBase eligibility and runtime +0x1C value; incoming bit2 state; actual branch order/reachability; player-facing meaning.


## 15. Event16 — one-command type2/selector4 clear of group0 bit1, auxiliary3

### Original descriptor and body

- Descriptor at section offset `0x23FB`, file offset `0x33750`; raw 30 bytes:
  `10 02 04 13 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 03 00 00 00 00 00 00 00 00 00 00`.
- Type2 / selector4; rectangle `(4,19,1,1)` resolves to BASE_DATA index61; signed descriptor+19=3; +20=0; appearance+6=0. Selector4 requires the fourth EventCheck argument to equal3; +20 is not read.
- DamageCalculate passes `EventCheck(2,4,61,BASE_DATA[61]+0x1C)`. The static descriptor match therefore requires +0x1C==3 plus active-owner/IsSallyBase(61) and hasWinner()==false gates. Runtime reachability is not claimed.
- Body section `[0x241B,0x2421)`; file `[0x33770,0x33776)`; one six-byte wire record and one five-byte native command string.
- Wire: `04 04 00 00 01 00`.
- Native: `04 00 00 01 00`.
- Native-string SHA-256: `b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792`; wire SHA-256: `f9e15c087d55cd375895dab849800517b05212eb7a079514ca5ba9446dfb022c`.

### Native mutation

Opcode4 `flagScript` passes group0, signed BE16 bit1 and operation0 to `EventFlag`. In ARMv7/ARMv6:
- flagScript: `0x701FC / 0x71A34`;
- EventFlag: `0x700C4 / 0x718FC`.

Operation0 is `flopClear`; event16 synchronously clears Script group0 bit1.

### Relationship to event9 and event13

Event9 maps to BASE_DATA[61]/aux0 and sets group0 bit1 in its successful branch. Events13 and16 match the same base rectangle at auxiliary1 and3, respectively, and clear bit1 with byte-identical native command strings. There is no section25 selector4 descriptor for BASE_DATA[61]/aux2.

**Confirmed:** exact descriptor/body bytes, BASE_DATA[61]/aux3 match, paired flagScript/EventFlag semantics, operation0=flopClear, body identity with event13.

**Open:** owner/IsSallyBase eligibility and runtime +0x1C; incoming group0 bit1 state; actual branch order/reachability; player-facing meaning.


### Consolidated static type2/selector4 descriptor-to-flag matrix

| BASE_DATA index | Auxiliary value (+0x1C) | Event index | Native operation | Group0 bit |
|---:|---:|---:|---|---:|
| 66 | wildcard | 5 | multi-command event body; see §5 | dynamic |
| 38 | 0 | 7 | set, only after bits1 and3 gates | set bit2 |
| 38 | 1 | 12 | clear | clear bit2 |
| 38 | 2 | 15 | clear | clear bit2 |
| 2 | 0 | 8 | set, only after bits1 and2 gates | set bit3 |
| 2 | 1 | 14 | clear | clear bit3 |
| 2 | 2 | 10 | clear | clear bit3 |
| 2 | 3 | 11 | clear | clear bit3 |
| 61 | 0 | 9 | set, only after bits2 and3 gates | set bit1 |
| 61 | 1 | 13 | clear | clear bit1 |
| 61 | 3 | 16 | clear | clear bit1 |

Event16 completes the selector4 corpus: there is no section25 match for BASE_DATA[38]/aux3 or BASE_DATA[61]/aux2. This table is a static descriptor and command map only. Every row still depends on the DamageCalculate owner/IsSallyBase path and EventCheck's hasWinner() gate; the set bodies also depend on their runtime flag gates.


## 16. Event6 — complete seven-command type1 deferred-start body

### Original source identity and descriptor

- Original archive HillsAndRiversRemain-original.zip SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Extracted freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089, matching the retained source manifest and all section25 structural/caller notes.
- Event6 descriptor: section offset 0x21A8, absolute file offset 0x334FD; exact30 bytes:
  06 01 00 04 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00.
- Numeric event type +1=1; appearance byte +6=0; selector byte +18=0; signed +19/+20=0. It therefore passes IsEventAppear's immediate-success path and is the one type1 record in section25.

### Deferred-start scheduling — not immediate command execution

Paired ARMv6/ARMv7 trace from MAP_EVENT_NOTES.md and the native callers:

1. LoadMapEvent entry V7 0x74010, V6 0x75854; after decoding records, it first calls ScriptStackClear (V7 0x741D0, V6 0x75A14), writes -1 to Script+0x11C, then calls ScriptInit (V7 0x741E4, V6 0x75A28) before looping through EventDataInit.
2. EventDataInit entry V7 0x73EC4, V6 0x75708. For type1 and an appearing descriptor it stores event index6 into the single pending word Script+0x118 (conditional store V7 0x73F44, V6 0x75788). It does not dispatch the nested command body inline.
3. RunStartScript is the only runtime consumer of Script+0x118: V7 entry 0x70CD0, V6 0x724FC. It reads +0x118, calls ReserveScript(index) if not -1, writes -1 back to +0x118, sets byte Script+0xB48=1 and returns1. The pending body is therefore submitted to the normal active/queue reservation mechanism, not run inside RunStartScript.
4. The Game-side callers are transition/resume paths: V7/V6 pairs include toStartAnimation 0x151C4/0x15C9C, updateStageAnimation 0x17178/0x17D20, updateMapView 0x17288/0x17E38, updateFadeIn 0x173A0/0x17F5C and 0x173E4/0x17FA0, plus four suspendLoad restore sites. Their selector/process gates are documented in MAP_EVENT_NOTES.md; the section25 bytes alone do not prove which transition occurs in a live match.
5. The ordinary GameScene sequence calls Script::EventCtrl before dispatching the current Game process handler. A RunStartScript call made inside a Game process handler reserves the pending event after that frame's EventCtrl; earliest ordinary dispatch is the next eligible GameScene/EventCtrl update. toStartAnimation sets process8 after reservation, whose YAS path bypasses EventCtrl until it completes and moves to process9.

This is a deferred-start path, distinct from section26 type0 event1's direct-active ReserveScript path. Neither the descriptor index nor type1 alone supplies a player-facing event name.

### Complete seven-command wire/native table

- Body section interval [0x21C8,0x2206); absolute file interval [0x3351D,0x3355B).
- 7 records; 62 wire bytes; 55 native command-string bytes.
- Concatenated native-string SHA-256: d002b51e4f8c8873725030d91426901a4559064e349ac38b1746361ff5d400e6.
- Concatenated wire SHA-256: f2714f99aa7d2553a6df5c5194265e5006f742679fbf77bf631c6d025d933298.
- The final record ends at section offset 0x2206, exactly the next descriptor (event7) boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x21C8 | 0x3351D | 03 0A 03 00 00 00 00 00 00 00 00 00 | 03 03 00 00 00 00 00 00 00 00 00 |
| 1 | 0x21D4 | 0x33529 | 03 0A 03 00 02 00 00 00 00 00 00 01 | 03 03 00 02 00 00 00 00 00 00 01 |
| 2 | 0x21E0 | 0x33535 | 03 0A 03 00 03 00 00 00 00 00 00 01 | 03 03 00 03 00 00 00 00 00 00 01 |
| 3 | 0x21EC | 0x33541 | 03 0A 03 00 01 00 00 00 00 00 00 02 | 03 03 00 01 00 00 00 00 00 00 02 |
| 4 | 0x21F8 | 0x3354D | 0E 01 68 | 0E 68 |
| 5 | 0x21FB | 0x33550 | 1C 01 0A | 1C 0A |
| 6 | 0x21FE | 0x33553 | 00 06 DF 5B 02 00 01 00 | 00 DF 5B 02 00 01 00 |

### Command effects in exact execution order

The first four commands are opcode3 expressionScript, action selector3. The paired caller path is ARMv7 0x703A0, ARMv6 0x71BD8; the action-3 caller checks the selected STATE_DATA row's existing +0x00 value against the resolved RHS, calls BetrayFunc(stateIndex,RHS) only when they differ, then performs its common store of RHS to that row.

| Cmd | STATE_DATA index (BE16 +2) | RHS (signed BE32 +7) | Confirmed outer effect |
|---:|---:|---:|---|
| 0 | 0 | 0 | STATE_DATA[0].+0 = 0 |
| 1 | 2 | 1 | STATE_DATA[2].+0 = 1 |
| 2 | 3 | 1 | STATE_DATA[3].+0 = 1 |
| 3 | 1 | 2 | STATE_DATA[1].+0 = 2 |

For each row, the resolved RHS must be in the unsigned range 0..3. If the previous STATE_DATA+0 value already equals the RHS, BetrayFunc is skipped but the common store still writes the same value. If it differs, the call is BetrayFunc(stateIndex,RHS), exactly once, before the final field write. The initial team values are not in the DAT event body; therefore the number of BetrayFunc calls in a real match remains conditional on pre-event state.

BetrayFunc has a paired standalone trace in BETRAY_FUNC_NOTES.md §§1–7 (same Mach-O SHA listed above):
- ARMv7 entry/return: 0x2B4C8/0x2BAC0; ARMv6: 0x2C3F4/0x2C9EC.
- It loops all100 BASE_DATA rows and skips entries whose base-type word +0x00 is -1. Its one pre-loop IsSallyBase(0) check and provisional Sally-army merge are distinct from the per-base processing.
- When BASE_DATA+0x1C contains an attacker marker, Branch A may clear that marker/attack-animation key, convert positive garrisons of hostile teams into ARMY_DATA rows, debit BASE_DATA soldier/dispatch pools and route through the first occupied neighbor with GetChain + SetArmyMove(...,false). A missing occupied neighbor leaves the allocated army row without route setup.
- When BASE_DATA+0x1C is -1, Branch B allocates battle armies for qualifying positive garrisons and calls SetBattle(base,armyIndex); its candidate set depends on base owner, changed state, entered-state mask, team comparisons and free ARMY_DATA capacity.
- Those are conditional native effects of the call; they are not claims that all100 rows or any specific branch were active in this map run.

Command4 is opcode14 winInfoScript:
- ARMv7 handler 0x6F0F0; ARMv6 0x708F4.
- Unsigned byte +1 is 0x68 (104). The handler stores it to Game+0xA7F4 and calls WarInfo::setWinRequirementsNo(Game+0xA7E4,Game+0xA7E0,0x68).
- Callee: ARMv7 0x8CC80, ARMv6 0x8E5EC; it resolves a message ID through Event::Map::getMessageId and rebuilds the WinInfo text. The actual message ID and localized content selected by coordinates/section are not embedded in this command and remain Open.

Command5 is opcode28 waitScript:
- Native string 1C 0A; value10 is doubled to20 Script+0x114 countdown units and state28.
- Script::wait decrements on subsequent ScriptFunc/EventCtrl update calls; this is update-call count, not seconds or proven rendered frames.

Command6 is opcode0 messageScript:
- Native string 00 DF 5B 02 00 01 00.
- Paired handler addresses: ARMv7 0x6F6E0; ARMv6 0x70F0C.
- It queues addEventText(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4]) = (2,223,0,0) as the four-word EventData tuple. Its map/localized message ID and player-facing text are not inferred.
- Event6 has no opcode40/42 terminal record. The final message command yields to EventText and the seven-command body ends through ordinary script cursor processing when the queued dialogue has completed.

### Confirmed / inferred / open

**Confirmed:** archive and freemap hashes; event6 exact descriptor/type/appearance; deferred Script+0x118 scheduling and RunStartScript consumer; all7 original wire/native rows and cursor end; all four STATE_DATA/team targets and RHS values; selector3 guard/call/store ordering; paired BetrayFunc addresses and conditional state-changing semantics; WinInfo selector0x68; wait10; final message tuple (2,223,0,0).

**Inferred only:** the final STATE_DATA+0x00 assignments form numeric team/group values across the four states. This is a description of their resulting numeric relation, not an authored faction or narrative label.

**Open:** initial STATE_DATA team values and which of the four commands actually invoke BetrayFunc in a live match; runtime BASE_DATA/ARMY_DATA state selecting BetrayFunc Branch A/B and Sally prelude; actual RunStartScript transition path for this map; WinInfo/message dictionary result and localized dialogue; rendered/audio output; displayed Map ID.


## 17. Event0 — complete seven-command type4/selector4 end-result body

### Descriptor and caller

- Descriptor: section offset 0x1C4D, file offset 0x32FA2; raw30 bytes:
  00 04 00 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 00 00 00 00 00 00 00 00 00 00 00.
- Type4 / selector4, rectangle (0,0,1,1), signed descriptor +19=0, +20=0, appearance +6=0.
- The paired SetGameEnd caller scans state slots0–3. For state0 it reaches EventCheck(4,4,0,0) only when entry bit0 is set, Game+0xA810[0]==0 and GetSoldier(0)==0; it sets Game+0xA810[0]=1 before issuing the check. Caller sites V7 0x15D1C / V6 0x16830. Event0 is therefore the state0 SetGameEnd record; it is not fired by an arbitrary base change or by the turn counter.

### Complete seven-command wire/native table

- Body section interval [0x1C6D,0x1CA1); absolute file interval [0x32FC2,0x32FF6).
- 7 records,52 wire bytes,45 native command-string bytes.
- Native concatenation SHA-256 c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f.
- Wire concatenation SHA-256 d30ef9eaa85124f9292012b20dad69938ab0bcc4bb251fb81df66f32983bacf3.
- Exact cursor replay ends at section offset0x1CA1, immediately before event1's descriptor.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x1C6D | 0x32FC2 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 1 | 0x1C76 | 0x32FCB | 01 0C 1A 1F 01 00 01 02 02 03 02 02 02 02 | 01 1A 1F 01 00 01 02 02 03 02 02 02 02 |
| 2 | 0x1C84 | 0x32FD9 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 3 | 0x1C8D | 0x32FE2 | 04 04 00 00 07 01 | 04 00 00 07 01 |
| 4 | 0x1C93 | 0x32FE8 | 1C 01 0A | 1C 0A |
| 5 | 0x1C96 | 0x32FEB | 00 06 01 5B 02 00 01 00 | 00 01 5B 02 00 01 00 |
| 6 | 0x1C9E | 0x32FF3 | 28 01 01 | 28 01 |

### Native effects in execution order

1. **cmd0 — opcode22 tone-in:** tone direction1; duration8 ToneFunc update passes; RGB=(0,0,0); maximum alpha128; wait flag1. It sets Script state22 and yields until ToneFunc completes the eight update increments.
2. **cmd1 — opcode1 generalMessageScript:** byte +4 selects STATE_DATA[0]. Runtime generalId is read from STATE_DATA[0]+0x14. The handler queues:
   addEventText(1,26+generalId,generalId+1,cmd[6+generalId]+generalOffset[generalId]).
   The source bytes for dynamic cmd[6+generalId], generalId0..6, are [2,2,3,2,2,2,2]. With the native generalOffset table [0,5,10,15,24,29,34,...], the resulting fourth EventData fields for IDs0..6 are [2,7,13,17,26,31,36]. The generalId itself, localized string, and any values outside the in-bounds command-byte range remain Open. Command byte+2=0x1F and byte+5=1 are not read by this handler.
3. **cmd2 — opcode22 tone-out:** tone direction0; duration8 ToneFunc update passes; RGB=(0,0,0); maximum alpha128; wait flag1. On completion ToneFunc clears the active tone overlay and releases state22.
4. **cmd3 — opcode4 flagScript:** native bytes 04 00 00 07 01; calls EventFlag(group0,bit7,operation1), setting Script group0 bit7.
5. **cmd4 — opcode28 waitScript:** value10; stores a countdown of20 Script/EventCtrl update calls and state28. This is update-call count, not seconds.
6. **cmd5 — opcode0 messageScript:** native bytes 00 01 5B 02 00 01 00; the handler forwards addEventText(byte[+3],byte[+1],signed(byte[+6]),byte[+4]) = (2,1,0,0). Bytes +2 and +5 are not read by this handler. No user-facing name/text is assigned.
7. **cmd6 — opcode40 gameEndScript:** signed byte+1=1 is stored to Game+0xA850. The handler then calls ScriptStackClear, clearing the active event/wait/deferred fields and all16 queued script entries. Game::hasWinner() is true whenever Game+0xA850 != -1. Thus the confirmed effect is numeric winner/result-present value1; the player-facing meaning of selector1 is Open.

The command stream is linear: tone-in → state0 generalMessage → tone-out → set bit7 → wait10 → messageScript → gameEndScript(1). The last command does not use ScriptFuncEnd; opcode40 clears the stack and exits ScriptFunc immediately.

### Confirmed / inferred / open

**Confirmed:** exact descriptor and caller match to SetGameEnd state0; all seven wire/native records, offsets, hash and exact-end cursor; tone parameters and waits; dynamic state0 generalMessage formula and command bytes; group0 bit7 set; messageScript tuple (2,1,0,0); gameEndScript(1) writes Game+0xA850 and clears the ScriptStack.

**Inferred only:** the combined text and result may describe the completion of a state0 elimination check. The bytes do not establish the authored narrative or what the UI labels numeric result1.

**Open:** runtime entry/ruin/soldier gates; state0 generalId and resolved dialogue; actual flag state and rendered tone/message; player-facing meaning of result1; actual map identity.


## 18. Event1 — complete sixteen-command type4/selector4 end-result branch

### Descriptor and caller

- Descriptor: section offset 0x1CA1, file offset 0x32FF6; raw30 bytes:
  01 04 00 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 02 00 00 00 00 00 00 00 00 00 00.
- Type4 / selector4, rectangle (0,1,1,1), signed descriptor +19=2, +20=0, appearance +6=0.
- The paired SetGameEnd caller scans state slots0–3. Event1 matches state2 via EventCheck(4,4,2,0), only after entry bit2 is set, Game+0xA810[2]==0 and GetSoldier(2)==0; it sets A810[2]=1 before issuing EventCheck. Paired selector4 call sites are V7 0x15E28 / V6 0x1693C.
- This is the state2 SetGameEnd record. Descriptor order does not impose event execution order; the caller queries by state value.

### Complete sixteen-command wire/native table

- Body section interval [0x1CC1,0x1D3F); absolute file interval [0x33016,0x33094).
- 16 records,126 wire bytes,110 native command-string bytes.
- Native concatenation SHA-256 b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02.
- Wire concatenation SHA-256 91fb2edb104da2000b0d7e3ba9dcc81481c9a9017d2359f4ecf18a32584d6146.
- Exact cursor replay ends at section offset0x1D3F, the next event descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x1CC1 | 0x33016 | 25 0D 00 00 06 00 00 00 00 00 00 00 00 00 01 | 25 00 00 06 00 00 00 00 00 00 00 00 00 01 |
| 1 | 0x1CD0 | 0x33025 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 2 | 0x1CD9 | 0x3302E | 01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02 | 01 1A 1F 01 02 01 02 02 03 02 02 02 02 |
| 3 | 0x1CE7 | 0x3303C | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 4 | 0x1CF0 | 0x33045 | 04 04 00 00 09 01 | 04 00 00 09 01 |
| 5 | 0x1CF6 | 0x3304B | 2A 00 | 2A |
| 6 | 0x1CF8 | 0x3304D | 29 00 | 29 |
| 7 | 0x1CFA | 0x3304F | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 8 | 0x1D03 | 0x33058 | 01 0C 1A 1F 01 02 01 02 02 03 02 02 02 02 | 01 1A 1F 01 02 01 02 02 03 02 02 02 02 |
| 9 | 0x1D11 | 0x33066 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 10 | 0x1D1A | 0x3306F | 04 04 00 00 09 01 | 04 00 00 09 01 |
| 11 | 0x1D20 | 0x33075 | 1C 01 0A | 1C 0A |
| 12 | 0x1D23 | 0x33078 | 00 06 00 5B 02 00 01 00 | 00 00 5B 02 00 01 00 |
| 13 | 0x1D2B | 0x33080 | 1C 01 0A | 1C 0A |
| 14 | 0x1D2E | 0x33083 | 01 0C 0B A9 00 00 01 00 00 01 00 01 01 01 | 01 0B A9 00 00 01 00 00 01 00 01 01 01 |
| 15 | 0x1D3C | 0x33091 | 28 01 00 | 28 00 |

### Command0 condition — exact alive-state predicate and branch

Command0 is opcode37 ifScript, category0, encoded branch target6. Its condition payload starts at command offset +4:

- First expression type = 0, BE16 argument = 0. GetExpressionVariable(type0,argument0) calls Game::getAliveStateCount().
- Operator byte = 0 (equal).
- Second-expression selector = 0, so the second operand is the signed BE32 literal1.
- ConditionCheck evaluates B op A; here equality is symmetric. The condition is exactly GetAliveStateCount()==1.
- If true, ifScript stores target-1 and the common dispatcher increment resumes at command6. This bypasses commands1–5.
- If false, execution continues at command1.

GetAliveStateCount is not a base/army counter. It loops states0–3 and counts one only when Game+0xA7EC entry bit is set and Game+0xA810[i] ruin byte is false. Its paired bodies are ARMv7 0xF8C8 and ARMv6 0x1029C. The ruin bytes are seeded by GameStart(false) or restored by suspendLoad; their live values are not in the DAT event.

### False branch — count is not exactly one

If GetAliveStateCount()!=1:
1. cmd1 tone-in: selector1, duration8, RGB black, alpha128, wait flag1.
2. cmd2 generalMessageScript: STATE_DATA[2], base26, first EventData argument1. Dynamic bytes cmd[6..12] are [2,2,3,2,2,2,2]; for runtime generalId0..6, resulting EventData field3 values are [2,7,13,17,26,31,36].
3. cmd3 tone-out: selector0, duration8, RGB black, alpha128, wait flag1.
4. cmd4 sets group0 bit9 via EventFlag(0,9,1).
5. cmd5 opcode42 ScriptFuncEnd ends the current script function. Command6 and all later records are not executed on this branch. No Game+0xA850 result is written by this branch.

### True branch — exactly one alive/entered non-ruined state

If GetAliveStateCount()==1, branch target6 lands on cmd6 opcode41 (shared cursor advance), which advances to the second sequence:
1. cmd7 tone-in, same duration8 parameters.
2. cmd8 generalMessageScript, again STATE_DATA[2], base26, first EventData argument1 and dynamic bytes [2,2,3,2,2,2,2].
3. cmd9 tone-out, same duration8 parameters.
4. cmd10 sets group0 bit9 via EventFlag(0,9,1).
5. cmd11 waitScript value10, i.e.20 Script/EventCtrl update calls.
6. cmd12 messageScript queues EventData tuple (2,0,0,0).
7. cmd13 another waitScript value10 (20 update calls).
8. cmd14 generalMessageScript selects STATE_DATA[0], base11, first EventData argument0. Dynamic bytes cmd[6..12] are [0,0,1,0,1,1,1]; for generalId0..6, resulting EventData field3 values are [0,5,11,15,25,30,35].
9. cmd15 opcode40 gameEndScript(0) stores numeric result0 into Game+0xA850 and calls ScriptStackClear, clearing the active event/wait/deferred fields and all16 queued script entries. Game::hasWinner() returns true because result0 != -1.

The two branches are mutually exclusive. The false branch performs the first tone/message/bit-set block and ends with ScriptFuncEnd; the true branch skips that block, executes the second tone/message/bit-set sequence, then messageScript, wait, a state0 generalMessage, and result0.

### Confirmed / inferred / open

**Confirmed:** all16 wire/native strings and exact offsets, body bounds/hash and final cursor; selector4/state2 caller; condition0 resolves GetAliveStateCount()==1; native branch target6; both branch command sequences; tones, dynamic messages, group0 bit9, waits, message tuple and conditional gameEndScript(0).

**Inferred only:** the two result paths may distinguish an ordinary state2 completion from a sole-surviving-state outcome. The raw values and UI selection do not establish authored labels.

**Open:** live entry/ruin-state bytes; state2/state0 general IDs; localized EventData messages; whether the true or false branch is taken in a match; player-facing meaning of result0 and group0 bit9; displayed Map ID.


## 20. Event2 — complete sixteen-command type4/selector4 end-result branch

### Descriptor and caller

- Descriptor: section offset 0x1D3F, file offset 0x33094; raw30 bytes:
  02 04 01 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00.
- Type4 / selector4, rectangle (1,1,1,1), signed descriptor +19=1, +20=0, appearance +6=0.
- The paired SetGameEnd caller scans state slots0–3. Event2 matches state1 via EventCheck(4,4,1,0), only after entry bit1 is set, Game+0xA810[1]==0 and GetSoldier(1)==0; it sets A810[1]=1 before issuing EventCheck. Paired selector4 call sites are V7 0x15DA0 / V6 0x168B4.
- This is the state1 SetGameEnd record. The state1 descriptor is later than state2 in file order, but dispatch still follows the caller's state-index checks.

### Complete sixteen-command wire/native table

- Body section interval [0x1D5F,0x1DDD); absolute file interval [0x330B4,0x33132).
- 16 records,126 wire bytes,110 native command-string bytes.
- Native concatenation SHA-256 b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1.
- Wire concatenation SHA-256 abdff802057e916265be755d46c9c6ccb1d6d9103122e6dcf921be60ff2668ad.
- Exact cursor replay ends at section offset0x1DDD, the next event descriptor boundary.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x1D5F | 0x330B4 | 25 0D 00 00 06 00 00 00 00 00 00 00 00 00 01 | 25 00 00 06 00 00 00 00 00 00 00 00 00 01 |
| 1 | 0x1D6E | 0x330C3 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 2 | 0x1D77 | 0x330CC | 01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02 | 01 1A 1F 01 01 01 02 02 03 02 02 02 02 |
| 3 | 0x1D85 | 0x330DA | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 4 | 0x1D8E | 0x330E3 | 04 04 00 00 0A 01 | 04 00 00 0A 01 |
| 5 | 0x1D94 | 0x330E9 | 2A 00 | 2A |
| 6 | 0x1D96 | 0x330EB | 29 00 | 29 |
| 7 | 0x1D98 | 0x330ED | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 8 | 0x1DA1 | 0x330F6 | 01 0C 1A 1F 01 01 01 02 02 03 02 02 02 02 | 01 1A 1F 01 01 01 02 02 03 02 02 02 02 |
| 9 | 0x1DAF | 0x33104 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 10 | 0x1DB8 | 0x3310D | 04 04 00 00 0A 01 | 04 00 00 0A 01 |
| 11 | 0x1DBE | 0x33113 | 1C 01 0A | 1C 0A |
| 12 | 0x1DC1 | 0x33116 | 00 06 00 5B 02 00 01 00 | 00 00 5B 02 00 01 00 |
| 13 | 0x1DC9 | 0x3311E | 1C 01 0A | 1C 0A |
| 14 | 0x1DCC | 0x33121 | 01 0C 0B A9 00 00 01 00 00 01 00 01 01 01 | 01 0B A9 00 00 01 00 00 01 00 01 01 01 |
| 15 | 0x1DDA | 0x3312F | 28 01 00 | 28 00 |

### Command0 condition — same native predicate, state1 descriptor

Command0 is opcode37 ifScript, category0, branch target6. Its condition payload resolves:
- GetExpressionVariable(type0,arg0) = Game::getAliveStateCount();
- operator0 = equality;
- second-expression selector0 = signed BE32 literal1.

Therefore the exact predicate is GetAliveStateCount()==1. True jumps to command6; false falls through to command1. The native ifScript stores target-1 then the common command dispatcher increments the cursor.

GetAliveStateCount counts states0–3 only when the corresponding Game+0xA7EC entry bit is set and Game+0xA810[i] ruin byte is false. Paired callee bodies V7 0xF8C8 / V6 0x1029C. Runtime mask/ruin bytes remain Open.

### False branch — count is not exactly one

If GetAliveStateCount()!=1:
1. cmd1 tone-in: selector1, duration8, RGB black, alpha128, wait flag1.
2. cmd2 generalMessageScript: STATE_DATA[1], base26, first EventData argument1. Dynamic bytes cmd[6..12] are [2,2,3,2,2,2,2]; generalId0..6 yields EventData field3 [2,7,13,17,26,31,36].
3. cmd3 tone-out: selector0, duration8, RGB black, alpha128, wait flag1.
4. cmd4 sets group0 bit10 via EventFlag(0,10,1).
5. cmd5 opcode42 ScriptFuncEnd ends the current script function. Commands6–15 are not executed and no Game+0xA850 result is written by this branch.

### True branch — exactly one alive/entered non-ruined state

If GetAliveStateCount()==1, target6 lands on cmd6 opcode41 (shared cursor advance), then:
1. cmd7 tone-in, same duration8 parameters.
2. cmd8 generalMessageScript, STATE_DATA[1], base26, first EventData argument1, dynamic bytes [2,2,3,2,2,2,2].
3. cmd9 tone-out, same duration8 parameters.
4. cmd10 sets group0 bit10 via EventFlag(0,10,1).
5. cmd11 waitScript value10 =20 Script/EventCtrl update calls.
6. cmd12 messageScript queues EventData tuple (2,0,0,0).
7. cmd13 another waitScript value10 =20 update calls.
8. cmd14 generalMessageScript selects STATE_DATA[0], base11, first EventData argument0; dynamic bytes cmd[6..12] [0,0,1,0,1,1,1], which for generalId0..6 yields field3 [0,5,11,15,25,30,35].
9. cmd15 gameEndScript(0) writes Game+0xA850=0 and calls ScriptStackClear, clearing the active event/wait/deferred fields and all16 queued script entries.

The branch graph is equivalent in shape to event1 but the event-specific state and bit operands differ: event1 selects state2 and sets bit9; event2 selects state1 and sets bit10. Do not normalize these to one template when exporting data.

### Confirmed / inferred / open

**Confirmed:** all16 wire/native strings, offsets, body bounds/hash and exact cursor end; selector4/state1 caller; GetAliveStateCount()==1 predicate and target6; both branch sequences; state1 dynamic generalMessage, group0 bit10, EventData tuple (2,0,0,0), waits and conditional gameEndScript(0).

**Inferred only:** the event1/event2 structure may form a shared state-elimination result family. The data proves their different selected states and flags, not authored labels.

**Open:** live entry/ruin state values, branch actually selected, state1/state0 general IDs and localized text, group0 bit10 meaning, numeric result0 label and displayed Map ID.


## 22. Event3 — complete sixteen-command type4/selector4 end-result branch

### Descriptor and caller

- Descriptor: section offset 0x1DDD, file offset 0x33132; raw30 bytes:
  03 04 02 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 03 00 00 00 00 00 00 00 00 00 00.
- Type4 / selector4, rectangle (2,1,1,1), signed descriptor +19=3, +20=0, appearance +6=0.
- The paired SetGameEnd caller scans state slots0–3. Event3 matches state3 via EventCheck(4,4,3,0), only after entry bit3 is set, Game+0xA810[3]==0 and GetSoldier(3)==0; it sets A810[3]=1 before issuing EventCheck. Paired selector4 call sites are V7 0x15EB0 / V6 0x169C4.
- This is the state3 SetGameEnd record. Event0–3 descriptor +19 values are0,2,1,3, mapping to states0,2,1,3 respectively.

### Complete sixteen-command wire/native table

- Body section interval [0x1DFD,0x1E7B); absolute file interval [0x33152,0x331D0).
- 16 records,126 wire bytes,110 native command-string bytes.
- Native concatenation SHA-256 2a506e37ece92d1c7405ae04f124b609138680c7f976c2be41c1510d2dd6be89.
- Wire concatenation SHA-256 ff5adb40f878b5e7abf40a61a356d257cfb6567c6f784c60c5bc40471cd63ff4.
- Exact cursor replay ends at section offset0x1E7B, immediately before event4's descriptor.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | 0x1DFD | 0x33152 | 25 0D 00 00 06 00 00 00 00 00 00 00 00 00 01 | 25 00 00 06 00 00 00 00 00 00 00 00 00 01 |
| 1 | 0x1E0C | 0x33161 | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 2 | 0x1E15 | 0x3316A | 01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02 | 01 1A 1F 01 03 01 02 02 03 02 02 02 02 |
| 3 | 0x1E23 | 0x33178 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 4 | 0x1E2C | 0x33181 | 04 04 00 00 08 01 | 04 00 00 08 01 |
| 5 | 0x1E32 | 0x33187 | 2A 00 | 2A |
| 6 | 0x1E34 | 0x33189 | 29 00 | 29 |
| 7 | 0x1E36 | 0x3318B | 16 07 01 08 00 00 00 80 01 | 16 01 08 00 00 00 80 01 |
| 8 | 0x1E3F | 0x33194 | 01 0C 1A 1F 01 03 01 02 02 03 02 02 02 02 | 01 1A 1F 01 03 01 02 02 03 02 02 02 02 |
| 9 | 0x1E4D | 0x331A2 | 16 07 00 08 00 00 00 80 01 | 16 00 08 00 00 00 80 01 |
| 10 | 0x1E56 | 0x331AB | 1C 01 0A | 1C 0A |
| 11 | 0x1E59 | 0x331AE | 00 06 00 5B 02 00 01 00 | 00 00 5B 02 00 01 00 |
| 12 | 0x1E61 | 0x331B6 | 04 04 00 00 08 01 | 04 00 00 08 01 |
| 13 | 0x1E67 | 0x331BC | 1C 01 0A | 1C 0A |
| 14 | 0x1E6A | 0x331BF | 01 0C 0B A9 00 00 01 00 00 01 00 01 01 01 | 01 0B A9 00 00 01 00 00 01 00 01 01 01 |
| 15 | 0x1E78 | 0x331CD | 28 01 00 | 28 00 |

### Command0 condition — same alive-state test

Command0 is opcode37 ifScript, category0, branch target6. Its condition resolves GetExpressionVariable(type0,arg0) = Game::getAliveStateCount(), operator0 equality, second-expression literal1. Therefore the exact predicate is GetAliveStateCount()==1.

- True stores target-1 then the common command increment enters cmd6, bypassing commands1–5.
- False falls through to cmd1.
- GetAliveStateCount counts states0–3 only when the corresponding Game+0xA7EC entry bit is set and Game+0xA810[i] ruin byte is false. Paired bodies V7 0xF8C8 / V6 0x1029C. Runtime mask/ruin state remains Open.

### False branch — count is not exactly one

If GetAliveStateCount()!=1:
1. cmd1 tone-in: selector1, duration8, RGB black, alpha128, wait flag1.
2. cmd2 generalMessageScript: STATE_DATA[3], base26, first EventData argument1. Dynamic bytes cmd[6..12] are [2,2,3,2,2,2,2]; generalId0..6 yields EventData field3 [2,7,13,17,26,31,36].
3. cmd3 tone-out: selector0, duration8, RGB black, alpha128, wait flag1.
4. cmd4 sets group0 bit8 via EventFlag(0,8,1).
5. cmd5 opcode42 ScriptFuncEnd ends this branch; no Game+0xA850 result write occurs.

### True branch — exactly one alive/entered non-ruined state

If GetAliveStateCount()==1, target6 lands on cmd6 opcode41 shared cursor advance; the second sequence is:
1. cmd7 tone-in.
2. cmd8 generalMessageScript for STATE_DATA[3], base26, first EventData argument1, same dynamic bytes [2,2,3,2,2,2,2].
3. cmd9 tone-out.
4. cmd10 waitScript value10 =20 Script/EventCtrl update calls.
5. cmd11 messageScript queues EventData tuple (2,0,0,0).
6. cmd12 sets group0 bit8 via EventFlag(0,8,1).
7. cmd13 another waitScript value10 =20 update calls.
8. cmd14 generalMessageScript selects STATE_DATA[0], base11, first EventData argument0. Dynamic bytes [0,0,1,0,1,1,1] yield field3 [0,5,11,15,25,30,35] for generalId0..6.
9. cmd15 gameEndScript(0) writes Game+0xA850=0 and clears the active/wait/deferred fields and all16 queued script entries.

### Source-specific order difference

Event3 is not byte-identical in operation order to event1/event2. In the successful branch:
- event1 and event2 set group0 bit9/bit10 before wait10 and messageScript;
- event3 performs wait10, then messageScript, then sets group0 bit8, then performs its second wait10.

The false branch still sets bit8 before ScriptFuncEnd. Preserve the true-branch order from the original stream; do not normalize it to the event1/event2 sequence.

### Confirmed / inferred / open

**Confirmed:** all16 wire/native strings, offsets, body bounds/hash and exact cursor end; selector4/state3 caller; GetAliveStateCount()==1 condition and branch target6; both branch sequences; state3/state0 dynamic messages; group0 bit8; wait and message tuples; conditional result0 write/ScriptStackClear; true-branch wait/message/flag ordering.

**Inferred only:** the three state2/state1/state3 records may be related result variants in a common one-alive-state branch family. Authored narrative labels are not established.

**Open:** runtime entry/ruin flags and selected branch; state3/state0 general IDs and localized text; group0 bit8 meaning; numeric result0 label; displayed Map ID.


## 24. Section25 — independent full-source replay and static closure

The original archive and extracted freemap.dat were reverified: archive SHA a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62; freemap SHA 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089. An independent record-length replay of all17 descriptors found no mismatches against the individual structural and event notes:
- all17 body cursors terminate exactly at the next descriptor;
- all per-event command counts, wire/native byte totals and native SHA-256 values match the structural table;
- aggregate total is197 commands,1,460 wire bytes,1,263 native bytes;
- final cursor is0x2421, exactly section25 size, with zero unconsumed bytes inside the section;
- every descriptor appearance +6=0.

The full17-row descriptor/body replay table is in FREEMAP_SECTION25_STRUCTURAL_NOTES.md under “Final independent source replay”. The event semantics are now covered for all records: events0–3 type4/selector4, event4 type4/selector5, event5 and events7–16 type2/selector4, event6 type1/deferred. Event1 and event2 use the same GetAliveStateCount()==1 gate but differ in selected STATE_DATA row and flag bit; event3 moves its true-branch set-bit operation after the message tuple. That source order is preserved.

**Static closure only:** live entry/ruin bytes, Sally-base caller eligibility and BASE_DATA+0x1C, deferred start transition, runtime general IDs and localized presentation, visible/audio output and numeric result labels remain Open. No live playthrough/runtime capture is claimed.

## 25. Confirmed / inferred / open

**Confirmed:** all section25 selector4/selector5 type4 callers; all eleven type2 callsites and their selectors; only DamageCalculate supplies selector4; all type2/selector4 descriptors map to BASE_DATA indices66,38,2,61; events5 and7–16 have complete native bodies/effects; event4 has complete91-command body/branch graph; event6's seven-command type1/deferred body; event0's seven-command selector4/state0 body, tone/generalMessage/flag/wait/message/result effects.

**Inferred only:** high/low count result pairs may represent paired notifications; event6's four numeric team values may encode faction groupings; event0's text/result may describe state0 completion. None of these authored narrative interpretations is established.

**Open:** runtime type2 caller reachability, actual BASE_DATA+0x1C values and incoming flags/team values; which event6 expression commands call BetrayFunc and actual Branch A/B/Sally path; actual RunStartScript transition; event0 runtime gates, generalId and localized dialogue; WinInfo/message dictionary and visible/audio output; displayed Map ID.

## 26. Next bounded native task

Begin the structural reverse-engineering of freemap.dat section24: independently derive its exact outer bounds and SHA from the original directory/preceding cursor, then decode its dimension/mode prefix and first chained cursor advances with the existing native parser. Record exact bytes and keep displayed Map ID unknown until separately verified.
