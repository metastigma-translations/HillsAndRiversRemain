# Network.strings IsPlay — bounded native consumer audit

Date: 2026-12-13

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Source: Payload/国破れて山河.app/English.lproj/Network.strings.
- File size: 754 bytes; SHA-256: fde68a0ba8ea50bb21e2c8b10493d5428986dc6b4f89322a9d92bac33e8aaf89.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- ARMv6 thin Mach-O SHA-256: 97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210.
- ARMv7 thin Mach-O SHA-256: df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2.

Exact source entry: Network.strings key IsPlay = Play as [num]?.

## Fixed-literal and CFString census

A complete byte scan of both thin slices found no exact IsPlay key and no exact full value Play as [num]? in ASCII, UTF-16LE or UTF-16BE. Neither slice contains an exact IsPlay CFString record. The generic [num] ASCII CFString exists, but it is a shared token used by unrelated subsystems and does not establish an IsPlay consumer.

## Complete direct Text::Network::getText caller inventory

The paired callsite census in both complete ARM text sections contains exactly these direct BL calls to Text::Network::getText(NSString*):

| Caller | ARMv7 call VA | ARMv6 call VA | Recovered key argument |
|---|---:|---:|---|
| Scene::CharacterSelect::createBattleHistory(int,int) | 0x953D4 | 0x96D80 | V6 BattleHistory CFString; V7 __DATA,__objc_const pointer, not a CFString |
| Scene::WaitBaseSelect::show() | 0xBC56C | 0xBE038 | V6 HeadSelecting CFString; V7 __DATA,__const pointer, not a CFString |
| Text::Network::getWinLoseText(int,int) | 0xD893C | 0xDA6B0 | WinLoseCount |

No caller passes IsPlay. The complete caller arguments, raw V7/V6 pointer bytes, shared helper's table/fallback arguments and the output sinks for these three existing paths are recorded in NETWORK_WIN_LOSE_TEXT_MACRO_AUDIT.md. This report does not reopen those paths.

## Shared helper and table boundary

Text::Network::getText(NSString*) is at ARMv7 0xD88B8 and ARMv6 0xDA62C. Its localizedStringForKey:value:table: send is at ARMv7 0xD88FC and ARMv6 0xDA66C. The table argument used by this helper is a pointer into __DATA,__const (V7 0x103D0C; V6 0x105D0C), not the canonical Network CFString. The explicit fallback is wholebody_damon.png. The Foundation runtime reaction to the malformed table pointer is not established.

The canonical Network CFString exists (V7 0x102D0C; V6 0x104D0C), but no IsPlay key CFString or native call argument was found. Do not infer a successful lookup or menu display from the resource entry alone.

## Classification

Confirmed bounded negative result: the supplied executable contains no fixed IsPlay key/value literal, no IsPlay CFString, and no direct Text::Network::getText caller passes the IsPlay key. The only three direct helper callers are CharacterSelect::createBattleHistory, WaitBaseSelect::show and getWinLoseText.

Evidence boundary: this excludes fixed-literal and direct-helper callsite use in the supplied ARMv6/ARMv7 slices. It does not exclude a runtime-generated key, indirect dispatch, or behavior outside the supplied executable. The shared helper also contains a non-CFString table-pointer anomaly, so no successful Foundation result or live network UI is claimed.