# SaveData::NewStage — persisted Free Map “new” markers

Status: the native persistence layout and principal game-facing lifecycle are decoded in both ARMv6 and ARMv7. The string `new_stage.dat` is an `NSUserDefaults` key, not a standalone bundle resource.

## Correct resource identity

`SaveData::NewStage::load()` calls `NSUserDefaults standardUserDefaults`, then `objectForKey:@"new_stage.dat"`. If the result is nil, the function returns. Otherwise it asks the returned object for `bytes` and copies the stored values into the in-memory flag array.

`SaveData::NewStage::save()` creates an `NSData` object and stores it with `setObject:forKey:@"new_stage.dat"`, then calls `synchronize`.

Therefore:

- `new_stage.dat` is the preference key naming an `NSData` value.
- It is not read through `FileManager::ReadResourceData` in these methods.
- There is no separate `new_stage.dat` bundle file required for this code path.
- Do not confuse this preference blob with the 420-byte `stage.dat` resource or its 240-byte unconsumed tail.

This corrects the earlier description of `new_stage.dat` as a missing standalone resource.

## Native method addresses

| Routine | ARMv7 | ARMv6 | Confirmed role |
|---|---:|---:|---|
| `SaveData::NewStage::NewStage()` | 0xEED50 | 0xF0D28 | Initializes all 40 flags to false |
| `SaveData::NewStage::load()` | 0xEED9C | 0xF0D74 | Reads the preference value and fills the flags |
| `SaveData::NewStage::save() const` | 0xEEE0C | 0xF0DE4 | Serializes and stores the flags |
| `Scene::Result::toNextStage()` | 0x53B80 | 0x54F00 | Marks a newly unlocked stage |
| `Scene::Result::releasePurchaseMap()` | 0x530F8 | 0x5446C | Marks newly released map entries |
| `Scene::Result::releaseSecondStepMap()` | 0x537A8 | 0x54B1C | Marks the two released map entries |
| `Scene::Free::endNewStage(int)` | 0x5DA3C | 0x5F08C | Clears one “new” marker and saves |
| `Scene::Free::isNewStagePage(int) const` | 0x5E044 | 0x5F708 | Checks markers for a Free Map page |
| `Scene::Free::hasNewStage() const` | 0x5E4C0 | 0x5FB88 | Checks whether any of the 40 markers is set |
| `Scene::TitlePicker::hasNewStage() const` | 0xBA350 | 0xBBDE4 | Checks whether any marker is set for the title screen |
| `Scene::TitlePicker::drawNewStage(bool) const` | 0xBA590 | 0xBC024 | Draws the title-screen new-stage indicator |

The ARMv6 and ARMv7 load/save bodies have the same data order and copy lengths.

## In-memory layout

The class contains a `boost::array<bool, 40>` beginning at `this`. The constructor calls `std::fill(this, this + 40, false)`.

The 40 booleans occupy 40 bytes in memory. They are individual boolean entries, not a packed 40-bit integer.

## Stored NSData layout

The save routine builds a `std::vector<int>`:

1. Reserves space for 42 integers.
2. Appends integer `1`.
3. Appends integer `0`.
4. Appends the 40 boolean entries through `ipl::copy`, converting each `bool` to an `int`.

It then creates an `NSData` from the vector's bytes. The byte length is calculated as `vector.size() * 4`, which is 42 × 4 = 168 bytes.

| Byte offset | Width | Stored value | Status |
|---:|---:|---|---|
| 0x00 | 4 | Integer 1 | Written by save; not read by load |
| 0x04 | 4 | Integer 0 | Written by save; not read by load |
| 0x08 | 4 | Flag 0, as int 0 or 1 | Confirmed |
| 0x0C | 4 | Flag 1, as int 0 or 1 | Confirmed |
| ... | ... | ... | ... |
| 0xA4 | 4 | Flag 39, as int 0 or 1 | Confirmed |

Total stored length: **168 bytes (0xA8)**.

The two prefix words are emitted on every save, but `load()` skips both. Their semantic purpose is not established; do not label them as a version, checksum, or reserved field without further evidence.

The bytes are the native 32-bit integer representation used by the ARM application. Both supplied slices are little-endian ARM.

## Load behavior and bounds limitation

The loader performs this sequence:

1. Obtains `NSUserDefaults standardUserDefaults`.
2. Gets the object for key `new_stage.dat`.
3. Returns immediately if that object is nil.
4. Calls `bytes` on the returned object.
5. Copies from byte offset +8 through byte offset +168, interpreting the source as 40 integers and the destination as 40 booleans.

The native copy is `std::__copy<int*, bool*>`, not a 160-byte `memcpy`: every integer is converted to `bool`.

The inspected method does **not** call `length` and does not check that the returned object is an `NSData` of at least 168 bytes before copying. The native implementation therefore assumes a correctly typed, sufficiently long preference value. This is a confirmed missing validation in this method; it is not evidence that a malformed value was present or that a crash was observed.

If the key is absent, `load()` leaves the current array unchanged. For a newly constructed singleton, the constructor has already initialized all 40 entries to false.

## Game-facing meaning of the 40 flags

The flags are **new/unacknowledged Free Map stage markers**, distinct from the separate `SaveData::Stage` availability array.

The distinction is supported by the native callers:

- `Scene::Result::toNextStage()` checks the corresponding `SaveData::Stage` entry. If that entry was not already set, it sets and saves the availability flag, then sets and saves the corresponding `NewStage` flag.
- The Free Map release handlers, including `releaseSecondStepMap()` and `releasePurchaseMap()`, set matching entries in both `SaveData::Stage` and `SaveData::NewStage` when map entries become available.
- `Scene::Free::isNewStagePage(int)` resolves the page's map numbers through `sortedFreeMapNo` and checks the corresponding `NewStage` entries.
- `Scene::Free::hasNewStage()` and `Scene::TitlePicker::hasNewStage()` scan all indices 0–39 and return true when any marker is set.
- `Scene::TitlePicker::drawNewStage(bool)` uses that result to draw the new-stage indicator.
- `Scene::Free::endNewStage(int)` clears the selected marker and immediately calls `NewStage::save()`. The map-selection touch path invokes it before opening `MapDetail::show`; the paired-map path clears both markers before opening `BuyMap::show`.

Thus `SaveData::Stage` records whether a map is available, while `SaveData::NewStage` records whether its “new” notification is still pending. The exact human-readable name/content assigned to every numeric index is not derived here; the UI maps those indices through `sortedFreeMapNo`.

The campaign progression and IAP purchase-marker systems are documented separately in [FREE_MAP_UNLOCK_NOTES.md](FREE_MAP_UNLOCK_NOTES.md). In particular, do not treat `FreeMapPurchase` flags as `Stage` or `NewStage` values.

## Mapping the 40 flags to Free Map entries

The 40 flag indices are **actual Free Map IDs** (0–39), not the visual list positions. The visual Free Map list uses a separate permutation stored in the native global array `FreeMaps`.

### Native mapping functions

| Routine / data | ARMv7 | ARMv6 | Confirmed behavior |
|---|---:|---:|---|
| `sortedFreeMapNo(int)` | 0xE5AC0 | 0xE78FC | Bounds-checks a list position, then returns `FreeMaps[position]` |
| `originalFreeMapNo(int)` | 0xE5A74 | 0xE78B0 | Finds an actual map ID in the same 40-entry array and returns its visual list position |
| `FreeMaps[40]` | 0x101650 | 0x103650 | Static 40-element integer permutation |
| `Scene::Free::getStageNo(int page, int slot) const` | 0x591A4 | 0x5A79C | Computes `page * 6 + slot`, rejects positions above 39, and calls `sortedFreeMapNo` |
| `Scene::MapDetail::show(int)` | 0x62A04 | 0x64150 | Stores the actual map ID and opens the corresponding detail view |
| `Scene::MapDetail::loadResource()` | 0x62084 | 0x637B8 | Builds the map-detail asset and `MapInfo` localized-string lookup from the stored map ID |

The `FreeMaps` array was read from the executable in both slices. Both copies are byte-identical; all 40 values are unique and cover the complete range 0–39.

`getStageNo(page, slot)` therefore addresses a six-slot visual page and converts that visual position into the actual map ID used by the save arrays. Positions 0–35 fill pages 0–5; positions 36–39 occupy the first four slots of page 6.

### Complete visual-order to actual-ID mapping

The description column is a concise rendering of the corresponding entry in `English.lproj/MapInfo.strings`. `MapInfo` contains 40 keys, `00` through `39`; `Scene::MapDetail` builds the localization lookup from its stored actual map ID and requests the `MapInfo` table. These are scenario descriptions, not recovered official map titles.

| List position | Page / slot | Actual map ID | Thumbnail file | MapInfo description |
|---:|---:|---:|---|---|
| 0 | 0 / 0 | 0 | `freemap_stage_001.png` | Alan faces his former comrade Dean |
| 1 | 0 / 1 | 1 | `freemap_stage_002.png` | Alan confronts the Sandian army |
| 2 | 0 / 2 | 2 | `freemap_stage_003.png` | Alan is ordered to invade peaceful Frost |
| 3 | 0 / 3 | 3 | `freemap_stage_004.png` | The war in Frost; suspicion about General Claude |
| 4 | 0 / 4 | 4 | `freemap_stage_005.png` | Viola allies with Sandia to protect her country |
| 5 | 0 / 5 | 5 | `freemap_stage_006.png` | Dean appears when all hope seems lost |
| 6 | 1 / 0 | 6 | `freemap_stage_007.png` | Alan learns the peaceful world Claude sought |
| 7 | 1 / 1 | 7 | `freemap_stage_008.png` | Dean hides; an unknown army appears |
| 8 | 1 / 2 | 8 | `freemap_stage_009.png` | The true enemies reveal themselves |
| 9 | 1 / 3 | 9 | `freemap_stage_010.png` | Alan finds something worth fighting for against Zelgius |
| 10 | 1 / 4 | 24 | `freemap_stage_025.png` | Capture every castle |
| 11 | 1 / 5 | 28 | `freemap_stage_029.png` | Secure the stables for long-range attacks |
| 12 | 2 / 0 | 14 | `freemap_stage_015.png` | Fortress bristling with cannons |
| 13 | 2 / 1 | 34 | `freemap_stage_035.png` | Where the turmoil began |
| 14 | 2 / 2 | 38 | `freemap_stage_039.png` | Strategic duel across the river |
| 15 | 2 / 3 | 30 | `freemap_stage_031.png` | Viola's whereabouts during the first battle with Julius |
| 16 | 2 / 4 | 35 | `freemap_stage_036.png` | Unconventional bridges |
| 17 | 2 / 5 | 33 | `freemap_stage_034.png` | After Damon and Saki finish their first mission |
| 18 | 3 / 0 | 26 | `freemap_stage_027.png` | Four nations with castles clash |
| 19 | 3 / 1 | 32 | `freemap_stage_033.png` | Zelgius travels to the Netherworld to find a servant |
| 20 | 3 / 2 | 11 | `freemap_stage_012.png` | Teleport between three isolated areas |
| 21 | 3 / 3 | 29 | `freemap_stage_030.png` | Claude's battle in Sandia |
| 22 | 3 / 4 | 10 | `freemap_stage_011.png` | Use bombs to blast enemies |
| 23 | 3 / 5 | 31 | `freemap_stage_032.png` | Dean flees from the battle against Julius |
| 24 | 4 / 0 | 21 | `freemap_stage_022.png` | Teleport between two isolated areas and special bases |
| 25 | 4 / 1 | 36 | `freemap_stage_037.png` | Immediately after Saki and Damon meet |
| 26 | 4 / 2 | 37 | `freemap_stage_038.png` | Speed-ups appear frequently |
| 27 | 4 / 3 | 27 | `freemap_stage_028.png` | Periodic lava eruptions damage bases |
| 28 | 4 / 4 | 25 | `freemap_stage_026.png` | Use terrain and timed reinforcements |
| 29 | 4 / 5 | 12 | `freemap_stage_013.png` | Forest with labyrinthine paths |
| 30 | 5 / 0 | 39 | `freemap_stage_040.png` | Ports, islands, and a periodically emerging cannon |
| 31 | 5 / 1 | 22 | `freemap_stage_023.png` | Form an alliance against enemy hordes |
| 32 | 5 / 2 | 23 | `freemap_stage_024.png` | Bridges appear and disappear periodically |
| 33 | 5 / 3 | 19 | `freemap_stage_020.png` | Hordes of soldiers attack |
| 34 | 5 / 4 | 16 | `freemap_stage_017.png` | Map filled with booby traps |
| 35 | 5 / 5 | 20 | `freemap_stage_021.png` | Multiple bridges change position every few turns |
| 36 | 6 / 0 | 13 | `freemap_stage_014.png` | Forces from the top and bottom attack |
| 37 | 6 / 1 | 15 | `freemap_stage_016.png` | Islands and ports |
| 38 | 6 / 2 | 17 | `freemap_stage_018.png` | Bridges change at intervals; time troop movement |
| 39 | 6 / 3 | 18 | `freemap_stage_019.png` | Navigate gimmicks and traps to take the castles |

The thumbnail number is `actual map ID + 1`, matching the native `freemap_stage_%03d.png` naming convention. The reduced archive contains all 40 corresponding English thumbnails (`001`–`040`).

### NewStage and availability use the actual ID

The native callers keep three values aligned by **actual map ID**:

- `SaveData::Stage[mapId]`: whether the map is unlocked/available.
- `SaveData::NewStage[mapId]`: whether its “new” notification is still pending.
- `SaveData::Achievement::FreeMap[mapId]`: achievement/medal data for that map.

The Free Map page code first calculates the actual ID with `getStageNo(page, slot)`, then passes that ID to the availability and NewStage checks. `MapDetail::show(mapId)` stores the same ID and uses it for the map detail assets and MapInfo lookup. Consequently, the visual list order must **not** be used directly as an index into any of these save arrays.

## Remaining unknowns

- Why the serialized prefix is exactly `[1, 0]`; the loader currently ignores it.
- Whether any older/newer preference variants exist; only the supplied executable's reader and writer were inspected.
- A full human-readable mapping of all 40 indices to their displayed map names.
- Whether callers elsewhere can mutate the flags through additional paths not covered by the identified unlock/acknowledgement paths.

No standalone preference file is available in the reduced game-resource archive, and none is needed to establish this layout.
