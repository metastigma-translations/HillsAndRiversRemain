# Game.strings numeric placeholders — keys 81, 82 and 99

Date: 2026-12-13

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Original English Game.strings: 13,965 bytes, 175 entries, SHA-256 6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8.
- Original universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- ARMv6 thin Mach-O SHA-256: 97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210.
- ARMv7 thin Mach-O SHA-256: df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2.

Exact source entries:

| Game.strings key | Exact value |
|---:|---|
| 81 | Increase troops by [num] soldiers.\r\n  |
| 82 | Increase your army's initial number\r\nof troops by [num] soldiers.\r\n  |
| 99 | Remaining turns: [num]\r\n  |

## Fixed Game-table caller census

The canonical Game table CFString materialization census is complete and contains eight classified references per architecture; its fixed callers resolve only keys 84, 85/86/87, 90, 91 and 172. There is no fixed Game-table callsite for keys 81, 82 or 99. The complete caller/address table is in GAME_TABLE_CFSTRING_XREF_AUDIT.md.

## Dynamic Event::Data route — all 34 × 256 records, both slices

The only direct callers of Event::Map::getMessageId(int,int,int) const are EventText::getMessage() and WarInfo::setWinRequirementsNo(). Their registered message records are the reconstructed 34 arrays of 256 Event::Data pairs. Both ARMv6 and ARMv7 reconstructions contain 34/34 arrays, 3,794 recorded word stores, zero scan errors, zero unsupported/unknown instructions, and identical per-creator pair multisets.

The exact results for these numeric keys are:

| Numeric key | ARMv7 registered pairs | ARMv6 registered pairs | Interpretation |
|---:|---|---|---|
| 81 | one (selector=2,key=81) in createStory9 | same | selector 2 is StoryTxt%02d, not Game |
| 82 | one (selector=2,key=82) in createStory9 | same | selector 2 is StoryTxt%02d, not Game |
| 99 | no occurrence under any selector | no occurrence under any selector | no registered Event::Data route |

There are zero records (0,81), (0,82), or (0,99) in either slice. EventText selector 0 is the canonical Game table; selector 1 is CommonSentence; selector 2 formats the StoryTxt%02d table name. The selector-2 records for 81/82 are therefore not lookups of Game.strings:81/82. They may identify same-numbered StoryTxt keys, but this note does not claim that a particular StoryTxt resource or message was displayed. Selector identities and exact helper/call addresses are in EVENTTEXT_GAME_TABLE_DYNAMIC_KEY_NOTES.md.

## Classification

Confirmed bounded negative result: the complete fixed Game-table xref inventory and both exhaustive registered Event::Data routes contain no Game.strings lookup for keys 81, 82 or 99. The only numeric-key matches for 81/82 are selector-2 StoryTxt pairs in createStory9; key 99 does not occur in any registered pair.

Evidence boundary: this excludes the fixed Game-table callers and complete registered Event::Data/WarInfo routes present in the supplied ARMv6/ARMv7 executable. It does not exclude external/injected code or an unidentified lookup path that bypasses these owners. The generic [num] CFString is shared by many independent UI mechanisms; its presence in the binary is not evidence that these three Game templates are consumed. No live rendering or runtime callback is claimed.