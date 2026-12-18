# Map 33 triggered-event native trace

Source: original universal executable (ARMv6 + ARMv7) and original `freemap.dat`.

Original `freemap.dat`:
- SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`
- Size: 329,995 bytes
- Map ID 33 is section 34, byte range `[0x438F2,0x45550)`, size `0x1C5E`.

This note keeps numeric event types/selectors/flags numeric. It does not import Map32's startup flags or event-script conclusions.

## 1. Confirmed section and event directory

- Mode 0, control byte `0x0C), at section offset `0x0C7F`; 12 prefix entries.
- All 256 chained signed-BE16 cursor reads finish at event-count offset `0x1866`; the count is 5.
- All five event records parse to section end `0x1C5E`; trailing bytes: 0.

| Event | Descriptor section offset / file offset | Type | Raw 30-byte descriptor | +6 | +18 | +19 s8 | +20 s8 | Nested count |
|---:|---|---:|---|---:|---:|---:|---:|---:|
| 0 | `0x1867 / 0x45159` | 0 | `00000a050101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 6 |
| 1 | `0x18B0 / 0x451A2` | 1 | `01010b050101000000000000000000000000000000000000000000000000` | 0 | 0 | 0 | 0 | 36 |
| 2 | `0x1992 / 0x45284` | 4 | `02040a060101000000000000000000000000040000000000000000000000` | 0 | 4 | 0 | 0 | 7 |
| 3 | `0x19E0 / 0x452D2` | 4 | `03040b060101000000000000000000000000040100000000000000000000` | 0 | 4 | 1 | 0 | 45 |
| 4 | `0x1AE9 / 0x453DB` | 4 | `04040a070101000001000005000000000006050400000000000000000000` | 0 | 5 | 4 | 0 | 51 |

The three type-4 descriptors pass their appearance gate unconditionally (+6=0). Their native selector routes are:
- Events 2 and 3: selector4. `Scene::Game::SetGameEnd()` calls `EventCheck(4,4,state,state)` for states0..3. Selector4 compares signed descriptor byte +19 exactly with the third argument. Thus event2 (+19=0) is the state0 candidate and event3 (+19=1) is the state1 candidate. The paired SetGameEnd call sites are in `MAP32_TRIGGER_EVENT_TRACE_NOTES.md` §2.3 and use the same common native caller in both slices.
- Event4: selector5. Selector5 reads signed byte +19 only; value4 is wildcard and +20 is not read. The confirmed old-owner-different branch in `Scene::Game::SetBaseUser` calls `EventCheck(4,5,newOwner,0)` (V7 entry/compare/call `0x2CE2C/0x2CF10/0x2CF38`; V6 `0x2DDA4/0x2DE88/0x2DEB0`). Event4 therefore matches this native trigger when ownership changes, subject to normal EventCheck queue/winner handling.

The type-0/type-1 startup pair is deliberately not interpreted here. EventDataInit's general type-0/type-1 scheduling is documented in `MAP_EVENT_NOTES.md`, but Map33-specific startup payloads and follow-on order still require their own caller/consumer trace.

## 2. Event2 — seven-command selector4/state0 script

Descriptor: section `0x1992`, file `0x45284`. Nested strings begin at section `0x19B2`, file `0x452A4`; the 46-byte raw stream ends at section `0x19E0`, immediately before event3. Raw-record SHA-256:
`0a80ea3bc0d37b2023d01de7bdfbd2e67e27fc00de8cdcaa444b46b1f36f6a89`.

| Index | Section/file offset | Raw command | Confirmed native action |
|---:|---|---|---|
| 0 | `0x19B2 / 0x452A4` | `16 01 08 00 00 00 80 01` | Opcode22 tone: enable overlay, duration 8 EventCtrl update passes, RGBA=(0,0,0,128), wait requested. |
| 1 | `0x19BB / 0x452AD` | `00 1E A9 00 1A 01 05` | Opcode0 EventText tuple `(0,30,5,26)`. |
| 2 | `0x19C3 / 0x452B5` | `16 00 08 00 00 00 80 01` | Opcode22 tone fade/disable path, duration 8 update passes, wait requested. |
| 3 | `0x19CC / 0x452BE` | `1C 0A` | Opcode28 wait: 10×2 = 20 EventCtrl wait-update passes. |
| 4 | `0x19CF / 0x452C1` | `00 01 5B 02 00 01 00` | Opcode0 EventText tuple `(2,1,0,0)`. |
| 5 | `0x19D7 / 0x452C9` | `1E 00 01 00 1E` | Opcode30 bgmFadeScript: gate byte +1 is 0, so it returns without changing BGM; later bytes are ignored. |
| 6 | `0x19DD / 0x452CF` | `28 01` | Opcode40 gameEndScript stores signed result selector 1 at Game+0xA850, clears ScriptStack and exits ScriptFunc immediately. |

Confirmed command end: opcode40 at index6 exits the current ScriptFunc call; it does not fall through to any following event command. Numeric result1 and the EventText tuples are not assigned localized/game-facing names here.

## 3. Event3 — 45-command selector4/state1 script

Descriptor: section `0x19E0`, file `0x452D2`. Commands start at section `0x1A00`, file `0x452F2`; stream length 233 bytes and SHA-256:
`9b5d6650feb6b8af8dd41f77ff017a8c6729dfc8759e8db0dc0f4d432a728355`.
The parser reaches section offset `0x1AE9`, exactly the next descriptor.

### 3.1 Confirmed control gate

- Index0: `1C 0A` — 20 EventCtrl wait-update passes.
- Index1: `00 00 5B 02 00 01 00` — EventText tuple `(2,0,0,0)`.
- Index2: `1E 00 01 00 1E` — opcode30 gate +1=0; no BGM change.
- Index3: `25 01 00 05 00 35 02` — opcode37 ifScript, category1, encoded target5. Category1 operands are bit index `0x0035=53`, selector byte `0x02`: EventFlag group2 bit53 is compared with expected state clear (high bit is zero).
- Index4: `23 01 00 2B` — opcode35 skipGoto configures skip target43; it is reached only when the preceding bit53-clear condition is false (bit53 is set). The command configures a skip target but does not execute the skip by itself.
- Index5: `1F 02` — opcode31 bgmPlay track selector2.
- Index6: `1C 0A` — 20 EventCtrl wait-update passes.
- Index7: `20 18` — opcode32 SE selector24, which maps to Manager SoundEffect index17.
- Index8: `15 FF FF 00 02 80` — opcode21 flash; stored RGB=(127,127,0), alpha128, countdown 8 EventCtrl passes.
- Index9: `1C 0A` — 20 wait-update passes.
- Index10: `20 0E` — opcode32 SE selector14, maps to SoundEffect index10.
- Index11: `15 CB 00 00 02 80` — opcode21 flash; RGB=(101,0,0), alpha128, countdown 8 EventCtrl passes.
- Index12: `1C 0A` — 20 wait-update passes.

The event3 branch gate is therefore a repeat-sensitive skip configuration: when group2 bit53 is clear, the condition jumps directly to index5 and bypasses the skip-target setup at index4; when the bit is set, execution falls through index4 and configures target43. The later script itself sets group2 bit53 at index42. This is an observed state-dependent pattern; the player-facing intent of bit53 is not named.

### 3.2 Remaining command sequence, structurally decoded

After index12, the remaining records are:

| Index range | Confirmed records |
|---|---|
| 13, 15, 17, 19, 21, 23, 25, 27, 29, 31 | Ten opcode0 EventText records with numeric tuples `(0,126,5,26)`, `(1,127,6,31)`, `(1,128,7,34)`, `(0,129,5,26)`, `(0,130,6,29)`, `(1,131,7,34)`, `(0,132,5,26)`, `(0,133,6,30)`, `(1,134,7,34)`, `(0,135,6,29)`. |
| 14, 16, 18, 20, 22, 24, 26, 28, 30 | Opcode28 waits with arguments 5 or 10; each argument becomes 10 or 20 EventCtrl wait-update passes. |
| 32 | Opcode28 wait10 (20 update passes). |
| 33 | Opcode20 fade: direction0, style0, black RGB, duration15×2=30 FadeFunc update passes. |
| 34 | Opcode28 wait10 (20 update passes). |
| 35 | Opcode20 fade: direction1, style0, black RGB, duration30 FadeFunc update passes. |
| 36 | Opcode28 wait10 (20 update passes). |
| 37 | EventText tuple `(0,136,6,29)`. |
| 38 | Opcode28 wait10 (20 update passes). |
| 39 | EventText tuple `(1,137,7,34)`. |
| 40 | Opcode28 wait5 (10 update passes). |
| 41 | Opcode30 bgmFadeScript gate +1=0; no BGM change. |
| 42 | Opcode4 EventFlag(group2, bit53, set). |
| 43 | Opcode40 gameEndScript result selector0; clears ScriptStack and exits the current ScriptFunc call. |
| 44 | Opcode42 ScriptFuncEnd is present in the raw list but is not reached after opcode40 exits. |

**Confirmed:** all 45 command records parse. In the actual linear stream, the only conditional branch before index13 is the bit53 test described above; its target5 stays within the parsed stream. Opcode40 at index43 terminates ScriptFunc before index44.

**Open:** precise timing/presentation of tones/flashes/fades in a live frame loop; localized EventText text; semantic label of result0 and group2 bit53; whether a player actually requests skip43 after it is configured.

## 4. Event4 — first branch of the distinct 51-command stream

Descriptor: section `0x1AE9`, file `0x453DB`; selector5, signed +19=4 wildcard, +20=0. Command stream starts at section `0x1B09`, file `0x453FB`; 341 bytes; SHA-256:
`21b670a8997bd18ee1b5633d67262c5177d39f46fd4aff4b3931cfd427d79311`.
It is not the Map32 event4 stream (whose SHA-256 is `4965cdd078d23a1c34bc3c2f06970a7db4bea9255cd0edfc660614e871701326`).

| Index | Section/file offset | Raw command | Confirmed interpretation |
|---:|---|---|---|
| 0 | `0x1B09 / 0x453FB` | `29` | Opcode41, shared +1 cursor advance. |
| 1 | `0x1B0B / 0x453FD` | `25 00 00 32 01 00 00 04 00 00 00 00 11` | Opcode37 category0, target50. Condition: GetExpressionVariable(type1,arg0), i.e. neutral base count, `<=17`. |
| 2 | `0x1B1A / 0x4540C` | `29` | Opcode41. |
| 3 | `0x1B1C / 0x4540E` | `25 01 00 0D 00 07 80` | Opcode37 category1: EventFlag group0 bit13 expected set; if true branch to index13. |
| 4 | `0x1B24 / 0x45416` | `25 01 00 0D 00 0E 80` | Opcode37 category1: group0 bit14 expected set; if true branch to index13. |
| 5 | `0x1B2C / 0x4541E` | `25 00 00 07 01 00 01 04 00 00 00 00 1B` | Opcode37 category0, target7: GetExpressionVariable(type1,arg1), i.e. state0 base count, `<=27`. |
| 6 | `0x1B3B / 0x4542D` | `26 00 0D` | Opcode38 gotoScript target13 (used when command5 condition is false). |

**Confirmed branch prefix:**
1. At command1, if neutral base count `<=17`, execution jumps to command50, the final opcode42 ScriptFuncEnd, and exits the script.
2. Otherwise command2 advances to command3.
3. If group0 bit13 or bit14 is set, command3 or command4 jumps to command13.
4. Only when both bits13/14 are clear does command5 test state0 base count `<=27`. A true result goes to command7; false falls through command6 and goes to command13.

Commands7–12 and 13–50 form further paths and are still being traced. Do not copy Map32's category13 infinite-loop finding: Map33's first condition is supported category0 and targets command50, and this 51-command stream has distinct bytes/hash.

## 5. Confirmed / inferred / open

**Confirmed**
- Map33 section/event structure, raw descriptors, offsets, command counts, raw-stream hashes, and exact section-end parse.
- Event2/event3 selector4 routes via SetGameEnd; event4 selector5 route via SetBaseUser owner change.
- Event2's seven command handlers and numeric tuples/result1.
- Event3's 45-command parse, bit53 repeat/skip gate, numeric EventText tuples, waits, sound/flash/fade commands, group2 bit53 set, and result0 termination.
- Event4 command0–6 branch structure and native variable/flag predicates.

**Inferred**
- Event3's group2 bit53 appears to distinguish a first/repeat execution because the bit is tested before it is set; keep this as inference until all writers/call paths are audited.
- Event4 has a short-circuit path when neutral base count is <=17, and otherwise tests Map33-specific group0 bits13/14 and state0 base count. No player-facing meaning is assigned.

**Open**
- Map33 type0/type1 startup script bodies and actual release/order.
- Event4 command7–50 control-flow graph and the runtime meaning of all numeric flags/messages.
- Localized EventText strings, live timing/rendering, and visible outcome of gameEnd result selectors0/1.
