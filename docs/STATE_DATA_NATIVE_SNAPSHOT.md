# Complete native STATE_DATA raw snapshot

Last updated: 2026-12-11

## Native record contract

The in-memory STATE_DATA image contains four consecutive faction records, each 0xAC bytes. The portable representation is:

- NativeStateDataRecord = std::array<std::uint8_t, 0xAC>
- NativeStateDataSnapshot = std::array<NativeStateDataRecord, 4>

The record is retained as bytes, not reconstructed from a C++ mirror struct. core/game/state_data_native_snapshot.hpp provides explicit little-endian 32-bit accessors using byte operations and memcpy bit reinterpretation. Compile-time assertions lock the record size and four-record count; no compiler padding or host layout is involved.

This full in-memory image is separate from the existing 40-word (0xA0-byte) StateDataSuspendRecord and its cursor-relative four-state suspend adapter. The raw image contains additional words not represented by the suspend format.

## Decoded offsets used by the current runtime

| Native offset | Current projection | Width |
|---:|---|---:|
| +0x00 | team index | int32 |
| +0x04 | main/head base index | int32 |
| +0x08 | Bomb target BASE_DATA index | int32 |
| +0x0C | Bomb variant index | int32 |
| +0x10 | Field-HQ target BASE_DATA index | int32 |
| +0x14 | General/character ID (`m_generalDat` row index; passed to `ItemUsed::show`) | int32 |\n| +0x18 | AI/manual selected inventory-slot override | int32 |
| +0x1C | item target BASE_DATA index | int32 |
| +0x20 | opaque word | int32 |
| +0x24 | AI item-use cooldown | int32 |
| +0x28..+0x3B | five exact inventory item IDs (-1 = empty) | 5 × int32 |
| +0x3C..+0x63 | ten effect-counter words | 10 × int32 |
| +0x64..+0x83 | per-state base-type counters | 8 × int32 |
| +0x84..+0xAB | per-category item-use counters (categories 0..9) | 10 × int32 |

Within the ten words at +0x3C:

- [0..4] are the five process-pass counters exposed by StateDataRuntime.
- [7] is the logical-turn Bomb duration.
- [8] is the logical-turn temporary Field-HQ duration.
- [5], [6] and [9] are retained from the raw backing and are not changed by the current projection.

The ten words at +0x84..+0xAB are seeded to 13 by the native STATE_DATA constructor. StateDataRuntime projects these ten counters, reads them from full raw imports, and overlays them on export. The five item IDs at +0x28..+0x38 also have an independent typed projection: fresh Free Map SetFreeItem can install those five words without fabricating the other fields of the 0xAC record. A full raw record remains authoritative when present. The +0x20 word and any fields not listed above remain opaque.

## Import and export behavior

StateDataRuntime::restoreNativeRecordSnapshot() stages all four rows, decodes the known scalar/effect projections and then retains the complete byte image as its raw backing. MapRouteRuntime::restoreNativeStateDataSnapshot() applies that operation to a staged runtime and also imports all eight +0x64 base-type counters for each state into StateBaseTypeCounters. A failed staged import does not replace the live runtime.

StateDataRuntime::copyNativeRecordSnapshot() begins with the retained raw bytes and overlays the represented team/head/general indices, Bomb target/variant, Field-HQ target, five process-pass counters, Bomb slot 7, Field-HQ slot 8, ten +0x84 item-use counters, and five inventory slots when that partial projection has been supplied. MapRouteRuntime::copyNativeStateDataSnapshot() then overlays the eight state-owned base-type counters at +0x64. Unknown and opaque bytes remain unchanged.

The counter ownership rule across the two raw tables is explicit:

- If no full STATE_DATA snapshot has been imported, a BASE_DATA import may seed StateBaseTypeCounters from the decoded BASE_DATA owner/type records.
- Once a full STATE_DATA raw snapshot is imported, its +0x64 counters are authoritative. A later BASE_DATA import must not reconstruct or overwrite them.

## Suspend format is not interchangeable

The raw 0xAC in-memory image does not synthesize a StateDataSuspendRecord. A full raw import leaves the separate suspend-record optionals unavailable until the caller independently restores the corresponding 40-word suspend record/block.

This distinction is covered by the tests: after raw import, hasSuspendRecord() remains false and exportSuspendRecord() reports suspend_record_unavailable. The block-level suspend adapter continues to require the caller's exact current cursor and its existing 40-word-per-state layout; no global suspend offset is invented here.

## Regression coverage and CI

Three additional MapRouteRuntime groups cover:

1. Byte-for-byte import/export of all four 0xAC records, including unprojected words and the +0x64 counter block.
2. Runtime writes overlay only the selected known fields while opaque spans, unused effect slots and trailing words remain identical.
3. STATE_DATA +0x64 counters remain authoritative after a subsequent complete BASE_DATA raw import.

CI run [48784984056](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48784984056) passed on exact source/test SHA 0a3539182d76fcbd43d22448bc6b406bc386191e: 375 native C++ test groups total, including 113 MapRouteRuntime groups, 18 GameEngineRuntime groups and 12 TurnEndFunc/countdown groups; Python 52/52; SDL3 CTest 3/3.

## Integration boundary

This is a lossless, caller-driven snapshot bridge. It does not attach to or capture a live Scene::Game object, implement the native Game/Script owner, or register process 9. BASE_DATA, STATE_DATA and ARMY_DATA snapshots must still be supplied by a real owner. The remaining composition step is to make the three independently importable raw tables one atomic map-world snapshot operation, without pretending that this supplies the still-unmodeled Game globals, Script object or presentation services.


## Atomic map-world snapshot composition

`NativeMapWorldSnapshot` in core/game/map_route_runtime.hpp now combines the complete BASE_DATA, STATE_DATA and ARMY_DATA images. `MapRouteRuntime::restoreNativeMapWorldSnapshot()` imports them through a staged copy of the complete runtime. It requires exactly 30 ARMY_DATA slots before starting, then imports STATE_DATA, BASE_DATA and ARMY_DATA in that order. Importing STATE_DATA first is deliberate: its eight +0x64 type counters remain authoritative when the subsequent BASE_DATA import rebuilds the other base projections.

If any component fails, the staged runtime is discarded and the live MapRouteRuntime remains unchanged. The composite result preserves the component STATE_DATA/BASE_DATA failure status. `copyNativeMapWorldSnapshot()` builds a separate output image and assigns it to the caller only after all three component exports succeed; a missing raw backing cannot partially overwrite caller output. `hasNativeMapWorldSnapshot()` reports whether all three complete tables are present.

Three additional MapRouteRuntime groups verify: (1) exact round-trip of all three raw tables, (2) rollback when an invalid BASE_DATA neighbor is rejected after STATE_DATA has already been staged, and (3) rejection when the runtime does not have exactly 30 army slots plus unchanged output on failed export.

CI run [48785991697](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48785991697) passed on exact source/test SHA `c8a842625c58316d56b75fba21258433252b2d13`: 378 native C++ test groups total, including 116 MapRouteRuntime groups, 18 GameEngineRuntime groups and 12 TurnEndFunc/countdown groups; Python 52/52; SDL3 CTest 3/3.

## Updated integration boundary

The three native map-owned arrays can now be transferred as one atomic raw image, but this still does not attach a live Scene::Game object, import all Game globals or Script object state, or provide every presentation service. The Free Map SDL host now has explicit typed owners for the starting inventory and item-use counters, not a complete native STATE_DATA object.

## General/character ID correction — `STATE_DATA +0x14`

The `+0x14` word is not part of the opaque region. It is the general/character ID: `GENERAL_DATA_TABLE_NOTES.md` proves callers index the 12-row `m_generalDat` table using `STATE_DATA[state] +0x14`; the paired ItemUsed caller census additionally shows this same word is passed as formal argument 4 to `ItemUsed::show`, then forwarded as `getItemMessage` arg0 to select `ItemMessage[min(generalId,7)]`. ARMv7/ARMv6 callsites: ComputerUseItem `0x1A2C4/0x1AF08`, singleTapEndSelectItemBase `0x216C8/0x224A0`, updateItemSelect `0x314DC/0x32588`. Only `+0x18..+0x3B` remain opaque in this span.
