# Result character-name placeholder expansion — key 90

Date: 2026-12-13

## Binary and source resource identity

Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
ARMv6 and ARMv7 were inspected independently. All addresses below are slice-relative VAs, not ASLR-adjusted process addresses.

Original English `Game.strings`, key `90`, decodes to this exact value (CRLF and two trailing spaces included):

```text
You can use [personname2]\r\ninstead of [personname]\r\nin Free Mode!\r\n  
```

## Confirmed function and Objective-C message map

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Result::getCharacterReplaceText() const` entry | `0x506A8` | `0x519E0` |
| `objc_msgSend` for initial `NSBundle mainBundle` | `0x50704` | `0x51A3C` |
| `objc_msgSend` for `localizedStringForKey:value:table:` | `0x50728` | `0x51A60` |
| First `Text::getGeneralName(int)` call (`[personname]`) | `0x50758` | `0x51A90` |
| First `objc_msgSend` replacement | `0x5076C` | `0x51AA4` |
| Second `Text::getGeneralName(int)` call (`[personname2]`) | `0x50780` | `0x51AB8` |
| Second `objc_msgSend` replacement | `0x50794` | `0x51ACC` |

### Selector references

| Selector | ARMv7 selref | ARMv6 selref |
|---|---:|---:|
| `mainBundle` | `0x100528` | `0x102528` |
| `localizedStringForKey:value:table:` | `0x1005E0` | `0x1025E0` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x1005DC` | `0x1025DC` |

The selector strings were read from each slice's `__objc_selrefs` section. The function calls `mainBundle`, asks the bundle for key `90` in table `Game`, and then performs two NSString replacements using the same replacement selector.

### CFString objects and referenced C strings

| Literal | ARMv7 CFString | ARMv7 C string | ARMv6 CFString | ARMv6 C string |
|---|---:|---:|---:|---:|
| key `90` | `0x101F1C` | `0xF7650` | `0x103F1C` | `0xF9650` |
| table `Game` | `0x101F2C` | `0xF7654` | `0x103F2C` | `0xF9654` |
| `[personname]` | `0x101F3C` | `0xF765C` | `0x103F3C` | `0xF965C` |
| `[personname2]` | `0x101F4C` | `0xF766C` | `0x103F4C` | `0xF966C` |

The `__cfstring` entries confirm lengths 2 (`90`), 4 (`Game`), 12 (`[personname]`) and 13 (`[personname2]`). Exact internal spelling is therefore preserved and not normalized.

## Confirmed replacement sequence and selection logic

The method first obtains the localized `Game` table value for key `90`. It then reads the Result object field at `this +0xC98` and branches on whether it is zero:

| `Result +0xC98` | First token `[personname]` calls `getGeneralName` with | Second token `[personname2]` calls `getGeneralName` with |
|---|---:|---:|
| `0` | `9` | `2` |
| nonzero | `10` | `3` |

Replacement order is explicit in the disassembly:

1. `stringByReplacingOccurrencesOfString:withString:` replaces `[personname]` in the localized key-90 string with `Text::getGeneralName(9 or 10)`.
2. A second call replaces `[personname2]` in the first replacement result with `Text::getGeneralName(2 or 3)`.
3. The second returned NSString is the method result.

This is a two-token sequential expansion, not a single formatter and not a printf-style `%` substitution.

## Evidence classification

**Confirmed — static:** both slice-specific function entries and callsites; selector references; CFString objects, C-string contents and lengths; `Game.strings` key `90` exact value; branch-dependent general-name indices; replacement order.

**Open:** the semantic names corresponding to general-name indices 2/3/9/10 are not inferred here; live presentation and callback timing are not claimed.

## Related notes

- `docs/STAGE_CONFIG_MACRO_TEXT_NOTES.md` documents the separate StageConfig integer `[num]` formatter.
- `docs/ITEM_MACRO_EXPANSION_NOTES.md` documents item help substitutions `[sec]`, `[rate]` and item-specific `[num]`.
- This note adds the Result key-90 `[personname]` / `[personname2]` route and does not generalize its `getGeneralName` indices to other screens.
## Result key-172 single-name replacement — getCharacterUsableText

Original English `Game.strings`, key `172`, is exactly:

```text
You can use [personname]\r\nin Free Mode!
```

### Confirmed function and call sequence

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Result::getCharacterUsableText() const` entry | `0x507D4` | `0x51B14` |
| `objc_msgSend` for `mainBundle` | `0x507F4` | `0x51B34` |
| `objc_msgSend` for `localizedStringForKey:value:table:` | `0x5081C` | `0x51B5C` |
| `Text::getGeneralName(int)` call | `0x508C4` | `0x51C04` |
| `objc_msgSend` replacement of `[personname]` | `0x508D8` | `0x51C18` |

The selector references are the same selectors already used by the key-90 function: `mainBundle` at ARMv7 `0x100528` / ARMv6 `0x102528`, `localizedStringForKey:value:table:` at `0x1005E0` / `0x1025E0`, and `stringByReplacingOccurrencesOfString:withString:` at `0x1005DC` / `0x1025DC`.

CFString objects used by this method are key `172` at ARMv7 `0x101F5C` / ARMv6 `0x103F5C`, table `Game` at `0x101F2C` / `0x103F2C`, and `[personname]` at `0x101F3C` / `0x103F3C`. The corresponding `__cfstring` entries point to C strings `0xF767C` / `0xF967C` (`172`), `0xF7654` / `0xF9654` (`Game`), and `0xF765C` / `0xF965C` (`[personname]`).

### Confirmed name-index selection

The method reads the active selection field `Game +0xA7E0` through the Game pointer stored at `Result +0xCA4`. Its switch dispatch has these valid replacement branches:

| `Game +0xA7E0` | `Text::getGeneralName` index |
|---:|---:|
| `1` | `9` |
| `2` | `10` |
| `8` | `Result +0xC98 == 0 ? 4 : 5` |
| `9` | `6` |

The other switch values in the inspected range enter the method's assertion path; this note does not assign them a name index. The returned general-name string replaces the one exact `[personname]` token and the resulting NSString is returned.

**Evidence boundary:** the selector/CFString addresses, switch values and source text are static evidence in both slices. The semantic names corresponding to indices 4–10 and live UI rendering are not inferred.