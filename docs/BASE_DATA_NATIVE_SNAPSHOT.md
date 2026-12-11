# Complete native BASE_DATA raw snapshot

Last updated: 2026-12-11

## Native record contract

The native Game object owns 100 consecutive BASE_DATA records, each exactly `0xB4` bytes. The portable raw representation is `NativeBaseDataRecord = std::array<std::uint8_t, 0xB4>` and `NativeBaseDataSnapshot = std::array<NativeBaseDataRecord, 100>`. This is an opaque byte image, not a C++ mirror struct. The helpers in `core/game/base_data_native_snapshot.hpp` read/write little-endian signed bytes, 32-bit integers, unsigned masks and 32-bit floats using explicit byte operations and `memcpy` bit reinterpretation. No host compiler padding or member alignment is involved.

## Decoded offsets used by the current runtime

| Native offset | Projection | Width |
|---:|---|---:|
| `+0x00` | base type / empty sentinel | signed byte |
| `+0x04` | owner state / neutral `-1` | signed byte |
| `+0x08..+0x1B` | five soldier-count slots | 5 × int32 |
| `+0x1C` | battle attacker STATE_DATA index | int32 |
| `+0x20` | opaque battle word; only its known runtime clear is projected | int32 |
| `+0x24` | turn-end counter used by Fort/Gold Mine/Bombard paths | int32 |
| `+0x28` | selected Cannon target | int32 |
| `+0x30` | Shield duration | int32 |
| `+0x34..+0x43` | four neighbor BASE_DATA indices | 4 × int32 |
| `+0x44..+0x53` | four passability rule values | 4 × int32 |
| `+0x54..+0x63` | four directional army-reservation masks | 4 × uint32 |
| `+0x64..+0x6F` | three ItemDrop reward codes | 3 × int32 |
| `+0x70..+0x7B` | three ItemDrop thresholds | 3 × int32 |
| `+0x7C` | matrix column | int32 |
| `+0x80` | matrix row | int32 |
| `+0x84` | native world X | float32 |
| `+0x88` | native world Y | float32 |
| `+0x8C..+0x9F` | dispatch pool for five state slots | 5 × int32 |
| `+0xA0..+0xB3` | pending-send amount for five state slots | 5 × int32 |

The values above are offsets within the expanded in-memory BASE_DATA record. The original Free Map section's 14-byte BASE_DATA input record is a separate format and is not interchangeable with this raw image.

## Import and export behavior

`MapRouteRuntime::restoreNativeBaseDataSnapshot()` performs a staged import of all 100 records. It validates the fields whose portable projections narrow the raw range (neighbor indices, passability values, item-drop reward codes and thresholds), then restores:

- `BaseRuntimeState`: type, owner, five soldier slots, attacker marker, raw battle word, +0x24/+0x28/+0x30 and the stored matrix/world positions.
- `MapState`: type/owner, neighbor links, passability rules and ItemDrop triples used by existing static-map consumers.
- `DirectionReservationMasks`: all four raw masks.
- `BaseDispatchRuntime`: all five dispatch-pool and pending-send words per base.
- `StateBaseTypeCounters` and the sorted-base cache, rebuilt/refreshed from the imported BASE_DATA owner/type image.

The import commits only after every record and derived runtime projection has succeeded. Invalid projection input leaves the pre-existing runtime unchanged.

`copyNativeBaseDataSnapshot()` starts with the retained original 100×`0xB4` byte image and overlays fields owned by the current runtime projections. This includes all mutable BaseRuntimeState words listed above, the map's static links/rules/item-drop values, reservation masks, dispatch pools and pending-send words. It refuses to export if the raw image has never been imported or a required projection is unknown.

The original raw record remains the source for every unmodelled byte. Bytes and words not represented by the current runtime—including compiler-independent padding or undocumented fields—are not synthesized or zeroed. Matrix/world coordinate words `+0x7C..+0x88` are imported into the position projection but remain as their original raw values on export; the current API does not recalculate them from a changed map index.

## Regression coverage and CI

Three additional MapRouteRuntime groups verify:

1. All 100 records import and export byte-for-byte unchanged, including reservation and dispatch arrays.
2. Runtime mutations overlay their corresponding raw offsets while selected opaque/padding bytes remain byte-identical.
3. An out-of-range neighbor link fails atomically and leaves both raw backing and the previous runtime projection unchanged.

GitHub Actions run [48783782464](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48783782464) passed on exact source/test SHA `acb530e957ae758d3aacde485efa17f64aee51e7`: 375 native groups total, including 113 MapRouteRuntime groups; Python 52/52; SDL3 CTest 3/3.

## Integration boundary

This completes a lossless portable BASE_DATA import/export boundary. It does **not** create or own a live native `Scene::Game` instance and does not connect the SDL host to Game memory. A concrete Game-world owner must still supply the initial `NativeBaseDataSnapshot`, commit exported values back to the real 100 native records, and synchronize them at the actual native update call sites.

The full STATE_DATA in-memory record (`0xAC` bytes per faction) is a separate next task. The existing 40-word `StateDataSuspendRecord` is only the native suspend-vector projection and must not be used as if it were the complete in-memory STATE_DATA record.
