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

## 3. Confirmed / inferred / open

**Confirmed:** all section25 selector4 and selector5 caller mappings; exact SetGameEnd and SetBaseUser EventCheck argument tuples; event4 descriptor bytes and exact body bounds/hash; 82/91 source-identical command strings; nine changed command indexes and their literal thresholds as raw values.

**Inferred pending full branch trace:** because the nine changed strings are the first/global and four high/four low category-0 count predicates in the same common 91-command layout as section27 event1, the thresholds likely alter the same global/high/low selection logic. The actual branch graph and candidate action semantics are not considered closed until all91 records are decoded and replayed.

**Open:** exact section25 event4 command source table, full branch targets, all runtime count/flag values, actual selected presentation, type2 event callers and predicates, type1 event6 presentation, localized generalId resolution, visible/audio result and displayed Map ID.

## 4. Next bounded native task

Decode all91 original section25 event4 wire/native records, replay their offsets to 0x2154, map ConditionCheck predicates and ifScript target arithmetic, compare the 82 common strings with section27 event1, and document the complete section25 branch graph and any source asymmetries. Do not copy a common branch graph without verifying section25's own raw bytes.
