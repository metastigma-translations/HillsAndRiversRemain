# Map 35 / section 36 — native type-4 trigger audit

Source authority: original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089` (329,995 bytes), plus the original universal executable's ARMv6 and ARMv7 slices.

## 1. Confirmed section bounds and event directory

- Map ID35 is one-based DAT section36; file range `[0x4707B,0x490FE)`, size `0x2083`.
- Prefix mode0/control byte `0x0C`; 12 prefix entries; table mode has 256 chained signed-BE16 cursor reads.
- Event-count byte is section offset `0x1A36`, value 8. All eight records and their nested wire records parse to section end `0x2083`; trailing bytes 0.
- There is no type-0 record. Event5 is the already-audited deferred type1 startup record (27 commands); it remains separate from the seven type4 trigger records.

| Event index | Descriptor section/file offset | Type | Raw 30-byte descriptor | +6 | +18 selector | signed +19 | signed +20 | Nested commands | Wire bytes | Wire-record SHA-256 | Native command-string SHA-256 |
|---:|---|---:|---|---:|---:|---:|---:|---:|---:|---|---|
| 0 | `0x1A37 / 0x48AB2` | 4 | `01040c000101000000000000000000000000040000000000000000000000` | 0 | 4 | 0 | 0 | 7 | 52 | `d30ef9eaa85124f9292012b20dad69938ab0bcc4bb251fb81df66f32983bacf3` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | `0x1A8B / 0x48B06` | 4 | `02040c010101000000000000000000000000040200000000000000000000` | 0 | 4 | 2 | 0 | 5 | 40 | `6042be57d16e99eb23faa9d0c266fe1b73e3269401541414c2add98872e38d87` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 2 | `0x1AD3 / 0x48B4E` | 4 | `03040d010101000000000000000000000000040100000000000000000000` | 0 | 4 | 1 | 0 | 5 | 40 | `318a345dc6453a008e207712b782589e7da47a4cd3b666ef5f19f86495df21b0` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 3 | `0x1B1B / 0x48B96` | 4 | `04040e010101000000000000000000000000040300000000000000000000` | 0 | 4 | 3 | 0 | 5 | 40 | `54d50d496168255793b8ca0c4d75ee2946156a58653c3d65c4fd6323617e9fe4` | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 4 | `0x1B63 / 0x48BDE` | 4 | `07040f03010100000000000000000000000001270f000000000000000000` | 0 | 1 | 39 | 15 | 33 | 242 | `0b0ee550f91f432f2b8fc08e0ecf4735feda4c84277f90565a3f70ec43ae8856` | `57db450768bf5d2a8896db6c3290fdfff0040b261786d0443acaf5ab6826423d` |
| 6 | `0x1D2B / 0x48DA6` | 4 | `09040c020101000001000005000000000006050400000000000000000000` | 0 | 5 | 4 | 0 | 99 | 761 | `5fb3710aeab8c30339b9102057a89fd4988c7ed0466ffac59ec0226e1f9eaf59` | `c157c0a1429872e8853dfcbd31594e1651db2c0cc17f011a500ff0b4d1cfd687` |
| 7 | `0x2044 / 0x490BF` | 4 | `000408030101000000000000000000000000070000000000000000000000` | 0 | 7 | 0 | 0 | 5 | 31 | `cec4f12a834317ea641fee765474d17389629e319869120ea2464fe5f20b122e` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

**Parser invariant:** a nested wire record is `marker:u8, signed_length:s8, payload[length]`. Native command strings are `marker + payload`; the signed-length header is excluded. Map35 hashes above include both the wire representation and the resulting native strings.

## 2. Selector-to-caller map (paired ARMv6 / ARMv7)

### Selector 4 — four state-specific SetGameEnd events

`Scene::Game::SetGameEnd()` calls `EventCheck(4,4,state,GetSoldier(state))` for state indexes 0,1,2,3. Each branch has already required `GetSoldier(state)==0`, so the actual fourth argument is 0: `(4,4,state,0)`. It is not a duplicate state index. Selector4 compares the descriptor's signed byte +19 exactly against EventCheck argument3; +20 is not part of this selector. Thus Map35 type4 records match as follows:

| Event | Descriptor +19 | Matching SetGameEnd state |
|---:|---:|---:|
| 0 | 0 | 0 |
| 2 | 1 | 1 |
| 1 | 2 | 2 |
| 3 | 3 | 3 |

V7 selector4 call PCs by state: `0x15D1C`, `0x15DA0`, `0x15E28`, `0x15EB0`; V6: `0x16830`, `0x168B4`, `0x1693C`, `0x169C4`. These calls are inside each state's existing SetGameEnd gate: the corresponding Game+0xA7EC state bit is enabled, that slot's completion flag is still false, and `GetSoldier(state)==0`; SetGameEnd marks the completion slot before making the selector4 call. Do not ignore these caller-side gates when describing when an event can be queued.

### Selector 1 — turnEnd event4

`Scene::Game::turnEnd()` issues `EventCheck(4,1,0,0)` before incrementing Game+0xA7F8. Selector1 reads the signed BE16 at descriptor +19..+20; `0x270F` (9999) is a wildcard, otherwise it compares with `Game::getTurnCount()`. Map35 event4's bytes `27 0F` are exactly that wildcard. V7 caller is `turnEnd` entry `0x1D4D8`, EventCheck call `0x1D550`; V6 entry `0x1E178`, call `0x1E1F0`. The third/fourth caller args are not used by this selector branch.

### Selector 5 — owner-change event6

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` calls `EventCheck(4,5,newOwner,0)` only in the old-owner-differs branch. Selector5 reads signed byte +19 only; value4 is wildcard; +20 is not read. Map35 event6 has +19=4 and +20=0, so it passes that selector-specific predicate on an actual ownership change. V7 SetBaseUser entry / old-owner compare / EventCheck PCs: `0x2CE2C / 0x2CF10 / 0x2CF38`; V6: `0x2DDA4 / 0x2DE88 / 0x2DEB0`.

### Selector 7 — entry/union/ruin relation event7

`SetGameEnd()` also calls `EventCheck(4,7,state,GetSoldier(state))` immediately after each per-state selector4 call. The preceding zero-soldier guard means the actual fourth argument is 0: `(4,7,state,0)`. Selector7 uses its +19 reference-state byte; the fourth value is not part of that selector predicate. V7 call PCs: `0x15D34`, `0x15DB8`, `0x15E40`, `0x15EC8`; V6: `0x16848`, `0x168CC`, `0x16954`, `0x169DC`. The same per-state SetGameEnd gates described above apply. Selector7 reads signed descriptor byte +19 as its reference state and does not read +20.

Paired native implementations: CheckExtraEvent V7 entry `0x6F86C`, selector7 branch `0x6F9A4`; V6 entry `0x7109C`, selector7 branch `0x711D4`. Both contain the same predicate:

1. The descriptor reference state must satisfy `isEntryState(reference) == true`.
2. It must satisfy `isRuinState(reference) == false`.
3. For each state index `i=0..3`: if `isEntryState(i)` is false, that index imposes no further condition. If `i == reference`, it is accepted (the reference's own entry/non-ruin checks were already made). Otherwise, the state is accepted when `IsUnion(reference,i)` is true; if not unioned, `isRuinState(i)` must be true. Any other entry-state that is neither unioned with the reference nor ruin causes the selector to return false.

Map35 event7 uses reference state0 (`+19=0`). Therefore it is eligible only when state0 is an entry state and not a ruin, and every other state that is also an entry state is either unioned with state0 or is a ruin. This is a global relation predicate; do not reduce it to `isEntryState(0)` alone.

## 3. Event7 — five-command selector7 result script

Native command strings and offsets:

| Index | Section offset | File offset | Raw command |
|---:|---:|---:|---|
| 0 | `0x2064` | `0x490DF` | `1C 0A` — waitScript(10), 20 EventCtrl wait-update passes. |
| 1 | `0x2067` | `0x490E2` | `00 00 5B 02 00 01 00` — messageScript / EventText tuple `(2,0,0,0)`. |
| 2 | `0x206F` | `0x490EA` | `1C 0A` — waitScript(10), 20 update passes. |
| 3 | `0x2072` | `0x490ED` | `01 0B A9 00 00 01 00 00 01 00 01 01 01` — generalMessageScript, selected STATE_DATA index0. |
| 4 | `0x2080` | `0x490FB` | `28 00` — gameEndScript result0; clears ScriptStack and exits current ScriptFunc. |

Opcode1 resolves `generalId` dynamically from STATE_DATA[0]+0x14, then calls addEventText with `(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId])`. Preserve the dynamic lookup and numeric tuple; it is not a fixed message ID until the runtime `generalId` is known. Event7's final opcode40 exits immediately; no opcode42 follows.

## 4. Remaining type-4 scripts — active work

Still to trace from their native command strings: selector1 event4 (33 commands), selector5 event6 (99 commands), plus selector4 events0–3 (7/5/5/5 commands). The caller map above proves how each descriptor can be selected; it does not yet close those command bodies. The event5 type1 startup script is documented separately in `GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md` and is not part of the seven type4 scripts.

**Confirmed:** all seven Map35 type4 descriptors have exact native caller routes and selector predicates above, on both ARMv6 and ARMv7. Event7's five-command payload is decoded to its terminal gameEnd result0.

**Inferred:** event7 represents a relation-dependent SetGameEnd result for reference state0; no player-facing narrative meaning is assigned.

**Open:** all remaining type4 command bodies, their state/flag mutations and resource effects; runtime state of entry/union/ruin predicates at trigger time; numeric EventText/general-message labels.

## 5. Event6 — 99-command selector5 owner-change script

Descriptor section `0x1D2B`, file `0x48DA6`; selector5 with signed +19=4 wildcard; SetBaseUser owner-change path. Wire stream 761 bytes, native command-string SHA-256 `c157c0a1429872e8853dfcbd31594e1651db2c0cc17f011a500ff0b4d1cfd687`. The 99 native command strings parse to command index98 (`ScriptFuncEnd`) with no trailing records.

### 5.1 Entry gate and first per-state pass

Command1 is opcode37/category0, target98: `GetExpressionVariable(type1,arg0)` (neutral-base count); operator4 tests literal15 <= count (count >=15). If true, execution goes directly to final command98 and ends; if false, the four state checks begin.

The first pass visits state indexes in order 0,3,2,1. In each block, category5 tests `isEntryState(state) == false`; true means that state is not an entry and skips the block. When the state is an entry, two group0 flags gate the branch, then operator4 tests literal25 <= the state base count (count >=25).

| State | Category5 gate command | Group0 flags that must both be clear | Base-count condition | True branch commands | Effects |
|---:|---:|---|---|---|---|
| 0 | 3 (`isEntryState(0)==0`, target14) | bits7 and14 (commands4/5) | 25 <= getBaseCount(0) (operator4; count >=25) (command6) | 8–13 | message key61; set bit14; clear bit21 |
| 3 | 15 (`isEntryState(3)==0`, target26) | bits8 and15 (16/17) | 25 <= getBaseCount(3) (operator4; count >=25) (18) | 20–25 | message key61; set bit15; clear bit22 |
| 2 | 27 (`isEntryState(2)==0`, target38) | bits9 and16 (28/29) | 25 <= getBaseCount(2) (operator4; count >=25) (30) | 32–37 | message key61; set bit16; clear bit23 |
| 1 | 39 (`isEntryState(1)==0`, target50) | bits10 and17 (40/41) | 25 <= getBaseCount(1) (operator4; count >=25) (42) | 44–49 | message key61; set bit17; clear bit24 |

If either flag is already set, the current block skips to the next state. If the state count is below25, a `gotoScript` also skips to the next state. On the first successful branch, the script executes tone-in (6 ToneFunc updates; RGB 0,0,128, alpha1), opcode1 generalMessageScript for the matching STATE_DATA index (message key61), tone-out, then the listed two group0 writes. Its final goto targets command97; the common cursor increment reaches command98 and ends the script. Later state blocks are not executed in that invocation.

### 5.2 Second per-state pass

If no first-pass branch returned, a second pass again visits states0,3,2,1. The category5 gate skips non-entry states. Each block requires its state marker and the paired high bit to both be clear, then operator5 tests literal4 >= the corresponding base count (count <=4).

| State | Category5 gate command | Group0 flags that must both be clear | Base-count condition | True branch commands | Effects |
|---:|---:|---|---|---|---|
| 0 | 51 (`isEntryState(0)==0`, target62) | bits7 and21 (52/53) | 4 >= getBaseCount(0) (operator5; count <=4) (54) | 56–61 | message key75; clear bit14; set bit21 |
| 3 | 63 (`isEntryState(3)==0`, target74) | bits8 and22 (64/65) | 4 >= getBaseCount(3) (operator5; count <=4) (66) | 68–73 | message key75; clear bit15; set bit22 |
| 2 | 75 (`isEntryState(2)==0`, target86) | bits9 and23 (76/77) | 4 >= getBaseCount(2) (operator5; count <=4) (78) | 80–85 | message key75; clear bit16; set bit23 |
| 1 | 87 (`isEntryState(1)==0`, target98) | bits10 and24 (88/89) | 4 >= getBaseCount(1) (operator5; count <=4) (90) | 92–97 | message key75; clear bit17; set bit24 |

The tone/message/tone sequence is structurally identical to the first pass except generalMessageScript uses key75. The two group0 writes invert the paired state marker from the first pass. A successful branch goes to command97, then command98 ends. If no branch succeeds, the sequential command97 advance reaches command98.

### 5.3 Native meaning of the category/variable operands

- Condition category5 reads an unsigned STATE_DATA bit index and expected byte; it calls `Game::isEntryState(index)` and compares with the expected boolean. For these commands, expected byte is 0, so a true ifScript branch means the state is *not* an entry state. This is why the command target skips that state's work; the fall-through is the entry-state path.
- Condition category1 uses the BE16 bit index and selector `0x80`: group0 and expected set. All group0 indexes in these commands (7–24) are valid.
- Condition category0 uses `GetExpressionVariable(type1,arg)` and signed comparison: argument1/2/3/4 maps to base count of state0/1/2/3; operator4 evaluates second-value <= first-value; operator5 evaluates second-value >= first-value. For variable-first/literal-second commands, these mean variable >= literal and variable <= literal respectively. Initial arg0 is the neutral base count.
- `generalMessageScript` obtains `generalId` from the selected STATE_DATA record at +0x14; message field2 is key + generalId, field3 is generalId+1, and field4 dynamically indexes command byte `[6+generalId]` plus the native generalOffset table. Do not assign a fixed message ID without the runtime generalId.

**Confirmed control flow:** a neutral-base count >=15 ends before any state work. Otherwise the script scans the first-pass states; the first eligible state satisfying both clear flag gates and base count>=25 selects the key61 branch and ends. Only when no first-pass branch succeeds does it scan the second-pass states for both clear gates and base count<=4; the first match selects key75 branch and ends. If none match, it reaches command98 without state-specific tone/message/flag effects. This is a forward-only graph with no back-edge.

## 6. Event4 — 33-command selector1 turnEnd script

Descriptor section `0x1B63`, file `0x48BDE`; selector1 signed BE16 `+19..+20 = 0x270F` (9999 wildcard), called by `turnEnd → EventCheck(4,1,0,0)` before Game+0xA7F8 is incremented. Native command-string SHA-256 `57db450768bf5d2a8896db6c3290fdfff0040b261786d0443acaf5ab6826423d`.

### 6.1 Counter logic and branch flow

Commands0/1 use opcode3 expressionScript action6 on Script+0x78 indexes4 and5. Their action byte +4 is 1 (add), source selector +5 is 0 (literal), and the signed BE32 literal is1; both counters are incremented by one per selected event invocation.

- Command3 tests Script array index4 (`GetExpressionVariable(type6,arg4)`) for equality to1. True → command5; false → command4 goto17.
- Command5 tests group0 bit0 expected set. True → command12; false falls through commands6–11.
- False-bit0 path: command7 baseChain removes the current link from BASE_DATA base31 direction0 (target -1; ArmyVanish mode18 if a matching army exists); command8 mapFill(1,3); command9 sets group0 bit0; commands10/11 assign Script slots4/5 to zero; then command12 advances.
- Set-bit0 path at command12: command13 baseChain connects base31 direction0 to base11 direction1 (ArmyArrival mode -1 if a matching army exists); command14 mapWrite(1,3); command15 clears group0 bit0; command16 resets Script slot4 to zero.
- Command18 tests Script array index5 for equality to2. True → command20; false → command19 goto32.
- Command20 tests group0 bit27 expected set. False: commands21–26 detach BASE_DATA base54 direction3 (ArmyVanish mode18 if matching army), issue mapFill(4,5), set group0 bit1, reset Script slot5, then opcode42 at command26 ends.
- Set-bit27 path: command27 advances; command28 connects base54 direction3 to base57 direction2 (ArmyArrival mode -1 if matching army); command29 mapWrite(4,5); command30 clears group0 bit1; command31 resets Script slot5; command32 ends.

Expression action6 byte+4=1 adds the resolved literal1 to the chosen Script +0x78 slot; byte+4=0 writes literal0 when the branch resets a slot. The initial values of slots4/5 at the first event invocation have not been independently proven here; do not state a definite first/second turn for the `==1` / `==2` branches.

### 6.2 Map-specific mapFill/mapWrite consequences

Free Map section36 uses Game+0xA7E0 value36 (one-based section/scenario selector). The native mapFill dispatch has no scenario36 branch, so the two `mapFill(1,3)` / `mapFill(4,5)` calls are no-ops for this map. The native mapReWrite scenario36 branch does recognize keys `(1,3)` and `(4,5)` and appends the two fixed OverrideMapChip records to Game+0xA3E0; therefore mapWrite(1,3) and mapWrite(4,5) take that visual-overlay addition path. These mapFill/mapReWrite tables are cross-checked in both ARM slices in `MAP_EVENT_NOTES.md`.

**Confirmed control flow:** counter4's `==1` branch controls the base31↔base11 link and group0 bit0; counter5's `==2` branch controls the base54↔base57 link and group0 bit1, with group0 bit27 choosing which side of that second link transition. The command graph is forward-only. **Open:** initial values of Script slots4/5 and thus the actual turn on which either branch is first selected; whether a matching ARMY_DATA entry exists for ArmyArrival/ArmyVanish; exact visible content/meaning of the map overlay chips.

## 7. Events0–3 — short selector4 / state-specific end scripts

All four records are type4 selector4, with +19 values `0,2,1,3` mapping to SetGameEnd state slots `0,2,1,3`. All use an 8-pass ToneFunc fade-in then fade-out with RGB `(0,0,128)` and max alpha1. Their opcode1 generalMessageScript is selected from the matching STATE_DATA index; `generalId` is read dynamically from that row's +0x14, not encoded as a fixed ID.

| Event | Nested command indexes/section offsets | Dynamic generalMessage state / key | Group0 flag write | Final commands |
|---:|---|---|---|---|
| 0 (7 cmds) | 0:`0x1A57`, 1:`0x1A60`, 2:`0x1A6E`, 3:`0x1A77`, 4:`0x1A7D`, 5:`0x1A80`, 6:`0x1A88` | state0, key26; command field0=1 | set bit7 | wait20, EventText `(2,1,0,0)`, gameEndScript result1 |
| 1 (5 cmds) | 0:`0x1AAB`, 1:`0x1AB4`, 2:`0x1AC2`, 3:`0x1ACB`, 4:`0x1AD1` | state2, key26; command field0=1 | set bit9 | ScriptFuncEnd |
| 2 (5 cmds) | 0:`0x1AF3`, 1:`0x1AFC`, 2:`0x1B0A`, 3:`0x1B13`, 4:`0x1B19` | state1, key26; command field0=1 | set bit10 | ScriptFuncEnd |
| 3 (5 cmds) | 0:`0x1B3B`, 1:`0x1B44`, 2:`0x1B52`, 3:`0x1B5B`, 4:`0x1B61` | state3, key26; command field0=1 | set bit8 | ScriptFuncEnd |

For all four, command0 is `16 01 08 00 00 00 80 01` (tone in, duration8, RGB(0,0,0), maximum alpha128, wait); command1 is opcode1 generalMessageScript; command2 is `16 00 08 00 00 00 80 01` (tone out); command3 sets the per-state group0 bit; then the event-specific end/wait commands. Event0 alone adds waitScript(10), EventText `(2,1,0,0)` and gameEndScript result1. Events1–3 end with opcode42. All four generalMessage commands dynamically resolve through STATE_DATA[state]+0x14 and the native generalOffset table.

**Open:** runtime generalId values and localized EventText payloads; the per-state result semantics of the group0 bits and gameEnd result1.

## 8. Confirmed / inferred / open — Map35 triggered events

**Confirmed**
- All seven type4 event descriptors, their native selector/caller routes and the paired ARMv6/ARMv7 selector predicates are documented in §1–2.
- Event7's five-command selector7 result script, event6's complete 99-command state/flag graph, event4's 33-command counter/map-link graph, and short selector4 events0–3 are traced in §3–7.
- The 99-command event6 graph and 33-command event4 graph are forward-only; no Map32-style infinite command loop exists in these streams.
- Event4 mapFill calls are no-ops under Game+0xA7E0=36; mapWrite keys `(1,3)/(4,5)` use the scenario36 OverrideMapChip append path.

**Inferred**
- Event6's paired group0 bits track two presentation phases for each entry state; event4's Script slots4/5 are counters for two separate map-link transitions. The native mutations are Confirmed, but intent/turn schedule labels remain Inferred.

**Open**
- Initial Script +0x78 slot4/slot5 values for event4, runtime entry/union/ruin and base-count conditions, active armies on the affected links, runtime STATE_DATA generalId, localized message content and exact player-visible map-overlay meaning.

