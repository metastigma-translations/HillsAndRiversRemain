# Free Map — campaign unlock progression and in-app purchase state

Status: the main campaign unlock chain, actual-map-ID mapping, and the first nine purchase markers are traced from native ARMv7 and cross-checked against ARMv6. This note separates map availability, “new” notifications, first-clear achievements, and IAP bookkeeping. Do not treat these as one shared flag array.

## 1. Four independent state stores

| Store | Shape | Meaning established here |
|---|---|---|
| `SaveData::Stage` | `bool[40]` | Marks a map entry as released/present in Free Map. For visual positions 22–39, this alone does **not** make the map playable: a separate purchase-vector gate can still route selection to `BuyMap`. |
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

The final `releasePurchaseMap()` routine iterates over nine hard-coded `std::pair<int,int>` thresholds `(1,1)` through `(1,9)`. It compares each pair against the fixed pair `(1,9)`; all nine comparisons pass. For each pair it sets the two corresponding actual-ID entries in `Stage` and `NewStage`. This releases all 18 entries into the Free Map catalog after the fifth pair is first-cleared, but **does not grant free playable access**: it does not change `FreeMapPurchase`, and the Free Map selection path applies a second IAP gate described in §6. The old implementation therefore makes all nine pairs available for purchase at that point, not free to play.

### Title-side release path

`Scene::Title::releasePurchaseMap()` is a second catalog-release path. It checks first-clear byte +0 for the maps at visual positions 20 and 21. When both are set, it iterates over the final nine pairs and ensures the corresponding map IDs are marked in `Stage` and `NewStage`. Like the result-side method, it does not change `FreeMapPurchase`; the entries become visible as purchase options, not automatically playable for free.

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

`Scene::Free::initMapState()` first checks whether the map at visual position 22 is released in `SaveData::Stage`. Only after that catalog entry is released does it read the first 9-entry purchase array. For each false purchase flag it sets the corresponding menu-vector element (indices 11–19) to one and increments the count of unpurchased entries.

It also sets the scene byte `this + 0x1FDC` to one when either:

- the map at visual position 22 is not yet released in `SaveData::Stage`; or
- no unpurchased product flags remain.

`Scene::Free::drawFree()` draws the two purchase buttons only when `this + 0x1FDC` is zero. More importantly, the vector is not merely decorative: `Scene::Free::mapSelectFadeIn()` reads the vector entry for the selected menu position. A value of zero calls `endNewStage()` and opens `MapDetail::show(mapId)`; a value of one clears the two corresponding new-stage markers and opens `BuyMap::show(mapIdA, mapIdB)`. Thus an unpurchased IAP pair stays paywalled even after `releasePurchaseMap()` has set its `Stage` and `NewStage` bits. `Stage` releases the catalog entries; `FreeMapPurchase` controls playable selection.

### Restore callbacks

`Manager::addRestoreTransaction()` dispatches the active scene's virtual `restoreTransaction()` callback. The inspected implementations for `Scene::BuyMap`, `Scene::BuyMapAll`, and `Scene::BuyMapRestore` are empty (`bx lr`). This establishes only that these three scene callbacks do not alter the local purchase flags; it does not establish the behavior of every StoreKit or platform-level restore path.

## 5. Where the map payloads actually live

The nine IAP pairs do **not** download their map data after purchase. The payloads are already in the supplied application bundle, inside its single `freemap.dat` container.

### Archive verification

The exact supplied ZIP was checked again against the SHA-256 recorded in the handoff:

- ZIP SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Bundle path: `Payload/国破れて山河.app/freemap.dat`.
- File size: **329,995 bytes**.
- `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Header: version 1, **40 sections**, first payload offset `0xA8`.
- All 40 indexed sections are nonempty and begin with byte `0x31` (ASCII `1`).
- Section lengths range from **5,351 to 16,320 bytes**.
- All 18 actual map IDs used by the nine IAP pairs have an existing, nonempty section in this same file.

The following table shows the 18 map-data sections corresponding to the nine purchase pairs. The length is the actual indexed section length, not an estimate.

| IAP product index | Actual map IDs | `freemap.dat` section lengths (bytes) |
|---:|---|---:|
| 0 | 10, 31 | 7,727; 8,690 |
| 1 | 21, 36 | 9,105; 6,577 |
| 2 | 37, 27 | 8,039; 7,760 |
| 3 | 25, 12 | 8,876; 9,393 |
| 4 | 39, 22 | 7,260; 9,644 |
| 5 | 23, 19 | 10,581; 8,363 |
| 6 | 16, 20 | 12,970; 7,432 |
| 7 | 13, 15 | 7,617; 9,517 |
| 8 | 17, 18 | 7,788; 16,320 |

The bundle also includes all 40 English Free Map thumbnails `freemap_stage_001.png` through `freemap_stage_040.png` (plus the detail-dialog art and purchase/new-stage UI assets). These image assets are additional confirmation, but the decisive evidence is the 40-section binary payload in `freemap.dat`.

### Native resource-loading path

The route used by the map loader is local:

1. `MapData::readPackData(int) const` has resource selectors 1 and 5 that call `FileManager::ReadResourceData(NSString*)` for `freemap.dat`, then pass the selected section index to `ReadBuffPackData`.
2. `FileManager::ReadResourceData` calls `ipl::File::readAllFileBundle(NSString*)`.
3. `readAllFileBundle` resolves the name through `ipl::File::bundlePath(NSString*)`, then calls `ipl::File::readAllFile(std::string const&)`.
4. `readAllFile` opens the resolved path with the C++ file-stream path. The section data is therefore read from the installed app bundle.

This path does not request map bytes from a server and does not depend on a successful IAP transaction to retrieve the section.

### What StoreKit and `freemap_purchase.dat` do

The IAP path is separate from the map-resource path:

- `Scene::BuyMap::connect()` calls the app delegate's `requestProductData:` with the selected product ID. The delegate uses Apple's StoreKit product-request API.
- `Scene::BuyMap::buy()` submits the selected product through the StoreKit payment path.
- StoreKit classes are present in the executable (`SKProductsRequest`, `SKPaymentQueue`).
- On purchase completion, `Manager::bought(productID)` records the matching local purchase marker and saves `SaveData::FreeMapPurchase`.
- The string `freemap_purchase.dat` is the preference key used by this local persistence object; it is **not** a separate bundle file containing map data.

The product request/transaction path handles product availability, pricing, payment, and purchase bookkeeping. The inspected callbacks do not fetch or write scenario section bytes. The map data itself is loaded independently from `freemap.dat`.

The application also contains networking for other game features; this finding is specifically about the map-resource and IAP call paths. It should not be generalized into a claim that the entire application has no network code.

### Conclusion

**The 18 maps are already present locally in the game bundle. They were not downloaded as map-content DLC when purchased.** The nine IAP product pairs are an entitlement/UI/purchase layer over map sections that are already packaged in `freemap.dat`.

If the old StoreKit/product service can no longer complete or restore a purchase, that can prevent the original purchase flow from changing the local entitlement flags. It does not mean the map data is missing from the installed application. The local payload is present even in the supplied archive where no live purchase was performed.

Evidence scope: the conclusion is proven for the supplied version-2.0.0 application archive and its ARMv6/ARMv7 executable. No live App Store transaction or current server status was tested.

## 6. The actual IAP gate in Free Map

This is the critical distinction for the port: **catalog release is not the same as unlocking gameplay**.

| Routine | ARMv7 | ARMv6 | Confirmed behavior |
|---|---:|---:|---|
| `Scene::Free::isReleaseMap(int) const` | 0x59360 | 0x5A984 | Reads only `SaveData::Stage[mapId]` |
| `Scene::Free::initMapState()` | 0x5A1A0 | 0x5B814 | After the first IAP catalog pair is released, builds the purchase-menu vector from `FreeMapPurchase[0..8]` |
| `Scene::Free::mapSelectFadeIn()` | 0x5DA6C | 0x5F0BC | Dispatches selection to `MapDetail` or `BuyMap` based on the vector entry |
| `Scene::Free::drawSelectFrame(float,int) const` | 0x5A6BC | 0x5BD68 | Draws the released-map frame/overlay using the Stage flag and the purchase vector |

### Exact selection branch

The ARMv7 `mapSelectFadeIn()` path calculates the selected vector index, reads the integer value from the menu vector, then branches:

- **value 0:** resolves the selected actual map ID, clears its `NewStage` notification with `endNewStage(mapId)`, and calls `Scene::MapDetail::show(mapId)`;
- **value 1:** calculates the two actual map IDs for the associated IAP pair, clears both notification markers, and calls `Scene::BuyMap::show(mapIdA, mapIdB)`;
- other values do not enter either of those two branches.

In ARMv6 the same two branches occur at `0x5F0BC–0x5F1C4`; the initial floating-point instructions are emitted as raw words by the available disassembler, but the integer vector read and the `MapDetail` / `BuyMap` calls are explicit.

The constructor/default purchase state is false for all nine first-array entries. `initMapState()` maps those false entries to vector value 1 at the nine purchase slots. `Manager::bought()` is the code that changes a matching first-array entry to true after StoreKit reports a completed product. Thus the map selection remains routed to `BuyMap` until the local purchase marker is true.

### What the old campaign code really does

The result/title `releasePurchaseMap()` routines set `Stage` and `NewStage` for the final 18 actual map IDs. That makes their catalog cards appear and allows the page/UI system to include them. It does **not** update the first `FreeMapPurchase[9]` array that `initMapState()` uses to construct the selection vector. So the legacy code still presents those entries as IAP products.

This corrects the earlier interpretation in this note: those methods release the IAP catalogue, not the IAP paywall.

## 7. Exact first-clear timing and group predicates

The result-screen call order was checked in the actual ARM instructions in both slices.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::Result::reserveMedal()` | 0x52C0C | 0x53F78 |
| `Scene::Result::reserveAddFreeMap()` | 0x53828 | 0x54B9C |
| `Scene::Result::show(...)` | 0x538F8 | 0x54C70 |
| Call from `Result::show` to `reserveMedal()` | 0x53AD0 | 0x54E48 |
| Immediately following call to `reserveAddFreeMap()` | 0x53AD8 | 0x54E50 |

### First-clear marker is committed before progression is tested

In `reserveMedal()`, the current actual map ID is loaded from `Game +0xA7E0`, then `Achievement::FreeMap[currentMapId].byte[0]` is read.

- If byte +0 is already nonzero, no first-clear transition is performed.
- If byte +0 is zero, the method writes 1 to that byte and sets two result-local flags: `this + 0xC34` and `this + 0xC9C`.
- After the other medal fields are processed, the achievement object is saved.
- The result caller then immediately invokes `reserveAddFreeMap()`.

At the start of `reserveAddFreeMap()`, `this + 0xC9C` is checked. If it is zero, the method returns without progressing anything. Therefore the legacy release chain is entered only on a newly recorded first clear, not on every result-screen visit or replay of an already-cleared map.

### A step predicate requires the current map to belong to that group

The predicate names can be misread as ordinary “are all these maps cleared?” queries. They are more specific.

For example, `isFirstStepMapClear(currentMapId)` visits visual positions 10, 11, 12, and 13:

- For each position it obtains the actual map ID with `sortedFreeMapNo(position)`.
- If that actual ID equals `currentMapId`, it marks that one entry as satisfied by the current result and skips reading its saved first-clear byte.
- For every other member, it reads `Achievement::FreeMap[actualMapId].byte[0]`; a zero immediately makes the predicate false.
- If `currentMapId` does not match any member of the group, the predicate returns false even when all four saved first-clear bytes are already nonzero.

The same current-member requirement is present in the two-map predicates for positions 14–15, 16–17, 18–19, and 20–21. The ARMv6 instruction sequence at 0x517DC and the ARMv7 sequence at 0x504B0 match in their comparisons, saved-byte tests, and return logic.

This means each legacy step predicate becomes true only on the **first clear of the last not-yet-cleared map in that exact group**. It does not keep returning true for later groups just because earlier groups remain completed.

### Existing sequential dispatch

`reserveAddFreeMap()` checks the five groups in order and releases the next group for the first predicate that succeeds:

| Current newly-cleared group | Predicate | Legacy release |
|---|---|---|
| 10–13 | `isFirstStepMapClear` | 14–15 |
| 14–15 | `isSecondStepMapClear` | 16–17 |
| 16–17 | `isThirdStepMapClear` | 18–19 |
| 18–19 | `isFourthStepMapClear` | 20–21 |
| 20–21 | `isFifthStepMapClear` | All 18 former-IAP entries 22–39 |

The result path therefore already contains the correct “last map in the current group first-cleared” trigger pattern. For the new free progression, the fifth transition should release only positions 22–23; additional pair predicates (or one shared pair helper) are then needed for 22–23 through 36–37 to release the next pair. Each transition remains tied to a new first-clear event.

### Startup reconciliation and legacy saves

The old title-side `Scene::Title::releasePurchaseMap()` independently marks all positions 22–39 in `Stage` and `NewStage` once positions 20–21 have first-clear records. In a new version this all-at-once catalog helper must not be used as the playable-unlock authority.

For the portable version, use an idempotent progression reconciliation derived from the achievement first-clear bytes:

1. Treat positions 10–21 as the existing free campaign prerequisite chain.
2. Unlock positions 22–23 when both 20–21 are first-cleared.
3. For each later pair, unlock it only when both maps in the immediately preceding pair have first-clear markers.
4. Re-run the calculation at result completion and when loading a save, so a save produced by an older game version can resume without the original IAP server.
5. For positions 22–39, do not trust legacy `Stage` alone: old `releasePurchaseMap()` set every such bit regardless of whether the user had purchased or played those maps. Recompute their access from first-clear progression (and decide explicitly whether to preserve verifiable locally stored purchase entitlements).
6. Preserve achievement records. Set `NewStage` only for pairs that become newly accessible under the migration policy; do not reset notifications already acknowledged by the player.

This migration rule prevents an old save's bulk catalog-release flags from accidentally making all 18 maps playable at once in the new free progression system. The separate `FreeMapPurchase` store is not needed for new purchases, since the new port has no StoreKit purchase path; any compatibility use for old paid entitlements must be decided separately.

## 8. Port requirement: replace the nine IAP gates with progressive free unlocks

For the portable version, the intended behavior is:

1. Remove the StoreKit purchase route from Free Map selection. An unlocked entry must open `MapDetail`, never `BuyMap`.
2. Reuse the nine existing visual pairs and actual map IDs; do not invent new scenarios or reorder them.
3. Unlock the first former-IAP pair (visual positions 22–23; actual IDs 10 and 31) after both maps at positions 20–21 have first-clear markers.
4. Unlock each next pair only after both maps in the preceding pair have first-clear markers:
   - 22–23 → 24–25
   - 24–25 → 26–27
   - 26–27 → 28–29
   - 28–29 → 30–31
   - 30–31 → 32–33
   - 32–33 → 34–35
   - 34–35 → 36–37
   - 36–37 → 38–39
5. When a pair is newly unlocked, set `Stage[actualMapId]` and `NewStage[actualMapId]` for both maps and persist both stores, matching the existing free additional-map behavior.
6. Use `Achievement::FreeMap[actualMapId].byte[0]` as the first-clear condition, consistent with the existing unlock ladder.
7. Recompute the progression on result completion and on title/startup reconciliation so older saves do not depend on a live purchase server.
8. Preserve existing locally saved purchase markers for compatibility, but never require them for access. Do not infer a purchase from `Stage` alone: the old `releasePurchaseMap()` path sets all 18 Stage flags even when the nine purchase flags are false.

The first-clear pair checks should be idempotent: running unlock reconciliation more than once must not clear existing progress or repeatedly re-announce a pair whose `NewStage` notification has already been acknowledged. Tests for the new C++ progression helper should cover fresh saves, each pair boundary, already-cleared later pairs, legacy saves with all 18 Stage bits set but no IAP receipts, and saves with locally recorded purchases.

### First isolated C++ policy and save-state module

A platform-independent policy and logical save-state layer now exists at `core/progression/free_map_unlocks.hpp`.

Its core types are:

- `FreeMapSaveState`: logical 40-entry arrays for `stageAvailable`, `newStagePending`, and `firstClear`.
- `ProgressionDelta`: reports whether a new first-clear was recorded and which map IDs became newly available.
- `reconcileFreeMapAvailability(storedAvailability, firstClear)`: pure calculation of all 18 former-IAP availability entries from first-clear achievements.
- `reconcileFreeMapSaveState(state)`: startup migration for a loaded logical save.
- `recordMapFirstClear(state, actualMapId)`: handles a first-clear result and notifies the pair newly unlocked by that event.
- `resolveFreeMapSelection(state, page, slot)`: maps a six-slot visual page position to its actual ID, then returns only `locked`, `open_details`, or `invalid_position`. There is deliberately no IAP/BuyMap action, and access for former-IAP IDs is recomputed from achievements rather than trusted from legacy Stage bits.

The required order is:
1. When loading a save, call `reconcileFreeMapSaveState()` before processing further result events.
2. When a result is awarded, call `recordMapFirstClear()` with the actual map ID after the result has been recorded.
3. Persist the three logical arrays through the eventual portable save manager.

Migration behavior:

- Existing availability outside the nine former-IAP pairs is preserved.
- The 18 former-IAP `Stage` values are recomputed from achievements, ignoring the legacy bulk-release bits.
- Pending `NewStage` notifications for locked former-IAP maps are cleared, because they were sometimes set by the old bulk catalog release.
- For earned former-IAP maps, an existing pending notification is preserved; an acknowledged notification stays acknowledged.
- Startup reconciliation does not invent a fresh notification merely because it repaired an old `Stage` value.

First-clear behavior:

- A genuinely new first clear is recorded once.
- When that clear completes the required preceding pair, both IDs in the next pair become available and both `NewStage` notifications are set.
- Replaying a map whose first-clear marker is already set is a no-op: no repeat unlock and no re-announcement.
- The function returns an explicit `newlyUnlocked` mask so a future UI/event layer can animate or announce only the pair that changed.

This is a pure logical save-state model, **not an implementation of the old iOS preference codec or a complete portable save-file format**. It is not yet wired to a game screen, event loop, or on-disk save manager; the portable game runtime does not exist yet.

The 17 native C++ tests in `tests/cpp/test_free_map_unlocks.cpp` cover:
1. Preservation of ordinary map availability.
2. Ignoring stale all-true legacy `Stage` bits.
3. Requiring both maps 20–21 before unlocking 22–23.
4. Sequential pair prerequisite boundaries.
5. Unlocking all nine pairs from complete first-clear progress.
6. Actual map IDs versus visual positions.
7. Input immutability for the pure policy function.
8. Clearing stale legacy `Stage` and `NewStage` flags for locked maps.
9. Preserving pending and acknowledged notifications for earned maps.
10. Setting both notification flags when a pair is newly unlocked.
11. Avoiding repeat notification on replay.
12. Advancing one pair at a time after a completed pair.
13. Rejecting out-of-range map IDs without mutation.
14. Returning `locked` for legacy bulk-unlocked IAP maps without first-clear prerequisites.
15. Returning `open_details` for both maps once their prerequisite pair is cleared.
16. Preserving ordinary released-map selection behavior.
17. Rejecting invalid page/slot positions.

The first extended CI attempt exposed a missing test namespace import; that was corrected. GitHub Actions workflow run 357 completed successfully: both the existing Python suite and the native C++ build/test job passed.

### Portable progression save chunk

A separate serializer now exists at `core/progression/free_map_save_codec.hpp`. It serializes only the logical progression state; it is **not** the complete game save file and is not binary-compatible with the old iOS preference blobs.

The fixed v1 chunk is 132 bytes:

| Offset | Size | Field |
|---:|---:|---|
| 0x00 | 8 | Magic: `HRMPROG\0` |
| 0x08 | 2 | Version, unsigned little-endian; currently 1 |
| 0x0A | 2 | Payload size, unsigned little-endian; currently 120 |
| 0x0C | 40 | `Stage[40]`, one canonical byte per flag |
| 0x34 | 40 | `NewStage[40]`, one canonical byte per flag |
| 0x5C | 40 | `firstClear[40]`, one canonical byte per flag |

The codec does not serialize the C++ object representation of `std::array<bool>`; it writes each value as exactly 0 or 1. The decoder rejects a null pointer, a size other than 132, wrong magic, unsupported version, wrong payload length, or any flag byte other than 0 and 1. A failed decode returns an empty state and a specific error code rather than partially decoded flags.

There is no checksum in this initial chunk. A checksum, outer save container, atomic file replacement, and forward-version policy belong to the still-unimplemented general save manager; they should not be retrofitted into this progression chunk without a project-wide save format decision.

The 7 codec tests in `tests/cpp/test_free_map_save_codec.cpp` verify round-trip of all three arrays, exact byte offsets, canonical booleans, truncated/null input, bad magic, unsupported version, wrong payload length, and invalid boolean rejection. GitHub Actions workflow run 365 passed both native C++ executables (13 progression/state tests + 7 codec tests); workflow run 374 also passed after adding four no-StoreKit selection tests, for 17 progression/selection tests + 7 codec tests and the existing Python suite.

## 9. Persistence codec — still open

`FreeMapPurchase::load()` and `save()` use `NSUserDefaults` and `NSData`. Unlike `NewStage`, this class does not expose a simple unencoded 40/168-byte layout. The load/save path calls:

- `createKeyTable(unsigned char*, int, int)`;
- `decodeBinary(unsigned char*, unsigned char*, int)`;
- `checkHashCode(unsigned char*, int)`, which invokes SHA-256 and compares a 32-byte digest.

The exact preference key, full stored blob layout/length, and meaning of the second 9-entry array are not established in this note. Do not reuse the `NewStage` serialization format for this object.

## 10. Open questions

1. What is the semantic purpose of the second `bool[9]` array at object offset +0x09?
2. What is the exact `NSUserDefaults` key and byte-level format generated by `createKeyTable()/decodeBinary()`?
3. Which consumers read the menu-vector entries 11–19, and what exact per-product visual state do they represent?
4. Why does the campaign path release all 18 maps at positions 22–39 independently of the IAP purchase markers? The native state flows are distinct, but the intended product/design relationship is not inferred here.
5. Is there another IAP-related path outside the inspected completion callbacks that translates purchase markers into map availability? No such Stage/NewStage writer is established by the current call-path trace.

## 11. Evidence boundary

The layouts, function addresses, pair mappings, and write paths above are native-code observations cross-checked between ARMv6 and ARMv7. No game binary was modified. No purchase blob from a live device or StoreKit transaction log was available, so the custom persistence codec and actual StoreKit environment remain unvalidated.


## 12. Actual map ID to freemap.dat section — native call path and C++ view

The actual map ID selected in Free Map is passed to the bundled freemap.dat section reader unchanged. The visual menu position is converted once by getStageNo(page, slot); there is no second visual-order mapping at the resource boundary.

ARMv7 call path:

1. Scene::Free::mapSelectFadeIn() (0x5DA6C) resolves the selected page/slot with getStageNo(page, slot). The unlocked branch opens Scene::MapDetail::show(actualMapId).
2. When the MapDetail panel is dismissed, Scene::Free::update() (0x5DB90) resolves the selected page/slot again and calls Scene::StageConfig::show(actualMapId) (0x5DC88–0x5DC98).
3. Scene::StageConfig::show(int) (0x94934) stores that value at StageConfig + 0xB08. updateCharacterSelect() reads the same field and passes it as the first argument to TeamConfig::show(int, int) (0x93938).
4. TeamConfig::show() (0xB4D90) stores the first argument at TeamConfig + 0x1D4. The FreeModeData subobject is constructed at that same offset (TeamConfig constructor call at 0xB10C0–0xB10C4).
5. TeamConfig::gameStart() (0xB3D04) passes the FreeModeData subobject to Manager::startFreeGame(). Scene::Game::startFreeGame() (0x3A0D8) copies the first word into Game + 0xA7E0 unchanged and checks that it is at most 39.
6. Scene::Game::LoadMapData() (0x37A7C) copies Game + 0xA7E0 into MapData + 0x04. MapData::readPackData() (0x6BEEC) uses that value as the section index for the freemap.dat resource selector.

Therefore, for freemap.dat, the section index is exactly the actual map ID (0–39). For example, actual map ID 31 addresses section 31. Do not pass the visual menu position directly to the DAT reader.

### Portable C++ indexed-DAT view

core/resources/indexed_dat.hpp now provides a C++17 non-owning IndexedDatView and freeMapSectionForActualId() helper.

The reader validates the existing version-1 big-endian container layout:

- BE16 version at 0x00, BE16 section count at 0x02, BE32 header size at 0x04;
- one BE32 absolute exclusive end offset per section, beginning at 0x08;
- section zero starts at headerSize; each subsequent section starts at the preceding end offset;
- all sections must be nonempty and in bounds, offsets must increase, and the final exclusive end must equal the complete file size.

freeMapSectionForActualId() accepts only a valid 40-section container and an actual map ID in [0, 39]. The returned ByteView does not own or copy bytes: the caller must keep the original file buffer alive. File I/O, ownership/storage, and integration into a future resource manager are not part of this helper.

tests/cpp/test_indexed_dat.cpp exercises variable-length sections, actual-ID lookup, invalid IDs, malformed headers, truncated tables, empty/decreasing/out-of-bounds offsets, final-size mismatch, and invalid section indexes. The indexed-DAT test executable is included in the native CI job. The same reader was also run against the supplied original freemap.dat: 329,995 bytes, SHA-256 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089, header size 0xA8, 40 nonempty sections, all beginning with 0x31, and section sizes from 5,351 to 16,320 bytes. The 40 returned views cover exactly 329,827 payload bytes.


## 13. Owning Free Map file loader

\`core/resources/free_map_resource.hpp\` now provides a move-only C++17 \`FreeMapResource\` that owns the complete file buffer instead of requiring a caller-managed byte span.

\`loadFromFile(std::filesystem::path)\` opens the file in binary mode, determines its length, reads the complete file into an owned \`std::vector<std::uint8_t>\`, validates it through \`IndexedDatView\`, and requires exactly 40 sections. \`section(actualMapId)\` returns a \`ByteView\` for the requested actual map ID (0–39). It does not interpret the contents of an individual scenario section.

Failure handling is explicit:

- Open, size-query, oversized-file, read, and allocation failures have distinct \`FreeMapResourceError\` values.
- Malformed containers return \`invalid_container\` and preserve the underlying \`IndexedDatError\` for diagnosis.
- A valid indexed DAT with a section count other than 40 returns \`wrong_section_count\`.
- A load attempt first closes the previous resource. A failed reload leaves the object unloaded instead of exposing stale bytes.
- Copy construction/assignment are disabled. Move construction/assignment transfer the owned vector and rebuild the non-owning index view against the destination buffer. Any previously returned \`ByteView\` must be considered invalid after a move, reload, or close.

\`tests/cpp/test_free_map_resource.cpp\` covers valid path loading and actual-ID access, missing files, malformed headers, wrong section counts, failed-reload behavior, move construction/assignment, and close/invalidation. The tests run in the native CI job.

The owning loader was additionally compiled with \`g++ -std=c++17 -Wall -Wextra -Werror -pedantic\` and executed against the supplied original archive's \`freemap.dat\`. It loaded 329,995 bytes, validated 40 nonempty sections, verified that each section starts with byte \`0x31\`, and exposed all 329,827 section-payload bytes. Actual ID 31 returned 8,690 bytes; actual ID 39 returned 7,260 bytes.

This is the first owned file-loading component, not yet a general ResourceManager. It has no bundle/asset-root discovery, caching, cross-resource abstraction, decompression, map-record decoding, or connection to a game state or renderer.


## 14. Free Map section payload — native-confirmed BASE_DATA seed records

The file core/resources/free_map_section.hpp now parses the section payload returned by FreeMapResource::section(actualMapId). This is the first structured layer inside each of the 40 freemap.dat sections; it is deliberately not a full terrain/tile or runtime-game-state decoder.

### Fixed section prefix and BASE_DATA input block

The native MapData::LoadMapData(bool) path checks section byte 0 for ASCII 1, then consumes a fixed 100-record input block:

- Prefix: section offsets 0x00..0x1E (31 bytes).
- BASE_DATA input starts at 0x1F.
- Exactly 100 records × 14 bytes = 0x578 bytes.
- The block ends at section offset 0x597 (exclusive).
- Record i starts at 0x1F + 14*i; record 99 begins at 0x589 and ends exactly at 0x597.

The input record fields are represented by BaseDataSeed:

| Record byte | Type | Field |
|---:|---|---|
| 0 | s8 | baseTypeIndex; -1 is the empty-slot sentinel, otherwise a base-type index |
| 1 | s8 | ownerStateIndex; 0..3 select a state/faction; -1 is neutral |
| 2 | u8 | neutralSoldierCount; copied to soldier slot 4 |
| 3–6 | s8[4] | Four numeric neighborBaseIndices; -1 means no link |
| 7 | u8 | Four 2-bit passabilityRules, most-significant pair first |
| 8–13 | three pairs | Signed reward code + unsigned threshold for the three ItemDrop options |

The parser also preserves each complete 14-byte record in rawBytes. It does not resolve a neighbor link, decide whether its target is occupied, normalize a reward code, or apply gameplay rules. These records are the source input expanded by the native loader into its larger BASE_DATA runtime objects; they are not themselves the runtime objects.

### Remaining prefix bytes

The whole 31-byte prefix remains available as rawPrefix. Named projections are limited to native-confirmed destinations:

- Bytes 1 and 2 are retained as signed raw values; their complete game meaning is not assigned here.
- Byte 11 is retained as a raw control bitfield. Its native flag effects are recorded in MAP_RECORD_NOTES.md.
- Byte 15 is copied to MapData +0x30.
- Bytes 25–28 are copied as signed values into STATE_DATA[0..3] at +0x04.
- Bytes 29 and 30 are copied to MapData +0x28 and MapData +0x2C.
- All other prefix bytes remain available in the raw prefix rather than receiving invented names.

### Post-BASE_DATA extent and opaque spans

At section offsets 0x597..0x59A, the loader reads four bytes:

- 0x597 and 0x598: two unsigned extent values.
- 0x599: signed byte copied to MapData +0x20.
- 0x59A: signed byte converted to a boolean and copied to MapData +0x24.

Starting at 0x59B, the native loader performs two consecutive cursor-only skips. Each span is 2 * extentByte0 * extentByte1 bytes. It does not dereference these bytes in the traced LoadMapData path. The parser therefore exposes both spans as opaque ByteViews, not as terrain, tiles, or cells.

One gap byte follows the two spans; the mode byte follows that gap. The C++ parser calculates those positions from the two raw extents and retains the gap and mode bytes. Bytes after the mode byte are returned as another opaque view. The later cursor/event walk is not decoded by this parser; see MAP_EVENT_NOTES.md for the separate unresolved signed-BE16 cursor trace.

### Validation against the supplied freemap.dat

The parser was compiled with the same strict C++17 warning flags as CI and run against the original archive's complete freemap.dat (329,995 bytes; SHA-256 recorded in §12).

All 40 sections passed the section parser:

- Every section begins with 0x31.
- Every section contains the full 100 × 14-byte input block.
- The raw extents vary by scenario; the parser computed the two skipped-span boundaries for every section and found the following mode byte within the section.
- Every raw mode byte is 0.

Across the 40 maps, the parsed BASE_DATA seeds contain:

| Measurement | Result |
|---|---:|
| Occupied base records | 1,478 total; 18–83 per map |
| Neutral owner (ownerStateIndex == -1) | 1,378 |
| Owned by state 0 / 1 / 2 / 3 | 28 / 45 / 19 / 8 |
| Non-sentinel neighbor references | 3,560 |
| Neighbor references outside 0..99 | 0 |
| References whose target record is currently empty | 64 |
| Passability rule 0 / 1 / 2 / 3 | 5,803 / 109 / 0 / 0 |

The 64 references to empty records are preserved. They are not a structural parse error: native GetChain checks the target's occupied state before returning a direction. The parser must not erase or reject those references merely because their target slot is empty in the initial seed.

The observed passability rules 2 and 3 have no examples in these 40 supplied sections; their native behavior is documented separately in MAP_RECORD_NOTES.md. The parser preserves the full two-bit value even when an example is absent.

### C++ API and bounds

parseFreeMapSection(ByteView) returns a FreeMapSectionParseResult. It validates the marker, the fixed 100-record input block, the four-byte post-record header, and the calculated end of both skipped spans. It does not require the source map's neighbor references to point only to occupied entries.

The prefix and 100 seed records are copied into the result. The skipped-span and post-mode ByteViews are non-owning and remain valid only while the original FreeMapResource buffer remains alive and unmoved.

tests/cpp/test_free_map_section.cpp contains five native test groups for field decoding, raw-prefix retention, two-span offsets, empty-target link preservation, the final record boundary, and truncated/bad-marker inputs. They run in the native CI job.

Still unresolved and intentionally not decoded here: the actual semantics of the two skipped spans, the full contents after the mode byte, the event cursor's complete walk for these sections, and the game-specific use of each map's decoded base data after initialization.


## 15. STATE_DATA transfer — per-faction head-base seeds

The four signed prefix bytes at section offsets 25–28 are copied by MapData::LoadMapData() into STATE_DATA[0..3] +0x04. These are per-faction head-base indices, not arbitrary opaque parameters.

The C++ projection now exposes each value as FreeMapSectionData::stateDataSeeds[i].initialHeadBaseIndex (StateDataSeed in core/resources/free_map_section.hpp) and preserves the original signed values in both rawPrefix and rawStateDataBytes25To28. hasInitialHeadBase() reports whether the value is in the 100-entry BASE_DATA range; parsing does not normalize or reject an unfamiliar raw value.

The native lifecycle, structure offsets, field writers, cursor consumer, and original-data counts are documented in MAP_RECORD_NOTES.md — STATE_DATA. In the 40 supplied Free Map sections, 51 of the 160 per-faction values are set; every set index points to an occupied BASE_DATA record. The other 109 values are the unset sentinel -1.

This completes the first confirmed STATE_DATA seed field only. Do not infer the meanings of adjacent STATE_DATA words or arrays from this result.
