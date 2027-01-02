# Map 32 triggered-event native trace

Source asset: original `freemap.dat`, 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`. This note supplements section 5 of `FREEMAP_STARTUP_EVENT_TRACE_NOTES.md`. It keeps descriptor fields, EventCheck arguments and command effects separate. All numeric labels are native values; no player-facing names are inferred.

## 1. Type-2 records: base damage / base-state trigger

### 1.1 Caller and match semantics

**Confirmed caller:** `Scene::Game::DamageCalculate(int)` calls `Game::EventCheck(2,4,baseIndex,oldBaseField)`:
- ARMv7 call PC `0x2EB90`;
- ARMv6 call PC `0x2FB3C`.

Before the call, the routine loads `BASE_DATA[baseIndex]+0x1C` and passes it as the fourth argument. Immediately after the call it stores `-1` back into the same field:
- ARMv7 reset sequence `0x2EB94–0x2EB9C`;
- ARMv6 `0x2FB40–0x2FB48`.

Therefore the event predicate sees the pre-reset value, not the later `-1`. Its player-facing/native semantic name is **Open**.

The type-2 CheckBaseEvent path uses descriptor +18 as the selector and +19 as an auxiliary-value filter: +19 equal to 4 is wildcard; otherwise it must equal the fourth EventCheck argument. The same path converts a base row index to the map grid point:
`x = 3 * (baseIndex % 10) + 1`
`y = 3 * trunc(baseIndex / 10) + 1`

### 1.2 Two map-32 records

| Event index | Descriptor section/file offset | Raw descriptor | Grid rectangle (+2..+5) | Appearance predicate | +18 | +19 | Commands |
|---:|---|---|---|---|---:|---:|---:|
| 10 | `0x1DC9 / 0x434BA` | `080204040101010100000000000000000000040000000000000000000000` | `(4,4,1,1)` | EventFlag group0 bit0 expected clear | 4 | 0 | 9 |
| 11 | `0x1E21 / 0x43512` | `090210040101010100050000000000000000040000000000000000000000` | `(16,4,1,1)` | EventFlag group0 bit5 expected clear | 4 | 0 | 9 |

The rectangles match only:
- Event10: base index 11 → grid point (4,4).
- Event11: base index 15 → grid point (16,4).

The category-1 appearance condition decodes descriptor +8..+9 as a bit index and descriptor +10 low seven bits as group; the high bit of +10 is the expected bit state. These two records therefore check **group 0**, bits 0 and 5, expected clear. The group is zero, not four.

Both records also require the old `BASE_DATA+0x1C` fourth argument to equal zero. A match therefore requires the correct base geometry, the respective group-0 bit clear, and the pre-reset field equal to zero.

### 1.3 Event10 — nine commands

Descriptor starts at section offset `0x1DC9`; nested commands start at `0x1DE9`.

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x1DE9` | `0C 0B 03 00 00 0C 02 FF` | opcode12 `baseChainScript`: source base11, direction3; target base12, direction2; signed byte +7 is -1 and selects the native ArmyArrival branch |
| 1 | `0x1DF2` | `1A 01 01 01 01 01 02 00` | opcode26 `mapWriteScript`, calls `Game::mapReWrite(1,1)` |
| 2 | `0x1DFB` | `1C 0A` | waitScript(10) |
| 3 | `0x1DFE` | `00 9A A9 00 23 01 07` | `addEventText(0,154,7,35)` |
| 4 | `0x1E06` | `1C 0A` | waitScript(10) |
| 5 | `0x1E09` | `00 98 5B 02 00 01 00` | `addEventText(2,152,0,0)` |
| 6 | `0x1E11` | `1C 0A` | waitScript(10) |
| 7 | `0x1E14` | `0A FF 0B 00 0A 01` | opcode10 `setBaseSoldierScript`: selector -1, explicit base11, value10, add flag set; calls AddSoldier(base11, current base owner,10) |
| 8 | `0x1E1B` | `04 00 00 00 01` | opcode4 sets EventFlag(group0,bit0,operation1) |

### 1.4 Event11 — nine commands

Descriptor starts at section offset `0x1E21`; commands start at `0x1E41`.

| Index | Section offset | Raw command | Native decode |
|---:|---:|---|---|
| 0 | `0x1E41` | `0C 0F 02 00 00 0E 03 FF` | opcode12 `baseChainScript`: source base15, direction2; target base14, direction3; signed byte +7 is -1 / ArmyArrival branch |
| 1 | `0x1E4A` | `1A 01 05 01 01 01 02 00` | opcode26 `mapWriteScript`, calls `Game::mapReWrite(5,1)` |
| 2 | `0x1E53` | `1C 0A` | waitScript(10) |
| 3 | `0x1E56` | `00 99 A9 00 23 01 07` | `addEventText(0,153,7,35)` |
| 4 | `0x1E5E` | `1C 0A` | waitScript(10) |
| 5 | `0x1E61` | `00 98 5B 02 00 01 00` | `addEventText(2,152,0,0)` |
| 6 | `0x1E69` | `1C 0A` | waitScript(10) |
| 7 | `0x1E6C` | `0A FF 0F 00 0A 01` | opcode10 `setBaseSoldierScript`: selector -1, explicit base15, value10, add flag set; calls AddSoldier(base15, current base owner,10) |
| 8 | `0x1E73` | `04 00 00 05 01` | opcode4 sets EventFlag(group0,bit5,operation1) |

### 1.5 Map-write handler is active on map 32

A prior assumption that these mapWrite commands were inert on map32 is **corrected** by the native function body.

- opcode26 handler is ARMv7 `0x6E468`; it forwards command bytes +2/+3 into `Game::mapReWrite(int,int)`.
- `Game::mapReWrite` dispatches on `Game+0xA7E0`. Map ID 32 selects the case at ARMv7 `0x352CC`.
- For `(1,1)`, the map32 case enters the first OverrideMapChip construction branch at `0x36794`.
- For `(5,1)`, it enters the second branch at `0x3683C`.
- Both branches call `Scene::OverrideMapChip::OverrideMapChip` and append the resulting object using `std::vector<Scene::OverrideMapChip>::push_back` at ARMv7 `0x355E8`, into the Game-owned vector at `Game+0xA3E0`.

**Confirmed:** both scripts add map-override-chip records; these opcode26 operations are not no-ops. The visual identity and precise rendered meaning of the two rectangles/textures remain **Open**. The descriptor coordinates/directions are retained numerically and are not given compass names.

The full baseChainScript native contract is in `docs/MAP_EVENT_NOTES.md` under opcode12; setBaseSoldierScript under opcode10. Here the exact map-specific source/target/direction values and add-soldier operations are established.

### 1.6 Type-2 flag lifecycle

Each type-2 event requires its own group-0 bit clear and sets that same bit in its final command:
- Event10: group0 bit0 clear → base11/base-chain/map override/message/+10 soldiers → group0 bit0 set.
- Event11: group0 bit5 clear → base15/base-chain/map override/message/+10 soldiers → group0 bit5 set.

**Inferred:** each record is a one-shot event gate until another writer clears its bit. Do not label bits0/5 beyond their exact native role. No group-2 persistence conclusion applies to these group-0 bits.

## 1.7 Implementation handoff — DamageCalculate integration remains open

- **Confirmed current code boundary:** `GameEngineRuntime::calculateNativeBattleRound()` owns the native DamageCalculate arithmetic/RNG projection; `applyBattleRoundCasualties()` applies the resulting loss snapshot to BASE_DATA and Game result counters. `runBattleFuncMovementAndArrivals()` separately drives movement EventCheck(3,0) and arrival EventCheck(2,2). These are not yet one integrated battle lifecycle.
- **Open integration:** the caller in `Scene::Game::DamageCalculate(int)` performs `EventCheck(2,4,baseIndex,oldBaseField)` using the value loaded from BASE_DATA +0x1C, then immediately stores -1 into that field. Map32 Event10 and Event11 depend on this call for base11 and base15 respectively.
- **Implementation order constraint:** preserve and forward the pre-reset +0x1C value to EventCheck argument4, then mirror the native -1 reset immediately after the EventCheck call. Do not substitute the post-reset -1 value. The exact placement of this EventCheck relative to casualty application must be confirmed from the caller body before joining the two currently separate runtime methods; do not infer it from the caller's name alone.
- **Next single gameplay slice:** implement this DamageCalculate → EventCheck(2,4,base,oldField) → +0x1C reset handoff in the engine-owned battle flow, then test matching and nonmatching Map32 type2 descriptors. Once reserved, the existing Event10/Event11 scripts should run through the same Script queue. Keep map IDs/descriptors and group0 bits exact; no semantic names are inferred.

## 2. Type-4 records: state-end and turn-end callers

### 2.1 Native selector dispatch — corrected from both executable slices

The native `Script::CheckExtraEvent(std::string const&,int,int,int) const` implementation is ARMv7 `0x6F86C`, ARMv6 `0x7109C`. The selector is the descriptor byte +18, already matched to the second `EventCheck` argument by `GetTargetEvent`.

- Selector 1 reads signed BE16 at descriptor +19..+20. `0x270F` (9999) is wildcard; otherwise it compares with `Game::getTurnCount()`.
- Selector 4 reads signed byte +19 and requires exact equality with the third `EventCheck` argument. There is no wildcard in this branch.
- **Selector 5 reads signed byte +19 only.** Value 4 is wildcard; otherwise it compares with the third `EventCheck` argument. This branch does not read descriptor +20.
- Selector 3 is a different branch: it performs the `isBattled` predicate and checks the signed +19 and +20 bytes separately, with its own sentinel handling. Do not transfer that two-byte comparison to selector 5.
- Selector 7 is another distinct branch and uses `isEntryState`; it is not selector 5.
- `GetTargetEvent` scans in increasing event-index order and returns the first record whose type, +18 selector, appearance gate and selector-specific predicate pass.

The paired selector-5 branch PCs are ARMv7 `0x6F984–0x6F9A0` and ARMv6 `0x711B4–0x711D0`. In both, `ldrsb` reads only descriptor +19, `cmp #4` takes the wildcard success path, and the non-wildcard path compares that signed byte with the saved third argument.

### 2.2 Event indexes 2, 3, 4 and 7 — original descriptor bytes

| Event index | Descriptor offset (section/file) | Type | Raw 30-byte descriptor | +6 appearance | +18 selector | +19 signed byte | +20 signed byte | Nested commands |
|---:|---|---:|---|---:|---:|---:|---:|---:|
| 2 | `0x1752 / 0x42E43` | 4 | `03040b0e0101000000000000000000000000040000000000000000000000` | 0 (unconditional) | 4 | 0 | 0 | 16 |
| 3 | `0x17D2 / 0x42EC3` | 4 | `04040c0e0101000000000000000000000000040100000000000000000000` | 0 (unconditional) | 4 | 1 | 0 | 23 |
| 4 | `0x1869 / 0x42F5A` | 4 | `0504090e0101000001000005000000000006050400000000000000000000` | 0 (unconditional) | 5 | 4 | 0 | 51 |
| 7 | `0x1BA2 / 0x43293` | 4 | `0A04090c010100000000000000000000000001270f000000000000000000` | 0 (unconditional) | 1 | 39 | 15 | 9 |

The selector-1 row's +19/+20 pair is BE16 `0x270F` (9999), the wildcard described above. For selector 5 on event4, +19 is the signed byte `4` wildcard and +20 is not read. Event4's +6 is zero, so it takes the unconditional appearance-success path; the earlier table value of 1 was wrong.

### 2.3 Selector-4 caller: SetGameEnd

**Confirmed caller:** `Scene::Game::SetGameEnd()`, ARMv7 entry `0x15CA4`, issues `EventCheck(4,4,state,0)` for state indices 0 through 3 at:
- state0: ARMv7 `0x15D1C`; ARMv6 `0x16830`;
- state1: ARMv7 `0x15DA0`; ARMv6 `0x168B4`;
- state2: ARMv7 `0x15E28`; ARMv6 `0x1693C`;
- state3: ARMv7 `0x15EB0`; ARMv6 `0x169C4`.

The routine scans state entries subject to the Game+0xA7EC bit mask and its per-state completion guard; a state with zero total soldiers can reach its EventCheck. Keep these native gates separate from the event descriptor's selector filter.

Selector4 uses exact signed-byte equality against argument three. Therefore event2 (+19=0) can match state0 and event3 (+19=1) can match state1. Neither matches states2 or3. **Event4 is not considered on this route at all:** its descriptor +18 is 5, not 4. The earlier conclusion that event2 shadows event4 on selector4 was based on a misread descriptor and is withdrawn.


**Fourth-argument clarification:** the third argument is the state index used by selector4's signed descriptor+19 equality test. The fourth argument is the `GetSoldier(state)` return retained by SetGameEnd; the caller enters this branch only when it is zero. Therefore the exact call tuple is `(4,4,state,0)`, not `(4,4,state,state)`.

### 2.4 Event2 — sixteen-command state-end script

Commands start at section offset `0x1772`.

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `16 01 08 00 00 00 80 01` | opcode22 toneScript selector1, duration8, RGB(0,0,0), alpha128, wait flag1 |
| 1 | `00 20 A9 00 24 01 07` | EventText `(0,32,7,36)` |
| 2 | `16 00 08 00 00 00 80 01` | opcode22 toneScript selector0, duration8, RGB(0,0,0), alpha128, wait flag1 |
| 3 | `1C 0A` | wait10 |
| 4 | `00 01 5B 02 00 01 00` | EventText `(2,1,0,0)` |
| 5 | `1E 00 01 00 1E` | bgmFade gate byte +1 is 0; native fade handler does nothing |
| 6 | `25 01 00 08 00 33 02` | ifScript category1, target8; check EventFlag group2 bit51 clear |
| 7 | `23 01 00 0F` | skipGoto configures target15 |
| 8 | `1F 02` | BGM selector2 |
| 9 | `1C 0A` | wait10 |
| 10 | `00 81 1F 01 19 01 05` | EventText `(1,129,5,25)` |
| 11 | `1C 0A` | wait10 |
| 12 | `00 82 A9 00 22 01 07` | EventText `(0,130,7,34)` |
| 13 | `1E 00 01 00 14` | BGM-fade gate zero; no action |
| 14 | `04 02 00 33 01` | set EventFlag group2 bit51 |
| 15 | `28 01` | opcode40 gameEndScript result1; sets Game+0xA850=1 and clears Script stack |

If bit51 is clear, command6 branches to command8 and bypasses the skipGoto configuration. If set, command7 configures target15. This does not auto-skip: opcode35 only stores the skip target; a separate Script::skip request is needed to consume it. In either path the script sets bit51 and then executes gameEndScript(1).

The raw result is 1. Do not rename it to a winning faction or state without separate evidence. The script ends at command15: gameEndScript returns its terminal value and clears the stack.

### 2.5 Event3 — twenty-three-command state-end script

Commands start at section offset `0x17F2`.

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `1C 0A` | wait10 |
| 1 | `00 00 5B 02 00 01 00` | EventText `(2,0,0,0)` |
| 2 | `1E 00 01 00 1E` | bgmFade gate zero; no action |
| 3 | `25 01 00 05 00 32 02` | ifScript category1 target5; check EventFlag group2 bit50 clear |
| 4 | `23 01 00 15` | skipGoto configures target21 |
| 5 | `1F 02` | BGM selector2 |
| 6 | `1C 0A` | wait10 |
| 7 | `00 7A 1F 01 1A 01 05` | EventText `(1,122,5,26)` |
| 8 | `1C 05` | wait5 |
| 9 | `00 7B A9 00 22 01 07` | EventText `(0,123,7,34)` |
| 10 | `1C 05` | wait5 |
| 11 | `00 7C 1F 01 1A 01 05` | EventText `(1,124,5,26)` |
| 12 | `1C 05` | wait5 |
| 13 | `00 7D A9 00 22 01 07` | EventText `(0,125,7,34)` |
| 14 | `1C 0A` | wait10 |
| 15 | `00 7E 1F 01 18 01 05` | EventText `(1,126,5,24)` |
| 16 | `1C 05` | wait5 |
| 17 | `00 7F A9 00 23 01 07` | EventText `(0,127,7,35)` |
| 18 | `1C 05` | wait5 |
| 19 | `1E 00 01 00 14` | bgmFade gate zero; no action |
| 20 | `04 02 00 32 01` | set EventFlag group2 bit50 |
| 21 | `28 00` | opcode40 gameEndScript result0; sets Game+0xA850=0 and clears Script stack |
| 22 | `2A` | ScriptFuncEnd; not reached after terminal gameEndScript |

If bit50 is clear, command3 branches to command5 and bypasses skipGoto. If set, command4 configures target21; it does not skip automatically. Both paths set bit50 before gameEndScript(0). Result0 is preserved as the native result value; do not infer a named winner from it.

### 2.6 Event7 — turn-end counter gate that re-arms startup area flags

**Confirmed caller:** `Scene::Game::turnEnd()` entry ARMv7 `0x1D4D8` makes `EventCheck(4,1,0,0)` at ARMv7 `0x1D550` and ARMv6 `0x1E1F0`. The caller path reaches this at the turn-end transition. Descriptor +18=1 selects this route; +19=0x270F (9999) is the wildcard in CheckExtraEvent selector1, so there is no particular turn-number restriction from this descriptor.

Commands start at section offset `0x1BC2`.

| Index | Raw command | Native decode |
|---:|---|---|
| 0 | `03 06 00 04 01 00 00 00 00 00 01` | expressionScript outer selector6: add immediate 1 to Script+0x78[4] |
| 1 | `25 00 00 03 06 00 04 00 00 00 00 00 00 02` | ifScript category0 target3: test expression type6 / slot4 equals literal2 |
| 2 | `2A` | ScriptFuncEnd on the non-equal path |
| 3 | `04 00 00 01 01` | set EventFlag group0 bit1 |
| 4 | `04 00 00 02 01` | set EventFlag group0 bit2 |
| 5 | `04 00 00 03 01` | set EventFlag group0 bit3 |
| 6 | `04 00 00 04 01` | set EventFlag group0 bit4 |
| 7 | `03 06 00 04 00 00 00 00 00 00 00` | expressionScript outer selector6: assign immediate 0 to Script+0x78[4] |
| 8 | `2A` | ScriptFuncEnd |

This is an exact increment/equality gate: it increments slot4 by one; only if the resulting value equals exactly 2 does it branch over the immediate ScriptFuncEnd, set group0 bits1–4, reset slot4 to zero, and end. Any other value reaches command2 and ends without setting those four flags.

**Critical Open state:** Script's twenty substitution integers occupy `Script+0x78..+0xC7`. Neither Script constructor nor ScriptInit writes that range. The full twenty-word range is restored from suspend data when resuming, but a fresh instance does not provide a confirmed initial value for slot4. Therefore this trace proves the increment/equality/reset behavior, but it does **not** justify saying "after two turns" or any fixed first-activation time. The runtime starting value of Script+0x78[4] is unknown until another writer or a saved state is identified.

The connection to Map32 startup is structural and confirmed: when this script takes its equality path, it sets the same group0 bits1–4 which the eight type-3 area descriptors require to be set. Those type-3 event scripts later clear their respective bit on completion (section 5.5 of the startup trace). The turn-end script can therefore re-enable their appearance gates. **Inferred:** this is a re-arming cycle for the four one-shot area-event gates; the first cycle's timing depends on the unknown starting slot4 value.

### 2.7 Event4 selector-5 caller: SetBaseUser ownership change

**Confirmed caller in both executable slices:** `Scene::Game::SetBaseUser(int x,int y,int newOwner)`.
- ARMv7 routine entry: `0x2CE2C`; old-owner comparison: `0x2CF10`; `EventCheck` call: `0x2CF38`.
- ARMv6 routine entry: `0x2DDA4`; old-owner comparison: `0x2DE88`; `EventCheck` call: `0x2DEB0`.

The call is in the old-owner-differs branch. Native setup is `EventCheck(4,5,newOwner,0)`: type 4, selector 5, third argument the requested new owner, fourth argument zero. The same-owner path branches around this EventCheck call.

Map32 event4 has type4, selector +18=5, unconditional +6=0, and signed byte +19=4. Selector5 treats +19=4 as wildcard and does not read +20, so event4 passes this selector-specific predicate for the SetBaseUser request. It is the only Map32 type-4 descriptor with selector5; event2/event3 are selector4, and event7 is selector1. Thus the raw descriptor and native caller form a real trigger path when ownership changes (subject to EventCheck's ordinary queue/winner handling).

Do not describe event4 as shadowed by event2. Event2/event3 belong to the separate SetGameEnd selector4 route; event7 belongs to the selector1 turn-end route.

### 2.8 Confirmed / inferred / open

**Confirmed**
- Type2 events10/11 are called from DamageCalculate, with the old BASE_DATA+0x1C field passed before being reset to -1.
- Their base-grid rectangles select base11/base15; predicates are group0 bit0/bit5 clear and the fourth argument must be zero.
- Their nested scripts chain the listed base/direction pairs, invoke mapWriteScript for map32 argument pairs (1,1)/(5,1), add 10 soldiers to the respective base owner, and set the matching group0 bit.
- On mapID32, both mapWriteScript calls reach distinct mapReWrite branches, construct OverrideMapChip records and append them to Game+0xA3E0.
- Type4 SetGameEnd selector4 route checks states0–3; event2 matches state0 and event3 matches state1. Event4 has selector5 and is outside this route.
- Type4 turnEnd selector1 route selects event7; its nine commands implement an exact slot4 increment/equal-2/rearm/reset sequence.
- Event2 and event3 set group2 bits51/50 respectively and call gameEndScript with numeric result1/0.
- Type4 event4 is selected through the distinct `SetBaseUser → EventCheck(4,5,newOwner,0)` owner-change path. Its +19 value 4 is selector5's wildcard.

**Inferred**
- Group0 bits0/5 serve as one-shot gates for the two type2 base events until another writer changes them.
- Event7's successful path re-arms the four type3 spatial gates by setting group0 bits1–4. This is a cycle, but its initial turn/timing is not established.

**Open**
- Semantic name of BASE_DATA+0x1C.
- Exact visual meaning of the two map32 OverrideMapChip records (the native construction and append are confirmed).
- Initial runtime value of Script+0x78[4] in a fresh game and therefore the turn on which event7 first succeeds.
- Localized/player-facing text meaning of the EventText numeric tuples and the labels represented by gameEndScript results 0 and 1.
- Whether any type2 geometry is actually visited by a live base on a particular playthrough.

## 3. Original descriptor revalidation — Map32 event index 4 (2026-12-18)

This section records the byte-level correction that invalidated the earlier §2.2/§2.7 interpretation.

**Confirmed directly from the original resource bytes:**
- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; size 329,995 bytes.
- Map32 section begins at file offset `0x416F1`.
- Event index4 descriptor begins at section offset `0x1869`, file offset `0x42F5A`.
- It is a 30-byte descriptor:
  `05 04 09 0E 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00`
  (hex: `0504090e0101000001000005000000000006050400000000000000000000`).
- Byte-indexed fields: `+0=0x05`, `+1=0x04`, `+6=0`, `+18=5`, signed byte `+19=4`, signed byte `+20=0`.
- The signed BE16 nested-command count immediately following the 30-byte descriptor is 51 (`00 33`) at section offset `0x1887`, file offset `0x42F78`.

**Correction to the previous checkpoint:** the earlier addendum incorrectly called the descriptor 29 bytes and treated +19/+20 as a signed BE16 `0x0400`. They are two separate signed bytes for the purposes of selector5, and that selector reads only +19. Value +19=4 is selector5's wildcard. The earlier claim that event4 had selector4, a category-0 appearance gate, or a BE16 filter is withdrawn. The corrected values are in §2.2.

## 4. Event4 nested-command trace

### 4.1 Complete wire parse

The native `Script::LoadMapEvent` layout is 30 descriptor bytes, signed BE16 nested-command count, then repeated nested records `marker:u8, length:s8, payload[length]`. The original Map32 event4 parses to exactly 51 commands:
- descriptor: section `0x1869`, file `0x42F5A`;
- nested count: section `0x1887`, file `0x42F78`, bytes `00 33`;
- first command record: section `0x1889`, file `0x42F7A`;
- final command record: section `0x19DC`, file `0x430CD`;
- next event descriptor / end of command stream: section `0x19DE`, file `0x430CF`;
- all 51 records consume 341 bytes; SHA-256 of their concatenated raw records (marker + signed-length byte + payload) is `4965cdd078d23a1c34bc3c2f06970a7db4bea9255cd0edfc660614e871701326`. No bytes remain between the end of event4 and event5.

### 4.2 Executed control-flow prefix

The first two command strings are decisive:

| Command index | Section/file offset | Raw command string | Native route |
|---:|---:|---|---|
| 0 | `0x1889 / 0x42F7A` | `29` | Opcode 41. No dedicated handler; ScriptFunc's common cursor-advance path increments the command index from 0 to 1. |
| 1 | `0x188B / 0x42F7C` | `25 0D 00 00 32 01 00 00 04 00 00 00 00 0E` | Opcode 37 `ifScript`: category 13, encoded target 0. |
| 50 | `0x19DC / 0x430CD` | `2A` | Opcode 42 `ScriptFuncEnd`; it is not reached through the actual branch from command1. |

**Confirmed default behavior of ConditionCheck for a category above 5:**
- ARMv7 `ConditionCheck`: compares category at `0x73420`; categories above 5 branch to `0x73778`, which returns 1.
- ARMv6 `ConditionCheck`: compares at `0x74C68`; categories above 5 branch to `0x74FC0`, which returns 1.
- The six implemented categories are 0..5. Category 13 therefore takes the native default-true return; no expression or flag operand from the remainder of this command is evaluated.

The `ifScript` true branch reads target BE16 0 at command offset +2, stores target-1 (-1) into Script+0x10C, and returns zero:
- ARMv7 handler entry `0x737AC`; ConditionCheck call `0x73810`; target read `0x73824`; store of target-1 `0x7382C`.
- ARMv6 handler entry `0x74FF4`; ConditionCheck call `0x75058`; target read `0x7506C`; store of target-1 `0x75074`.

ScriptFunc's shared postamble increments Script+0x10C before checking the per-event command count:
- ARMv7 increments at `0x73BB8`, compares at `0x73BD0`, and branches back to command fetch `0x73890` at `0x73BD4`.
- ARMv6 increments at `0x753FC`, compares at `0x75414`, and branches back to command fetch `0x750D8` at `0x75418`.

Consequently the actual cursor cycle is:
`command 0 (opcode 41) → command 1 (ifScript category 13, always true) → encoded target 0 → command 0`.
The two commands loop inside one ScriptFunc invocation in both architectures. The script does not reach command2, does not execute the remaining 49 command records, and does not reach opcode42 at index50. This is a native control-flow result from the command bytes plus both executable dispatchers, not an interpretation of the later command payloads. It means the Map32 selector5 event's selected script has a non-terminating synchronous command cycle; do not describe its remaining message/flag/tone records as effects that occur.

### 4.3 Remaining raw records — parsed but unreachable

These command strings are retained as byte-level evidence only. Because the command1 cycle prevents the cursor from reaching them, no runtime effect is attributed to them.

| Index | Section offset | Command string (marker + payload) |
|---:|---:|---|
| 2 | `0x189A` | `29` |
| 3 | `0x189C` | `25 01 00 0D 00 07 80` |
| 4 | `0x18A4` | `25 01 00 0D 00 0E 80` |
| 5 | `0x18AC` | `25 0D 00 00 07 01 00 01 04 00 00 00 00 17` |
| 6 | `0x18BB` | `26 00 0D` |
| 7 | `0x18BF` | `16 01 06 00 00 00 80 01` |
| 8 | `0x18C8` | `00 43 A9 00 22 01 07` |
| 9 | `0x18D0` | `16 00 06 00 00 00 80 01` |
| 10 | `0x18D9` | `04 00 00 0E 01` |
| 11 | `0x18DF` | `04 00 00 15 00` |
| 12 | `0x18E5` | `26 00 31` |
| 13 | `0x18E9` | `29` |
| 14 | `0x18EB` | `29` |
| 15 | `0x18ED` | `29` |
| 16 | `0x18EF` | `25 01 00 1A 00 0A 80` |
| 17 | `0x18F7` | `25 01 00 1A 00 11 80` |
| 18 | `0x18FF` | `25 0D 00 00 14 01 00 02 04 00 00 00 00 14` |
| 19 | `0x190E` | `26 00 1A` |
| 20 | `0x1912` | `16 01 06 00 00 00 80 01` |
| 21 | `0x191B` | `00 41 A9 00 19 01 05` |
| 22 | `0x1923` | `16 00 06 00 00 00 80 01` |
| 23 | `0x192C` | `04 00 00 11 01` |
| 24 | `0x1932` | `04 00 00 18 00` |
| 25 | `0x1938` | `26 00 31` |
| 26 | `0x193C` | `29` |
| 27 | `0x193E` | `25 01 00 25 00 07 80` |
| 28 | `0x1946` | `25 01 00 25 00 15 80` |
| 29 | `0x194E` | `25 0D 00 00 1F 01 00 01 05 00 00 00 00 04` |
| 30 | `0x195D` | `26 00 25` |
| 31 | `0x1961` | `16 01 06 00 00 00 80 01` |
| 32 | `0x196A` | `00 51 A9 00 22 01 07` |
| 33 | `0x1972` | `16 00 06 00 00 00 80 01` |
| 34 | `0x197B` | `04 00 00 0E 00` |
| 35 | `0x1981` | `04 00 00 15 01` |
| 36 | `0x1987` | `26 00 31` |
| 37 | `0x198B` | `29` |
| 38 | `0x198D` | `29` |
| 39 | `0x198F` | `29` |
| 40 | `0x1991` | `25 01 00 31 00 0A 80` |
| 41 | `0x1999` | `25 01 00 31 00 18 80` |
| 42 | `0x19A1` | `25 0D 00 00 2C 01 00 02 05 00 00 00 00 04` |
| 43 | `0x19B0` | `26 00 31` |
| 44 | `0x19B4` | `16 01 06 00 00 00 80 01` |
| 45 | `0x19BD` | `00 4F A9 00 1A 01 05` |
| 46 | `0x19C5` | `16 00 06 00 00 00 80 01` |
| 47 | `0x19CE` | `04 00 00 10 00` |
| 48 | `0x19D4` | `04 00 00 18 01` |
| 49 | `0x19DA` | `29` |

### 4.4 Confirmed / inferred / open

**Confirmed**
- Event4 is a real selector5 candidate on the SetBaseUser owner-change path, because +19=4 is selector5's wildcard.
- The complete 51-record body is valid structurally and consumes the space exactly.
- The actual reachable prefix forms an unconditional loop between command indexes0 and1 on both ARMv6 and ARMv7.
- No later message, tone or EventFlag command can be reached through this event's normal ScriptFunc dispatch while the shown bytes and native default branch remain unchanged.

**Inferred**
- If the event is selected during ordinary play, the non-terminating ScriptFunc cycle prevents that ScriptFunc call from returning; the visible gameplay consequence is likely a main-loop stall. Keep the observed native loop separate from a confirmed user-visible symptom.

**Open**
- The actual user-visible consequence under all call contexts, including any external watchdog/scene teardown not reached in the inspected code.
- Whether the descriptor/script is intentionally authored as a stall or is an original data defect. No design intent is inferred.
- The meanings of the unreachable numeric EventText tuples and flag indices are not attributed to this path.

