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

## Remaining unknowns

- Why the serialized prefix is exactly `[1, 0]`; the loader currently ignores it.
- Whether any older/newer preference variants exist; only the supplied executable's reader and writer were inspected.
- A full human-readable mapping of all 40 indices to their displayed map names.
- Whether callers elsewhere can mutate the flags through additional paths not covered by the identified unlock/acknowledgement paths.

No standalone preference file is available in the reduced game-resource archive, and none is needed to establish this layout.
