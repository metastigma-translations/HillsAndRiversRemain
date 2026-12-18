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
