# map.dat section 3 — Story stage2 structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Bundled `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, 0x3C header.

Story section indices are zero-based in `Game+0xA7E0`; the DAT section count is one-based. Story stage2 therefore selects zero-based section index2, i.e. section3.

Section3 file bounds: `[0x2E75,0x4438)`, size `0x15C3` (5,571 bytes). Section SHA-256: `82a4b59bac23cade9dff269a75a8fed1260c5435b0c3b394d2641c0faac72eaa`.

Current-main parser implementations were inspected and mirrored against the original resource:
- `tools/inspect_map_pack.py`: blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598`: `15,15`.
- Native post-span control location: `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F`: `0x04` (signed +4). Low two bits select mode0; unsigned prefix byte count is4.
- Prefix payload begins at `0x920`. Mode0 groups entries in fours; this section has one group of four entries. Each prefix record advances the cursor by `length+1`.
- Chained signed-BE16 table begins at section offset `0x944`; first signed delta is `+358`, giving the first next cursor `0x0AAC`.
- All 256 chained signed-BE16 reads complete. The last cursor and event-count byte offset are both `0x129B`; event count is6.
- First event descriptor begins at `0x129C`; six descriptors and their nested strings consume through exclusive section end `0x15C3`; trailing bytes:0.

### Prefix entry offsets

| Entry | Group | Section offset | File offset | Length | Next section offset |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | `0x3795` | 0 | `0x0921` |
| 1 | 0 | `0x0921` | `0x3796` | 12 | `0x092E` |
| 2 | 0 | `0x092E` | `0x37A3` | 6 | `0x0935` |
| 3 | 0 | `0x0935` | `0x37AA` | 14 | `0x0944` |

Cursor table start file offset: `0x37B9`. Event-count byte file offset: `0x4110`.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x2E75`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x129C` | `0x4111` | 6 | `00 00 00` | `9f3678c8c587680b791d4305d3f8d31860089736a8589364cf3d0859e1c99e2e` |
| 1 | 1 | `0x12E5` | `0x415A` | 26 | `00 00 00` | `fe6578d71718adb48f9d8ceabd352f140c7b78c70fdcd3db7435e09972c43082` |
| 2 | 4 | `0x1394` | `0x4209` | 24 | `03 01 02` | `1a57a9f57a06d7229121435acd3c208a6450d68bb7ff272b3a9eab15edef1afe` |
| 3 | 4 | `0x142D` | `0x42A2` | 23 | `04 01 00` | `0a70809903a59302acaced1367749112153267f3acae78e3a7c0834560fc80b2` |
| 4 | 4 | `0x14D0` | `0x4345` | 4 | `04 00 00` | `73511b47a16d0e644b727ba698a0b2c92f00e590e0dd82373a94bf38a5d5ceeb` |
| 5 | 4 | `0x1504` | `0x4379` | 23 | `05 04 00` | `eae561e482cb2081bca924e7f6206f1648cbd090e8e3a136bc922fe67149860f` |

Numeric type inventory: event0/type0, event1/type1, and type4 events2–5. Raw +18..+20 values are retained as search leads only; no selector/caller claims are made here.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, version1/13-section pack, section3 bounds/size/hash, 15×15 extents.
- Native post-span control/mode, prefix group width/count and all four prefix entries.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 bytes, native command hashes and exact consumption to section end with zero trailing bytes.

**Open**
- Direct paired-architecture proof that the non-final Story transition advances from `Game+0xA7E0=1` to2 before `GameStart(false)` selects section3.
- EventDataInit immediate/deferred startup scheduling and the stage2 RunStartScript release path.
- Native caller routes and selector readers for type4 events2–5. Event2's `03 01 02` remains opaque until the matching selector branch and call arguments are independently identified.
- Command-level control flow, runtime predicates, state mutations, message/resource names and player-facing meaning for all six bodies.

## Next bounded native action

Trace the Story stage2 progression caller and startup pair first. Then match type4 events2–5 against paired ARMv6/ARMv7 EventCheck callers and selector-specific readers, preserving exact PCs, argument tuples and caller-side gates. Do not assign routes from event index or raw descriptor bytes alone. Decode nested bodies only after the caller/startup routes are proven.

## 4. Story stage1 → stage2 section selection and startup queue

### 4.1 Non-final Result transition selects section3

The selector-0 Story route is shared with the previously traced section2 transition. When the current Story index is1 and Result's embedded fade-out has completed, `Game::updateResult()` takes the non-final path (the final-stage test is index9):

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Result-complete byte read (`Game+0x3165` alias) | `0x386C0` | `0x39870` |
| increment `Game+0xA7E0` (1 → 2) and clear `Game+0xA84C` | `0x38744–0x38750` | `0x398F0–0x39900` |
| call `GameStart(false)` | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `initState()` | `0x37F28` | `0x3907C` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

`Game::LoadMapData` copies the incremented Game+0xA7E0 value into temporary `MapData+0x04`. `MapData::Initialize()` clears resource selector `MapData+0x00` to0; no intervening write changes it. `MapData::readPackData(0)` therefore chooses `map.dat`, and section index2 (zero-based) selects the third indexed section, whose file range is `[0x2E75,0x4438)`. This is the section3 payload identified in §1–3.

This proves section3 is the fresh stage2 resource after the non-final stage1 Result transition. It does not infer a live UI observation; the route follows the paired instructions and the supplied indexed-file header.

### 4.2 Section3 type0/type1 descriptor appearance and EventDataInit order

The original 30-byte descriptors at section offsets `0x129C` and `0x12E5` were inspected directly in `map.dat`. Both have `descriptor[+6]=0` and `descriptor[+7]=0`:

| Event | Type | Descriptor offset | +6 | +7 | Nested commands |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x129C` | `0` | `0` | `6` |
| 1 | 1 | `0x12E5` | `0` | `0` | `26` |

`Script::IsEventAppear()` (ARMv7 `0x73C90`, ARMv6 `0x754D4`) reads descriptor byte +6 and returns success immediately when it is zero; on this path it does not enter `ConditionCheck`. Byte +7 is present and zero in these records, but is not consulted by the zero-appearance-byte fast path.

`Script::LoadMapEvent()` prepares a fresh event controller by calling `ScriptStackClear`, setting Script+0x11C=-1, calling `ScriptInit`, and then iterating the six descriptors in index order. Paired entry/call points:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::LoadMapEvent()` entry | `0x74010` | `0x75854` |
| ScriptStackClear call | `0x741D0` | `0x75A14` |
| ScriptInit call | `0x741E4` | `0x75A28` |
| `EventDataInit(index)` loop call | `0x74324` | `0x75B68` |
| `EventDataInit()` entry | `0x73EC4` | `0x75708` |
| `IsEventAppear()` entry | `0x73C90` | `0x754D4` |
| type1 pending-index store to Script+0x118 | `0x73F44` | `0x75788` |

Native type dispatch for these two records:
- Event0/type0 passes the immediate-success appearance gate and `EventDataInit` calls `ReserveScript(0)` during the descriptor loop. It is the first active/reserved event for the new section.
- Event1/type1 also passes the appearance gate, but `EventDataInit` stores index1 in the single deferred slot Script+0x118; it does not call `ReserveScript(1)` in this loop.

Because event0's immediate reservation occurs before event1's deferred store, event0 occupies the Script active/queue order before event1. `ReserveScript` does not execute the command body inline within EventDataInit.

### 4.3 Stage2 process path releases the deferred type1 entry

For Story selector0, the new section starts through the same stage introduction sequence established in the paired startup census: process0 Introduction → process2 FadeIn → process4 MapView → process3 stage YAS. `GameScene` performs EventCtrl/`isRun` before dispatching the current process handler. The stage-YAS completion routine then:

- updates the YAS completion path and closes/disposes the animation;
- sets Game process1;
- because Game+0xA7E4 is selector0 (not selector5), calls `RunStartScript()`.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateStageAnimation()` entry | `0x170C0` | `0x17C68` |
| completion branch / disposal | `0x17128–0x17154` | `0x17CD0–0x17CFC` |
| set process1 | `0x17160` | `0x17D08` |
| selector check (`Game+0xA7E4 != 5`) | `0x1716C` | `0x17D14` |
| `RunStartScript()` call | `0x17178` | `0x17D20` |
| `RunStartScript()` entry | `0x70CD0` | `0x724FC` |

`RunStartScript()` sees pending index1 at Script+0x118, calls `ReserveScript(1)`, then clears +0x118 to -1 and writes byte Script+0xB48=1. It does not dispatch the nested command list inline. Since event0 was reserved during EventDataInit, event1 is transferred behind event0 in the 16-slot Script queue.

The RunStartScript call occurs inside process3 after that GameScene invocation's EventCtrl/`isRun` check. Therefore the newly reserved event1's earliest ordinary EventCtrl dispatch is the next eligible GameScene update. If event0 remains active at that time, event1 stays behind it until ScriptFuncEnd queue promotion. The `isRun` gate prevents process1 from advancing through the stage continuation while Script work remains active.

**Confirmed:** section3 is selected by the stage1→stage2 non-final Result transition (`Game+0xA7E0:1→2`) in both ARMv6 and ARMv7. Section3 event0/type0 immediately reserves index0; event1/type1 (+6=0) stores index1 in +0x118; stage2 YAS completion transfers index1 through RunStartScript and ReserveScript behind event0.

**Open:** live values of the Result completion flag, current Game+0xA7E0 and selector during an actual play session; runtime drain timing; command-level bodies and caller routes for section3's six records.
