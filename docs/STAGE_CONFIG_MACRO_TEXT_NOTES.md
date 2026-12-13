# StageConfig string macros — native [num] expansion

Date: 2026-12-13

## Scope and binary identity

This note documents one native expansion family found while mapping the exact placeholder inventory from `docs/STRINGS_PLACEHOLDER_AUDIT.md`.

Original executable: `Payload/国破れて山河.app/国破れて山河`

- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv7 and ARMv6 slices were disassembled independently.
- All VAs below are slice-relative Mach-O addresses, not ASLR-adjusted live-process addresses.

## Confirmed function and selector map

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::StageConfig::getMacroText(NSString*, int) const` entry | `0x92B38` | `0x944C8` |
| Internal call to `getText(NSString*) const` | `0x92B48` | `0x944D8` |
| `objc_msgSend` for `stringWithFormat:` | `0x92B7C` | `0x9450C` |
| `objc_msgSend` for `stringByReplacingOccurrencesOfString:withString:` | `0x92B90` | `0x94520` |
| `stringWithFormat:` selector reference | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` selector reference | `0x1005DC` | `0x1025DC` |
| `[num]` CFString object | `0x101FAC` | `0x103FAC` |
| `%d` format CFString object | `0x101F9C` | `0x103F9C` |
| NSString class-reference slot used as class-message receiver | `0x10072C` | `0x10272C` |

The selector names were verified in each slice's `__objc_selrefs` section. The CFString objects were verified in `__cfstring`; their referenced C strings and lengths are:

| Literal | ARMv7 C-string VA | ARMv7 CFString VA | ARMv6 C-string VA | ARMv6 CFString VA | Length |
|---|---:|---:|---:|---:|---:|
| `%d` | `0xF76E8` | `0x101F9C` | `0xF96E8` | `0x103F9C` | 2 |
| `[num]` | `0xF76EC` | `0x101FAC` | `0xF96EC` | `0x103FAC` | 5 |

## Confirmed data flow in getMacroText

Both slices implement the same sequence:

1. Preserve the integer argument in `r6`.
2. Call `StageConfig::getText(key)`; its returned localized NSString is retained in `r8`.
3. Send `stringWithFormat:` to the NSString class-reference slot, passing constant format `%d` and the saved integer argument.
4. Send `stringByReplacingOccurrencesOfString:withString:` to the localized string, passing exact `[num]` as the search token and the formatted integer string as replacement.
5. Return the replaced NSString.

Thus, for this call path, `[num]` is a decimal integer substitution. This is separate from `Object::Item::replaceMacro`, which also handles `[num]` for item descriptions but uses its item-ID-specific `getAfter()` table rather than `stringWithFormat:`.

## Confirmed callers and source dictionary keys

| Caller | ARMv7 VA | ARMv6 VA | Integer source | Localized key |
|---|---:|---:|---|---|
| `StageConfig::createInitItemCountText()` | `0x93218` | `0x94BA8` | `StageConfig +0xB00` | `System.strings:kCountMacro` |
| `StageConfig::createStateCountText()` | `0x932A8` | `0x94C38` | `StageConfig +0xAF8` | `System.strings:kStateMacro` |

The callsites pass the integer fields to `getMacroText`:

- `createInitItemCountText`: reads `[this +0xB00]`, then calls `getMacroText`.
- `createStateCountText`: reads `[this +0xAF8]`, then calls `getMacroText`.

The caller literal pools resolve to CFString objects for `kCountMacro` and `kStateMacro` in both slices. The original archive's English binary `System.strings` was independently decoded and contains:

| System.strings key | Exact value |
|---|---|
| `kCountMacro` | `[num]` |
| `kStateMacro` | `Countries: [num]` |

This joins the original plist values to the ARMv6/ARMv7 native replacement calls without inferring the replacement from wording alone.

## Evidence boundary

**Confirmed:** both architecture-specific implementations, selector references, format/token CFStrings, caller VAs, integer field offsets, localized keys and exact English dictionary values.

**Not claimed:** runtime callback order, live device presentation, or that every stage/configuration necessarily invokes both text builders. Those are outside this static disassembly result.

## Related implementation

The separate item-help mapping for `[sec]`, `[rate]` and item-description `[num]` remains in `docs/ITEM_MACRO_EXPANSION_NOTES.md`. This note adds the StageConfig integer-formatting path; it does not replace or merge the distinct item-ID-specific semantics.
