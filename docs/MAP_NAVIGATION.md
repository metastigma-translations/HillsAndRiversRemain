# MapState navigation queries

Last updated: 2026-12-10

## Native contract already documented

The four neighbor slots are numeric direction arguments 0, 1, 2 and 3. Their source fields are BASE_DATA +0x34, +0x38, +0x3C and +0x40; signed value -1 means no link. The four passability rule fields are at +0x44, +0x48, +0x4C and +0x50, decoded from the high-to-low two-bit pairs in input byte 7.

The existing ARM notes establish:

- `IsPassable(baseIndex, ownerState, direction)` reads the rule for the supplied numeric direction.
- Rule 0 passes only when the corresponding neighbor link exists and its target BASE_DATA row is occupied.
- Rule 1 passes only when STATE_DATA[ownerState]'s counter at index 3 is greater than zero.
- Rules 2 and 3 do not pass.
- `GetBasePath` tries direction slots 0, 1, 2 and 3 in order.
- `GetChain(baseIndex, targetBaseIndex)` compares the four link slots in order and returns the first matching numeric slot only when the target row is occupied; otherwise it returns -1.

Sources: `docs/MAP_RECORD_NOTES.md` (“Directional passability rules”, “Actual neighbor-link validation”) and `docs/GAME_A890_SHARED_FIELD_NOTES.md` (“GetBasePath writes a native path-search metric”).

## Implemented projection

`core/game/map_navigation.hpp` adds four small platform-neutral operations:

- `lookupNeighborBase` validates the source index and occupancy, numeric direction, signed link value, target bounds and target occupancy. It retains distinct failure statuses instead of treating malformed links as valid.
- `findChainDirection` implements GetChain's ordered link comparison and target-occupancy gate. It intentionally does not invent a source-occupancy check that is absent from the current native note.
- `evaluatePassabilityRule` evaluates rule values 0–3. Rule 1 receives the live STATE_DATA counter as an explicit optional argument; the map-file snapshot does not contain that runtime counter.
- `findFirstPassableNeighbor` resolves one traversable edge in slot order 0→3. It returns an explicit “needs counter” result when an earlier rule-1 candidate cannot yet be decided, instead of skipping that candidate and changing priority.

Direction values remain numeric; no compass labels are assigned.

## Deliberate boundary / Open

The native note describes rule 1 as a counter predicate but does not establish an additional target-link/occupancy gate inside that predicate. Accordingly, `evaluatePassabilityRule` keeps the predicate separate from link resolution. The one-step traversal helper still requires a valid occupied target before it returns a destination.

The full `GetBasePath` search is not implemented here. Existing notes establish that it traverses the 100-base graph, applies IsPassable, maintains local distance/search data, returns -1 on failure and writes destination local distance +1 to Game +0xA890. They do not yet pin the complete local worklist/visited/tie-breaking update order. Do not substitute an assumed BFS or claim route-distance parity until that order is established.

## Tests

`tests/cpp/test_map_navigation.cpp` adds six native C++ test groups: all four numeric slots; invalid/missing/empty links; rules 0 and 1 including explicit unresolved counter state; blocked rules 2 and 3; GetChain first-match behavior; and ordered one-edge traversal with rule-1 counter gating.

The target is built by `.github/workflows/validate.yml` using the repository's C++17 warning-as-error settings.
