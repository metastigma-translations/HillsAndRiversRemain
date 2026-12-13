# Game.strings [itemname] expansion — Result

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were independently disassembled from the universal binary.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.

## Exact source dictionary entry

| Key | Exact value |
|---|---|
| `86` | `You obtained an item: [itemname]!` |

## Paired native references

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Scene::Result::createItemText()` entry | `0x50EFC` | `0x5225C` |
| key `86` immediate argument | `0x50F54` | `0x522B4` |
| Objective-C lookup call | `0x50F60` | `0x522C0` |
| `[itemname]` CFString address-materialization instruction | `0x50F90` | `0x522F0` |
| `Object::Item::name(int)` call | `0x50F98` | `0x522F8` |
| Objective-C replacement call | `0x50FB0` | `0x52310` |

The exact replacement selector `stringByReplacingOccurrencesOfString:withString:` is referenced via `__objc_selrefs` at ARMv7 `0x1005DC` and ARMv6 `0x1025DC`.

The `[itemname]` literal is present in `__cstring` at ARMv7 `0xF7750` / ARMv6 `0xF9750` and in `__cfstring` at ARMv7 `0x10200C` / ARMv6 `0x10400C` (10 ASCII bytes). These are the same literal objects used by the separately documented ItemUsed caller.

## Confirmed data flow

In both architecture slices, `Scene::Result::createItemText()` obtains the localized text for Game key `86`, materializes the exact `[itemname]` CFString, obtains the item label through `Object::Item::name(int)` using the Result object's item identifier at `[this +0xC74]`, and calls `stringByReplacingOccurrencesOfString:withString:` before passing the result to `ipl::Texture::createText`.

The paired call sequence is:

- ARMv7: lookup key `86` at `0x50F54/0x50F60`; token xref `0x50F90`; item-name call `0x50F98`; replacement `0x50FB0`.
- ARMv6: lookup key `86` at `0x522B4/0x522C0`; token xref `0x522F0`; item-name call `0x522F8`; replacement `0x52310`.

## Evidence boundary / remaining work

**Confirmed:** original `Game.strings` key `86`, exact `[itemname]` literal/CFString, both architecture-specific caller paths, item identifier field offset `Result+0xC74`, selector and replacement calls.

**Open:** `ItemGet::show` is a distinct caller with a branch-selected key; it remains to be mapped independently. No live rendering or runtime callback claim is made.