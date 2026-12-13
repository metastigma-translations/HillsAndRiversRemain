# Free Map purchase prompt macros — partial native consumer census

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Original English `System.strings`: 3,434 bytes, 57 entries, SHA-256 `9bf8ff0aa4b03c8174e0b58e75e9f163f3550ff80db5ec0a6d51ba215e506a66`.

## Exact purchase-related source strings

| Key | Exact value |
|---|---|
| `kBuy?` | `Purchase Scenario [num]:\r\n[stagename], and\r\nScenario [num2]: [stagename2]?\r\nPrice: [price]` |
| `kAdditionalScenario` | `Scenario` |
| `kPrice` | `$0.99 ` |

The `kBuy?` string contains five distinct placeholders: `[num]`, `[stagename]`, `[num2]`, `[stagename2]`, and `[price]`. The trailing space in `kPrice` is part of the original value and must be preserved.

## First confirmed native purchase-text fact — BuyMap::createPrice

`Scene::BuyMap::createPrice()` has matching direct calls to `Text::getSystemText(NSString*)` in both slices:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::BuyMap::createPrice()` entry | `0x67B18` | `0x6927C` |
| `Text::getSystemText(kAdditionalScenario)` | `0x67B30` | `0x69294` |
| `Text::getSystemText(kPrice)` | `0x67B40` | `0x692A4` |

The actual CFString arguments are:

| Literal | ARMv7 CFString | ARMv6 CFString |
|---|---:|---:|
| `kAdditionalScenario` | `0x10234C` | `0x10434C` |
| `kPrice` | `0x10235C` | `0x10435C` |

This establishes two localized inputs used by the BuyMap price-text constructor. It does **not** establish that the same function consumes `kBuy?`, nor does it map `[stagename2]` or `[price]` in the kBuy? prompt. The subsequent number preparation and Objective-C formatted-string construction in `createPrice()` are a separate code path and must not be conflated with the prompt template.


### Confirmed format and argument order in createPrice()

The same method constructs a separate localized price line with `NSString stringWithFormat:`:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| format call | `0x67B84` | `0x692E8` |
| format CFString | `0x10236C` | `0x10436C` |
| UTF-16 backing buffer | `0xFB276` | `0xFD276` |
| exact format | `%@%d, %d　%@` | same |
| rendered texture call | `0x67BB8` | `0x6931C` |
| destination texture | `BuyMap+0x380` | `BuyMap+0x380` |

Argument provenance is explicit in the paired instructions:

- `%@` receives the localized `kAdditionalScenario` string (`Scenario`).
- The first `%d` receives `originalFreeMapNo(BuyMap+0x480) - 9`.
- The second `%d` receives `originalFreeMapNo(BuyMap+0x480) - 8`.
- The final `%@` receives the localized `kPrice` string (`$0.99 `, including its trailing space).

Thus `BuyMap::createPrice()` builds a separate two-map price line from these four arguments. This is not a consumer of the `kBuy?` confirmation template: no `[stagename2]` or `[price]` token is supplied to this formatter. The independent `kBuy?` lookup/consumer question remains Open.

## Remaining bounded work

**Open:** identify whether `System.strings:kBuy?` has a native consumer in the supplied executable and, only if one is found, map the exact `[stagename2]` and `[price]` replacements and their argument owners. The adjacent `BuyMap::createPrice()` lookups above are confirmed but are not proof of that prompt consumer.

The relevant purchase UI candidates include `BuyMap`, `BuyMapAll`, `BuyMapRestore`, and the MapDetail-to-purchase transition; classify actual callsites rather than inferring use from class names or English wording. Keep any no-consumer conclusion bounded to the static ARMv6/ARMv7 evidence. No live purchase flow or device UI is claimed.

## Whole-slice literal scan — ARMv6 / ARMv7

Date: 2026-12-13

The original universal executable was extracted from the source archive and independently split into its two thin Mach-O slices.

| Input | Size | SHA-256 |
|---|---:|---|
| ARMv6 thin Mach-O | 2,024,144 | `97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210` |
| ARMv7 thin Mach-O | 2,015,920 | `df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2` |

A full-byte scan of each complete thin slice found **no occurrence** of these exact strings in ASCII, UTF-16LE, or UTF-16BE:

- `kBuy?`
- `[stagename2]`
- `[price]`
- `Purchase Scenario`

Positive controls were found in both slices: `kAdditionalScenario` at V7 file offset `0xF6E2C` / V6 `0xF8E2C`, and `kPrice` at V7 `0xF6E40` / V6 `0xF8E40`. This confirms the scan sees the fixed C-string literals used by the already-confirmed BuyMap price-text constructor.

**Confirmed negative result:** the supplied executable has no statically embedded fixed-key/token literal for the `kBuy?` prompt or its `[stagename2]` / `[price]` placeholders in either architecture slice.

**Evidence boundary:** this excludes a direct fixed-literal reference using those exact encodings. It does not exclude an unidentified runtime-generated NSString/key, indirect resource consumer, or behavior outside the supplied executable. Do not convert this result into an unconditional runtime-unused claim.


## Candidate purchase-screen caller census — ARMv6 / ARMv7

Date: 2026-12-13

### Direct Text::getSystemText callsites in candidate purchase classes

The exact key argument at each direct call was recovered from the PC-relative literal target and its containing Mach-O section. A target in `__objc_const`, `__objc_selrefs`, or a numeric constant table is **not** silently re-labelled as an NSString/CFString key.

| Class / method | ARMv7 call VA → argument VA | ARMv7 argument identity | ARMv6 call VA → argument VA | ARMv6 argument identity |
|---|---|---|---|---|
| `BuyMap::connectFailed()` | `0x67A24 → 0x10032C` | `__DATA,__objc_const` property metadata; not a CFString | `0x69188 → 0x10232C` | `__DATA,__objc_const` property metadata; not a CFString |
| `BuyMap::connect()` | `0x67A7C → 0x10033C` | `__DATA,__objc_const`; not a CFString | `0x691E0 → 0x10233C` | `__DATA,__objc_const`; not a CFString |
| `BuyMap::show(int,int)` | `0x686DC → 0x1003BC` | `__DATA,__objc_selrefs` slot resolving to selector `removeObserver:` | `0x69E48 → 0x1003BC` | `__TEXT,__const` numeric constant data; not a CFString |
| `BuyMapAll::connectFailed()` | `0xF0644 → 0x10232C` | CFString key `kConnectFailed` | `0xF263C → 0x10232C` | `__DATA,__objc_const`; not a CFString |
| `BuyMapAll::connect()` | `0xF0698 → 0x10233C` | CFString key `kPurchaseRestrict` | `0xF2690 → 0x10233C` | `__DATA,__objc_const`; not a CFString |
| `BuyMapAll::show()` | `0xF092C → 0x1023BC` | CFString key `kConnecting` | `0xF2924 → 0x1023BC` | `__DATA,__objc_selrefs` slot resolving to selector `removeObserver:` |
| `BuyMapRestore::connectFailed()` | `0xF15EC → 0x10232C` | CFString key `kConnectFailed` | `0xF35E8 → 0x10432C` | CFString key `kConnectFailed` |
| `BuyMapRestore::connect()` | `0xF1640 → 0x10233C` | CFString key `kPurchaseRestrict` | `0xF363C → 0x10433C` | CFString key `kPurchaseRestrict` |
| `BuyMapRestore::show()` | `0xF18A4 → 0x1023BC` | CFString key `kConnecting` | `0xF38A0 → 0x1043BC` | CFString key `kConnecting` |

The exact source English `System.strings` values for the three valid keys are:

| Key | Exact value |
|---|---|
| `kConnecting` | `CONNECTING...` |
| `kConnectFailed` | `Unable to connect to store.` |
| `kPurchaseRestrict` | `To purchase additional scenarios,\r\nSet In-App Purchases to “On”\r\nin Main Menu > Settings >\r\nGeneral > Restrictions.` |

These messages are connection/status/restriction labels, not the `kBuy?` purchase-confirmation template. The earlier `BuyMap::createPrice()` path remains separate: it uses `kAdditionalScenario` and `kPrice` to build the compact price line.

### Other candidate methods

- `BuyMap::loadResource()`, `BuyMap::touchEnd()`, `BuyMapAll::loadResource()`, `BuyMapAll::touchEnd()`, `BuyMapRestore::loadResource()`, and `BuyMapRestore::touchEnd()` contain no direct BL call to `Text::getSystemText(NSString*)`.
- The three `buy()` methods do not call `Text::getSystemText`; they dispatch the StoreKit purchase/restore transaction operations.
- `MapDetail::touchEnd()` has the already-documented direct `NSBundle` lookups for its stage popup (`kPlayStage?` / `kScenarioStage?` plus `Map.strings` names). It does not contain a `kBuy?` lookup or the purchase-template replacement sequence.
- Across the candidate methods, no direct `stringByReplacingOccurrencesOfString:withString:` sequence consumes the `kBuy?` template or its `[stagename2]` / `[price]` tokens.

### Classification

**Confirmed:** the direct System-table keys recoverable from the candidate purchase classes are `kConnecting`, `kConnectFailed`, and `kPurchaseRestrict` (where the passed pointer is a valid CFString), plus the separately documented `kAdditionalScenario`/`kPrice` pair in `createPrice()`. The anomalous pointers in the table are retained as unresolved data/pointee mismatches rather than assigned invented key names.

**Confirmed bounded negative result:** no static native consumer for `System.strings:kBuy?` or direct replacement path for `[stagename2]` / `[price]` was identified in the full ARMv6/ARMv7 slices or in the candidate purchase call paths. This agrees with the whole-slice fixed-literal scan above.

**Open boundary:** an unidentified dynamically constructed key, indirect dispatch, or behavior outside the supplied executable is not excluded. Do not claim that a particular runtime purchase UI displayed or omitted this prompt.
