# Map ID 38 / section 39 — structural event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Source is the original supplied `freemap.dat`, 329,995 bytes, SHA-256:
`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while `freemap.dat` section numbers are one-based; Map ID38 therefore uses section39.

Section file bounds: `[0x4CA16,0x4ECAF)`, size `0x2299` (8,857 bytes). Section SHA-256:
`78e25aff1c8ba71951853790bf8c3e10af117214c3b3c5989b197f10b558233f`.

Section dimension factors at offsets `0x597/0x598` are `27,30`.

The current-main parser tools were run against the original resource: `tools/inspect_map_pack.py`, `tools/inspect_map_event_directory.py`, and `tools/inspect_map_events.py`. The event parser consumes exactly through section offset `0x2299`, with zero trailing bytes.

## Confirmed section directory path

- Control byte at section offset `0x1243` (file offset `0x4DC59`) is `0x0C`; mode selector0, prefix byte count12, grouped `[4,4,4]`.
- Prefix records begin at `0x1244` and end at `0x12BC`.
- The chained signed-BE16 cursor table begins at `0x12BC`; first signed value is `+26`, producing initial cursor `0x12D8`.
- All 256 chained cursor reads finish at section offset `0x1E5C`, which is also the event-count byte offset. Event count is5.
- The five descriptor records and nested streams consume through exclusive section end `0x2299`; trailing bytes0.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x1244` | 0 | `0x1245` |
| 1 | 0 | `0x1245` | 6 | `0x124C` |
| 2 | 0 | `0x124C` | 8 | `0x1255` |
| 3 | 0 | `0x1255` | 12 | `0x1262` |
| 4 | 1 | `0x1262` | 8 | `0x126B` |
| 5 | 1 | `0x126B` | 6 | `0x1272` |
| 6 | 1 | `0x1272` | 4 | `0x1277` |
| 7 | 1 | `0x1277` | 10 | `0x1282` |
| 8 | 2 | `0x1282` | 12 | `0x128F` |
| 9 | 2 | `0x128F` | 14 | `0x129E` |
| 10 | 2 | `0x129E` | 14 | `0x12AD` |
| 11 | 2 | `0x12AD` | 14 | `0x12BC` |

## Confirmed event directory

Descriptor offsets below are section-relative; file offsets are derived by adding section base `0x4CA16`. Bytes +18..+20 are recorded as raw values only. They are not yet treated as proof of a caller or selector.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1E5D` | `0x4E873` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | 4 | `0x1EB1` | `0x4E8C7` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 2 | 4 | `0x1EF9` | `0x4E90F` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 3 | 4 | `0x1F41` | `0x4E957` | 99 | `05 04 00` | `a8faf30b7b5ecf4e39554abfe7bae92d50fdafdfd83002b14013d8fba971057b` |
| 4 | 4 | `0x225A` | `0x4EC70` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

Descriptor +18..+20 values are retained as bytes, not used as caller proof. In particular, do not infer that the three short event bodies with hashes matching Map37 events0–2 share the same route or semantics until their Map38 caller checks are independently matched.

## Comparative facts and evidence boundary

**Confirmed**
- Original source identity and section SHA-256.
- Section39 bounds, size, dimension factors, mode/control byte, twelve prefix entries and every prefix entry offset/length.
- Full 256-entry chained signed-BE16 cursor walk, event-count offset/value, all five descriptor locations/types/counts, raw +18..+20 bytes, native command-string hashes, exact end-of-section consumption and zero trailing bytes.
- All five records are native type4; this section contains no type0 or type1 descriptor.
- Map38 event0/1/2 native command-string hashes are identical to Map37 event0/1/2 respectively. Map38 event3's 99-command stream is different from Map37 event5's 99-command stream. This is a byte-level comparison only.

**Open**
- Native caller routes, exact `EventCheck` argument tuples, selector predicates and caller-side gates for events0–4 in ARMv6 and ARMv7.
- Whether any record is run at startup or through a particular process path; do not infer this from event type alone.
- Command-level control flow, state mutations, runtime branch values, message labels, resource names and player-facing meaning for all five bodies.

## Next bounded native action

Audit all five type4 records against actual native callers in ARMv6 and ARMv7. Match `EventCheck` call arguments and selector-specific readers; record exact PCs, guard predicates, state ownership and negative callsite results. Use the raw +18..+20 fields and shared command hashes only as search leads. Once each route is proven, decode the three short bodies and the distinct 99-command event3 graph. Do not copy Map37's caller assignments or body interpretation without a Map38-specific match.

## 4. Native type-4 caller routes (paired ARMv6 / ARMv7)

Map38 descriptors are matched to actual EventCheck callsites and selector readers, not assigned a route merely from descriptor index or the Map37 comparison. The executable callsites are shared across Free Map sections; the descriptor matching below is specific to section39.

### 4.1 Events0–2 — selector4, SetGameEnd state slots0,2,1

Scene::Game::SetGameEnd entry: ARMv7 `0x15CA4`, ARMv6 `0x167B8`. For each state0..3, the caller reaches these checks only if the corresponding Game+0xA7EC bit is enabled, the corresponding completion flag in Game+0xA810 is false, and `GetSoldier(state)==0`. It sets the completion flag before the calls.

| State | EventCheck arguments | ARMv7 call | ARMv6 call |
|---:|---|---:|---:|
| 0 | `(4,4,0,0)` | `0x15D1C` | `0x16830` |
| 1 | `(4,4,1,0)` | `0x15DA0` | `0x168B4` |
| 2 | `(4,4,2,0)` | `0x15E28` | `0x1693C` |
| 3 | `(4,4,3,0)` | `0x15EB0` | `0x169C4` |

Selector4 compares signed descriptor byte +19 exactly against EventCheck argument3; descriptor +20 is not read. The fourth EventCheck argument is the return value from `GetSoldier(state)`, which the caller has just required to be zero. Thus the exact tuples are `(4,4,state,0)`, not `(4,4,state,state)`. Event0 descriptor file offset `0x4E873` (+18..+20 `04 00 00`) matches state0; event1 `0x4E8C7` (`04 02 00`) matches state2; event2 `0x4E90F` (`04 01 00`) matches state1. Section39 has no selector4 descriptor with +19=3 even though the state3 native callsite exists.

### 4.2 Event3 — selector5, SetBaseUser owner-change path

Event3 descriptor file offset `0x4E957`, raw +18..+20=`05 04 00`. Selector5 reads signed byte +19 only: value4 is its wildcard; byte +20 is not read.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` reaches `EventCheck(4,5,newOwner,0)` only after the selected BASE_DATA record passes the -1 sentinel guard and only when its existing owner differs from `newOwner`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| BASE_DATA sentinel test | `0x2CEFC–0x2CF08` | `0x2DE74–0x2DE80` |
| existing-owner/newOwner compare | `0x2CF10` | `0x2DE88` |
| EventCheck call | `0x2CF38` | `0x2DEB0` |

The existing-owner dword is tested against -1 first; that branch bypasses EventCheck. Equal old/new owners also skip the call. Only a valid record with an actual owner change reaches `(4,5,newOwner,0)`.

### 4.3 Event4 — selector7, CheckExtraEvent reference state0

Event4 descriptor file offset `0x4EC70`, raw +18..+20=`07 00 00`. Selector7 reads signed descriptor byte +19 as its reference-state index; byte +20 is not read.

| CheckExtraEvent | ARMv7 | ARMv6 |
|---|---:|---:|
| Function entry | `0x6F86C` | `0x7109C` |
| Selector7 branch | `0x6F9A4` | `0x711D4` |

With reference state0, the global predicate requires `isEntryState(0)==true` and `isRuinState(0)==false`. For every other state i=0..3, a non-entry state adds no constraint; an entry state must either satisfy `IsUnion(0,i)` or `isRuinState(i)==true`. Any other entry-state fails the selector.

SetGameEnd calls selector7 `(4,7,state,state)` immediately after selector4 on each per-state caller branch, with the same Game+0xA7EC/completion/GetSoldier gates described in §4.1. The event4 candidate's reference remains state0 for each check; actual reservation depends on the global selector7 predicate and EventCheck's outer `hasWinner`/queue logic. Do not claim exactly one reservation or a live trigger observation from the callsite alone.

**Confirmed:** all five Map38 descriptors match native caller routes in both architecture slices: event0→selector4/state0; event1→selector4/state2; event2→selector4/state1; event3→selector5/guarded SetBaseUser owner change; event4→selector7/reference state0 through SetGameEnd.

**Open:** runtime values of per-state SetGameEnd gates, old/new BASE_DATA owners, entry/ruin bits and union relations; whether any particular route is taken in a live Map38 session; potential repeated checks/reservations for selector7; nested command-body effects.

## 5. Four short bodies — exact cross-map comparison and decode

After the caller matching in §4, the four short native command streams were compared byte-for-byte against the already decoded Map37 records. These SHA-256 matches cover the complete concatenated marker+payload strings (signed-length wire bytes excluded), not only the first command:

| Map38 event | Native command-string SHA-256 | Byte-identical Map37 body |
|---:|---|---|
| 0 | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` | Map37 event0 |
| 1 | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` | Map37 event1 |
| 2 | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` | Map37 event2 |
| 4 | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` | Map37 event6 |

Because the strings are byte-identical and the Map38 caller routes are independently matched in §4, their native command interpretations carry over exactly:

### 5.1 Event0 — selector4 / SetGameEnd state0 (7 commands)

1. `16 01 08 00 00 00 80 01` — black tone-in, direction1, duration8 ToneFunc updates, RGB(0,0,0), maximum alpha128, wait flag1.
2. `01 1A 1F 01 00 01 02 02 03 02 02 02 02` — generalMessageScript selected STATE_DATA state0; its numeric EventText tuple remains conditional on runtime generalId.
3. `16 00 08 00 00 00 80 01` — tone-out, direction0, same duration/color, wait flag1.
4. `04 00 00 07 01` — set group0 bit7.
5. `1C 0A` — waitScript(10), 20 Script wait-update passes.
6. `00 01 5B 02 00 01 00` — addEventText(2,1,0,0).
7. `28 01` — gameEndScript numeric result1; stores Game+0xA850=1 and clears the Script stack.

### 5.2 Event1 — selector4 / SetGameEnd state2 (5 commands)

1. Tone-in duration8.
2. generalMessageScript selected STATE_DATA state2, dynamic generalId and EventText tuple.
3. Tone-out duration8.
4. Set group0 bit9.
5. ScriptFuncEnd.

### 5.3 Event2 — selector4 / SetGameEnd state1 (5 commands)

1. Tone-in duration8.
2. generalMessageScript selected STATE_DATA state1, dynamic generalId and EventText tuple.
3. Tone-out duration8.
4. Set group0 bit10.
5. ScriptFuncEnd.

For events0–2, the generalMessageScript command uses cmd[+1]=26, cmd[+3]=1 and dynamic bytes `[2,2,3,2,2,2,2]`. For runtime generalId g=0..6 its EventText tuple is `(1,26+g,g+1,cmd[6+g]+generalOffset[g])`, where field3 is `[2,7,13,17,26,31,36]`. Values outside0..6 invoke the native out-of-string read behavior already documented for Map37; do not fabricate a key.

### 5.4 Event4 — selector7 / reference state0 (5 commands)

1. `1C 0A` — wait20 update passes.
2. `00 00 5B 02 00 01 00` — addEventText(2,0,0,0).
3. `1C 0A` — wait20 update passes.
4. `01 0B A9 00 00 01 00 00 01 00 01 01 01` — generalMessageScript selected STATE_DATA state0; tuple depends on generalId.
5. `28 00` — gameEndScript numeric result0; stores Game+0xA850=0 and clears the Script stack.

For event4's generalMessageScript, cmd[+1]=11, cmd[+3]=0, selected state0 and cmd[+6..+12]=`[0,0,1,0,1,1,1]`. For generalId g=0..6 its tuple is `(0,11+g,g+1,cmd[6+g]+generalOffset[g])`, with field3 `[0,5,11,15,25,30,35]`. Runtime generalId and visible text remain unknown.

**Confirmed:** all four short Map38 bodies are exact byte copies of already traced Map37 bodies. Their new Map38 caller routes are independently proved; the command stream match is used only after route matching. Event0 has gameEnd result1; event4 has gameEnd result0; events1/2 end with ScriptFuncEnd.

**Open:** runtime caller gates and state generalId values, localized message names, and whether the corresponding Map38 trigger predicates occur in a live session. The distinct 99-command event3 body remains to be decoded.

## 6. Event3 — 99-command selector5 / SetBaseUser body

Event3 is type4, descriptor file offset `0x4E957`, and is reached through the guarded SetBaseUser owner-change route in §4.2. Its complete 99-command stream is compared byte-by-byte against Map37 event5 (also a 99-command selector5 stream). The two command lists have the same opcode at every index and are byte-identical except for exactly five threshold bytes:

| Command index | Map37 event5 final byte | Map38 event3 final byte | Native predicate in Map38 |
|---:|---:|---:|---|
| 1 | `0x12` (18) | `0x14` (20) | `20 <= neutralBaseCount` → short-circuit when neutral count **>=20** |
| 6 | `0x1E` (30) | `0x24` (36) | `36 <= state0 base count` → first-pass gate **>=36** |
| 18 | `0x1E` (30) | `0x24` (36) | `36 <= state3 base count` → first-pass gate **>=36** |
| 30 | `0x1E` (30) | `0x24` (36) | `36 <= state2 base count` → first-pass gate **>=36** |
| 42 | `0x1E` (30) | `0x24` (36) | `36 <= state1 base count` → first-pass gate **>=36** |

All other bytes in all 99 resulting native command strings match Map37 event5 exactly. The second/low-count phase thresholds remain literal4 with operator5, i.e. `4 >= baseCount` → base count **<=4**. Category0 uses the shared native B op A operand order described in docs/MAP_EVENT_NOTES.md.

### 6.1 Verified command graph and opcode inventory

The Map38 body has the same 99-record command inventory and forward-only branch graph as Map37 event5:

| Opcode | Count | Role |
|---:|---:|---|
| `0x25` | 33 | ifScript / category checks |
| `0x26` | 15 | gotoScript |
| `0x29` | 10 | shared command-cursor advance |
| `0x16` | 16 | toneScript |
| `0x01` | 8 | generalMessageScript |
| `0x04` | 16 | flagScript |
| `0x2A` | 1 | ScriptFuncEnd |

An independent pass over all command records validates 48 conditional/unconditional branch edges; every target is strictly greater than its source index and the maximum target is98. There are no backward edges or cycles. The global command1 short-circuit goes to command98. The four high-count state blocks are in order state0,3,2,1 at command groups 3–13, 15–25, 27–37 and 39–49. The low-count blocks repeat state order0,3,2,1 at groups51–61,63–73,75–85 and87–96. A successful body exits through command97 shared advance and command98 ScriptFuncEnd.

Type1 expression arguments are: arg0=`getNeutralBaseCount()`; arg1..4=`getBaseCount(arg-1)` for state slots0..3. The four high-count tests are therefore state0/3/2/1 `>=36`, and the four low-count tests are state0/3/2/1 `<=4`.

### 6.2 Eight mutually exclusive presentation/action bodies

Every selected body uses the same tone-in/generalMessageScript/tone-out sequence and then updates two group0 marker bits. The action graph and all command indices are exactly those in Map37 event5 §8.3, with the five threshold substitutions above:

| Phase | State slot | Body commands | General message | Group0 writes | Exit |
|---|---:|---:|---:|---|---:|
| High, count >=36 | 0 | 8–12 | 9 | set bit14; clear bit21 | goto13 → 97 |
| High, count >=36 | 3 | 20–24 | 21 | set bit15; clear bit22 | goto25 → 97 |
| High, count >=36 | 2 | 32–36 | 33 | set bit16; clear bit23 | goto37 → 97 |
| High, count >=36 | 1 | 44–48 | 45 | set bit17; clear bit24 | goto49 → 97 |
| Low, count <=4 | 0 | 56–60 | 57 | clear bit14; set bit21 | goto61 → 97 |
| Low, count <=4 | 3 | 68–72 | 69 | clear bit15; set bit22 | goto73 → 97 |
| Low, count <=4 | 2 | 80–84 | 81 | clear bit16; set bit23 | goto85 → 97 |
| Low, count <=4 | 1 | 92–96 | 93 | **clear bit16**; set bit24 | fall through97 |

All tone-in commands are `16 01 06 00 00 00 80 01`; tone-out commands are `16 00 06 00 00 00 80 01`. Duration is six ToneFunc update calls, RGB(0,0,0), maximum alpha128, wait flag1. Each action body performs one dynamic generalMessageScript between the two tone commands, then the group0 mutations.

### 6.3 Dynamic generalMessageScript and raw command anomalies

The eight opcode1 commands are byte-identical to Map37 event5. They select STATE_DATA states0,3,2,1 in each of the two phases and derive the EventText tuple from each state's runtime `generalId` g. The native tuple is `(cmd[+3], cmd[+1]+g, g+1, cmd[6+g]+generalOffset[g])`. For valid in-string g=0..6:

| Commands | Selected states | cmd[+1] | cmd[+6..+12] | field3 for g=0..6 |
|---|---|---:|---|---|
| 9,21,33 | 0,3,2 | 61 | `1,1,1,0,1,1,1` | `1,6,11,15,25,30,35` |
| 45 | 1 | 61 | `1,1,1,1,0,1,1` | `1,6,11,16,24,30,35` |
| 57,69,81,93 | 0,3,2,1 | 75 | `2,2,2,2,2,2,0` | `2,7,12,17,26,31,34` |

The command strings are 13 bytes long; the native handler has no local bounds check for `cmd[6+g]`. Values g>6 therefore retain the native out-of-string read behavior and are not assigned fabricated keys or text. The generalOffset table and paired handler PCs are in Map37 §8.4 / docs/MAP_EVENT_NOTES.md.

Two raw-data anomalies from the common graph are preserved in Map38 without correction:
- Command39 checks `isEntryState(2)==0`, while the associated marker/count group is state1; the later low-count state1 group at command87 checks `isEntryState(1)==0`.
- The final low-count state1 action's command95 clears group0 bit16 (`04 00 00 10 00`), not bit17.

**Confirmed:** all 99 Map38 event3 commands are accounted for. Relative to Map37 event5, only the global neutral-base threshold changes18→20 and the four high-count thresholds change30→36. The body otherwise has the same 48 forward-only edges, eight mutually exclusive tone/message/flag bodies, marker writes, dynamic generalMessage operands and the same two raw anomalies.

**Open:** live neutral/state base counts, entry-state and group0 bits, runtime generalIds, whether SetBaseUser's outer trigger and any body branch occur in a live Map38 session, localized message content and authored flag meaning.
