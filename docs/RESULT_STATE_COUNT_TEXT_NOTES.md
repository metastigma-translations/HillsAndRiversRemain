# Direct Game.strings lookup — Result::getStateCountText

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 were independently disassembled from the universal Mach-O.

## Exact source dictionary entry

| Key | Exact value |
|---|---|
| `91` | `Up to [num] countries can now\r\nparticipate in Free Mode!\r\n  ` |

## Paired native function and lookup sites

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Result::getStateCountText() const` entry | `0x50914` | `0x51C5C` |
| `NSBundle mainBundle` / Objective-C message send | `0x50934` | `0x51C7C` |
| `Game.strings` key `91` CFString address materialization | `0x5093C` → `0x5094C` | `0x51C88` → `0x51C98` |
| empty fallback CFString (`" "`) address materialization | `0x50940` → `0x50950` | `0x51C8C` → `0x51C9C` |
| `Game` table CFString address materialization | `0x50944` → `0x50954` | `0x51C80` → `0x51C90` |
| `localizedStringForKey:value:table:` call | `0x5095C` | `0x51CA4` |
| `NSString stringWithFormat:` call | `0x509D4` | `0x51D1C` |
| `[num]` CFString address materialization | `0x509DC` → `0x509E4` | `0x51D24` → `0x51D2C` |
| `stringByReplacingOccurrencesOfString:withString:` call | `0x509F0` | `0x51D38` |

CFString objects and their original C strings:

| Literal | ARMv7 CFString | ARMv7 C string | ARMv6 CFString | ARMv6 C string |
|---|---:|---:|---:|---:|
| `91` | `0x101F7C` | `0xF76B4` | `0x103F7C` | `0xF96B4` |
| empty fallback ` ` | `0x101EFC` | `0xF7634` | `0x103EFC` | `0xF9634` |
| `Game` | `0x101F2C` | `0xF7654` | `0x103F2C` | `0xF9654` |
| `[num]` | `0x101FAC` | `0xF76EC` | `0x103FAC` | `0xF96EC` |

The selector references are the shared Objective-C entries already verified in both slices: `mainBundle` (V7 `0x100528`, V6 `0x102528`), `localizedStringForKey:value:table:` (V7 `0x1005E0`, V6 `0x1025E0`), `stringWithFormat:` (V7 `0x1005D8`, V6 `0x1025D8`), and `stringByReplacingOccurrencesOfString:withString:` (V7 `0x1005DC`, V6 `0x1025DC`).

## Confirmed data flow

1. Load `NSBundle mainBundle`.
2. Request key `91` from table `Game`, with a single-space fallback string.
3. Read `Game +0xA7E0` through the Game pointer at `Result +0xCA4`.
4. If `Game +0xA7E0 == 1`, use integer `3`; if it equals `2`, use integer `4`. Other values enter the existing assert path.
5. Format the selected integer using `NSString stringWithFormat:` and the decimal format string.
6. Replace exact `[num]` in the localized key-91 string with the formatted number and return the resulting NSString.

The exact original value and both native slices establish a direct `Game.strings` lookup which does not call `Event::Map::getMessageId`.

## Evidence boundary

**Confirmed:** archive/executable/resource identities; exact key-91 text; paired method entries and callsites; `Game` table and key CFStrings; mode-dependent integer choice (3 or 4); `[num]` NSString replacement.

**Not claimed:** a live Result screen capture, runtime rendering, or any relation between this key-91 route and the separate `[enemy]` source keys 65 / 159.

## Address correction — CFString key `91`

The original key-91 `__cfstring` record was re-read directly from both slices' `__DATA,__cfstring` sections. Its third word points to ARMv7 C-string VA `0xF76B4` and ARMv6 C-string VA `0xF96B4` (both containing the exact bytes `91`, length 2). The prior values `0xF76B0` and `0xF96B0` in the C-string column were four bytes too low and are withdrawn. The CFString object addresses `0x101F7C` / `0x103F7C` are unchanged.
