# Paired ARMv6/ARMv7 callgraph: final literal-pool false positives

Date: 2026-12-14

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Function-catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`.
- Raw candidate CSV SHA-256: `6ffb3672acdb76ffd99e570b14ca11c4ddc358aed42e24851e141631fbe5e47`.

## Confirmed candidate classification

The conservative aligned-word scan emits one unresolved branch-shaped word per architecture. Both rows are the same little-endian word, `0xEB851EB8`, at different architecture-relative addresses inside `Scene::Game::toLocalPoint(CGPoint const&) const`.

| Evidence | ARMv6 | ARMv7 |
|---|---:|---:|
| STABS method entry | `0x1427C` | `0x13824` |
| STABS method size | `0xF4` (244) | `0xE8` (232) |
| STABS method end / next function entry | `0x14370` | `0x1390C` |
| Actual method return | `0x14348` | `0x138F0` |
| PC-relative VFP load | `0x142E0` | `0x1388C` |
| VFP load word | `0xED9F7B1E` | `0xED9F3B1C` |
| VFP instruction | `VLDR d7, [pc, #120]` | `VLDR d3, [pc, #112]` |
| Effective literal address | `0x14360` | `0x13904` |
| Raw eight bytes at that address | `B8 1E 85 EB 51 B8 9E 3F` | `B8 1E 85 EB 51 B8 9E 3F` |

For ARM PC-relative addressing, the literal base is instruction address + 8. Therefore:

- ARMv6: `0x142E0 + 8 + 120 = 0x14360`.
- ARMv7: `0x1388C + 8 + 112 = 0x13904`.

The two words at each effective address form one little-endian IEEE-754 binary64 value:

`0x3F9EB851EB851EB8 = 0.03`.

The disassembly independently shows that the method has already returned before the candidate address (`pop {r4, r5, r6, r7, pc}` at ARMv6 `0x14348`, ARMv7 `0x138F0`). The next method begins at the STABS end boundary, ARMv6 `0x14370` and ARMv7 `0x1390C`. The candidate word is consequently literal-pool data, not an executable BL instruction.

## Result and retained scanner behavior

- **Genuine unresolved direct-BL candidates after manual paired audit: 0.**
- **Conservative raw branch-shaped matches retained in the scanner CSV: 1 per slice, 2 rows total.**
- **No direct-call edge is added or removed.** The raw artifact remains lossless and reproducible; the semantic classification is recorded here and in the callgraph manifest.
- The previous description “one unresolved BL-shaped candidate per slice” must be read as a raw scanner candidate, not an unresolved executable call.

Reproduction against the retained source archive: extract the Mach-O member recorded in `docs/FUNCTION_CATALOG_NOTES.md`, run LLVM 17.0.0 `llvm-objdump --macho --arch=armv6|armv7 -d`, inspect the two method tails and calculate the VFP literal addresses above. The source and raw-candidate hashes above identify the exact inputs.

This is a static ARMv6/ARMv7 binary result; it makes no claim about dynamic code or runtime behavior outside the supplied executable.
