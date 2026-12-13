# Lite.strings PlayStage? — bounded native consumer audit

Date: 2026-12-13

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Source: Payload/国破れて山河.app/English.lproj/Lite.strings.
- File size: 376 bytes; entries: 8.
- Lite.strings SHA-256: 16603074094d34ae5daa9b93f178460d88066582b8712878d4e1be0288c90c9b.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- ARMv6 thin Mach-O SHA-256: 97232fa84b7ba0e996d4baef10592b3a8f0ca7f35aead30d8d0f287c962c1210.
- ARMv7 thin Mach-O SHA-256: df6dab6e59cb819fad526042c6687b5535260ecf6bf52d725ad96c865c454ce2.

Exact source entry: Lite.strings key PlayStage? = Play followed by CRLF, [stagename], and ?.

## Fixed-literal and CFString census

The complete thin Mach-O scans show:

- No null-delimited standalone C string PlayStage? occurs in either slice.
- No CFString record has exact value PlayStage? in either slice.
- No standalone C string or CFString Lite occurs as a table identifier in either slice.
- The byte substring PlayStage? does occur once, but only as the suffix of the different System key kPlayStage?; the preceding byte is the literal k, and the complete C string is kPlayStage?. Do not re-label that System key as the Lite key.
- The exact [stagename] CFString is present, but it is already consumed by separate System RankList/MapDetail paths. Its presence does not establish a Lite-table consumer.

Paired identities for the similarly named but distinct System path:

| Literal | ARMv7 | ARMv6 |
|---|---:|---:|
| kPlayStage? CFString | 0x1022DC | 0x1042DC |
| kPlayStage? backing C string | 0xF7D38 | 0xF9D38 |
| [stagename] CFString | 0x10231C | 0x10431C |
| [stagename] backing C string | 0xF7D60 | 0xF9D60 |

The MapDetail System-template callsites for kPlayStage? are already documented in RANKLIST_STAGE_NAME_MACRO_NOTES.md (V7 0x63654; V6 0x64DA8). That caller resolves a different key in the System table and remains closed; it is not evidence for Lite.strings:PlayStage?.

## Lite object/symbol census

The Mach-O symbol tables contain the source/object path Lite.mm and the static initializer __GLOBAL__I_Lite.mm only. The initializer addresses are ARMv7 0xEC0B0 and ARMv6 0xEDF88. No named Lite runtime method symbol was found in either slice. The existence of the source path/initializer is not proof of a localized prompt consumer.

## Classification

Confirmed bounded negative result: the supplied executable has no fixed standalone key or CFString for Lite.strings:PlayStage?, no Lite table CFString, and no named Lite runtime method consumer. The one PlayStage? substring is part of the different System key kPlayStage?, whose RankList/MapDetail consumers are already documented separately.

Evidence boundary: this excludes fixed-literal and named-method evidence in the supplied ARMv6/ARMv7 executable. It does not exclude runtime-generated keys, indirect lookup through external code, or a code path outside the supplied executable. No live Lite prompt display is claimed.