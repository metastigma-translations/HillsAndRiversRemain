# Free Map — campaign unlock progression and in-app purchase state

Status: the main campaign unlock chain, actual-map-ID mapping, and the first nine purchase markers are traced from native ARMv7 and cross-checked against ARMv6. This note separates map availability, “new” notifications, first-clear achievements, and IAP bookkeeping. Do not treat these as one shared flag array.

## 1. Four independent state stores

| Store | Shape | Meaning established here |
|---|---|---|
| `SaveData::Stage` | `bool[40]` | A map is available/selectable. `Scene::Free::isReleaseMap(id)` reads this array. |
| `SaveData::NewStage` | `bool[40]` | A pending “new map” notification; selecting the map clears the marker. See [NEW_STAGE_DATA_NOTES.md](NEW_STAGE_DATA_NOTES.md). |
| `SaveData::Achievement::FreeMap` | 40 records | Per-map achievement/medal data. Byte +0 is the first-clear marker used by the campaign unlock chain. Other record bytes are separate medal/score data; their user-facing labels are not assigned here. |
| `SaveData::FreeMapPurchase` | Two `bool[9]` arrays plus byte +0x12 | Purchase bookkeeping for nine two-map product groups. The first array is written by StoreKit product callbacks and read by the Free Map UI. The second array has no confirmed external consumer in this audit. |

The numeric indices in all 40-entry arrays are **actual map IDs** (0–39). The menu list has its own visual order and must be translated through `sortedFreeMapNo()` / `originalFreeMapNo()`.

## 2. Visual groups and actual map IDs

The campaign unlock ladder is expressed below in **visual list positions**. Actual map IDs are shown alongside so the values used in save arrays are unambiguous.

| Visual positions | Actual map IDs | Unlock event |
|---:|---|---|
| 10–13 | 24, 28, 14, 34 | Initial four additional scenarios, opened by the AddScenario route in `Scene::Congraturation::updateTotalRank()` |
| 14–15 | 38, 30 | First pair released after all four maps at positions 10–13 have first-clear markers |
| 16–17 | 35, 33 | Released after both maps at positions 14–15 have first-clear markers |
| 18–19 | 26, 32 | Released after both maps at positions 16–17 have first-clear markers |
| 20–21 | 11, 29 | Released after both maps at positions 18–19 have first-clear markers |
| 22–39 | 10, 31, 21, 36, 37, 27, 25, 12, 39, 22, 23, 19, 16, 20, 13, 15, 17, 18 | Final 18-map group; released after both maps at positions 20–21 have first-clear markers |

### Nine purchase products map to pairs within the final group

`Scene::BuyMap::getPurchaseNo()` reads the selected actual map ID from `this + 0x480`, converts it to visual position using `originalFreeMapNo()`, then calculates:

`purchaseIndex = (visualPosition - 22) / 2`

The nine product IDs therefore correspond to these fixed pairs:

| Product index | Visual positions | Actual map IDs |
|---:|---:|---|
| 0 | 22–23 | 10, 31 |
| 1 | 24–25 | 21, 36 |
| 2 | 26–27 | 37, 27 |
| 3 | 28–29 | 25, 12 |
| 4 | 30–31 | 39, 22 |
| 5 | 32–33 | 23, 19 |
| 6 | 34–35 | 16, 20 |
| 7 | 36–37 | 13, 15 |
| 8 | 38–39 | 17, 18 |

`BuyMap::buy()` obtains the product identifier using this index and starts the individual purchase. `BuyMapAll::buy()` uses the separate `getProductAll()` identifier.

## 3. Campaign unlock sequence

### Initial four maps

`Scene::Congraturation::updateTotalRank()` has an AddScenario branch. When the initial AddScenario map at visual position 10 is not yet available, the branch opens the AddScenario screen and sets both `Stage` and `NewStage` for positions 10, 11, 12, and 13 (using `sortedFreeMapNo(position)` to obtain actual map IDs), then saves both arrays.

ARMv7 routine: `0xCFB60`; ARMv6: `0xD17C0`.

### First-clear-driven pairs

On result handling, `Scene::Result::reserveMedal()` records the current map's achievement data. `Scene::Result::reserveAddFreeMap()` then runs only when its first-clear guard at `this + 0xC9C` is set. It uses the current actual map ID from `Game + 0xA7E0` and tests the five groups in order:

1. `isFirstStepMapClear(currentMapId)`: first-clear byte +0 of all maps at visual positions 10–13 must be set, with the current map treated as the map being cleared in this result.
2. `isSecondStepMapClear(currentMapId)`: same test for positions 14–15.
3. `isThirdStepMapClear(currentMapId)`: positions 16–17.
4. `isFourthStepMapClear(currentMapId)`: positions 18–19.
5. `isFifthStepMapClear(currentMapId)`: positions 20–21.

The first satisfied group releases the next group. Each release routine writes `true` to the corresponding actual-ID entries in both `SaveData::Stage` and `SaveData::NewStage`, then saves both arrays.

| Routine | ARMv7 | ARMv6 | Visual positions released |
|---|---:|---:|---:|
| `reserveAddFreeMap()` | 0x53828 | 0x54B9C | Dispatches the next step after first clear |
| `releaseSecondStepMap()` | 0x537A8 | 0x54B1C | 14–15 |
| `releaseThirdStepMap()` | 0x53728 | 0x54A9C | 16–17 |
| `releaseFourthStepMap()` | 0x536A8 | 0x54A1C | 18–19 |
| `releaseFifthStepMap()` | 0x53628 | 0x5499C | 20–21 |
| `releasePurchaseMap()` | 0x530F8 | 0x5446C | 22–39 |

The final `releasePurchaseMap()` routine iterates over nine hard-coded `std::pair<int,int>` thresholds `(1,1)` through `(1,9)`. It compares each pair against the fixed pair `(1,9)`; all nine comparisons pass. For each pair it sets the two corresponding actual-ID entries in `Stage` and `NewStage`. Thus the native campaign path releases all 18 maps in visual positions 22–39 after the fifth pair is first-cleared; this is not conditional on the nine IAP purchase flags in `FreeMapPurchase`.

### Title-side release path

`Scene::Title::releasePurchaseMap()` is a second path. It checks first-clear byte +0 for the maps at visual positions 20 and 21. When both are set, it iterates over the final nine pairs and ensures the corresponding map IDs are marked in `Stage` and `NewStage`. This is consistent with the result-side release and provides a title-screen path to reconcile the final map availability.

ARMv7: `0x56100`; ARMv6: `0x575FC`.

## 4. In-app purchase bookkeeping

### Object layout

The constructor at `SaveData::FreeMapPurchase::FreeMapPurchase()` initializes:

| Object offset | Size | Native field |
|---:|---:|---|
| +0x00–+0x08 | 9 bytes | First `boost::array<bool, 9>` |
| +0x09–+0x11 | 9 bytes | Second `boost::array<bool, 9>` |
| +0x12 | 1 byte | Initialization byte |

Both arrays and the byte at +0x12 are initialized to false/zero. `init()` sets +0x12 to one if it is zero.

### Product completion

`Manager::bought(NSString*)` compares the completed product identifier against `getProductId(0)` through `getProductId(8)`.

- If an individual ID matches, it loads `FreeMapPurchase`, sets the corresponding element in the **first** 9-entry array to true, and saves.
- If no individual ID matches, it compares against `getProductAll()`. On a match, it loads the object, sets all nine entries in the first array to true, and saves.
- The second 9-entry array is not written by this callback.

`Manager::addCompleteTransaction(NSString*)` calls `Manager::bought(productID)` first, then dispatches the active scene's `completeTransaction()` callback.

| Routine | ARMv7 | ARMv6 |
|---|---:|---:|
| `SaveData::FreeMapPurchase::init()` | 0xD9C94 | 0xDBA10 |
| `SaveData::FreeMapPurchase::load()` | 0xDA37C | 0xDC100 |
| `SaveData::FreeMapPurchase::save() const` | 0xDACB0 | 0xDCA34 |
| `SaveData::FreeMapPurchase::FreeMapPurchase()` | 0xDB398 | 0xDD124 |
| `Manager::bought(NSString*)` | 0xDED38 | 0xE0B04 |
| `Manager::addCompleteTransaction(NSString*)` | 0xDF500 | 0xE12DC |
| `Scene::BuyMap::getPurchaseNo() const` | 0x67954 | 0x690B8 |
| `Scene::BuyMap::completeTransaction()` | 0x678C4 | 0x69028 |
| `Scene::BuyMapAll::completeTransaction()` | 0xF0548 | 0xF2540 |
| `Scene::BuyMapRestore::completeTransaction()` | 0xF14F0 | 0xF34EC |
| `Scene::Free::initMapState()` | 0x5A1A0 | 0x5B814 |

The two architecture slices have the same object layout and purchase-index logic.

### What the inspected purchase callbacks do — and do not do

The three `completeTransaction()` methods on the BuyMap, BuyMapAll, and BuyMapRestore subscenes only update their own UI/status bytes. They do not write to `SaveData::Stage` or `SaveData::NewStage`.

The individual completion sequence is therefore:

1. Record the product purchase in `FreeMapPurchase[0..8]`.
2. Notify the active scene through its virtual `completeTransaction()` handler.
3. Update the purchase panel's local success/display state.

No direct Stage/NewStage unlock is performed by `Manager::bought()` or these three inspected completion handlers. Keep this distinction; do not model an IAP flag as an available-map flag.

### How the Free Map screen consumes the purchase flags

`Scene::Free::initMapState()` reads the first 9-entry purchase array. For each false entry it sets the corresponding menu-vector element (indices 11–19) to one and increments the count of unpurchased entries.

It also sets the scene byte `this + 0x1FDC` to one when either:

- the map at visual position 22 is not yet released in `SaveData::Stage`; or
- no unpurchased product flags remain.

`Scene::Free::drawFree()` draws the two purchase buttons only when `this + 0x1FDC` is zero. Thus the purchase flags affect the purchase UI state; the actual map availability check remains in `SaveData::Stage`.

### Restore callbacks

`Manager::addRestoreTransaction()` dispatches the active scene's virtual `restoreTransaction()` callback. The inspected implementations for `Scene::BuyMap`, `Scene::BuyMapAll`, and `Scene::BuyMapRestore` are empty (`bx lr`). This establishes only that these three scene callbacks do not alter the local purchase flags; it does not establish the behavior of every StoreKit or platform-level restore path.

## 5. Persistence codec — still open

`FreeMapPurchase::load()` and `save()` use `NSUserDefaults` and `NSData`. Unlike `NewStage`, this class does not expose a simple unencoded 40/168-byte layout. The load/save path calls:

- `createKeyTable(unsigned char*, int, int)`;
- `decodeBinary(unsigned char*, unsigned char*, int)`;
- `checkHashCode(unsigned char*, int)`, which invokes SHA-256 and compares a 32-byte digest.

The exact preference key, full stored blob layout/length, and meaning of the second 9-entry array are not established in this note. Do not reuse the `NewStage` serialization format for this object.

## 6. Open questions

1. What is the semantic purpose of the second `bool[9]` array at object offset +0x09?
2. What is the exact `NSUserDefaults` key and byte-level format generated by `createKeyTable()/decodeBinary()`?
3. Which consumers read the menu-vector entries 11–19, and what exact per-product visual state do they represent?
4. Why does the campaign path release all 18 maps at positions 22–39 independently of the IAP purchase markers? The native state flows are distinct, but the intended product/design relationship is not inferred here.
5. Is there another IAP-related path outside the inspected completion callbacks that translates purchase markers into map availability? No such Stage/NewStage writer is established by the current call-path trace.

## Evidence boundary

The layouts, function addresses, pair mappings, and write paths above are native-code observations cross-checked between ARMv6 and ARMv7. No game binary was modified. No purchase blob from a live device or StoreKit transaction log was available, so the custom persistence codec and actual StoreKit environment remain unvalidated.
