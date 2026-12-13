# Game.strings key 35 — [influence] eliminated placeholder audit

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original English `Game.strings`: 13,965 bytes, 175 entries, SHA-256 `6e380a24cc34baa02af1d65e3f546fb7010ced79431bcbdf121fc97f5b3f9ba8`.
- Exact key/value: `35 = "[influence] eliminated."`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.

Thin slices independently scanned:

| Slice | Size | SHA-256 |
|---|---:|---|
| ARMv6 | 2,024,144 | `97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210` |
| ARMv7 | 2,015,920 | `df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2` |

A complete byte scan of both thin slices found no occurrence of `[influence]`, `influence`, or `eliminated` in ASCII, UTF-16LE, or UTF-16BE.

## Fixed Game-table consumer census

The canonical `Game` C string and CFString are unique in each slice (ARMv7 CFString `0x101F2C`; ARMv6 `0x103F2C`). The complete materialized-reference inventory is eight references per architecture in `GAME_TABLE_CFSTRING_XREF_AUDIT.md`.

The fixed Game-table callers resolve these source keys:

| Caller | Fixed Game.strings key(s) |
|---|---|
| `Result::getCharacterReplaceText()` | 90 |
| `Result::getCharacterUsableText()` | 172 |
| `Result::getStateCountText()` | 91 |
| `Result::createItemText()` | 86 |
| `ItemUsed::show()` | 84 |
| `ItemGet::show()` | 87, then 85 or 86 |

No fixed caller in this inventory requests key 35. The other two materialized references are the dynamic `EventText` and `WarInfo` paths through `Event::Map::getMessageId`; those are classified below. The full fixed xref list and paired function/call addresses remain in `GAME_TABLE_CFSTRING_XREF_AUDIT.md`.

## Dynamic Event::Data route — exhaustive 34-vector check

`EventText::getMessage()` and `WarInfo::setWinRequirementsNo()` are the only two direct callers of `Event::Map::getMessageId(int,int,int) const` in each complete ARM `__TEXT,__text` slice. Both resolve a registered `Event::Data` pair `(tableSelector, resourceKey)`; neither has a separate message-vector owner.

The complete initializer census was independently replayed from the ARMv7 and ARMv6 disassemblies:

- 34 registered creator functions per slice.
- 256 `Event::Data` entries reconstructed for every creator (8,704 records per architecture).
- All pair stores after the 256-entry vector constructor were followed through branches and loops.
- Both architecture runs completed with zero unsupported/unknown instructions and zero scan errors.
- Every reconstructed 256-entry array matches exactly between ARMv6 and ARMv7.

The target pair is `(tableSelector=0, resourceKey=35)`. It occurs **zero times** in all 34 arrays in both slices.

Numeric key 35 does occur with two other table selectors:

| EventText table selector | Actual table identity | Pair occurrences | Creator distribution |
|---:|---|---:|---|
| 0 | `Game` | **0** | none |
| 1 | `CommonSentence` | 67 | 19 Free Map creator arrays |
| 2 | `StoryTxt%02d` | 7 | Story creator arrays 3–9 |

Paired table-identity evidence in `EventText::getText(int,NSString*) const`:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| function entry | `0x8264C` | `0x83F1C` |
| selector-0 `Game` CFString | `0x101F2C` | `0x103F2C` |
| selector-1 `CommonSentence` CFString | `0x1025FC` | `0x1045FC` |
| selector-1 backing C string | `0xF83C4` | `0xFA3C4` |
| selector-2 `StoryTxt%02d` CFString | `0x10260C` | `0x10460C` |
| selector-2 backing C string | `0xF83D4` | `0xFA3D4` |
| selector-2 `stringWithFormat:` call | `0x826DC` | `0x83FAC` |
| final localized lookup send | `0x82728` | `0x83FF8` |

Selector 2 formats the Story table name from the current EventText map/stage index. Therefore pairs `(1,35)` and `(2,35)` belong to `CommonSentence` and `StoryTxtNN` resources respectively; neither is a lookup of `Game.strings:35`.

## Classification

**Confirmed static result:** no fixed Game-table caller requests key 35; no `[influence]` token literal occurs in either executable slice; and no record `(0,35)` exists in any of the 34 registered Event::Data vectors in either architecture. The numeric value 35 found in Event::Data is paired only with selectors 1 and 2, which resolve to other table families.

**Evidence boundary:** within the supplied ARMv6/ARMv7 binary, the canonical Game-table xref inventory and both registered Event::Data consumer paths show no static consumer for `Game.strings:35`. This is not a claim about external/injected code or any unidentified lookup path that bypasses the audited table owners. No live rendering or runtime callback is claimed.

## Next bounded localization task

The next exact source occurrence is `Game.strings` key 57:

```text
The [red] and the [green ]\r
have formed an alliance.
```

The token `[green ]` contains a significant space before the closing bracket. Trace these two exact tokens only; do not trim or normalize either token.
