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

**Open:** the reason for the ARMv7 Gold image-name format reference is unknown; its fallback and returned normal-branch text are now confirmed in the Gold follow-up above. Static caller classification found no native consumer for the three Lite keys; see the Lite whole-slice negative census below. No live UI or runtime execution is claimed.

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

**Confirmed fallback — paired `Text::Achievement::getText(NSString*)`:** both ARM slices send `localizedStringForKey:value:table:` to the main bundle with table `Achievement` and an explicit fallback NSString containing exactly one ASCII space (`0x20`):
  
| Role | ARMv7 | ARMv6 |
|---|---:|---:|
| `[NSBundle mainBundle]` call | `0xE8D2C` | `0xEABA8` |
| `localizedStringForKey:value:table:` call | `0xE8D50` | `0xEABCC` |
| selector reference | `0x1005E0` | `0x1025E0` |
| `Achievement` table CFString | `0x10345C` | `0x10545C` |
| fallback single-space CFString | `0x101EFC` | `0x103EFC` |
| backing C-string VA / exact bytes | `0xF75E8` / `20` | `0xF95E8` / `20` |

The source English `Achievement.strings` is 1,690 bytes, SHA-256 `ca7375b6c8cd62a8b1f425cd36ab940e4a89190f2bbecf5b864bc15ee934f753`, and has 31 entries. It contains no key `charaselect_face_zel.png`. Therefore the V7 normal-branch `getText` request for that absent key resolves through the helper's explicit fallback value: a one-space NSString, not an empty string. This is code/resource evidence; no live Foundation call or device result was captured.

**Confirmed V7 normal-branch consequence:** the second `stringWithFormat:` call uses the same no-directive `charaselect_face_zel.png` format object. Its variadic number arguments are not substituted. The following `stringByReplacingOccurrencesOfString:withString:` runs against the one-space fallback string, which contains no `[num]`; the replacement is a no-op and the normal-branch condition component remains exactly one ASCII space. The outer `Condition` template is first localized and has `[medal]` replaced with `Gold`, then its `[condition]` token is replaced with this one-space component. Thus for valid inputs routed through the common normal block (all 0–39 except 15, 17, and 22), the method's returned condition string is `Condition to win a Gold\\r\\n ` (one space after the CRLF).

**Special-branch exception:** inputs 15, 17, and 22 branch around the anomalous formatter. They request Achievement key `14` at V7 `0xE9258` (V6 `0xEB0D4`), call `getLevelText(3)` at V7 `0xE926C` (V6 `0xEB0E8`), and replace `[num]` in that localized key-14 text. Do not generalize the one-space result to these three branches.

Do not report the V6 numeric mapping as V7 behavior, do not silently repair the binary reference, and do not claim identical Gold-condition behavior across slices. Paired source-binary SHA and the exact instruction/cstring/CFString addresses above make this a reproducible architecture-specific discrepancy.

## Lite Achievement keys — whole-slice negative consumer census

The source English Achievement.strings dictionary contains these exact entries:

| Key | Exact value |
|---|---|
| LiteCondition | Condition to pass\r\n\r\n[condition] |
| LiteGet0 | You passed the training!\r\n\r\n[condition] |
| LiteGet1 | You passed the test!\r\n\r\n[condition] |

**Confirmed negative result — exact key literals:** none of the three exact key names occurs anywhere in either linked Mach-O slice as ASCII, UTF-16LE, or UTF-16BE bytes. The exact values remain in the supplied Achievement.strings resource, but the linked executable has no literal key reference to them.

**Confirmed call census — Text::Achievement::getText(NSString*):** the complete direct BL inventory in each slice is confined to the following functions:

| Caller | ARMv7 direct calls | ARMv6 direct calls |
|---|---|---|
| getSilverCondition() | 0xE8D84, 0xE8D90, 0xE8DC4 | 0xEAC00, 0xEAC0C, 0xEAC40 |
| getBronzeCondition() | 0xE8E0C, 0xE8E18, 0xE8E4C | 0xEAC88, 0xEAC94, 0xEACC8 |
| getGold() | 0xE8E90, 0xE8EA0 | 0xEAD0C, 0xEAD1C |
| getSilver() | 0xE8EE0, 0xE8EF0 | 0xEAD5C, 0xEAD6C |
| getBronze() | 0xE8F30, 0xE8F40 | 0xEADAC, 0xEADBC |
| getGoldCondition(int) | 0xE8F8C, 0xE8F9C, 0xE91E4, 0xE9258 | 0xEAE08, 0xEAE18, 0xEB060, 0xEB0D4 |

No direct caller of this helper outside those six functions was identified in either __TEXT,__text slice. In particular, none is a Lite consumer.

The Mach-O symbol table contains a Lite.mm object-file path and __GLOBAL__I_Lite.mm initializer in each slice, but no named Lite runtime method symbol. The initializer enters the shared C++ static initialization routine; this is not evidence that the three localized strings are consumed or displayed.

**Evidence boundary:** no statically identifiable native consumer for LiteCondition, LiteGet0, or LiteGet1 was found in the supplied ARMv6/ARMv7 executable. This does not exclude an unidentified dynamically constructed key or runtime behavior outside the linked code paths inspected. Do not label the Lite strings as used or unused at runtime without additional evidence.

**Remaining [condition] open item:** the ARMv7 Gold formatter still supplies charaselect_face_zel.png instead of %d; the downstream missing-key fallback/result has not been independently observed. Preserve that architecture-specific discrepancy as Open.
