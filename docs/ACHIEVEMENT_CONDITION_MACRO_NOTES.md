# Achievement [condition] macro expansion

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- ARMv6 and ARMv7 were disassembled independently. Addresses below are slice-relative VAs, not runtime/ASLR addresses.
- Original English `Achievement.strings` SHA-256: `ca7375b6c8cd62a8b1f425cd36ab940e4a89190f2bbecf5b864bc15ee934f753`.

## Exact source dictionary entries

The original binary property list contains:

| Key | Exact value |
|---|---|
| `Condition` | `Condition to win a [medal]\r\n[condition]` |
| `Silver` | `Silver` |
| `Bronze` | `Bronze` |
| `Gold` | `Gold` |
| `0` | `Stage Complete` |
| `1` | `Completed with Rank A or higher.` |
| `LiteCondition` | `Condition to pass\r\n\r\n[condition]` |
| `LiteGet0` | `You passed the training!\r\n\r\n[condition]` |
| `LiteGet1` | `You passed the test!\r\n\r\n[condition]` |

## Paired native references

| Role | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| `Text::Achievement::getSilverCondition()` entry | `0xE8D70` | `0xEABEC` |
| `Text::Achievement::getBronzeCondition()` entry | `0xE8DF8` | `0xEAC74` |
| `Text::Achievement::getGoldCondition(int)` entry | `0xE8F70` | `0xEADEC` |
| `[condition]` CFString xref in Silver method | `0xE8DB4` | `0xEAC30` |
| `[condition]` CFString xref in Bronze method | `0xE8E3C` | `0xEACB8` |
| `[condition]` CFString xref in Gold method | `0xE92C4` | `0xEB140` |

The exact `stringByReplacingOccurrencesOfString:withString:` selector reference is in `__objc_selrefs` at ARMv7 `0x1005DC` and ARMv6 `0x1025DC`. The CFString objects are in `__cfstring`:

| Literal | ARMv7 CFString | ARMv6 CFString |
|---|---:|---:|
| `[condition]` | `0x10346C` | `0x10546C` |
| `Silver` | `0x10347C` | `0x10547C` |
| `Condition` | `0x10348C` | `0x10548C` |
| `[medal]` | `0x10349C` | `0x10549C` |
| `Bronze` | `0x1034AC` | `0x1054AC` |
| `0` | `0x1034BC` | `0x1054BC` |
| `Gold` | `0x1034CC` | `0x1054CC` |

## Confirmed data flow

### Silver

Both slices perform the same sequence in `getSilverCondition()`:

1. Localize the `Achievement.strings` key `Silver`.
2. Localize the generic `Condition` template.
3. Replace its exact `[medal]` token with the localized `Silver` string.
4. Localize key `1` (`Completed with Rank A or higher.`).
5. Replace exact `[condition]` with that localized value and return the resulting string.

### Bronze

Both slices perform the corresponding sequence in `getBronzeCondition()`:

1. Localize key `Bronze`.
2. Localize the same `Condition` template and replace `[medal]` with `Bronze`.
3. Localize key `0` (`Stage Complete`).
4. Replace exact `[condition]` with that value.

### Gold

`getGoldCondition(int)` in both slices directly references the same `[condition]` CFString and the `Gold` / `Condition` literals. It uses an argument-dependent branch/table to build the condition text. The complete input-to-localization-key mapping has not yet been exhaustively decoded and remains Open; this note does not infer it from the displayed English text.

## Evidence boundary

**Confirmed statically:** original dictionary bytes and exact values; ARMv7/ARMv6 function entries; all three direct `[condition]` CFString references; the `[medal]` and `[condition]` replacement sequence for Silver and Bronze; numeric dictionary keys used by those two methods.

**Open:** the `[condition]` occurrences in `LiteCondition`, `LiteGet0` and `LiteGet1` have not yet been paired with their consumer paths. The full `getGoldCondition(int)` argument-to-key mapping also remains open. No live execution, runtime callback order, or on-device rendering is claimed.

## Gold follow-up — paired dispatch table and ARM-slice formatting divergence

The previous statement that the Gold argument-to-key mapping was simply “not yet decoded” is now refined: the 40-entry branch table has been recovered in both slices. However, the two slices do **not** use the same format string at the point where they build the key and numeric replacements. Therefore the table is a confirmed V6 mapping, but it is not safe to project that mapping onto V7.

### Entry checks and branch table

`getGoldCondition(int)` compares its input with 39 and dispatches through a 40-entry jump table (V7 `0xE8FC0–0xE9068`; V6 `0xEAE3C–0xEAEE4`). Values above 39 enter the assertion path. In the V6 implementation, the normal branches put the following decimal dictionary-key candidate in r3 and optional numeric values in r12/r9:

| Input | r3 key in V6 | r12 | r9 |
|---:|---:|---:|---:|
| 0 | 11 | — | — |
| 1 | 2 | 40 | — |
| 2 | 3 | 30 | — |
| 3 | 11 | — | — |
| 4 | 10 | — | — |
| 5 | 7 | 40 | — |
| 6 | 16 | 300 | — |
| 7 | 8 | — | — |
| 8 | 5 | 50 | 20 |
| 9 | 5 | 50 | 25 |
| 10 | 15 | — | — |
| 11 | 12 | 2 | — |
| 12 | 11 | — | — |
| 13 | 13 | — | — |
| 14 | 17 | 200 | — |
| 15 | special key 14 path | — | — |
| 16 | 8 | — | — |
| 17 | special key 14 path | — | — |
| 18 | 5 | 40 | 15 |
| 19 | 17 | 400 | — |
| 20 | 8 | — | — |
| 21 | 12 | 1 | — |
| 22 | special key 14 path | — | — |
| 23 | 7 | 40 | — |
| 24 | 17 | 150 | — |
| 25 | 8 | — | — |
| 26 | 17 | 200 | — |
| 27 | 16 | 250 | — |
| 28 | 5 | 40 | 20 |
| 29 | 17 | 250 | — |
| 30 | 11 | — | — |
| 31 | 6 | 20 | — |
| 32 | 16 | 350 | — |
| 33 | 6 | 40 | — |
| 34 | 17 | 150 | — |
| 35 | 5 | 40 | 20 |
| 36 | 6 | 40 | — |
| 37 | 9 | 2 | — |
| 38 | 13 | — | — |
| 39 | 18 | — | — |

The three special inputs 15, 17 and 22 branch to the same block: request Achievement key `14`, call `Text::Achievement::getLevelText(3)`, and replace the `[num]` token before the result is inserted into the outer `Condition` template. The other rows are the exact register values emitted by the jump-table target blocks; r12/r9 are recorded as raw arguments, not assigned semantic token names here.

### Confirmed ARMv6 / ARMv7 format divergence

The common normal-branch block invokes `NSString stringWithFormat:` twice: first to construct the dictionary key from r3, then to construct decimal replacement text from r12/r9. The format constant is different between the executable slices:

| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `NSString` class reference | `0x10072C` | `0x10272C` |
| `stringWithFormat:` selector reference | `0x1005D8` | `0x1025D8` |
| format CFString passed to both formatting calls | `0x10299C` | `0x103F9C` |
| backing C string | `0xF8964` | `0xF96E8` |
| exact backing text | `charaselect_face_zel.png` | `%d` |
| byte length | 24 | 2 |
| first formatting call | `0xE91E0` | `0xEB05C` |
| `getText` call with formatted key | `0xE91E4` | `0xEB060` |
| second formatting call | `0xE9208` | `0xEB084` |

**Confirmed:** ARMv6 uses `%d`, so its r3 value is formatted as a decimal key and its r12/r9 values are formatted as decimal strings for the subsequent replacement calls. The candidate key/value mapping in the table above is therefore supported for V6.

**Confirmed discrepancy:** ARMv7 instead passes the exact CFString `charaselect_face_zel.png` to `stringWithFormat:`. That string contains no percent-format directive, so r3/r12/r9 are not interpolated by these calls. The next `getText` receives the formatted result, not the V6 decimal key. The source English `Achievement.strings` dictionary has no key named `charaselect_face_zel.png`.

**Open:** why the V7 linked binary points at this image-name CFString instead of the corresponding `%d` CFString, and what fallback value the V7 localization path ultimately returns for that missing key. Do not report the V6 numeric mapping as V7 behavior, do not silently repair the binary reference, and do not claim identical Gold-condition behavior across slices. Paired source-binary SHA and the exact instruction/cstring/CFString addresses above make this a reproducible architecture-specific discrepancy.
