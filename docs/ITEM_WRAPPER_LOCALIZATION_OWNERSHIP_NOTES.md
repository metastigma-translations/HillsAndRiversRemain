# Item message wrappers — Objective-C localization table ownership

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 code/data were disassembled independently. Addresses below are slice-relative Mach-O VAs.

## 1. `Scene::ItemUsed::show(int,int,int,int)` — Game key 84

Function entry: ARMv7 `0x89EB0`; ARMv6 `0x8B7F4`.

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `NSBundle mainBundle` send | `0x8A09C` | `0x8B9E0` |
| `NSString stringWithFormat:` for key 84 | `0x8A0CC` | `0x8BA10` |
| materialize `Game` CFString | `0x8A0E4` | `0x8BA28` |
| store fifth argument (`table:`) at `[sp]` | `0x8A0E8` | `0x8BA2C` |
| `localizedStringForKey:value:table:` send | `0x8A0F0` | `0x8BA34` |
| `[itemname]` CFString materialization | `0x8A0F8` | `0x8BA3C` |
| `Object::Item::name(int)` | `0x8A108` | `0x8BA4C` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x8A120` | `0x8BA64` |

The key argument is decimal `84`, formatted using `%d`. The fifth Objective-C argument is the `Game` CFString: the address is materialized into `r0` and stored at `[sp]` immediately before the `localizedStringForKey:value:table:` send. The receiver is the `NSBundle` returned by `mainBundle`; selector `localizedStringForKey:value:table:` is the `__objc_selrefs` entry V7 `0x1005E0` / V6 `0x1025E0`.

Original `Game.strings` key `84` is exactly `Item used:\r\n[itemname]!`. After the table lookup, the method replaces `[itemname]` with `Object::Item::name(itemId)` and creates the first ItemUsed text texture. This confirms table ownership by the actual fifth argument, not by numeric-key coincidence.

### Separate secondary text lookup from ItemUsed

After creating the key-84 header text, `ItemUsed::show` calls `Scene::getItemMessage(int,int)` at ARMv7 `0x8A164` / ARMv6 `0x8BAA8`. This is a second, separate lookup and must not be conflated with the key-84 Game lookup.

`Scene::getItemMessage` entries are ARMv7 `0x8A648` and ARMv6 `0x8BF8C`. It formats the table name using the exact `ItemMessage%d` CFString:

| Literal identity | ARMv7 | ARMv6 |
|---|---:|---:|
| CFString object | `0x10268C` | `0x10468C` |
| referenced C string | `0xF8498` | `0xFA498` |
| exact bytes / length | `ItemMessage%d` / 13 | `ItemMessage%d` / 13 |

The helper clamps the first integer argument to a maximum of 7 before formatting the suffix; the other integer argument is reduced modulo 10 and used to index a static key-pointer table. The formatted `ItemMessage0`…`ItemMessage7` name is passed as the fifth `table:` argument to `localizedStringForKey:value:table:`.

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `NSString stringWithFormat:` for `ItemMessage%d` | `0x8A6A4` | `0x8BFE8` |
| `NSBundle mainBundle` send | `0x8A6BC` | `0x8C000` |
| fifth argument table string stored at `[sp]` | `0x8A6D4` | `0x8C018` |
| `localizedStringForKey:value:table:` send | `0x8A6D8` | `0x8C01C` |

**Open:** the static pointer table used to select the ItemMessage dictionary key has not yet been decoded. Therefore this note does not assign individual ItemMessage resource keys or infer their semantics. It is confirmed only that this second lookup uses an `ItemMessage%d` table, not `Game`.

## 2. `Scene::ItemGet::show(int,int)` — Game keys 87 and 85/86

Function entry: ARMv7 `0x97D98`; ARMv6 `0x99758`.

### First lookup — key 87 (`Effect`)

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `NSBundle mainBundle` send | `0x97DF0` | `0x997B0` |
| `NSString stringWithFormat:` for key 87 | `0x97E28` | `0x997E8` |
| materialize `Game` CFString | `0x97E44` | `0x99804` |
| store `Game` as fifth argument (`table:`) | `0x97E50` | `0x99810` |
| `localizedStringForKey:value:table:` send | `0x97E54` | `0x99814` |

The exact original `Game.strings` key `87` value is `Effect`. This is a separate lookup in the method; the disassembly does not establish that it is concatenated into the item-name text.

### Second lookup — branch-selected key 85 or 86

After the key-87 lookup, the method compares its third input argument with integer `4`: ARMv7 `0x97E58`, ARMv6 `0x99818`. Equality selects key `85` (`moveq` at V7 `0x97E64` / V6 `0x99824`); non-equality selects key `86` (`movne` at V7 `0x97E60` / V6 `0x99820`).

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| second `NSBundle mainBundle` send | `0x97E70` | `0x99830` |
| `NSString stringWithFormat:` for selected key | `0x97E88` | `0x99848` |
| reuse `Game` CFString as fifth argument (`table:`) | `0x97E94` | `0x99854` |
| `localizedStringForKey:value:table:` send | `0x97EA0` | `0x99860` |
| `[itemname]` CFString materialization | `0x97EA8` | `0x99868` |
| `Object::Item::name(int)` | `0x97EB4` | `0x99874` |
| `stringByReplacingOccurrencesOfString:withString:` | `0x97ECC` | `0x9988C` |

Both localized lookups explicitly use the same `Game` CFString as their fifth argument. Original source values: key `85` = `You found an item:\r\n[itemname]!`; key `86` = `You obtained an item: [itemname]!`; key `87` = `Effect`.

## 3. Objective-C selector and CFString identities

| Object / selector | ARMv7 | ARMv6 |
|---|---:|---:|
| `mainBundle` selref | `0x100528` | `0x102528` |
| `stringWithFormat:` selref | `0x1005D8` | `0x1025D8` |
| `stringByReplacingOccurrencesOfString:withString:` selref | `0x1005DC` | `0x1025DC` |
| `localizedStringForKey:value:table:` selref | `0x1005E0` | `0x1025E0` |
| `Game` CFString | `0x101F2C` | `0x103F2C` |
| `[itemname]` CFString | `0x10200C` | `0x10400C` |

## 4. Consequence for `[enemy]`

**Confirmed:** the Game-table lookups in these two wrappers select only key `84` for ItemUsed and keys `87`, `85` or `86` for ItemGet. Their immediate formatting arguments and branch predicates do not select Game keys `65` or `159`. ItemUsed's second lookup is directed to `ItemMessage%d`, a different table family.

**Open:** this closes only these wrapper paths. It does not prove that no other code path, dynamically built string, or external runtime owner can consume the `[enemy]` values. The ItemMessage key-pointer table also remains undecoded, but it is not the Game localization table.

## Evidence boundary

All claims above are static ARMv6/ARMv7 code and original plist evidence. No live rendering, callback sequence, or original-device capture is claimed.