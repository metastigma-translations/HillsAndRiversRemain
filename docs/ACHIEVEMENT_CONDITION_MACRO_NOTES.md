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
