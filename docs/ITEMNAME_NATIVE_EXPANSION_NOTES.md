# Game.strings [itemname] expansion — ItemUsed

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were independently disassembled from the corresponding universal-binary slices.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.

## Exact dictionary entry

The original binary `Game.strings` contains:

| Key | Exact value |
|---|---|
| `84` | `Item used:\r\n[itemname]!` |

The placeholder spelling is exactly `[itemname]` (10 ASCII bytes).

## Paired ARMv6 / ARMv7 references

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::ItemUsed::show(int,int,int,int)` entry | `0x89EB0` | `0x8B7F4` |
| key `84` immediate argument | `0x8A0BC` | `0x8BA00` |
| Objective-C call carrying key `84` | `0x8A0CC` | `0x8BA10` |
| `[itemname]` CFString address-materialization instruction | `0x8A0F8` | `0x8BA3C` |
| `Object::Item::name(int)` call | `0x8A108` | `0x8BA4C` |
| Objective-C replacement call | `0x8A120` | `0x8BA64` |

The exact `stringByReplacingOccurrencesOfString:withString:` selector is referenced through `__objc_selrefs` at ARMv7 `0x1005DC` and ARMv6 `0x1025DC`.

The lookup's table owner is confirmed from the actual Objective-C arguments: `NSBundle mainBundle` is sent at V7 `0x8A09C` / V6 `0x8B9E0`; key `84` is formatted at V7 `0x8A0CC` / V6 `0x8BA10`; the canonical `Game` CFString is materialized at V7 `0x8A0E4` / V6 `0x8BA28` and stored as the fifth stack argument at V7 `0x8A0E8` / V6 `0x8BA2C`; the `localizedStringForKey:value:table:` selector is sent at V7 `0x8A0F0` / V6 `0x8BA34`. This directly proves `Game.strings` ownership.

The literal `[itemname]` is independently present in `__cstring` and represented by these `__cfstring` objects:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| C-string VA | `0xF7750` | `0xF9750` |
| CFString object VA | `0x10200C` | `0x10400C` |
| UTF-8 byte length | 10 | 10 |

The instruction at ARMv7 `0x8A0F8` and ARMv6 `0x8BA3C` materializes the corresponding CFString address from the nearby PC-relative literal. The following code stores that token pointer, calls `Object::Item::name(int)`, and passes both values to the Objective-C replacement selector.

## Confirmed data flow

In both slices, `Scene::ItemUsed::show`:

1. Supplies integer key `84` to the Objective-C text lookup call.
2. Resolves the original `Game.strings` value for that key.
3. Materializes the exact `[itemname]` CFString.
4. Calls `Object::Item::name(int)` with the method's item identifier.
5. Sends `stringByReplacingOccurrencesOfString:withString:` to the localized string, using `[itemname]` as the search string and the returned item name as the replacement.
6. Passes the replaced string to `ipl::Texture::createText`.

After that first header is created, the method separately calls `Scene::getItemMessage(int,int)` (V7 `0x8A164`, V6 `0x8BAA8`) to create a second text texture. That helper uses the formatted table name `ItemMessage%d`, not `Game`; its paired callsites, argument flow, and unresolved static key-index table are in `ITEM_WRAPPER_LOCALIZATION_OWNERSHIP_NOTES.md`.

This pairs the original dictionary key/value, literal and selector references, and the actual ARMv6/ARMv7 replacement callsites. The result is a static native-code finding, not an observed live display.

## Evidence boundary / remaining work

**Confirmed:** key `84` is the ItemUsed string and its `[itemname]` substitution path is present in both architectures at the addresses above.

**Confirmed:** this ItemUsed header path resolves Game key `84` through the explicit fifth `table:` argument and replaces `[itemname]` with `Object::Item::name(int)`. The secondary `getItemMessage` texture is a distinct lookup through a dynamically formatted `ItemMessage%d` table.

**Open:** the static key-pointer table indexed by `itemId % 10` inside `Scene::getItemMessage` has not yet been decoded. Do not assign item-message localization keys or semantics without that data proof. The separate Result and ItemGet `[itemname]` consumers are documented independently.