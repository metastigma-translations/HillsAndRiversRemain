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

## 2. Type-4 records: state-end and turn-end callers

### 2.1 Native selector dispatch

The native `Script::CheckExtraEvent` implementation is ARMv7 `0x6F86C`, ARMv6 `0x7109C`.

- Selector 1 reads descriptor +19 as signed BE16. Value `0x270F` (9999) is wildcard; otherwise it compares with `Game::getTurnCount()`.
- Selector 4 reads signed descriptor +19. Value 4 is wildcard; otherwise it compares with the third EventCheck argument.
- `GetTargetEvent` requires descriptor +18 to match the second EventCheck argument. It scans event records in increasing event-index order, returning the first candidate which passes its appearance gate and type-specific CheckExtraEvent.

### 2.2 Event indexes 2, 3, 4 and 7

| Event index | Descriptor offset (section/file) | Type | Raw descriptor | +6 appearance | +18 selector | +19 filter | Nested commands |
|---:|---|---:|---|---:|---:|---:|---:|
| 2 | `0x1752 / 0x42E43` | 4 | `03040b0e0101000000000000000000000000040000000000000000000000` | 0 (unconditional) | 4 | 0 | 16 |
| 3 | `0x17D2 / 0x42EC3` | 4 | `04040c0e0101000000000000000000000000040100000000000000000000` | 0 (unconditional) | 4 | 1 | 23 |
| 4 | `0x1869 / 0x42F5A` | 4 | `0504090e0101000001000005000000000006050400000000000000000000` | 1 (category0 predicate) | 4 | 0 | 51 |
| 7 | `0x1BA2 / 0x43293` | 4 | `0A04090c010100000000000000000000000001270f000000000000000000` | 0 (unconditional) | 1 | 9999 wildcard | 9 |

### 2.3 Selector-4 caller: SetGameEnd

**Confirmed caller:** `Scene::Game::SetGameEnd()`, ARMv7 entry `0x15CA4`, issues `EventCheck(4,4,state,state)` for state indices 0 through 3 at:
- state0: ARMv7 `0x15D1C`; ARMv6 `0x16830`;
- state1: ARMv7 `0x15DA0`; ARMv6 `0x168B4`;
- state2: ARMv7 `0x15E28`; ARMv6 `0x1693C`;
- state3: ARMv7 `0x15EB0`; ARMv6 `0x169C4`.

The routine scans state entries subject to the Game+0xA7EC bit mask and its per-state completion guard; a state with zero total soldiers can reach its EventCheck. Keep these native gates separate from the event descriptor's selector filter.

With selector4, event2 (+19=0) can match state0; event3 (+19=1) can match state1. Neither matches states2 or3. Because GetTargetEvent scans in event-index order, event2 precedes event3 and event4.

**Event4 is shadowed on this known selector-4 route:** it also has selector4 and +19=0, but event2 has the same selector/filter and an unconditional appearance gate and is earlier in the event list. For state0, event2 is therefore returned first; the scan does not reach event4. For other state indices, the +19 filter rejects event4. Its 51-command body is not described as an executed state-end path.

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

### 2.7 Event4 shadowing and boundaries

Event4 (index4, 51 commands) has type4, selector +18=4 and filter +19=0, like event2. It also has an appearance condition (descriptor +6=1, category +7=0). However, on the known SetGameEnd selector-4 path:
1. Event2 (index2) appears unconditionally (+6=0), has the same selector4 and state0 filter +19=0.
2. GetTargetEvent scans in increasing index order and returns that event2 candidate for state0 before it could consider index4.
3. For state1, index4's +19=0 does not match; for states2/3 it also fails.

Thus event4 is shadowed from this known selector-4 caller by event2. Its 51 commands are not claimed as executed in this route. This conclusion is scoped to the proven selector-4 SetGameEnd call path, not every hypothetical way to invoke a private native routine.

### 2.8 Confirmed / inferred / open

**Confirmed**
- Type2 events10/11 are called from DamageCalculate, with the old BASE_DATA+0x1C field passed before being reset to -1.
- Their base-grid rectangles select base11/base15; predicates are group0 bit0/bit5 clear and the fourth argument must be zero.
- Their nested scripts chain the listed base/direction pairs, invoke mapWriteScript for map32 argument pairs (1,1)/(5,1), add 10 soldiers to the respective base owner, and set the matching group0 bit.
- On mapID32, both mapWriteScript calls reach distinct mapReWrite branches, construct OverrideMapChip records and append them to Game+0xA3E0.
- Type4 SetGameEnd selector4 route checks states0–3; event2 matches state0 and event3 matches state1. Event4 is shadowed on this route by earlier unconditional event2.
- Type4 turnEnd selector1 route selects event7; its nine commands implement an exact slot4 increment/equal-2/rearm/reset sequence.
- Event2 and event3 set group2 bits51/50 respectively and call gameEndScript with numeric result1/0.

**Inferred**
- Group0 bits0/5 serve as one-shot gates for the two type2 base events until another writer changes them.
- Event7's successful path re-arms the four type3 spatial gates by setting group0 bits1–4. This is a cycle, but its initial turn/timing is not established.

**Open**
- Semantic name of BASE_DATA+0x1C.
- Exact visual meaning of the two map32 OverrideMapChip records (the native construction and append are confirmed).
- Initial runtime value of Script+0x78[4] in a fresh game and therefore the turn on which event7 first succeeds.
- Localized/player-facing text meaning of the EventText numeric tuples and the labels represented by gameEndScript results 0 and 1.
- Whether any type2 geometry is actually visited by a live base on a particular playthrough.


## 3. Descriptor revalidation correction — Map32 event index 4 (2026-12-18)

This section supersedes the event-index-4 row in §2.2 and the §2.7 conclusion that event4 is shadowed by event2 on the selector-4 `SetGameEnd()` route.

**Confirmed directly from the original resource bytes:**
- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; size 329,995 bytes.
- Map32 section begins at file offset `0x416F1`.
- Event index4 descriptor begins at section offset `0x1869`, file offset `0x42F5A`.
- The 29-byte descriptor is exactly:
  `05 04 09 0E 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00`
  (hex: `0504090e0101000001000005000000000006050400000000000000000000`).
- Byte-indexed fields from those bytes: `+0=0x05`, `+1=0x04`, `+6=0`, `+18=5`, and signed BE16 `+19=0x0400` (bytes `04 00`).

**Correction:** the §2.2 table incorrectly recorded event4 as `+6=1`, selector `+18=4`, filter `+19=0`. The original bytes prove those values wrong. In particular, event4 is not a selector-4 candidate; therefore the claim in §2.7 that event2 shadows event4 on `EventCheck(4,4,state,state)` is withdrawn. Event4's 51-command body remains undecoded.

**Open — next bounded action:** trace the type-4 selector-5 branch in `Script::CheckExtraEvent` on both ARMv6 and ARMv7, enumerate native `EventCheck(4,5,...)` callers and their exact third/fourth arguments, and test them against event4's raw `+19=0x0400` filter. Do not infer reachability from the selector value alone. Only decode the 51-command body as an executable path if a real caller satisfies the descriptor predicate.

The other event2/event3/event7 selector results in §2 remain separately scoped to their documented caller routes; this correction does not change their raw descriptors or command traces.
