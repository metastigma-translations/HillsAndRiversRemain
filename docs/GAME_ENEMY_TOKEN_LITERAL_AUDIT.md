# Game.strings [enemy] token — literal-presence audit

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de` (4,047,536 bytes).
- ARMv6 and ARMv7 slices were inspected independently.
- Original English `Game.strings` SHA-256: `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.

## Exact source dictionary entries

| Game.strings key | Exact value |
|---|---|
| `65` | `You encountered a\r\n[enemy]!\r\n  ` |
| `159` | `You were attacked by a\r\n[enemy]!` |

Related strings in the same original dictionary:

| Key | Exact value |
|---|---|
| `60` | `Bear` |
| `61` | `Polar Bear` |
| `62` | `Bandit` |
| `63` | `Mysterious Creature` |
| `64` | `Blizzard` |
| `160` | `You were attacked by a\r\nBear!` |
| `161` | `You were attacked by a\r\nPolar Bear!` |
| `162` | `You were attacked by a\r\nBandit!` |
| `163` | `You were attacked by a\r\nMysterious Creature!` |
| `164` | `You were attacked by a\r\nBlizzard!` |

## Confirmed negative literal result

A byte scan of the complete universal Mach-O found zero occurrences of the exact byte strings `[enemy]`, `enemy`, and `[Enemy]`. The architecture-specific section scan independently found zero occurrences of `[enemy]` or lowercase `enemy` in both ARMv7 and ARMv6 `__TEXT,__cstring` and `__DATA,__cfstring`.

The byte sequence `Enemy` with capital E occurs only inside C++ symbol names such as `Scene::isContainEnemy`, `TeamConfig::checkEnemyTeam`, and `Game::getNetworkEnemyGeneral`; these are symbol identifiers, not a string literal for `[enemy]`.

Therefore there is no direct static `[enemy]` C-string / CFString object in the supplied executable and no literal CFString xref of the same kind used by the proven `[itemname]` paths.

## Evidence boundary / next bounded task

**Confirmed:** both source dictionary values and their exact source archive/Mach-O identities; absence of the `[enemy]` token and lowercase `enemy` byte sequence from the complete executable and from both slices' C-string/CFString data.

**Not established:** whether keys `65` or `159` are requested by any native path; whether the token is assembled from fragments at runtime; whether the entries are unused/legacy; whether the already-expanded keys `160`–`164` are selected instead; or what values, if any, are substituted into key `65`.

**Next:** trace the narrow native call paths that can request Game localization keys `65` and `159`, starting from the consumers of Game.strings messages and the enemy encounter/attack state transitions. Search both slices for dynamic decimal-key construction and calls to the Game-table lookup path. Keep the two keys separate. Do not claim dynamic generation or non-use until a complete bounded caller path proves it.

## Follow-up — native consumer audit completed

The previously Open consumer question is now bounded by `docs/GAME_ENEMY_CONSUMER_CLOSURE.md`. All eight canonical Game-table xrefs in both ARM slices are classified: fixed Result / ItemUsed / ItemGet keys are 90, 172, 91, 86, 84, 87 and 85/86; EventText and WarInfo resolve only through the Event::Data vectors. The complete 34 × 256 registered Event::Data arrays contain no `(tableSelector=0,key=65)` or `(tableSelector=0,key=159)` pair. Opcode-1 `generalMessageScript` feeds `cmd[1]+STATE_DATA[state].generalId` into the same EventText/Event::Data route; it is not an alternate lookup path. The earlier “whether keys65/159 are requested” Open label is superseded for the supplied binary's canonical Game-table and Event::Data paths.

**Current supported conclusion:** no native consumer identified in these audited paths. This does not prove global non-use if a separate runtime-generated or external path assembles a table/key without the canonical Game CFString. The original source strings should be preserved exactly; do not remove or rewrite them on this basis.
