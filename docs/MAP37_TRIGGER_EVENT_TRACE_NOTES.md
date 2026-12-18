# Map ID 37 / section 38 — structural trigger/event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Source is the original supplied `freemap.dat`, 329,995 bytes, SHA-256:
`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while `freemap.dat` section numbers are one-based; Map ID 37 therefore uses section 38.

Section file bounds: `[0x4AAAF,0x4CA16)`, size `0x1F67` (8,039 bytes). Section SHA-256:
`545ac5077deeac30b5e001a8792b32210f62abe426fcf6f9f6629f878aec072f`.

The current-main parser tools were used on the original resource: `tools/inspect_map_pack.py`, `tools/inspect_map_event_directory.py`, and `tools/inspect_map_events.py`. The event parser output reports exact consumption through section offset `0x1F67`, with zero trailing bytes.

## Confirmed section directory path

- Dimension factors at section offsets `0x597/0x598`: `24,24`.
- Control byte at section offset `0x0E9B`: `0x0C`; mode selector 0, prefix byte count 12, grouped as `[4,4,4]`.
- Prefix records begin at `0x0E9C` and end at `0x0F14`.
- The chained signed-BE16 cursor table begins at `0x0F14`; the first signed value is `+26`, producing initial cursor `0x0F30`.
- All 256 chained cursor reads finish at section offset `0x1AB4`, which is also the event-count byte offset. Event count is 7.
- The seven event records and nested streams consume through exclusive section end `0x1F67`; trailing bytes: 0.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0E9C` | 0 | `0x0E9D` |
| 1 | 0 | `0x0E9D` | 6 | `0x0EA4` |
| 2 | 0 | `0x0EA4` | 8 | `0x0EAD` |
| 3 | 0 | `0x0EAD` | 12 | `0x0EBA` |
| 4 | 1 | `0x0EBA` | 8 | `0x0EC3` |
| 5 | 1 | `0x0EC3` | 6 | `0x0ECA` |
| 6 | 1 | `0x0ECA` | 4 | `0x0ECF` |
| 7 | 1 | `0x0ECF` | 10 | `0x0EDA` |
| 8 | 2 | `0x0EDA` | 12 | `0x0EE7` |
| 9 | 2 | `0x0EE7` | 14 | `0x0EF6` |
| 10 | 2 | `0x0EF6` | 14 | `0x0F05` |
| 11 | 2 | `0x0F05` | 14 | `0x0F14` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets are derived by adding section base `0x4AAAF`. The three bytes listed are raw descriptor bytes `+18..+20`; their route meaning is not assigned in this structural checkpoint.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1AB5` | `0x4C564` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | 4 | `0x1B09` | `0x4C5B8` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 2 | 4 | `0x1B51` | `0x4C600` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 3 | 4 | `0x1B99` | `0x4C648` | 5 | `04 03 00` | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 4 | 1 | `0x1BE1` | `0x4C690` | 3 | `00 00 00` | `51d357b08a97ee1b525cba1aa34098a0a8c0e8282a9ef9866c28969782d38033` |
| 5 | 4 | `0x1C0F` | `0x4C6BE` | 99 | `05 04 00` | `451ad46e592317b10b42f13226bbed440d071c3076fee5fc4a7d24cb3cdcf4b3` |
| 6 | 4 | `0x1F28` | `0x4C9D7` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

Descriptor +18..+20 values are retained as bytes, not used as proof of a caller. In particular, do not assume event-index order is execution order or assign selector semantics before matching native `EventCheck` call arguments and selector-specific readers.

## Evidence boundary

**Confirmed**
- Original source identity and section SHA-256.
- Section 38 bounds, dimensions factors, control/mode byte, prefix count/group sizes and every prefix entry offset/length.
- Full 256-entry chained signed-BE16 cursor walk, event count offset/value, all seven descriptor locations/types/counts, raw +18..+20 bytes, native command-string hashes, exact end-of-section consumption and zero trailing bytes.
- Event 4 is type1 and has three nested records; the remaining six descriptors are type4. These are native numeric types only.

**Open**
- Native caller routes, exact `EventCheck` argument tuples, selector predicates and caller-side gates for events0–3,5,6 in ARMv6 and ARMv7.
- Whether event4/type1 follows the same deferred-start reservation route observed on prior Free Map sections; this must be established from the section and runtime mode path, not assumed.
- Command-level control flow, state mutations, runtime branch values, message labels, resource names and player-facing meaning for all seven bodies.

## Next bounded native action

Audit the six type4 records' native callers and selector-specific routes in both ARMv6 and ARMv7, preserving exact PCs, argument tuples, guard conditions and negative callsite results. Use the raw descriptor bytes only as search leads. Then trace the type1 record's EventDataInit scheduling and relevant RunStartScript path separately. Only after caller/scheduling matches are proven should nested bodies be decoded. Keep the 99-command event5 body for the route actually proved by its native caller; do not assume its descriptor's +18..+20 bytes imply the route without the selector reader proof.

## 4. Native type-4 caller routes (paired ARMv6 / ARMv7)

The Map37 descriptor bytes are matched against actual native EventCheck call arguments and the selector-specific CheckExtraEvent readers. The record index is not used to assign a route.

### 4.1 Events0–3 — selector4, all four SetGameEnd state slots

Scene::Game::SetGameEnd iterates state slots 0..3. For each slot, the caller proceeds only when the corresponding bit in Game+0xA7EC is enabled, that slot's completion flag in the four-element Game+0xA810 boolean array is still false, and GetSoldier(state)==0. It sets the completion flag before issuing the two EventCheck calls. The code is paired across both architecture slices:

| State | Selector4 EventCheck | Selector7 EventCheck | ARMv6 selector4 | ARMv7 selector4 |
|---:|---|---|---:|---:|
| 0 | `(4,4,0,0)` | `(4,7,0,0)` | `0x16830` | `0x15D1C` |
| 1 | `(4,4,1,0)` | `(4,7,1,0)` | `0x168B4` | `0x15DA0` |
| 2 | `(4,4,2,0)` | `(4,7,2,0)` | `0x1693C` | `0x15E28` |
| 3 | `(4,4,3,0)` | `(4,7,3,0)` | `0x169C4` | `0x15EB0` |

SetGameEnd entry: ARMv7 `0x15CA4`, ARMv6 `0x167B8`. The selector7 calls immediately follow the selector4 calls for each state:

| State | ARMv7 selector7 call | ARMv6 selector7 call |
|---:|---:|---:|
| 0 | `0x15D34` | `0x16848` |
| 1 | `0x15DB8` | `0x168CC` |
| 2 | `0x15E40` | `0x16954` |
| 3 | `0x15EC8` | `0x169DC` |

Selector4 compares the signed descriptor byte +19 exactly against EventCheck argument3; descriptor +20 is not read. Therefore Map37 records map as follows:

| Event | Raw +18..+20 | Selector4 state |
|---:|---|---:|
| 0 | `04 00 00` | 0 |
| 1 | `04 02 00` | 2 |
| 2 | `04 01 00` | 1 |
| 3 | `04 03 00` | 3 |

These are conditional trigger routes, not unconditional script starts. The corresponding state bit, completion flag and zero-soldier guard must pass before the caller reaches that state's EventCheck. For both selector4 and selector7, the fourth argument is the retained `GetSoldier(state)` return; under the required zero guard it is0, not a duplicate state index.

### 4.2 Event5 — selector5, SetBaseUser owner-change path

Event5 is type4, descriptor section offset `0x1C0F`, file offset `0x4C6BE`, raw +18..+20=`05 04 00`. Its selector5 reader uses signed descriptor byte +19 only: value4 is the wildcard, and +20 is not read.

Scene::Game::SetBaseUser(int x,int y,int newOwner) calls `EventCheck(4,5,newOwner,0)` only after the selected BASE_DATA record passes the native sentinel guard and only when its existing owner differs from `newOwner`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| BASE_DATA sentinel test | `0x2CEFC–0x2CF08` | `0x2DE74–0x2DE80` |
| existing-owner/newOwner compare | `0x2CF10` | `0x2DE88` |
| EventCheck call | `0x2CF38` | `0x2DEB0` |

The existing-owner dword is checked against -1 before the owner comparison; that sentinel branch bypasses EventCheck. When the owners are equal, the caller takes the non-trigger branch. When they differ, it passes `(4,5,newOwner,0)`. Thus event5 is eligible on a real owner change after the sentinel guard, not on every SetBaseUser call.

### 4.3 Event6 — selector7, SetGameEnd entry/union/ruin relation predicate

Event6 is type4, descriptor section offset `0x1F28`, file offset `0x4C9D7`, raw +18..+20=`07 00 00`. The selector7 branch in CheckExtraEvent reads signed descriptor byte +19 as the reference state and does not read +20:

| CheckExtraEvent | ARMv7 | ARMv6 |
|---|---:|---:|
| function entry | `0x6F86C` | `0x7109C` |
| selector7 branch | `0x6F9A4` | `0x711D4` |

The predicate is global over the four state slots:

1. The reference state (Map37 value0) must satisfy `isEntryState(0)==true`.
2. It must also satisfy `isRuinState(0)==false`.
3. For every other state `i=0..3`, if `isEntryState(i)` is false it adds no constraint. If it is an entry state, it must either be unioned with reference state0 (`IsUnion(0,i)`) or itself be a ruin (`isRuinState(i)==true`). Any other entry-state fails the selector.

SetGameEnd calls selector7 `(4,7,state,state)` immediately after selector4 on each per-state gate. Consequently the Map37 event6 candidate is tested from those per-state SetGameEnd callsites whenever their caller-side gates pass; the descriptor's reference remains state0 for every such check. This does not imply the event is queued unconditionally or exactly once: each call remains subject to the per-state gate, the global selector7 predicate and the outer EventCheck winner/queue logic.

**Confirmed:** all six Map37 type4 descriptors now have native caller matches in the two architecture slices: events0–3 match selector4 state slots0,2,1,3; event5 matches selector5 in SetBaseUser's guarded owner-change branch; event6 matches selector7's reference-state0 relation predicate through SetGameEnd.

**Open:** runtime values of the four SetGameEnd gates, existing/new owners, entry/ruin states and union relations; whether any particular route is taken in a live Map37 session; how often event6 is reserved when more than one per-state check occurs; actual script-body control flow/effects.

## 5. Event4/type1 startup scheduling for Map37

Event4 is the only type1 descriptor in section38. It begins at section offset `0x1BE1` / file offset `0x4C690`; its descriptor byte +6 is zero, so `IsEventAppear(4)` takes its unconditional-success branch. EventDataInit type1 stores event index4 in the single pending word `Script+0x118`; it does not reserve the event in the EventDataInit loop. The other six records are type4 and EventDataInit performs no queue mutation for them.

Map37 uses the second `Game::updateMapView()` mask, not the first mask used by Map IDs29–36:

- The caller first requires `Game+0x43A1 != 0` and `Game+0xA7E4` equal to 1 or 5. For the Free Map selector1 path, it reads map ID from `Game+0xA7E0`.
- The first mask tests map IDs29..36 using `1 << (mapID-29)` against `0xBF`. Map ID37 gives offset8, which is outside the first mask's accepted 0..7 range, so it falls through.
- The caller then requests BGM index3 (`Manager::playBgm(3)` at ARMv7 `0x172A8`, ARMv6 `0x17E58`) and tests the second mask. It computes `mapID-10`; for map ID37 this is 27.
- The second mask is `0x2A06FFC3` (literal at ARMv7 `0x1730C`, ARMv6 `0x17EC8`). Bit27 is set (`0x08000000`), so the branch selects process1 and reaches the common `RunStartScript` call at ARMv7 `0x17288`, ARMv6 `0x17E38`.
- `RunStartScript` (ARMv7 `0x70CD0`, ARMv6 `0x724FC`) sees pending index4, calls `ReserveScript(4)`, clears `Script+0x118` to -1, sets byte `Script+0xB48` to1, and returns. There is no type0 record in section38, so no earlier type0 event occupies the queue; event4 is the first event reserved by this section's startup path.

Thus Map37's type1 event4 is not waiting for a neutral-base selection like the special Map35 route; the second updateMapView mask consumes it directly for map ID37 under the stated selector/continuation gates. This establishes the reservation route, not a live runtime observation. The later `toStartAnimation()` has its own selector1 RunStartScript call (ARMv7 `0x151C4`, ARMv6 `0x15C9C`); because the pending slot was cleared by the earlier MapView path, that call does not reserve index4 a second time.

**Confirmed:** the Map37 type1 pending index is event4; Map ID37 matches bit27 of the second mask and reaches RunStartScript from updateMapView on the selector1/continuation path. The section has no type0 event.

**Open:** actual runtime values of `Game+0x43A1`, `Game+0xA7E4`, `Game+0xA7E0`; whether the script queue is active/drained before the later YAS transition on this exact map; command-level body of event4 and player-facing meaning.

## 6. Event4 — three-command deferred type1 startup body

Section5 proves that EventDataInit stores event index4 in Script+0x118 and the Map37 second-mask `updateMapView()` route later passes it to RunStartScript. There is no type0 descriptor in section38, so event4 is the first event reserved by the startup route.

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 waitScript(10): stores 20 Script/EventCtrl wait-update passes. |
| 1 | `00 DA 5B 02 00 01 00` | Opcode0 messageScript: `addEventText(2,218,0,0)`. These are numeric fields only; localized text is not assigned. |
| 2 | `1C 0A` | Opcode28 waitScript(10): another 20 wait-update passes. |

The stream is linear and contains no branch, flag mutation, BGM/SE/effect command or explicit opcode42 terminator. Both waits are ordinary blocking Script state28 waits. The message command is submitted between them.

The nested-command list contains exactly three records and ends at the native section boundary for this event. As with other bounded event lists, do not append a synthetic ScriptFuncEnd record that is not present in the resource. The first wait and second wait account for 40 Script/EventCtrl wait-update passes total, not seconds or guaranteed rendered frames.

**Confirmed:** Map37's only type1 startup record is event4; after the second-mask RunStartScript route it executes wait20 → numeric EventText tuple (2,218,0,0) → wait20, then exits at the nested-list boundary.

**Open:** live values of the MapView continuation/mode gates, actual runtime dispatch timing, localized message content and authored purpose.

## 7. Five short type-4 bodies — command decode

Caller-to-body mapping established in section4:
- event0 → selector4, SetGameEnd state0;
- event1 → selector4, state2;
- event2 → selector4, state1;
- event3 → selector4, state3;
- event6 → selector7, SetGameEnd selector predicate with reference state0.

### 7.1 Events0–3 — tone / generalMessage / state flag

All four records use the same five- or seven-command pattern. Native strings are shown marker+payload; the signed-length wire byte is excluded.

| Event | Index | Native string hex | Decode |
|---:|---:|---|---|
| 0 | 0 | `16 01 08 00 00 00 80 01` | toneScript direction1; duration8 ToneFunc updates; RGB `(0,0,0)`; max alpha128; wait flag1. |
| 0 | 1 | `01 1A 1F 01 00 01 02 02 03 02 02 02 02` | generalMessageScript; STATE_DATA index0 supplies the dynamic generalId. |
| 0 | 2 | `16 00 08 00 00 00 80 01` | toneScript direction0 (fade out), same duration/color/alpha, wait flag1. |
| 0 | 3 | `04 00 00 07 01` | flagScript: group0 bit7, operation1 (set). |
| 0 | 4 | `1C 0A` | waitScript(10) = 20 Script wait-update passes. |
| 0 | 5 | `00 01 5B 02 00 01 00` | messageScript → addEventText(2,1,0,0). |
| 0 | 6 | `28 01` | gameEndScript: numeric result1; stores Game+0xA850=1 and clears the Script stack. |
| 1 | 0 | `16 01 08 00 00 00 80 01` | toneScript direction1; duration8; RGB `(0,0,0)`; max alpha128; wait flag1. |
| 1 | 1 | `01 1A 1F 01 02 01 02 02 03 02 02 02 02` | generalMessageScript; STATE_DATA index2 supplies generalId. |
| 1 | 2 | `16 00 08 00 00 00 80 01` | toneScript direction0 fade out; wait flag1. |
| 1 | 3 | `04 00 00 09 01` | flagScript: group0 bit9, operation1 (set). |
| 1 | 4 | `2A` | ScriptFuncEnd. |
| 2 | 0 | `16 01 08 00 00 00 80 01` | toneScript direction1; duration8; RGB `(0,0,0)`; max alpha128; wait flag1. |
| 2 | 1 | `01 1A 1F 01 01 01 02 02 03 02 02 02 02` | generalMessageScript; STATE_DATA index1 supplies generalId. |
| 2 | 2 | `16 00 08 00 00 00 80 01` | toneScript direction0 fade out; wait flag1. |
| 2 | 3 | `04 00 00 0A 01` | flagScript: group0 bit10, operation1 (set). |
| 2 | 4 | `2A` | ScriptFuncEnd. |
| 3 | 0 | `16 01 08 00 00 00 80 01` | toneScript direction1; duration8; RGB `(0,0,0)`; max alpha128; wait flag1. |
| 3 | 1 | `01 1A 1F 01 03 01 02 02 03 02 02 02 02` | generalMessageScript; STATE_DATA index3 supplies generalId. |
| 3 | 2 | `16 00 08 00 00 00 80 01` | toneScript direction0 fade out; wait flag1. |
| 3 | 3 | `04 00 00 08 01` | flagScript: group0 bit8, operation1 (set). |
| 3 | 4 | `2A` | ScriptFuncEnd. |

Opcode22 toneScript reads +1 direction, +2 duration, +3..+5 RGB, +6 max alpha, +7 signed wait flag. For all four events, each tone command yields state22 and releases it after eight ToneFunc calls. Nonzero direction fades the overlay in and leaves it at maximum alpha; zero direction fades it out and disables it at completion. Red, green and blue are all0; maximum alpha is128. These are EventCtrl update counts, not seconds or proven rendered frames.

Opcode1 is generalMessageScript, not effectScript (effectScript is opcode18). It reads the selected state from command byte+4, then reads that state's STATE_DATA+0x14 generalId. It calls addEventText with:
- field0 = unsigned cmd[+3];
- field1 = unsigned cmd[+1] + generalId;
- field2 = generalId + 1;
- field3 = unsigned cmd[6 + generalId] + generalOffset[generalId].

For events0–3, cmd[+1]=26, cmd[+3]=1 and the command payload bytes +6..+12 are `[2,2,3,2,2,2,2]`. Therefore, conditional on a runtime generalId g, the numeric tuple is `(1, 26+g, g+1, cmd[6+g]+generalOffset[g])`. For g=0..6, field3 resolves respectively to `[2,7,13,17,26,31,36]`. Do not assume one of these rows without reading the actual selected STATE_DATA generalId; the Free Map selected-general source is dynamic. The command string is 13 bytes; the native handler has no local bounds check for `cmd[6+generalId]`, so values above6 require preserving the native out-of-string read behavior rather than fabricating bytes.

The opcode1 handler queues the EventText, sets Script+0x110=0, increments Script+0x10C once and returns1. It yields to the normal message display path; it does not take the common synchronous command-increment path. The message's visible text/resource name is not assigned.

Event0 then sets group0 bit7, waits20 update passes, submits `addEventText(2,1,0,0)`, and ends with numeric gameEnd result1. Events1,2,3 set group0 bit9, bit10, bit8 respectively after the tone-out and finish with ScriptFuncEnd. These are group0 mutations; the special group2 SaveData::Skip copy/save path is not invoked.

### 7.2 Event6 — selector7 reference-state0 body

| Index | Native string hex | Decode |
|---:|---|---|
| 0 | `1C 0A` | waitScript(10) = 20 Script wait-update passes. |
| 1 | `00 00 5B 02 00 01 00` | messageScript → addEventText(2,0,0,0). |
| 2 | `1C 0A` | waitScript(10) = another 20 wait-update passes. |
| 3 | `01 0B A9 00 00 01 00 00 01 00 01 01 01` | generalMessageScript; selected STATE_DATA index0 supplies dynamic generalId. |
| 4 | `28 00` | gameEndScript: numeric result0; stores Game+0xA850=0 and clears the Script stack. |

For event6's opcode1 string, cmd[+1]=11, cmd[+3]=0, selected state index=`cmd[+4]=0`, and cmd[+6..+12] is `[0,0,1,0,1,1,1]`. Conditional on runtime generalId g, the EventText tuple is `(0,11+g,g+1,cmd[6+g]+generalOffset[g])`. For g=0..6, field3 resolves `[0,5,11,15,25,30,35]`. This remains dynamic until STATE_DATA[0].generalId is known. As above, generalId above6 indexes beyond the 13-byte command string; the native function has no local bounds check.

Event6 has two Script wait intervals (40 update passes total), one fixed numeric EventText tuple and one dynamic generalMessageScript submission, then gameEnd result0. There are no tone, BGM, SE or flag commands in this body.

### 7.3 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| toneScript | `0x6D990` | `0x6F18C` |
| generalMessageScript | `0x6F654` | `0x70E80` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| waitScript | `0x6DA08` | `0x6F204` |
| flagScript | `0x701FC` | `0x71A34` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

The paired slices consume the same operand positions and preserve the same state transitions. Handler details and the generalOffset table are documented in docs/MAP_EVENT_NOTES.md, including the state-generalId dependency and dynamic `cmd[6+generalId]` read. Do not assign localized names or normalize the command into a fixed message key.

**Confirmed:** all five short type4 command streams (events0–3 and6) are decoded. Event0 has a seven-command tone/message/flag/wait/message/result1 sequence; events1–3 each have a five-command tone/general-message/tone/flag sequence; event6 has wait/message/wait/dynamic-general-message/result0. Event-body outputs remain conditional on runtime generalId values and caller predicates.

**Open:** runtime generalId values for states0–3; the visible text behind numeric EventText tuples; whether any caller gates are satisfied in a live Map37 session; event5's 99-command body.

## 8. Event5 — 99-command selector5 / SetBaseUser body

Event5 is the 99-command type4 body reached through the selector5 SetBaseUser owner-change path in §4.2. The native body is a forward-only graph. It has no backward edge and no command loop.

### 8.1 Complete command composition and condition operand semantics

All 99 native strings are accounted for by the following opcode counts:

| Opcode | Count | Role in this body |
|---:|---:|---|
| 0x25 | 33 | ifScript / category checks |
| 0x26 | 15 | gotoScript |
| 0x29 | 10 | shared command-cursor advance (no dedicated handler) |
| 0x16 | 16 | toneScript |
| 0x01 | 8 | generalMessageScript |
| 0x04 | 16 | flagScript |
| 0x2A | 1 | ScriptFuncEnd |

Category0 operands use the shared native B op A comparison order from docs/MAP_EVENT_NOTES.md §ConditionCheck. Here A is `GetExpressionVariable(1,arg)` and B is an immediate signed BE32 literal. Type1 argument0 is `getNeutralBaseCount()`; arguments1..4 are `getBaseCount(argument-1)`, i.e. state slots0..3.

- Command1: `18 <= neutralBaseCount` (operator4). If true, branch directly to command98 / ScriptFuncEnd; if false, the per-state logic continues.
- First/high-count pass: operator4 tests `30 <= stateBaseCount`, hence state base count **>=30**.
- Second/low-count pass: operator5 tests `4 >= stateBaseCount`, hence state base count **<=4**.

Category5 payloads are literal `isEntryState(index)==0` tests. Category1 payloads are `EventFlag(group0,bit,flopCheck=3)==1` tests. A true ifScript result stores target−1 and the common command-cursor increment lands at the encoded absolute target. gotoScript uses the same target−1/common-increment rule.

### 8.2 Complete conditional graph

| Command | Condition | True destination | False / fall-through |
|---:|---|---:|---|
| 1 | `18 <= getNeutralBaseCount()` | 98 (ScriptFuncEnd) | 2 |
| 3 | `isEntryState(0)==0` | 14 | 4 |
| 4 | group0 bit7 is set | 14 | 5 |
| 5 | group0 bit14 is set | 14 | 6 |
| 6 | state0 base count >=30 (`GetExpressionVariable(1,1)`) | 8 | 7 → goto14 |
| 15 | `isEntryState(3)==0` | 26 | 16 |
| 16 | group0 bit8 is set | 26 | 17 |
| 17 | group0 bit15 is set | 26 | 18 |
| 18 | state3 base count >=30 (`GetExpressionVariable(1,4)`) | 20 | 19 → goto26 |
| 27 | `isEntryState(2)==0` | 38 | 28 |
| 28 | group0 bit9 is set | 38 | 29 |
| 29 | group0 bit16 is set | 38 | 30 |
| 30 | state2 base count >=30 (`GetExpressionVariable(1,3)`) | 32 | 31 → goto38 |
| 39 | **`isEntryState(2)==0` (literal descriptor operand)** | 50 | 40 |
| 40 | group0 bit10 is set | 50 | 41 |
| 41 | group0 bit17 is set | 50 | 42 |
| 42 | state1 base count >=30 (`GetExpressionVariable(1,2)`) | 44 | 43 → goto50 |
| 51 | `isEntryState(0)==0` | 62 | 52 |
| 52 | group0 bit7 is set | 62 | 53 |
| 53 | group0 bit21 is set | 62 | 54 |
| 54 | state0 base count <=4 (`GetExpressionVariable(1,1)`) | 56 | 55 → goto62 |
| 63 | `isEntryState(3)==0` | 74 | 64 |
| 64 | group0 bit8 is set | 74 | 65 |
| 65 | group0 bit22 is set | 74 | 66 |
| 66 | state3 base count <=4 (`GetExpressionVariable(1,4)`) | 68 | 67 → goto74 |
| 75 | `isEntryState(2)==0` | 86 | 76 |
| 76 | group0 bit9 is set | 86 | 77 |
| 77 | group0 bit23 is set | 86 | 78 |
| 78 | state2 base count <=4 (`GetExpressionVariable(1,3)`) | 80 | 79 → goto86 |
| 87 | `isEntryState(1)==0` | 97 | 88 |
| 88 | group0 bit10 is set | 97 | 89 |
| 89 | group0 bit24 is set | 97 | 90 |
| 90 | state1 base count <=4 (`GetExpressionVariable(1,2)`) | 92 | 91 → goto97 |

**Raw-data anomaly — preserve, do not repair:** command39 checks `isEntryState(2)==0`, even though the same block checks group0 bits10/17 and state1's base count through `GetExpressionVariable(1,2)`. The later low-count block for state1 (command87) checks `isEntryState(1)==0`. The first-pass operand is therefore an observed duplicate state2 check in the resource, not a normalized state1 value. Whether this is an authored mistake or a meaningful cross-state gate is unknown.

### 8.3 Eight mutually exclusive presentation/action bodies

Every successful body jumps to command97 (`0x29`, shared cursor advance) and then command98 (`0x2A`, ScriptFuncEnd). Consequently only the first matching body in the graph can execute during one invocation; later state groups are skipped after a successful action.

| State-count phase | State slot | Body commands | General-message command | Group0 writes | Exit |
|---|---:|---:|---:|---|---:|
| High, count >=30 | 0 | 8–12 | 9 | set bit14; clear bit21 | goto13 → 97 |
| High, count >=30 | 3 | 20–24 | 21 | set bit15; clear bit22 | goto25 → 97 |
| High, count >=30 | 2 | 32–36 | 33 | set bit16; clear bit23 | goto37 → 97 |
| High, count >=30 | 1 | 44–48 | 45 | set bit17; clear bit24 | goto49 → 97 |
| Low, count <=4 | 0 | 56–60 | 57 | clear bit14; set bit21 | goto61 → 97 |
| Low, count <=4 | 3 | 68–72 | 69 | clear bit15; set bit22 | goto73 → 97 |
| Low, count <=4 | 2 | 80–84 | 81 | clear bit16; set bit23 | goto85 → 97 |
| Low, count <=4 | 1 | 92–96 | 93 | **clear bit16**; set bit24 | fall through97 |

All eight bodies use tone-in string `16 01 06 00 00 00 80 01` followed by generalMessageScript, then tone-out string `16 00 06 00 00 00 80 01`. Each tone has direction1/0, duration6 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128, wait flag1. The native state22 wait is released by ToneFunc after six EventCtrl updates. The message and two group0 EventFlag writes follow in that selected branch.

**Second raw-data asymmetry:** the final low-count state1 body (command95) clears group0 bit16, whereas the high-count state1 body sets bit17 and the state2 low-count body also clears bit16. Do not silently change command95 to bit17; the stored byte is `04 00 00 10 00`.

### 8.4 Dynamic generalMessageScript values

All eight opcode1 commands read `STATE_DATA[selectedState]+0x14` as the runtime `generalId` g. The native field tuple is `(cmd[+3], cmd[+1]+g, g+1, cmd[6+g]+generalOffset[g])`. The command's own byte arrays differ by phase and, in the first/high-count pass, by state1 versus the other three states:

| Commands | Selected state | cmd[+1] | cmd[+3] | cmd[+6..+12] | field3 for g=0..6 |
|---|---:|---:|---:|---|---|
| 9,21,33 | 0,3,2 | 61 | 0 | `1,1,1,0,1,1,1` | `1,6,11,15,25,30,35` |
| 45 | 1 | 61 | 0 | `1,1,1,1,0,1,1` | `1,6,11,16,24,30,35` |
| 57,69,81,93 | 0,3,2,1 | 75 | 0 | `2,2,2,2,2,2,0` | `2,7,12,17,26,31,34` |

The corresponding field0/field1/field2 remain `(0,61+g,g+1)` for the first pass and `(0,75+g,g+1)` for the second pass. These are numeric addEventText arguments, not localized labels. The command strings are 13 bytes long and the native handler has no local bounds check for `cmd[6+g]`; only g=0..6 is represented in the table above. For larger runtime generalId values, preserve the native out-of-string read behavior as an unresolved memory-dependent result rather than fabricating a message key.

The generalOffset table is `[0,5,10,15,24,29,34,20,21,22,23,22]`. The generalMessageScript handler is ARMv7 `0x6F654` / ARMv6 `0x70E80`; its dynamic `STATE_DATA+0x14` read and `cmd[6+generalId]` lookup are independently documented in docs/MAP_EVENT_NOTES.md. Opcode1 is not effectScript; effectScript is opcode18.

### 8.5 Confirmed behavior and unresolved runtime facts

**Confirmed:** all 99 records are accounted for. The global short-circuit ends the event when neutral-base count is at least18. Otherwise the script checks four states in order 0,3,2,1 for one high-count body (base count at least30), then four low-count bodies (base count at most4). Every selected body performs one black tone-in/general-message/tone-out sequence and two group0 flag writes, then converges on ScriptFuncEnd. The flow is forward-only and contains no cycle.

**Open:** live neutral/state base counts; entry-state bits and group0 marker bits at trigger time; selected `STATE_DATA.generalId` values; whether command39's duplicated state2 predicate is intentional; whether any branch executes in a live Map37 session; localized message content and authored flag meaning. The outer SetBaseUser event trigger and its BASE_DATA sentinel/owner-change gates remain as stated in §4.2.
