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
| +0x14..+0x3B | opaque/unprojected words | raw bytes |
| +0x3C..+0x63 | ten effect-counter words | 10 × int32 |
| +0x64..+0x83 | per-state base-type counters | 8 × int32 |
| +0x84..+0xAB | trailing unprojected words (the header marks +0x84 as the item-use-counter region) | raw bytes |

Within the ten words at +0x3C:

- [0..4] are the five process-pass counters exposed by StateDataRuntime.
- [7] is the logical-turn Bomb duration.
- [8] is the logical-turn temporary Field-HQ duration.
- [5], [6] and [9] are retained from the raw backing and are not changed by the current projection.

The table describes only the fields currently owned by this runtime layer. An unprojected word remains opaque even if its native offset is known.

## Import and export behavior

StateDataRuntime::restoreNativeRecordSnapshot() stages all four rows, decodes the known scalar/effect projections and then retains the complete byte image as its raw backing. MapRouteRuntime::restoreNativeStateDataSnapshot() applies that operation to a staged runtime and also imports all eight +0x64 base-type counters for each state into StateBaseTypeCounters. A failed staged import does not replace the live runtime.

StateDataRuntime::copyNativeRecordSnapshot() begins with the retained raw bytes and overlays only the fields currently represented by StateDataRuntime: team/head indices, Bomb target/variant, Field-HQ target, five process-pass counters, Bomb slot 7 and Field-HQ slot 8. MapRouteRuntime::copyNativeStateDataSnapshot() then overlays the eight state-owned base-type counters at +0x64. Unknown, AI, inventory, unused effect, item-use and other unprojected bytes remain unchanged.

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
