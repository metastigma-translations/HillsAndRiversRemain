# freemap.dat section26 — native callers and startup lifecycle

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section26 / zero-based index25; section bounds [0x33776,0x35A22); section SHA-256 3f9125da26fd8ffc6f563c8a2e2e3fadc2c2a29d1f63f7d7e61412bff55a6818.
- Directory and all seven descriptor byte ranges remain in FREEMAP_SECTION26_STRUCTURAL_NOTES.md.
- The section number is not assigned a displayed Map ID.

## 1. Paired ARMv6/ARMv7 caller matrix

| Event | Type | Selector | Descriptor +19..+20 | Caller / scheduler | Exact match |
|---:|---:|---:|---|---|---|
| 0 | 4 | 1 | signed BE16 0x001D | Scene::Game::turnEnd() → EventCheck(4,1,0,0) | pre-increment Game+0xA7F8 == 29 |
| 1 | 0 | 0 | 0,0 | LoadMapEvent() → EventDataInit(1) → ReserveScript(1) | +6=0 appearance gate; direct-active path if +0x108=-1 |
| 2 | 4 | 4 | 0 | Scene::Game::SetGameEnd() → EventCheck(4,4,state0,0) | selector4 signed-byte equality |
| 3 | 4 | 4 | 2 | Scene::Game::SetGameEnd() → EventCheck(4,4,state2,0) | selector4 signed-byte equality |
| 4 | 4 | 4 | 1 | Scene::Game::SetGameEnd() → EventCheck(4,4,state1,0) | selector4 signed-byte equality |
| 5 | 1 | 0 | 0,0 | LoadMapEvent() → EventDataInit(5) → Script+0x118 | +6=0 appearance gate; deferred slot |
| 6 | 4 | 5 | 4 | Scene::Game::SetBaseUser() → EventCheck(4,5,newOwner,0) | valid BASE_DATA and oldOwner != newOwner; selector5 wildcard +19=4 |

All section26 descriptors have appearance byte +6 equal to zero; their IsEventAppear branch therefore succeeds whenever the relevant EventDataInit/EventCheck path examines them. Descriptor index order alone is not interpreted as event execution order.

### Selector1 — turnEnd event0

Both executable slices call the Game wrapper with EventCheck(4,1,0,0) before incrementing Game+0xA7F8:
- ARMv7 call site: 0x1D550;
- ARMv6 call site: 0x1E1F0.

Selector1 reads the signed BE16 at descriptor +19..+20. It passes when that value equals the current pre-increment turn count, or when it is sentinel 0x270F. Section26 event0 stores 00 1D (29), so its predicate is getTurnCount()==29 at the call.

### Selector4 — SetGameEnd events2/3/4

Paired ARMv6/ARMv7 SetGameEnd code scans state slots0..3. For each state i, the calls are reached only if:
1. the Game+0xA7EC entry bit for i is set;
2. Game+0xA810[i] is zero (isRuinState(i)==false);
3. GetSoldier(i)==0.

It then writes Game+0xA810[i]=1 before issuing:
- selector4: EventCheck(4,4,i,0);
- selector7: EventCheck(4,7,i,0).

The third argument is the state index; the fourth is the zero GetSoldier(i) result. Selector4 compares signed descriptor byte +19 to argument3. Thus event2 (+19=0) maps to state0, event3 (+19=2) to state2, and event4 (+19=1) to state1.

Paired selector4 call sites (ARMv7 / ARMv6):
- state0: 0x15D1C / 0x16830;
- state1: 0x15DA0 / 0x168B4;
- state2: 0x15E28 / 0x1693C;
- state3: 0x15EB0 / 0x169C4.

### Selector5 — SetBaseUser event6

Both slices first require a valid BASE_DATA row (base_type_index != -1), then compare its current owner at BASE_DATA+0x04 with the proposed newOwner. Only on a real difference do they call EventCheck, and this occurs before the later owner-field store:
- ARMv7: SetBaseUser entry 0x2CE2C, EventCheck 0x2CF38, owner store 0x2D120;
- ARMv6: entry 0x2DDA4, EventCheck 0x2DEB0, owner store 0x2E098.

The exact tuple is EventCheck(4,5,newOwner,0). Selector5 reads signed descriptor byte +19; value4 is an unconditional wildcard for this selector. It does not read descriptor byte+20. Section26 event6 is therefore selected for any new owner value when a valid base actually changes owner. The normal EventCheck hasWinner() gate still applies before reservation.

## 2. LoadMapEvent scheduling and corrected ReserveScript semantics

Both architectures decode the event records, then:
1. call ScriptStackClear (ARMv7 0x741D0, ARMv6 0x75A14);
2. write -1 to Script+0x11C;
3. call ScriptInit (ARMv7 0x741E4, ARMv6 0x75A28);
4. iterate event indices and call EventDataInit (ARMv7 call site 0x74324, ARMv6 0x75B68).

ScriptStackClear sets active event Script+0x108, cursor Script+0x10C, wait/control Script+0x110 and deferred slot Script+0x118 to -1, and clears all sixteen queue slots at Script+0xC8..+0x104 to -1.

### Type0 — EventDataInit invokes ReserveScript, but not always the queue

EventDataInit sees event1's type byte0 and calls IsEventAppear. Since descriptor+6=0, it calls ReserveScript(1). The distinction is in ReserveScript:

- When Script+0x108 already contains an active event, ReserveScript scans the sixteen slots at +0xC8 and writes the new event index into the first slot whose value is -1. It does not compare the incoming index against occupied indices; there is no duplicate-index guard in this path.
- When Script+0x108 == -1, it takes a direct-activation branch instead of touching the queue. The shared active initialization sets Script+0x10C=0, +0x110=-1, +0x11C=-1 and +0x108=eventIndex. Paired ARMv7/ARMv6 common initialization ranges are 0x70C5C–0x70C80 / 0x72484–0x724A8; the no-active branch reaches them from 0x70BBC / 0x723E4.

Because LoadMapEvent has just called ScriptStackClear, the first appearing type0 descriptor in the descriptor loop becomes the active event directly. In section26 that is event1. This corrects the former generic description which said every type0 event was inserted into the 16-slot queue. Direct activation does not dispatch the nested commands inline in EventDataInit; ordinary Script/EventCtrl processing dispatches them later.

### Type1 — EventDataInit stores a deferred event index

For type1, EventDataInit calls IsEventAppear and, when true, stores the current event index to Script+0x118:
- ARMv7 store: 0x73F44;
- ARMv6 store: 0x75788.

Section26 event5 passes the appearance gate and stores index5. RunStartScript later reads +0x118, passes that index to ReserveScript, clears +0x118 and sets Script+0xB48. Whether the resulting reservation becomes active directly or enters the 16-slot queue depends on whether another event is active at that transition.

## 3. Section26's concrete BASE_DATA → event0 → event6 link

### Initial source records

The 100 BASE_DATA input records start at section offset 0x1F; record index i starts at 0x1F + 14*i. Two relevant original 14-byte records are:

| BASE_DATA index | Section offset | File offset | Original 14-byte record | base_type | owner | neutral soldier count |
|---:|---:|---:|---|---:|---:|---:|
| 8 | 0x008F | 0x33805 | 00 FF 05 FF 12 07 FF 00 00 00 00 00 00 00 | 0 | -1 | 5 |
| 80 | 0x047F | 0x33BF5 | 00 FF 05 46 FF FF 51 00 00 00 00 00 00 00 | 0 | -1 | 5 |

Record byte0 becomes BASE_DATA+0 base_type_index; byte1 becomes BASE_DATA+4 owner_state_index; byte2 seeds the neutral soldier slot at BASE_DATA+0x18. Both entries are valid type0 bases, initially neutral, with five neutral soldiers.

### Event1 type0 — initial removal of those two bases

Event1 command stream is section-relative [0x1DCB,0x1DD5), file [0x35541,0x3554B), with two commands:

| Cmd | Section offset | File offset | Wire | Native string | Effect |
|---:|---:|---:|---|---|---|
| 0 | 0x1DCB | 0x35541 | 09 03 FF 50 FF | 09 FF 50 FF | opcode9 writes base_type_index=-1 to BASE_DATA[80] |
| 1 | 0x1DD0 | 0x35546 | 09 03 FF 08 FF | 09 FF 08 FF | opcode9 writes base_type_index=-1 to BASE_DATA[8] |

Opcode9 setBaseTypeScript resolves the explicit index because command byte+1 is -1; byte+3=-1 selects its cleanup path. This is the initial removal of these two otherwise-valid neutral slots from the active map state.

### Event0 selector1 / turn29 — restore and change both owners

Event0 command stream is section-relative [0x1D6D,0x1DAB), file [0x354E3,0x35521), nine commands:

| Cmd | Section offset | File offset | Wire | Native string | Confirmed operation |
|---:|---:|---:|---|---|---|
| 0 | 0x1D6D | 0x354E3 | 09 03 FF 50 00 | 09 FF 50 00 | set BASE_DATA[80].base_type_index=0 |
| 1 | 0x1D72 | 0x354E8 | 0B 04 FF 50 00 00 | 0B FF 50 00 00 | setBaseUserScript: BASE_DATA[80] → owner0 |
| 2 | 0x1D78 | 0x354EE | 0A 05 FF 50 00 1E 00 | 0A FF 50 00 1E 00 | set BASE_DATA[80] soldier value30 |
| 3 | 0x1D7F | 0x354F5 | 1A 07 01 00 08 01 01 01 00 | 1A 01 00 08 01 01 01 00 | mapWriteScript → Game::mapReWrite(0,8) |
| 4 | 0x1D88 | 0x354FE | 09 03 FF 08 00 | 09 FF 08 00 | set BASE_DATA[8].base_type_index=0 |
| 5 | 0x1D8D | 0x35503 | 0B 04 FF 08 00 00 | 0B FF 08 00 00 | setBaseUserScript: BASE_DATA[8] → owner0 |
| 6 | 0x1D93 | 0x35509 | 0A 05 FF 08 00 1E 00 | 0A FF 08 00 1E 00 | set BASE_DATA[8] soldier value30 |
| 7 | 0x1D9A | 0x35510 | 1A 07 01 08 00 01 01 01 00 | 1A 01 08 00 01 01 01 00 | mapWriteScript → Game::mapReWrite(8,0) |
| 8 | 0x1DA3 | 0x35519 | 00 06 E3 5B 02 00 01 00 | 00 E3 5B 02 00 01 00 | messageScript; numeric EventData operands retained without a player-facing label |

The mapReWrite arguments are read at native string offsets +2/+3. Thus command3 passes (0,8), while command7 passes (8,0); these are not the same pair. The prior shorthand that described both operations as (8,0) is corrected here. The exact visual consequence of scenario26's two numeric pairs is not inferred.

Opcode11 setBaseUserScript resolves the explicit BASE_DATA index because byte+1=-1. It reads the current neutral soldier value (5), calls AddSoldier(baseIndex,newOwner,currentSoldierValue), then calls SetBaseUser(baseIndex,newOwner). Byte+4=0 only prevents the optional head-base assignment; it does not skip SetBaseUser. Since each row is valid after its immediately preceding opcode9 restoration and old owner=-1 differs from new owner0, both opcode11 commands trigger EventCheck(4,5,0,0) before the owner store. Both therefore match section26 event6's selector5 wildcard (+19=4).

### Reservation consequence

The event0 selector1 script is active while its commands execute. Each of its two SetBaseUser calls can therefore place event index6 into the ordinary 16-slot pending queue. ReserveScript has no duplicate-index guard: if at least two slots are free, the two calls occupy two separate free slots. This is a static queue-capability result, conditional on queue capacity; no live queue snapshot or claim that both copies were actually executed is made.


## 4. Event6 — complete 99-command type4/selector5 source trace

### Source table and cursor replay

- Descriptor: section offset `0x1F93`, file offset `0x35709`; raw descriptor bytes are retained in the structural inventory. Type4, selector5, signed +19=4 wildcard, appearance +6=0, nested count99.
- Body interval: section-relative `[0x1FB3,0x22AC)`; absolute file interval `[0x35729,0x35A22)`.
- Each table row gives the original wire record (marker, one-byte payload length, payload) and the native string (marker+payload after removing the length byte). All99 length bytes are reconstructed from the native string sizes and chain contiguously from 0x1FB3 to the exclusive boundary 0x22AC.
- Wire bytes: 761. Native command-string bytes: 662. Native concatenation SHA-256: `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.

| Cmd | Section offset | File offset | Wire record | Native string |
|---:|---:|---:|---|---|
| 0 | `0x1FB3` | `0x35729` | `29 00` | `29` |
| 1 | `0x1FB5` | `0x3572B` | `25 0D 00 00 62 01 00 00 04 00 00 00 00 00 11` | `25 00 00 62 01 00 00 04 00 00 00 00 00 11` |
| 2 | `0x1FC4` | `0x3573A` | `29 00` | `29` |
| 3 | `0x1FC6` | `0x3573C` | `25 06 05 00 0E 00 00 00` | `25 05 00 0E 00 00 00` |
| 4 | `0x1FCE` | `0x35744` | `25 06 01 00 0E 00 07 80` | `25 01 00 0E 00 07 80` |
| 5 | `0x1FD6` | `0x3574C` | `25 06 01 00 0E 00 0E 80` | `25 01 00 0E 00 0E 80` |
| 6 | `0x1FDE` | `0x35754` | `25 0D 00 00 08 01 00 01 04 00 00 00 00 00 20` | `25 00 00 08 01 00 01 04 00 00 00 00 00 20` |
| 7 | `0x1FED` | `0x35763` | `26 02 00 0E` | `26 00 0E` |
| 8 | `0x1FF1` | `0x35767` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 9 | `0x1FFA` | `0x35770` | `01 0C 3D A9 00 00 01 01 01 01 00 01 01 01` | `01 3D A9 00 00 01 01 01 01 00 01 01 01` |
| 10 | `0x2008` | `0x3577E` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 11 | `0x2011` | `0x35787` | `04 04 00 00 0E 01` | `04 00 00 0E 01` |
| 12 | `0x2017` | `0x3578D` | `04 04 00 00 15 00` | `04 00 00 15 00` |
| 13 | `0x201D` | `0x35793` | `26 02 00 61` | `26 00 61` |
| 14 | `0x2021` | `0x35797` | `29 00` | `29` |
| 15 | `0x2023` | `0x35799` | `25 06 05 00 1A 03 00 00` | `25 05 00 1A 03 00 00` |
| 16 | `0x202B` | `0x357A1` | `25 06 01 00 1A 00 08 80` | `25 01 00 1A 00 08 80` |
| 17 | `0x2033` | `0x357A9` | `25 06 01 00 1A 00 0F 80` | `25 01 00 1A 00 0F 80` |
| 18 | `0x203B` | `0x357B1` | `25 0D 00 00 14 01 00 04 04 00 00 00 00 00 20` | `25 00 00 14 01 00 04 04 00 00 00 00 00 20` |
| 19 | `0x204A` | `0x357C0` | `26 02 00 1A` | `26 00 1A` |
| 20 | `0x204E` | `0x357C4` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 21 | `0x2057` | `0x357CD` | `01 0C 3D A9 00 03 01 01 01 01 00 01 01 01` | `01 3D A9 00 03 01 01 01 01 00 01 01 01` |
| 22 | `0x2065` | `0x357DB` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 23 | `0x206E` | `0x357E4` | `04 04 00 00 0F 01` | `04 00 00 0F 01` |
| 24 | `0x2074` | `0x357EA` | `04 04 00 00 16 00` | `04 00 00 16 00` |
| 25 | `0x207A` | `0x357F0` | `26 02 00 61` | `26 00 61` |
| 26 | `0x207E` | `0x357F4` | `29 00` | `29` |
| 27 | `0x2080` | `0x357F6` | `25 06 05 00 26 02 00 00` | `25 05 00 26 02 00 00` |
| 28 | `0x2088` | `0x357FE` | `25 06 01 00 26 00 09 80` | `25 01 00 26 00 09 80` |
| 29 | `0x2090` | `0x35806` | `25 06 01 00 26 00 10 80` | `25 01 00 26 00 10 80` |
| 30 | `0x2098` | `0x3580E` | `25 0D 00 00 20 01 00 03 04 00 00 00 00 00 20` | `25 00 00 20 01 00 03 04 00 00 00 00 00 20` |
| 31 | `0x20A7` | `0x3581D` | `26 02 00 26` | `26 00 26` |
| 32 | `0x20AB` | `0x35821` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 33 | `0x20B4` | `0x3582A` | `01 0C 3D A9 00 02 01 01 01 01 00 01 01 01` | `01 3D A9 00 02 01 01 01 01 00 01 01 01` |
| 34 | `0x20C2` | `0x35838` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 35 | `0x20CB` | `0x35841` | `04 04 00 00 10 01` | `04 00 00 10 01` |
| 36 | `0x20D1` | `0x35847` | `04 04 00 00 17 00` | `04 00 00 17 00` |
| 37 | `0x20D7` | `0x3584D` | `26 02 00 61` | `26 00 61` |
| 38 | `0x20DB` | `0x35851` | `29 00` | `29` |
| 39 | `0x20DD` | `0x35853` | `25 06 05 00 32 02 00 00` | `25 05 00 32 02 00 00` |
| 40 | `0x20E5` | `0x3585B` | `25 06 01 00 32 00 0A 80` | `25 01 00 32 00 0A 80` |
| 41 | `0x20ED` | `0x35863` | `25 06 01 00 32 00 11 80` | `25 01 00 32 00 11 80` |
| 42 | `0x20F5` | `0x3586B` | `25 0D 00 00 2C 01 00 02 04 00 00 00 00 00 20` | `25 00 00 2C 01 00 02 04 00 00 00 00 00 20` |
| 43 | `0x2104` | `0x3587A` | `26 02 00 32` | `26 00 32` |
| 44 | `0x2108` | `0x3587E` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 45 | `0x2111` | `0x35887` | `01 0C 3D A9 00 01 01 01 01 01 00 01 01 01` | `01 3D A9 00 01 01 01 01 01 00 01 01 01` |
| 46 | `0x211F` | `0x35895` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 47 | `0x2128` | `0x3589E` | `04 04 00 00 11 01` | `04 00 00 11 01` |
| 48 | `0x212E` | `0x358A4` | `04 04 00 00 18 00` | `04 00 00 18 00` |
| 49 | `0x2134` | `0x358AA` | `26 02 00 61` | `26 00 61` |
| 50 | `0x2138` | `0x358AE` | `29 00` | `29` |
| 51 | `0x213A` | `0x358B0` | `25 06 05 00 3E 00 00 00` | `25 05 00 3E 00 00 00` |
| 52 | `0x2142` | `0x358B8` | `25 06 01 00 3E 00 07 80` | `25 01 00 3E 00 07 80` |
| 53 | `0x214A` | `0x358C0` | `25 06 01 00 3E 00 15 80` | `25 01 00 3E 00 15 80` |
| 54 | `0x2152` | `0x358C8` | `25 0D 00 00 38 01 00 01 05 00 00 00 00 00 04` | `25 00 00 38 01 00 01 05 00 00 00 00 00 04` |
| 55 | `0x2161` | `0x358D7` | `26 02 00 3E` | `26 00 3E` |
| 56 | `0x2165` | `0x358DB` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 57 | `0x216E` | `0x358E4` | `01 0C 4B A9 00 00 01 02 02 02 02 02 02 00` | `01 4B A9 00 00 01 02 02 02 02 02 02 00` |
| 58 | `0x217C` | `0x358F2` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 59 | `0x2185` | `0x358FB` | `04 04 00 00 0E 00` | `04 00 00 0E 00` |
| 60 | `0x218B` | `0x35901` | `04 04 00 00 15 01` | `04 00 00 15 01` |
| 61 | `0x2191` | `0x35907` | `26 02 00 61` | `26 00 61` |
| 62 | `0x2195` | `0x3590B` | `29 00` | `29` |
| 63 | `0x2197` | `0x3590D` | `25 06 05 00 4A 03 00 00` | `25 05 00 4A 03 00 00` |
| 64 | `0x219F` | `0x35915` | `25 06 01 00 4A 00 08 80` | `25 01 00 4A 00 08 80` |
| 65 | `0x21A7` | `0x3591D` | `25 06 01 00 4A 00 16 80` | `25 01 00 4A 00 16 80` |
| 66 | `0x21AF` | `0x35925` | `25 0D 00 00 44 01 00 04 05 00 00 00 00 00 04` | `25 00 00 44 01 00 04 05 00 00 00 00 00 04` |
| 67 | `0x21BE` | `0x35934` | `26 02 00 4A` | `26 00 4A` |
| 68 | `0x21C2` | `0x35938` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 69 | `0x21CB` | `0x35941` | `01 0C 4B A9 00 03 01 02 02 02 02 02 02 00` | `01 4B A9 00 03 01 02 02 02 02 02 02 00` |
| 70 | `0x21D9` | `0x3594F` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 71 | `0x21E2` | `0x35958` | `04 04 00 00 0F 00` | `04 00 00 0F 00` |
| 72 | `0x21E8` | `0x3595E` | `04 04 00 00 16 01` | `04 00 00 16 01` |
| 73 | `0x21EE` | `0x35964` | `26 02 00 61` | `26 00 61` |
| 74 | `0x21F2` | `0x35968` | `29 00` | `29` |
| 75 | `0x21F4` | `0x3596A` | `25 06 05 00 56 02 00 00` | `25 05 00 56 02 00 00` |
| 76 | `0x21FC` | `0x35972` | `25 06 01 00 56 00 09 80` | `25 01 00 56 00 09 80` |
| 77 | `0x2204` | `0x3597A` | `25 06 01 00 56 00 17 80` | `25 01 00 56 00 17 80` |
| 78 | `0x220C` | `0x35982` | `25 0D 00 00 50 01 00 03 05 00 00 00 00 00 04` | `25 00 00 50 01 00 03 05 00 00 00 00 00 04` |
| 79 | `0x221B` | `0x35991` | `26 02 00 56` | `26 00 56` |
| 80 | `0x221F` | `0x35995` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 81 | `0x2228` | `0x3599E` | `01 0C 4B A9 00 02 01 02 02 02 02 02 02 00` | `01 4B A9 00 02 01 02 02 02 02 02 02 00` |
| 82 | `0x2236` | `0x359AC` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 83 | `0x223F` | `0x359B5` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 84 | `0x2245` | `0x359BB` | `04 04 00 00 17 01` | `04 00 00 17 01` |
| 85 | `0x224B` | `0x359C1` | `26 02 00 61` | `26 00 61` |
| 86 | `0x224F` | `0x359C5` | `29 00` | `29` |
| 87 | `0x2251` | `0x359C7` | `25 06 05 00 61 01 00 00` | `25 05 00 61 01 00 00` |
| 88 | `0x2259` | `0x359CF` | `25 06 01 00 61 00 0A 80` | `25 01 00 61 00 0A 80` |
| 89 | `0x2261` | `0x359D7` | `25 06 01 00 61 00 18 80` | `25 01 00 61 00 18 80` |
| 90 | `0x2269` | `0x359DF` | `25 0D 00 00 5C 01 00 02 05 00 00 00 00 00 04` | `25 00 00 5C 01 00 02 05 00 00 00 00 00 04` |
| 91 | `0x2278` | `0x359EE` | `26 02 00 61` | `26 00 61` |
| 92 | `0x227C` | `0x359F2` | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` |
| 93 | `0x2285` | `0x359FB` | `01 0C 4B A9 00 01 01 02 02 02 02 02 02 00` | `01 4B A9 00 01 01 02 02 02 02 02 02 00` |
| 94 | `0x2293` | `0x35A09` | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` |
| 95 | `0x229C` | `0x35A12` | `04 04 00 00 10 00` | `04 00 00 10 00` |
| 96 | `0x22A2` | `0x35A18` | `04 04 00 00 18 01` | `04 00 00 18 01` |
| 97 | `0x22A8` | `0x35A1E` | `29 00` | `29` |
| 98 | `0x22AA` | `0x35A20` | `2A 00` | `2A` |

### Opcode census and command classes

| Opcode | Handler | Count |
|---:|---|---:|
| 1 | generalMessageScript | 8 |
| 4 | flagScript | 16 |
| 22 | toneScript | 16 |
| 37 | ifScript | 33 |
| 38 | gotoScript | 15 |
| 41 | shared command-cursor advance | 10 |
| 42 | ScriptFuncEnd | 1 |
| **Total** | | **99** |

The 94 native command strings outside indexes1,6,18,30,42 are byte-identical by index to section28 event4 and section29 event5. The five section26-specific literals are:
- command1: 0x11 (17), neutral-base count;
- commands6,18,30,42: 0x20 (32), per-state base counts.

No other branch operand, gate bit, state selector, tone/message argument, flag mutation or terminal record differs from the common 99-command graph.

### Confirmed branch graph

ConditionCheck category0 evaluates B op A. These category0 commands use expression type1 and operator4, so the literal is compared as the left operand: literal <= counter. Consequently:
- command1 tests GetNeutralBaseCount() >= 17; true branches directly to command98 (ScriptFuncEnd).
- command6 tests GetBaseCount(0) >= 32; true branches to command8; false falls through command7's goto to command14.
- command18 tests GetBaseCount(3) >= 32; true branches to command20; false falls through command19's goto to command26.
- command30 tests GetBaseCount(2) >= 32; true branches to command32; false falls through command31's goto to command38.
- command42 tests GetBaseCount(1) >= 32; true branches to command44; false falls through command43's goto to command50.

If neutralBaseCount is below17, the candidate scan proceeds in high-count order states0,3,2,1. A candidate is eligible only when its entry-state predicate passes and both associated group0 flag bits are clear. A base count at or above32 enters the candidate's tone/message/flag body; otherwise the explicit goto advances to the next candidate.

| Candidate | Gate window | Entry-state predicate | Group0 bits (both must be clear) | Count predicate | Message state | Successful flag writes |
|---|---:|---|---|---|---:|---|
| High A | 3–13 | state0 entered | 7,14 | GetBaseCount(0) >= 32 | 0 | set14; clear21 |
| High B | 15–25 | state3 entered | 8,15 | GetBaseCount(3) >= 32 | 3 | set15; clear22 |
| High C | 27–37 | state2 entered | 9,16 | GetBaseCount(2) >= 32 | 2 | set16; clear23 |
| High D | 39–49 | **state2 entered** | 10,17 | GetBaseCount(1) >= 32 | 1 | set17; clear24 |

If no high-count candidate is selected, the low-count scan uses the same state priority0,3,2,1. Each candidate again requires its entry-state predicate and two clear group0 bits. The low threshold is <=4 for every state.

| Candidate | Gate window | Entry-state predicate | Group0 bits (both must be clear) | Count predicate | Message state | Successful flag writes |
|---|---:|---|---|---|---:|---|
| Low A | 51–61 | state0 entered | 7,21 | GetBaseCount(0) <= 4 | 0 | clear14; set21 |
| Low B | 63–73 | state3 entered | 8,22 | GetBaseCount(3) <= 4 | 3 | clear15; set22 |
| Low C | 75–85 | state2 entered | 9,23 | GetBaseCount(2) <= 4 | 2 | clear16; set23 |
| Low D | 87–97 | state1 entered | 10,24 | GetBaseCount(1) <= 4 | 1 | **clear16**; set24 |

The per-candidate condition/goto target structure is:
- High A: state/flag skips go to13; count cmd6 true→8, false cmd7→14.
- High B: skips→25; cmd18 true→20, false cmd19→26.
- High C: skips→37; cmd30 true→32, false cmd31→38.
- High D: skips→49; cmd42 true→44, false cmd43→50.
- Low A: skips→61; cmd54 true→56, false cmd55→62.
- Low B: skips→73; cmd66 true→68, false cmd67→74.
- Low C: skips→85; cmd78 true→80, false cmd79→86.
- Low D: skips→97; cmd90 true→92, false cmd91→98.

A successful presentation body always jumps to common command97 (opcode41 shared cursor advance), then command98 (opcode42 ScriptFuncEnd). Thus no later candidate is evaluated after a successful candidate. If no candidate passes, the final low-D failure path also reaches cmd97/cmd98. For any one state, counts5..31 pass neither its high predicate >=32 nor its low predicate <=4.

### Tone, dynamic general-message and flag semantics

- The 16 opcode22 commands form eight tone-in/out pairs. Each uses duration6 ToneFunc update calls, RGB=(0,0,0), maximum alpha128 and wait flag1. Direction1 fades in; direction0 fades out and disables the overlay at completion. No wall-clock duration is inferred.
- Eight opcode1 generalMessageScript commands occur at indexes9,21,33,45,57,69,81,93. High-pass message base byte is61; low-pass message base byte is75. Selected STATE_DATA indexes in each pass are0,3,2,1.
- The generalMessage handler reads generalId from selected STATE_DATA+0x14 and submits the dynamic tuple:
  `addEventText(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId])`.
  The generalOffset table is `[0,5,10,15,24,29,34,20,21,22,23,22]`. Runtime generalId values and localized strings remain Open.
- All sixteen opcode4 flag commands use group0 (Script+0x14), the 256-bit flag array. They do not invoke the group2-specific SaveData::Skip persistence tail.

### Exact source asymmetries — preserve, do not normalize

1. **High D entry-state/count mismatch:** command39 checks isEntryState(2)==0, while command42 checks GetBaseCount(1)>=32 and command45 selects STATE_DATA[1] for the general message. This is the original source/data combination; do not normalize the entry-state index to1.
2. **Low D flag-write mismatch:** command95 clears group0 bit16, while High D sets bit17 and clears bit24. The preceding low candidates clear their matching high-result bits14,15,16; Low D instead repeats bit16 rather than clearing17. Preserve this source byte.

The first-pass gate bits7–10 are not written by this event. All flags remain numeric; the archive/binary do not establish player-facing names for them.

### Confirmed / inferred / open

**Confirmed:** all99 original wire/native records and exact bounds; each wire-length reconstruction; absolute offsets; native concatenation SHA; exact five threshold differences; full branch graph and targets; all eight candidates, state/flag gates, dynamic message arguments, tone settings, flag writes, common exit and both source asymmetries. The branch graph is identical to section28 event4 and section29 event5 wherever native strings are identical.

**Inferred only:** the high/low passes may be paired count-state notifications because their flag writes partly complement one another. The authored narrative/purpose is not established.

**Open:** runtime neutral/base counts, entry bits and group0 flags; which block is selected during play; actual generalId values/localized text; live queue occupancy and whether both event6 reservations from event0 are later executed; user-facing meaning of group0 bits7–24.

## 5. Confirmed / inferred / open

- Descriptor: event index6 at section offset 0x1F93 / file offset 0x35709; type4, selector5, +19=4 wildcard; 99 nested commands.
- Command stream: section-relative [0x1FB3,0x22AC); file interval [0x35729,0x35A22); 761 wire bytes, 662 native command-string bytes.
- Concatenated native string SHA-256: c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8.
- A direct original-byte comparison against section28 event4 and section29 event5 shows exactly five differing native command strings. The other94 are byte-identical by command index.

| Command | Section26 literal | Section28 literal | Section29 literal | Confirmed section26 predicate |
|---:|---:|---:|---:|---|
| 1 | 17 | 14 | 15 | GetNeutralBaseCount() >= 17 |
| 6 | 32 | 21 | 25 | GetBaseCount(0) >= 32 |
| 18 | 32 | 21 | 25 | GetBaseCount(3) >= 32 |
| 30 | 32 | 21 | 25 | GetBaseCount(2) >= 32 |
| 42 | 32 | 21 | 25 | GetBaseCount(1) >= 32 |

The remaining command bytes, including all low-count tests GetBaseCount(state) <= 4, all gate-bit operands, tone/message settings, state selectors, gotos and final command records, match the section28/29 common body. Full independent section26 source table and the detailed branch map are the next checkpoint.

## 5. Confirmed / inferred / open

**Confirmed:** all section26 type4 caller tuples above; LoadMapEvent/EventDataInit type0 and type1 handling; ReserveScript direct-active and queue branches; exact BASE_DATA[8]/[80] bytes; exact event0 and event1 command streams and offsets; the two distinct mapReWrite argument pairs; each of the two event0 owner changes matches event6; event6 all99 source records, bounds, hashes, thresholds, branch graph and source asymmetries.

**Inferred / conditional:** when both SetBaseUser calls occur while event0 is active and at least two queue entries are free, event index6 is stored twice as two separate queue entries. No live queue state is claimed.

**Open:** exact selected runtime branch and base counts; actual queue occupancy and whether both copies are reached; type1 event5 presentation; display names and narrative interpretation of numeric event, result, flag and map-rewrite operands.

## 6. Next bounded native task

Recheck section26's complete 99-command table against the original DAT bytes and paired ARMv6/ARMv7 handlers, then continue with the next untraced native section selected by the current handoff. Preserve source-specific thresholds and both source asymmetries; do not normalize.
