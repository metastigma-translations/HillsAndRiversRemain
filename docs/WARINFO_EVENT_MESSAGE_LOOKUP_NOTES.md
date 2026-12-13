# WarInfo Event::Data lookup and complete getMessageId caller census

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 slices were independently inspected.

## Complete direct-call census for Event::Map::getMessageId

A complete direct `BL` callsite scan of the two thin-slice disassemblies found exactly two callsites in each architecture:

| Caller | ARMv7 call VA | ARMv6 call VA |
|---|---:|---:|
| `Scene::EventText::getMessage(int)` | `0x82920` | `0x841F0` |
| `Scene::WarInfo::setWinRequirementsNo(int,int,int)` | `0x8CCB8` | `0x8E624` |

No third direct callsite to `Event::Map::getMessageId(int,int,int) const` was found in either complete `__TEXT,__text` disassembly.

## WarInfo::setWinRequirementsNo data flow

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| method entry | `0x8CC80` | `0x8E5EC` |
| `Event::Map::instance()` | `0x8CCA0` | `0x8E60C` |
| call to `Event::Map::getMessageId` | `0x8CCB8` | `0x8E624` |
| pair result loaded from output block | `0x8CCBC` | `0x8E628` |
| call to `WarInfo::getText(int,int,int) const` | `0x8CCD0` | `0x8E63C` |
| `ipl::Texture::createText` | `0x8CCF0` | `0x8E65C` |

The method preserves its three integer arguments, calls `Event::Map::instance()`, and passes all three unchanged to `getMessageId`. It then loads the returned two-word `Event::Data` pair and forwards the original second argument plus the two returned words to `WarInfo::getText`. It does not own a parallel message vector or perform an alternate message-map lookup.

## All callers of WarInfo::setWinRequirementsNo

There are exactly three direct callers in each slice:

| Call context | ARMv7 call VA | ARMv6 call VA | Argument source |
|---|---:|---:|---|
| `Scene::Game::GameStart(bool)` | `0x37F78` | `0x390C8` | `Game+0xA7E4`, `Game+0xA7E0`, literal `100` |
| `Scene::Game::suspendLoad()` | `0x39354` | `0x3A524` | loads `Game+0xA7E4`, `Game+0xA7E0`, `Game+0xA7F4` |
| `Script::winInfoScript(std::string const&)` | `0x6F12C` | `0x70930` | writes command byte `+1` into `Game+0xA7F4`, then passes `Game+0xA7E4` and `Game+0xA7E0` |

The GameStart caller writes `100` to `Game+0xA7F4` immediately before the call. The suspendLoad caller reloads the three Game fields. The Script caller reads the unsigned byte at command offset `+1`, stores it to `Game+0xA7F4`, then loads the same mode/map fields and calls WarInfo.

## Consequence for the `[enemy]` source keys

`Event::Map::getMessageId` is the only method that reads the registered `Event::Data` message-vector dictionary. Both direct callers—EventText and WarInfo—therefore resolve through the same complete 34-entry creator set documented in `EVENT_MAP_MESSAGE_VECTOR_AUDIT.md`.

That full 34 × 256 record audit confirms:

- No registered vector contains `(tableSelector=0, resourceKey=65)`.
- No registered vector contains `(tableSelector=0, resourceKey=159)`.
- The only occurrence of numeric key `65` is `(tableSelector=2, resourceKey=65)` at Story9 vector index 66.

Therefore no EventText or WarInfo lookup through `Event::Map::getMessageId` can select Game-table keys 65 or 159. This closes the Event::Data message-vector path; it does not rule out a separate direct Game localization lookup that bypasses Event::Map, nor prove that the `[enemy]` source entries are unused or dynamically assembled.

## Evidence boundary

**Confirmed:** all direct `getMessageId` and `setWinRequirementsNo` callsites in both slices; WarInfo's identical Event::Data map path; all three caller argument sources; complete vector-wide exclusion of Game pairs `(0,65)` and `(0,159)`.

**Open:** any direct Game-table localization path that bypasses `Event::Map::getMessageId`; the lifecycle/use status of the source entries with `[enemy]`; opcode-1 general-message instances are not yet individually joined to their concrete message indices. No live rendering or runtime callback is claimed.

## Follow-up — combined Game `[enemy]` lookup conclusion

The complete eight-reference Game-table census is in `GAME_TABLE_CFSTRING_XREF_AUDIT.md`; all fixed direct keys and both Event::Data consumers are classified. Since the full registered Event::Data arrays have no `(0,65)` or `(0,159)` pair, neither EventText nor WarInfo can select the two `[enemy]` Game entries through this route. Any hypothetical bypass assembled dynamically without the canonical Game CFString remains outside the static evidence boundary. See `GAME_ENEMY_CONSUMER_CLOSURE.md`.
