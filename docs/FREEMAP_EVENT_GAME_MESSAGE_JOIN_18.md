# Free Map event message mapping — Game.strings keys 161, 162 and 164

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- `freemap.dat`: 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Original English `Game.strings`: SHA-256 `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 code/data paths were independently checked.

## Confirmed DAT command sequence

The one-based `freemap.dat` section 19 is Free Map ID 18. Event descriptor 0 (event-type byte `0x03`) contains three opcode-0 records:

| Resource key ultimately resolved | Message-vector index | Nested-command ordinal | File offset | Raw record (marker, length, payload) |
|---:|---:|---:|---:|---|
| `161` | `96` | `3` | `0x2444F` | `00 06 60 5B 02 00 01 00` |
| `162` | `92` | `11` | `0x24481` | `00 06 5C 5B 02 00 01 00` |
| `164` | `97` | `26` | `0x244D2` | `00 06 61 5B 02 00 01 00` |

The loader's marker/length framing yields command byte sequences `00 60 5B 02 00 01 00`, `00 5C 5B 02 00 01 00`, and `00 61 5B 02 00 01 00`. For `messageScript` opcode 0, byte `+1` is the message-vector index: `0x60=96`, `0x5C=92`, `0x61=97`.

## Confirmed Event::Map routing

`Event::Map::getMessageId` receives `(mode=1,mapIndex=18,messageIndex)`. In both ARM slices, map index 18 reaches the bit-mask branch and tests bit `(18-11)=7` in literal `0x14007DE1`; bit `0x80` is set. It therefore takes direct pair-key lookup `(1,18)`.

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Event::Map::getMessageId` entry | `0x9E840` | `0xA0268` |
| mode-1 check | `0x9E86C` | `0xA0294` |
| bit-mask path | `0x9E918–0x9E934` | `0xA0340–0xA035C` |
| mask load | `0x9E924` | `0xA034C` |
| bit test | `0x9E92C` | `0xA0354` |
| literal | `0x9E938 = 0x14007DE1` | `0xA0360 = 0x14007DE1` |

`Event::Map::createFree18()` inserts the Event::Data message vector using key `(1,18)` in both slices:

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `createFree18()` entry | `0xA51BC` | `0xA6BE4` |
| Event::Data vector constructor (256 entries) | `0xA5288` | `0xA6CB0` |
| pair key word `1` | `0xA5894` | `0xA72BC` |
| pair key word `18` | `0xA5898` | `0xA72C0` |
| Event::Data message-map insertion | `0xA58EC` | `0xA7314` |

The complete 256-entry vector defaults to `(0,-1)` and these non-default entries are independently present in both architectures:

| Message index | Table selector / resource key | ARMv7 stores (table / key) | ARMv6 stores (table / key) |
|---:|---|---|---|
| `96` | `(0,161)` | `0xA5640 / 0xA5644` | `0xA706C / 0xA7068` |
| `92` | `(0,162)` | `0xA5600 / 0xA5604` | `0xA702C / 0xA7028` |
| `97` | `(0,164)` | `0xA5658 / 0xA5654` | `0xA7080 / 0xA707C` |

The pair order is table selector at record word `+0`, resource key at word `+4`. Selector 0 is the `Game` localization table in `EventText::getText`, so the selected resource keys are respectively 161, 162 and 164.

## Exact localized values

| Game.strings key | Exact English value |
|---:|---|
| `161` | `You were attacked by\r\nPolar Bear!` |
| `162` | `You were attacked by\r\nBandit!` |
| `164` | `You were attacked by\r\nBlizzard!` |

Thus this one parsed event descriptor statically contains commands resolving through the native message table to all three pre-expanded Game strings. This is separate from the key-160 / Free Map 16 command already documented in `FREEMAP_EVENT_GAME_MESSAGE_JOIN.md`.

## Evidence boundary

**Confirmed:** file identity; exact DAT byte records and offsets; opcode-0 message indices; `getMessageId(1,18,index)` direct lookup path and mask bit in both slices; `createFree18()` message-map key pair; vector entries and word-store sites; exact `Game.strings` values.

**Not claimed:** that event descriptor 0 necessarily fires in every playthrough, that a live user sees these messages, or that a live device session was traced. This is a static resource-to-native-lookup proof for commands present in the supplied Free Map data.