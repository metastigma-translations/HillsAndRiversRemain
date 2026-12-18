# Map ID 39 / section 40 — structural event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Original supplied `freemap.dat`: 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while DAT section numbers are one-based; Map ID39 uses section40.

Section file bounds: `[0x4ECAF,0x5090B)`, size `0x1C5C` (7,260 bytes). Section SHA-256: `c613a09e770678f1dedc41d28fe7d150982b51d296b3fb595f489fc6c03aabfe`.

Dimension factors at section offsets `0x597/0x598`: `21,15`.

The current-main parser implementations were checked and mirrored on the original resource: `tools/inspect_map_pack.py` (blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`), `tools/inspect_map_event_directory.py` (blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`), and `tools/inspect_map_events.py` (blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`). Section40's nested parser consumes exactly through `0x1C5C`; no trailing bytes remain.

## Confirmed section directory path

- Post-span control byte at section offset `0x0A87`: `0x0C`; mode selector0, prefix byte count12, grouped `[4,4,4]`.
- Prefix records start at `0x0A88` and finish at `0x0B00`.
- Chained signed-BE16 cursor table begins at `0x0B00`; first signed value is `+26`, producing initial cursor `0x0B1C`.
- All 256 chained reads finish at section offset `0x1702`, which is also the event-count byte offset. Event count: `9`.
- Nine descriptors and all nested strings consume through exclusive section end `0x1C5C`; trailing bytes: `0`.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0A88` | 0 | `0x0A89` |
| 1 | 0 | `0x0A89` | 6 | `0x0A90` |
| 2 | 0 | `0x0A90` | 8 | `0x0A99` |
| 3 | 0 | `0x0A99` | 12 | `0x0AA6` |
| 4 | 1 | `0x0AA6` | 8 | `0x0AAF` |
| 5 | 1 | `0x0AAF` | 6 | `0x0AB6` |
| 6 | 1 | `0x0AB6` | 4 | `0x0ABB` |
| 7 | 1 | `0x0ABB` | 10 | `0x0AC6` |
| 8 | 2 | `0x0AC6` | 12 | `0x0AD3` |
| 9 | 2 | `0x0AD3` | 14 | `0x0AE2` |
| 10 | 2 | `0x0AE2` | 14 | `0x0AF1` |
| 11 | 2 | `0x0AF1` | 14 | `0x0B00` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets are derived by adding section base `0x4ECAF`. Raw descriptor +18..+20 bytes are preserved without assigning selector meaning. Native command hashes cover concatenated marker+payload strings (signed-length wire bytes excluded).

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1703` | `0x503B2` | 15 | `01 27 0F` | `9cbaead0f92f6605f487d864217014722a572166e3735ff24e41c223a0677fcd` |
| 1 | 0 | `0x1785` | `0x50434` | 1 | `00 00 00` | `44ca277bfc77dbe8db50ce08d33458870c10dbe8ce9e83b45c3c69fe3607f840` |
| 2 | 4 | `0x17AA` | `0x50459` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 3 | 4 | `0x17F2` | `0x504A1` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 4 | 4 | `0x183A` | `0x504E9` | 5 | `04 03 00` | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 5 | 1 | `0x1882` | `0x50531` | 3 | `00 00 00` | `8471de12bcfc061e28ef2b413f63c671fbf28fb42f7ab3d90833e719523d4ea3` |
| 6 | 4 | `0x18B0` | `0x5055F` | 99 | `05 04 00` | `c792eb09c8fd3f88d2943a43b60c190e86c8e761c76a0630d01016e784a2db83` |
| 7 | 4 | `0x1BC9` | `0x50878` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 8 | 4 | `0x1C1D` | `0x508CC` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

### Structural cross-map matches

- Events2 and3 command-string hashes exactly match Map38 events1 and2 respectively; event7 exactly matches Map38 event0; event8 exactly matches Map38 event4. This is a byte-level comparison only and does not assign routes by analogy.
- Event4 command hash `36dc...` is the same five-command body as the selector7 reference-state0 script already seen in Map37 event7; event8 hash `3590...` is the same short selector7 body seen in Map37 event6. Do not equate their descriptors' selector readers merely because command bodies match.
- The 99-command event6 hash differs from Map38 event3's 99-command stream; any reuse of graph semantics requires a separate complete comparison.

## Evidence boundary

**Confirmed**
- Source file identity, section40 bounds/size/hash, dimension factors, post-span control/mode, all twelve prefix entry offsets/lengths, complete 256-read cursor chain, event-count offset/value, all nine descriptor offsets/types/counts/raw +18..+20 bytes and native command hashes.
- All nine nested bodies parse to the exclusive end `0x1C5C`, zero trailing bytes.
- Numeric event-type inventory: type0 event1; type1 event5; type4 events0,2,3,4,6,7,8.

**Open**
- Native caller routes, selector readers, EventCheck arguments and caller-side guards for all type4 descriptors.
- Type0/type1 startup reservation and Map ID39's actual updateMapView/RunStartScript path.
- Command-level control flow, runtime gates, state/flag/audio/effect side effects and player-facing meaning for all nine bodies.

## Next bounded native action

Audit Map39's type4 descriptors against actual ARMv6/ARMv7 callers and selector readers, preserving exact PCs, argument tuples, selector predicates, caller guards and negative callsite results. The raw +18..+20 bytes and body hashes are search leads, not proof. Separately trace the immediate type0 event1 and deferred type1 event5 scheduling, including Map ID39's second updateMapView mask path. Only after each route is established should the nested bodies be decoded. Keep event0's +18=1 / +19..+20=0x270F distinct from the ordinary selector4/5/7 records until its caller is proven.

## 4. Native type-4 caller routes (paired ARMv6 / ARMv7)

All candidate routes below were matched against actual native EventCheck arguments and the selector-specific CheckExtraEvent readers. Descriptor event index is not used as the route key.

### 4.1 Event0 — selector1, turnEnd wildcard

Event0 is type4, descriptor file offset `0x503B2`, raw +18..+20=`01 27 0F`. Script::EventCheck receives `(eventType, descriptorByte18, predicateValue, auxiliaryValue)`; `GetTargetEvent` matches type4 and descriptor +18=1. Selector1 then reads signed BE16 descriptor +19..+20 and compares it with Game::getTurnCount(), except sentinel `0x270F` (9999), which matches unconditionally. The Map39 value is exactly this wildcard.

`Scene::Game::turnEnd()` issues `EventCheck(4,1,0,0)` before incrementing Game+0xA7F8:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| turnEnd entry | `0x1D4D8` | `0x1E178` |
| EventCheck call | `0x1D550` | `0x1E1F0` |
| CheckExtraEvent selector1 branch | `0x6F8B0` | `0x710E0` |

The selector1 branch does not use the third/fourth caller arguments. Thus event0 is eligible at the turnEnd check without a turn-number restriction. Script::EventCheck still applies its outer `hasWinner()` check and ReserveScript queue logic; this static proof does not claim an observed live reservation or how often a queued script is drained between successive turnEnd calls.

### 4.2 Events2–4 and7 — selector4, SetGameEnd states2,1,3,0

`Scene::Game::SetGameEnd()` entry is ARMv7 `0x15CA4`, ARMv6 `0x167B8`. For each state slot0..3, its selector4 call is reachable only if the corresponding Game+0xA7EC bit is enabled, the corresponding completion boolean at Game+0xA810 is still false, and `GetSoldier(state)==0`. SetGameEnd sets the completion boolean before the EventCheck call. Selector4 compares signed descriptor byte +19 exactly with EventCheck argument3; descriptor +20 is not read.

| State | EventCheck arguments | ARMv7 call | ARMv6 call | Matching Map39 event |
|---:|---|---:|---:|---:|
| 0 | `(4,4,0,0)` | `0x15D1C` | `0x16830` | event7 (`04 00 00`) |
| 1 | `(4,4,1,1)` | `0x15DA0` | `0x168B4` | event3 (`04 01 00`) |
| 2 | `(4,4,2,2)` | `0x15E28` | `0x1693C` | event2 (`04 02 00`) |
| 3 | `(4,4,3,3)` | `0x15EB0` | `0x169C4` | event4 (`04 03 00`) |

Events2,3,4,7 are therefore conditional state-specific `SetGameEnd` routes. Their descriptor event-index order differs from state order; the matching is by signed +19 only.

### 4.3 Event6 — selector5, SetBaseUser owner-change path

Event6 descriptor file offset `0x5055F`, raw +18..+20=`05 04 00`. Selector5 reads signed byte +19 only; value4 is its wildcard and +20 is not read.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` reaches `EventCheck(4,5,newOwner,0)` only after the selected BASE_DATA record passes the -1 sentinel guard and only when its existing owner differs from `newOwner`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| SetBaseUser entry | `0x2CE2C` | `0x2DDA4` |
| BASE_DATA sentinel test | `0x2CEFC–0x2CF08` | `0x2DE74–0x2DE80` |
| existing-owner/newOwner compare | `0x2CF10` | `0x2DE88` |
| EventCheck call | `0x2CF38` | `0x2DEB0` |

When the sentinel is -1 or old/new owners are equal, the EventCheck call is bypassed. Event6 matches only the guarded old-owner-different call.

### 4.4 Event8 — selector7, CheckExtraEvent reference state0

Event8 descriptor file offset `0x508CC`, raw +18..+20=`07 00 00`. Selector7 reads signed descriptor byte +19 as its reference-state index; byte +20 is not read. CheckExtraEvent entries: ARMv7 `0x6F86C`, ARMv6 `0x7109C`; selector7 branches: ARMv7 `0x6F9A4`, ARMv6 `0x711D4`.

With reference0, the global predicate requires `isEntryState(0)==true` and `isRuinState(0)==false`. For every other state i=0..3, a non-entry state adds no constraint; an entry state must either be unioned with reference0 or itself be a ruin. Any other entry-state fails the selector.

SetGameEnd calls selector7 `(4,7,state,state)` immediately after selector4 on each per-state caller branch, at ARMv7 `0x15D34`, `0x15DB8`, `0x15E40`, `0x15EC8` and ARMv6 `0x16848`, `0x168CC`, `0x16954`, `0x169DC`. The same per-state Game+0xA7EC/completion/GetSoldier gates apply before each pair. The event8 candidate always tests reference0; reservation also depends on the global relation predicate and outer EventCheck hasWinner/queue logic. Do not claim exactly one reservation when several per-state branches may issue the selector7 check.

**Confirmed:** all seven Map39 type4 records have native caller matches in both ARM slices: event0 selector1/turnEnd wildcard; event2 selector4/state2; event3 selector4/state1; event4 selector4/state3; event6 selector5/SetBaseUser owner change; event7 selector4/state0; event8 selector7/reference0 relation predicate.

**Open:** live turnEnd count and queue timing; per-state SetGameEnd gates; SetBaseUser's runtime owner values; entry/ruin/union relations; selector7 repeat-check/reservation behavior; actual trigger occurrences.

## 5. Type0/type1 startup scheduling for Map39

Section40 contains one type0 record (event1) and one type1 record (event5). Both descriptor byte +6 values are zero, so `IsEventAppear(index)` takes its immediate-success branch without entering ConditionCheck (ARMv7 `0x73C90`; ARMv6 `0x754D4`).

- Event1 is type0, descriptor file offset `0x50434`, nested count1. EventDataInit immediately calls `ReserveScript(1)` during LoadMapEvent's descriptor loop.
- Event5 is type1, descriptor file offset `0x50531`, nested count3. EventDataInit stores index5 to the single deferred-start slot Script+0x118; it does not reserve event5 in that loop.

Paired LoadMapEvent/EventDataInit control points (see docs/MAP_EVENT_NOTES.md): LoadMapEvent V7/V6 `0x74010/0x75854`; EventDataInit loop calls `0x74324/0x75B68`; type1 +0x118 conditional stores `0x73F44/0x75788`. The type0 reservation occurs at descriptor index1; type1's pending store occurs later at descriptor index5.

### 5.1 Map ID39 updateMapView second-mask route

Free Map selector is Game+0xA7E4=1; map ID is Game+0xA7E0=39. The `updateMapView()` direct RunStartScript path first checks map IDs29..36 against mask0xBF; mapID39 is outside that range. The fallback path requests BGM selector3 (ARMv7 call `0x172A8`, ARMv6 `0x17E58`) and then tests the second mask `0x2A06FFC3`, using bit index mapID−10.

For mapID39, `39−10=29`; bit29 (`0x20000000`) is set in `0x2A06FFC3`. The second branch selects process1 and reaches the common RunStartScript call at ARMv7 `0x17288`, ARMv6 `0x17E38`. The call's documented continuation/mode gates remain preconditions; their live values are not captured here.

RunStartScript entry is ARMv7 `0x70CD0`, ARMv6 `0x724FC`. It reads Script+0x118, calls `ReserveScript(5)`, clears +0x118 to -1, sets byte Script+0xB48 to1 and returns. Since `ReserveScript(1)` already reserved event1 during EventDataInit, event5 is appended behind event1 in the ordinary 16-slot Script queue. This is the type0-before-type1 ordering established by the actual queue calls, not by descriptor numbering alone.

RunStartScript submits the pending event; it does not execute the three nested commands inline. The later Script::EventCtrl path performs command dispatch. The GameScene Script/EventCtrl update precedes the process handler, so the active/queued startup pair is eligible for dispatch before the normal process-1 continuation. Do not claim observed runtime drain timing without a live session.

**Confirmed:** type0 event1 is immediately reserved; type1 event5 is deferred in Script+0x118 then submitted by Map39's updateMapView second-mask RunStartScript path. The second mask uses bit29 for mapID39 and calls RunStartScript in both architecture slices. Event1 is already ahead of event5 in the Script queue.

**Open:** actual `Game+0x43A1`/`Game+0xA7E4`/`Game+0xA7E0` values during a live session; event1/event5 command-body behavior; whether process1 reaches BaseSelectInfo or another UI transition after the Script queue drains.

## 6. Startup body decode — immediate event1/type0

Event1 is the one-command type0 startup entry, already proven by §5 to be immediately reserved during EventDataInit before deferred event5 is submitted.

| Command | Native string hex | Decode |
|---:|---|---|
| 0 | `09 FF 17 FF` | Opcode9 `setBaseTypeScript`: byte+1=-1 selects explicit BASE_DATA index from byte+2=0x17 (23); signed byte+3=-1 is written as the new base_type_index. |

Opcode9 handler entry is ARMv7 `0x6E8C4`, ARMv6 `0x700C0`. When selector byte+1 is -1, the handler uses signed byte+2 as the explicit BASE_DATA row. It writes signed byte+3 to `BASE_DATA[23]+0x00`; here that value is -1.

Because the new base type is -1, the native cleanup path also:
- writes -1 to the selected BASE_DATA row's +0x1C and +0x28, and zero to +0x30;
- if Game+0xA624 equals row23, replaces that Game field with the head-base index from STATE_DATA selected by Game+0xA7E8;
- scans all four STATE_DATA records and clears references equal to row23 in the confirmed fields +0x04, +0x08 and +0x10; related 10-element arrays are also reset by the same native branch, but their field meanings remain unassigned.

Do not rename this to a semantic 'destroy base' command: the confirmed native effect is a base-type write of -1 plus the listed cleanup stores. It is not a BASE_DATA vector erase, and no display-name meaning is established by this one command.

**Confirmed:** all one command is accounted for. The event routes through the type0 immediate reservation and executes an opcode9 explicit-row cleanup for BASE_DATA index23.

**Open:** why row23 is selected in this map, runtime contents/owner of BASE_DATA[23] at load, whether Game+0xA624 references it, exact semantics of the related arrays and any resulting player-visible change.

## 7. Deferred startup body — event5/type1 (three commands)

Event5 is the single type1 descriptor in section40. Section5 proves it is stored in Script+0x118 and later reserved by Map ID39's second-mask updateMapView → RunStartScript path, behind immediate event1.

| Command | Native string hex | Decode |
|---:|---|---|
| 0 | `1C 0A` | Opcode28 waitScript(10), stores 20 Script/EventCtrl wait-update passes. |
| 1 | `00 DB 5B 02 00 01 00` | Opcode0 messageScript → `addEventText(2,219,0,0)`. |
| 2 | `1C 0A` | Opcode28 waitScript(10), another 20 Script/EventCtrl wait-update passes. |

The exact message argument order is `addEventText(cmd[+3], cmd[+1], signed(cmd[+6]), cmd[+4])`, so the tuple is `(2,219,0,0)`. Its localized text/name label remains numeric and unresolved.

Opcode28 waitScript handler entry: ARMv7 `0x6DA08`, ARMv6 `0x6F204`; it increments the current command cursor, stores state28 at Script+0x110 and `argument*2` at Script+0x114, then yields. The EventCtrl wait consumer decrements +0x114 once per eligible Script wait update; these are update passes, not seconds or proven rendered frames.

The native command list has no explicit opcode42 ScriptFuncEnd record. After command2's wait has completed, ScriptFunc sees that the current command cursor has reached this event's three-command limit and calls ScriptFuncEnd through the common command-limit path (ARMv7 `0x73BC4–0x73BD8`; ARMv6 `0x75408–0x7541C`).

**Confirmed:** event5 is a linear wait20 → numeric EventText tuple → wait20 sequence. It contains no branch, flag write, BGM/SE/effect command or explicit terminator.

**Open:** the localized text for tuple `(2,219,0,0)`, the actual timing between EventCtrl calls, and whether the startup path is observed during a live map session.

## 8. Five short type-4 bodies — command-level decode

These streams are decoded only after the Map39-specific callers in §4 were independently matched. The byte-identical hashes noted in §3 are a cross-check, not the basis for caller assignment.

### 8.1 Events2,3,4 — selector4 SetGameEnd states2,1,3

Each body contains five commands. The native strings are marker+payload (wire signed-length byte excluded):

| Command | Event2 / state2 | Event3 / state1 | Event4 / state3 |
|---:|---|---|---|
| 0 | `16 01 08 00 00 00 80 01` | same | same |
| 1 | `01 1A 1F 01 02 01 02 02 03 02 02 02 02` | `01 1A 1F 01 01 01 02 02 03 02 02 02 02` | `01 1A 1F 01 03 01 02 02 03 02 02 02 02` |
| 2 | `16 00 08 00 00 00 80 01` | same | same |
| 3 | `04 00 00 09 01` | `04 00 00 0A 01` | `04 00 00 08 01` |
| 4 | `2A` | `2A` | `2A` |

Native effects:
- Command0 tone-in: direction1, duration8 ToneFunc update calls, blue128, maximum alpha1, wait flag1. It enters Script control state22 until ToneFunc reaches the duration.
- Command1 opcode1 generalMessageScript selects STATE_DATA rows2,1,3 respectively. It reads the selected row's `STATE_DATA+0x14` as runtime generalId g and submits the dynamic numeric tuple `(1,26+g,g+1,cmd[6+g]+generalOffset[g])`. For valid in-string g=0..6, the command bytes `[2,2,3,2,2,2,2]` yield field3 `[2,7,13,17,26,31,36]`. No localized name/text is assigned.
- Command2 tone-out: direction0, same duration8 blue tone, wait flag1.
- Command3 sets group0 bit9 (event2/state2), bit10 (event3/state1), or bit8 (event4/state3) through opcode4 EventFlag operation1.
- Command4 opcode42 ScriptFuncEnd completes the current event script.

All three bodies are linear and identical apart from the selected STATE_DATA row and the group0 bit set. The native command hashes are respectively event2 `8bb9611f...`, event3 `8d9b31cc...` and event4 `36dc5b6b...`; the full hashes are in §3. These streams match Map38 events1/2 and the Map37 five-command selector7 body at event4 only in the raw bytes recorded; Map39 route/caller semantics remain those established in §4.

### 8.2 Event7 — selector4 SetGameEnd state0 (seven commands)

| Command | Native string hex | Decode |
|---:|---|---|
| 0 | `16 01 08 00 00 00 80 01` | Tone-in, direction1, duration8, blue128, alpha1, wait flag1. |
| 1 | `01 1A 1F 01 00 01 02 02 03 02 02 02 02` | generalMessageScript for STATE_DATA row0; dynamic tuple `(1,26+g,g+1,cmd[6+g]+generalOffset[g])`. |
| 2 | `16 00 08 00 00 00 80 01` | Tone-out, direction0, duration8, blue128, alpha1, wait flag1. |
| 3 | `04 00 00 07 01` | Set group0 bit7 (EventFlag operation1). |
| 4 | `1C 0A` | waitScript(10) = 20 Script/EventCtrl wait-update passes. |
| 5 | `00 01 5B 02 00 01 00` | messageScript → `addEventText(2,1,0,0)`. |
| 6 | `28 01` | gameEndScript numeric result1; stores Game+0xA850=1 and clears the script stack. |

The general-message byte layout and dynamic field3 values are the same as commands1 in events2–4, but event7 selects STATE_DATA row0. Event7 is a linear seven-command stream. The wait count is an EventCtrl update-pass count, not seconds. Its terminal opcode40 is reached after the numeric EventText submission; no localized text or result label is assigned.

### 8.3 Event8 — selector7 relation event (five commands)

| Command | Native string hex | Decode |
|---:|---|---|
| 0 | `1C 0A` | waitScript(10) = 20 Script/EventCtrl wait-update passes. |
| 1 | `00 00 5B 02 00 01 00` | messageScript → `addEventText(2,0,0,0)`. |
| 2 | `1C 0A` | waitScript(10) = another 20 update passes. |
| 3 | `01 0B A9 00 00 01 00 00 01 00 01 01 01` | generalMessageScript for STATE_DATA row0, with dynamic generalId g. |
| 4 | `28 00` | gameEndScript numeric result0; stores Game+0xA850=0 and clears the script stack. |

Command3 has cmd[+1]=11, cmd[+3]=0, selected state0 and cmd[+6..+12]=`[0,0,1,0,1,1,1]`. For valid in-string generalId g=0..6, the numeric EventText tuple is `(0,11+g,g+1,cmd[6+g]+generalOffset[g])`, with field3 `[0,5,11,15,25,30,35]`. Values outside this demonstrated range retain the native out-of-string read behavior; no key is fabricated.

**Confirmed:** all five short type4 command lists are fully accounted for. Events2/3/4 perform tone-in → dynamic generalMessage for state2/1/3 → tone-out → set group0 bit9/10/8 → ScriptFuncEnd. Event7 performs a comparable state0 presentation, sets bit7, waits20, submits EventText(2,1,0,0), then exits with numeric result1. Event8 waits20, submits EventText(2,0,0,0), waits20, submits dynamic generalMessage for state0, and exits with result0.

**Open:** runtime selected generalIds, actual SetGameEnd state gates and selector7 relation state, whether any event is triggered, localized text, exact tone/audio presentation and authored flag meaning.

## 9. Event0 — 15-command selector1 / turnEnd graph

Event0 is the type4 record at descriptor file offset `0x503B2`, raw +18..+20=`01 27 0F`. Section4 proves that `turnEnd()` submits `EventCheck(4,1,0,0)` before incrementing Game+0xA7F8. Selector1 reads signed BE16 +19..+20 and treats `0x270F` as an unconditional wildcard. This section traces the resulting nested command body; it does not claim that a live turn-end invocation has been observed.

### 9.1 Exact native command strings

All values below are marker+payload strings produced by LoadMapEvent; the signed-length wire byte is excluded.

| Index | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `03 06 00 04 01 00 00 00 00 00 01` | Opcode3 expressionScript: action6; Script integer-array index4; mode1 (add); literal source1. `Script+0x78[4] += 1`. |
| 1 | `25 00 00 04 06 00 04 00 00 00 00 00 03` | Opcode37 ifScript category0, target4; condition `GetExpressionVariable(6,4) == 3`, i.e. `Script+0x78[4] == 3`. |
| 2 | `25 00 00 09 06 00 04 00 00 00 00 00 07` | Opcode37 ifScript category0, target9; condition `GetExpressionVariable(6,4) == 7`, i.e. `Script+0x78[4] == 7`. |
| 3 | `2A` | Opcode42 ScriptFuncEnd. Reached when neither equality condition is true. |
| 4 | `29` | Opcode41 shared command-advance path; advances to command5. |
| 5 | `09 FF 17 04` | Opcode9 setBaseTypeScript: explicit BASE_DATA index23; writes signed base_type_index4. |
| 6 | `1C 03` | Opcode28 waitScript(3) = 6 Script/EventCtrl wait-update passes. |
| 7 | `1A 00 03 02 01 01 00 01` | Marker `0x1A` = decimal26, opcode26 mapWriteScript; forwards key pair `(3,2)` to `Scene::Game::mapReWrite(3,2)`. Remaining bytes are not consumed by this handler. |
| 8 | `2A` | Opcode42 ScriptFuncEnd. Ends the event script after the first threshold action. |
| 9 | `29` | Opcode41 shared command-advance path. |
| 10 | `19 00 03 02 03 01 00 02` | Marker `0x19` = decimal25, opcode25 mapFillScript; forwards `(3,2)` to `Scene::Game::mapFill(3,2)`. |
| 11 | `1C 03` | Opcode28 waitScript(3) = 6 wait-update passes. |
| 12 | `09 FF 17 FF` | Opcode9: explicit BASE_DATA[23], write base_type_index=-1, then take the native cleanup path described in §6. |
| 13 | `03 06 00 04 00 00 00 00 00 00 00` | Opcode3 expressionScript: action6, Script array index4, mode0 (assignment), literal0. `Script+0x78[4] = 0`. |
| 14 | `2A` | Opcode42 ScriptFuncEnd. Structurally present, but unreachable from the preceding command graph. |

### 9.2 Counter and branch semantics

Command0 uses expressionScript's action6 with signed mode byte +4 equal to1. The value source byte +5 is0, so the signed BE32 literal at +7..+10 is1. Action6 resolves the BE16 index4 into the 20-element integer array at Script+0x78 and adds the value. The paired implementation is ARMv7 entry `0x703A0` / action6 branch `0x7077C–0x707F0`, and ARMv6 entry `0x71BD8` / action6 branch `0x71FA8–0x7201C`.

Commands1 and2 pass the condition payload at string offset +4 to ConditionCheck. For both, category0 uses variable type6, BE16 argument4, equality operator0, second-expression flag0, then signed BE32 literal3 or7. GetExpressionVariable type6/argument4 reads the fifth integer in Script+0x78. Equality is symmetric, so the shared category0 `B op A` operand order does not change these tests. The paired ifScript handlers are ARMv7 `0x737AC` / ARMv6 `0x74FF4`; ConditionCheck entries are ARMv7 `0x73408` / ARMv6 `0x74C50`.

Branch graph (command indices are zero-based; ifScript stores target−1 and the common dispatcher increment lands on the encoded target):

```text
0: increment Script+0x78[4]
  -> 1: count == 3 ?
       true  -> 4 -> 5 -> 6 -> 7 -> 8 END
       false -> 2: count == 7 ?
                 true  -> 7 -> 8 END
                 false -> 3 END
```

Therefore only these paths are reachable:
- If the incremented counter is3: command5 sets BASE_DATA[23].base_type_index=4; command6 waits six update passes; command7 calls mapReWrite(3,2); command8 ends the event.
- If the incremented counter is7: command7 calls mapReWrite(3,2) directly; command8 ends the event. The base-type change at command5 is bypassed on this path.
- Any other counter value reaches command3 and ends without a map/base mutation.

### 9.3 Map overlay effect and unreachable tail

Opcode26 is the native mapWriteScript handler (despite a stale heading in the shared note previously calling it opcode27). The two Script handlers are paired:

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| mapWriteScript entry | `0x6E468` | `0x6FC60` |
| mapWriteScript call to Game::mapReWrite | `0x6E480` | `0x6FC78` |
| mapFillScript entry | `0x6E48C` | `0x6FC84` |
| mapFillScript call to Game::mapFill | `0x6E4A4` | `0x6FC9C` |
| Scene::Game::mapFill entry | `0x2A9F0` | `0x2B908` |

For Game scenario ID39, `Game::mapReWrite(3,2)` takes the two-argument selector39 branch: V7 jump-table target `0x36A70`, V6 `0x37B84`. It appends a 40-byte OverrideMapChip to the first live vector at Game+0xA3E0, using key pair `(3,2)`, source CGRect `(0,384,160,128)` and destination CGRect `(704,480,160,128)`. Constructor/push sites: V7 `0x36B18/0x36B38`; V6 `0x37C2C/0x37C4C`. There is no key whitelist or duplicate lookup; repeated calls append duplicate keys.

Command10 is also structurally present and calls mapFill(3,2), but the scenario39 `mapFill` branch does something different: it clears the entire first OverrideMapChip vector by assigning the vector end pointer at Game+0xA3E4 from its begin pointer at Game+0xA3E0. The selector39 branch is the final `scenario−20 == 19` table slot: V7 `0x2AA64 → 0x2AC7C`; V6 `0x2B97C → 0x2BB94`. The clear is the straight pointer store at V7 `0x2AC7C–0x2AC88` and V6 `0x2BB94–0x2BBA0`; the two supplied key bytes are not consulted by this branch.

However, neither command10 nor any command after it is reachable on the event's native control flow. Command3 and command8 are ScriptFuncEnd. Command1 can branch only to4; command2 can branch only to7. Both threshold paths terminate at command8, and the no-match path terminates at command3. There is no edge to command9. ScriptFuncEnd clears active index/state, optionally restores a separately saved parent Script context, and calls Game::endEventScene; it does not continue the current 15-record vector at index9. Thus the apparent mapFill clear, second wait, base-type reset and counter reset at commands10–13 are dead records for normal dispatch, and command14 is also unreachable.

The result is a native data/control-flow asymmetry that must be preserved: reachable command7 can append the same selector39 overlay on either count==3 or count==7, but the only mapFill clear and counter/base-type cleanup records are placed after a terminal ScriptFuncEnd. Do not silently rewrite the target or move the cleanup. Whether an independent script later clears this overlay is not established here.

### 9.4 Confirmed / open boundary

**Confirmed:** all 15 records are parsed and decoded; the active graph has one counter increment, two equality checks and three terminating paths. The `count==3` path sets BASE_DATA[23] type4, waits6 updates, and appends the `(3,2)` overlay; `count==7` appends the overlay without the type change; all other values end immediately. Commands9–14 are unreachable in normal execution.

**Open:** initial Script+0x78[4] value; actual turnEnd reservation/drain frequency; live counter values; existing BASE_DATA[23] contents/references; whether another independent script later clears the overlay; actual on-screen rendering/name; any authored explanation for the unreachable cleanup tail.
