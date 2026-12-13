# Network WinLoseCount text macro — paired ARMv6 / ARMv7 audit

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 thin Mach-O SHA-256: `97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210`.
- ARMv7 thin Mach-O SHA-256: `df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2`.
- Original English `Network.strings`: 754 bytes, SHA-256 `fde68a0ba8ea50bb21e2c8b10493d5428986dc6b4f89322a9d92bac33e8aaf89`.

## Exact source dictionary entry and native literals

The original binary property list contains:

| Key | Exact value |
|---|---|
| `WinLoseCount` | `[num1] wins [num2] losses` |

The exact tokens are six ASCII bytes each. Other source strings in this dictionary include `HeadSelecting = "Opponent is choosing a headquarters."` and `PlayerHeadSelecting = "[playername] is choosing a\r\nheadquarters."`; do not conflate these entries with the WinLoseCount method.

Paired native CFString identities:

| Literal | ARMv7 | ARMv6 |
|---|---:|---:|
| `WinLoseCount` | `0x10325C` | `0x10525C` |
| `[num1]` | `0x10326C` | `0x10526C` |
| `[num2]` | `0x10327C` | `0x10527C` |
| `kStageNoMacro` | `0x10316C` | `0x10516C` |
| `gameover_handicap_button.png` | `0x102F9C` | `0x104F9C` |

The backing C-string addresses are ARMv7 `WinLoseCount=0xF9CFC`, `[num1]=0xF9D0C`, `[num2]=0xF9D14`, `kStageNoMacro=0xF9914`, `gameover_handicap_button.png=0xF94DC`; ARMv6 equivalents are `0xFBCFC`, `0xFBD0C`, `0xFBD14`, `0xFB914`, and `0xFB4DC`. The filename string is 28 bytes and contains no percent-format directive.

## Paired method callsites

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Text::Network::getWinLoseText(int,int)` entry | `0xD891C` | `0xDA690` |
| initial `getText(WinLoseCount)` | `0xD893C` | `0xDA6B0` |
| first `stringWithFormat:` | `0xD8980` | `0xDA6F4` |
| first token replacement | `0xD8994` | `0xDA708` |
| second `stringWithFormat:` | `0xD89B4` | `0xDA728` |
| second token replacement | `0xD89C8` | `0xDA73C` |

## Confirmed ARMv6 / ARMv7 differences

### ARMv6

The method obtains the localized `WinLoseCount` template, then passes the exact `[num1]` CFString as the first replacement search token and `[num2]` as the second search token. Both replacement callsites use the corresponding numeric argument as their replacement value.

However, both `stringWithFormat:` calls receive `gameover_handicap_button.png` as the format NSString. It has no `%` conversions. Thus the raw numeric variadic arguments are not interpolated by this format operation. The later exact token-replacement calls are present, but the value supplied as each replacement is the output of this no-conversion formatting call; do not describe the resulting number text as correctly generated.

### ARMv7

The same no-conversion `gameover_handicap_button.png` format NSString is passed to both formatting calls. In addition, the first replacement search token is not `[num1]`: it is the unrelated `System.strings:kStageNoMacro` CFString (`kStageNoMacro`, 13 bytes). The second search token remains the exact `[num2]` CFString.

Therefore the ARMv7 implementation does not search for the first placeholder present in the source `WinLoseCount` template. No correction to the binary is implied. This is a static pointer/argument mismatch, not a live display result.

## Localization helper argument provenance

Both methods call `Text::Network::getText(NSString*)`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| helper entry | `0xD88B8` | `0xDA62C` |
| `localizedStringForKey:value:table:` send | `0xD88FC` | `0xDA66C` |
| selector reference | `0x1005E0` | `0x1025E0` |
| raw `table:` argument address | `0x103D0C` | `0x105D0C` |
| canonical `Network` CFString address | `0x102D0C` | `0x104D0C` |
| explicit fallback CFString | `0x102EFC` | `0x104EFC` |

The helper materializes the `table:` argument from `__DATA,__const` at `0x103D0C` (ARMv7) / `0x105D0C` (ARMv6), not from the canonical `Network` CFString. The first 32-bit word at those raw targets is an executable-looking address (`0x66DB8` in V7; `0x68520` in V6); the targets are not CFString records. The explicit `value:` fallback points to the ASCII filename `wholebody_damon.png` (19 bytes) in both slices.

**Confirmed raw call arguments:** the method sends the key passed by the caller, this non-CFString `__DATA,__const` pointer as the table argument, and the explicit filename fallback to Foundation's `localizedStringForKey:value:table:` selector.

**Open:** what Foundation does with this non-CFString table pointer at runtime, whether it rejects it or performs any fallback behavior, and whether the filename fallback is ever returned. Do not silently reinterpret the raw pointer as the canonical `Network` table.

## Confirmed caller and use

`Scene::CharacterSelect::createBattleHistory(int,int)` calls `getWinLoseText` in both slices:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| method entry | `0x953B0` | `0x96D5C` |
| first input saved | `0x953C8` | `0x96D74` |
| second input saved | `0x953CC` | `0x96D78` |
| call to `getWinLoseText` | `0x95400` | `0x96DAC` |
| returned text passed to `ipl::Texture::createText` | `0x95414` | `0x96DC0` |
| destination texture field | `CharacterSelect+0x290` | `CharacterSelect+0x290` |

The two integer inputs are forwarded unchanged and in order. The returned NSString is passed to texture creation. This establishes the static caller and output sink; it does not prove that the rendered text was successfully localized or displayed.

## Evidence boundary

**Confirmed:** original Network dictionary value and token bytes; both slice-specific CFString identities; paired formatting and replacement callsites; V6/V7 first-token difference; no-percent format filename; raw table/fallback argument provenance in `Text::Network::getText`; and the CharacterSelect caller/output field.

**Open:** the runtime Foundation behavior for the non-CFString table pointer and the user-visible result of the malformed formatting/replacement paths. The later whole-slice census below found no fixed-literal or direct-helper consumer for `PlayerHeadSelecting`, `PlayerCharacterSelecting`, or `[playername]`; dynamically constructed or indirect use remains outside this static boundary. The separate `WaitBaseSelect::show()` argument is classified in the following section.


## Separate WaitBaseSelect prompt — HeadSelecting key / pointer mismatch

Date: 2026-12-13

`Scene::WaitBaseSelect::show()` also calls the same `Text::Network::getText(NSString*)` helper, but its direct key argument differs between architectures.

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Scene::WaitBaseSelect::show()` entry | `0xBC558` | `0xBE024` |
| `Text::Network::getText` call | `0xBC56C` | `0xBE038` |
| `TextWindow::show(NSString*,bool)` call | `0xBC57C` | `0xBE048` |
| PC-relative key argument target | `0x103E9C` | `0x104E9C` |

### V6 key is confirmed; V7 argument is not a CFString

- ARMv6 `0x104E9C` is a record inside `__DATA,__cfstring`. Its backing C string is at `0xFB27C`, length 13, exact value `HeadSelecting`. The source `Network.strings` value for this key is `Opponent is choosing a headquarters.`.
- ARMv7 `0x103E9C` is inside `__DATA,__const` (section `0x1037EC–0x104ED0`), not `__cfstring`. Its file offset is `0x102E9C`; the raw first 16 bytes are `08 00 00 00 D8 81 0F 00 A8 38 10 00 00 00 00 00`. It is not the ARMv7 `HeadSelecting` CFString and must not be assigned that key's meaning.
- In both slices the returned pointer from `Text::Network::getText` is passed to `TextWindow::show` with the Boolean argument 0. This is a static call/dataflow result, not a successful live message display.

### Shared helper boundary

The same `Text::Network::getText` helper argument pattern documented above applies here: `localizedStringForKey:value:table:` receives a table pointer from `__DATA,__const` rather than the canonical `Network` CFString, and the explicit fallback is `wholebody_damon.png`. Foundation's runtime reaction to the non-CFString table pointer is not established.

The separate `PlayerHeadSelecting` source key, whose value contains `[playername]`, is not the key passed by the confirmed V6 `WaitBaseSelect::show()` call. The whole-slice fixed-literal scan and complete direct-helper caller census below found no static consumer for it or `PlayerCharacterSelecting`; dynamic/indirect use is not excluded. Do not merge either key with `HeadSelecting`.


## PlayerHeadSelecting / [playername] — whole-slice negative consumer census

Date: 2026-12-13

The original source `Network.strings` includes:

| Key | Exact value |
|---|---|
| `PlayerHeadSelecting` | `[playername] is choosing a\r\nheadquarters.` |
| `PlayerCharacterSelecting` | `[playername] is choosing a character.` |

A full-byte scan of the complete ARMv6 and ARMv7 thin Mach-O slices found no exact occurrence of either key or the `[playername]` token in ASCII, UTF-16LE, or UTF-16BE.

The complete direct BL inventory for `Text::Network::getText(NSString*)` is:

| Caller | ARMv7 call VA | ARMv6 call VA | Actual argument result |
|---|---:|---:|---|
| `Scene::CharacterSelect::createBattleHistory(int,int)` | `0x953D4` | `0x96D80` | V6 CFString `BattleHistory`; V7 pointer in `__DATA,__objc_const`, not a CFString |
| `Scene::WaitBaseSelect::show()` | `0xBC56C` | `0xBE038` | V6 CFString `HeadSelecting`; V7 pointer in `__DATA,__const`, not a CFString |
| `Text::Network::getWinLoseText(int,int)` | `0xD893C` | `0xDA6B0` | `WinLoseCount` |

### CharacterSelect::createBattleHistory argument

- V6 passes the CFString object at `0x1049DC`; its backing C string is `0xFAA44`, length 13, exact value `BattleHistory`. The source dictionary value is exactly empty (`""`).
- V7 passes `0xFF9DC`, inside `__DATA,__objc_const` (section starts `0xFF6B0`); the raw 16 bytes at the target are `B3 36 0F 00 F5 30 0F 00 00 00 00 00 DD 36 0F 00`. It is not a CFString record.
- Both methods pass the helper's returned pointer to `ipl::Texture::createText` for `CharacterSelect+0x248` (ARMv7 `0x953F4`, ARMv6 `0x96D9C`). The separate WinLoseCount result is created into `CharacterSelect+0x290`.

This caller does not reference `PlayerHeadSelecting` or `PlayerCharacterSelecting`.

### Classification and boundary

**Confirmed negative result:** no fixed key or token reference and no direct `Text::Network::getText` callsite for either player-name selection string was identified in the complete supplied ARMv6/ARMv7 slices. The known direct caller arguments resolve instead to `HeadSelecting` (V6 only), `BattleHistory` (V6 only), and `WinLoseCount`.

**Open boundary:** dynamically constructed keys, indirect lookups, and behavior outside the supplied executable are not excluded. The shared Network helper's non-CFString `table:` pointer means that neither the V6 nor V7 localization result should be inferred as a successful Foundation lookup. No live multiplayer session or user-visible prompt is claimed.

## IsPlay / [num] — bounded native consumer census

The exact source entry Network.strings: IsPlay is Play as [num]?. The complete ARMv6/ARMv7 scans contain neither the exact IsPlay key nor the full value in ASCII/UTF-16, and no IsPlay CFString exists. The complete direct Text::Network::getText caller list has only CharacterSelect::createBattleHistory, WaitBaseSelect::show and getWinLoseText; none passes IsPlay. The shared helper's malformed table argument and evidence boundary remain as documented above. See NETWORK_ISPLAY_MACRO_AUDIT.md. This closes fixed-literal/direct-helper lookup evidence only; runtime-generated or indirect use is not excluded.
