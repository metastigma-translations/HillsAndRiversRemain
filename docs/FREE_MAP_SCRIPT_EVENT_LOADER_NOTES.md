# Free Map Script event-directory loader — portable implementation

Last updated: 2026-12-12

## Status and scope

**Implemented and CI-verified:** the C++ Free Map event-directory reader now converts the owned `MapState.bytesAfterControl` into a `ScriptEventRuntimeSnapshot`. It retains the full raw post-control directory bytes, each prefix record, all raw 30-byte event descriptors, every nested command wire record and its native string representation.

The loader is a resource-decoding boundary only. It does **not** yet execute `EventDataInit`, `IsEventAppear`, `EventCtrl`, `ScriptFunc`, nested opcodes, dialogue, animation or audio. These remain separate implementation steps/services.

## Native layout consumed

The control byte is at the native post-span offset:

```text
dataEnd = 0x59B + 4 * (section[0x597] * section[0x598])
controlByte = section[dataEnd]
bytesAfterControl begins at section[dataEnd + 1]
```

The low two bits of the unsigned control byte select the prefix grouping width: mode 0 → 4, mode 1 → 1, mode 2 → 2, mode 3 → 3. The full unsigned control byte is the number of length-prefixed entries. Each entry is one unsigned length byte followed by that many payload bytes.

Native mode 3 with a control value greater than 3 is a non-advancing loop (the counter repeatedly returns to 3). The portable loader returns `native_nonadvancing_mode3_prefix` and does not fabricate a cursor position. This branch is not present in the supplied 40 Free Map sections, but the explicit rejection remains necessary for other DAT packs.

After the prefix, the native path performs exactly 256 chained signed big-endian 16-bit reads:

```text
nextCursor = currentReadOffset + signedBE16(currentReadOffset) + 2
```

The final cursor addresses an unsigned event-count byte. Each event then contains:

1. 30 raw descriptor bytes;
2. a signed big-endian 16-bit nested-command count;
3. that many nested records, each with unsigned marker byte, signed length byte and payload bytes.

The native `std::string` construction is marker byte + payload; the signed-length byte is not included in the resulting string. The implementation therefore retains both the exact marker/length/payload wire bytes and a helper that returns the native string bytes.

## C++ implementation

- `core/script/free_map_event_loader.hpp` implements `loadFreeMapScriptEvents(const MapState&)` with explicit errors for truncated prefix lengths/payloads, truncated cursor reads, out-of-range cursor targets, missing event-count bytes, truncated descriptors, negative nested counts/lengths and truncated nested command records.
- `core/script/script_event_runtime.hpp` extends `ScriptEventRuntimeSnapshot` to own the nested raw command records, the original directory-tail bytes, prefix entries, raw control byte and resolved cursor/event offsets. Existing timer-field commits still mutate only the proven descriptor bytes +0x22/+0x24.
- `GameEngineRuntime` already owns this snapshot. `GameApplication::createFromFreeMapFile()` now parses the selected MapState before constructing a successful application and installs the completed snapshot in the owned runtime. A malformed section returns the distinct `script_event_data_parse_failed` result; it does not create an app with a partial event list.
- The original `MapState.bytesAfterControl` remains intact as an owned resource copy. The Script snapshot adds the parsed representation; no source bytes or opaque prefix/table fields are discarded.

## Supplied archive validation

Archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Extracted `Payload/国破れて山河.app/freemap.dat`:
- 329,995 bytes;
- SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`;
- 40 indexed sections, actual map IDs 0–39.

All 40 sections terminate and parse through their event payload to the exact section end:
- 38 sections use mode 0 / control `0x0C`;
- actual map ID 29 (section 30) uses mode 2 / control `0x0E`;
- actual map ID 31 (section 32) uses mode 1 / control `0x0D`;
- total: 350 event descriptors and 7,971 nested command records;
- event types by descriptor byte +1: type 0 = 11, type 1 = 24, type 2 = 52, type 3 = 40, type 4 = 223, type 5 = 0;
- unconsumed trailing bytes across all 40 sections: 0.

The actual archive was checked against the same directory-prefix, 256-read cursor and nested-record boundaries implemented by `tools/inspect_map_event_directory.py` and `tools/inspect_map_events.py`. No original resource binary is added to the repository.

## Tests and verification

`tests/cpp/test_free_map_script_events.cpp` adds seven strict C++ groups covering valid descriptor/command extraction, native string construction, prefix grouping, empty event lists, the mode-3 non-advancing guard, cursor bounds, truncated descriptors, negative signed counts/lengths and truncated payloads.

The GameApplication bootstrap fixture now contains a complete synthetic directory and proves that the loader's descriptor and command data reach the engine-owned Script snapshot.

GitHub Actions [#1916](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48911876629) passed on exact source/test SHA `d923717aa33d8d35f7570a02c6b80fcf7da2af9c`: Python tests, all native progression tests (including the new seven-group target), SDL3 compile/link and CTest passed.

## Next bounded step

Implement the post-load `EventDataInit` projection over this owned snapshot: the `ScriptStackClear` queue/deferred-slot reset and the confirmed descriptor type 0/1 appearance-gated reservation, type 3 byte move, and type 5 byte/BE16 move. Keep `IsEventAppear` injected where its runtime inputs are not owned. Preserve raw bytes and last-writer behavior for the single deferred-start slot. Do not execute nested commands or implement `EventCtrl` in that increment.


## Implementation integration audit — 2026-12-12

The earlier "resource-decoding boundary only" status above is historical and is no longer an accurate description of current source. At parent HEAD `7a294d0bb0dfebd1aa11736c8a9c8a681dfdb3a3`, source inspection confirms the following additional implementation:

- `initializeFreeMapScriptEvents(ScriptEventRuntimeSnapshot&)` is present in `core/script/free_map_event_loader.hpp`. It applies a candidate-copy/failure-atomic initialization, queue reset, type-0 immediate reservation, type-1 single deferred-start last-writer behavior, and the documented type-3/type-5 descriptor mutations. A nonzero descriptor byte +6 still returns `conditional_appearance_requires_native_predicate`; it is not guessed.
- `GameEngineRuntime` owns the Script event snapshot and EventText runtime. Its `runNativeEventCtrl()` builds the Script command router and invokes the portable EventCtrl coordinator; the engine adapter clears its owned EventText runtime at the confirmed end-event-scene point and delegates remaining presentation services.
- `GameEngineRuntime::runScriptEventCheck()` is present as a separate projection. Its Game-owned inputs are hydrated from the runtime state, while native predicates remain host-provided.

This audit corrects the former claim that EventDataInit/EventCtrl had not yet been implemented. It does not claim that every native predicate, command, presentation effect, or the complete game loop is implemented. In particular, conditional appearance for type-0/type-1 EventDataInit remains an explicit open seam.

The source/test parent SHA above is the current main HEAD before this documentation checkpoint. No CI result is asserted here for that SHA.


## Conditional EventDataInit appearance — implemented and CI verified — 2026-12-12

The type-0/type-1 EventDataInit appearance gate is now connected to the existing tri-state ScriptEventPredicateHost::isEventAppearing() contract:

- Descriptor byte +6 equal to zero follows native immediate-success behavior and does not require/call a host predicate.
- For nonzero +6, the injected host receives the event index and decoded descriptor, including all original 30 raw bytes.
- A true result follows the existing type-0 immediate ReserveScript or type-1 deferred +0x118 store.
- A false result skips both reservation and deferred-slot replacement.
- Missing host and nullopt are distinct explicit failures. The staged initializer remains failure-atomic, including queue-full failure.

GameEngineHost::scriptEventPredicateHost() is the optional owner seam; GameApplication::createFromFreeMapFile() passes it into EventDataInit. The supplied archive path with +6==0 requires no host implementation.

Tests added: five focused EventDataInit groups plus two end-to-end GameApplication bootstrap groups. Workflow [#2017](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48916538150) passed on exact main SHA 4d039c5aa828506db90d05ee28c0961c2d63efba: native progression, Python, and SDL3 platform build all succeeded. The native logs include 28 Free Map Script loader/init/ScriptFunc/skip groups and 40 GameEngineRuntime groups.

**Next bounded step:** align the separate ScriptEventRuntime::eventCheck() appearance gate with the same native fast path: when the owned raw descriptor byte +6 is zero, appearance is immediately true and the host must not be called; only nonzero +6 requires the host predicate. Preserve the existing injected fallback when a synthetic decoded descriptor has no raw bytes. Add false/nullopt host-call-count tests and verify a fresh exact-SHA CI run.


## Script EventCheck IsEventAppear fast path — implemented and CI verified — 2026-12-12

The EventCheck candidate scan now honors the confirmed native IsEventAppear short circuit:

- When decoded descriptors retain their original raw 30-byte record and byte +6 is zero, appearance is immediately true; EventCheck does not call the injected predicate host.
- A nonzero +6 still uses the injected tri-state IsEventAppear service and preserves unknown-result handling.
- Synthetic descriptor projections with no raw byte image retain the previous host-driven behavior; absence of raw data is not treated as +6==0.

Three new GameEngineRuntime test groups cover raw-zero bypass even when the host would return false or nullopt, nonzero conditional true/false/unknown behavior, and synthetic records without raw bytes. Workflow [#2023](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48917000522) passed exact main SHA b903d8250b6fd526bc0948bfaf9832f9c3cee17a: native-progression-tests, python-tests, and sdl3-platform-build all succeeded. The native log reports 28 Free Map Script test groups and 43 GameEngineRuntime groups.

Next implementation boundary moves to the existing EventText name-ID subsystem. Use the already decoded native lookup tables and corpus join in EVENT_NAME_ID_MAPPING_NOTES.md and EVENT_NAME_ID_CORPUS_AUDIT.md. Do not reparse DAT commands, re-extract vectors, or map Network selector 5 onto Free Map selector 1; retain explicit missing-key behavior.
