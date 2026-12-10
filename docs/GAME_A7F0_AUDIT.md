# Game +0xA7F0 — Free Map level/difficulty setting

This note resolves the former raw Game field label `Game +0xA7F0`. It is the numeric level/difficulty selection for a Free Map session. The finding is based on the original English `Level.strings`, the StageConfig → TeamConfig → FreeModeData setup path, the Game::startFreeGame copy, the saved unlock ceiling, and the native gameplay consumers. ARMv6 and ARMv7 were compared.

## 1. User-facing values

The original bundle's `English.lproj/Level.strings` resource contains these keys:

| Numeric key | English display text |
|---:|---|
| 0 | Easy |
| 1 | Normal |
| 2 | Hard |
| 3 | Harder |
| 4 | Hardest |

The key is the actual integer passed through the Free Map setup path. It is not a localized ordinal string or a separate AI-only parameter.

## 2. Free Map setup chain

The value flows through the following native objects:

```
StageConfig level picker
  -> StageConfig::updateLevel(index)
       -> StageConfig +0xB04
  -> StageConfig::updateCharacterSelect()
       -> TeamConfig::setStageConfig(..., levelIndex)
            -> TeamConfig +0x1E0
                 == embedded FreeModeData +0x0C
  -> TeamConfig::show() / TeamConfig::gameStart()
       -> Manager::startFreeGame(FreeModeData)
  -> Scene::Game::startFreeGame(FreeModeData const&)
       -> Game +0xA7F0
```

The embedded `FreeModeData` object begins at `TeamConfig +0x1D4`. Its +0x0C member is therefore `TeamConfig +0x1E0`.

### StageConfig selection and commit

- `StageConfig::updateLevel(int)` stores its argument at `StageConfig +0xB04`, then resolves the matching string through `getLevelText(index)` and recreates the level-label texture.
- `StageConfig::touchEnd()` opens the `Control::LargePicker` at `StageConfig +0x990`. The second integer passed to `LargePicker::show(Vector2 const&,int,int)` is `SaveData::Level::instance()->value + 1`; the third is the currently selected `StageConfig +0xB04` value.
- `StageConfig::updateLevelPicker()` calls `LargePicker::update()`. When the picker reports a completed selection, it reads `LargePicker::getIndex()` and passes that integer to `updateLevel(index)`.
- `StageConfig::updateCharacterSelect()` passes `StageConfig +0xB04` as the fourth argument to `TeamConfig::setStageConfig(int,int,int,int)`.
- `TeamConfig::setStageConfig()` stores that fourth argument at `TeamConfig +0x1E0`, which is `FreeModeData +0x0C`.

Thus the picker is bounded by the saved unlock level, while the selected integer is preserved unchanged through TeamConfig into FreeModeData.

### Defaults and Hardest unlock

Two independent defaults point to Normal:

- `FreeModeData` constructor initializes `+0x0C = 1`.
- `StageConfig` constructor initializes `+0xB04 = 1`.

`SaveData::Level` constructor initializes the saved maximum level to 3. Since the picker receives `SaveData::Level + 1` as its count, the default available indices are 0, 1, 2 and 3. Index 4 (Hardest) is not in the default picker range.

The native Congraturation flow contains three paths that can set the saved level to 4 after the All-S-Rank predicate succeeds:

- `updateAddEpilogue()` checks `isAllSRank()`, stores 4 to `SaveData::Level`, saves it, and opens `AllSRankClear`.
- `updateAddScenario()` has an `isAllSRank()` branch that likewise stores and saves 4 before opening the All-S-Rank clear screen.
- `updateTotalRank()` checks whether the saved level is exactly 3 and `isAllSRank()` succeeds; it then stores and saves 4 before showing the clear screen.

The saved level is loaded from and written to the application's preferences by `SaveData::Level::load()` and `save()`. The observed initialization therefore gives a normal Free Map user access through Harder; the native All-S-Rank progression raises the picker count to five and exposes Hardest.

## 3. Game::startFreeGame assignment and validation

`Scene::Game::startFreeGame(FreeModeData const&)` copies fields from the supplied FreeModeData object into Game state. In both architectures:

- `FreeModeData +0x00` (map ID) is copied to `Game +0xA7E0`;
- `FreeModeData +0x0C` (selected level/difficulty index) is copied to `Game +0xA7F0`;
- `FreeModeData +0x04` is copied as a byte to `Game +0xA828`;
- `FreeModeData +0x08` is copied to `Game +0xA82C`;
- `Game +0xA7E4` is set to the Free Map selector value 1.

The function asserts that the map ID is at most 39, the selected level index is at most 4, and the +0x08 input is at most 5. The level check is an unsigned upper-bound check; the source UI supplies the nonnegative picker indices 0–4.

This is the Free Map start path. Do not infer from it that Story or network games use the same setting or the same initialization route.

## 4. Gameplay consumers of Game +0xA7F0

The difficulty selection is consumed as a native gameplay parameter, not only displayed in the setup screen.

### Computer-player army-count gate and amount/score calculations

- `ComputerInroad`, `ComputerRetreat`, `ComputerSendArmy`, and `ComputerAvoidBomb` compare the current in-flight army count against `Game +0xA7F0`. Their recovered branches preserve their exact comparison operators; most reject only when the count is strictly greater, so equality is allowed.
- `ComputerInroad` uses `d = Game +0xA7F0` in its destination-derived random amount formula.
- `ComputerSendArmy` uses the selected value in its divide-by-five random-bound calculation, `available * (5 - d) / 5), with native signed integer division/truncation.
- `GetImportantBase` adds `d - 10` in its union-destination candidate adjustment. This is a signed addition; it is not `10 - d`.
- `ComputerAvoidBomb` includes the value in its entry threshold `5*d + generalData[generalId].int32_at(+0x10)`, and also applies the army-count limit.
- `ComputerRetreat` applies the army-count limit before its per-candidate Random(200) gate.

The complete candidate/ranking and send/evacuation algorithms remain in their separate notes. This document identifies the setting's source and meaning; it does not merge their distinct rules into one generic AI formula.

### AI item-use cadence in STATE_DATA +0x24

`initState(int)` initializes each faction's `STATE_DATA +0x24` counter from the level setting:

```
initial counter = 120 * (4 - Game +0xA7F0)
```

The AI item-use path decrements this counter during its update processing and clamps it at zero. After `ComputerUseItem` selects/uses an item, the selected state's counter is reseeded as:

```
reseed counter = 4 * (4 - Game +0xA7F0)
```

`GetItemIndex()` honors an explicit AI item-slot override first; while +0x24 remains positive it suppresses the automatic inventory-slot scan. This is an update-pass cadence/cooldown field. Do not convert these values to seconds or turns without a separate timing proof. The detailed STATE_DATA field trace is in [MAP_RECORD_NOTES.md](MAP_RECORD_NOTES.md).

### Achievement use

`Achievement::FreeMap::getGold()` also reads `Game +0xA7F0` and includes a strict `> 2` comparison in its achievement predicate. The code proves that the selected level index participates in the achievement condition; do not relabel the other predicate operands or invent a medal name from this one comparison.

## 5. ARMv6/ARMv7 entry-point comparison

| Method / location | ARMv7 VA | ARMv6 VA | Relevant native behavior |
|---|---:|---:|---|
| `FreeModeData::FreeModeData()` | 0xAE478 | 0xAFEC0 | Initializes FreeModeData +0x0C to 1 |
| `Scene::StageConfig::updateLevel(int)` | 0x9331C | 0x94CAC | Stores index at StageConfig +0xB04 and refreshes localized label |
| `Scene::StageConfig::updateLevelPicker()` | 0x937D4 | 0x9516C | Reads LargePicker selection and commits it through updateLevel |
| `Scene::StageConfig::updateCharacterSelect()` | 0x938C8 | 0x95260 | Passes +0xB04 as fourth TeamConfig setter argument |
| `Scene::TeamConfig::setStageConfig(int,int,int,int)` | 0xAE5A4 | 0xAFFEC | Stores fourth argument at TeamConfig +0x1E0 |
| `Scene::Game::startFreeGame(FreeModeData const&)` | 0x3A0D8 | 0x3B300 | Copies FreeModeData +0x0C to Game +0xA7F0; validates <=4 |
| `SaveData::Level::Level()` | 0xE6B20 | 0xE8964 | Default saved maximum is 3 |
| `Congraturation::updateAddEpilogue()` | 0xCF4F0 | 0xD1150 | All-S-Rank branch sets saved level to 4 |
| `Congraturation::updateAddScenario()` | 0xCF550 | 0xD11B0 | All-S-Rank branch sets saved level to 4 |
| `Congraturation::updateTotalRank()` | 0xCFB60 | 0xD17C0 | If current saved level is 3 and all-S-Rank succeeds, sets it to 4 |

ARMv6 and ARMv7 agree on the object offsets, defaults, picker argument flow, saved unlock ceiling, startFreeGame assignment/validation, and difficulty consumers. Their instruction addresses differ as shown.

## 6. Naming and evidence boundary

Use these descriptive names in future notes:

- `FreeModeData::levelIndex` for the value at `FreeModeData +0x0C`;
- `StageConfig::selectedLevelIndex` for `StageConfig +0xB04`;
- `Game::freeMapLevelIndex` (or `freeMapDifficultyIndex`) for `Game +0xA7F0`;
- `SaveData::Level::maximumUnlockedIndex` for the saved integer controlling the picker count.

These are evidence-based descriptive names for the port/documentation, not recovered original C++ member names. The original binary field is still accessed by raw offsets.

The numeric values and labels are confirmed by the supplied v2.0.0 English strings resource and both ARM slices. This note does not claim that Story mode or online/network mode has the same five-level setting, nor does it infer the design intent of unrelated Game offsets such as +0xA890.
