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

## 4. Event6 body — identity and initial source-diff facts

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

**Confirmed:** all section26 type4 caller tuples above; LoadMapEvent/EventDataInit type0 and type1 handling; ReserveScript direct-active and queue branches; exact BASE_DATA[8]/[80] bytes; exact event0 and event1 command streams and offsets; the two distinct mapReWrite argument pairs; each of the two event0 owner changes matches event6; event6 exact bounds, 99-command count, byte totals, native SHA and five section-specific thresholds.

**Inferred / conditional:** when both SetBaseUser calls occur while event0 is active and at least two queue entries are free, event index6 is stored twice as two separate queue entries. No live queue state is claimed.

**Open:** event6's complete per-command source-byte table and full branch targets; exact selected runtime branch and base counts; actual queue occupancy; type1 event5 presentation; display names and narrative interpretation of numeric event, result, flag and map-rewrite operands.

## 6. Next bounded native task

Complete event6's 99-command original wire/native table; replay all wire lengths to the exact section boundary; map all branch targets and shared handler semantics against paired ARMv6/ARMv7 code. Preserve source-specific thresholds and both source asymmetries; do not normalize.
