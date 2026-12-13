# Game.strings key 57 — alliance color placeholders [red] / [green ]

Date: 2026-12-13

## Source identity and exact spelling

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original English `Game.strings`: 13,965 bytes, 175 entries, SHA-256 `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- Exact source entry:

```text
Game.strings key 57:
The [red] and the [green ]\r
have formed an alliance.
```

The two placeholders are distinct exact byte strings: `[red]` and `[green ]`. The latter contains one literal ASCII space immediately before the closing bracket.

## Full-slice literal scan

The complete ARMv6 and ARMv7 thin Mach-O byte streams were scanned independently. Neither exact token occurs in ASCII, UTF-16LE, or UTF-16BE:

- `[red]`
- `[green ]`
- `[green]` (checked as a negative control for accidental token trimming)

The words `red` and `green` occur elsewhere in the binaries; those unrelated occurrences are not evidence of a replacement consumer for these exact tokens.

## Fixed and dynamic Game-table lookup routes

The complete canonical Game CFString materialization census is recorded in `GAME_TABLE_CFSTRING_XREF_AUDIT.md`. Its fixed Game.strings consumers request keys 84, 85/86/87, 90, 91 and 172; none requests key 57.

The only dynamic Event::Data routes into Game.strings are EventText and WarInfo through `Event::Map::getMessageId`. The complete 34 × 256 Event::Data vector scan in both architectures contains zero pair `(tableSelector=0,resourceKey=57)`.

Numeric key 57 does occur three times with selector 2, in Story creator vectors `createStory9`, `createStory8`, and `createStory6`. Selector 2 formats the `StoryTxt%02d` table name; it is not the `Game` table. No `(1,57)` pair exists either. These occurrences are unrelated to `Game.strings:57`.

The two independently reconstructed sets of 34 arrays are identical between ARMv6 and ARMv7; both scans completed with zero errors and zero unknown instructions. Selector identities and exact CFString addresses are recorded in `EVENTTEXT_GAME_TABLE_DYNAMIC_KEY_NOTES.md` and `GAME_INFLUENCE_ELIMINATED_TEXT_AUDIT.md`.

## Classification

**Confirmed static result:** no exact token literal, fixed Game-table key57 caller, or registered Event::Data pair `(0,57)` was found in the supplied ARMv6/ARMv7 executable. The three `(2,57)` pairs address StoryTxt tables rather than Game.strings.

**Evidence boundary:** this excludes the fixed-token, fixed-Game-xref, and registered EventData routes inspected here. It does not claim that an unidentified dynamically constructed token or external code path is impossible. No live multiplayer message or on-device presentation is claimed.

## Next bounded localization task

The next exact placeholder entry in the source inventory is `GameOver.strings:kPersons = "[num] persons"`. Trace only its native table lookup, argument source, and replacement/render sink in ARMv6 and ARMv7.
