# RankList stage-number and stage-name macro expansion

Date: 2026-12-13

## Source identity

Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
Both ARMv7 and ARMv6 were disassembled independently. Addresses below are slice-relative VAs, not runtime/ASLR addresses.

Original English `System.strings` values:

| Key | Exact value |
|---|---|
| `kStageNoMacro` | `Stage [num]` |
| `kStageNameMacro` | ` : [stagename]` |

## Confirmed function and selector map

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::RankList::createStageNames()` entry | `0xD0184` | `0xD1DEC` |
| `Text::getSystemText(kStageNoMacro)` call | `0xD01C0` | `0xD1E28` |
| `NSString stringWithFormat:` call for stage number | `0xD01E8` | `0xD1E50` |
| replacement of `[num]` in `Stage [num]` | `0xD01FC` | `0xD1E64` |
| `Text::getSystemText(kStageNameMacro)` call | `0xD0588` | `0xD21F0` |
| first `Text::getMapText(0)` call | `0xD0594` | `0xD21FC` |
| first replacement of `[stagename]` | `0xD05B0` | `0xD2218` |

Objective-C selector references, verified in each slice's `__objc_selrefs`:

| Selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `stringWithFormat:` | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x1005DC` | `0x1025DC` |

## CFString identities

| Literal | ARMv7 CFString | ARMv7 C string | ARMv6 CFString | ARMv6 C string |
|---|---:|---:|---:|---:|
| `kStageNoMacro` | `0x10316C` | `0xF9914` | `0x10516C` | `0xFB914` |
| `kStageNameMacro` | `0x10317C` | `0xF9924` | `0x10517C` | `0xFB924` |
| `[num]` | `0x101FAC` | `0xF76EC` | `0x103FAC` | `0xF96EC` |
| `%d` | `0x101F9C` | `0xF76E8` | `0x103F9C` | `0xF96E8` |
| `[stagename]` | `0x10231C` | `0xF7D60` | `0x10431C` | `0xF9D60` |

The `__cfstring` entries confirm the exact literal lengths: 13 (`kStageNoMacro`), 15 (`kStageNameMacro`), 5 (`[num]`), 2 (`%d`) and 11 (`[stagename]`).

## Confirmed expansion sequence

`createStageNames()` constructs ten stage labels (stage indices 0 through 9) and the associated texture rows.

### Stage number label

1. Load `System.strings:kStageNoMacro`, whose original value is `Stage [num]`.
2. Send `stringWithFormat:` to the NSString class reference with format `%d` and an integer stage number.
3. Replace exact token `[num]` in the localized `Stage [num]` value via `stringByReplacingOccurrencesOfString:withString:`.
4. The disassembly repeats the same pattern with integer values 1 through 10 for the ten displayed entries.

### Stage name suffix

1. Load `System.strings:kStageNameMacro`, whose original value is ` : [stagename]`.
2. Call `Text::getMapText(i)` for stage indices `i = 0..9`.
3. Replace exact token `[stagename]` with that returned map-name string using `stringByReplacingOccurrencesOfString:withString:`.
4. The resulting label is passed to `ipl::Texture::createText` for the corresponding stage row.

The first stage-name callsites are shown in the table above. The same getSystemText → getMapText → replacement pattern repeats for indices 1 through 9; ARMv7 final index 9 callsites are `0xD0868` (`getSystemText`), `0xD0874` (`getMapText(9)`) and `0xD0888` (replacement). ARMv6 equivalents are `0xD24D0`, `0xD24DC` and `0xD24F0`.

## Evidence classification

**Confirmed — static:** original `System.strings` values, both architecture-specific function entries, CFString object/C-string identities, Objective-C selectors, integer formatting path and repeated map-name replacement for indices 0–9.

**Not claimed:** live execution/rendering on a device, whether every one of the ten labels is visible in every game mode, or the meaning of any other `[stagename]` occurrence. A separate static xref also exists in `Scene::MapDetail::touchEnd()` and remains to be classified.

## Related notes

- `docs/STAGE_CONFIG_MACRO_TEXT_NOTES.md` documents the separate StageConfig `[num]` consumers (`kCountMacro`, `kStateMacro`).
- `docs/RESULT_CHARACTER_REPLACE_TEXT_NOTES.md` documents Result's `[personname]` and `[personname2]` consumers.
- `docs/ITEM_MACRO_EXPANSION_NOTES.md` documents item help substitutions.