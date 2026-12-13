# Script EventFlag opcode 4 — portable runtime integration

Last updated: 2026-12-12

## Native contract

The native evidence is in `docs/MAP_EVENT_NOTES.md`, section “Event flag storage and opcode 4 (flagScript)”, checked against both ARMv6 and ARMv7.

`Script::EventFlag(group, bitIndex, operation)` owns three independent word arrays:

| Group | Script offset | Words | Capacity |
|---:|---:|---:|---:|
| 0 | +0x14 | 8 | 256 bits |
| 1 | +0x34 | 1 | 32 bits |
| 2 | +0x38 | 16 | 512 bits |

The native numeric operations are 0 clear, 1 set, 2 toggle, 3 check. An out-of-range group/bit address returns zero without mutation. An unsupported operation also returns zero without applying one of the four helpers.

`Script::flagScript(std::string const&)` is Script opcode 4. Its command string is five bytes:
- +1: signed 8-bit group;
- +2..+3: signed big-endian 16-bit bit index;
- +4: signed 8-bit operation.

The handler passes these values unchanged to EventFlag, ignores the return value, and returns synchronously to ScriptFunc. Thus the usual ScriptFunc command-cursor postamble advances the cursor.

For a valid group-2 address, any operation other than 3 enters the native common save tail: all sixteen Script group-2 words at +0x38 are copied to `SaveData::Skip +0x28`, followed by `SaveData::Skip::save()`. Group-2 check does not save. Groups 0 and 1 do not take this EventFlag-specific save path.

The supplied corpus census in MAP_EVENT_NOTES.md covers 1,290 opcode-4 commands in 66 sections: 552 group-0 clears, 641 group-0 sets, and 97 group-2 sets. No story labels are inferred for numeric bit positions.

## Shared SaveData::Skip owner — native object and persistence format

The original universal Mach-O was rechecked against `docs/SOURCE_MATERIALS.md` before this analysis. The ZIP SHA-256 is `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; the 4,047,536-byte executable SHA-256 is `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`. The two architecture slices contain the same `SaveData::Skip` object contract and persistence format.

### In-memory layout — constructor-confirmed

| `SaveData::Skip` offset | Native field | Size | Initialization |
|---:|---|---:|---|
| `+0x00` | `boost::array<bool, 40>` Introduction skip markers | 40 bytes | Constructor fills false |
| `+0x28` | `boost::array<int, 16>` EventFlag group-2 words | 64 bytes | Constructor fills zero |
| end | — | `0x68` bytes | — |

The second fill begins at `this + 40` and ends at `this + 104`; this establishes the actual object offset. The earlier notation `SaveData::Skip +0x58` for the Introduction markers was wrong: **`+0x58` belongs to `IntroductionText`**, where it is used as the current stage/index into the 40-element array at `SaveData::Skip +0x00`.

Constructor symbols match in both slices:
- ARMv7 `SaveData::Skip::Skip()`: `0xE5358`.
- ARMv6 `SaveData::Skip::Skip()`: `0xE7184`.

### One shared 232-byte preference payload

`SaveData::Skip::save() const` constructs a `std::vector<int>`, reserves 58 elements, then appends:

| Payload int32 indices | Count | Contents |
|---:|---:|---|
| 0–1 | 2 | Header literals `1, 0` |
| 2–41 | 40 | All bool markers, widened to int32 `0/1` |
| 42–57 | 16 | All EventFlag group-2 int32 words |

The resulting vector is passed to `NSData initWithBytes:length:`; length is `vector.size() * 4 = 232` bytes. The data is written to `NSUserDefaults` with key **`direct_flag.dat`**, then `synchronize` is sent.

The key is resolved from the ARMv7 `__cfstring` object at `0x1033BC` (which points to the `direct_flag.dat` cstring) and independently from the ARMv6 `__cfstring` object at `0x1053BC`. Both `load()` and `save()` use the same key. Relevant method symbols:
- ARMv7: `save()` `0xE5448`; ARMv6: `save()` `0xE7274`.
- ARMv7: `load()` `0xE53C0`; ARMv6: `load()` `0xE71EC`.

### Native load path and exact copies

`SaveData::Skip::load()` obtains `NSUserDefaults standardUserDefaults`, then calls `dataForKey:@"direct_flag.dat"`. If the returned object is nil, it returns immediately and leaves the constructor-zeroed arrays unchanged. Otherwise it calls `NSData bytes` and performs these fixed copies:

1. Source bytes `+8 .. +168` (40 int32 values) → destination `SaveData::Skip +0x00` (40 bool entries).
2. Source bytes `+168 .. +232` (16 int32 values) → destination `SaveData::Skip +0x28` (16 int32 entries).

The first two payload words are skipped by the reader; this method does not validate them. The disassembly contains no `NSData length` query or explicit 232-byte length check before the copies, so do not claim that malformed/short blobs are rejected safely.

### Startup ordering and field users

The direct calls are in `Manager::Manager()`, in this order:

| Order | ARMv7 | ARMv6 | Operation |
|---:|---:|---:|---|
| 1 | `0xDFE88/0xDFE8C` | `0xE1C78/0xE1C7C` | `StoryStageData::instance()->load()` |
| 2 | `0xDFE90/0xDFE94` | `0xE1C80/0xE1C84` | `SaveData::Stage::instance()->load()` |
| 3 | `0xDFE98/0xDFE9C` | `0xE1C88/0xE1C8C` | `SaveData::Skip::instance()->load()` |
| 4 | `0xDFEA0/0xDFEA4` | `0xE1C90/0xE1C94` | `SaveData::Level::instance()->load()` |

The same singleton has two confirmed component users:
- `IntroductionText::saveSkipData()` uses `IntroductionText +0x58` as an index into `SaveData::Skip.boolFlags[40]`; on natural completion it sets that marker and calls the shared `Skip::save()`. `doubleTapEnd()` reads the same indexed marker as a gate.
- `Script::EventFlag(group=2, operation!=3)` copies all 16 Script group-2 words at `Script +0x38` to `SaveData::Skip +0x28`, then calls the same `Skip::save()`. Group-2 check does not save.

Thus the group-2 restore source is no longer unknown: the Manager startup path loads both marker and group-2 arrays from the same 58-int preference payload before the later Level load. EventFlag group0 remains separately covered by Script suspend words 23–30; group1 is not part of this Skip payload.

## Portable implementation

The implementation now covers the native shared object/payload as well as the opcode command path:

- `core/game/save_data_skip_snapshot.hpp`: 40 Introduction markers and 16 group-2 words with the exact 232-byte little-endian `direct_flag.dat` codec. Header words are emitted as native literals `1,0`; the native loader ignores them. Marker ints decode as bool (`nonzero -> true`); group-2 words retain all 32 bits.
- `core/script/save_data_skip_persistence_host.hpp`: portable injected-store bridge. Its `load()` handles missing key as constructor-zeroed defaults, rejects short blobs before copying, and restores both arrays from the same blob. `saveSkipGroup2Words()` and `markIntroductionSkip()` stage the full snapshot, write/synchronize the complete 232-byte payload under `direct_flag.dat`, and publish new in-memory state only after the store reports success.
- `core/events/native_event_flags.hpp`: shared 8+1+16 word-group model and pure native operation projection.
- `core/script/script_event_runtime.hpp`: `ScriptEventRuntimeSnapshot::eventFlags` owns the 8+1+16 words and survives GameEngine snapshot copy/restore.
- `core/script/script_event_flag_command.hpp`: five-byte opcode-4 decoder, signed extension, cursor validation, staged EventFlag mutation and group-2 persistence callback.
- `core/script/script_event_text_command.hpp`: router dispatches opcode 4 to `ScriptEventFlagCommandHost` before the generic fallback.
- `core/engine/game_engine_runtime.hpp`: `GameEngineHost::scriptEventFlagPersistenceHost()` supplies the optional adapter; EventCtrl wires it to opcode 4. `lastNativeEventFlagCommandError()` exposes command/persistence failure reasons.

The flag command returns synchronously (zero) on completed and native invalid-address paths. It does not write the Script command cursor itself, preserving ScriptFunc's common postamble. For valid group-2 operations that require persistence, it sends the full post-mutation 16-word array to the persistence service first and publishes Script state only if the service reports success. Unsupported group-2 operations still take the native save tail for valid addresses. The shared portable host also exposes `markIntroductionSkip(index)` so the companion 40 markers cannot be overwritten by an isolated group-2 save.

## Validation

Strict C++17 validation:
- `tests/cpp/test_script_event_flag_command.cpp`: 11 groups covering the five-byte opcode, signed fields, group capacities, group-2 save/check tails, failure atomicity and router dispatch.
- `tests/cpp/test_save_data_skip_persistence.cpp`: 10 groups covering exact 232-byte offsets, marker/group2 round-trip, ignored header, nonzero bool conversion, trailing/short/null input, missing key defaults, full shared saves, deduplicated Introduction markers and storage-failure atomicity.
- `tests/cpp/test_game_engine_runtime.cpp`: 45 groups including the full `GameEngineRuntime::update → EventCtrl → router` path with an injected persistence host.

Exact-SHA GitHub Actions [#2563](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/49149102701) passed on `6a740c489643028937bee2b7e7a6233c8a533eb6`; all three jobs succeeded: native C++, Python and SDL3.

## SDL3 SaveData::Skip integration boundary

The platform-neutral `SaveDataSkipSnapshot` codec and `SaveDataSkipPersistenceHost` are implemented and covered by ten native tests. A concrete SDL3 file adapter also exists at `platform/sdl3/save_data_skip_file_store.hpp`:
- `Sdl3SaveDataSkipFileStore` stores the native `direct_flag.dat` key under `SDL_GetPrefPath("metastigma-translations", "HillsAndRiversRemain")`;
- writes use a temporary file, file synchronization and atomic replacement, with directory synchronization on POSIX and write-through replacement on Windows;
- `Sdl3SaveDataSkipServices` owns the file store and portable persistence host;
- four dedicated tests cover missing defaults, shared-blob persistence across service instances, key/size rejection and malformed data.

**Confirmed application gap:** the store and service are not owned by `GameApplication`. `GameApplication::start()` currently only delegates to `platformApplication_.start(config, host_)` and returns. The Free Map factory reads `gameHost.scriptInitialEventFlagState()` before `initializeFreeMapScriptEvents` and copies it into the first Script snapshot, so a caller must currently execute `Sdl3SaveDataSkipServices::loadAndBind(gameHost)` before calling `createFromFreeMapFile`. The current bootstrap test proves this manual ordering; it does not prove that the application performs it automatically.

The bound `GameEngineHost` supplies the EventCtrl persistence callback and initial EventFlag words. `SaveDataSkipPersistenceHost::markIntroductionSkip(index)` is implemented, but no production IntroductionText presentation owner exists to call it. The application still needs to own the SDL3 service, perform the load before its first EventCtrl, bind it for subsequent writes, and expose the marker operation to the future Introduction completion owner.

## Current next implementation

1. Make `GameApplication` own `Sdl3SaveDataSkipServices` for its full lifetime (or transfer ownership from the Free Map factory without moving the referenced store object).
2. Load/bind the service before the factory reads `scriptInitialEventFlagState()` and runs `initializeFreeMapScriptEvents`; for direct construction, ensure it is ready before the first frame/EventCtrl.
3. Preserve a host-provided non-null `scriptEventFlagPersistenceHost()` override for embedders/tests while using the application service as the default fallback.
4. Expose `markIntroductionSkip(index)` through the GameEngineHost/application boundary for the future IntroductionText completion owner. Do not claim a native Introduction screen is already connected.
5. Test the actual GameApplication-owned startup path; the existing file-store and manual `loadAndBind` tests are not application-lifecycle coverage.

## ConditionCheck category 1 — built-in EventFlag path — CI #2072

The nonzero-`+6` `IsEventAppear` branch now evaluates ConditionCheck category 1 from the engine-owned Script EventFlag words rather than asking the injected appearance host:

- Descriptor byte +7 must equal numeric category 1.
- Signed BE16 bit index is read from +8..+9.
- Descriptor byte +10 low seven bits select EventFlag group; the high bit selects expected set/clear.
- The existing EventFlag operation 3 is used. Its native 0/1 return is compared to the expected high-bit state.
- Invalid group/bit addresses retain native EventFlag zero-return semantics and are compared normally. They are not converted into a new error status.
- The check operates on a copy of EventFlagState, so none of the 25 Script words can change and no group-2 SaveData::Skip tail can run.
- Category 0, categories 2–5, and synthetic records without raw descriptor bytes still use the injected appearance host.

This built-in helper is used by Free Map `EventDataInit` and runtime `ScriptEventRuntime::eventCheck()`; the engine passes its own Script snapshot flags into EventCheck.

The strict test target `tests/cpp/test_script_event_flag_condition.cpp` has five groups covering all 3 groups at upper valid bits, both expected-state values, invalid group/index including signed -1, read-only behavior, and fallback categories. End-to-end EventDataInit and GameEngineRuntime tests cover category 1. GitHub Actions [#2072](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919417787) passed exact main SHA `12b82c9056ae7512adbf25fa41cbf3b7b0837088`; native progression, Python, and SDL3 jobs all succeeded. Native logs report 32 Free Map event test groups and 48 GameEngineRuntime groups.



## ConditionCheck category 5 — Game +0xA7EC entry-state mask — CI #2084

The nonzero-`+6` `IsEventAppear` branch now evaluates ConditionCheck category 5 when the owning Game mask is known:

- Descriptor byte +7 must equal numeric category 5.
- Descriptor byte +8 is the unsigned bit index into Game +0xA7EC; the current proven portable range is 0..31.
- Descriptor byte +9 is compared directly to the native 0/1 result of `isEntryState(index)`.
- The Game mask is optional. No default zero mask is fabricated.
- A missing mask or index >=32 remains delegated to the injected predicate host; native shift edge semantics outside the documented 32-bit mask range are not guessed.
- A zero +6 still uses IsEventAppear's unconditional-success path. Categories other than 5 are unaffected by this helper.

The evaluator is used by both `initializeFreeMapScriptEvents()` and `ScriptEventRuntime::eventCheck()`. `GameEngineHost::scriptEnteredStateMaskA7EC()` supplies the mask during Free Map bootstrap; the factory seeds that same value into `GameEngineState::enteredStateMaskA7EC`, which is retained in `GameEngineGlobalsSnapshot`. Runtime EventCheck consumes the engine-owned field.

The strict condition test target now has eight groups: five category-1 EventFlag groups plus three category-5 mask groups. EventDataInit tests cover type-0 immediate and type-1 deferred scheduling, plus host fallback at index 32. GameApplication factory tests cover host-supplied mask wiring. GameEngineRuntime tests cover set, mismatch, missing mask, out-of-range fallback, and snapshot round-trip.

GitHub Actions [#2084](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48919907795) passed exact main SHA `53e6754d9f564c63b22fb821f325ee6e9de887ba`: native progression, Python, and SDL3 platform jobs all succeeded. Test outputs include 33 Free Map Script groups and 49 GameEngineRuntime groups.



## ConditionCheck category 4 — paired ARM instruction audit — 2026-12-12

The branch-polarity ambiguity in the original prose has been resolved from the actual universal Mach-O executable, not inferred from the field label.

Source identity:
- Library archive: `Hills and Rivers Remain.zip`, SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Extracted universal ARMv6/ARMv7 executable SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

Instruction-level evidence:
- `isHeadEmpty`: ARMv7 0xFDB8–0xFDDC; ARMv6 0x10790–0x107B4. Both load STATE_DATA +0x04, compare against -1, return 1 exactly for -1.
- ConditionCheck category 4: ARMv7 entry 0x736B8; ARMv6 entry 0x74F00.
- ARMv7 calls `isHeadEmpty` at 0x736FC, branches on its zero result at 0x73700. The head-present path returns 1 only if the expected byte is 1 (0x7375C–0x73764). The head-empty path computes `1 - expected` (0x7376C) and clamps unsigned-borrow / expected >1 to zero (0x73770).
- ARMv6 repeats the same sequence: call at 0x74F44; branch at 0x74F48; head-present comparison at 0x74FA4–0x74FAC; head-empty `1 - expected` and clamp at 0x74FB4–0x74FB8.

Exact truth table:

| STATE_DATA +0x04 | isHeadEmpty | head present | payload +9 | ConditionCheck |
|---:|---:|---:|---:|---:|
| -1 | 1 | 0 | 0 | true |
| -1 | 1 | 0 | 1 | false |
| -1 | 1 | 0 | 2..255 | false |
| any value other than -1 | 0 | 1 | 0 | false |
| any value other than -1 | 0 | 1 | 1 | true |
| any value other than -1 | 0 | 1 | 2..255 | false |

Equivalent portable rule: payload +9 must be boolean 0/1 and equal `(mainHeadBaseIndex != -1)`. The old statement that the raw inequality alone gives false for payload >1 was incomplete; that outcome comes from the explicit native subtract/unsigned-borrow clamp.

This is now sufficient to implement category 4 without guessing. The four state indices are the native STATE_DATA array extent; outside 0..3 or unavailable owner values remain on the host-fallback path in the portable runtime.


## ConditionCheck category 4 — STATE_DATA head presence — implemented and CI verified — 2026-12-12

The paired ARMv6/ARMv7 category-4 predicate now has a portable implementation in `evaluateConditionCheckType4()` and is connected to both EventDataInit and runtime EventCheck.

- Only nonzero descriptor +6 and category byte +7==4 enter this helper.
- Descriptor +8 selects one of the four native STATE_DATA records; descriptor +9 is the expected head-presence byte.
- The four optional `mainHeadBaseIndex` values are the only Script-facing input. Native `isHeadEmpty` returns 1 exactly when the STATE_DATA +0x04 field is -1.
- The ConditionCheck result is true exactly when expected byte is 0/1 and equals `mainHeadBaseIndex != -1`. Expected bytes 2..255 are always false, matching the paired ARM subtract/unsigned-borrow clamp.
- A missing head-base value or state index outside 0..3 remains on the injected predicate path. No default empty state is fabricated.
- Runtime EventCheck constructs the four inputs from its current `MapRouteRuntime::stateDataRuntime()`; Free Map EventDataInit creates a temporary `StateDataRuntime` from the exact same `MapState` and passes those four values to the initializer. The long-lived MapRouteRuntime is then built from that same MapState.
- The condition path is read-only and does not alter STATE_DATA or Script EventFlag words.

Coverage:
- `tests/cpp/test_script_event_flag_condition.cpp`: 11 strict groups, including four states, both `-1`/nonnegative head-base cases, expected 0/1, expected 2/255 rejection, missing values and state-index fallback.
- `tests/cpp/test_free_map_script_events.cpp`: EventDataInit type-0 immediate and type-1 deferred scheduling using the initial StateData head values; mismatch and out-of-range host fallback.
- `tests/cpp/test_game_engine_runtime.cpp`: engine-owned StateDataRuntime is queried on each EventCheck; head present/absent, mismatch, invalid expected and out-of-range host fallback. Existing STATE_DATA values are checked unchanged.
- `tests/cpp/test_game_application.cpp`: factory supplies the same Free Map head seeds to EventDataInit and the long-lived MapRouteRuntime.

GitHub Actions [#2102](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48920956274) passed exact main SHA `d6548666e19ef7561797998933907a41319fb4fd`: native progression, Python and SDL3 platform jobs all succeeded. Native logs report 34 Free Map Script event groups, 11 ConditionCheck groups and 50 GameEngineRuntime groups.



## ConditionCheck category 3 — paired ARM predicate audit — 2026-12-12

All three category-3 callees have been checked directly in the supplied universal executable; ARMv6 and ARMv7 implement identical comparisons.

ConditionCheck category-3 branch:
- ARMv7 entry 0x73608; callee calls 0x73670 (isBaseUser), 0x73680 (isHeadBase), 0x73690 (isEmptyBase).
- ARMv6 entry 0x74E50; callee calls 0x74EB8, 0x74EC8, 0x74ED8 respectively.
- payload +8 is an unsigned base index (or base index in subtype 1), +9 is a signed subtype byte, +10 is an unsigned owner/state/expected byte.
- Unknown signed subtype values go to a native default return of 1: ARMv7 0x73778; ARMv6 0x74FC0. Preserve this surprising true result.

Callee semantics:
- `isBaseUser`: ARMv7 0x10270 / ARMv6 0x10C4C. Loads BASE_DATA +0x04 and compares it exactly with the second argument. No occupancy check is performed.
- `isHeadBase`: ARMv7 0xFDE0 / ARMv6 0x107B8. Loads STATE_DATA +0x04 mainHeadBaseIndex for the first argument (state index), compares it exactly with the second argument (base index).
- `isEmptyBase`: ARMv7 0x1024C / ARMv6 0x10C28. Loads BASE_DATA +0x00 baseTypeIndex and returns 1 exactly when it equals -1.
- subtype 2 compares the isEmptyBase 0/1 result with `payload[+2] == 1`. Payload values greater than 1 return false in both ARM slices due to the native subtract/unsigned-borrow clamp.

The owner data already exists:
- `MapRouteRuntime::baseRuntime().base(index)->ownerStateIndex/baseTypeIndex` gives the raw BASE_DATA fields, including unoccupied-record raw owner values. Do not add an occupancy gate to subtype 0.
- `MapRouteRuntime::stateDataRuntime().mainHeadBaseIndex(stateIndex)` provides the STATE_DATA +0x04 field.
- Free Map bootstrap can construct temporary BaseRuntimeState and StateDataRuntime from the same copied MapState, then pass the narrow predicate input to EventDataInit.

Portable fallback boundary:
- `baseIndex >= 100` for subtype 0/2 and `stateIndex >= 4` or unavailable STATE_DATA for subtype 1 stay on the injected host path. Native boost::array uses checked indexing and throws outside these extents; the portable runtime must not reproduce undefined or exception-prone reads.
- For subtype 0 and subtype 2, the base records exist in the 100-element BASE_DATA owner. An empty record still carries its stored ownerStateIndex; subtype 0 compares it without occupancy gating.


## ConditionCheck category 3 — BASE_DATA / STATE_DATA predicates — implemented and CI verified — 2026-12-12

The paired ARMv6/ARMv7 category-3 predicates are now implemented by `evaluateConditionCheckType3()` and connected to both EventDataInit and runtime EventCheck.

Script receives a narrow read-only projection of the two owner tables:
- 100 optional raw BASE_DATA `ownerStateIndex` values and `baseTypeIndex` values;
- four optional STATE_DATA `mainHeadBaseIndex` values.

Exact subtype behavior:
- Subtype 0 compares the raw BASE_DATA owner state at payload +8 against unsigned payload +10 minus one. The native callee has no occupancy gate; an unoccupied base's raw owner value is still compared.
- Subtype 1 compares STATE_DATA `mainHeadBaseIndex[payload[+10]]` against payload +8. Payload +8 is a comparison value in this subtype, not a BASE_DATA index.
- Subtype 2 tests BASE_DATA `baseTypeIndex[payload[+8]] == -1` and compares that boolean with `payload[+10] == 1`. Expected bytes greater than one return false.
- Any unrecognized signed subtype returns true, matching the native ARM default return block.

The helper returns `nullopt` for missing owner inputs, BASE_DATA indexes outside 0..99, STATE_DATA indexes outside 0..3, or unavailable head values. Those cases retain the injected host path rather than indexing outside the portable owners.

Wiring:
- Free Map `initializeFreeMapScriptEvents()` receives initial BASE_DATA and STATE_DATA projections built from the same copied MapState used for GameApplication. The long-lived MapRouteRuntime is then built from that same MapState.
- Runtime EventCheck builds the projection from current `MapRouteRuntime::baseRuntime()` and `stateDataRuntime()` records on each call.
- No Script/STATE_DATA/BASE_DATA owner data is mutated by the predicate.

Tests:
- `tests/cpp/test_script_event_flag_condition.cpp`: 17 groups covering all category-3 subtypes, owner -1 arithmetic, empty-base behavior, expected 0/1/>1, unrecognized subtype default true, and missing/out-of-range input fallback.
- `tests/cpp/test_free_map_script_events.cpp`: 35 groups; EventDataInit checks immediate type-0 and deferred type-1 scheduling from category-3 data, plus host fallback for BASE_DATA index 100.
- `tests/cpp/test_game_engine_runtime.cpp`: 51 groups; engine EventCheck reads live MapRouteRuntime owners for subtypes 0/1/2, preserves unoccupied owner data, and keeps invalid-index fallback.

GitHub Actions [#2120](https://github.com/metastigma-translations/HillsAndRiversRemain/actions/runs/48921991492) passed exact main SHA `380c7693108c0dc5d89cefeeb86297fca6977560`: native progression, Python, and SDL3 platform jobs all succeeded. Native logs report 17 ConditionCheck predicate groups, 35 Free Map Script event groups and 51 GameEngineRuntime groups.

