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

The `kBuy?` string contains four distinct placeholders: `[num]`, `[stagename]`, `[num2]`, `[stagename2]`, and `[price]`. The trailing space in `kPrice` is part of the original value and must be preserved.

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
