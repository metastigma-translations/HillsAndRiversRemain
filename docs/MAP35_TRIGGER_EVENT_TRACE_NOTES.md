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

`Scene::Game::SetGameEnd()` calls `EventCheck(4,4,state,state)` for state indexes 0,1,2,3. Selector4 compares the descriptor's signed byte +19 exactly against EventCheck argument3; +20 is not part of this selector. Thus Map35 type4 records match as follows:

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

`SetGameEnd()` also calls `EventCheck(4,7,state,state)` immediately after each per-state selector4 call. V7 call PCs: `0x15D34`, `0x15DB8`, `0x15E40`, `0x15EC8`; V6: `0x16848`, `0x168CC`, `0x16954`, `0x169DC`. The same per-state SetGameEnd gates described above apply. Selector7 reads signed descriptor byte +19 as its reference state and does not read +20.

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
| 4 | `0x207F` | `0x490FA` | `28 00` — gameEndScript result0; clears ScriptStack and exits current ScriptFunc. |

Opcode1 resolves `generalId` dynamically from STATE_DATA[0]+0x14, then calls addEventText with `(cmd[+3], cmd[+1]+generalId, generalId+1, cmd[6+generalId]+generalOffset[generalId])`. Preserve the dynamic lookup and numeric tuple; it is not a fixed message ID until the runtime `generalId` is known. Event7's final opcode40 exits immediately; no opcode42 follows.

## 4. Remaining type-4 scripts — active work

Still to trace from their native command strings: selector1 event4 (33 commands), selector5 event6 (99 commands), plus selector4 events0–3 (7/5/5/5 commands). The caller map above proves how each descriptor can be selected; it does not yet close those command bodies. The event5 type1 startup script is documented separately in `GAME_SCENE_STARTUP_CALLER_CENSUS_NOTES.md` and is not part of the seven type4 scripts.

**Confirmed:** all seven Map35 type4 descriptors have exact native caller routes and selector predicates above, on both ARMv6 and ARMv7. Event7's five-command payload is decoded to its terminal gameEnd result0.

**Inferred:** event7 represents a relation-dependent SetGameEnd result for reference state0; no player-facing narrative meaning is assigned.

**Open:** all remaining type4 command bodies, their state/flag mutations and resource effects; runtime state of entry/union/ruin predicates at trigger time; numeric EventText/general-message labels.
