# Object::Item macro expansion and displayed item durations

This note recovers the native implementation behind `[sec]`, `[rate]` and `[num]` in ExplainItem/ItemText. ARMv6 and ARMv7 use the same category selection, item-ID tables, localization branches and replacement behavior.

## 1. Native methods

| Method | ARMv7 VA | ARMv6 VA | Confirmed role |
|---|---:|---:|---|
| `Object::Item::getMacro(int)` | `0x98180` | `0x99B50` | Selects the placeholder token by `itemID % 10` |
| `Object::Item::getAfter(int)` | `0x98250` | `0x99C20` | Returns the static replacement string for the full item ID 0–29 |
| `Object::Item::replaceMacro(NSString*,int)` | `0x98444` | `0x99E14` | Replaces the selected token with `getAfter(itemID)` |
| `Object::Item::multipleUseText(int)` | `0x98494` | `0x99E64` | Localizes ExplainItem key `MultipleUse` and substitutes its `[num]` maximum |

`getMacro()` computes the decimal remainder using a signed multiply-high sequence equivalent to division by 10, then switches on the remainder:

| `itemID % 10` | Replacement token |
|---:|---|
| 0–5 | `[sec]` |
| 6 | empty string (no macro) |
| 7 | `[rate]` |
| 8–9 | `[num]` |

`replaceMacro()` calls `getAfter(itemID)` and `getMacro(itemID)`, then sends `stringByReplacingOccurrencesOfString:withString:` to the input NSString. It does not read Game, STATE_DATA, BASE_DATA, a remaining timer or a frame-rate value. The help text is assembled from static item-ID substitutions.

## 2. Exact replacement values for item IDs 0–29

The returned strings are the same in both ARM slices:

| Category | Base ID | A ID | S ID | Token | Base / A / S values |
|---|---:|---:|---:|---|---|
| Speed-up | 0 | 10 | 20 | `[sec]` | 20 / 30 / 40 |
| Battle | 1 | 11 | 21 | `[sec]` | 20 / 30 / 40 |
| Offense | 2 | 12 | 22 | `[sec]` | 20 / 30 / 40 |
| Defense | 3 | 13 | 23 | `[sec]` | 20 / 30 / 40 |
| Hold | 4 | 14 | 24 | `[sec]` | 15 / 20 / 25 |
| Shield | 5 | 15 | 25 | `[sec]` | 30 / 40 / 50 |
| Teleporter | 6 | 16 | 26 | none | no replacement |
| Bomb | 7 | 17 | 27 | `[rate]` | 1/2 / 1/4 / 1 |
| Field HQ | 8 | 18 | 28 | `[num]` | 3 / 4 / 5 |
| Draft | 9 | 19 | 29 | `[num]` | 10 / 15 / 20 |

For Bomb IDs 7 and 17, `getAfter()` calls `ipl::Localize::getLocale()` and selects one of two constant-string encodings. The nonzero-locale branch used by the supplied English localization returns ASCII `1/2` and `1/4`; the zero-locale branch returns separate UTF-16 constants. BombS (ID 27) returns `1` directly. No locale-independent runtime calculation is involved.

## 3. Relationship between displayed seconds and internal counters

The static display values line up exactly with the process-9 effect-counter additions, with a factor of 30 update counts per displayed second:

| Effect | Internal counter additions by tier | Displayed seconds by tier |
|---|---:|---:|
| Speed-up / Battle / Offense / Defense | 600 / 900 / 1200 | 20 / 30 / 40 |
| Hold | 450 / 600 / 750 | 15 / 20 / 25 |
| Shield | 900 / 1200 / 1500 | 30 / 40 / 50 |

Thus the intended unit relationship is:

`displayedSeconds = effectCounter / 30`

The maximum values shown by the multiple-use help text agree with the caps:
- `multipleUseText(4)` replaces `[num]` with `30` (Hold's cap is 900 process-9 updates).
- Other categories passed to this helper replace `[num]` with `60` (the corresponding 1800-update cap).

The helper first asks the bundle for localized ExplainItem key `MultipleUse` with an empty fallback, then replaces `[num]` using `stringByReplacingOccurrencesOfString:withString:`. The Hold/non-Hold choice is an explicit integer comparison with 4.

**Important boundary:** this proves the game's intended/displayed unit conversion, not that 30 eligible process-9 updates always occur in one real-world second. `TurnEndFunc()` counts eligible process-9 updates; active-script guards and runtime update cadence can pause or vary that count. No exact live device callback-rate capture is available yet. Therefore document the 30:1 nominal conversion, but do not claim a guaranteed wall-clock duration under pauses or frame-rate changes.

## 4. Corrections to the previous status

The earlier statement that the `[sec]` conversion was wholly unknown is superseded. The static macro tables and intended conversion are now recovered. The remaining unknown is only the real-time cadence of eligible process-9 updates on the original device, not the item's nominal seconds displayed in the help text.
