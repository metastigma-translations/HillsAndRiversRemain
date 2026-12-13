# Free Map event message mapping — Game.strings key 160

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- `freemap.dat`: 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Original English `Game.strings`: SHA-256 `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- ARMv6 and ARMv7 code/data paths were independently checked.

## Confirmed DAT command

The one-based `freemap.dat` section 17 is Free Map ID 16 (section index minus one). The first event descriptor contains a nested command at zero-based nested-command ordinal 3:

| Item | Value |
|---|---|
| DAT file offset | `0x1EAD9` |
| Section-relative offset | `0x189F` |
| Event index | `0` |
| Event type byte | `0x03` |
| Nested command ordinal | `3` |
| Raw nested record | `00 06 5B 5B 02 00 01 00` |
| Reconstructed command bytes after the loader's marker/length framing | `00 5B 5B 02 00 01 00` |
| Opcode / message index | `0 / 91` |

The raw record has marker/opcode `0x00`, signed payload length `6`, and payload bytes `5B 5B 02 00 01 00`. `Script::messageScript` forwards command byte `+1` unchanged as EventData field 1, so this command supplies message-vector index `0x5B` = 91.

## Confirmed Event::Map registration and lookup

`Event::Map::getMessageId` receives `(mode=1,mapIndex=16,messageIndex=91)` from the EventText path. In both slices, selector 1 and map index 16 pass the special cases for map IDs ≤8, 9, and 29–36, then the code tests bit `(16-11)=5` in constant `0x14007DE1`. Bit `0x20` is set, so it takes the direct pair-key lookup `(1,16)`, not the `(1,99)` fallback.

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Event::Map::getMessageId(int,int,int) const` entry | `0x9E840` | `0xA0268` |
| mode-1 check | `0x9E86C` | `0xA0294` |
| map range / mask path | `0x9E918–0x9E934` | `0xA0340–0xA035C` |
| mask load | `0x9E924` | `0xA034C` |
| bit test | `0x9E92C` | `0xA0354` |
| mask literal | `0x9E938` = `0x14007DE1` | `0xA0360` = `0x14007DE1` |

`Scene::Game::addEventText` forwards the mode/map tuple to EventText. The mode-1/map-16 message dictionary entry is registered by `Event::Map::createFree16()` in both slices. Its Event::Data message-vector insertion is:

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `createFree16()` entry | `0xA6188` | `0xA7BB0` |
| Event::Data 256-entry vector constructor | `0xA6254` | `0xA7C7C` |
| `(1,16)` key first/second word stores | `0xA682C` / `0xA6824` | `0xA8254` / `0xA8250` |
| Event::Data message-map insertion | `0xA6878` | `0xA82A0` |

The initializer constructs 256 records, default `(tableSelector=0, resourceKey=-1)`. It writes message-vector index 91 as `(tableSelector=0, resourceKey=160)`:

| Index 91 store | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| resource key `160` at record word `+4` | `0xA65BC` | `0xA7FE4` |
| table selector `0` at record word `+0` | `0xA65C0` | `0xA7FE8` |

The independent `Event::Map::getMessageId` return path loads the two `Event::Data` words and `EventText::getMessage` formats the second word before `EventText::getText`. Selector 0 in `EventText::getText` selects the `Game` localization table. The full common lookup call chain is documented in `EVENTTEXT_GAME_TABLE_DYNAMIC_KEY_NOTES.md`.

## Exact localized result

The original English binary `Game.strings` entry is:

| Key | Exact value |
|---|---|
| `160` | `You were attacked by\r\nBear!` |

Thus this concrete DAT command follows the statically confirmed native path:

`freemap.dat section 17 / map ID 16 → opcode 0 / message index 91 → Event::Map key (1,16) → Event::Data (0,160) → Game.strings key 160`.

## Evidence boundary

**Confirmed:** archive/resource identities; exact DAT byte record and location; opcode-0 field-1 extraction; `getMessageId` mode-1/map-16 direct key branch and mask bit in both ARM slices; `createFree16` Event::Data array/map insertion; index-91 pair `(0,160)` and both word-store sites; exact source `Game.strings` value.

**Not claimed:** that event descriptor 0 necessarily fires in every playthrough, that the user necessarily sees this line, or that a live device session was traced. This is a static resource-to-native-lookup proof for a command present in the supplied Free Map data.