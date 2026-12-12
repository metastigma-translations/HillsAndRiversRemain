# Free Map general selection — TeamConfig::createGenerals

Last updated: 2026-12-12

## Confirmed — candidate list for general selection

The current binary-analysis checkpoint identifies `TeamConfig::createGenerals()` as the builder of the list of generals available for the Free Map selection UI. The source of eligibility is the current StorySave state:

- General IDs `0` and `1` are always inserted.
- General IDs `2, 9, 3, 10, 4, 5, 6` are inserted only when `SaveData::Stage::isUsableCharacter(id)` returns true for that ID.
- The conditional insertion order is preserved above; it must not be silently sorted or treated as a four-slot assignment.

This closes only the **candidate/available choice list** produced by `createGenerals()`.

## Explicit evidence boundary

This result does **not** establish which four general IDs are selected, the order in which the four selected values are stored, or which values are ultimately copied into `FreeModeData +0x10`. The available-choice list must not be treated as the selected team.

The paired instruction addresses, exact ARMv6/ARMv7 instruction spans, and raw disassembly excerpts still need to be attached to this note when transcribed from the active analysis worksheet. They are intentionally not guessed here.

Source identity for reproducing the binary analysis is in [SOURCE_MATERIALS.md](SOURCE_MATERIALS.md):
- Original analysis ZIP: `Hills and Rivers Remain.zip`, 4,672,642 bytes, SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Main universal Mach-O: 4,047,536 bytes, SHA-256 `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`, ARMv6 and ARMv7 slices.

## Open — next proof boundary

Continue from the data flow **after** the candidate list; do not redo `createGenerals()` without contradictory evidence.

1. Trace the selected `Piece` slots and their ordering into the four actual general-ID values.
2. Trace `TeamConfig::initFixGenerals()` and `FixCondition::getGenerals(mapId)`, including map-specific fixed-general overrides.
3. Establish the exact precedence and call order between fixed-general values and the `SetRegulation` section override controlled by bit `0x02`.
4. Trace `TeamConfig::gameStart()` to the actual writes/copies into `FreeModeData +0x10`, recording the four values and their order for each proven branch/map case.
5. Separately, prove whether Network selector `5` can reach `Game::addEventText` / `EventText::show` for `freemap.dat` scripts. Do not assume it uses the Free Map name-ID dictionary; the existing audit says no mode-5 name-ID vector is registered.

Keep Confirmed / Inferred / Open separate. A function being inspected or a route being followed is not itself a closed finding.

## Confirmed data flow: Piece slots → FreeModeData +0x10 → runtime state (2026-12-12)

This closes the main selection-to-runtime handoff in both Mach-O slices. It does not close the separate Network selector-5/EventText route.

### Object layout and construction order

- TeamConfig::show(int,int) is ARMv7 0xB4D90 / ARMv6 0xB682C. It stores the map ID at TeamConfig +0x1D4, appends the initial 20-byte Scene::Piece record to the vector at TeamConfig +0x204, calls initFixGenerals(mapId), then later calls createGenerals() (ARMv7 0xB4FD4). Thus fixed Piece records are inserted before the available-general UI list is built.
- The FreeModeData subobject begins at TeamConfig +0x1D4. Its four general-ID words are at FreeModeData +0x10..+0x1F = TeamConfig +0x1E4..+0x1F3. The constructor fills these four words with -1 (ARMv7 0xAE478; ARMv6 0xAFF20). Therefore an unfilled slot starts as -1, not zero.
- Piece records are 20 bytes in this vector. The fields consumed here are Piece +0x08 (general ID) and Piece +0x0C (slot index).

### Map-specific fixed Pieces

FixCondition::getGenerals(mapId) is ARMv7 0xD97D8 / ARMv6 0xDB544. For map IDs 29–36 it returns the following optional four-word arrays:

| Map ID | getGenerals() array |
|---:|:---|
| 29 | [2, 11, -1, -1] |
| 30 | [3, 7, -1, -1] |
| 31 | [1, 7, 9, -1] |
| 32 | [6, 4, -1, -1] |
| 33 | [4, 5, -1, -1] |
| 34 | [1, 7, -1, -1] |
| 35 | optional absent |
| 36 | [5, 4, -1, -1] |

FixCondition::getTeams(mapId) is ARMv7 0xD96C4 / ARMv6 0xDB430. Both slices construct an always-present array [0, 1, 2, 3]; the function does not read the passed map ID.

TeamConfig::initFixGenerals(mapId) is ARMv7 0xB4950 / ARMv6 0xB63F8. It inserts only array indexes 1, 2 and 3. For each nonnegative getGenerals()[i], it appends a Piece with Piece +0x08 = getGenerals()[i] and Piece +0x0C = getTeams()[i] (which equals i). Index 0 is not consumed by this function. Consequently, when the function's additional static-pointer guard is non-null, the map-specific inserted fixed Pieces are:

| Map ID | Fixed Piece slots inserted by initFixGenerals() |
|---:|:---|
| 29 | slot 1 → general 11 |
| 30 | slot 1 → general 7 |
| 31 | slot 1 → general 7; slot 2 → general 9 |
| 32 | slot 1 → general 4 |
| 33 | slot 1 → general 5 |
| 34 | slot 1 → general 7 |
| 35 | none (getGenerals() optional is absent) |
| 36 | slot 1 → general 4 |

The optional result and the static-pointer guard are both checked before insertion. The identity/lifecycle of that global pointer is not assigned here; do not state the table as unconditional when that guard may be null. The function sets TeamConfig +0x21C according to this successful fixed-general setup. This describes inserted Piece records, not a claim that the UI cannot subsequently change them.

### TeamConfig::gameStart() writes the four FreeModeData values

TeamConfig::gameStart() is ARMv7 0xB3D04 / ARMv6 0xB57AC. It operates on the Piece vector at TeamConfig +0x204. For slot indexes 0 through 3, it scans Piece records, compares Piece +0x0C with the current slot index, and when they match stores Piece +0x08 into FreeModeData +0x10[slot] (ARMv7 representative stores at 0xB41C0–0xB41D0 and 0xB422C–0xB423C; ARMv6 matching code is in the 0xB5C5C onward block). It also copies the Piece slot word into the parallel four-word area at FreeModeData +0x20; the semantic label of that second array remains unassigned.

Special case: when FreeModeData.mapId == 24 and TeamConfig +0x234 == 2, gameStart() first walks nonnegative-ID Pieces and swaps slot labels 1 and 2 in Piece +0x0C (ARMv7 0xB3D54–0xB3E08; ARMv6 0xB57FC onward). This swaps slot assignments, not the general IDs in Piece +0x08.

The scan writes a slot whenever a matching Piece is encountered. Do not silently assume uniqueness if a future trace finds multiple Pieces with the same slot; last-write/iteration behavior then matters. If no Piece matches a slot, the constructor's -1 sentinel remains.

### Transfer into Game::STATE_DATA, then map override

1. Scene::Game::startFreeGame(FreeModeData const&) is ARMv7 0x3A0D8 / ARMv6 0x3B300. It sets Game +0xA7E4 = 1 (Free Map selector) and copies each FreeModeData +0x10[slot] into Game::STATE_DATA[slot] +0x14 for slots 0–3. It also builds the active-general mask from nonnegative IDs.
2. Scene::Game::initState(int) is ARMv7 0x1B744 / ARMv6 0x1C3A8. It initializes other per-state fields, but the selector-1 branch calls SetFreeItem(index) and does not overwrite STATE_DATA +0x14. Thus the just-copied FreeMode general IDs survive this initialization branch.
3. Scene::Game::LoadMapData(bool) copies the four 172-byte STATE_DATA records (688 bytes) from Game into its temporary MapData state array before MapData::LoadMapData(bool) (ARMv7 0x37A7C, copy at 0x37BBC, parser call 0x37BDC; ARMv6 0x38BA4, copy at 0x38CE4, parser call 0x38D04). After parsing it copies 688 bytes back over Game's STATE_DATA (ARMv7 0x37C14–0x37C1C; ARMv6 0x38D3C–0x38D44).
4. In MapData::LoadMapData(bool), a section whose first character is not ASCII '1' does not call SetRegulation(). When it is '1', the call is ARMv7 0x6C458 and ARMv6 0x6DC24.
5. MapData::SetRegulation(std::string const&) is ARMv7 0x6B994 / ARMv6 0x6D158. It reads the flag byte from section string +0x0B. If bit 0x02 is set, it overwrites the four temporary STATE_DATA[0..3] +0x14 words from the unsigned section bytes +0x03, +0x04, +0x05, +0x06 respectively. Representative ARMv7 load/store pairs are slot 0: 0x6BBF4/0x6BBF8, slot 1: 0x6BC30/0x6BC34, slot 2: 0x6BC74/0x6BC78 and slot 3: 0x6BCB4/0x6BCB8; ARMv6 equivalents are slot 0: 0x6D3AC/0x6D3B0, slot 1: 0x6D3F0/0x6D3F4, slot 2: 0x6D430/0x6D434 and slot 3: 0x6D470/0x6D474.

Precedence conclusion: the selected Piece IDs first populate FreeModeData +0x10, then Game STATE_DATA +0x14. Free-mode initState() preserves them. However, if and only if both gates are met (section byte 0 is '1', and section byte +0x0B has bit 0x02), SetRegulation() overwrites the four runtime Game general IDs via the temporary MapData copy-back. It does not modify the original FreeModeData +0x10 array. The existing corpus audit's Free Map ID32 section33 case is one concrete bit-0x02 example and seeds runtime IDs [6,4,2,3].

### Evidence boundary / next work

Confirmed: Piece slot fields feed the four FreeModeData general-ID words; map-specific fixed Piece insertion table and its guard; selector-1 transfer into Game StateData; the later SetRegulation override and its two gates. Confirmed in both ARMv6 and ARMv7.

Still open: (a) identify the static global pointer guard in initFixGenerals(); (b) trace UI mutations/duplicate-slot behavior for Piece records if exact final slot resolution is required; (c) continue the separate Network selector-5 → Game::addEventText / EventText::show route without assuming a Free Map mode-1 name-ID vector applies to selector 5. The candidate list from createGenerals() remains distinct from the final four values.
