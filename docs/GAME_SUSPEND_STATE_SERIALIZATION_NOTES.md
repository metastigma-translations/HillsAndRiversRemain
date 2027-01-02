# Suspend-save serialization of STATE_DATA and Hold timers

This note answers whether an active Hold effect survives the game's suspend-save / suspend-load path. The result is confirmed in both ARMv7 and ARMv6 slices.

## Result

**Yes.** The active Hold timer is serialized and restored as part of each faction's full `STATE_DATA` record.

The Hold value is `STATE_DATA +0x3C[4]`. The entire ten-element integer array beginning at `STATE_DATA +0x3C` is written into the suspend payload and copied back during suspend load. There is no special-case reset of this array in the restoration path. Therefore an in-progress Hold effect resumes with its saved remaining counter, rather than restarting at 450/600/750 or being cleared.

## Save path

`Scene::Game::suspendSave(bool)` walks the four `STATE_DATA` records beginning at `Game +0x5450`. The current-record pointer advances by 172 bytes (`0xAC`) per iteration, covering all four records.

### Exact packed record layout — corrected after paired ARMv6/ARMv7 recheck

**Correction to the earlier description:** the five-scalar-field summary was incomplete. It omitted the leading `STATE_DATA +0x00` word and the additional scalar at `+0x24`. The current ARMv6 and ARMv7 disassemblies both confirm the same 40-word record below.

The in-memory `STATE_DATA` record has a stride of `0xAC` (172 bytes), but the suspend payload does **not** copy that whole object. For each state, it appends exactly 40 signed 32-bit words (160 bytes) in this order:

| Packed word indices | Source in STATE_DATA | Count | Packed byte range |
|---:|---|---:|---:|
| 0 | `+0x00` | 1 | `0x000–0x003` |
| 1 | `+0x04` | 1 | `0x004–0x007` |
| 2 | `+0x08` | 1 | `0x008–0x00B` |
| 3 | `+0x0C` | 1 | `0x00C–0x00F` |
| 4 | `+0x10` | 1 | `0x010–0x013` |
| 5 | `+0x14` | 1 | `0x014–0x017` |
| 6 | `+0x24` | 1 | `0x018–0x01B` |
| 7–11 | `+0x28[0..4]` | 5 | `0x01C–0x02F` |
| 12–21 | `+0x3C[0..9]` | 10 | `0x030–0x057` |
| 22–29 | `+0x64[0..7]` | 8 | `0x058–0x077` |
| 30–39 | `+0x84[0..9]` | 10 | `0x078–0x09F` |

Thus `STATE_DATA +0x00` (teamIndex) is the first serialized word, `+0x24` is the seventh, and Field-HQ duration `+0x3C[8]` is packed word 20. The full `+0x3C[0..9]` array is copied, not just Hold or Field-HQ elements.

The memory bytes `+0x18..+0x23` (three words) are **not** serialized in this record. They are skipped between the saved `+0x14` and `+0x24` fields. Do not model the 40-word payload as a byte-for-byte `0xAC)-byte STATE_DATA copy, and do not insert placeholder words for this gap.

The four source records start at Game `+0x5450`, then advance by `0xAC`: `+0x5450`, `+0x54FC`, `+0x55A8`, `+0x5654`; the end pointer is `+0x5700`. The packed STATE_DATA contribution is therefore 4 × 40 = 160 words (640 bytes), interleaved in the larger suspend vector with other Game data.

#### Save-path instruction evidence

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendSave()` entry | `0x2BBAC` | `0x2CAEC` |
| First `+0x00` `push_back` | `0x2C1C4–0x2C1CC` | `0x2D104–0x2D10C` |
| Scalar `+0x04,+0x08,+0x0C,+0x10,+0x14,+0x24` pushes | `0x2C0D0–0x2C138` | `0x2D014–0x2D078` |
| Copy `+0x28[5]` | `0x2C148` | `0x2D08C` |
| Copy `+0x3C[10]` | `0x2C160` | `0x2D0A0` |
| Copy `+0x64[8]` | `0x2C174` | `0x2D0B4` |
| Copy `+0x84[10]` | `0x2C188` | `0x2D0C8` |
| Advance source record by `0xAC` | `0x2C190` | `0x2D0D0` |

#### Load-path instruction evidence

The loader consumes the same packed order and restores each word/array to its original native field offset. This confirms that the words are not merely present in the save vector; all listed words are restored to the matching STATE_DATA fields.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendLoad()` entry | `0x389E8` | `0x39BB8` |
| Load packed word 0 into `+0x00` | `0x38D78–0x38D80` | `0x39F4C–0x39F50` |
| Restore scalar words to `+0x04..+0x24` | `0x38D84–0x38DB8` | `0x39F54–0x39F88` |
| Restore `+0x28[5]` | `0x38DD0–0x38DE0` | `0x39F9C–0x39FC0` |
| Restore `+0x3C[10]` | `0x38E08–0x38E1C` | `0x39FD0–0x39FEC` |
| Restore `+0x64[8]` | `0x38E4C–0x38E60` | `0x3A00C–0x3A030` |
| Restore `+0x84[10]` | `0x38E90–0x38EA4` | `0x3A060–0x3A074` |
| Advance destination record by `0xAC` | `0x38EB8` | `0x3A088` |

The loop compares the current record pointer with the end of four records in both slices. ARMv6 and ARMv7 therefore agree on field order, array lengths, packed size and destination stride.

The Hold counter is element 4 of the ten-int array at +0x3C, so it is included in the serialized sequence. This is a whole-array copy, not a reconstruction from item inventory or a derived duration. The same applies to the Field-HQ duration at +0x3C[8] and every other array element.

**StateDataRuntime relevance:** all four currently projected fields (+0x00, +0x04, +0x10 and +0x3C[8]) are present in the packed record. The additional scalar +0x24 and all non-projected words/arrays must also be retained verbatim by a lossless adapter. The three unsaved words at +0x18..+0x20 must remain outside that packed adapter rather than being fabricated.

## Load path

`Scene::Game::suspendLoad()` rebuilds the four `STATE_DATA` records after the game state is initialized. It reads the saved ten-int block and copies it into the target record at +0x3C. The target record pointer advances by the same 172-byte stride, and the loop ends at `Game +0x5700` (the address immediately after the four-record state array).

| ARM slice | Function / key instruction |
|---|---:|
| ARMv7 | `suspendLoad()` entry `0x389E8`; destination `STATE_DATA +0x3C` at `0x38E00–0x38E1C`; record stride `0xAC` at `0x38EB8` |
| ARMv6 | `suspendLoad()` entry `0x39BB8`; destination `STATE_DATA +0x3C` at `0x39FD0–0x39FEC`; matching loop is in the same four-record restore block |

Consequently, the exact remaining Hold count is restored before normal gameplay updates resume. As established in `docs/GAME_HOLD_ITEM_LIFECYCLE_NOTES.md`, the counter only ticks on eligible process-9 update passes; time while the game is suspended does not consume those update passes.

## Important distinction: compact StorySlot snapshot

`Scene::Game::createSaveData()` / `loadSaveData()` are separate compact StorySlot helpers. Their 72-byte copy concerns a selected faction's smaller subset of state fields; it is not the full suspend payload described above. Do not use the compact helper's omission of the `+0x3C` timer array to conclude that suspend-save drops Hold. The full `suspendSave()` / `suspendLoad()` path demonstrably includes and restores it.

## Scope

This proves persistence through the native suspend-save / resume mechanism. It does not by itself establish behavior of any external/manual save format not routed through these functions, nor does it test a live device session. The matching serialization and restoration control flow is statically confirmed in both executable slices.

## In-progress Sally/manual send normalization

The same `suspendSave()` function also handles an uncommitted manual Sally preparation, but it does not persist it as an active mode. This is an explicit normalization of the **temporary save snapshot** after BASE_DATA and ARMY_DATA have been copied:

1. If `Game +0xA698 == 0`, this branch is skipped.
2. In the saved Game scalar block, the selected source index at `Game +0xA620` is replaced with -1.
3. In the saved copy of the selected BASE_DATA row, soldier count at `+0x08` is replaced with that active faction's dispatch-pool value at `+0x8C`.
4. The saved pending-send gauge at `BASE_DATA +0xA0 + 4*activeState` is set to 0.
5. In the saved copy of `ARMY_DATA[Game +0xABB8]`, owner `+0x00` and source snapshot `+0x04` are set to -1.

ARMv7 sequence: `0x2BC94–0x2BD64`. ARMv6 matching sequence: `0x2CBD4–0x2CCA4`. These stores target the stack-backed snapshot copies, not the live Game/BASE_DATA/ARMY_DATA objects. This makes an uncommitted send resume as cancelled/rolled back in the loaded snapshot: it does not resume as an active Sally selection. A committed send is different: after `troop()` calls `SetArmyMove()`, the army row is an ordinary moving army and goes through the normal array serialization.

The preceding Teleporter handling is also distinct: if `Game +0xABBC != -1`, `suspendSave()` marks the saved handoff field -1 and calls `teleportArmyArrival()` on the live game before copying the arrays. That resolves the temporary Teleporter army before the snapshot is formed; it is not the Sally normalization path.


## Adapter contract — lossless raw packed record

The appropriate portable representation is a fixed `std::array<int32_t,40>` for each state record. Expose field-offset-to-packed-word mapping for the serialized ranges only. In particular:
- teamIndex `+0x00` → packed word 0;
- main-head `+0x04` → word 1;
- Field-HQ target `+0x10` → word 4;
- `+0x24` (currently outside StateDataRuntime) → word 6;
- Hold `+0x3C[4]` → word 16;
- Field-HQ timer `+0x3C[8]` → word 20.

A restored record must be retained in full, even though StateDataRuntime exposes only four fields. On export, overlay those four live projected values onto the retained 40-word copy; all other 36 words remain bit-for-bit unchanged. A runtime created from MapState without a restored suspend record cannot synthesize a complete 40-word record and must report that no lossless packed snapshot is available.

## Portable adapter now implemented

Added `core/game/state_data_suspend_record.hpp` as a fixed 40-word record with the exact native-offset mapping. `StateDataRuntime::restoreSuspendRecordFromWords` accepts exactly 40 int32 words, retains the complete record, and seeds +0x00/+0x04/+0x10/+0x3C[8]. `exportSuspendRecord` copies the retained snapshot and overlays only those four current projected values. A MapState-only runtime reports `suspend_record_unavailable`; it does not invent the remaining 36 words. See the implementation checkpoint in `docs/HANDOFF.md` and tests in `test_map_route_runtime.cpp`.


## Portable adapter CI verification — 2026-12-10

CI #1401 passed both Python and native jobs for main SHA `4ef752c521df7d8a34531eb839090e3c00e79b19`. Native output: 84 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups. This includes the four new packed-record mapping, opaque-word preservation, no-fabrication and invalid-input tests. Run #1400 was a test-source syntax failure caused by the adjacent ArmyArrival test's missing opening brace; that brace was restored in 4ef752c and no adapter/runtime code change was necessary.


## Outer suspend cursor boundary — paired architecture confirmation

The 40-word-per-state rows are not preceded by a count or per-state length marker in the inspected loops. They are an inline segment of the larger suspend vector.

**Save side:** the current output vector is already being appended to through a `std::vector<int>` back-insert iterator when the four-state loop begins. The source-record pointer is initialized to `Game +0x5450`; after each record, the source pointer advances by `0xAC`. The loop terminates at `Game +0x5700`, then falls through to the next suspend payload section:
- ARMv7: state-loop setup `0x2C094–0x2C0A8`, next-record stride `0x2C190`, four-record exit `0x2C1A4–0x2C1D4`;
- ARMv6: setup `0x2CFD4–0x2CFE8`, stride `0x2D0D0`, four-record exit `0x2D0D8–0x2D114`.

**Load side:** the current payload read cursor enters the state loop in `r1`; it is not reconstructed from a global constant offset. Each iteration consumes the exact 40-word field sequence and advances the destination STATE_DATA pointer by `0xAC`. After four destination records, the loop falls through to the next payload group:
- ARMv7: loop entry/compare `0x38D64–0x38D70`, next-record stride `0x38EB8`, four-record exit `0x38ECC`;
- ARMv6: loop entry/compare `0x39F34–0x39F40`, next-record stride `0x3A088`, four-record exit `0x3A09C`.

No absolute word index for this segment is encoded at the STATE_DATA loop itself; its start is the caller's current vector cursor after earlier suspend fields. Its exact relative extent is 4 × 40 = 160 contiguous int32 words. Therefore a safe block API accepts the caller's current cursor pointer and requires a word count of exactly 160. It must not expose or assume a fixed offset into the entire suspend vector.


## Four-state cursor-relative block adapter

The portable `StateDataRuntime` now also exposes `restoreSuspendBlockFromWords` and `exportSuspendBlockToWords`. Both accept the caller's current suspend-vector cursor and require exactly 160 consecutive int32 words. Restore stages a copy of the complete runtime and commits only after all four 40-word records decode. Export stages the complete 160-word result and writes to the caller only when all four retained snapshots exist and every projected overlay succeeds. These methods do not know or invent an absolute offset in the outer suspend vector.


## Four-state block adapter CI verification — 2026-12-10

CI #1404 passed both Python and native jobs for main SHA `f0136d248a3882afae28635f91c63e2d56da9a30`. Native output: 86 MapRouteRuntime groups, 7 BaseRuntimeState groups and 5 StateBaseTypeCounters groups. This includes the cursor-relative four-state restore/export tests; the block helper requires exactly 160 words and stages both directions atomically.


## suspendLoad initialization precedence — ARMv6/ARMv7 confirmed

The four packed STATE_DATA records are restored **after** the map initialization pass in both architectures. The suspendLoad caller explicitly passes `true` to `GameStart(bool)`; GameStart calls `initState()`, then `LoadMapData(true)`, and only after returning does suspendLoad reach the 4 × 40-word STATE_DATA restore loop.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| suspendLoad calls `GameStart(true)` | `0x38AE0` (sets r1=1 at `0x38ADC`) | `0x39CB0` (sets r1=1 at `0x39CAC`) |
| GameStart entry | `0x37F10` | `0x39064` |
| GameStart calls `initState()` | `0x37F28` | `0x3907C` |
| GameStart calls `LoadMapData(true)` | `0x37F34` (r1=1 at `0x37F30`) | `0x39088` (r1=1 at `0x39084`) |
| suspendLoad enters packed STATE_DATA loop | `0x38D64` | `0x39F34` |

Consequently, the map initialization values are only the initial state. The saved packed record is restored later and overwrites all serialized fields, including:
- +0x00 teamIndex, even if the MapState SetRegulation override did not seed it;
- +0x04 main-head base index;
- +0x10 Field-HQ target;
- +0x3C[8] Field-HQ duration.

The two fields that MapState did not seed (+0x10 and +0x3C[8]) therefore become known from the saved suspend record. Saved values also replace MapState-derived +0x00/+0x04 values. The portable precedence is: construct StateDataRuntime from MapState first, then call `restoreSuspendBlockFromWords` at the current suspend cursor. A regression test covers all four states and verifies the restored values supersede map seeds while the complete 160-word snapshot remains bit-exact.

## Outer Game scalar prefix — `Game +0xA7E0` at suspend-vector element 2

**Status: Confirmed in both ARMv6 and ARMv7.** The third integer appended by `Scene::Game::suspendSave(bool)` is a direct reference to `Game +0xA7E0`. `suspendLoad()` reads the third 32-bit word of the NSData byte buffer (byte offset `+0x08`) and stores it directly back to the same Game field. No arithmetic or mode-dependent conversion occurs.

### Save order and exact source

`suspendSave()` constructs a local `std::vector<int>` at `sp + 19712 + 156` and reserves capacity before appending the prefix. The first three `push_back` operations are:

| Vector element | Byte offset in payload | Value/source | ARMv7 push call | ARMv6 push call |
|---:|---:|---|---:|---:|
| 0 | `+0x00` | literal `1`, staged at local `sp+19712+204` | `0x2BDB0` | `0x2CCF0` |
| 1 | `+0x04` | literal `0`, staged at local `sp+19712+200` | `0x2BDD0` | `0x2CD10` |
| 2 | `+0x08` | direct pointer to `Game +0xA7E0` | `0x2BDE8` | `0x2CD28` |

The local scalar stores are explicit:

- ARMv7: `mov r1,#1` / store local word at `0x2BDA8`; `mov r9,#0` / store local word at `0x2BDC8`.
- ARMv6: `mov r1,#1` / store local word at `0x2CCE4`; `mov r9,#0` / store local word at `0x2CD04`.

For element 2, both slices build the source address as `Game + 0xA700 + 0xE0` immediately before `push_back`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Load Game pointer | `0x2BDD4` | `0x2CD14` |
| Add `0xA700` | `0x2BDE0` | `0x2CD20` |
| Add `0xE0` → `Game +0xA7E0` | `0x2BDE4` | `0x2CD24` |
| `push_back(Game +0xA7E0)` | `0x2BDE8` | `0x2CD28` |

The third pushed integer is therefore written to the suspend vector at word index 2, which becomes NSData byte offset `2 * sizeof(int32) = 0x08`. This is a direct source expression, not a value inferred from the later load.

### Load and restore order

`suspendLoad()` obtains `NSData.bytes`, reads the word at byte offset `+0x08`, and writes it to `Game +0xA7E0` without modification:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendLoad()` entry | `0x389E8` | `0x39BB8` |
| Read payload word at `bytes +0x08` | `0x38AA8` | `0x39C78` |
| Store to `Game +0xA7E0` | `0x38AB4` | `0x39C84` |
| Set `GameStart(true)` argument | `0x38ADC` | `0x39CAC` |
| Call `GameStart(true)` | `0x38AE0` | `0x39CB0` |

The restore precedes `GameStart(true)`. Consequently the map initialization pass uses the restored cursor when `LoadMapData(true)` runs. This is the outer suspend path and is distinct from compact StorySlot persistence: StorySlot saves `currentStage + 1` before Result advances the live cursor, whereas the outer suspend vector saves the current `Game +0xA7E0` exactly.

**Confirmed boundary:** this closes only the source and restore for outer suspend element 2 / byte offset `+0x08`. It does not assign meanings to the two preceding prefix words or following scalar words beyond the exact evidence recorded in their respective push sites. Continue their mapping from the subsequent `push_back` sequence rather than assuming a packed C++ struct.

## Adjacent outer Game scalar block — vector elements 3–10

**Status: source and restore mapping confirmed in ARMv6 and ARMv7.** This section continues immediately after the first three prefix words documented above. Vector element 2 is `Game +0xA7E0`; the following eight `push_back` calls preserve the ordered source/destination mapping below.

| Vector element | NSData byte offset | Game field / source | ARMv7 `push_back` | ARMv6 `push_back` |
|---:|---:|---|---:|---:|
| 3 | `+0x0C` | `Game +0xA844` — process selector | `0x2BE00` | `0x2CD40` |
| 4 | `+0x10` | `Game +0xA7EC` — entered-state mask | `0x2BE18` | `0x2CD58` |
| 5 | `+0x14` | `Game +0xA7F0` — Free Map difficulty index | `0x2BE30` | `0x2CD70` |
| 6 | `+0x18` | `Game +0xA7F4` — raw field; semantic name not established | `0x2BE48` | `0x2CD88` |
| 7 | `+0x1C` | `Game +0xA7E8` — active STATE_DATA index | `0x2BE60` | `0x2CDA0` |
| 8 | `+0x20` | `Game +0xA7F8` — logical/displayed turn count | `0x2BE78` | `0x2CDB8` |
| 9 | `+0x24` | `Game +0xA7FC` — raw field; semantic name not established | `0x2BE90` | `0x2CDD0` |
| 10 | `+0x28` | `Game +0xA850` — entered-state/logical-turn gate | `0x2BEA8` | `0x2CDE8` |

The source addresses are direct member-address materializations, not temporary values whose meanings are inferred from adjacency. In both slices the source list after the initial `A7E0` word is ordered exactly as shown. Existing technical notes independently establish the known meanings of `A844`, `A7EC`, `A7F0`, `A7E8`, `A7F8`, and `A850`; `A7F4` and `A7FC` deliberately remain raw.

### Restore order and initialization boundary

`suspendLoad()` does not restore all these fields in one block. It restores `Game +0xA844` and clears `Game +0xA84C` **before** calling `GameStart(true)`. After that call returns it restores vector elements 4–10 in sequence:

| Vector element | NSData source read | Game destination store | ARMv6 source/store |
|---:|---:|---:|---:|
| 3 (`A844`) | `bytes +0x0C`, `0x38ABC` | `Game +0xA844`, `0x38ACC` | `0x39C90` / `0x39C9C` |
| 4 (`A7EC`) | `bytes +0x10`, `0x38AF0` | `Game +0xA7EC`, `0x38AF8` | `0x39CC0` / `0x39CC8` |
| 5 (`A7F0`) | `bytes +0x14`, `0x38B04` | `Game +0xA7F0`, `0x38B08` | `0x39CD4` / `0x39CD8` |
| 6 (`A7F4`) | `bytes +0x18`, `0x38B14` | `Game +0xA7F4`, `0x38B18` | `0x39CE4` / `0x39CE8` |
| 7 (`A7E8`) | `bytes +0x1C`, `0x38B1C` | `Game +0xA7E8`, `0x38B28` | `0x39CEC` / `0x39CF8` |
| 8 (`A7F8`) | `bytes +0x20`, `0x38B2C` | `Game +0xA7F8`, `0x38B30` | `0x39CFC` / `0x39D00` |
| 9 (`A7FC`) | `bytes +0x24`, `0x38B34` | `Game +0xA7FC`, `0x38B3C` | `0x39D04` / `0x39D0C` |
| 10 (`A850`) | `bytes +0x28`, `0x38B40` | `Game +0xA850`, `0x38B48` | `0x39D10` / `0x39D18` |

The earlier cursor word `Game +0xA7E0` is restored from `bytes +0x08` before this block and before `GameStart(true)`. The process selector `A844` is also restored before `GameStart(true)`. The entered-state mask, difficulty, raw `A7F4`, active-state index, turn count, raw `A7FC`, and `A850` gate are restored only after GameStart has completed. This order is part of the native resume behavior; do not reorder the fields into a synthetic all-at-once Game struct restore.

**Post-restore override:** the saved fields in this table are not guaranteed to survive every saved-process branch. After the full vector restore, processes 0, 2–4, and one conditional process-1 fallback call `GameStart(false)`, which rewrites elements 6, 8–10, 14, 16–17, and 19–28 through the direct reset block. Exact ARMv6/ARMv7 destinations, values and branch gates are in `GAME_TURN_STATE_NOTES.md`, section 12. Process 18 does not take this false-reset call.

The `GameStart(false)` callees also overwrite saved timer state: `initState()` clears byte `Game +0xA828` except for selectors 1 and 5, and `LoadMapData(true)` zero-fills all four STATE_DATA `+0x3C..+0x63` arrays plus every BASE_DATA Shield duration `+0x30`, then copies the complete arrays back to Game. See `GAME_TURN_STATE_NOTES.md`, section 13. The first `GameStart(true)` runs before this vector restore, so its same defaults are later replaced by the saved arrays.

`Game +0xA7E4` is not present in this saved scalar sequence. `startResumeGame(int)` supplies that mode/resource selector as its argument and establishes it before entering `suspendLoad()`. Do not add a serialized `A7E4` word to this payload.

The process-1 stage fallback is the one documented in `GAME_TURN_STATE_NOTES.md`, section 11; when it does not run, no second `GameStart(false)` reset is performed by that branch. For that pass-through, `RunStartScript()` only reserves/clears the pending Script start ID and sets Script's start byte; paired call/field addresses and the direct no-timer-store classification are in section 14 of `GAME_TURN_STATE_NOTES.md`.

### Confirmed names versus raw fields

- `A844` is the process selector used by `GameScene` dispatch.
- `A7EC` is the entered-state mask; the portable logical-turn coordinator already retains this as an optional Game field.
- `A7F0` is the Free Map difficulty index 0–4.
- `A7E8` is the active STATE_DATA/faction index.
- `A7F8` is the displayed/logical turn counter, incremented by `turnEnd()`.
- `A850` gates the entered-state portion of `turnEnd()` and is also compared against `A7E8` in the Tutorial fade-out path.
- `A7F4` and `A7FC` are serialized and restored as raw 32-bit words. Their source-level meanings are still Open; no names are inferred from neighboring fields.

### Next bounded task — continue after vector element 10

Continue at the next `push_back` after `Game +0xA850` and map the subsequent manager-derived / conditionally normalized suspend values to their matching restore destinations. Start with the Manager `+0x3C` value and the branch derived from `Game +0xA87C`; then follow the next `Game +0xA884`, `+0xA800`, `+0xA804`, and the two `Game +0xA808` result counters only as far as their exact push/load pairing allows. Keep optional/normalized bytes distinct from raw Game words. Do not repeat vector elements 0–10.

## Outer Game scalar words 11–17 — exact suspend-save source and restore mapping

**Status: Confirmed in both ARMv6 and ARMv7.** This section continues immediately after element 10 (`Game +0xA850`). The seven following vector entries are not a homogeneous Game-field block: element 11 is sourced from the Manager singleton, element 12 is a normalized projection of Game `+0xA87C`, and elements 13–17 are Game-owned fields/array words.

### Save order

| Vector element | Payload byte offset | Value/source | ARMv7 source / push | ARMv6 source / push |
|---:|---:|---|---|---|
| 11 | `+0x2C` | `Manager::instance()->+0x3C` (raw Manager-owned BGM selector) | `Manager::instance()` `0x2BEAC`; load `[Manager,#0x3C]` `0x2BEB0`; push `0x2BECC` | `Manager::instance()` `0x2CDEC`; load `[Manager,#0x3C]` `0x2CDF0`; push `0x2CE0C` |
| 12 | `+0x30` | `(Game +0xA87C == 4 || Game +0xA87C == 5) ? 4 : 0` | compare/normalize `0x2BEEC–0x2BF04`; push `0x2BF0C` | compare/normalize `0x2CE30–0x2CE40`; push `0x2CE4C` |
| 13 | `+0x34` | raw `Game +0xA884` | address `0x2BF1C–0x2BF20`; push `0x2BF24` | address `0x2CE5C–0x2CE60`; push `0x2CE64` |
| 14 | `+0x38` | raw `Game +0xA800` | address materialization `0x2BF2C–0x2BF34`; push `0x2BF38` | address materialization `0x2CE6C–0x2CE74`; push `0x2CE78` |
| 15 | `+0x3C` | zero-extended byte read from `Game +0xA804` | `LDRB` `0x2BF4C`, local staging `0x2BF5C`; push `0x2BF60` | `LDRB` `0x2CE90`, local staging `0x2CE9C`; push `0x2CEA0` |
| 16 | `+0x40` | `Game +0xA808[0]` | `boost::array<int,2>::operator[](0)` `0x2BF7C`; push `0x2BF8C` | operator[](0) `0x2CEBC`; push `0x2CECC` |
| 17 | `+0x44` | `Game +0xA808[1]` | operator[](1) `0x2BF98`; push `0x2BFA8` | operator[](1) `0x2CED8`; push `0x2CEE8` |

Element 12 deliberately does **not** serialize the raw `+0xA87C` word. Both slices subtract 4, compare with 1 using unsigned conditions, and write 4 for exactly raw values 4 or 5; every other raw value becomes 0. Preserve this `4/0` projection as-is.

Element 15 is initially appended as a zero-extended integer representation of the byte. The restore normalizes it again to a canonical byte boolean; do not model it as an arbitrary 32-bit Game field.

### Restore order and destinations

| Vector element | Payload source | Restore action | ARMv7 | ARMv6 |
|---:|---|---|---:|---:|
| 11 | bytes `+0x2C` | load saved Manager word into a local BGM value; later feed it to `Game::playBgm(int)` | read `0x38B4C`, stage `0x38B54`; BGM argument prepared `0x39674–0x39694`, consumed by `Game::playBgm` at `0x39A7C` | read `0x39D1C`, stage `0x39D24`; BGM argument prepared `0x3A6F0` and consumed by `Game::playBgm` at `0x3AC84` |
| 12 | bytes `+0x30` | raw saved normalized value stored back to `Game +0xA87C` | read `0x38B58`, store `0x38B5C` | read `0x39D28`, store `0x39D2C` |
| 13 | bytes `+0x34` | raw word stored to `Game +0xA884` | read `0x38B60`, store `0x38B6C` | read `0x39D30`, store `0x39D3C` |
| 14 | bytes `+0x38` | raw word stored to `Game +0xA800` | read `0x38B70`, store `0x38B78` | read `0x39D40`, store `0x39D48` |
| 15 | bytes `+0x3C` | nonzero→1, zero→0, then `STRB Game +0xA804` | read `0x38B80`; test/normalize `0x38B88–0x38B8C`; store `0x38B94` | read `0x39D50`; test/normalize `0x39D58–0x39D5C`; store `0x39D64` |
| 16 | bytes `+0x40` | store word to `Game +0xA808[0]` | read `0x38BC0`, store `0x38BC4` | read `0x39D90`, store `0x39D94` |
| 17 | bytes `+0x44` | store word to `Game +0xA808[1]` | read `0x38BE4`, store `0x38BE8` | read `0x39DB4`, store `0x39DB8` |

### Semantic and ordering notes

- Element 11 is **not** restored by writing `Manager +0x3C` directly. `suspendLoad()` retains it locally and passes it as the BGM argument through `Game::playBgm(int)`. In the process-8 resume branch (`Game +0xA844 == 8`), the pending BGM argument is replaced by literal 3 before that call. The other route uses the saved Manager value. The Manager field is therefore a BGM-selection source, not a second Game state word.
- Element 12 is a 4/0 projection of the original `Game +0xA87C`. It is stored back into `+0xA87C` after GameStart; it is not the original raw value when the source was 5 or any value outside 4/5.
- Elements 13 and 14 remain raw in this checkpoint: `Game +0xA884` and `Game +0xA800`. No new semantic names are inferred from their payload position.
- Element 15 canonicalizes `Game +0xA804` as a boolean during restore. Its save source is byte-width (`LDRB`) even though the outer vector stores 32-bit integers.
- Elements 16 and 17 preserve both words of `Game +0xA808` in array order. Their previously established accumulator meaning is recorded in `BATTLE_RESOLUTION_NOTES.md`; this section establishes only the suspend-vector mapping and exact restore.
- The ARMv6 and ARMv7 save order and corresponding restore destinations agree. Continue at element 18; do not redo elements 0–17.


## Outer Game payload elements 18–46 — scalar fields and Game arrays

**Status: Confirmed in both ARMv6 and ARMv7.** These entries follow `Game +0xA808[1]` (element 17) and precede the four packed `STATE_DATA` records (elements 47–206). All payload offsets below are byte offsets in the appended `std::vector<int>` / resulting NSData bytes.

### Save order and source fields

| Vector element(s) | Payload byte offset(s) | Source | ARMv7 save | ARMv6 save |
|---:|---:|---|---:|---:|
| 18 | `+0x48` | raw `Game +0xA624` | `push_back` `0x2BFC0` | `0x2CF00` |
| 19–22 | `+0x4C..+0x58` | `Game +0xA810`, `boost::array<bool,4>` | `ipl::copy` `0x2BFD8` | `0x2CF18` |
| 23–27 | `+0x5C..+0x6C` | `Game +0xA814`, `boost::array<int,5>` | `ipl::copy` `0x2BFF0` | `0x2CF30` |
| 28 | `+0x70` | raw `Game +0xA744` | `push_back` `0x2C008` | `0x2CF48` |
| 29 | `+0x74` | raw `Game +0xA82C` | `push_back` `0x2C020` | `0x2CF60` |
| 30 | `+0x78` | zero-extended byte read from `Game +0xA828` | `LDRB` `0x2C034`, `push_back` `0x2C048` | `LDRB` `0x2CF7C`, `push_back` `0x2CF88` |
| 31 | `+0x7C` | raw `Game +0xA84C` | `push_back` `0x2C060` | `0x2CFA0` |
| 32–36 | `+0x80..+0x90` | `Game +0xA830`, `boost::array<int,5>` | `ipl::copy` `0x2C078` | `0x2CFB8` |
| 37–46 | `+0x94..+0xB8` | `Game +0xA854`, `boost::array<int,10>` | `ipl::copy` `0x2C090` | `0x2CFD0` |

### Restore destinations and conversion rules

| Vector element(s) | Payload source | Restore destination / behavior | ARMv7 restore | ARMv6 restore |
|---:|---|---|---:|---:|
| 18 | `bytes +0x48` | `Game +0xA624` | `0x38C08` | `0x39DD8` |
| 19–22 | `bytes +0x4C..+0x58` | `Game +0xA810[4]`; saved int words are converted to `bool` by `std::__copy<int*,bool*>` | `0x38C28` | `0x39DF8` |
| 23–27 | `bytes +0x5C..+0x6C` | `Game +0xA814[5]` | `0x38C68` | `0x39E38` |
| 28 | `bytes +0x70` | `Game +0xA744` | `0x38C90` | `0x39E60` |
| 29 | `bytes +0x74` | `Game +0xA82C` | `0x38C9C` | `0x39E6C` |
| 30 | `bytes +0x78` | nonzero→1 / zero→0, then `STRB Game +0xA828` | test/byte store `0x38CA8–0x38CB0` | `0x39E78–0x39E80` |
| 31 | `bytes +0x7C` | `Game +0xA84C` | `0x38CC8` | `0x39E98` |
| 32–36 | `bytes +0x80..+0x90` | `Game +0xA830[5]` | `std::__copy` `0x38CE4` | `0x39EB8` |
| 37–46 | `bytes +0x94..+0xB8` | `Game +0xA854[10]` | `std::__copy` `0x38D2C` | `0x39EFC` |

The `A810` block is stored as four 32-bit integers in the outer vector because `std::vector<int>` is the serializer's element type; the native restore copies those words into a bool array, so any nonzero word becomes `true`. `A828` is a distinct byte-width field: save reads it with `LDRB`, appends its zero-extended value, and restore canonicalizes it to 0/1 before `STRB`. Do not widen either destination in the runtime model.

`A624`, `A744`, `A82C`, `A84C`, `A830[5]`, and `A854[10]` are copied/restored without arithmetic in this range. Preserve the raw integer/array values; this note does not assign new source-level semantic names to A624/A828/A84C/A830/A854 merely from their adjacency.

`Game +0xA854[10]` is independently confirmed as the per-Story-stage result-tier history: `toResultScene()` writes `resultTier` to `[Game +0xA7E0]` only when `Game +0xA7E4 == 0` (paired stores V7 `0x34CA4`, V6 `0x35D90`). Game construction zeroes the ten words; the suspend copy therefore preserves prior stage results.

## Outer Game payload elements 47–206 — four packed STATE_DATA records

**Status: Confirmed in both ARMv6 and ARMv7.** Immediately after element 46, the serializer appends the four `STATE_DATA` records beginning at `Game +0x5450`. The first appended word of each record is `STATE_DATA +0x00`; the remainder is emitted by the same per-record loop. Each record contributes 40 signed 32-bit words (160 bytes) and the source pointer advances by the in-memory stride `0xAC`.

| State record | Outer vector elements | Payload byte range | Source record |
|---:|---:|---:|---|
| 0 | 47–86 | `+0xBC..+0x15B` | `Game +0x5450` |
| 1 | 87–126 | `+0x15C..+0x1FB` | `Game +0x54FC` |
| 2 | 127–166 | `+0x1FC..+0x29B` | `Game +0x55A8` |
| 3 | 167–206 | `+0x29C..+0x33B` | `Game +0x5654` |

The exact per-record packed order is already specified in the first section of this note: `+0x00`, `+0x04`, `+0x08`, `+0x0C`, `+0x10`, `+0x14`, `+0x24`, `+0x28[5]`, `+0x3C[10]`, `+0x64[8]`, `+0x84[10]`. The three source words at `+0x18..+0x20` are omitted. For outer-vector indexing, the first packed word (`+0x00`) is emitted at the loop-entry push site before the remaining six scalar/array groups.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| State loop compares current source pointer with end `Game +0x5700` | `0x2C198–0x2C1A4` | `0x2D0D8–0x2D0E4` |
| First packed `STATE_DATA +0x00` word push (per record) | `0x2C1CC` | `0x2D108` |
| Scalar pushes `+0x04,+0x08,+0x0C,+0x10,+0x14,+0x24` | `0x2C0D4–0x2C138` | `0x2D014–0x2D078` |
| Copy `+0x28[5]` | `0x2C14C` | `0x2D08C` |
| Copy `+0x3C[10]` | `0x2C160` | `0x2D0A0` |
| Copy `+0x64[8]` | `0x2C174` | `0x2D0B4` |
| Copy `+0x84[10]` | `0x2C188` | `0x2D0C8` |
| Advance source record by `0xAC` | `0x2C190` | `0x2D0D0` |

`suspendLoad()` restores this same 160-word-per-record block after `GameStart(true)`. The input cursor for record 0 begins at outer payload byte `+0x33C` (vector element 207) and the destination loop begins at `Game +0x5450`:

| Restore operation | ARMv7 | ARMv6 |
|---|---:|---:|
| First record loop / compare against end `Game +0x5700` | `0x38D64–0x38D70` | `0x39F34–0x39F40` |
| Restore `STATE_DATA +0x00` | `0x38D78–0x38D80` | `0x39F48–0x39F50` |
| Restore scalar words `+0x04..+0x24` | `0x38D84–0x38DB8` | `0x39F54–0x39F88` |
| Restore `+0x28[5]` | `0x38DD0–0x38DE0` | `0x39F9C–0x39FC0` |
| Restore `+0x3C[10]` | `0x38E08–0x38E1C` | `0x39FD0–0x39FEC` |
| Restore `+0x64[8]` | `0x38E4C–0x38E60` | `0x3A00C–0x3A030` |
| Restore `+0x84[10]` | `0x38E90–0x38EA4` | `0x3A060–0x3A074` |
| Advance destination record by `0xAC` | `0x38EB8` | `0x3A088` |

Thus outer elements 47–206 are the exact four-StateData block, not a separately framed nested object. Its first payload byte is `+0xBC`, immediately after outer element 46; the following payload element is 207 / byte offset `+0x33C`. This closes the Game scalar/array prefix and packed STATE_DATA portion through element 206.

### Next bounded reverse-engineering task — outer payload element 3707 onward: ARMY_DATA snapshot

Continue immediately after the 100-row BASE_DATA projection. Map all 30 ARMY_DATA records, source fields/order, count/stride, special normalization and the matching `suspendLoad()` restore into `Game +0x9D50`. Do not repeat the preceding BASE_DATA block (elements 207–3706); this is a distinct 30 × 0x38-byte block and must remain separate from the BASE_DATA 0xB4-byte row layout.


## Outer payload elements 207–3706 — 100-row BASE_DATA suspend projection

**Status: Confirmed in both ARMv6 and ARMv7.** After the four STATE_DATA records (element 206), `suspendSave()` serializes 100 BASE_DATA rows into the same outer `std::vector<int>`. The in-memory row stride is `0xB4` bytes (45 words), but the serialized projection is **35 words per row**, not a raw `0xB4`-byte record copy.

### 6.1 Per-row field order

The projection for each BASE_DATA row is exactly:

| Row word range | BASE_DATA source offset | Count | Notes |
|---:|---|---:|---|
| 0 | `+0x00` | 1 | raw word |
| 1 | `+0x04` | 1 | raw word |
| 2–6 | `+0x08[5]` (`+0x08..+0x18`) | 5 | five soldier-count slots |
| 7–11 | `+0x8C[5]` (`+0x8C..+0x9C`) | 5 | five dispatch-pool values |
| 12–16 | `+0xA0[5]` (`+0xA0..+0xB0`) | 5 | five pending-send values; this third five-word array must not be omitted |
| 17–22 | `+0x1C,+0x20,+0x24,+0x28,+0x2C,+0x30` | 6 | six raw scalar words |
| 23–26 | `+0x34[4]` (`+0x34..+0x40`) | 4 | four words |
| 27–30 | `+0x44[4]` (`+0x44..+0x50`) | 4 | four words |
| 31–34 | `+0x54[4]` (`+0x54..+0x60`) | 4 | four directional reservation-mask words |

Total: `2 + 5 + 5 + 5 + 6 + 4 + 4 + 4 = 35` signed 32-bit words (140 bytes) per BASE_DATA record. The original row is 45 words (`0xB4` bytes), so the ten words at `+0x64..+0x88` are **not** included in this outer suspend projection. Do not describe the serialized BASE_DATA payload as 100 complete raw `0xB4` records.

### 6.2 Save-side staging and loop

`suspendSave()` first copies the contiguous live BASE_DATA region `[Game +0x5700, Game +0x9D50)` (100 × `0xB4` = `0x4650` bytes) into a stack staging buffer. That full-sized `memcpy` is an intermediate source snapshot; it is **not** the final byte count or layout of the serialized BASE_DATA portion. The following loop projects 35 selected words from each staged row into the outer vector.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Full BASE_DATA staging copy from `Game +0x5700`, size `0x4650` | `0x2BC54–0x2BC64` | `0x2CB90–0x2CBA4` |
| Set projection loop start/end (`sp+0x140` through `sp+0x140+0x4650`) | `0x2C1D4–0x2C1EC` | `0x2D114–0x2D128` |
| First word `BASE_DATA +0x00` push site (reused for each row) | `0x2C34C` | `0x2D28C` |
| `+0x04` push | `0x2C218` | `0x2D158` |
| `+0x08[5]` copy | `0x2C22C` | `0x2D16C` |
| `+0x8C[5]` copy | `0x2C240` | `0x2D180` |
| `+0xA0[5]` copy | `0x2C254` | `0x2D194` |
| `+0x1C` push | `0x2C268` | `0x2D1A8` |
| `+0x20` push | `0x2C27C` | `0x2D1BC` |
| `+0x24` push | `0x2C290` | `0x2D1D0` |
| `+0x28` push | `0x2C2A4` | `0x2D1E4` |
| `+0x2C` push | `0x2C2B8` | `0x2D1F8` |
| `+0x30` push | `0x2C2CC` | `0x2D20C` |
| `+0x34[4]` copy | `0x2C2E0` | `0x2D220` |
| `+0x44[4]` copy | `0x2C2F4` | `0x2D234` |
| `+0x54[4]` copy | `0x2C308` | `0x2D248` |
| Advance source row by `0xB4` | `0x2C310–0x2C314` | `0x2D250–0x2D254` |
| Compare against 100-row end pointer | `0x2C318–0x2C324` | `0x2D258–0x2D264` |

The row loop uses a contiguous staging source with start `sp+0x140`, end `sp+0x140+0x4650`, and `0xB4` source stride. It appends each row's `+0x00` word at the common loop push site, then the remaining 34 words in the field order above. ARMv6 and ARMv7 have the same row projection and counts.

### 6.3 Outer vector positions

Element 207 begins at NSData payload byte offset `+0x33C`, immediately after the 160-word STATE_DATA block. Each BASE_DATA row appends 35 words:

| BASE_DATA row | Outer vector elements | Payload byte range | Source row |
|---:|---:|---:|---|
| 0 | 207–241 | `+0x33C..+0x3C7` | `Game +0x5700` |
| 1 | 242–276 | `+0x3C8..+0x453` | `Game +0x57B4` |
| 99 | 3672–3706 | `+0x395C..+0x39EB` | `Game +0x9C9C` |

The full block is `100 × 35 = 3500` vector elements = `0x36B0` bytes. It ends exclusively at byte offset `+0x39EC`; therefore the next outer vector entry is **element 3707**, byte offset `+0x39EC`.

### 6.4 Restore-side row projection

`suspendLoad()` restores the BASE_DATA projection after map initialization and after the STATE_DATA loop. The destination range is `[Game +0x5700, Game +0x9D50)`, with 100 rows and `0xB4` bytes per destination row. For every row it consumes the same 35-word sequence and writes the selected destinations; the ten words `+0x64..+0x88` are not read from this BASE_DATA payload block or overwritten by this row projection.

| Restore operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Set destination start `Game +0x5700` / end `Game +0x9D50` | `0x38ED8–0x38EF0` | `0x3A09C–0x3A0C0` |
| Row-loop compare | `0x38EF4–0x39000` | `0x3A0C4–0x3A0D0` |
| `+0x00` / `+0x04` scalar stores | `0x38F04–0x38F1C` | `0x3A0D4–0x3A0EC` |
| `+0x08[5]` copy | `0x38F44` | `0x3A114` |
| `+0x8C[5]` copy | `0x38F88` | `0x3A158` |
| `+0xA0[5]` copy | `0x38FCC` | `0x3A19C` |
| `+0x1C,+0x20,+0x24,+0x28,+0x2C,+0x30` scalar stores | `0x38FEC–0x3901C` | `0x3A1BC–0x3A1EC` |
| `+0x34[4]` copy | `0x39044` | `0x3A214` |
| `+0x44[4]` copy | `0x39088` | `0x3A258` |
| `+0x54[4]` copy | `0x390CC` | `0x3A29C` |
| Advance destination row by `0xB4` / next payload row cursor | `0x390E0–0x390F0` | `0x3A2B0–0x3A2C0` |

Both slices restore the three five-word arrays (`+0x08`, `+0x8C`, `+0xA0`) and all listed scalar/array destinations. The raw in-memory BASE_DATA array is staged as `0x4650` bytes by suspendSave, but the outer suspend payload itself carries only the explicit 35-word projection. Fields at `+0x64..+0x88` are not preserved by this particular projection; do not assume the temporary `memcpy` makes them part of the save file.

### Next bounded reverse-engineering task — Script component block beginning at element 4132

The five Game-owned camera/auxiliary values in elements 4127–4131 are closed in section 8. Continue from the `Script::getSuspendSaveData()` vector appended starting at element 4132. Recover the script-vector length/order already defined by its getter, pair its exact append/copy position with `Script::setSuspendSaveData()` input cursor, then trace the subsequent Result/EventText/other component vectors and final MapView/OverrideMapChip data to the full outer payload end. Preserve dynamic component sizes and conditional branches; do not assume fixed lengths from one sample or revisit ARMY_DATA/camera entries 3707–4131.


## Outer payload elements 3707–4126 — complete ARMY_DATA snapshot

**Status: Confirmed in both ARMv6 and ARMv7.** After BASE_DATA ends at element 3706, `suspendSave()` appends all 30 `ARMY_DATA` records into the same outer vector. Each record contributes fourteen 32-bit words (56 bytes), matching its in-memory `0x38` stride.

### 7.1 Source staging and record layout

`suspendSave()` first copies `0x690` bytes from `Game +0x9D50` into a temporary stack staging region at `sp +0x46DC`. This is a whole 30 × `0x38` byte ARMY_DATA copy; all fourteen words of each row are subsequently serialized in order.

| Source word | `ARMY_DATA` offset | Save action |
|---:|---:|---|
| 0 | `+0x00` | `push_back` first word of row |
| 1 | `+0x04` | `push_back` |
| 2 | `+0x08` | `push_back` |
| 3 | `+0x0C` | `push_back` |
| 4 | `+0x10` | `push_back` |
| 5 | `+0x14` | `push_back` |
| 6 | `+0x18` | `push_back` |
| 7 | `+0x1C` | `push_back` |
| 8 | `+0x20` | `push_back` |
| 9 | `+0x24` | `push_back` |
| 10 | `+0x28` | `push_back` |
| 11 | `+0x2C` | `push_back` |
| 12 | `+0x30` | `push_back` |
| 13 | `+0x34` | `push_back` |

The outer vector order is the same as the in-memory word order. No field is omitted from the regular 14-word ARMY_DATA row projection.

### 7.2 Outer vector positions

The first ARMY_DATA word follows BASE_DATA element 3706:

| Army row | Outer vector elements | Payload byte range | Source row |
|---:|---:|---:|---|
| 0 | 3707–3720 | `+0x39EC..+0x3A23` | `Game +0x9D50` |
| 1 | 3721–3734 | `+0x3A24..+0x3A5B` | `Game +0x9D88` |
| 29 | 4113–4126 | `+0x4044..+0x407B` | `Game +0xA3A8` |

Total: `30 × 14 = 420` vector elements = `0x690` bytes. Element 4126 is the last army word. The next payload entry is element **4127**, byte offset `+0x407C`.

### 7.3 ARMv7 / ARMv6 save sites

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Copy live ARMY_DATA `Game +0x9D50`, size `0x690`, to stack staging | `0x2BC68–0x2BC8C` | `0x2CBA8–0x2CBCC` |
| Establish row loop start/end (`sp+0x46DC` to `sp+0x4D6C`) | `0x2C354–0x2C370` | `0x2D294–0x2D2B0` |
| Push `+0x00` (shared loop head/tail) | `0x2C4CC` | `0x2D40C` |
| Push `+0x04` | `0x2C398` | `0x2D2D8` |
| Push `+0x08` | `0x2C3AC` | `0x2D2EC` |
| Push `+0x0C` | `0x2C3C0` | `0x2D300` |
| Push `+0x10` | `0x2C3D4` | `0x2D314` |
| Push `+0x14` | `0x2C3E8` | `0x2D328` |
| Push `+0x18` | `0x2C3FC` | `0x2D33C` |
| Push `+0x1C` | `0x2C410` | `0x2D350` |
| Push `+0x20` | `0x2C424` | `0x2D364` |
| Push `+0x24` | `0x2C438` | `0x2D378` |
| Push `+0x28` | `0x2C44C` | `0x2D38C` |
| Push `+0x2C` | `0x2C460` | `0x2D3A0` |
| Push `+0x30` | `0x2C474` | `0x2D3B4` |
| Push `+0x34` | `0x2C488` | `0x2D3C8` |
| Advance source row by `0x38` | `0x2C490–0x2C494` | `0x2D3CC–0x2D3D4` |
| Compare against end of 30 staging rows | `0x2C498–0x2C4A4` | `0x2D3D8–0x2D3E4` |

The first `+0x00` push occurs at the loop preamble for row 0; after the remaining thirteen pushes and the row-pointer increment, the tail pushes the next row's `+0x00` before branching back to the row body. This creates a continuous fourteen-word sequence per row.

### 7.4 Conditional Sally normalization of the temporary saved copy

After the 0x690-byte ARMY_DATA staging copy and before the outer ARMY row loop, `suspendSave()` checks byte `Game +0xA698`. If it is nonzero, the code resolves the provisional army index from `Game +0xABB8` and changes only the **temporary staged row**:

- staged `ARMY_DATA +0x00 = -1`;
- staged `ARMY_DATA +0x04 = -1`.

The live Game-owned ARMY_DATA row is not overwritten by these two stores. The subsequent push loop therefore serializes those two words as -1 for the selected temporary Sally army; the other twelve words remain the staged source values. When `+0xA698 == 0`, this normalization branch is skipped.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Read Sally-active byte `Game +0xA698` | `0x2BC94–0x2BCA0` | `0x2CBD4–0x2CBE0` |
| Resolve provisional index `Game +0xABB8` and staged ARMY row | `0x2BD20–0x2BD40` | `0x2CC78–0x2CC80` |
| Write staged `+0x00 = -1` | `0x2BD44–0x2BD4C` | `0x2CC84–0x2CC8C` |
| Resolve row again and write staged `+0x04 = -1` | `0x2BD54–0x2BD5C` | `0x2CC90–0x2CCA4` |

This is a snapshot normalization, not an `ArmyInit()` or live deallocation. `Game +0xABB8` itself is not included in the scalar prefix; `ARMY_DATA_NOTES.md` separately records that the saved Sally row is normalized rather than resumed as an active provisional army.

#### 7.4.1 Paired direct-offset and snapshot-owner audit

The exact direct Sally gate is a read of the **live** Game byte after both record arrays have been staged:

| Access | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game +0xA698` byte read | `0x2BC98` (`LDRB`; offset at `0x2BC94`) | `0x2CBD8` (`LDRB`; literal `0x2D830`) |
| `Game +0xA620` selected-base read | `0x2BCB4`, `0x2BCD8` | `0x2CBF4`, `0x2CC18` (literal `0x2D834`) |
| `Game +0xA7E8` active-state read | `0x2BCEC`, `0x2BD24` | `0x2CC2C`, `0x2CC64` (literal `0x2D838`) |
| `Game +0xABB8` provisional-row index read | `0x2BD3C`, `0x2BD58` | `0x2CC7C`, `0x2CC98` (literal `0x2D83C`) |
| staged `BASE_DATA` dispatch → soldier copy | `0x2BD00` → `0x2BD04` | `0x2CC40` → `0x2CC44` |
| staged `BASE_DATA` pending-send clear | `0x2BD34` | `0x2CC74` |
| staged `ARMY_DATA +0x00=-1` | `0x2BD4C` | `0x2CC8C` |
| staged `ARMY_DATA +0x04=-1` | `0x2BD64` | `0x2CCA4` |

The full array copies precede this branch: BASE_DATA `0x4650` bytes from `Game+0x5700` to `sp+0x10` (V7 memcpy `0x2BC64`, V6 `0x2CBA4`); ARMY_DATA `0x690` bytes from live `Game+0x9DA0` to `sp+0x8` (V7 memcpy `0x2BC8C`, V6 `0x2CBCC`). Every subsequent BASE_DATA/ARMY_DATA store in the Sally branch uses those stack staging bases. There is no live BASE_DATA/ARMY_DATA mutation, no `ArmyInit`, no direct A698 clear, and no scalar ABB8 serialization/clear here.

The V6 literal-pool words are `0x2D820=0x4650`, `0x2D824=0xABBC`, `0x2D828=0xFFFFB28C` (saved scalar slot), `0x2D830=0xA698`, `0x2D834=0xA620`, `0x2D838=0xA7E8`, and `0x2D83C=0xABB8`. The separate ABBC/Teleporter resolution occurs **before** the copies and calls live `teleportArmyArrival()`; it is not part of Sally's post-copy normalization.

### 7.5 Restore into the live ARMY_DATA array

`suspendLoad()` restores 30 rows to `[Game +0x9D50, Game +0xA3E0)`, using the same `0x38` row stride and all fourteen word offsets. For each row, it reads fourteen consecutive saved words from the payload and stores them to `+0x00,+0x04,...,+0x34`. There is no additional normalization on the restore side: the Sally `-1/-1` values described above are restored as the saved words.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Destination start `Game +0x9D50` / end `Game +0xA3E0` | `0x390F4–0x39100` | `0x3A2C4–0x3A2D0` |
| Loop setup and saved-input cursor advance by `0x38` | `0x39104–0x3911C` | `0x3A2D4–0x3A2EC` |
| Fourteen word loads/stores (`+0x00..+0x34`) | `0x39120–0x3918C` | `0x3A2F0–0x3A35C` |
| Advance destination row by `0x38` | `0x39190` | `0x3A360` |
| Loop branch | `0x39194` | `0x3A364` |

All fourteen words are restored, including raw `+0x2C` and `+0x30`, and the two Sally-normalized words where applicable. `suspendLoad()` does not recreate a live Sally mode from `Game +0xABB8`; the active Sally gate/index lifecycle remains a separate Game scalar/path.

### Next bounded reverse-engineering task — Script component block beginning at element 4132

The five Game-owned camera/auxiliary values in elements 4127–4131 are closed in section 8. Continue from the `Script::getSuspendSaveData()` vector appended starting at element 4132. Recover the script-vector length/order already defined by its getter, pair its exact append/copy position with `Script::setSuspendSaveData()` input cursor, then trace the subsequent Result/EventText/other component vectors and final MapView/OverrideMapChip data to the full outer payload end. Preserve dynamic component sizes and conditional branches; do not assume fixed lengths from one sample or revisit ARMY_DATA/camera entries 3707–4131.


### 8.4 Runtime ownership of the restored MapView values — 2026-12-30

The portable resume coordinator now publishes the three confirmed camera words into the staged Game state when restoreGameSuspendAfterGameStart() applies the outer payload:

- payload[4127] / 100.0f → GameEngineState::cameraScaleA644
- payload[4128] / 100.0f → GameEngineState::mapViewPositionA648
- payload[4129] / 100.0f → GameEngineState::mapViewPositionA64C

The five original signed raw words are still retained in GameSuspendResumeRestoreResult::cameraAuxiliaryRawWords; words 4130 and 4131 remain in their separate raw/boolean owners. The staged Game-state writes occur in the same restoreGameSuspendAfterGameStart() transaction as Script snapshot restoration and are committed only after the Script adapter succeeds. Regression coverage uses [150, 1234, -567, 0x12345678, 2], asserting 1.5f, 12.34f, -5.67f and exact raw-word preservation.

The existing restoreKnownScriptSuspendFieldsFromGameSuspendPayload() adapter independently maps Script vector words 54 and 55 through signed int32 / 100.0f into ScriptEventRuntimeSnapshot::skipMapViewX754/Y758. These are the saved values later consumed by Script::skip() and restored into Game+A648/A64C.

This makes the complete save/resume data path explicit in the portable runtime: outer camera words restore the Game-owned scale/position, Script words 54/55 restore the Script skip destination view position, and Script::skip can pass those values to the MapView restore host. The subsequent normalized-to-world projection is documented in docs/MAP_WORLD_TO_VIEW_MATRIX_LAYOUT_NOTES.md.

## Outer payload elements 4127–4131 — camera floats and Game auxiliary fields

**Status: Confirmed in both ARMv6 and ARMv7.** After the 30-row ARMY_DATA block (element 4126), five Game-owned values are appended before the Script-owned vector. The three camera floats are quantized to signed integer hundredths in the outer vector, then reconstructed as float values during `suspendLoad()`.

### 8.1 Save order and conversion

| Vector element | NSData byte offset | Source | Save conversion | ARMv7 push | ARMv6 push |
|---:|---:|---|---|---:|---:|
| 4127 | `+0x407C` | `Game +0xA644` (camera scale) | `VCVT.S32.F32(value × 100.0f)` | `0x2C518` | `0x2D458` |
| 4128 | `+0x4080` | `Game +0xA648` (camera scroll X) | `VCVT.S32.F32(value × 100.0f)` | `0x2C558` | `0x2D498` |
| 4129 | `+0x4084` | `Game +0xA64C` (camera scroll Y) | `VCVT.S32.F32(value × 100.0f)` | `0x2C598` | `0x2D4D8` |
| 4130 | `+0x4088` | raw `Game +0xA688` word | direct 32-bit push | `0x2C5B0` | `0x2D4F0` |
| 4131 | `+0x408C` | byte `Game +0xA88C` | `LDRB`, then zero-extended into the 32-bit vector word | `0x2C5D8` | `0x2D518` |

The multiplier literal is IEEE-754 `100.0f` (`0x42C80000`) in both slices. `VCVT.S32.F32` applies the native float-to-signed-int conversion after multiplication; preserve that order rather than converting or rounding the raw float first. The three fields remain float-valued Game state after load.

### 8.2 Save instruction ranges

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Read `A644`, multiply by `100.0f`, convert to s32 | `0x2C4E8–0x2C4F4` | `0x2D42C–0x2D440` |
| Read `A648`, multiply by `100.0f`, convert to s32 | `0x2C52C–0x2C53C` | `0x2D474–0x2D48C` |
| Read `A64C`, multiply by `100.0f`, convert to s32 | `0x2C56C–0x2C57C` | `0x2D4B4–0x2D4CC` |
| `push_back(A644 ×100)` | `0x2C518` | `0x2D458` |
| `push_back(A648 ×100)` | `0x2C558` | `0x2D498` |
| `push_back(A64C ×100)` | `0x2C598` | `0x2D4D8` |
| raw `A688` push | `0x2C5B0` | `0x2D4F0` |
| `LDRB A88C` | `0x2C5C4` | `0x2D508` |
| zero-extended `A88C` push | `0x2C5D8` | `0x2D518` |

The calls that append the next component vector follow immediately: `Script::getSuspendSaveData()` at ARMv7 `0x2C5DC` / ARMv6 `0x2D52C`; the returned Script vector is appended to the outer vector by `ipl::copy` at ARMv7 `0x2C608` / ARMv6 `0x2D548`. Therefore Script-owned data begins at outer vector element 4132 / byte offset `+0x4090`.

### 8.3 Restore order and conversion

`suspendLoad()` consumes elements 4127–4129 as signed 32-bit integers. Each is converted back to float and divided by `100.0f` before storage:

```text
Game +0xA644 = float32(s32(payload[4127])) / 100.0f
Game +0xA648 = float32(s32(payload[4128])) / 100.0f
Game +0xA64C = float32(s32(payload[4129])) / 100.0f
```

It restores raw `A688`, recomputes scroll limits using the restored scale, and then canonicalizes `A88C` to a byte boolean:

```text
Game +0xA688 = payload[4130]
Game +0xA88C = (payload[4131] != 0) ? 1 : 0
setScrollLimit(Game +0xA644)
```

Exact paired restore instructions:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Read element 4127; s32→float; divide by 100; store `A644` | `0x391A8–0x391BC` | `0x3A37C–0x3A38C` |
| Read element 4128; s32→float; divide by 100; store `A648` | `0x391C0–0x391E8` | `0x3A394–0x3A3B8` |
| Read element 4129; s32→float; divide by 100; store `A64C` | `0x391EC–0x39204` | `0x3A3C0–0x3A3D4` |
| Read element 4130 and store raw `A688` | `0x39210–0x39218` | `0x3A3E4–0x3A3E8` |
| `setScrollLimit(restored A644)` | `0x3922C` | `0x3A3FC` |
| Read element 4131; nonzero→1 / zero→0; `STRB A88C` | `0x39238–0x3924C` | `0x3A408–0x3A41C` |
| Call `Script::setSuspendSaveData()` with input cursor after element 4131 | `0x3926C` | `0x3A43C` |

The `A88C` save is byte-width (`LDRB`), but its load path deliberately treats the vector word as a truth value and writes canonical 0/1 to the byte destination. `A688` is copied raw in both directions; no new semantic name is inferred here. `setScrollLimit()` runs after all three camera values and `A688` have been restored and before `A88C` is normalized.

**Outer component boundary:** the next input cursor points at element 4132 / byte offset `+0x4090`. It is passed to `Script::setSuspendSaveData(int*)`; the Script vector is therefore the next component in the outer payload. Its internal word order is separately documented by the Script getter/setter analysis; the outer vector then continues with later component snapshots.


## 9. Outer Script component — elements 4132–4203

**Status: fixed component size and paired save/restore path confirmed in ARMv6 and ARMv7.** The Script component immediately follows the five Game-owned camera/auxiliary values in elements 4127–4131.

| Boundary | Outer vector element | Byte offset from payload start |
|---|---:|---:|
| First Script word | 4132 | `0x4090` |
| Last Script word | 4203 | `0x41AC` |
| First word after Script component | 4204 | `0x41B0` |

The Script component is exactly 72 int32 words (`0x120` bytes). Its local word layout is fully mapped in `docs/SCRIPT_SUSPEND_RESTORE_NOTES.md`, including the active/pending event indices, rewind cursor, raw Script member groups, signed byte, two float ×100 conversions, and all 16 event-queue slots. Do not equate `vector.reserve(100)` with 100 serialized words.

### Save-side append

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendSave()` calls `Script::getSuspendSaveData()` | `0x2C5EC` | `0x2D52C` |
| `ipl::copy` appends the Script vector to the outer `std::vector<int>` | `0x2C608` | `0x2D548` |

The append uses a `std::back_insert_iterator`; therefore the first Script word is the next outer-vector element after 4131. The copied Script vector's runtime size is 72.

### Restore-side pointer and size advance

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendLoad()` calls `Script::setSuspendSaveData(int*)` | `0x3926C` | `0x3A43C` |
| Rebuilds a temporary Script vector with `getSuspendSaveData()` | `0x39278` | `0x3A448` |
| Reads that vector's `size()` | `0x39280` | `0x3A450` |
| Multiplies size by four and computes the next payload pointer | `0x39288–0x39294` | `0x3A458–0x3A460` |

The getter after the setter is used to measure the restored Script component size and advance the outer pointer to element 4204. It does not reserve or clear the restored Script queue. The computed next pointer is then consumed by the process-specific component restore path.

### Branch-dependent component immediately following Script

These are **mutually exclusive** restore branches selected by saved `Game +0xA844`:

- **Process 18:** restores the embedded Result component only. The loader calls `Result::setPreSuspendSaveData()` at ARMv7 `0x392D4` / ARMv6 `0x3A4A4`, calls `toResultScene()`, then calls `Result::setSuspendSaveData()` at V7 `0x392EC` / V6 `0x3A4BC`. It branches around both EventText and OverrideMap restoration.
- **Non-18 process branch:** calls `EventText::setSuspendSaveData()` at ARMv7 `0x3930C` / ARMv6 `0x3A4DC`; the returned component length advances the input pointer; then `Game::setSuspendOverrideMapData()` is called at V7 `0x39320` / V6 `0x3A4F0`, followed by `updateSortedBaseData()` at V7 `0x39328` / V6 `0x3A4F8`. This branch does not restore the Result component.

The exact branch split, component layouts, dynamic pointer formula and paired save/restore addresses are closed in section 10. Process 18 does not serialize EventText/OverrideMap in this component tail; non-18 branches do not serialize Result.




## 10. Mutually exclusive Result / EventText suspend tail and OverrideMap replay

**Status: component layouts, outer order and branch conditions confirmed in ARMv6 and ARMv7.** The branch selector is saved `Game +0xA844`. Process 18 stores/restores a compact Result component. The non-18 branch stores/restores EventText followed by OverrideMap. Result and EventText/OverrideMap do not coexist in one suspend-vector instance.

### 10.1 Save-side branch split

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Read process selector `Game +0xA844` / compare with 18 | `0x2C61C–0x2C624` | `0x2D558–0x2D564` |
| Result getter, process 18 only | `0x2C658` | `0x2D598` |
| Append Result vector with `ipl::copy` | `0x2C674` | `0x2D5B4` |
| EventText getter, non-18 only | `0x2C6AC` | `0x2D5EC` |
| Append EventText vector | `0x2C6C8` | `0x2D608` |
| OverrideMap getter, non-18 only | `0x2C6EC` | `0x2D62C` |
| Append OverrideMap vector | `0x2C724` | `0x2D664` |

The Result branch copies its temporary vector and skips the EventText/OverrideMap branch. The non-18 branch appends EventText first and OverrideMap second. The common NSData packaging is outside these three component formats.

### 10.2 Process-18 Result component — exactly four words

`Scene::Result::getSuspendSaveData()` reserves capacity 5 but pushes exactly four int32 words. The vector length is 4, not 5:

| Local Result word | Source | Encoding |
|---:|---|---|
| 0 | `Result +0xC74` | raw int32 pre-suspend value |
| 1 | `Result +0xC94` | byte widened to int32 |
| 2 | `Result +0xC8B` | byte widened to int32 |
| 3 | `Result +0xC9C` | byte widened to int32 |

Function entries: getter ARMv7 `0x52AE0` / ARMv6 `0x53E4C`; `setPreSuspendSaveData(int*)` V7 `0x5018C` / V6 `0x514B8`; `setSuspendSaveData(int*)` V7 `0x50198` / V6 `0x514C4`.

The loader restores word 0 to `+0xC74` **before** calling `Game::toResultScene()`. It then passes the remaining three words (`input + 1`) to `setSuspendSaveData()`:

- word 1 is normalized to boolean and stored at `+0xC94`;
- word 2, when nonzero, sets bytes `+0xC80`, `+0xC88`, and `+0xC89` to 1; the zero branch does not clear these three bytes;
- word 3 is normalized to boolean and stored at `+0xC9C`.

This Result component starts at outer element **4204** (byte `0x41B0`) and occupies elements **4204–4207** (bytes `0x41B0–0x41BF`). It is present only for process 18. After this four-word component the Result branch bypasses EventText and OverrideMap.

Restore sites: process-18 check V7 `0x392AC–0x392B4` / V6 `0x3A478–0x3A484`; pre-suspend setter V7 `0x392D4` / V6 `0x3A4A4`; `toResultScene()` V7 `0x392DC` / V6 `0x3A4AC`; remaining three Result words to setter V7 `0x392EC` / V6 `0x3A4BC`. `toResultScene()` writes raw `Game +0xA87C=0`, reads but does not rewrite `Game +0xA7FC`, and can conditionally update `Game +0xA854[Game +0xA7E0]`; it does not directly touch the Game countdown/turn fields, STATE_DATA timer arrays or BASE_DATA Shield duration. Its exact stores and the separate Result setter destinations are in `GAME_TURN_STATE_NOTES.md`, section 14.

### 10.3 Non-18 EventText component — count-prefixed four-word records

`Scene::EventText` owns a `std::vector<Scene::EventData>` at `EventText +0x04`. Each `EventData` occupies 16 bytes and the suspend getter serializes its four int32 words in address order (`+0x00`, `+0x04`, `+0x08`, `+0x0C`). Their gameplay/UI meanings remain raw/unclassified here; this is a lossless field-layout statement, not semantic naming.

Let `N` be the number of EventData records. The getter returns:

```text
W = 4 * N
EventTextBlock = [ W,
                   record[0].word[0..3],
                   record[1].word[0..3],
                   ... ]
component_length = W + 1
```

`getSuspendSaveData()` uses `reserve(100)` only as capacity. It inserts the number of following int32 words (`W`) at the front; it does not reserve or emit a 100-word fixed block. Function entries: getter ARMv7 `0x83218` / ARMv6 `0x84B00`; setter ARMv7 `0x83DF8` / ARMv6 `0x85700`.

The setter reads `W`, computes the record count with the native signed ceiling expression `(W + 3) / 4`, resizes the EventData vector, restores four words per 16-byte record, and returns `W + 1` as the component length. For valid getter-produced snapshots, `W` is always divisible by four and the count is exactly `N`. The semantic roles and complete producer/consumer lifecycle for these four words are now documented in `EVENT_TEXT_DATA_LIFECYCLE_NOTES.md`; they are still serialized and restored as four raw int32 values without conversion.

Save getter/append: V7 `0x2C6AC` / `0x2C6C8`; V6 `0x2D5EC` / `0x2D608`. Restore setter: V7 `0x3930C`; V6 `0x3A4DC`. The caller advances the outer pointer by the returned length multiplied by four: V7 `0x39310–0x39318`; V6 `0x3A4E0–0x3A4E8`.

For non-18 processes the EventText block begins at outer element **4204** (byte `0x41B0`). Its first word is `W`; the next component therefore begins at element `4205 + W` and byte offset `0x41B4 + 4*W`. Since `W=4*N`, this is element `4205 + 4*N`, byte offset `0x41B4 + 16*N`.

### 10.4 OverrideMap component — two key-pair projections of 40-byte chip vectors

The live Game object owns two separate `std::vector<Scene::OverrideMapChip>` containers whose three-pointer headers begin at Game `+0xA3E0` and `+0xA3EC`. A live `Scene::OverrideMapChip` is **40 bytes**: two int32 key words at record `+0x00/+0x04`, a source CGRect at `+0x08`, and a destination CGRect at `+0x18`. The constructor at ARMv7 `0x3E728` copies all three components.

The suspend getter does **not** copy a 40-byte record. ARMv7 `Game::getSuspendOverrideMapData() const` at `0x18884` obtains Boost foreach begin/end iterators for the first vector at `Game+0xA3E0`, then for the second at `Game+0xA3EC`. Its iteration advances by `0x28` (40 bytes) per live chip and appends exactly the two int32 key members at record offsets `+0x00` and `+0x04` to an int vector. It separately prefixes each resulting key list with its int32 word count. The `difference >> 3` calculation is part of the unrolled iterator loop; it is **not** the live element stride. The ARMv6 getter at `0x194B4` has the same two-vector/two-key projection.

The serialized block is therefore exactly:

```text
OverrideMapBlock = [
    firstWordCount, firstVectorKey0, firstVectorKey1, ...,
    secondWordCount, secondVectorKey0, secondVectorKey1, ...
]
firstWordCount  = 2 * firstLiveChipCount
secondWordCount = 2 * secondLiveChipCount
componentLength = 2 + firstWordCount + secondWordCount
```

These are **8-byte key pairs projected from 40-byte live records**. Never reinterpret the serialized pairs as complete records or copy them directly into a 40-byte vector element.

The paired setter is ARMv7 `Game::setSuspendOverrideMapData(int*)` at `0x36C2C`, ARMv6 at `0x37D40`. It first resets the logical end pointers of both live vectors:
- first vector: `Game +0xA3E4 = Game +0xA3E0`;
- second vector: `Game +0xA3F0 = Game +0xA3EC`.

It then consumes the first count header and its key pairs, followed by the second count header and its key pairs. Each key pair is replayed through native map-edit functions according to the saved selector `Game+0xA7E0`:

| Saved selector | First stream (`Game+0xA3E0`) | Second stream (`Game+0xA3EC`) |
|---:|---|---|
| 23 | `mapReWrite(x,y,3,false)` | `mapReWrite(x,y,1,false)` |
| 29 | `mapFill(x,y)`, then `mapReWrite(x,y)` | `mapFill(x,y)`, then `mapReWrite(x,y)` |
| Other | `mapReWrite(x,y)` | `mapReWrite(x,y)` |

The four-argument overload is `Scene::Game::mapReWrite(int,int,int,bool)` at ARMv7 `0x2A23C`; it checks the active special-map gate `Game+0xA7E4 == 1` and selector 23. The two-argument overload is `mapReWrite(int,int)` at ARMv7 `0x351E8`. The two-argument `mapFill(int,int)` is ARMv7 `0x2A9F0`, ARMv6 `0x2B908`; it mutates only the first vector at +A3E0 for selectors 20/35 (erase), 29 (toggle), and 39 (clear). Do not attribute those three `mapFill` cases to the second vector.

The 2-argument `mapReWrite` path has a separate selector table and effects:
- selectors 5 and 7 update the pair-keyed texture map at Game `+0x5110`;
- selectors 9, 18, 19, 20, 21, 26, 30, 33, 36 and 39 construct scenario-specific 40-byte chips / presentation changes;
- other selectors take their documented default path.
The 4-argument selector-23 overload has its own vector/cache behavior. The two live vector owners must remain separate in the portable model.

The non-18 loader calls this setter at ARMv7 `0x39320` / ARMv6 `0x3A4F0`, then calls `updateSortedBaseData()` at V7 `0x39328` / V6 `0x3A4F8`. Preserve the two count headers, their order, and selector-specific replay. The saved pair values remain numeric; no human-facing names are established.

### 10.5 Outer-position formulas

| Saved process | First component after Script | Outer range | Next component / behavior |
|---|---|---|---|
| 18 | Result, fixed length 4 | elements `4204–4207`, bytes `0x41B0–0x41BF` | EventText and OverrideMap are skipped |
| non-18 | EventText, length `W+1` | starts at element `4204`, byte `0x41B0` | OverrideMap starts at element `4205+W`, byte `0x41B4+4W` |

For non-18, if `W1` and `W2` are the two OverrideMap word counts, the OverrideMap length is `2+W1+W2`; the outer cursor after it is `4207+W+W1+W2`. All counts here are counts of int32 words, not record counts.


### EventData semantic cross-reference

Section 10 intentionally describes only the raw suspend representation. The meanings of the four `Scene::EventText::EventData` words, the two Script producers, and their render/name/face consumers are documented separately in `EVENT_TEXT_DATA_LIFECYCLE_NOTES.md`. Preserve the exact four-word suspend round-trip.


## 11. Production resume/persistence integration boundary — portable code audit — 2026-12-14

**Status: Confirmed in current portable `main` (source SHA `4bc65637a56bf0faadb23b1e10180f26f8237b07`).** The selector-dependent OverrideMap replay is implemented and callable from a decoded payload, but the inspected production application/host path does not own or supply that payload.

### 11.1 The replay facade owns selector extraction and sorted-base refresh

The GameEngine API now has two overloads:

```cpp
// Engine-owned sorted-base refresh:
GameEngineRuntime::restoreSuspendOverrideMapFromPayload(
    const game::GameSuspendPayload& payload)

// Explicit injected host, retained for embedders/standalone executor tests:
GameEngineRuntime::restoreSuspendOverrideMapFromPayload(
    const game::GameSuspendPayload& payload,
    game::GameSuspendOverrideMapReplayHost& host)
```

Both forms validate the decoded payload and derive saved `Game +0xA7E0` from outer word 2. No separate selector argument is required. The payload-only overload privately binds the replay callback to this engine's existing `MapRouteRuntime::updateSortedBaseData()`; it returns the optional `SortedBaseDataUpdateStatus`. The two-argument overload leaves callback ownership with the caller.

The helper `executeGameSuspendOverrideMapReplayFromPayload()` validates the fixed payload prefix, reads the saved selector through `GameSuspendPayload::savedMapIndexA7E0()`, builds the selector-dependent plan, and executes it against the engine's independent mapFill/mapReWrite owners. Process 18 and invalid/truncated payloads return before vector mutation or callback invocation.

### 11.2 The current application path has no outer-suspend resume owner

- `platform/sdl3/game_application.hpp`: `GameApplication::createFromFreeMapFile()` accepts a Free Map path, map id, scene id, army slot count, injected `GameEngineHost`/`ManagerRuntimeHost`/`GamePlatformServices`, and the SaveData::Skip preference directory. It has no `GameSuspendPayload`, raw vector/NSData, or resume-source parameter. Its lifecycle methods are `start()`, `iterate()`, `run()`, and `shutdown()`.
- `platform/sdl3/game_application.cpp`: the factory loads the Free Map resource, creates the Game runtime, seeds selected optional initial snapshots from `GameEngineHost`, initializes Script EventData, and returns the application. The remaining methods start/pump/shut down SDL; no resume payload is decoded or replayed.
- `core/engine/game_engine_runtime.hpp`: `GameEngineHost` exposes game/presentation callbacks and optional initial values/snapshots (STATE_DATA, BASE_DATA, ARMY_DATA, Sally fields, timers and event-army selector). These are selected bootstrap inputs, not an outer-suspend payload source or a complete resume transaction.
- `platform/sdl3/game_application_host.hpp`: `GameApplicationHost` forwards platform events, transient-input cancellation and surface restoration, and dispatches frames through `ManagerRuntime`. It has no Game suspend storage/load contract.
- `core/engine/game_engine_scene.hpp`: `GameEngineScene` only forwards Manager update/draw to `GameEngineRuntime`; it has no suspendLoad/resume entry point.

### 11.3 Existing persistence is for different data

The inspected SDL persistence implementation is `platform/sdl3/save_data_skip_file_store.hpp`. It accepts only `kSaveDataSkipPreferenceKey` and the fixed `kSaveDataSkipPayloadByteCount`, then binds the SaveData::Skip persistence host. It does not store the variable-length outer Game suspend vector. `core/progression/free_map_save_codec.hpp` serializes Free Map progression flags, not Game/Script/World suspend state. The portable tree contains the outer payload codec and component adapters, but no corresponding production outer-payload file/blob owner.

### 11.4 Exact integration blocker and safe boundary

**Confirmed remaining blocker:** the portable production path has no owner that reads the native outer suspend blob/vector, decodes it into `GameSuspendPayload`, performs the full Game/Script/world restore transaction and invokes the OverrideMap facade at the real resume point. The sorted-base callback is no longer a blocker: the current `GameEngineRuntime` provides a payload-only overload that routes it to `MapRouteRuntime::updateSortedBaseData()` and reports the result. The original binary's `suspendLoad()` behavior is documented in this note, but that disassembly is not a callable C++ production resume owner in this repository.

Do not add a guessed suspend filename, synthesize a resume event, or pass a duplicate selector. Integration can proceed when the actual save/load owner (or production Game/Scene source/binding that owns it) is available to provide the decoded payload at native resume time. The payload already contains the selector, and the engine-owned facade now handles replay plus sorted-base refresh.


### 11.5 SDL foreground-resume is surface restoration, not Game suspendLoad

The SDL3 application has a separate lifecycle signal whose name can be confused with Game resume:

- `Application::noteWatchedEvent()` handles `SDL_EVENT_DID_ENTER_FOREGROUND` by clearing the backgrounded flag, scheduling transient-input cancellation, and incrementing `resumeGeneration_`.
- On the next foreground `Application::iterate()`, a changed generation calls `ApplicationHost::onSurfaceRestored(window_)`, then the normal frame path runs.
- `GameApplicationHost::onSurfaceRestored()` only forwards the SDL window to injected `GamePlatformServices::onSurfaceRestored()`.
- `PlatformEventType` has no Game-suspend resume event, and this path neither receives a `GameSuspendPayload` nor imports Game/Script/world state or invokes the OverrideMap replay facade.

Therefore the observed SDL “resume” is an OS foreground/window-surface restoration callback only. It is not the missing production owner for native `Scene::Game::suspendLoad()`.


### 11.6 Exact-SHA validation of the owner-boundary checkpoint

The documentation/test-count checkpoint `072b0d3a99cc1ecf082e509d31da585dd65ee0df` was validated by exact-SHA GitHub Actions run [#2685](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49273165922): native progression, Python and SDL3 platform build/integration all completed **success**. This verifies the current portable code and tests, including the seven replay-executor groups; it does not create the missing production suspend blob owner or sorted-base callback.


### 11.7 Latest documentation checkpoint CI verification — 2026-12-14

The documentation-only main commit `8e34efb8640e24006f222ff04e3d04b94dd3ebbe` is fully CI-verified: exact-SHA GitHub Actions [#2686](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49273537566) completed **success** for native progression, Python and SDL3 platform build/integration. The preceding runtime-source checkpoint `072b0d3a99cc1ecf082e509d31da585dd65ee0df` independently passed exact-SHA run #2685. No production resume owner was added by either documentation checkpoint.


### 11.8 Latest main checkpoint — exact-SHA CI #2687 — 2026-12-14

The latest main commit `ca515dc43953967b62b1624d995ddfe6cdf5502e` ("Record latest exact-SHA CI main checkpoint") was validated by exact-SHA GitHub Actions [#2687](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49275102442). Native progression, Python and SDL3 platform build/integration all completed **success**. This checkpoint only updates documentation; the runtime-source baseline remains `072b0d3a99cc1ecf082e509d31da585dd65ee0df` from successful exact-SHA run #2685. No production Game suspend-resume owner or sorted-base callback was added.


### 11.9 Complete production source-tree inventory — no separate save/load host

**Confirmed by recursive Git tree enumeration at runtime-source SHA `072b0d3a99cc1ecf082e509d31da585dd65ee0df` (the runtime source is unchanged through the documentation-only commits above):**

- The repository contains exactly **73 production C/C++ source/header paths outside `tests/`** in this tree.
- The complete production `platform/` subtree consists of these six SDL3 files only: `game_application.cpp`, `game_application.hpp`, `game_application_host.hpp`, `save_data_skip_file_store.hpp`, `sdl3_application.cpp`, and `sdl3_application.hpp`.
- The complete `core/engine/` subtree consists of four files: `game_engine_runtime.hpp`, `game_engine_scene.hpp`, `game_suspend_game_prefix_adapter.hpp`, and `manager_runtime.hpp`.
- There is no second platform/native adapter directory or separate production suspend/save store elsewhere in the source tree. The portable suspend codec/adapters live under `core/game/` and `core/script/`; the only platform file store is the SaveData::Skip-specific implementation described in section 11.3.

At the inventoried runtime-source SHA, this full path inventory corroborated the absence of a production Game suspend blob owner or resume dispatcher. The sorted-base bridge was subsequently implemented in `GameEngineRuntime` as recorded in sections 11.10–11.11. The remaining absence is the actual outer-payload storage/load owner and resume dispatcher, not a sorted-base operation.


### 11.10 Existing GameEngine-owned sorted-base refresh — confirmed reusable

A focused source/test inspection found that the earlier blocker description overstated the missing callback:

- `MapRouteRuntime` constructs `SortedBaseData` from its owned `BaseRuntimeState` during map initialization.
- Its public `updateSortedBaseData()` calls `sortedBaseData_.update(baseRuntime_)` and returns `SortedBaseDataUpdateStatus`.
- `SortedBaseData::update()` rebuilds all 100 records as `(ownerStateIndex, baseIndex)`, applies the recovered native ordering, and replaces the 100-index array only on success.
- The method's source comment explicitly lists `suspendLoad` as one of the native refresh callsites, alongside SetBaseUser, TurnEndFunc and initBase.
- `tests/cpp/test_map_route_runtime.cpp` verifies that a BASE_DATA owner transition does not silently reorder the cached array and that an explicit `updateSortedBaseData()` call rebuilds it to the expected native order; adjacent tests verify the all-equal owner permutation against ARMv6/ARMv7 parity.

**Correction:** the prior claim that there is no production-equivalent sorted-base operation was false. The exact refresh is already engine-owned in `MapRouteRuntime`. **Implemented in this checkpoint:** `GameEngineRuntime` privately implements `GameSuspendOverrideMapReplayHost`; its new one-argument `restoreSuspendOverrideMapFromPayload(payload)` overload binds the executor callback to `mapRuntime_.updateSortedBaseData()` after the two OverrideMap owners have been replayed. The returned restore result reports the optional `SortedBaseDataUpdateStatus`; process-18/invalid-payload early returns leave it unset because no callback ran. The existing two-argument overload with an injected host remains available for standalone tests/embedders. A new native regression changes base 0's owner, proves the sorted index remains stale before replay, invokes the payload-only overload, and verifies the native refresh moves index 0 to the final slot and reports success. This closes the missing sorted-base adapter, but does **not** solve the separate outer-payload storage/load owner or create a production Game resume caller.


### 11.11 Engine-owned sorted-base bridge implementation — source checkpoint

The payload-only `GameEngineRuntime::restoreSuspendOverrideMapFromPayload(payload)` overload performs selector-dependent replay and the native-equivalent sorted-base refresh without requiring an injected replay host. The separately injected-host overload is preserved. Exact-SHA GitHub Actions [#2691](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49276777804) passed native progression, Python and SDL3 platform build/integration. Native output confirms **8 Game suspend OverrideMap replay executor test groups**, including the stale-cache → payload replay → sorted refresh regression.


### 11.12 No production GameEngineHost binding in the source tree

**Confirmed by the complete production `platform/` inventory and the engine/application interfaces at runtime-source SHA `2c4e052081f02f400facc57cecdcf5126d59d670`:**

- The only production platform subtree is the six files under `platform/sdl3/`; there is no second native/iOS/Objective-C host adapter.
- `GameEngineHost` is an abstract interface declared in `core/engine/game_engine_runtime.hpp`. Its game-specific operations remain pure virtual (flag animation, dialog, map texture, start animation, EventCtrl, Script-running state and scene drawing).
- `GameApplication`'s constructor and `createFromFreeMapFile()` accept `engine::GameEngineHost&` from their caller. They store that reference; neither path constructs a concrete GameEngineHost.
- `GameEngineScene` stores the same reference and forwards update/draw to `GameEngineRuntime`.
- `GameApplicationHost` is not a GameEngineHost: it derives from SDL `ApplicationHost`, forwards `GamePlatformServices`, and runs `ManagerRuntime`. Its `onSurfaceRestored()` method is a window callback, not a Game resume/import transaction.

Therefore the current repository lacks both sides of production resume integration: (1) a concrete game/presentation host that owns the actual Game/Scene state and can commit restored fields, and (2) the outer suspend payload storage/load owner and resume dispatcher. The portable engine facade and codec are ready to be called, but there is no production object in this tree that can supply their real input or host services.


### 11.13 Complete production-symbol scan — no concrete GameEngineHost subclass

**Confirmed by direct fetch and source scan of all 73 production C/C++ source/header files in the recursive tree at `1368a20bc61a7fe6e71a1fd18caf913cb61a3a9d`:**

- The only `GameEngineHost` declaration is the abstract interface in `core/engine/game_engine_runtime.hpp`. The only production engine consumer is `GameEngineScene`, which stores a `GameEngineHost&` and forwards update/draw calls.
- `platform/sdl3/game_application.hpp/.cpp` accept and retain an injected `engine::GameEngineHost&`; the Free Map factory constructs a `GameApplication`, not a GameEngineHost.
- `platform/sdl3/save_data_skip_file_store.hpp` only accepts the injected GameEngineHost to bind SaveData::Skip persistence.
- No production source file declares a class deriving from `GameEngineHost`; no other production source path contains a concrete host binding or caller-side construction. `GameEngineRuntime` itself privately implements the distinct `GameSuspendOverrideMapReplayHost`, not `GameEngineHost`.

This exhaustive production-file scan closes the possibility that a concrete game host is merely stored under an unexpected filename. The external integration requirement is now explicit: supply the real Game/Scene host implementation/binding together with the outer suspend payload owner and native resume dispatcher. Tests' recording/mock hosts do not satisfy that production boundary.


### 11.14 Connected GitHub installation contains no companion production source repository

A repository search through the currently connected GitHub installation was performed for `HillsAndRiversRemain`, `Hills and Rivers game source`, and `GameEngineHost`:

- `HillsAndRiversRemain` returned exactly one accessible repository: `metastigma-translations/HillsAndRiversRemain` (default branch `main`).
- The game-source and `GameEngineHost` searches returned no additional repositories.

**Scope of this negative result:** this establishes that no companion production source repository is currently discoverable through the connected GitHub installation under those searches. It does not claim that such source can never exist outside this connection or in an unconnected/private location.

Combined with the complete 73-file production source scan (section 11.13), the current integration boundary is now proven on both sides: no concrete GameEngineHost is present in this repository, and no separate production source repository is exposed by the current GitHub connection. The real Game/Scene host plus outer suspend blob/load owner and resume dispatcher must be supplied as an actual source tree or concrete binding before production wiring can proceed.

The connected-repository/source-boundary documentation checkpoint `f2c3c14384f97c2563a19628d9f7e79d3872f41f` is validated by exact-SHA GitHub Actions [#2698](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49279057951): native progression, Python and SDL3 platform build/integration all completed **success**. No runtime source changed in this checkpoint.


### 11.15 Exact-SHA validation of the complete owner-boundary checkpoint

The full production-symbol scan, connected-repository search and handoff update at `a3680d5f2ef03db6dddac75e339c03428d0b1721` passed exact-SHA GitHub Actions [#2699](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49279305169): native progression, Python and SDL3 platform build/integration all completed **success**. The latest runtime-source change remains the engine-owned replay bridge at `2c4e052081f02f400facc57cecdcf5126d59d670` (#2691); subsequent checkpoints are documentation-only.


### 11.16 Exact-SHA validation of the current status checkpoint

The full status/handoff checkpoint `84730cd312fd85e8d597f79ea42c079cf4f65864` was validated by exact-SHA GitHub Actions [#2700](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49279660284): native progression, Python and SDL3 platform build/integration all completed **success**. No runtime source changed in this checkpoint.

### 11.17 GameEngine application API has no decoded suspend-payload entry — confirmed

**Confirmed by direct inspection of the current `main` source at 99c825d338cddbab2e95ff2ff1c268c2e02fa380:**

- The complete `GameEngineHost` interface in `core/engine/game_engine_runtime.hpp` has no `GameSuspendPayload` getter, payload argument, suspend-load method, or resume/import transaction. It exposes game/presentation callbacks and optional initial Script/Game snapshot getters (including STATE_DATA, BASE_DATA, ARMY_DATA, EventArmy and Sally fields), but no outer-payload owner.
- `GameApplication`'s constructor in `platform/sdl3/game_application.hpp/.cpp` accepts a `MapState`, slot count and injected host references. Its only factory, `createFromFreeMapFile(...)`, loads a Free Map resource, initializes Script/event snapshots and binds the separate SaveData::Skip store. Neither public creation path accepts an outer suspend blob or decoded `GameSuspendPayload`.
- `GameEngineRuntime::restoreSuspendOverrideMapFromPayload(payload)` accepts an already-decoded `GameSuspendPayload`, but no production caller or application API in this tree supplies that payload to the runtime. The SDL foreground path still calls `onSurfaceRestored(window_)` on the platform host; it is not a game-state import path.

**Consequence:** the tested payload-only replay facade is callable only after an external owner has decoded and restored the real outer suspend payload. Adding a call inside the existing SDL surface-restoration callback, or adding a payload parameter without the real storage/loader and native resume order, would invent ownership and timing rather than connect the native path.

**Minimum source input to unblock the selected implementation:** the production owner that reads the persisted outer-suspend bytes and the native resume dispatcher, together with the production Game/Scene state owner that hydrates the existing `GameEngineHost` services. The portable byte decoder already exists (section 11.18); reuse it rather than writing another codec. Once the real storage and caller are supplied, trace their native order and connect the existing restore sequence at the proven resume point. No runtime code was changed by this finding.

### 11.18 Portable outer-payload byte decoding is already implemented — confirmed correction

**Confirmed in the current production header and native test source:**

- `GameSuspendPayload::decodeLittleEndianBytes(const std::uint8_t*, std::size_t, ...)` in `core/game/game_suspend_payload.hpp` converts the little-endian 32-bit NSData byte sequence into signed words independent of host byte order, then delegates to the existing structural `decode()` / `buildLayout()` validation.
- The structural codec validates the 4,204-word fixed prefix (47 Game words, 160 STATE_DATA words, 3,500 BASE_DATA words, 420 ARMY_DATA words, five camera auxiliary words and 72 Script words). Process 18 requires exactly its four-word Result tail; other process values parse the count-prefixed EventText records and both OverrideMap coordinate streams, rejecting invalid counts, truncation and trailing words.
- `tests/cpp/test_game_suspend_payload.cpp::testLittleEndianByteRoundTrip()` checks little-endian export/import with signed values, and `testRejectNullAndUnalignedInputs()` rejects a three-byte buffer. The same suite separately covers process-18 and non-18 variable-tail layout validation.

**Correction to section 11.17:** the portable byte decoder is not missing. The external requirement is the production source of the persisted bytes (storage/read owner), its caller/native resume dispatcher, and the real Game/Scene owner that applies the decoded components in native order. The existing codec and individual component adapters should be reused; do not build a duplicate decoder. This does not establish that production suspend storage, read timing or resume dispatch is present in this repository.

### 11.19 No production caller composes the outer-payload codec and component adapters — confirmed

**Confirmed by direct source scan of all 73 production C/C++ source/header files in the recursive repository tree at `db1af77621ecae2d616cf50ca2c920c6b35fb5ec` (excluding `tests/`):**

- `GameSuspendPayload::decodeLittleEndianBytes()` is implemented in `core/game/game_suspend_payload.hpp`, but no production file invokes it. The codec's byte round-trip and validation calls are in `tests/cpp/test_game_suspend_payload.cpp`.
- `restoreGameSuspendWorldTables()` is implemented in `core/game/game_suspend_runtime_adapter.hpp`, and the Game-prefix, Script, EventText, Result and OverrideMap payload adapters expose component-level restore functions. The production source inventory contains no caller that composes these functions into the native suspendLoad order.
- `GameEngineRuntime::restoreSuspendOverrideMapFromPayload()` provides the already-decoded OverrideMap replay facade, but the exhaustive production scan finds no caller of that facade either. Its executor/helper and the component adapters are present; the production byte-reader/dispatcher and aggregate restore owner are not.
- `SaveData::Skip` has a separate `SaveDataSkipSnapshot::decodeLittleEndianBytes()` codec. That is a different preference payload and does not provide storage or decoding for the outer Game suspend vector.

**Result:** the missing work is not another portable parser or another isolated restore adapter. It is the production owner that reads the real outer-suspend bytes and drives the existing decoder plus component restore operations in the proven native order, with the concrete Game/Scene state owner. This scan does not claim that the owner is absent outside the current repository/connected source boundary.


### 11.20 Host/application API contract rechecked at current main — exact-SHA CI #2704

**Confirmed by direct inspection of the production declarations and implementations at main SHA `11189843470597689044532674c7acbad79ba2ae`:**

- `engine::GameEngineHost` in `core/engine/game_engine_runtime.hpp` is an injected abstract seam. Its mandatory operations are frame/presentation and EventCtrl services; its optional getters expose individual initial Script/Game snapshots (including STATE_DATA, BASE_DATA, ARMY_DATA, EventArmy and Sally fields). It declares no outer-suspend byte source, `GameSuspendPayload` getter/argument, full restore transaction or resume dispatcher.
- `GameApplication` in `platform/sdl3/game_application.hpp/.cpp` takes a ready `GameEngineHost&`, a `MapState`, map slot count and Manager/platform services. Its `createFromFreeMapFile(...)` factory reads a `FreeMapScenario`, copies its `MapState` and initializes the corresponding Script event state. Neither public creation path accepts suspend bytes or a decoded payload.
- `GameApplicationHost` in `platform/sdl3/game_application_host.hpp` derives from SDL `ApplicationHost`, forwards platform events/input/surface restoration, and dispatches Manager frames. It is not a `GameEngineHost` implementation and does not own Game/Scene state import.
- `GameEngineRuntime::restoreSuspendOverrideMapFromPayload(const GameSuspendPayload&)` is an already-decoded, OverrideMap-specific facade. It does not decode storage bytes or compose the Game-prefix/world-table/Script/EventText/Result/OverrideMap restore sequence. Sections 11.18–11.19 record the existing decoder and the absence of a production coordinator.

**Conclusion:** the narrow API contract is confirmed: the current SDL lifecycle has neither a payload source nor a Game-state restore owner to call. The correct next step remains obtaining the production outer-suspend storage/read owner, native resume dispatcher and real Game/Scene owner/binding. Do not add a synthetic host or attach restore to SDL foreground surface restoration.

Exact-SHA GitHub Actions [#2704](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49282464881) completed **success** for this same main SHA in all three jobs: `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. This validates the current portable code/tests; it does not supply the missing production integration owner.


### 11.21 Portable two-phase resume composition — exact-SHA CI #2823 passed

**Implementation added:** `core/engine/game_suspend_resume_coordinator.hpp` composes the existing decoded-payload projections into a single bounded `GameEngineRuntime` restore operation. This closes the missing *portable composition* identified in section 11.19; it does not create the absent production byte reader, native resume dispatcher, or concrete `GameEngineHost`.

- `prepareGameSuspendResumeBeforeGameStart(runtime, payload)` validates and owns a copy of the decoded payload and 47-word Game prefix, then applies only the two confirmed pre-`GameStart(true)` fields: Game +0xA7E0 and +0xA844. The returned plan carries the same payload through the required native boundary.
- The caller must execute the real `GameStart(true)` / `LoadMapData(true)` sequence and provide the complete initialized BASE_DATA image from that pass. `restoreGameSuspendAfterGameStart(runtime, plan, initializedBaseDataAfterMapLoad)` then stages the `MapRouteRuntime` and Game globals, restoring STATE_DATA, the 35 persisted BASE_DATA words per row while preserving the ten map-initialized unsaved words, and all ARMY_DATA rows.
- The post-GameStart phase applies the currently owned Game prefix fields, including the ten `Game +0xA854` result-history words (the prefix adapter previously decoded those ten words but did not publish them). It restores the mapped Script ranges into the existing Script snapshot, restores non-18 EventText records, and runs the existing selector-ordered OverrideMap replay against the staged world, including the sorted-base refresh. Process 18 instead returns the existing Result projection and does not alter EventText/OverrideMap.
- The five camera auxiliary words are preserved as raw words in the result. They are not written into guessed camera fields. Result fields without an existing owner likewise remain a returned projection rather than fabricated Game state.
- The operation rejects unavailable Script state, unsupported scenario replay, and mapReWrite outcomes that still require an external texture owner or an unprojected selector effect. These failures occur before publishing staged Game globals, Script/EventText state, OverrideMap state, or world tables. A texture-request test verifies that the transaction does not partially publish its staged changes.
- Native regression coverage: `tests/cpp/test_game_suspend_resume_coordinator.cpp` has four groups for non-18 composition, process-18 tail separation, unbound texture-request rollback, and missing Script-owner rejection. The existing scalar prefix, world-table, Script and EventText adapter suites also pass locally. Exact-SHA GitHub Actions #2823 for `537342ae22f649c9de3b595640163a4fb2aa834d` passed all three jobs: `python-tests`, `native-progression-tests` (including the coordinator build/run steps), and `sdl3-platform-build`.

**Integration boundary remains open:** the coordinator accepts an already-decoded `GameSuspendPayload`; it intentionally does not read a made-up file, create a synthetic host, invoke `GameStart(true)`, or guess when native resume occurs. The application still needs the actual outer-suspend byte owner, native dispatcher, real Game/Scene owner and initialized post-map BASE_DATA source. No live original-device run or production resume is claimed.


### 11.22 Strict post-map resume preflight — exact-SHA CI #2829 passed

**Implementation:** `restoreGameSuspendAfterGameStart()` no longer accepts a caller-provided `CompleteNativeBaseDataSnapshot`. It obtains the baseline directly from `runtime.mapRuntime()` using `hasNativeBaseDataSnapshot()` and `copyNativeBaseDataSnapshot()`. This prevents a caller from supplying a fabricated empty or unrelated BASE_DATA image while the portable runtime has no map-load owner.

- Before reading or staging the world tables, the coordinator requires `runtime.state().mapIndexA7E0` and `processSelector` to still match the values committed by the pre-GameStart plan. Selector drift returns `resume_selector_mismatch`.
- If the live MapRouteRuntime has no complete native BASE_DATA image, the operation returns `map_baseline_unavailable` before publishing Script, EventText, Game globals, OverrideMap state, or world tables.
- The negative tests cover missing baseline, map-index drift and process-selector drift. The texture-request failure test now captures the complete 100-record BASE_DATA snapshot before restore and verifies the exported snapshot is byte-identical afterwards. The missing Script-owner test verifies the already-loaded map baseline remains present while no save data is published.
- The test fixture imports its BASE_DATA snapshot through `MapRouteRuntime::restoreNativeBaseDataSnapshot()`, mirroring the actual runtime owner API. It is a synthetic fixture, not evidence of a live iOS map-load or native resume session.
- Exact-SHA GitHub Actions #2829 passed `native-progression-tests`, `python-tests` and `sdl3-platform-build`.

### 11.23 Little-endian byte-buffer entry point — exact-SHA CI #2833 passed

**Implementation:** an overload of `prepareGameSuspendResumeBeforeGameStart()` now accepts `const std::uint8_t* + byteCount` and delegates directly to the existing `GameSuspendPayload::decodeLittleEndianBytes()`; no second codec or custom payload layout was added.

- A valid buffer is decoded by the existing little-endian codec and enters the same Game-prefix preflight and plan creation path as a decoded `GameSuspendPayload`. The plan retains the exact decoded word sequence.
- Invalid input returns `GameSuspendResumePrepareStatus::invalid_payload_bytes` and preserves the exact `GameSuspendPayloadError` (including `byte_count_not_word_aligned` and `null_source`). Tests compare the initial map/process state before and after each failure.
- The end-to-end byte-path regression proceeds through the pre-GameStart plan, `GameStart(true)`, and the post-GameStart coordinator, then checks world-table restore, OverrideMap result presence and `Game +0xA854` history.
- Exact-SHA GitHub Actions #2833 passed all three jobs: `native-progression-tests`, `python-tests`, and `sdl3-platform-build`.

**Boundary:** this API accepts already-obtained bytes; it does not open a file, choose a persistence path, discover an undocumented storage owner, or dispatch native resume. Those remain the responsibility of the actual production owner when available.


### 11.24 GameApplication now exposes the two-phase restore bridge — exact-SHA CI #2839 passed

**Implementation:** `platform/sdl3/GameApplication` now exposes two explicit methods over the `GameEngineRuntime` it already owns:

- `prepareOuterSuspendResume(const std::uint8_t* littleEndianBytes, std::size_t byteCount)` delegates to `prepareGameSuspendResumeBeforeGameStart(gameRuntime_, bytes, byteCount)`. It consumes bytes supplied by an external persistence owner, decodes them through the existing little-endian payload codec, and applies the pre-GameStart Game +0xA7E0/+0xA844 prefix on the application's own runtime.
- The caller retains the returned `GameSuspendResumePlan`, runs the actual native `GameStart(true)` / `LoadMapData(true)` lifecycle, and ensures the real post-map BASE_DATA image has been imported into `app.gameRuntime().mapRuntime()`.
- `restoreOuterSuspendResumeAfterGameStart(plan)` delegates to `restoreGameSuspendAfterGameStart(gameRuntime_, plan)`, completing restore against the same application-owned runtime. The coordinator itself verifies the prepared selectors and reads the BASE_DATA baseline from that runtime; no caller-supplied array can substitute for the map-load owner.

**Regression coverage:** `tests/cpp/test_game_application.cpp` now contains:
- a two-phase application test that supplies little-endian bytes, observes the pre-phase selectors, performs the portable `applyNativeGameStart(true)` transition, and completes world/Game/OverrideMap restoration through the `GameApplication` API;
- a malformed three-byte input test that verifies the codec error is preserved and the application's initial map/process state is unchanged.

The map-load BASE_DATA image in the application test is explicitly installed through `MapRouteRuntime::restoreNativeBaseDataSnapshot()` as a test fixture. It is not a real native map-load capture and does not prove a production resume caller exists.

Exact-SHA GitHub Actions [#2839](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49640090677) passed `native-progression-tests`, `python-tests`, and `sdl3-platform-build`, including SDL3 platform event and game-host integration tests.

**Still open:** the repository has no production reader for the outer-suspend bytes and no native resume dispatcher/Scene::Game owner that invokes these two methods in the correct lifecycle window. Those are the only missing invocation/ownership boundary for this coordinator; do not invent a save filename, storage path, resume event, or synthetic native host.


### 11.25 GameApplication owns the pending resume session — exact-SHA CI #2847 passed

**Implementation:** `GameApplication` now owns the `GameSuspendResumePlan` between the two native lifecycle phases.

- `prepareOuterSuspendResume(bytes,size)` rejects a second prepare while `pendingOuterSuspendResumePlan_` is populated, using `GameSuspendResumePrepareStatus::resume_plan_already_pending`. On successful first preparation, it stores the decoded plan inside the application instance.
- `restoreOuterSuspendResumeAfterGameStart()` no longer accepts a plan parameter. It always resumes the plan belonging to that same `GameApplication` and `GameEngineRuntime`. With no pending plan it returns `resume_plan_unavailable`; after success it clears the pending plan so it cannot be consumed twice.
- If the post-GameStart phase fails (for example, because the actual post-map BASE_DATA snapshot is not yet available), the plan remains pending. The caller can finish the real map-load/import step and retry without rereading/redecoding bytes or reconstructing a plan. The test verifies this exact refusal → map-load baseline import → retry → success sequence.
- A duplicate prepare is tested as a no-op on the existing pending session; it does not overwrite the plan or reapply selectors. A successful restore consumes the plan once; a second restore reports `resume_plan_unavailable`.
- Malformed bytes still return the exact existing codec error and do not mutate Game globals or create a pending plan.

Exact-SHA GitHub Actions [#2847](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49641390538) passed `native-progression-tests`, `python-tests`, and `sdl3-platform-build`, including the SDL3 application test target.

**Boundary unchanged:** this improves ownership/order inside the portable application but does not create the external suspend byte reader or native `Scene::Game` resume dispatcher. The caller still owns obtaining bytes and performing the real `GameStart(true)` / `LoadMapData(true)` lifecycle between these methods.


## 11.26 Original outer-suspend preference owner and native resume boundary — paired ARMv6/ARMv7

**Status: Confirmed in both executable slices.** The original outer Game suspend payload is not read from a disk file. The native save path wraps the serialized integer vector in an `NSData` object and stores it in `NSUserDefaults`. The two strings ending in `.dat` are preference keys.

### Save: integer vector → NSData → NSUserDefaults

`Scene::Game::suspendSave(bool)` selects the key by testing `Game +0xA7E4`:

- `Game +0xA7E4 == 0`: `story_suspend_data.dat`.
- `Game +0xA7E4 != 0`: `free_suspend_data.dat`.

It then creates the NSData value with `alloc` / `initWithBytes:length:`, gets `NSUserDefaults standardUserDefaults`, calls `setObject:forKey:`, and calls `synchronize`.

| Save operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendSave(bool)` entry | `0x2BBAC` | `0x2CAEC` |
| Test `Game +0xA7E4` and select key | `0x2C78C–0x2C7B4` | `0x2D6CC–0x2D6F4` |
| `NSData alloc` | `0x2C7DC` | `0x2D71C` |
| `initWithBytes:length:` | `0x2C810` | `0x2D750` |
| `NSUserDefaults standardUserDefaults` | `0x2C838` | `0x2D778` |
| `setObject:forKey:` | `0x2C84C` | `0x2D78C` |
| `synchronize` | `0x2C874` | `0x2D7B4` |

The Objective-C selector references resolve to those method names in both slices. The selected `.dat` string is passed as the preference key; no filesystem open/write call is involved in this sequence.

### Load: NSUserDefaults → NSData.bytes → native restore

`Scene::Game::suspendLoad()` tests the same `Game +0xA7E4`, gets `NSUserDefaults standardUserDefaults`, calls `dataForKey:`, and obtains `NSData.bytes`. The nil-data branch exits the payload restore path rather than fabricating a buffer.

| Load operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `suspendLoad()` entry | `0x389E8` | `0x39BB8` |
| Test selector and choose preference key | `0x38A38–0x38A58` | `0x39C04–0x39C28` |
| `NSUserDefaults standardUserDefaults` | `0x38A78` | `0x39C44` |
| `dataForKey:` | `0x38A88` | `0x39C58` |
| `NSData.bytes` | `0x38A9C` | `0x39C6C` |
| Load payload word 2 / restore `Game +0xA7E0` | `0x38AA8–0x38AB4` | `0x39C78–0x39C84` |
| Call `GameStart(true)` | `0x38AE0` | `0x39CB0` |

The NSData byte buffer is therefore the exact source for the already-recovered little-endian word stream. The original storage owner and key choice are no longer unknown; the physical location chosen internally by NSUserDefaults is not exposed by this native call sequence and must not be replaced with a guessed application file path.

### OS background/foreground is not Game suspend-load

The UIApplication lifecycle sends `suspend` / `resume` to the EAGL view. Those view methods call only the Manager pause/audio operations:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `applicationDidBecomeActive:` entry | `0x31D4` | `0x3A3C` |
| AppDelegate sends view selector `resume` | `0x3250` | `0x3AB8` |
| `-[EAGLView resume]` entry / Manager call | `0x43D0 / 0x4408` | `0x4C68 / 0x4CA0` |
| `Manager::resume()` entry | `0xE0E10` | `0xE2C10` |
| `applicationWillResignActive:` entry | `0x33C4` | `0x3C2C` |
| AppDelegate sends view selector `suspend` | `0x3430` | `0x3C98` |
| `-[EAGLView suspend]` entry / Manager call | `0x4388 / 0x43C0` | `0x4C20 / 0x4C58` |
| `Manager::suspend()` entry | `0xDF778` | `0xE1554` |

In both architectures `Manager::suspend()` clears sound effects, stops BackgroundMusic when present, and sets `Manager +0x40 = 1`. `Manager::resume()` reloads sound effects, resumes BackgroundMusic when present, and sets `Manager +0x40 = 0`. Neither method calls `Scene::Game::suspendLoad()` or reads the outer NSData preference.

### Explicit Game-resume scene path

The actual Game-resume route is distinct. `Manager::startResumeGame(int)` stores its mode and requests scene ID 4 (`setNextScene(4))):

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Manager::startResumeGame(int)` | `0xE000C` | `0xE1E0C` |
| `Scene::Game::startResumeGame(int)` | `0x3A674` | `0x3B8CC` |
| `GameSceneInit()` | `0x3A6B0` | `0x3B908` |
| `createTexture()` | `0x3A6B8` | `0x3B910` |
| `suspendLoad()` | `0x3A6C0` | `0x3B918` |
| `clearSuspendSaveData()` | `0x3A6C8` | `0x3B920` |

Thus the native Game-resume sequence selects the scene, initializes Game and textures, loads the saved NSData through NSUserDefaults, and then calls `clearSuspendSaveData()`. The caller that presents or triggers the Manager resume choice is not identified by this bounded trace and remains Open; the native resume method and its scene-4 route are confirmed.

### Portable implementation boundary — corrected wording

**Correction:** the earlier description that the original outer-suspend storage owner was unknown is too broad. The original binary storage contract is now confirmed: preference-keyed NSData in NSUserDefaults, selected by `Game +0xA7E4`. What remains absent from this portable C++ repository is the preference-data adapter for those keys and the explicit menu/scene dispatcher that invokes the existing two-phase `GameApplication` session at the real Game-resume point. The reduced archive contains the compiled Mach-O and resources, not the original Objective-C/C++ source or native binding layer.

Do not turn the `.dat` key strings into file paths. Do not bind Game resume to SDL foreground/surface restoration. The portable next step is an injected data-preference interface with the two confirmed keys; a concrete platform backend and the explicit scene-resume dispatcher remain separate integration work.



## 11.27 Portable preference-data read seam — exact-SHA CI #49785326616 passed

The first production-shaped storage boundary has now been added without inventing a filesystem layout or depending on Foundation inside the engine.

### Platform-neutral contract

`core/engine/game_suspend_preference_store.hpp` defines the native modes `story = 0` and `free_map = 1`, the exact keys `story_suspend_data.dat` / `free_suspend_data.dat`, and `GameSuspendPreferenceDataStore::readDataForKey(key)`. The read result distinguishes `found`, `not_found`, and `failure` and carries raw NSData-equivalent bytes. An unsupported enum value maps to an empty key.

This interface models the observed NSUserDefaults key/value boundary. It intentionally does not convert the key into a path and does not provide a concrete backend.

### Application-owned prepare flow

`GameApplication::prepareOuterSuspendResumeFromPreferences(store, mode)`:

1. Refuses the operation before reading storage when an application-owned resume plan is already pending.
2. Selects the exact Story/Free native key.
3. Sets the Game +0xA7E4 mode owner before reading, matching `Scene::Game::startResumeGame(int)` mode selection before `suspendLoad()`.
4. Calls the injected `readDataForKey` and distinguishes a missing preference from storage failure (including a thrown exception).
5. Passes found bytes through the existing little-endian decoder and two-phase coordinator. Only a successfully prepared plan becomes the application's pending plan; codec failures preserve their exact `GameSuspendPayloadError`.

The method is a prepare seam, not a complete native resume dispatcher: the actual map/GameStart lifecycle and post-map baseline must still occur before `restoreOuterSuspendResumeAfterGameStart()`.

### Regression coverage and verification

Three additional GameApplication test groups cover exact Story/Free key choice and mode field; missing key, read failure and malformed byte payload; and refusal to read/change mode while a previous resume plan is pending.

Exact-SHA GitHub Actions [#49785326616](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49785326616) completed **success** for `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. The latter builds the SDL3 adapter and runs the GameApplication integration test executable.

**Still Open:** no concrete platform implementation of `GameSuspendPreferenceDataStore` is wired yet, and no UI/menu caller has been connected to `Manager::startResumeGame(int)`. The original native Manager scene-4 transition carries the mode into Game scene creation; implementing that Manager-to-Game callback is the next bounded action. Do not equate this with OS foreground restoration.



## 11.28 ManagerRuntime models the native resume transition and mode handoff — exact-SHA CI #49785919887 passed

The portable outer Manager now has an explicit entry for the confirmed native `Manager::startResumeGame(int)` operation.

### Implemented contract

`ManagerRuntime::startResumeGame(resumeMode)` accepts the two native modes only:

- `0`: Story.
- `1`: Free Map.

For an accepted request it sets the pending scene ID to the confirmed Game scene ID `4` and retains the mode as `pendingGameResumeMode()`. The transition host receives the `ManagerRuntime&` during `startChangeScene(manager, 4)`, so the Game-scene factory can inspect or explicitly take the saved mode through `consumePendingGameResumeMode()`. The mode is not implicitly discarded when the generic pending-scene flag is cleared.

A normal `requestSceneChange(sceneId)` clears unconsumed resume metadata first. Invalid modes are rejected without replacing an already pending generic scene request.

This corresponds to the original native Manager entry in both slices: it writes the argument to Manager +0x44, writes byte 1 at Manager +0x41, then calls `setNextScene(4)`. Exact entry addresses: ARMv7 `0xE000C`, ARMv6 `0xE1E0C`. The two-phase Game restore remains a separate Game-scene responsibility.

### Tests and verification

Two new ManagerRuntime groups test both mode values through the scene-4 transition callback, explicit mode consumption, invalid-mode rejection, and clearing stale mode when a subsequent ordinary scene transition is requested. The suite now reports 9 ManagerRuntime groups.

Exact-SHA GitHub Actions [#49785919887](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49785919887) completed **success** for `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. The ManagerRuntime build and test steps both passed.

**Still Open:** the ManagerRuntime host interface now exposes the native mode to the Game-scene transition owner, but no concrete scene factory/menu caller is wired to automatically call `GameApplication::prepareOuterSuspendResumeFromPreferences()`, run the real GameStart/map-load, and finish the post-map transaction. The preference-data backend is still injected. No UI action or production map loader is claimed.



## 11.29 Manager resume callback is consumed by the GameApplication prepare bridge — exact-SHA CI #49786979298 passed

The scene-start owner now has an application-level entry point that takes its mode directly from the pending native Manager request, rather than asking a caller to repeat Story/Free selection.

### Implemented bridge

`GameApplication::prepareOuterSuspendResumeFromManagerRequest(manager, preferenceStore)`:

- Requires a pending `ManagerRuntime::startResumeGame(int)` mode. With no pending mode it returns `manager_resume_request_unavailable` and does not touch the preference store.
- Accepts only the native mode values 0 (Story) and 1 (Free Map); other values are rejected.
- Converts the pending integer to the typed `GameSuspendResumeMode` and calls the existing `prepareOuterSuspendResumeFromPreferences()`.
- Returns the typed mode and selected preference key alongside the exact underlying prepare/codec result.
- Does not consume the Manager mode itself. The scene-transition owner acknowledges the handoff only after successful preparation by calling `consumePendingGameResumeMode()`.

This permits a resume-aware `ManagerRuntimeHost::startGameResumeScene(manager, 4, mode)` override to call the GameApplication bridge while the Manager's mode is still present, then explicitly consume it on success. The base callback remains backward-compatible and delegates to `startChangeScene`; the repository still has no concrete production scene factory overriding it.

### Regression coverage

Two GameApplication groups cover both pending Manager modes, exact native key selection, Game +0xA7E4 assignment and explicit mode acknowledgement, plus refusal when no Manager resume request exists. The GameApplication suite now reports 30 groups.

Exact-SHA GitHub Actions [#49786979298](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49786979298) completed **success** for `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. Earlier typed Manager callback coverage passed under [#49786505730](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49786505730).

**Still Open:** no concrete `ManagerRuntimeHost` implementation in the repository overrides `startGameResumeScene` to invoke this bridge; no real Story/Free Game scene factory or platform NSUserDefaults provider is present. The original GameSceneInit/createTexture/GameStart/map-load ordering and post-map BASE_DATA import still need their production owner. No playable resume is claimed.



## 11.30 End-to-end Manager callback → GameApplication preference prepare regression — exact-SHA CI #49791902432 passed

The SDL3 GameApplication test executable now exercises the combined callback and application-preparation seam instead of testing those two contracts only in isolation.

A test-only resume-aware `ManagerRuntimeHost` overrides `startGameResumeScene(manager, sceneId, mode)`. During the callback it:

1. Calls `GameApplication::prepareOuterSuspendResumeFromManagerRequest(manager, preferenceStore)`.
2. Verifies that the pending Manager mode selects the matching Story/Free preference key and produces the application-owned pending plan.
3. Calls `consumePendingGameResumeMode()` only after the application prepare result is successful.

The test runs both native modes through `GameApplication::manager().startResumeGame(mode)` and `runFrame()`. It verifies scene ID 4, callback-before-Game-update order, the exact Story/Free key, Game +0xA7E4 mode, a retained application resume plan, and one explicit Manager mode acknowledgement. The application suite now reports 31 groups.

Exact-SHA GitHub Actions [#49791902432](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49791902432) completed **success** for `native-progression-tests`, `python-tests`, and `sdl3-platform-build`; the latter built the adapter and ran the combined GameApplication host integration tests.

**Scope:** the callback implementation in this test is a regression fixture, not a production scene factory. The repository still has no concrete production `ManagerRuntimeHost` override, native Story/Free map loader or NSUserDefaults backend. This verifies the seam and its ordering, not a live/native resume.



## 11.31 Native clearSuspendSaveData removal semantics — paired ARMv6/ARMv7

**Status: Confirmed in both executable slices.** `Scene::Game::clearSuspendSaveData()` removes the same mode-selected NSUserDefaults key that `suspendLoad()` reads, then synchronizes the defaults store. The operation is not a filesystem delete.

### Key selection and Objective-C messages

The method reads `Game +0xA7E4` and selects:

- zero: `story_suspend_data.dat`;
- nonzero: `free_suspend_data.dat`.

It then executes the following message sequence:

1. `[NSUserDefaults standardUserDefaults]`;
2. `[defaults removeObjectForKey:selectedKey]`;
3. `[NSUserDefaults standardUserDefaults]` again;
4. `[defaults synchronize]`.

The selector references resolve directly in each architecture:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `clearSuspendSaveData()` entry | `0x14C6C` | `0x15730` |
| Read mode `Game +0xA7E4` | `0x14C74–0x14C78` | `0x15738–0x1573C` |
| `standardUserDefaults` selector ref | `0x10043C` | `0x10243C` |
| `removeObjectForKey:` selector ref | `0x1005C8` | `0x1025C8` |
| `synchronize` selector ref | `0x100434` | `0x102434` |
| First `objc_msgSend` | `0x14CB0` | `0x15774` |
| Remove-key `objc_msgSend` | `0x14CC0` | `0x15784` |
| Second `standardUserDefaults` `objc_msgSend` | `0x14CCC` | `0x15790` |
| Synchronize `objc_msgSend` | `0x14CD8` | `0x1579C` |

The method is `void`; it does not inspect the BOOL returned by `synchronize`. No error branch or filesystem API is present in this routine. The native observable contract is therefore remove the selected preference object, call synchronize, and continue; synchronization failure is not surfaced to its caller.

### Exact call order in Game resume

The scene method invokes the clear routine unconditionally immediately after `suspendLoad()` returns:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Game::startResumeGame(int)` entry | `0x3A674` | `0x3B8CC` |
| `GameSceneInit()` | `0x3A6B0` | `0x3B908` |
| `createTexture()` | `0x3A6B8` | `0x3B910` |
| `suspendLoad()` | `0x3A6C0` | `0x3B918` |
| `clearSuspendSaveData()` | `0x3A6C8` | `0x3B920` |

There is no conditional branch or success-result test between the return from `suspendLoad()` and the call to `clearSuspendSaveData()`. The clear is not deferred to a later menu action. It follows the complete synchronous native load routine in the same Game-scene startup call.

### Portable implementation consequence

The portable coordinator exposes explicit failures that the original void native path does not surface. To avoid destroying a valid saved payload when a post-map preflight/restore fails and remains retryable, the port will retain the key through prepare and the post-GameStart phase, then issue the key removal only after the two-phase restore reports success. This is a deliberate failure-safe policy around the native successful-path order, not a claim that the original checks the restore result.

The injected preference boundary must therefore grow a key-removal operation matching `removeObjectForKey:` plus `synchronize`. Raw-byte preparation without a preference key remains a decoder-only seam and cannot clear storage. No concrete Foundation or filesystem backend is introduced here.



## 11.32 Preference-backed restore clears the native key only after successful post-map commit — exact-SHA CI #49801680263 passed

The injected preference owner now models both native removal messages, and the application ties them to the completion boundary of its two-phase restore.

### Store contract

`GameSuspendPreferenceDataStore` now exposes three native operations:

- `readDataForKey(key)` → `NSData.bytes`, preserving the existing found/not-found/failure distinction;
- `removeObjectForKey(key)` → removal of the selected preference object;
- `synchronize()` → the native synchronization BOOL.

The interface keeps removal and synchronization separate so their order is visible and testable. The synchronization result is returned to the adapter but ignored by `GameApplication`, matching the original void `clearSuspendSaveData()` routine.

### Application ordering and ownership

After a successful preference-backed prepare, `GameApplication` retains a non-owning reference to that same store and the exact selected static key. The store must remain alive while the application holds this pending preference-backed resume session.

`restoreOuterSuspendResumeAfterGameStart()` first invokes `restoreGameSuspendAfterGameStart()`. Only when the coordinator returns success does the application call:

1. `removeObjectForKey(savedKey)`;
2. `synchronize()`;
3. clear the retained store/key and consume the pending plan.

If post-map preflight or staged restore fails, the method keeps the pending plan, store reference and key. A later retry can finish after the actual MapRouteRuntime BASE_DATA baseline is installed. The raw-byte prepare entry point has no preference owner/key and therefore does not perform storage deletion.

This is failure-safe for the portable coordinator: the original native call site invokes clear unconditionally after its void `suspendLoad()`, but the portable implementation has explicit post-map failure states and retry semantics that must not discard the only saved copy before a successful commit.

### Regression coverage and verification

One new GameApplication group runs both Story and Free modes. It checks that prepare performs no removal; a `map_baseline_unavailable` post-phase leaves storage untouched and retains the plan; after importing the BASE_DATA baseline, a successful retry removes the exact selected key and synchronizes exactly once. The test deliberately returns `false` from the fake synchronize call and verifies that the application still completes, matching native behavior. A second restore cannot clear the same key again. The GameApplication suite now reports 32 groups.

Exact-SHA GitHub Actions [#49801680263](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49801680263) completed **success** for `native-progression-tests`, `python-tests`, and `sdl3-platform-build`, including the GameApplication host integration executable.

**Still Open:** no concrete Foundation/NSUserDefaults adapter exists yet, and no production Game-scene factory calls the Manager→GameApplication bridge. No file path has been invented.



## 11.33 Concrete Apple NSUserDefaults provider — exact-SHA CI #49802599549 passed

The preference-data contract now has a concrete Apple Foundation implementation without exposing Objective-C types to the engine or SDL-independent interfaces.

### Adapter and ownership boundary

New files:

- `platform/apple/nsuserdefaults_game_suspend_store.hpp` declares `platform::apple::NSUserDefaultsGameSuspendPreferenceDataStore`, implementing the portable `GameSuspendPreferenceDataStore`.
- `platform/apple/nsuserdefaults_game_suspend_store.mm` implements it with Foundation:
  - `readDataForKey(key)`: convert the exact UTF-8 preference key to NSString, call `NSUserDefaults standardUserDefaults`, then `dataForKey:`; return `not_found` for nil and copy `NSData.bytes` losslessly into the portable byte vector for a found NSData value.
  - `removeObjectForKey(key)`: send the matching NSUserDefaults removal message.
  - `synchronize()`: return the Foundation BOOL. The portable GameApplication deliberately ignores this value to mirror the original void clear routine.
- The concrete implementation is compiled with Objective-C++/ARC only under `APPLE`. `CMakeLists.txt` creates `hnr_apple_game_suspend_store`, links Foundation, and links the provider into `hnr_sdl3_platform` on Apple. The portable contract itself remains ordinary C++17.

The adapter does not treat the native `.dat` keys as paths. It accesses the NSUserDefaults object store directly.

### Native Foundation test

`tests/apple/test_nsuserdefaults_game_suspend_store.mm` creates a unique temporary preference key, writes a real NSData value, and verifies the adapter returns the exact byte stream including embedded `0x00`, `0x80` and `0xFF`. It then removes that key, synchronizes, and confirms a subsequent read returns `not_found`.

The workflow adds a separate `macos-latest` job that configures CMake, builds the Objective-C++ provider and its test executable, then runs the Foundation test through CTest.

Exact-SHA GitHub Actions [#49802599549](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49802599549) completed **success** for all four jobs: `apple-foundation-preference-store`, `native-progression-tests`, `python-tests`, and `sdl3-platform-build`. The real Apple Foundation adapter compiled and its NSData read/removal test passed.

**Still Open:** no concrete production `ManagerRuntimeHost::startGameResumeScene` override or Story/Free Game scene factory exists in the portable source tree. The new Foundation provider can now be supplied to the already-tested application prepare bridge, but it does not invent the missing native GameSceneInit/createTexture/GameStart/map-load owner.



## 11.34 Lifetime-safe preference-store ownership in GameApplication — Linux checks passed; Apple job pending

The injected preference API now has owning overloads for scene/application composition.

### Owning overloads

`GameApplication` provides `shared_ptr<GameSuspendPreferenceDataStore>` overloads for:

- `prepareOuterSuspendResumeFromPreferences(store, mode)`;
- `prepareOuterSuspendResumeFromManagerRequest(manager, store)`.

The Manager overload still reads the pending native 0/1 mode and delegates to the same Story/Free key selection. The underlying reference overload performs the byte read and coordinator prepare; after that succeeds, the owning overload stores a shared owner alongside the selected key and raw dispatch pointer.

The retained owner remains alive across a failed post-map preflight and any later retry. After successful coordinator commit, the application performs `removeObjectForKey` and `synchronize`, clears the selected key/pointer, and releases the shared owner. A null shared store returns the explicit `preference_store_unavailable` status. The reference overload remains available for caller-managed lifetimes; callers using it must keep their store alive until the pending session is consumed or abandoned.

### Regression test

A new GameApplication group passes a shared fake store through the Manager-mode prepare overload, releases the caller's shared pointer, and proves the store remains alive while the application plan is pending. A missing BASE_DATA baseline triggers a failed post-map attempt while the store remains alive. After importing the map baseline, a successful retry clears the key and releases the final shared owner. The test also covers null shared-store rejection. The GameApplication suite now reports 33 groups.

Commit `bfe666549c1a6477b976caefcb61f770b8ffcc5f` is on `main`. Exact-SHA Actions run [#49803213737](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49803213737) has passed `native-progression-tests`, `python-tests`, and `sdl3-platform-build`; its `apple-foundation-preference-store` job remains **queued**, so this is not yet a full four-job verified checkpoint.



## 11.35 Application-owned Apple suspend provider and Manager resume entry point — exact-SHA CI pending at write time

The Apple preference backend is now part of normal Apple GameApplication composition instead of being only an externally constructed test helper.

### Constructor/factory ownership

`GameApplication` accepts an optional `shared_ptr<GameSuspendPreferenceDataStore>` in both its direct constructor and `createFromFreeMapFile()`. The application retains it as `configuredGameSuspendPreferenceStore_`.

When compiled for Apple, the constructor checks this owner and, if none was injected, calls `apple::makeNSUserDefaultsGameSuspendPreferenceDataStore()`. This uses the tested Foundation implementation and does not add Objective-C types to the portable application header. Non-Apple hosts can inject their own store; if none is present, the Manager resume prepare path returns `preference_store_unavailable` without consuming the Manager's pending mode.

### Manager callback use

A new overload `prepareOuterSuspendResumeFromManagerRequest(manager)` uses the application's retained provider. Its existing shared-owner overload still keeps the provider alive through post-map failures and retries, and key removal occurs only after successful coordinator restore. The application-created store remains alive for future resume requests as well.

The GameApplication Manager callback regression now creates a shared store, passes it to the application constructor, and has the host call the no-store-argument Manager prepare overload. It verifies both Story and Free Map keys and explicit Manager mode acknowledgement. A platform-specific regression ensures Apple auto-creates the provider; a Linux-only regression ensures missing-provider failure remains explicit. The portable suite reports 35 GameApplication groups on either platform.

### Apple Clang warning and test split correction

The first macOS attempt to compile the full GameApplication test target exposed an existing `-Wunused-lambda-capture` promoted to an error by `-Werror`: `teamForState` was captured but not referenced by the local `createRouteArmy` lambda in `core/game/map_route_runtime.hpp` near line 2372. The capture was removed; the helper's body and dataflow are unchanged. The non-Apple test that expects no automatic provider is now excluded from Apple builds and replaced by an Apple auto-provider assertion.

Exact-SHA Actions [#49818233333](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49818233333) is running for code SHA `e57360d59519b776e5118fc77bda961e32c34e36`; at this documentation write, Python passed, native and SDL3 were running, and the Apple job was queued. Record success only after all four jobs complete.

**Still Open:** no concrete production `ManagerRuntimeHost::startGameResumeScene` / Story-Free scene factory or actual GameSceneInit/createTexture/GameStart/map-load owner exists in the source tree. The new application-owned preference route is callable by such a future owner, but it is not itself a live resume flow.

