# Result.strings kMinutesSeconds — native [min]/[sec] expansion

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 thin Mach-O SHA-256: `97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210`.
- ARMv7 thin Mach-O SHA-256: `df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2`.
- Original English `Result.strings`: 158 bytes, 5 entries, SHA-256 `ceade4d72dfab308e94b8339ac0aefb65db48c4c9d122c1364052c121d7bf69d`.

| Key | Exact value |
|---|---|
| `kMinutesSeconds` | `[min]:[sec]` |

## Paired native methods and key/table lookup

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Result::getText(NSString*) const` entry | `0x50644` | `0x5197C` |
| `Scene::Result::getTimeText(int,int) const` entry | `0x50B58` | `0x51EB8` |
| `getTimeText` call to `getText(kMinutesSeconds)` | `0x50B78` | `0x51ED8` |
| `ipl::Localize::getLocale()` call | `0x50B80` | `0x51EE0` |
| locale comparison | `0x50B84` | `0x51EE4` |

| Literal | ARMv7 CFString | ARMv7 C string | ARMv6 CFString | ARMv6 C string |
|---|---:|---:|---:|---:|
| `kMinutesSeconds` | `0x101FCC` | `0xF7728` | `0x103FCC` | `0xF9728` |
| table `Result` | `0x101F0C` | `0xF75EC` | `0x103F0C` | `0xF95EC` |
| explicit fallback (one ASCII space) | `0x101EFC` | `0xF75E8` | `0x103EFC` | `0xF95E8` |

The key is requested from the `Result` table. `Result::getText` passes the key, an explicit one-space fallback, and the `Result` table CFString to `localizedStringForKey:value:table:`. The source dictionary contains the requested key; the fallback is recorded as an argument, not as the observed lookup result.

| Selector | ARMv7 selref | ARMv6 selref |
|---|---:|---:|
| `mainBundle` | `0x100528` | `0x102528` |
| `localizedStringForKey:value:table:` | `0x1005E0` | `0x1025E0` |
| `stringWithFormat:` | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x1005DC` | `0x1025DC` |

## Token and format identities

| Literal | ARMv7 CFString | ARMv6 CFString | Length |
|---|---:|---:|---:|
| `[min]` | `0x101FDC` | `0x103FDC` | 5 |
| `[sec]` | `0x101FEC` | `0x103FEC` | 5 |
| `%d` | `0x101F9C` | `0x103F9C` | 2 |
| `%02d` | `0x101FFC` | `0x103FFC` | 4 |

## Confirmed replacement sequence

Both slices branch on the return value of `ipl::Localize::getLocale()`.

### `getLocale() == 0`

1. Format the first integer using `%d`.
2. Replace exact `[min]` in the localized template.
3. Format the second integer using `%d`.
4. Replace exact `[sec]` in the intermediate string.

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| first `%d` formatting | `0x50BC8` | `0x51F28` |
| replace `[min]` | `0x50BDC` | `0x51F3C` |
| second `%d` formatting | `0x50BFC` | `0x51F5C` |
| replace `[sec]` | `0x50C94` | `0x51FF4` |

### `getLocale() != 0`

The same tokens are replaced in the same order, but both integers are formatted with `%02d`, giving a minimum width of two digits with leading zero padding.

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| first `%02d` formatting | `0x50C4C` | `0x51FAC` |
| replace `[min]` | `0x50C60` | `0x51FC0` |
| second `%02d` formatting | `0x50C80` | `0x51FE0` |
| replace `[sec]` | `0x50C94` | `0x51FF4` |

The evidence establishes only the numeric predicate (locale 0 versus nonzero); it does not assign language names to those branches. ARMv6 and ARMv7 agree on both format paths, exact literals, selectors and replacement order.

## Numeric argument source

The Result transition uses the Game playtime field at `Game+0xA7FC`:

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Game::getPlayTime() const` entry | `0x0E850` | `0x0F1C0` |
| getter reads `Game+0xA7FC` | `0x0E854` | `0x0F1C4` |
| `Game::toResultScene()` entry | `0x34AB4` | `0x35BA0` |
| direct playtime read in Result transition | `0x34C40` | `0x35D6C` |
| first value stored for `Result::show` | `0x34CFC` | `0x35DE4` |
| second value stored for `Result::show` | `0x34D54` | `0x35E34` |
| call `Result::show(...)` | `0x34D58` | `0x35E38` |

For nonnegative playtime values, the paired signed multiply-high/shift sequences calculate:

- first argument (`[min]`): `(playTime / 1800) % 60`;
- second argument (`[sec]`): `(playTime / 30) % 60`.

These expressions are the equivalent integer results of the native arithmetic on the nonnegative playtime path. No separate wall-clock timer or callback cadence is inferred from this method alone.

## Output texture and draw consumer

`Result::show()` calls `getTimeText(first,second)` and passes the returned NSString to `ipl::Texture::createText`:

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| call `getTimeText` | `0x539D8` | `0x54D50` |
| call `Texture::createText` | `0x539FC` | `0x54D74` |
| destination | `Result+0x870` | `Result+0x870` |
| requested texture width / height | `16 / 2` | `16 / 2` |

| Draw role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Result::draw()` calls `drawValueText()` | `0x52948` | `0x53CAC` |
| `drawValueText()` calls `drawTimeValueText()` | `0x51F30` | `0x53280` |
| `drawTimeValueText()` entry | `0x51EA4` | `0x531F0` |
| bind `Result+0x870` | `0x51EC0` | `0x5320C` |
| draw bound texture | `0x51F10` | `0x5325C` |

The separate `Result::drawTimeText()` uses the label texture at `Result+0x750`; it is not the numeric `[min]:[sec]` output.

## Evidence boundary

**Confirmed statically:** original resource value/hash; key and `Result` table arguments; helper fallback; both format branches; format/token CFStrings; replacement order; Game playtime field; minute/second arithmetic; Result::show caller; texture destination and draw consumer in both slices.

**Not claimed:** a live Foundation lookup result, successful texture rendering on the original device, or wall-clock timing. This note records static resource, argument and native call-flow evidence only.
