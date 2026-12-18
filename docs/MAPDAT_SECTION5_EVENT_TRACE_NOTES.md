# map.dat section 5 — Story map structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

The original archive has SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

The indexed-file header is version1, 13 sections, header size `0x3C`; the end-offset table is strictly increasing and its final value equals the file length. One-based section5 has file bounds `[0x63CB,0x8395)`, size `0x1FCA` (8,138 bytes), section SHA-256 `1894b6a74ca1e656a1dff2c3c8cb4a85a14c53bc87382e95538d60c905c92073`.

Current-main parser implementations used/reproduced on the original bytes:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent factors at section offsets `0x597/0x598`: `21,21`; the post-span control is at `0x59B + 4×21×21 = 0x0C7F`.
- Control byte `0x05` at section offset `0x0C7F`: low bits select mode1; full unsigned count is five prefix records.
- Prefix payload begins at `0x0C80`. Mode1 groups one prefix record per group; the five groups are `[1,1,1,1,1]`.
- Prefix entries: offset `0x0C80` length0 → `0x0C81`; `0x0C81` length12 → `0x0C8E`; `0x0C8E` length8 → `0x0C97`; `0x0C97` length6 → `0x0C9E`; `0x0C9E` length12 → `0x0CAB`.
- Chained signed-BE16 table begins at section offset `0x0CAB`. First delta is `+306` (`0x0132`), producing initial cursor `0x0DDF`.
- All 256 chained signed-BE16 reads complete. Final cursor and event-count byte offset are `0x19DD`; event count is `8`.
- The eight descriptors and all nested command strings consume exactly through exclusive section end `0x1FCA`; trailing bytes: `0`.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x63CB`. Native command hashes cover concatenated marker+payload strings with signed-length wire bytes excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x19DE` | `0x7DA9` | 6 | `00 00 00` | `0008ac44a117363717ca329000ff54c3699b4547f14b6440fae7b1835221b22d` |
| 1 | 1 | `0x1A27` | `0x7DF2` | 67 | `00 00 00` | `36130d6e4e360867b8ed355a8ab4093fac07962ebbac0d9f035e51e4daa7534a` |
| 2 | 4 | `0x1BAC` | `0x7F77` | 21 | `03 01 03` | `b62a97d705ff68a19ca9a83aa5d00aa313bb70501333ef8e179bbbd1fb90e879` |
| 3 | 4 | `0x1C36` | `0x8001` | 26 | `04 02 00` | `82f7381f9b62b9770b024a539084ef694df5928a90ef7479515f70b02aa78561` |
| 4 | 4 | `0x1CE7` | `0x80B2` | 22 | `03 01 02` | `c8c2b00ac5baaaf7af8d077bb7e6579666a29be4cd64ad687b44a3e4a7336b61` |
| 5 | 4 | `0x1D7A` | `0x8145` | 4 | `04 00 00` | `0bba125bb078cf36819a8945f889a275acbf195d95474bcecd0aedcf5a7d0467` |
| 6 | 4 | `0x1DAE` | `0x8179` | 3 | `04 01 00` | `d32886507ca67c0a8f9aba04880603b67619d2c0431d13a4cbd80c716b94f027` |
| 7 | 4 | `0x1DDF` | `0x81AA` | 65 | `05 04 00` | `4c028236e3e00e0784d2beb2d1a5f00c8fb72c29fa70dbe01ddf55888141fb94` |

Numeric type inventory: one type0 (event0), one type1 (event1), and six type4 records (events2–7). Descriptor bytes `+18..+20` are retained as raw evidence only; no selector/caller meaning is assigned in this structural note. Event2's `03 01 03` and event4's `03 01 02` remain opaque until their native selector reader and caller arguments are matched.

## Evidence boundary

**Confirmed**
- Original archive and `map.dat` source identities, version1/13-section header and final file bound.
- Section5 bounds/hash, 21×21 extent factors, control/mode byte, five mode1 prefix records and exact group/offset/length sequence.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all eight descriptor locations/types/counts/raw +18..+20 values, native command-string hashes, exact nested consumption to section end and zero trailing bytes.

**Open**
- Exact Story stage-index transition that selects zero-based section index4 and whether that is the stage4 label in the native UI/flow.
- Type0/type1 EventDataInit scheduling and the Story-specific deferred RunStartScript release path for this section.
- Native callers, selector readers and caller guards for type4 events2–7; event2/event4 raw selector byte3 must not be interpreted by analogy.
- Command-level control flow, runtime predicates, state mutations, presentation, localization and player-facing meaning for all eight bodies.

## Next bounded native action

Trace the Story progression caller from the completed stage3 Result route and prove the stage index/section4 selection in both ARMv6 and ARMv7. Then trace section5's EventDataInit immediate/deferred reservations and the actual Story RunStartScript release point. Separately match type4 events2–7 to native EventCheck/CheckExtraEvent callers and selector-specific readers, preserving exact PCs, arguments and guard predicates. Do not assign routes from event index or raw descriptor bytes alone. Decode nested bodies only after their caller/scheduling routes are proven.

## 4. Story Result progression selects section5 (paired ARMv6 / ARMv7)

Section4's preceding Story transition trace establishes the generic non-final `Game::updateResult()` branch. The current section5 continuation uses that same branch with the prior Story map index3:

- Story selector is `Game+0xA7E4 == 0`.
- The current zero-based stage/map index is `Game+0xA7E0 == 3` (the fourth section, just traced as Story section4).
- `updateResult()` compares this value against final Story index9. Since3 !=9, it takes the non-final branch and increments `Game+0xA7E0` to4.
- `GameStart(false)` then calls `LoadMapData(true)`. The ordinary loader initializes MapData resource selector `+0x00` to0 and copies Game+0xA7E0 into MapData `+0x04`; selector0 reads `map.dat`, and zero-based section index4 selects one-based section5.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Story selector0 gate | `0x386D8–0x386E4` | `0x39888–0x39894` |
| read stage index / compare final index9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| non-final branch | `0x38734` | `0x398E4` |
| increment Game+0xA7E0 and clear Game+0xA84C | `0x38744–0x38750` | `0x398F0–0x39900` |
| `GameStart(false)` call | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `initState()` | `0x37F28` | `0x3907C` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

The selector/resource distinction matters: MapData `+0x00` is the resource selector (0=`map.dat`), while MapData `+0x04` is the zero-based section index. `MapData::Initialize()` clears `+0x00` to0; `Game::LoadMapData()` copies Game+0xA7E0 to `+0x04`. No alternate write is inserted between these operations on the ordinary Story caller path.

**Confirmed:** for Story selector0 with current index3, the non-final Result path increments to4 and selects map.dat section index4 / one-based section5 in both ARMv6 and ARMv7.

**Evidence boundary:** this is a static native caller/path proof. No live Result screen completion or runtime register capture is claimed. The section-index transition does not establish a player-facing stage title/name.

## 5. Story type0/type1 startup scheduling and deferred release (paired ARMv6 / ARMv7)

### 5.1 Descriptor appearance gates

The full 30-byte descriptors were read again from the original `map.dat`, not reconstructed from the shortened event-directory table:

| Event | Type | Descriptor section offset | Descriptor file offset | Full descriptor bytes `+0..+29` | `+6` | `+7` |
|---:|---:|---:|---:|---|---:|---:|
| 0 | 0 | `0x19DE` | `0x7DA9` | `01 00 0B 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00` | `00` | `00` |
| 1 | 1 | `0x1A27` | `0x7DF2` | `00 01 0C 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00` | `00` | `00` |

`Script::IsEventAppear(index)` reads signed descriptor byte +6. Its native fast path returns true immediately when +6 is zero (ARMv7 entry `0x73C90`, ARMv6 `0x754D4`); it does not call `ConditionCheck` on this branch. Descriptor byte +7 is not read by this success branch. Both section5 startup records therefore pass their appearance gates unconditionally in the supplied resource.

### 5.2 EventDataInit reservation order

`Script::LoadMapEvent()` first clears the previous Script queue/pending slot, invokes ScriptInit, parses the descriptors/command vectors, and then loops descriptors in vector/index order calling `EventDataInit(index)`. The paired native addresses are:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::LoadMapEvent()` entry | `0x74010` | `0x75854` |
| `ScriptStackClear()` call from loader | `0x741D0` | `0x75A14` |
| `ScriptInit()` call from loader | `0x741E4` | `0x75A28` |
| `EventDataInit(index)` loop call | `0x74324` | `0x75B68` |
| `EventDataInit()` entry | `0x73EC4` | `0x75708` |
| `IsEventAppear(index)` entry | `0x73C90` | `0x754D4` |
| type1 pending-index store to Script+`0x118` | `0x73F44` | `0x75788` |

Native dispatch for this section is:
- Event0/type0 passes `IsEventAppear(0)` and calls `ReserveScript(0)` immediately from `EventDataInit`.
- Event1/type1 passes `IsEventAppear(1)` and stores event index1 in the single deferred-start slot `Script+0x118`; it does not call `ReserveScript(1)` during the descriptor loop.

Because the loop visits event0 before event1, event0 is already active/reserved when event1 is stored as pending. `ReserveScript(0)` submits an event index to the 16-slot Script queue; it does not execute the six nested commands inline during map loading.

### 5.3 Story stage-YAS completion releases event1

After the new Story section loads, the ordinary Story introduction path is process0 Introduction → process2 FadeIn → process4 MapView → process3 stage YAS. `GameScene` calls EventCtrl/`isRun` before dispatching its process handler. At the end of stage YAS, `Game::updateStageAnimation()` sets process1 and calls `RunStartScript()` whenever `Game+0xA7E4 != 5`. Story selector0 passes that gate; the caller has no section/stage-index comparison, so the same path applies after loading section5.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateStageAnimation()` entry | `0x170C0` | `0x17C68` |
| stage-YAS completion/disposal | `0x17128–0x17154` | `0x17CD0–0x17CFC` |
| set process1 | `0x17160` | `0x17D08` |
| selector gate `Game+0xA7E4 != 5` | `0x1716C` | `0x17D14` |
| `RunStartScript()` call | `0x17178` | `0x17D20` |
| `RunStartScript()` entry | `0x70CD0` | `0x724FC` |

`RunStartScript()` reads pending index1 at Script+`0x118`, calls `ReserveScript(1)`, clears the pending slot to -1, and writes byte Script+`0xB48 = 1`. It does not execute event1's 67 nested commands inline. Since event0 was reserved during EventDataInit, event1 is appended behind event0 in the 16-entry queue.

The RunStartScript call occurs inside the stage-YAS process after that GameScene invocation's EventCtrl/`isRun` pass. The newly queued event1 therefore receives its first ordinary dispatch opportunity on the next eligible GameScene update; event0 remains ahead of it until its own ScriptFuncEnd promotion. The `isRun` gate prevents process1 continuation while Script work remains.

**Confirmed:** section5 event0/type0 (`+6=0`) is immediately reserved as index0; event1/type1 (`+6=0`) is deferred at Script+`0x118` and then reserved as index1 by the Story stage-YAS completion caller. Both ARMv6 and ARMv7 slices have matching call/control-flow structure.

**Open:** actual live Story selector, YAS completion timing, Script queue occupancy at the transition, and runtime execution of the two command bodies. This section documents the static native path only; no live capture is claimed.

## 6. Native type-4 caller routes for events2–7 (paired ARMv6 / ARMv7)

The six type4 records were matched against actual native `EventCheck` call arguments and the selector-specific `CheckExtraEvent` readers. The event index and descriptor bytes are not used in place of caller proof.

### 6.1 Events2 and4 — selector3, SetBattle owner-pair matching

Both records have descriptor `+18=3`, selecting `CheckExtraEvent` selector3. The paired selector3 branch is ARMv7 `0x6F918`, ARMv6 `0x71148`. It first calls `Game::isBattled(thirdArgument,fourthArgument)` and rejects a pair already marked battled. It then reads descriptor signed bytes +19 and +20 independently; each byte must match either the third or fourth `EventCheck` argument, unless that individual byte is sentinel5 (wildcard). The two descriptor values are therefore an unordered pair constraint, not a positional third/fourth tuple.

`Scene::Game::SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` only when the selected BASE_DATA owner differs from the selected ARMY_DATA owner. The native caller passes the ARMY owner+1 as the third argument and BASE owner+1 as the fourth:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBattle(BASE_DATA&,int)` entry | `0x2B240` | `0x2C168` |
| ARMY_DATA row lookup | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| compare BASE_DATA owner to ARMY_DATA owner | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| `EventCheck(4,3,armyOwner+1,baseOwner+1)` | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |
| selector3 reader in `CheckExtraEvent` | `0x6F918` | `0x71148` |

Map section5 matching:

| Event | Raw `+18..+20` | Required caller owner+1 pair (unordered) | Required owner IDs (unordered) |
|---:|---|---|---|
| 2 | `03 01 03` | `{1,3}` | `{0,2}` |
| 4 | `03 01 02` | `{1,2}` | `{0,1}` |

Both records additionally require the native SetBattle old/new owner inequality branch and `isBattled(armyOwner+1,baseOwner+1)==false`. Event2/event4 descriptor byte positions do not encode fixed argument order: the actual caller argument order remains ARMY then BASE.

### 6.2 Events3,5,6 — selector4, SetGameEnd state2,0,1

`Scene::Game::SetGameEnd()` entry is ARMv7 `0x15CA4`, ARMv6 `0x167B8`. Its per-state blocks require the corresponding Game+`0xA7EC` state bit to be enabled, the corresponding completion boolean in Game+`0xA810` to be false, and `GetSoldier(state)==0`. The completion boolean is set before issuing EventCheck.

**Fourth-argument correction applied here:** the fourth EventCheck argument is the retained `GetSoldier(state)` return. After its zero guard, actual calls use `(4,4,state,0)`; the fourth value is not a duplicate state index. The paired register/stack setup in both architecture slices confirms this.

| State | EventCheck arguments | ARMv7 call | ARMv6 call | Matching Map section5 event |
|---:|---|---:|---:|---:|
| 0 | `(4,4,0,0)` | `0x15D1C` | `0x16830` | event5 (`04 00 00`) |
| 1 | `(4,4,1,0)` | `0x15DA0` | `0x168B4` | event6 (`04 01 00`) |
| 2 | `(4,4,2,0)` | `0x15E28` | `0x1693C` | event3 (`04 02 00`) |

Selector4 is ARMv7 `CheckExtraEvent` branch `0x6F978`, ARMv6 `0x711A8`. It compares signed descriptor byte +19 exactly against EventCheck argument3; byte +20 is not read. Therefore event3 maps to SetGameEnd state2, event5 to state0 and event6 to state1. These remain conditional checks under the state-bit/completion/GetSoldier gates plus the outer EventCheck winner/queue admission; they are not unconditional triggers.

### 6.3 Event7 — selector5, guarded SetBaseUser owner-change

Event7 is the type4 descriptor at section offset `0x1DDF`, file offset `0x81AA`, raw `+18..+20 = 05 04 00`. Selector5 is ARMv7 `CheckExtraEvent` branch `0x6F984`, ARMv6 `0x711B4`; it reads signed descriptor byte +19 only. Value4 is wildcard; +20 is unused.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` reaches `EventCheck(4,5,newOwner,0)` only after coordinate/range validation, after the selected BASE_DATA row passes its leading -1 sentinel guard, and only when its existing owner differs from `newOwner`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBaseUser` entry | `0x2CE2C` | `0x2DDA4` |
| coordinate / range validation | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| BASE_DATA lookup / -1 sentinel guard | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| compare existing owner to `newOwner` | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

An invalid/sentinel row or same-owner call bypasses EventCheck. Event7 therefore matches the guarded real owner-change route.

**Confirmed:** all six Map section5 type4 descriptors have native caller matches in both ARM slices: event2 selector3 SetBattle pair{1,3}; event4 selector3 pair{1,2}; event3/5/6 selector4 SetGameEnd states2/0/1; event7 selector5 SetBaseUser owner change.

**Open:** runtime army/base owner pairs and `isBattled` results; SetGameEnd state/completion/soldier gates; SetBaseUser coordinates/sentinel/actual owners; outer winner/queue admission; whether any particular route is taken in a live stage4 session.

## 7. Event0 — six-command immediate type0 startup body

Section5 event0 is the immediate type0 startup record. §§5.1–5.3 establish its queue route: descriptor +6=0 passes `IsEventAppear`, EventDataInit immediately reserves index0, and type1 event1 is deferred until the Story stage-YAS completion caller submits it behind event0.

### 7.1 Exact original wire records and native strings

Wire records are shown separately from the native string stored by `LoadMapEvent`. Each native string is marker+payload; the signed-length wire byte is not part of the command.

| Index | Wire marker/length/payload | Resulting native string | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0E 02` | `25 01 00 02 00 0E 02` | Opcode37 `ifScript`, category1, target2; condition EventFlag group2 bit14 expected clear. |
| 1 | `23 04 01 00 05` | `23 01 00 05` | Opcode35 `skipGotoScript`, permission1, destination command5. This configures a future user-skip target; it is not an immediate branch. |
| 2 | `1F 01 02` | `1F 02` | Opcode31 `bgmPlayScript`, request `Manager::playBgm(2)`. |
| 3 | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 `sentenceScript`; the handler does not parse the payload as a resource/animation command. |
| 4 | `1C 01 0F` | `1C 0F` | Opcode28 `waitScript(15)`, nominally 30 Script wait-update passes if dispatched. It is skipped on the ordinary Story stage4 path. |
| 5 | `2A 00` | `2A` | Opcode42 `ScriptFuncEnd`, terminates event0. |

Concatenated native strings are 35 bytes and reproduce event0 directory SHA-256 `0008ac44a117363717ca329000ff54c3699b4547f14b6440fae7b1835221b22d`.

### 7.2 Group2 bit14 condition and skip configuration

Command0 payload is `00 0E 02`: BE16 bit index14, group selector2, expected state encoded by the high bit clear. Category1 invokes `EventFlag(2,14,3)` and compares the returned bit with expected0. Therefore the condition is true exactly when group2 bit14 is clear.

`ifScript` (ARMv7 `0x737AC`, ARMv6 `0x74FF4`) stores target−1 only for a true condition; the shared dispatcher increment lands on command2, bypassing command1. If bit14 is already set, command0 falls through to command1. `skipGotoScript` (ARMv7 `0x6E198`, ARMv6 `0x6F994`) sees permission1 and stores destination5 in Script+`0x11C`; it only makes the target available to the separate `Script::skip()` input action. The resource bytes do not prove that the user actually invokes skip.

### 7.3 BGM and Story-specific sentenceScript cursor behavior

Command2 (`1F 02`) dispatches to `bgmPlayScript` (ARMv7 `0x6E404`, ARMv6 `0x6FBFC`), which requests `Manager::playBgm(2)`. This is a confirmed native request; actual playback remains subject to Manager's current-track and resource-availability checks.

Command3 is opcode2 `sentenceScript` (ARMv7 `0x6F5FC`, ARMv6 `0x70E20`). The handler ignores the supplied string pointer and all 18 payload bytes for this dispatch. It increments Script+`0x10C`, then checks Game+`0xA7E4`; Story selector0 enters the Story-only final-stage check. It compares Game+`0xA7E0` to final Story index9. Section5 is index4, so the final-stage/`isOwnOnlyAlive()`/`toEndingProcess()` branch is not taken; the handler returns0 synchronously.

Because `sentenceScript` has already incremented the current command cursor itself, the common ScriptFunc postamble increments it a second time (ARMv7 `0x73B94–0x73BC0`, ARMv6 `0x753D8–0x75404`). It therefore moves from command3 past command4 and lands on command5. The encoded `waitScript(15)` at command4 is not dispatched and must not be counted as a 30-pass delay.

### 7.4 Complete ordinary-path control flow

```text
0: if group2 bit14 is clear?
   true  -> 2
   false -> 1: configure optional skip target5
2: request BGM2
3: sentenceScript (Story index4 is not final; synchronous double cursor advance)
   -> command4 wait is skipped
5: ScriptFuncEnd
```

**Confirmed:** all six commands are accounted for. If group2 bit14 is clear, command1 is bypassed; if it is set, command1 only configures skip target5. Without an actual skip action, both paths request BGM2, execute the non-final Story sentenceScript path, skip command4's wait30, and end at command5. Event0 does not mutate group2 bit14.

**Open:** live entry value of group2 bit14; whether skip is invoked; actual BGM2 audibility; localized/Story meaning of the ignored 18-byte sentence payload; whether stage4 startup is observed in a live session.

## 8. Event1 — 67-command deferred type1 Story startup body

Section5 event1 is the type1 record at descriptor section offset `0x1A27` / file offset `0x7DF2`. Sections5.1–5.3 prove its deferred route: EventDataInit stores index1 at Script+`0x118`, and Story stage-YAS completion submits it behind already-active event0. This section documents the command body reached through that queue; it does not claim a live stage4 capture.

### 8.1 Native stream integrity and full wire/native decode

The nested string vector begins at section offset `0x1A47` and ends at `0x1BAC`, exactly the event2 descriptor boundary. There are 67 records; concatenated marker+payload native strings total 290 bytes and SHA-256 to `36130d6e4e360867b8ed355a8ab4093fac07962ebbac0d9f035e51e4daa7534a`, matching the event directory. `Wire` contains marker, signed-length byte, and payload. `Native` is marker+payload only.

| Idx | Wire record | Native string | Decode |
|---:|---|---|---|
| 0 | `29 00` | `29` | Opcode41, shared nested-command cursor advance. |
| 1 | `03 0A 03 00 01 00 00 00 00 00 00 01` | `03 03 00 01 00 00 00 00 00 00 01` | Opcode3 expression action3, STATE_DATA index1, mode0/literal1; conditionally calls `BetrayFunc(1,1)` if STATE_DATA[1]+0 differs, then writes1 to that +0 field. |
| 2 | `03 0A 03 00 02 00 00 00 00 00 00 01` | `03 03 00 02 00 00 00 00 00 00 01` | Opcode3 expression action3, STATE_DATA index2, mode0/literal1; conditionally calls `BetrayFunc(2,1)`, then writes1 to STATE_DATA[2]+0. |
| 3 | `25 06 01 00 05 00 0E 02` | `25 01 00 05 00 0E 02` | Opcode37 ifScript, category1, true target5; condition tests group2 bit14 expected clear. |
| 4 | `23 04 01 00 42` | `23 01 00 42` | Opcode35 skipGotoScript permission1, future skip target66. Configures Script+0x11C; not an immediate jump. |
| 5 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 6 | `1C 01 0A` | `1C 0A` | Opcode28 waitScript(10) =20 Script/EventCtrl wait-update passes. |
| 7 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 8 | `18 06 01 00 00 08 00 01` | `18 01 00 00 08 00 01` | Opcode24 mapScrollScript: selector1, scroll to the head-base of STATE_DATA[1]; enters Script state24 and yields until the target is reached. |
| 9 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 10 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 11 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 12 | `12 0B 00 0B 02 02 02 00 00 00 00 01 00` | `12 00 0B 02 02 02 00 00 00 00 01 00` | Opcode18 effectScript: selector11, mode2, signed STATE_DATA index2, wait flag1; starts that state's head-base YAS animation and waits in Script state18 for animation completion. |
| 13 | `13 01 00` | `13 00` | Opcode19, no dedicated handler; shared cursor advance. |
| 14 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 15 | `00 06 01 A9 00 0A 01 01` | `00 01 A9 00 0A 01 01` | Opcode0 messageScript → `addEventText(0,1,1,10)`. |
| 16 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 17 | `00 06 02 1F 01 0F 01 02` | `00 02 1F 01 0F 01 02` | messageScript → `addEventText(1,2,2,15)`. |
| 18 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 19 | `00 06 03 A9 00 0A 01 01` | `00 03 A9 00 0A 01 01` | messageScript → `addEventText(0,3,1,10)`. |
| 20 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 21 | `00 06 04 1F 01 0F 01 02` | `00 04 1F 01 0F 01 02` | messageScript → `addEventText(1,4,2,15)`. |
| 22 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 23 | `00 06 05 A9 00 0A 01 01` | `00 05 A9 00 0A 01 01` | messageScript → `addEventText(0,5,1,10)`. |
| 24 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 25 | `00 06 06 1F 01 0F 01 02` | `00 06 1F 01 0F 01 02` | messageScript → `addEventText(1,6,2,15)`. |
| 26 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 27 | `00 06 07 A9 00 0A 01 01` | `00 07 A9 00 0A 01 01` | messageScript → `addEventText(0,7,1,10)`. |
| 28 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 29 | `00 06 08 1F 01 0F 01 02` | `00 08 1F 01 0F 01 02` | messageScript → `addEventText(1,8,2,15)`. |
| 30 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 31 | `00 06 09 A9 00 0A 01 01` | `00 09 A9 00 0A 01 01` | messageScript → `addEventText(0,9,1,10)`. |
| 32 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 33 | `00 06 0A 1F 01 0F 01 02` | `00 0A 1F 01 0F 01 02` | messageScript → `addEventText(1,10,2,15)`. |
| 34 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 35 | `00 06 0B A9 00 0A 01 01` | `00 0B A9 00 0A 01 01` | messageScript → `addEventText(0,11,1,10)`. |
| 36 | `1C 01 0F` | `1C 0F` | waitScript(15) =30 passes. |
| 37 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 38 | `18 06 00 00 00 08 00 01` | `18 00 00 00 08 00 01` | mapScrollScript selector0, scroll to the head-base of STATE_DATA[0]; state24 until target. |
| 39 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 40 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 41 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 42 | `12 0B 00 0B 02 02 00 09 00 00 00 01 00` | `12 00 0B 02 02 00 09 00 00 00 01 00` | effectScript selector11, mode2, signed STATE_DATA index0, wait flag1; starts state0's head-base YAS and waits in state18 for completion. |
| 43 | `13 01 00` | `13 00` | Opcode19, no dedicated handler; shared cursor advance. |
| 44 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 45 | `00 06 0C A9 00 00 01 03` | `00 0C A9 00 00 01 03` | messageScript → `addEventText(0,12,3,0)`. |
| 46 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 47 | `00 06 0D 1F 01 14 01 04` | `00 0D 1F 01 14 01 04` | messageScript → `addEventText(1,13,4,20)`. |
| 48 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 49 | `00 06 0E A9 00 00 01 03` | `00 0E A9 00 00 01 03` | messageScript → `addEventText(0,14,3,0)`. |
| 50 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 51 | `00 06 0F 1F 01 14 01 04` | `00 0F 1F 01 14 01 04` | messageScript → `addEventText(1,15,4,20)`. |
| 52 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 53 | `00 06 10 A9 00 00 01 03` | `00 10 A9 00 00 01 03` | messageScript → `addEventText(0,16,3,0)`. |
| 54 | `1C 01 0F` | `1C 0F` | waitScript(15) =30 passes. |
| 55 | `18 06 FF 04 03 08 00 01` | `18 FF 04 03 08 00 01` | mapScrollScript selector−1, explicit matrix coordinates `(4,3)`; state24 until target. |
| 56 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 57 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 58 | `12 0B 00 14 00 00 04 03 00 00 01 00` | `12 00 14 00 00 04 03 00 00 01 00` | effectScript selector20, mode0, matrix coordinates `(4,3)`, wait flag1; creates generic marker-effect subtype3 and waits in state18 for its native completion gate. |
| 59 | `13 01 00` | `13 00` | Opcode19, no dedicated handler; shared cursor advance. |
| 60 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 61 | `00 06 11 A9 02 00 01 00` | `00 11 A9 02 00 01 00` | messageScript → `addEventText(2,17,0,0)`. |
| 62 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 63 | `18 06 00 0A 0A 08 00 01` | `18 00 0A 0A 08 00 01` | mapScrollScript selector0, scroll again to the head-base of STATE_DATA[0]; state24 until target. |
| 64 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | Opcode30 bgmFadeScript gate byte+1=0; immediate no-op, no Manager::playBgm call. |
| 65 | `04 05 02 00 0E 01` | `04 02 00 0E 01` | Opcode4 flagScript: EventFlag group2, bit14, operation1 (set); group2 mutation tail persists the group words to SaveData::Skip. |
| 66 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd, finishes the deferred startup function. |

### 8.2 Bit14 condition, optional skip and persistent completion flag

Command3 payload is `00 0E 02`: BE16 bit index14, group selector2, expected state clear. Category1 invokes `EventFlag(2,14,3)` and compares the returned bit with expected0. Therefore the ifScript condition is true exactly when group2 bit14 is clear.

When bit14 is clear, command3 branches to command5 and bypasses command4, so this event does not configure a skip target on that path. When bit14 is already set, command3 falls through; command4 stores destination66 in Script+`0x11C`. This only enables the separate `Script::skip()` action; it does not jump immediately and the event bytes do not prove that the action is invoked.

Under ordinary completion without a user skip, both condition paths execute the same 67-command body and reach command65, which sets group2 bit14. The group2 EventFlag mutation tail copies the updated group2 words into `SaveData::Skip` and calls save(). If the optional skip is actually consumed at target66, it bypasses commands5–65; that path starts with bit14 already set and does not clear it. Thus the native state relation is: the clear-bit path runs the body and persists bit14 set; the pre-set path can expose a skip-to-end action while preserving the already-set bit. The authored name/purpose of bit14 is not established.

Event0 also checks group2 bit14 but does not mutate it. The two startup scripts therefore consult the same flag, with event1 being the normal-completion writer. No symbolic flag name or narrative interpretation is assigned.

### 8.3 Expression, map-scroll and effect semantics

Commands1 and2 are opcode3 `expressionScript` action3. Both use literal value1 and mode0; their signed BE16 STATE_DATA indices are1 and2. The native action3 path compares the resolved value against the selected STATE_DATA row's first 32-bit field at +0. If different, it calls `Game::BetrayFunc(stateIndex,1)`, then writes1 to that field. This records the exact state mutations/call arguments; it does not assign a player-facing state label.

Map-scroll commands are indices8,38,55,63. Opcode24 reads its signed target selector at string+1:
- Command8 selector1 selects STATE_DATA[1]'s head-base index (`STATE_DATA+0x04`).
- Commands38 and63 selector0 select STATE_DATA[0]'s head-base index.
- Command55 selector−1 instead uses explicit matrix coordinate `(4,3)` from string bytes+2/+3.

Each mapScrollScript resolves the selected BASE_DATA map position, converts it through `worldToViewPos`, stores destination/direction in Script+`0x744..+0x750`, increments the command cursor, enters Script state24 and yields. `MapScrollFunc` moves the view by a fixed0.06 map-view units per update pass until reaching the destination, then clears state24. These are movement-completion gates, not fixed waitScript counts; the actual scale and selected BASE_DATA positions at runtime remain open. Paired transform/cursor sites and the native worldToViewPos formula are in `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`.

Effect commands are indices12,42,58:
- Command12: selector11/mode2/STATE_DATA[2], wait flag1. It resolves that state's head base and starts the shared Script-owned YAS animation at +`0x7C0`.
- Command42: selector11/mode2/STATE_DATA[0], wait flag1; same path for state0.
- Command58: selector20/mode0, explicit matrix coordinate `(4,3)`, wait flag1. It resolves the local position, stores generic subtype `20−17=3`, appends a marker position to Script+`0x76C`, and lazily loads `base_flash.png` into Script+`0x778`. The referenced PNG itself is absent from the reduced source archive, so no visible/game-facing name is assigned to subtype3.

The first two effect commands enter Script state18 and wait for `yas::Animation::isPlayEnd()` through `EffectFunc`/`updateBasePointEffect`. The generic selector20 command also enters state18, but `EffectFunc` calls `updateBaseCursorEffect`: it increments Script+`0x760` each EventCtrl call, toggles Script+`0x764` when Game+`0xA690` is divisible by10, and clears the marker vector/state18 when the counter becomes61 (>60). This is a 61-call effect completion gate, not a duration in seconds or rendered frames.

### 8.4 EventText, audio and explicit wait counts

There are 17 opcode0 EventText submissions. The native call order is `addEventText(cmd[+3], cmd[+1], signed(cmd[+6]), cmd[+4])`; the exact tuples are retained in the command table, with no localized text labels. messageScript sets Script state0, increments the command cursor once and yields; it does not take the common cursor postamble increment.

Opcode32 command20 has selector14, which maps through the 35-entry native selector table to `Manager::playSe(10)`. Manager selects the shared SoundEffect at index10, applies configured volume and calls `SoundEffect::play(false)` (non-looping). This confirms a sound request, not observed audibility or a resource display name.

Opcode30 command64 has gate byte+1=0. The native bgmFadeScript only calls Manager::playBgm when that byte equals1; therefore the command is an immediate no-op. There is no opcode31 direct BGM request and no gradual BGM fade in this body.

There are 24 opcode28 `waitScript` commands. Their encoded values sum to195, hence they store a total of **390 Script/EventCtrl wait-update passes** over the normal linear path. This total excludes the two state18 YAS-animation completion gates, the state18 generic-marker completion gate and the four state24 map-scroll completion gates. Those are independent release conditions. Wait counts are update passes, not seconds or proven rendered frames.

### 8.5 Paired ARMv6 / ARMv7 handler verification

| Handler / consumer | ARMv7 | ARMv6 |
|---|---:|---:|
| `ScriptFunc` / dispatch-table region | `0x73840` / `0x738B8–0x738C0` | `0x75088` / `0x750FC–0x75104` |
| expressionScript | `0x703A0` | `0x71BD8` |
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| effectScript | `0x72E64` | `0x746A0` |
| EffectFunc | `0x733A8` | `0x74B30` |
| updateBasePointEffect | `0x7080C` | `0x7203C` |
| updateBaseCursorEffect | `0x73348` | `0x74B8C` |
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| sePlayScript | `0x6E27C` | `0x6FA74` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| EventCtrl / EventFlag | `0x73BF8` / `0x700C4` | `0x7543C` / `0x718FC` |

MapScrollScript's V7 entry is `0x71C08`; its paired V6 coordinate/transform operations are traced at `0x7359C–0x735E4` in `docs/MAP_SCROLLSCRIPT_VIEW_TRANSFORM_NOTES.md`. The two architecture slices agree on target selection, Script cursor increment, state24 release and movement formula, but their pre-transform anchors differ; see that note and do not assume identical numeric view targets.

**Confirmed:** all67 native strings are decoded and hash-verified. The first branch checks group2 bit14 and optionally configures skip66. Normal completion performs two STATE_DATA action3 writes, four map scrolls, two state18 head-base YAS plays, one generic selector20 marker effect at `(4,3)`, one non-looping SoundEffect index10 request, 17 numeric EventText submissions and 24 waitScript sites totaling390 update passes; the bgmFade command is a no-op; command65 sets/saves group2 bit14; command66 ScriptFuncEnd closes.

**Open:** initial group2 bit14 value and any actual skip action; runtime STATE_DATA[1]/[2]/[0] first fields and head-base indices; dynamic scale/map position at the four scroll calls; actual SoundEffect audibility; contents/visual identity of `base_flash.png` tile3 and YAS resource; localized EventText text and authored story meaning.

## 9. Event2 — 21-command selector3 / SetBattle owner-pair `{1,3}` body

Caller route is proven in §6.1: `SetBattle(BASE_DATA&,int)` reaches `EventCheck(4,3,armyOwner+1,baseOwner+1)` only on the unequal-owner path; selector3 rejects `isBattled(third,fourth)==true`, then independently matches descriptor +19 and +20 to either owner+1 value (or individual wildcard5). Event2 raw +18..+20=`03 01 03`, so its required unordered caller pair is `{1,3}` (actual owner IDs `{0,2}`).

### 9.1 Exact original wire records and native strings

| Index | Wire marker/length/payload | Native marker+payload | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0F 02` | `25 01 00 02 00 0F 02` | Opcode37 ifScript, category1, target2; group2 bit15 expected clear. |
| 1 | `23 03 01 00 14` | `23 01 00 14` | Opcode35 skipGotoScript permission1, future skip target20. |
| 2 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 3 | `1C 01 07` | `1C 07` | Opcode28 waitScript(7)=14 Script/EventCtrl update passes. |
| 4 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Opcode22 tone-in: direction1, duration8 ToneFunc updates, RGB(0,0,0), max alpha128, wait flag1. |
| 5 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 6 | `20 01 0A` | `20 0A` | Opcode32 sePlayScript selector10 → `Manager::playSe(8)`, non-looping request. |
| 7 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Opcode21 flashScript: input RGB(255,255,255)→stored RGB(127,127,127), duration4 EventCtrl passes, alpha128. |
| 8 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 9 | `20 01 1C` | `20 1C` | sePlayScript selector28 → `Manager::playSe(20)`, non-looping request. |
| 10 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Second flashScript: stored RGBA(127,127,127,128), duration4 EventCtrl passes. |
| 11 | `1C 01 0F` | `1C 0F` | waitScript(15)=30 passes. |
| 12 | `00 06 12 A9 00 0B 01 01` | `00 12 A9 00 0B 01 01` | Opcode0 messageScript → `addEventText(0,18,1,11)`. |
| 13 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 14 | `00 06 13 1F 01 02 01 03` | `00 13 1F 01 02 01 03` | messageScript → `addEventText(1,19,3,2)`. |
| 15 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 16 | `00 06 14 A9 00 0B 01 01` | `00 14 A9 00 0B 01 01` | messageScript → `addEventText(0,20,1,11)`. |
| 17 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 18 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Opcode22 tone-out: direction0, duration8, RGB(0,0,0), max alpha128, wait flag1. |
| 19 | `04 04 02 00 0F 01` | `04 02 00 0F 01` | Opcode4 flagScript: EventFlag group2, bit15, operation1 (set); group2 save tail copies all16 words to SaveData::Skip and calls save(). |
| 20 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd. |

Concatenated native strings contain85 bytes; SHA-256 `b62a97d705ff68a19ca9a83aa5d00aa313bb70501333ef8e179bbbd1fb90e879` matches the section5 directory.

### 9.2 Condition, optional skip, and effect sequence

Command0 payload `00 0F 02` is category1 EventFlag test: group2, bit15, expected clear. If bit15 is clear, ifScript branches directly to command2 and bypasses command1. If bit15 is already set, execution falls through to command1, which stores skip destination20 in Script+`0x11C`. This only enables the separate `Script::skip()` action; it is not an immediate jump, and no actual skip input is observed.

Without a separate skip action, both condition paths execute the same presentation body and reach command19, which sets/saves group2 bit15. If the optional skip is consumed when already-set bit15 made it available, it jumps to command20 and bypasses the body/flag writer; the bit is already set in that case. Event2 does not assign a symbolic name to bit15.

Command4 fades a black overlay in over eight ToneFunc calls; the nonzero tone direction remains active at max alpha128 after completion. Command18 fades it out over eight ToneFunc calls and disables the tone state at completion. These waits are ToneFunc state22 completion gates, separate from opcode28 wait counts.

Commands7 and10 each store RGBA(127,127,127,128) after halving the white input RGB. Duration byte1 shifts left two to a four-call EventCtrl countdown; DrawEventCtrl emits the full-screen flash fill only while that countdown is odd. The adjacent 20-pass/30-pass waitScript countdowns are separate and do not define flash duration.

SE selectors10 and28 map through the native 35-entry table to SoundEffect indices8 and20 respectively; Manager::playSe calls `SoundEffect::play(false)`, so these are non-looping requests. Actual audibility and resource display names remain unobserved/unresolved.

EventText calls use `addEventText(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`, giving the three numeric tuples in the table. No localized text labels are assigned. The seven waitScript values are `[7,10,10,15,5,5,10]`, sum62, therefore124 Script/EventCtrl wait-update passes. This total excludes two eight-call ToneFunc fades and two four-call flash countdowns.

**Confirmed:** all21 commands and their wire/native forms are accounted for; branch target20 is optional skip configuration; both normal condition paths reach tone/SE/flash/EventText sequence and set/save group2 bit15; exact native hash matches the descriptor. **Open:** caller pair/runtime `isBattled`, initial bit15, actual skip/SE/display occurrence, localized text and authored flag meaning.

## 10. Event4 — 22-command selector3 / SetBattle owner-pair `{1,2}` body

Caller route is proven in §6.1. Event4 raw +18..+20=`03 01 02`; selector3 requires unordered owner+1 pair `{1,2}` (actual owner IDs `{0,1}`), the guarded unequal-owner SetBattle path, and `isBattled(armyOwner+1,baseOwner+1)==false`.

### 10.1 Exact original wire records and native strings

| Index | Wire marker/length/payload | Native marker+payload | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 10 02` | `25 01 00 02 00 10 02` | ifScript category1 target2; group2 bit16 expected clear. |
| 1 | `23 03 01 00 15` | `23 01 00 15` | skipGotoScript permission1, future destination21. |
| 2 | `29 00` | `29` | Opcode41 shared cursor advance. |
| 3 | `1C 01 07` | `1C 07` | waitScript(7)=14 wait-update passes. |
| 4 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Tone-in: direction1, duration8, RGB(0,0,0), max alpha128, wait1. |
| 5 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 6 | `20 01 1C` | `20 1C` | sePlay selector28 → `Manager::playSe(20)`, non-looping. |
| 7 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Flash: input white→stored RGB(127,127,127), duration4 EventCtrl passes, alpha128. |
| 8 | `1C 01 0F` | `1C 0F` | waitScript(15)=30 passes. |
| 9 | `00 06 15 A9 00 02 01 03` | `00 15 A9 00 02 01 03` | messageScript → `addEventText(0,21,3,2)`. |
| 10 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 11 | `00 06 16 1F 01 13 01 02` | `00 16 1F 01 13 01 02` | messageScript → `addEventText(1,22,2,19)`. |
| 12 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 13 | `00 06 17 A9 00 02 01 03` | `00 17 A9 00 02 01 03` | messageScript → `addEventText(0,23,3,2)`. |
| 14 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 15 | `00 06 18 1F 01 13 01 02` | `00 18 1F 01 13 01 02` | messageScript → `addEventText(1,24,2,19)`. |
| 16 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 17 | `00 06 19 A9 00 02 01 03` | `00 19 A9 00 02 01 03` | messageScript → `addEventText(0,25,3,2)`. |
| 18 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 19 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Tone-out: direction0, duration8, RGB black, max alpha128, wait1. |
| 20 | `04 04 02 00 10 01` | `04 02 00 10 01` | flagScript sets group2 bit16 (operation1); persists through SaveData::Skip/save. |
| 21 | `2A 00` | `2A` | ScriptFuncEnd. |

Concatenated native strings contain93 bytes; SHA-256 `c8c2b00ac5baaaf7af8d077bb7e6579666a29be4cd64ad687b44a3e4a7336b61` matches the section5 directory.

### 10.2 Condition, optional skip and presentation

Command0 tests group2 bit16 expected clear. A clear bit branches to command2, bypassing command1. If already set, command1 configures skip target21 in Script+`0x11C`; only a separate Script::skip action consumes it. Without that action, both predicate paths execute the same body and command20 sets/saves bit16. If skip is consumed, the script jumps to its final ScriptFuncEnd while the bit was already set.

Command4 tones the black overlay in for eight ToneFunc update calls and leaves it at max alpha128; command19 tones it out for eight calls and disables it. Command7 produces the stored gray flash RGBA(127,127,127,128) for a four-EventCtrl-update countdown; the following 30-pass waitScript is longer but independent.

Command6 is SE selector28→SoundEffect index20, non-looping request. Five EventText tuples are `(0,21,3,2)`, `(1,22,2,19)`, `(0,23,3,2)`, `(1,24,2,19)`, `(0,25,3,2)`. The eight waitScript values `[7,10,15,5,5,5,5,10]` sum62, therefore124 Script/EventCtrl wait-update passes. That count excludes the two tone fades and the flash countdown.

**Confirmed:** all22 command records and wire/native forms are accounted; the script optionally configures skip21 when bit16 is already set, otherwise runs black tone-in, SE20 request, flash, five numeric EventText submissions, black tone-out, sets/saves group2 bit16 and ScriptFuncEnd. The native hash matches the section directory. **Open:** runtime owner pair/isBattled result, initial bit16 and skip occurrence, actual audio/visual outcome, localized text and authored meaning.

## 11. Event3 — 26-command selector4 / SetGameEnd state2 body

Caller route is proven in §6.2: selector4 compares descriptor signed byte +19 to `EventCheck` argument3. Event3 raw +18..+20=`04 02 00`, so it matches `SetGameEnd` state2. The caller reaches it only when Game+0xA7EC bit2 is enabled, the corresponding completion boolean is false, and `GetSoldier(2)==0`; actual EventCheck arguments are `(4,4,2,0)`.

### 11.1 Exact original wire records and native strings

| Index | Wire marker/length/payload | Native marker+payload | Decode |
|---:|---|---|---|
| 0 | `1C 01 0A` | `1C 0A` | Opcode28 waitScript(10)=20 Script/EventCtrl wait-update passes. |
| 1 | `00 06 1E 5B 02 0F 01 00` | `00 1E 5B 02 0F 01 00` | Opcode0 messageScript → `addEventText(2,30,0,15)`. |
| 2 | `1E 04 00 01 00 1E` | `1E 00 01 00 1E` | Opcode30 bgmFadeScript gate byte+1=0; immediate no-op, no BGM request/fade. |
| 3 | `25 06 01 00 05 00 11 02` | `25 01 00 05 00 11 02` | Opcode37 ifScript category1, true target5; group2 bit17 expected clear. |
| 4 | `23 03 01 00 18` | `23 01 00 18` | Opcode35 skipGotoScript permission1, future skip destination24. |
| 5 | `1F 01 02` | `1F 02` | Opcode31 bgmPlayScript requests `Manager::playBgm(2)`. |
| 6 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Opcode22 black tone-in: direction1, duration8 ToneFunc calls, RGB(0,0,0), max alpha128, wait1. |
| 7 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 8 | `00 06 21 A9 00 00 01 03` | `00 21 A9 00 00 01 03` | messageScript → `addEventText(0,33,3,0)`. |
| 9 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 10 | `00 06 22 1F 01 14 01 04` | `00 22 1F 01 14 01 04` | messageScript → `addEventText(1,34,4,20)`. |
| 11 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 12 | `00 06 23 A9 00 00 01 03` | `00 23 A9 00 00 01 03` | messageScript → `addEventText(0,35,3,0)`. |
| 13 | `1C 01 14` | `1C 14` | waitScript(20)=40 passes. |
| 14 | `00 06 1A A9 00 0A 01 01` | `00 1A A9 00 0A 01 01` | messageScript → `addEventText(0,26,1,10)`. |
| 15 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 16 | `00 06 1B 1F 01 0F 01 02` | `00 1B 1F 01 0F 01 02` | messageScript → `addEventText(1,27,2,15)`. |
| 17 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 18 | `00 06 1C A9 00 0A 01 01` | `00 1C A9 00 0A 01 01` | messageScript → `addEventText(0,28,1,10)`. |
| 19 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 20 | `00 06 1D 1F 01 0F 01 02` | `00 1D 1F 01 0F 01 02` | messageScript → `addEventText(1,29,2,15)`. |
| 21 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | bgmFadeScript gate0; immediate no-op. |
| 22 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Opcode22 black tone-out: direction0, duration8 ToneFunc calls, RGB black, max alpha128, wait1. |
| 23 | `04 04 02 00 11 01` | `04 02 00 11 01` | Opcode4 flagScript: sets EventFlag group2 bit17 (operation1); copies group2 words to SaveData::Skip and calls save(). |
| 24 | `28 01 00` | `28 00` | Opcode40 gameEndScript numeric result0; writes Game+0xA850=0, calls ScriptStackClear, returns1. |
| 25 | `2A 00` | `2A` | ScriptFuncEnd record follows command24 in the resource but is not reached on the ordinary path because gameEndScript clears the stack and returns1. |

Concatenated native strings contain119 bytes; SHA-256 `82f7381f9b62b9770b024a539084ef694df5928a90ef7479515f70b02aa78561` matches the section5 directory.

### 11.2 Bit17 branch, optional skip, and result path

Command3 payload `00 11 02` is category1 EventFlag test: group2, signed bit index17, expected state clear. If bit17 is clear, ifScript branches directly to command5 and bypasses command4. If bit17 is already set, command4 configures optional skip destination24 in Script+`0x11C`; the command itself does not jump. A separate `Script::skip()` action may consume that target, but no actual player/system skip action is observed.

Without a separate skip action, both predicate paths execute the same command5–24 body. Command23 sets group2 bit17 and persists the group2 words. If the optional skip is consumed when bit17 was already set, it jumps to command24, bypassing command23; the already-set flag remains set. No symbolic name is assigned to bit17.

Command24 is opcode40 `gameEndScript` with signed result byte+1 equal to0. It writes Game+`0xA850=0`, calls ScriptStackClear, clears active/pending script state and returns1. Thus the following command25 ScriptFuncEnd is not reached on normal execution; it remains a resource record after the terminal stack-clear command.

### 11.3 Tone, audio, messages and waits

Command5 requests BGM track2 through opcode31. The actual Manager transition is subject to its current-track and availability guards. Commands2 and21 are opcode30 records with gate byte+1=0; both return without calling Manager::playBgm and do not implement a gradual fade.

Command6 tones a black overlay in over eight ToneFunc calls, leaving its nonzero tone direction/max alpha128 active; command22 fades it out over eight ToneFunc calls and disables the tone at completion. These are state22 completion waits, separate from opcode28 countdowns.

There are eight opcode0 EventText submissions with exact numeric tuples: `(2,30,0,15)`, `(0,33,3,0)`, `(1,34,4,20)`, `(0,35,3,0)`, `(0,26,1,10)`, `(1,27,2,15)`, `(0,28,1,10)`, `(1,29,2,15)`. No localized labels are inferred. There are eight waitScript sites with encoded values `[10,10,5,5,20,5,5,10]`, sum70, hence140 Script/EventCtrl wait-update passes. This count excludes the two eight-call ToneFunc fades.

**Confirmed:** all26 native strings and wire records are accounted; native hash matches directory. The category1 check tests group2 bit17; an already-set bit configures optional skip24. Normal completion requests BGM2, performs black tone-in/out, submits eight numeric EventText records and eight waits totaling140 passes, sets/saves bit17, then gameEnd result0 clears ScriptStack. The final ScriptFuncEnd record is unreachable after opcode40. **Open:** runtime bit17 and SetGameEnd state2 gates, any skip action, BGM audibility, localized message content and authored flag/result meaning.

## 12. Event5 — four-command selector4 / SetGameEnd state0 result body

Caller route is proven in §6.2: event5 descriptor raw +18..+20=`04 00 00` matches selector4 state0. `SetGameEnd()` calls `EventCheck(4,4,0,0)` only under its state0 Game+0xA7EC bit, completion-flag-false and `GetSoldier(0)==0` gates.

| Index | Wire marker/length/payload | Native marker+payload | Decode |
|---:|---|---|---|
| 0 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 Script/EventCtrl update passes. |
| 1 | `00 06 1F 5B 02 00 01 00` | `00 1F 5B 02 00 01 00` | messageScript → `addEventText(2,31,0,0)`. |
| 2 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | bgmFadeScript gate byte+1=0; immediate no-op, no Manager::playBgm call. |
| 3 | `28 01 02` | `28 02` | Opcode40 gameEndScript signed result2; writes Game+0xA850=2, calls ScriptStackClear and returns1. |

Concatenated native strings contain16 bytes; SHA-256 `0bba125bb078cf36819a8945f889a275acbf195d95474bcecd0aedcf5a7d0467` matches the section5 directory.

The body is linear. The wait consumes20 Script/EventCtrl updates; messageScript submits one numeric EventText tuple; opcode30 is inactive because its gate is zero; opcode40 writes the exact numeric result2 and clears the active/pending Script stack. There is no explicit opcode42 ScriptFuncEnd record and no fifth nested command. The message's localized text and the player-facing interpretation of result2 remain Open.

Paired handlers: waitScript ARMv7/ARMv6 `0x6DA08/0x6F204`; messageScript `0x6F6E0/0x70F0C`; bgmFadeScript `0x6E428/0x6FC20`; gameEndScript `0x6E7B0/0x6FFA8`.

**Confirmed:** all four records are accounted for; exact directory hash matches. The event waits20, submits `EventText(2,31,0,0)`, makes no BGM request, then ends with numeric result2 and ScriptStackClear. **Open:** caller gate/live state, actual visibility of the EventText, localized text and meaning of result2.

## 13. Event6 — three-command selector4 / SetGameEnd state1 flag body

Caller route is proven in §6.2: event6 descriptor raw +18..+20=`04 01 00` matches selector4 state1. `SetGameEnd()` calls `EventCheck(4,4,1,0)` only when the state1 A7EC bit is enabled, completion flag is still false and `GetSoldier(1)==0`.

| Index | Wire marker/length/payload | Native marker+payload | Decode |
|---:|---|---|---|
| 0 | `1C 01 0F` | `1C 0F` | waitScript(15)=30 Script/EventCtrl update passes. |
| 1 | `00 06 2C 1F 01 11 01 02` | `00 2C 1F 01 11 01 02` | messageScript → `addEventText(1,44,2,17)`. |
| 2 | `04 04 00 00 06 01` | `04 00 00 06 01` | flagScript: EventFlag group0, bit6, operation1 (set). Group0 does not take the group2-specific SaveData::Skip persistence tail. |

Concatenated native strings contain14 bytes; SHA-256 `d32886507ca67c0a8f9aba04880603b67619d2c0431d13a4cbd80c716b94f027` matches the section5 directory.

There is no explicit opcode42 terminator. After command2 flagScript returns synchronously, ScriptFunc's common cursor increment advances from command index2 to3; because the per-event command limit is three, the dispatcher invokes ScriptFuncEnd through its normal command-limit path. The body is therefore wait30 → numeric EventText tuple → set group0 bit6 → implicit end at the vector limit.

Paired handlers: waitScript ARMv7/ARMv6 `0x6DA08/0x6F204`; messageScript `0x6F6E0/0x70F0C`; flagScript `0x701FC/0x71A34`; ScriptFunc / command-limit / ScriptFuncEnd ARMv7 `0x73840` / `0x73BC4–0x73BD8` / `0x70D00`, ARMv6 `0x75088` / `0x75408–0x7541C` / `0x7252C`.

**Confirmed:** all three records are accounted for; exact directory hash matches. This selector4/state1 body submits `EventText(1,44,2,17)`, sets group0 bit6 and ends at the native three-command vector limit after30 wait-update passes. **Open:** runtime state1 caller gates, whether the EventText becomes visible, localized text and symbolic meaning/persistence expectations of group0 bit6.

## 14. Event7 — 65-command selector5 / SetBaseUser owner-change graph

Event7 is the type4 descriptor at section offset `0x1DDF` / file offset `0x81AA`, raw +18..+20=`05 04 00`. Section6 proves the selector5 caller: `SetBaseUser` passes `EventCheck(4,5,newOwner,0)` only after coordinate/range validation, a valid BASE_DATA row (leading sentinel !=−1), and an actual old-owner/newOwner change. Selector5 reads signed descriptor byte +19 only; value4 is its wildcard and +20 is unused.

### 14.1 Native stream integrity and full wire/native list

The nested stream begins at section offset `0x1DFF` and ends at exclusive section end `0x1FCA`. It contains65 wire records; concatenated marker+payload native strings total394 bytes and SHA-256 to `4c028236e3e00e0784d2beb2d1a5f00c8fb72c29fa70dbe01ddf55888141fb94`, matching the event directory. `Wire` contains marker, signed-length byte and payload; `Native` excludes the signed-length byte.

| Idx | Wire record | Native string | Decode |
|---:|---|---|---|
| 0 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 1 | `25 0D 00 00 40 01 00 00 04 00 00 00 00 00 0A` | `25 00 00 40 01 00 00 04 00 00 00 00 00 0A` | ifScript category0, target64; literal10 <= neutralBaseCount (neutral count >=10). |
| 2 | `29 00` | `29` | Shared cursor advance. |
| 3 | `25 06 01 00 0C 00 00 80` | `25 01 00 0C 00 00 80` | ifScript category1, target12; group0 bit0 expected set. |
| 4 | `25 0D 00 00 06 01 00 03 04 00 00 00 00 00 14` | `25 00 00 06 01 00 03 04 00 00 00 00 00 14` | ifScript category0, target6; literal20 <= baseCount(state2), i.e. count >=20. |
| 5 | `26 02 00 0C` | `26 00 0C` | gotoScript target12. |
| 6 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in: direction1, duration6 ToneFunc calls, RGB black, max alpha128, wait flag1. |
| 7 | `00 06 73 A9 00 0B 01 01` | `00 73 A9 00 0B 01 01` | messageScript → `addEventText(0,115,1,11)`. |
| 8 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out: direction0, duration6, RGB black, max alpha128, wait1. |
| 9 | `04 04 00 00 00 01` | `04 00 00 00 01` | flagScript: set group0 bit0. |
| 10 | `04 04 00 00 03 00` | `04 00 00 03 00` | flagScript: clear group0 bit3. |
| 11 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 12 | `29 00` | `29` | Shared cursor advance. |
| 13 | `25 06 01 00 17 00 06 80` | `25 01 00 17 00 06 80` | ifScript category1, target23; group0 bit6 expected set. |
| 14 | `25 06 01 00 17 00 01 80` | `25 01 00 17 00 01 80` | ifScript category1, target23; group0 bit1 expected set. |
| 15 | `25 0D 00 00 11 01 00 02 04 00 00 00 00 00 14` | `25 00 00 11 01 00 02 04 00 00 00 00 00 14` | ifScript category0, target17; literal20 <= baseCount(state1), i.e. count >=20. |
| 16 | `26 02 00 17` | `26 00 17` | gotoScript target23. |
| 17 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128, wait1. |
| 18 | `00 06 78 A9 00 0F 01 02` | `00 78 A9 00 0F 01 02` | messageScript → `addEventText(0,120,2,15)`. |
| 19 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128, wait1. |
| 20 | `04 04 00 00 01 01` | `04 00 00 01 01` | Set group0 bit1. |
| 21 | `04 04 00 00 04 00` | `04 00 00 04 00` | Clear group0 bit4. |
| 22 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 23 | `29 00` | `29` | Shared cursor advance. |
| 24 | `25 06 01 00 21 00 02 80` | `25 01 00 21 00 02 80` | ifScript category1, target33; group0 bit2 expected set. |
| 25 | `25 0D 00 00 1B 01 00 01 04 00 00 00 00 00 14` | `25 00 00 1B 01 00 01 04 00 00 00 00 00 14` | ifScript category0, target27; literal20 <= baseCount(state0), i.e. count >=20. |
| 26 | `26 02 00 21` | `26 00 21` | gotoScript target33. |
| 27 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128, wait1. |
| 28 | `00 06 69 A9 00 01 01 03` | `00 69 A9 00 01 01 03` | messageScript → `addEventText(0,105,3,1)`. |
| 29 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128, wait1. |
| 30 | `04 04 00 00 02 01` | `04 00 00 02 01` | Set group0 bit2. |
| 31 | `04 04 00 00 05 00` | `04 00 00 05 00` | Clear group0 bit5. |
| 32 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 33 | `29 00` | `29` | Shared cursor advance. |
| 34 | `25 06 01 00 2B 00 03 80` | `25 01 00 2B 00 03 80` | ifScript category1, target43; group0 bit3 expected set. |
| 35 | `25 0D 00 00 25 01 00 03 05 00 00 00 00 00 04` | `25 00 00 25 01 00 03 05 00 00 00 00 00 04` | ifScript category0, target37; literal4 >= baseCount(state2), i.e. count <=4. |
| 36 | `26 02 00 2B` | `26 00 2B` | gotoScript target43. |
| 37 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128, wait1. |
| 38 | `00 06 75 A9 00 0C 01 01` | `00 75 A9 00 0C 01 01` | messageScript → `addEventText(0,117,1,12)`. |
| 39 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128, wait1. |
| 40 | `04 04 00 00 00 00` | `04 00 00 00 00` | Clear group0 bit0. |
| 41 | `04 04 00 00 03 01` | `04 00 00 03 01` | Set group0 bit3. |
| 42 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 43 | `29 00` | `29` | Shared cursor advance. |
| 44 | `25 06 01 00 36 00 06 80` | `25 01 00 36 00 06 80` | ifScript category1, target54; group0 bit6 expected set. |
| 45 | `25 06 01 00 36 00 04 80` | `25 01 00 36 00 04 80` | ifScript category1, target54; group0 bit4 expected set. |
| 46 | `25 0D 00 00 30 01 00 02 05 00 00 00 00 00 04` | `25 00 00 30 01 00 02 05 00 00 00 00 00 04` | ifScript category0, target48; literal4 >= baseCount(state1), i.e. count <=4. |
| 47 | `26 02 00 36` | `26 00 36` | gotoScript target54. |
| 48 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128, wait1. |
| 49 | `00 06 7A A9 00 11 01 02` | `00 7A A9 00 11 01 02` | messageScript → `addEventText(0,122,2,17)`. |
| 50 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128, wait1. |
| 51 | `04 04 00 00 01 00` | `04 00 00 01 00` | Clear group0 bit1. |
| 52 | `04 04 00 00 04 01` | `04 00 00 04 01` | Set group0 bit4. |
| 53 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 54 | `29 00` | `29` | Shared cursor advance. |
| 55 | `25 06 01 00 3F 00 05 80` | `25 01 00 3F 00 05 80` | ifScript category1, target63; group0 bit5 expected set. |
| 56 | `25 0D 00 00 3A 01 00 01 05 00 00 00 00 00 04` | `25 00 00 3A 01 00 01 05 00 00 00 00 00 04` | ifScript category0, target58; literal4 >= baseCount(state0), i.e. count <=4. |
| 57 | `26 02 00 3F` | `26 00 3F` | gotoScript target63. |
| 58 | `16 07 01 06 00 00 00 80 01` | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128, wait1. |
| 59 | `00 06 6B A9 00 02 01 03` | `00 6B A9 00 02 01 03` | messageScript → `addEventText(0,107,3,2)`. |
| 60 | `16 07 00 06 00 00 00 80 01` | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128, wait1. |
| 61 | `04 04 00 00 02 00` | `04 00 00 02 00` | Clear group0 bit2. |
| 62 | `04 04 00 00 05 01` | `04 00 00 05 01` | Set group0 bit5. |
| 63 | `29 00` | `29` | Shared cursor advance; then command64 is dispatched. |
| 64 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd. |

### 14.2 Condition operands and native threshold direction

Category0 resolves A with `GetExpressionVariable(type1,arg)` and compares the second operand B using the native `B op A` order from `docs/MAP_EVENT_NOTES.md` §ConditionCheck:

- Command1: type1/arg0 = neutralBaseCount; operator4 with literal10 means `10 <= neutralBaseCount`. At count>=10, target64 terminates the script before any presentation action.
- Command4: type1/arg3 = `getBaseCount(2)`; operator4/literal20 means count>=20.
- Command15: type1/arg2 = `getBaseCount(1)`; operator4/literal20 means count>=20.
- Command25: type1/arg1 = `getBaseCount(0)`; operator4/literal20 means count>=20.
- Command35: type1/arg3 = `getBaseCount(2)`; operator5/literal4 means `4 >= count`, i.e. count<=4.
- Command46: type1/arg2 = `getBaseCount(1)`; operator5/literal4 means count<=4.
- Command56: type1/arg1 = `getBaseCount(0)`; operator5/literal4 means count<=4.

Category1 guards read the numeric group0 EventFlag bits listed in §14.1 and compare their state with expected-set (high bit1). A set marker skips that action block; a clear marker allows the subsequent base-count predicate to be evaluated.

### 14.3 Complete branch graph and six mutually exclusive action bodies

All26 branch edges are forward; ifScript stores target−1 and the shared cursor increment resumes at the encoded absolute command index; gotoScript uses the same target−1/common-increment rule:

| Source | Branch target | Guard |
|---:|---:|---|
| 1 | 64 | neutralBaseCount>=10 → immediate ScriptFuncEnd |
| 3 | 12 | group0 bit0 already set |
| 4 | 6 | baseCount(state2)>=20 |
| 5 | 12 | state2 high threshold failed |
| 11 | 63 | selected state2 high action ends |
| 13 | 23 | group0 bit6 already set |
| 14 | 23 | group0 bit1 already set |
| 15 | 17 | baseCount(state1)>=20 |
| 16 | 23 | state1 high threshold failed |
| 22 | 63 | selected state1 high action ends |
| 24 | 33 | group0 bit2 already set |
| 25 | 27 | baseCount(state0)>=20 |
| 26 | 33 | state0 high threshold failed |
| 32 | 63 | selected state0 high action ends |
| 34 | 43 | group0 bit3 already set |
| 35 | 37 | baseCount(state2)<=4 |
| 36 | 43 | state2 low threshold failed |
| 42 | 63 | selected state2 low action ends |
| 44 | 54 | group0 bit6 already set |
| 45 | 54 | group0 bit4 already set |
| 46 | 48 | baseCount(state1)<=4 |
| 47 | 54 | state1 low threshold failed |
| 53 | 63 | selected state1 low action ends |
| 55 | 63 | group0 bit5 already set |
| 56 | 58 | baseCount(state0)<=4 |
| 57 | 63 | state0 low threshold failed |

The script's action sequence is state2 high → state1 high → state0 high → state2 low → state1 low → state0 low. Each successful body jumps to shared command63 and then command64; therefore **at most one body is selected per event invocation**. If all high/low conditions fail or their marker bits are already set, execution falls through to command63/64 with no presentation mutation.

| Body | Selected state | Commands | Base-count gate | EventText tuple | Group0 writes |
|---|---:|---:|---|---|---|
| A / high | 2 | 6–11 | count>=20 | `(0,115,1,11)` | set bit0; clear bit3 |
| B / high | 1 | 17–22 | count>=20 | `(0,120,2,15)` | set bit1; clear bit4 |
| C / high | 0 | 27–32 | count>=20 | `(0,105,3,1)` | set bit2; clear bit5 |
| D / low | 2 | 37–42 | count<=4 | `(0,117,1,12)` | clear bit0; set bit3 |
| E / low | 1 | 48–53 | count<=4 | `(0,122,2,17)` | clear bit1; set bit4 |
| F / low | 0 | 58–63 | count<=4 | `(0,107,3,2)` | clear bit2; set bit5 |

The paired marker bits form three literal high/low pairs: `(0,3)`, `(1,4)`, `(2,5)`. All mutations target group0; the special group2-to-SaveData::Skip persistence tail is not taken for these EventFlag calls.

### 14.4 Presentation and execution behavior

Each selected body performs one black tone-in, one numeric EventText submission, one black tone-out and two group0 flag writes. Tone strings use direction1/0, duration6 ToneFunc calls, RGB `(0,0,0)`, maximum alpha128 and wait flag1. Tone-in leaves the black overlay active at maximum alpha; tone-out releases its state22 wait and disables the overlay at completion. These are ToneFunc update calls, not waitScript counts or seconds.

All six EventText records are opcode0/messageScript calls with numeric field tuples in the table; their localized text is unresolved. There are no opcode28 waitScript records, no SE/BGM, flash, effect or map-scroll commands. The only asynchronous presentation is the tone state22 completion; EventText submissions are their own messageScript yields.

### 14.5 Paired ARMv6 / ARMv7 handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ScriptFunc / command dispatch | `0x73840` | `0x75088` |
| ifScript | `0x737AC` | `0x74FF4` |
| gotoScript | `0x6E138` | `0x6F934` |
| ConditionCheck | `0x73408` | `0x74C50` |
| GetExpressionVariable | `0x70240` | `0x71A78` |
| toneScript | `0x6D990` | `0x6F18C` |
| ToneFunc | `0x70960` | `0x72188` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| EventFlag | `0x700C4` | `0x718FC` |
| shared command advance | `0x73BB8` | `0x753FC` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

The category0 B-op-A order, type1 expression variable mapping, category1 EventFlag test, command targets and tone RGB/alpha/wait fields are common native handlers already cross-checked in the two executable slices. The six command strings were independently extracted from the original section and match the event-directory hash.

**Confirmed:** all65 records, 394 native bytes, the directory SHA, 26 forward branch edges, neutral-count short circuit and six exclusive state/count action paths are accounted for. The predicates are neutralBaseCount>=10; high base counts state2/1/0>=20; low counts state2/1/0<=4. Each action updates one paired group0 marker set. The 65-command script is acyclic and has no waitScript, SE/BGM, flash, effect or map-scroll commands.

**Open:** runtime neutral/state base counts, group0 marker entry values, owner-change and SetBaseUser occurrence, exact selected state path, localized EventText text, rendered tone behavior at event time and authored meaning of the marker pairs.
