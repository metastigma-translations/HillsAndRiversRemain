# ItemMessage localization key-pointer table — complete mapping

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Original English resources are under `English.lproj/ItemMessage0.strings` through `ItemMessage7.strings`; all eight are binary property lists.
- ARMv6 and ARMv7 code/data paths were independently examined.

## Native table and indexing algorithm

`Scene::getItemMessage(int,int)` entry: ARMv7 `0x8A648`; ARMv6 `0x8BF8C`.

The function uses its second integer argument to calculate a signed quotient by 10, then computes `remainder = argument - quotient * 10`. It indexes a ten-entry pointer array with that remainder. The first integer argument selects the localization-table suffix, clamped to at most 7:

`tableNumber = min(firstArgument, 7)`.

The selected pointer is passed as the localization key, while `NSString stringWithFormat:` formats the literal table-name template `ItemMessage%d`. The result is used as the fifth `table:` argument of `NSBundle localizedStringForKey:value:table:`. The lookup is therefore in `ItemMessage0.strings` through `ItemMessage7.strings`, not `Game.strings`.

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| method entry | `0x8A648` | `0x8BF8C` |
| static pointer-table base calculation | `0x8A658–0x8A664` | `0x8BF9C–0x8BFAC` |
| remainder computation | `0x8A65C–0x8A684` | `0x8BFA0–0x8BFC8` |
| clamp first argument to 7 | `0x8A688–0x8A690` | `0x8BFCC–0x8BFD4` |
| selected table key pointer load | `0x8A694` | `0x8BFD8` |
| `NSString stringWithFormat:` (`ItemMessage%d`) | `0x8A6A4` | `0x8BFE8` |
| `NSBundle mainBundle` | `0x8A6BC` | `0x8C000` |
| fifth argument (`table:`) stack store | `0x8A6D4` | `0x8C018` |
| `localizedStringForKey:value:table:` | `0x8A6D8` | `0x8C01C` |

The exact table-name template is the 13-byte CFString `ItemMessage%d`: ARMv7 object `0x10268C`, C-string `0xF8498`; ARMv6 object `0x10468C`, C-string `0xFA498`.

## Recovered pointer table

The array resides in `__DATA,__const`: ARMv7 base VA `0x103FA4` (file offset `0x102FA4` within the thin slice); ARMv6 base VA `0x105FA4` (thin-slice file offset `0x104FA4`). Each entry is a 32-bit pointer to an original `__cfstring` object. The ten entries match between slices modulo the ARMv6 +`0x2000` address delta.

| `itemId % 10` | ARMv7 pointer slot | ARMv7 CFString | ARMv6 pointer slot | ARMv6 CFString | Key bytes |
|---:|---:|---:|---:|---:|---|
| 0 | `0x102FA4` | `0x10269C` | `0x104FA4` | `0x10469C` | `Attack` |
| 1 | `0x102FA8` | `0x10269C` | `0x104FA8` | `0x10469C` | `Attack` |
| 2 | `0x102FAC` | `0x10269C` | `0x104FAC` | `0x10469C` | `Attack` |
| 3 | `0x102FB0` | `0x1026AC` | `0x104FB0` | `0x1046AC` | `Defense` |
| 4 | `0x102FB4` | `0x10269C` | `0x104FB4` | `0x10469C` | `Attack` |
| 5 | `0x102FB8` | `0x1026AC` | `0x104FB8` | `0x1046AC` | `Defense` |
| 6 | `0x102FBC` | `0x10269C` | `0x104FBC` | `0x10469C` | `Attack` |
| 7 | `0x102FC0` | `0x10269C` | `0x104FC0` | `0x10469C` | `Attack` |
| 8 | `0x102FC4` | `0x1026BC` | `0x104FC4` | `0x1046BC` | `BeefUp` |
| 9 | `0x102FC8` | `0x1026BC` | `0x104FC8` | `0x1046BC` | `BeefUp` |

The key CFString identities are:

| Key | ARMv7 CFString | ARMv7 C-string | ARMv6 CFString | ARMv6 C-string | Byte length |
|---|---:|---:|---:|---:|---:|
| `Attack` | `0x10269C` | `0xF84BC` | `0x10469C` | `0xFA4BC` | 6 |
| `Defense` | `0x1026AC` | `0xF6AEC` | `0x1046AC` | `0xF8AEC` | 7 |
| `BeefUp` | `0x1026BC` | `0xF84C4` | `0x1046BC` | `0xFA4C4` | 6 |

## Exact source dictionaries

All eight `ItemMessageN.strings` files decode as binary property lists containing exactly three string-to-string entries: `Attack`, `Defense`, and `BeefUp`. Their file SHA-256 values are:

| Resource | SHA-256 |
|---|---|
| `ItemMessage0.strings` | `e23d2dbac84ca2046e756a56018deca2b3cbf0a012e6aef4e4476f6ef99c4462` |
| `ItemMessage1.strings` | `a5e468ba9793318da2153710ac1b125fa1ae24a97abf144eadb2c3da8e80426e` |
| `ItemMessage2.strings` | `e5c2c106b43eab003efc19bdec322806f0e521dc2b901f2d38abd75a5c50bca9` |
| `ItemMessage3.strings` | `f455430358844ec340de7311cf6eabbe0f2730dbf8473e24ae4854cf71649ae6` |
| `ItemMessage4.strings` | `66b9aecfa3e75d0b0a60edcf8585a43e2c8cab3b8d6aa582a3c0988b7006969c` |
| `ItemMessage5.strings` | `a6fb3a2ae21adda7cee406cfffe642b2ab1468fe29a2a7bbd0180a54782041ca` |
| `ItemMessage6.strings` | `17d8c8bdaad723807aa8dd058db3407c87c0ffc1b82952a1b8dbe2941d834c4e` |
| `ItemMessage7.strings` | `df29faa1ed209ad5912fb9526129576a9356c332ed50c51b66cf9c89efffec69` |

The exact English values are:

| Table | `Attack` | `Defense` | `BeefUp` |
|---|---|---|---|
| `ItemMessage0` | `All troops, advance!` | `All units, prepare to defend!` | `We need all the help\r\nwe can get!` |
| `ItemMessage1` | `The advantage is ours!` | `It is never wise to rush blindly\r\ninto battle.` | `We need more troops if we want to\r\nwin this war.` |
| `ItemMessage2` | `You should know better than to\r\nmess with Sandia!` | `Only a fool would leave their\r\nbases open to attack.` | `Men of Sandia! Our nation needs\r\nyou in this dire hour!` |
| `ItemMessage3` | `Powers that be... Grant us strength!` | `Surely there must be room for\r\ndiplomacy!` | `We entreat thee. Lend us thy aid!` |
| `ItemMessage4` | `Ready or not, here we come!` | `Har! Is that the best you can do?` | `Get your pathetic selves over here!` |
| `ItemMessage5` | `It's showtime.` | `I find your antics...amusing.` | `Yesss. Come to me...` |
| `ItemMessage6` | `Mercy is for lesser beings.` | `Mortals never know when to quit.\r\n  ` | `Our ranks flow as deep as the\r\nRiver Styx!` |
| `ItemMessage7` | `Let's go!` | `Hold your ground!` | `Gather more troops!` |

## Confirmed relationship to ItemUsed

`ItemUsed::show` calls `Scene::getItemMessage` at ARMv7 `0x8A164` / ARMv6 `0x8BAA8`. The callsite loads `r1` from saved stack slot `[sp,#0x18]` and `r0` from `[sp,#0x11C]` immediately before the call. The full semantic origin of the first argument is not assigned in this note; the helper's exact clamp and table selection are confirmed above. The second argument is the ItemUsed method's saved first integer argument and is reduced modulo 10 inside the helper.

## Evidence boundary

**Confirmed:** all ten 32-bit table pointers, exact CFString target identities, all ten `itemId % 10` key selections, exact `ItemMessage%d` fifth-argument table routing, all eight original binary plist dictionaries, their SHA-256 identities, and all 24 exact English string values. ARMv6/ARMv7 mappings match exactly.

**Open:** the semantic owner of the first `getItemMessage` integer argument (the table number before clamping) and any live display/callback behavior. This note does not infer a character identity from the table number or claim on-device rendering.
## ItemUsed caller argument ownership — now confirmed

`ItemUsed::show(int,int,int,int)` receives the game item's ID as formal argument 1 (register `r1`) and the general/character ID as formal argument 4 (stack-passed). Immediately before its `getItemMessage(int,int)` call, it passes:

- `getItemMessage` arg0 = `ItemUsed::show` formal argument 4, loaded from `[sp,#0x11C]` after the prologue's saves and local allocation;
- `getItemMessage` arg1 = `ItemUsed::show` formal argument 1, saved at `[sp,#0x18]` and also passed to `Object::Item::name(int)`.

All three direct Game callsites load formal argument 4 from a `STATE_DATA +0x14` field:

| Calling function | ARMv7 ItemUsed call | ARMv7 state general-ID load / stack pass | ARMv6 ItemUsed call | ARMv6 state general-ID load / stack pass |
|---|---:|---:|---:|---:|
| `Scene::Game::ComputerUseItem()` | `0x1A2C4` | `0x1A2AC` / `0x1A2C0` | `0x1AF08` | `0x1AEEC` / `0x1AF04` |
| `Scene::Game::singleTapEndSelectItemBase(CGPoint const&)` | `0x216C8` | `0x216B4` / `0x216C0` | `0x224A0` | `0x22488` / `0x22494` |
| `Scene::Game::updateItemSelect()` | `0x314DC` | `0x314D0` / `0x314D8` | `0x32588` | `0x3257C` / `0x32584` |

`STATE_DATA +0x14` is independently used as the row index into the 12-row `m_generalDat` table; the repository's `GENERAL_DATA_TABLE_NOTES.md` explicitly identifies it as the general ID. `ITEM_SELECTION_NOTES.md` also records the same fourth-argument transfer in the ordinary item-use route. Therefore the exact table selection in `getItemMessage` is:

`ItemMessage[min(generalId, 7)]`

and the per-item lookup key remains the CFString selected by `itemId % 10`.

The earlier `STATE_DATA_NATIVE_SNAPSHOT.md` label that grouped `+0x14` with opaque words is corrected: the general-ID field is now assigned at `+0x14`, while `+0x18..+0x3B` remain opaque/unprojected.
