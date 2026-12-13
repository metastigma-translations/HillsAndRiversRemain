# Free Map 16 event message mapping — Game.strings key 163

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- `freemap.dat`: 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Original English `Game.strings`: SHA-256 `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 code/data paths were independently checked.

## Confirmed DAT command

The one-based `freemap.dat` section 17 is Free Map ID 16. Event descriptor 0 (event-type byte `0x03`) contains another opcode-0 nested command:

| Item | Value |
|---|---|
| DAT file offset | `0x1EB54` |
| Section-relative offset | `0x1F0A` |
| Event index | `0` |
| Nested command ordinal | `24` |
| Raw nested record | `00 06 5D 5B 02 00 01 00` |
| Reconstructed command bytes after marker/length framing | `00 5D 5B 02 00 01 00` |
| Opcode / message index | `0 / 93` |

The command marker is opcode 0. `Script::messageScript` forwards command byte `+1` unchanged, so the message-vector index is `0x5D` = 93.

## Confirmed Event::Map routing and message-vector record

`Event::Map::getMessageId` receives `(mode=1,mapIndex=16,messageIndex=93)`. As established by paired ARMv6/ARMv7 disassembly, map index 16 sets bit 5 in mask `0x14007DE1`, taking the direct `(1,16)` dictionary lookup. The `createFree16()` Event::Data array registered at that key contains the entry:

`message index 93 → (tableSelector=0, resourceKey=163)`.

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Event::Map::getMessageId` entry | `0x9E840` | `0xA0268` |
| `createFree16()` entry | `0xA6188` | `0xA7BB0` |
| Event::Data vector constructor | `0xA6254` | `0xA7C7C` |
| index 93 resource-key store (`163`, record `+4`) | `0xA65DC` | `0xA8004` |
| index 93 table-selector store (`0`, record `+0`) | `0xA65E0` | `0xA8008` |
| Event::Data message-map insertion | `0xA6878` | `0xA82A0` |

The table selector 0 reaches the `Game` localization table in `EventText::getText`.

## Exact localized result

The original English binary `Game.strings` contains:

| Key | Exact value |
|---:|---|
| `163` | `You were attacked by\r\nMysterious Creature!` |

This is a separate concrete DAT→Event::Data→Game-table path from key160 (same map/event, different nested command and vector index).

## Evidence boundary

**Confirmed:** file identity; exact DAT byte record and location; opcode-0 index 93; direct `(1,16)` route; Event::Data record `(0,163)` in both ARM slices and its store instructions; exact English `Game.strings` value.

**Not claimed:** that the event necessarily fires in every playthrough or that the line was observed rendered on a live device. The result is a static resource and native lookup proof.