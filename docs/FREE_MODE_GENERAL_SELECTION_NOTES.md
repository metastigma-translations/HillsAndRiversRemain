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
