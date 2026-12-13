# Game.strings [itemname] expansion — ItemGet

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were independently disassembled from the universal binary.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.

## Exact source dictionary entries

| Key | Exact value |
|---|---|
| `85` | `You found an item:\r\n[itemname]!` |
| `86` | `You obtained an item: [itemname]!` |
| `87` | `Effect` |

## Paired ARMv6 / ARMv7 references

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::ItemGet::show(int,int)` entry | `0x97D98` | `0x99758` |
| separate key `87` immediate | `0x97E18` | `0x997D8` |
| key `87` Objective-C lookup call | `0x97E28` | `0x997E8` |
| branch comparison of argument 2 to `4` | `0x97E58` | `0x99818` |
| `key 86` selection (`movne`) | `0x97E60` | `0x99820` |
| `key 85` selection (`moveq`) | `0x97E64` | `0x99824` |
| selected-key Objective-C lookup call | `0x97E88` | `0x99848` |
| `[itemname]` CFString address-materialization instruction | `0x97EA8` | `0x99868` |
| `Object::Item::name(int)` call | `0x97EB4` | `0x99874` |
| Objective-C replacement call | `0x97ECC` | `0x9988C` |

The exact `stringByReplacingOccurrencesOfString:withString:` selector is referenced through `__objc_selrefs` at ARMv7 `0x1005DC` and ARMv6 `0x1025DC`.

The localization table owner is confirmed by the actual fifth Objective-C argument (`table:`). The first `NSBundle mainBundle` send is V7 `0x97DF0` / V6 `0x997B0`; key `87` is formatted at V7 `0x97E28` / V6 `0x997E8`; the `Game` CFString is materialized at V7 `0x97E44` / V6 `0x99804`, stored at `[sp]` at V7 `0x97E50` / V6 `0x99810`, and passed to `localizedStringForKey:value:table:` at V7 `0x97E54` / V6 `0x99814`. This independently proves that key `87` is requested from `Game.strings`.

The `[itemname]` literal is present in `__cstring` at ARMv7 `0xF7750` / ARMv6 `0xF9750` and in `__cfstring` at ARMv7 `0x10200C` / ARMv6 `0x10400C` (10 ASCII bytes). These are the same exact CFString objects used by the separately documented ItemUsed and Result callers.

## Confirmed data flow

1. `Scene::ItemGet::show` first calls `Object::Item::text(itemId)`.
2. A separate localization lookup is issued with numeric key `87`; the original dictionary value is exactly `Effect`.
3. The method compares its third input argument (preserved in `r5`) with `4`.
4. If the argument equals `4`, it selects numeric Game key `85` (`You found an item:\r\n[itemname]!`). Otherwise it selects key `86` (`You obtained an item: [itemname]!`).
5. Before the item-name message is requested, the method performs a second `NSBundle mainBundle` send (V7 `0x97E70`, V6 `0x99830`). It formats the branch-selected key at V7 `0x97E88` / V6 `0x99848`, reuses the already-materialized `Game` CFString as the fifth table argument at V7 `0x97E94` / V6 `0x99854`, and sends `localizedStringForKey:value:table:` at V7 `0x97EA0` / V6 `0x99860`.
6. The selected localized string is passed through a replacement sequence. The exact `[itemname]` CFString is materialized; `Object::Item::name(int)` is called with the item identifier stored at `ItemGet+0x98`; the returned name is supplied as the replacement for `[itemname]`.
7. The replaced string is passed to `ipl::Texture::createText`.

Both ARM slices have the same branch condition and key choice. Exact callsites are listed above.

## Evidence boundary

**Confirmed:** source dictionary keys and exact values `85`, `86`, `87`; the `argument == 4 ? 85 : 86` selection; both lookups' explicit `Game` fifth argument (`table:`); the shared `[itemname]` CFString; both architecture-specific `Object::Item::name` and Objective-C replacement call chains.

**Not claimed:** that key `87` is inserted into the same message as the item title, or that a live device displayed either branch. The note records the separately observed lookup only. No runtime presentation trace is claimed.