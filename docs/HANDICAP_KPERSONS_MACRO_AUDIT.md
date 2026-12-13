# GameOver.strings kPersons — HandicapSelect count text

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Source: `Payload/国破れて山河.app/English.lproj/GameOver.strings`.
- Size: 640 bytes; 13 entries.
- SHA-256: `c15a1e077a648e1d62b44779ef53e96f1e64691a284a4d9f63261fdf544dfa60`.
- Exact entry: `kPersons = "[num] persons"`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

The exact `[num]` token is five ASCII bytes. The table key is `kPersons`; the localization table is `GameOver`.

## Paired ARMv6 / ARMv7 call chain

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `HandicapSelect::getText(NSString*) const` entry | `0xC0770` | `0xC2294` |
| `HandicapSelect::getPersonsText(int) const` entry | `0xC07D4` | `0xC22F8` |
| `getPersonsText` call to `getText` with kPersons | `0xC07F0` | `0xC2314` |
| `[NSBundle mainBundle]` in helper | `0xC0790` | `0xC22B4` |
| `localizedStringForKey:value:table:` send | `0xC07B4` | `0xC22D8` |
| `NSString stringWithFormat:` for count | `0xC0820` | `0xC2344` |
| replace exact `[num]` token | `0xC0834` | `0xC2358` |
| `HandicapSelect::createCountText()` entry | `0xC0858` | `0xC237C` |
| `ipl::Texture::createText` output | `0xC088C` | `0xC23B0` |

## Confirmed table/key provenance

The `getPersonsText` caller materializes the `kPersons` CFString and passes it unchanged to `HandicapSelect::getText(NSString*)`.

The helper calls `NSBundle mainBundle` and sends `localizedStringForKey:value:table:` with the following actual arguments:

| Object | ARMv7 | ARMv6 | Exact identity |
|---|---:|---:|---|
| `kPersons` key CFString | `0x102FBC` | `0x104FBC` | backing C string `0xF958C` / `0xFB58C`, eight bytes, `kPersons` |
| `GameOver` table CFString | `0x102F4C` | `0x104F4C` | backing C string `0xF9430` / `0xFB430`, eight bytes, `GameOver` |
| explicit fallback CFString | `0x102EFC` | `0x103EFC` | V7 backing C string `0xF9348`: `wholebody_damon.png`; V6 backing C string `0xF95E8`: one ASCII space |

The actual fifth `table:` argument is the `GameOver` CFString in both slices; the source entry therefore belongs to the table requested by the native call. The fallback is architecture-specific, but it is only the explicit `value:` argument for a missing key. The supplied source `GameOver.strings` contains the exact `kPersons` entry, so the static lookup path has a matching resource key. No Foundation call on a live device was captured; the report records the native arguments and source resource, not a live presentation.

## Confirmed [num] replacement sequence

In both ARM slices, `getPersonsText(int)` performs the same sequence:

1. Preserve the integer input in `r8`.
2. Materialize the exact `kPersons` CFString and call `getText`, which requests key `kPersons` from table `GameOver`.
3. Send `stringWithFormat:` to the NSString class with the exact `%d` format CFString and the preserved integer input.
4. Send `stringByReplacingOccurrencesOfString:withString:` to the localized template, using exact `[num]` as the search token and the formatted decimal count as replacement.
5. Return the resulting NSString to `createCountText()`.

Selector and formatting literal identities:

| Literal / selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `mainBundle` selref | `0x100528` | `0x102528` |
| `localizedStringForKey:value:table:` selref | `0x1005E0` | `0x1025E0` |
| `stringWithFormat:` selref | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` selref | `0x1005DC` | `0x1025DC` |
| NSString class reference | `0x10072C` | `0x10272C` |
| `%d` CFString | `0x101F9C` | `0x103F9C` |
| `[num]` CFString | `0x101FAC` | `0x103FAC` |

## Numeric argument source and text output

`HandicapSelect::createCountText()` reads the current persons count from `HandicapSelect+0x284` and passes it to `getPersonsText(int)`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| read count from `this+0x284` | `0xC0864` | `0xC2388` |
| call `getPersonsText` | `0xC086C` | `0xC2390` |
| texture output address | `HandicapSelect+0xE0` | `HandicapSelect+0xE0` |
| width / height | 16 / 1 | 16 / 1 |

The field is initialized to 5 by `HandicapSelect::show(NSString*)` before the first `createCountText()` call (V7 `0xC0C40`; V6 `0xC2760`). On picker updates, `HandicapSelect::updatePicker()` reads `NumberPicker::getValue()` from the picker subobject at `this+0x12C`, stores the result into `this+0x284`, and calls `createCountText()` again (V7 store/call `0xC0F98/0xC0FA0`; V6 `0xC2ACC/0xC2AD4`).

Thus the exact dynamic value replacing `[num]` is the currently selected persons count, initially 5 and thereafter sourced from the NumberPicker.

## Evidence boundary

**Confirmed statically:** the GameOver.strings source key/value and resource hash; the actual `GameOver` table argument; the `kPersons` key argument; the `%d` formatting and exact `[num]` replacement in both slices; the +0x284 count source; and the +0xE0 texture sink.

**Not claimed:** a live Foundation lookup result, successful texture rendering on the original device, or UI timing. The V6 one-space and V7 filename fallback strings are recorded as explicit fallback arguments; they are not evidence that the fallback branch is taken for the present source key.
