# stage.dat — StoryStageData native layout

Status: the complete prefix consumed by `StoryStageData::load()` is decoded and covered by a read-only inspector. The supplied file has 420 bytes; the loader consumes its first 180 bytes as ten 18-byte records and expands those values into ten 72-byte runtime rows. The remaining 240 bytes are preserved as opaque trailing data. Their format is not established.

## Native resource and call path

| Routine | ARMv7 address | ARMv6 address | Confirmed role |
|---|---:|---:|---|
| `StoryStageData::load()` | 0xBDCE4 | 0xBF7C8 | Loads the resource and decodes ten stage rows |
| `FileManager::ReadResourceData(NSString*)` call inside load | 0xBDD44 | 0xBF828 | Reads the `stage.dat` resource |
| `StoryStageData::getGeneral(int,int) const` | 0xBDB34 | 0xBF628 | Retrieves one 32-bit general value |
| `StoryStageData::getItem(int,int) const` | 0xBDC38 | 0xBF720 | Copies five 32-bit item values |
| `Scene::Game::initState(int)` | 0x1B744 | 0x1C3A8 | Uses the stage data during state initialization |

The resource name passed to `ReadResourceData` is the constant string `stage.dat`. In the inspected executable slices, this is the `StoryStageData::load()` resource path. The ten-iteration loop increments the stage-row pointer by 72 bytes and stops at stage count 10:
- ARMv7: stage counter / 72-byte row advance at 0xBDE00–0xBDE18.
- ARMv6: corresponding loop at 0xBF8E0–0xBF8FC.

The ARMv6 and ARMv7 paths use the same record ordering, signed-byte loads, stage count, and runtime row stride.

## On-disk record layout

Each stage occupies exactly 18 bytes. All 18 values are read using signed-byte loads (`ldrsb`) and sign-extended into 32-bit runtime integers.

| Stage-relative offset | Width | Disk field | Runtime destination |
|---:|---:|---|---|
| 0x00 | s8 | General value, selector 1 | Row +0x00 |
| 0x01 | s8 | General value, selector 2 | Row +0x18 |
| 0x02 | s8 | General value, selector 3 | Row +0x30 |
| 0x03–0x07 | 5 × s8 | Five item values, selector 1 | Row +0x04, +0x08, +0x0C, +0x10, +0x14 |
| 0x08–0x0C | 5 × s8 | Five item values, selector 2 | Row +0x1C, +0x20, +0x24, +0x28, +0x2C |
| 0x0D–0x11 | 5 × s8 | Five item values, selector 3 | Row +0x34, +0x38, +0x3C, +0x40, +0x44 |

This is the actual disk ordering: **three general values first**, followed by the five item values for selector 1, then selector 2, then selector 3. It is not three contiguous six-byte records on disk.

The runtime layout is three consecutive 24-byte records per stage:

| Selector | Record start | General field | Five item fields |
|---:|---:|---:|---|
| 1 | Row +0x00 | +0x00 | +0x04..+0x14 |
| 2 | Row +0x18 | +0x18 | +0x1C..+0x2C |
| 3 | Row +0x30 | +0x30 | +0x34..+0x44 |

Therefore:
- one stage: 3 × 24 = 72 bytes in memory;
- ten stages: 10 × 72 = 720 bytes in memory;
- source file prefix consumed: 10 × 18 = 180 bytes.

## Getter and gameplay consumers

`getGeneral(stageIndex, selector)` computes the address:

`this + 72 * stageIndex + 24 * selector - 24`

and returns the 32-bit value at the start of that 24-byte record. The same formula is implemented in both slices.

`getItem(stageIndex, selector, out)` uses the selector minus one to find the corresponding 24-byte record, then copies five 32-bit values from offsets +0x04, +0x08, +0x0C, +0x10, and +0x14. The native getter therefore uses selectors 1, 2, and 3 for the three records; preserve that selector convention rather than silently making it zero-based.

In the scenario-0 branch of `Scene::Game::initState(int)`:
- the stage index is loaded from `Game +0xA7E0`;
- the original state-index argument is passed unchanged as the getter selector;
- `getGeneral`'s return value is stored at `STATE_DATA +0x14`;
- the five values from `getItem` are copied into the five-slot array at `STATE_DATA +0x28`;
- this stage-data path is taken when the initialized state index differs from `Game +0xA7E8`; the current-state branch uses a separate in-memory source.

The wrapper `Scene::Game::initState()` invokes `initState(int)` for state indices 0, 1, 2, and 3 (ARMv7 0x1B8D4; ARMv6 0x1C544). This exposes an important selector boundary: both getters calculate their record address using `selector - 1`. Selectors 1, 2, and 3 address the three records recovered from `stage.dat`; selector 0 calculates an address 24 bytes before the table base. The current-state branch avoids the stage-data getters when the argument equals `Game +0xA7E8`, but the inspected instructions do not by themselves establish whether selector 0 can reach the stage-data branch in every scenario. Do not silently add one to the argument or treat selector 0 as a fourth on-disk record; preserve this as an unresolved reachability condition until the value/lifecycle of `Game +0xA7E8` is confirmed for the relevant startup path.

The precise game-facing meaning of every general value and every item code is not assigned here; the native read/write layout is the verified result.

## Supplied file measurements

- File size: 420 bytes (0x1A4).
- SHA-256: `e424ec82a97e096e13c6eff2024f9a967e6a0821d200028991b6914c48ae7512`.
- Native-consumed prefix: 180 bytes (0x00–0xB3).
- Opaque tail: 240 bytes (0xB4–0x1A3).
- Tail SHA-256: `f8b760ee3e9f3bbad510e0a5a71b091416a7af59f14eadd3008b0dfe38337fad`.

The parsed values in the supplied archive are:

| Stage | General selectors 1 / 2 / 3 | Items selector 1 | Items selector 2 | Items selector 3 |
|---:|---|---|---|---|
| 1 | -1 / -1 / 1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 |
| 2 | -1 / 9 / -1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 |
| 3 | 10 / -1 / -1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 |
| 4 | 3 / 2 / -1 | 3, -1, -1, -1, -1 | 2, -1, -1, -1, -1 | -1, -1, -1, -1, -1 |
| 5 | 3 / 2 / -1 | 9, -1, -1, -1, -1 | 1, -1, -1, -1, -1 | -1, -1, -1, -1, -1 |
| 6 | 3 / 2 / 1 | 8, -1, -1, -1, -1 | 0, -1, -1, -1, -1 | 0, -1, -1, -1, -1 |
| 7 | 3 / 2 / 1 | 3, 19, -1, -1, -1 | 0, 11, -1, -1, -1 | 10, 2, -1, -1, -1 |
| 8 | 3 / 4 / 5 | 13, 18, -1, -1, -1 | 11, 22, -1, -1, -1 | 15, 23, -1, -1, -1 |
| 9 | 3 / 6 / 1 | 12, 28, 29, -1, -1 | 12, 13, 21, 20, -1 | 20, 12, 13, -1, -1 |
| 10 | 6 / 4 / 5 | 20, 21, 28, 25, -1 | 21, 22, 17, -1, -1 | 4, 25, 23, -1, -1 |

The 240-byte tail is nonempty and contains structured-looking values, but `StoryStageData::load()` does not read it: the function completes after ten 18-byte rows. This proves non-consumption by this loader, not the tail's global meaning. The inspector preserves the bytes as opaque data.

`new_stage.dat` is not a separate bundle resource. It is the `NSUserDefaults` key used by the distinct `SaveData::NewStage::load()/save()` path (ARMv7 load at 0xEED9C; ARMv6 load at 0xF0D74). The value is an `NSData` preference blob; its 40-flag layout is documented in [NEW_STAGE_DATA_NOTES.md](NEW_STAGE_DATA_NOTES.md). It is unrelated to the 240-byte tail of `stage.dat`.

## Read-only inspector

`tools/inspect_stage_data.py` parses the ten 18-byte rows, exposes all signed values, and preserves every trailing byte as `trailing_data_hex`.

Run:

    python tools/inspect_stage_data.py path/to/stage.dat
    python tools/inspect_stage_data.py path/to/stage.dat --json
    python -m unittest discover -s tests -v

Four tests cover signed-byte decoding, the exact disk ordering, runtime expansion dimensions, tail preservation, and rejection of a file shorter than the 180 bytes read by the native loader.


## Tail ownership and whole-loader disposition — 2026-12-09

The 240-byte suffix is not merely absent from the ten-row decoder; the complete resource-loading path shows that it is discarded:

- `StoryStageData::load()` obtains the `stage.dat` bytes into a local `std::string` (ARMv7 `0xBDD44`, ARMv6 `0xBF828`).
- Its only record loop executes ten iterations. Each iteration consumes 18 signed bytes and advances the destination by 72 bytes. The loop terminates at stage index 10 (ARMv7 `0xBDE00–0xBDE18`; ARMv6 `0xBF8E0–0xBF8FC`).
- The function then destroys the local string and returns. There is no cursor advance to `0x1A4`, second parse phase, or copy of the `0xB4..0x1A3` suffix into StoryStageData.
- The only direct call to `StoryStageData::load()` in each supplied executable slice is the startup call from the manager initializer (ARMv7 `0xDFE8C`; ARMv6 `0xE1C7C`). No alternate stage.dat loader is identified in the disassembly.

**Scoped conclusion:** all 240 trailing bytes are ignored by the supplied native `StoryStageData::load()` implementation in both ARMv6 and ARMv7. They are not retained in the singleton through this load path. Their purpose in the file format, or in other versions/tools, remains unknown. Preserve them in the inspector and any future read/write format model; do not delete or reinterpret them merely because this executable ignores them.

This is analogous to the 900-byte map tail: both are real on-disk bytes, but the inspected native loader skips/omits them. It does not imply the two tails share a format or purpose.
