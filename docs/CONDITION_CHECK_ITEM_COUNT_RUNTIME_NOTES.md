# ConditionCheck category 2 — inventory owner audit

Last updated: 2026-12-12

## Confirmed native contract

The native evidence is in `docs/MAP_EVENT_NOTES.md`, section “ConditionCheck — numeric condition-type dispatch” and the opcode-7 inventory writer section.

For IsEventAppear condition category 2:
- descriptor +8 is a signed 8-bit STATE_DATA selector;
- selector -1 requests the aggregate count over all four states;
- selectors 0..3 request one state's inventory;
- descriptor +9 is an unsigned item value;
- descriptor +10 is an unsigned comparison threshold;
- the result is strictly `getItemCount(stateIndex,itemValue) > threshold`.

The same note confirms `Scene::Game::getItemCount(stateIndex,itemValue)` (ARMv7 0x187CC) counts exact-value matches across the five item slots. It does not apply the item-class last-digit normalization used by the separate `GetItemIndex()` routine. A state selector of -1 aggregates the count across all four STATE_DATA inventories.

The inventory is five signed 32-bit words in each native STATE_DATA record at +0x28, +0x2C, +0x30, +0x34, and +0x38. Empty slots use -1. The item value comes from a byte in the condition descriptor and is compared to the full stored slot value.

## Confirmed repository owner

The project already has a complete native raw backing type:
- `game::NativeStateDataRecord` is exactly 0xAC bytes;
- `game::NativeStateDataSnapshot` contains all four faction records;
- `StateDataRuntime::restoreNativeRecordSnapshot()` retains all four complete records in `nativeRecords_` and marks `nativeRecordsAvailable_`;
- `StateDataRuntime::copyNativeRecordSnapshot()` begins from those raw records and overlays only the fields currently modeled. The inventory bytes are deliberately retained byte-identically as opaque data;
- `MapRouteRuntime` owns that `StateDataRuntime` and exposes `restoreNativeStateDataSnapshot()`, `hasNativeStateDataSnapshot()`, and direct access through `stateDataRuntime()`;
- `GameEngineRuntime` owns `MapRouteRuntime`, so runtime EventCheck can reach the same imported four-state raw inventory owner.

The authoritative raw inventory region is therefore present and already has an explicit lifecycle. A new shadow inventory store must not be added.

## Important availability boundary

`StateDataRuntime(MapState)` seeds map-owned head-base/team and known effect fields only. It does **not** make a complete native STATE_DATA snapshot available and must not invent five empty inventory slots.

`nativeRecordsAvailable_` is false until `restoreNativeRecordSnapshot()` succeeds. Therefore:
- an available raw row containing five `-1` values means a known empty inventory, count 0;
- an unavailable raw snapshot means inventory unknown, not count 0;
- per-state selectors outside -1 and 0..3 must remain unavailable/fallback, not index a different state;
- item comparison is exact signed 32-bit slot value against the unsigned descriptor item byte.

The Free Map factory currently constructs its temporary initial StateDataRuntime from MapState before EventDataInit. That instance has no full inventory unless the application host supplies a native STATE_DATA snapshot. Runtime EventCheck can use the live MapRouteRuntime snapshot when one has been imported. The implementation must preserve host fallback for either path when the corresponding full snapshot is unavailable.

## Bounded implementation plan

1. Add typed constants for the native inventory offset and five slots to the STATE_DATA raw layout.
2. Add a read-only count accessor on StateDataRuntime backed only by `nativeRecords_` and gated by `nativeRecordsAvailable_`. Support one state 0..3 and global selector -1; return an optional count so unknown is not zero.
3. Add a narrow Script ConditionCheck type-2 evaluator that reads signed +8, item value +9 and threshold +10; it must compare the exact five raw slot values and use strict greater-than.
4. Wire the evaluator into Free Map EventDataInit and runtime EventCheck. For EventDataInit, accept the real initial native STATE_DATA snapshot from the application host if supplied and seed both the temporary bootstrap owner and the long-lived MapRouteRuntime from that same image. If no image exists, retain injected host fallback.
5. Tests: one-state count, global four-state aggregation, five exact slots, empty inventory, duplicate item values, item-class values that share a last digit but differ exactly, threshold equality/greater-than, invalid state, missing snapshot, factory bootstrap with and without a snapshot, runtime EventCheck, and suspend/raw-copy preservation.
6. No Game item count is synthesized from counters at STATE_DATA +0x84 (item-use statistics), base reward IDs, item-drop tables or command-corpus counts.

