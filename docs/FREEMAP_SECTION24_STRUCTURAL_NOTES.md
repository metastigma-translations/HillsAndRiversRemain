# freemap.dat section24 — structural checkpoint

Date: 2026-12-19

## Source identity and exact outer bounds

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Top-level MapPack prefix: version1, section_count40, header_size0xA8.
- One-based section24 / zero-based index23.
- File bounds: [0x2EA00,0x31355); size0x2955 (10,581 bytes).
- Section SHA-256: 5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c.
- This is the section immediately preceding section25's verified start0x31355; the top-level end-offset table gives the same boundary.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Dimension factors | 18 × 18 |
| Product | 324 |
| BASE_DATA record span | 31 + 100×14 = 0x597 |
| Trailing-span start | 0x59B |
| Two span factors | 18,18 |
| dataEnd / control offset | 0x0AAB |
| Raw control byte | 0x0C (mode0, 12-entry prefix) |
| Prefix payload start | 0x0AAC |
| Prefix entries | 12 |
| Native group sizes | [4,4,4] |
| Prefix end / cursor table start | 0x0B24 |
| First signed-BE16 delta | +26 |
| Chained signed-BE16 reads | 256 |
| Cursor / event-count offset | 0x19B8 |
| Event-count byte file offset | 0x303B8 |
| Event count | 8 |
| Last consumed section offset | 0x2955 |
| Trailing bytes | 0 |

The two trailing-span factors produce 4×18×18 = 0x510 bytes after section offset0x59B, placing the native control byte at0xAAB. Control0x0C selects mode0; the native prefix group width is4, giving three groups of four entries. The first signed-BE16 cursor value is+26 at0xB24; all256 chained reads remain inside the section and end at0x19B8.

## Twelve CP932 prefix entries

| Index | Section offset | Raw bytes | Decoded entry |
|---:|---:|---|---|
| 0 | 0x0AAC | empty | empty |
| 1 | 0x0AAD | 83 41 83 89 83 93 | アラン |
| 2 | 0x0AB4 | 83 66 83 42 81 5B 83 93 | ディーン |
| 3 | 0x0ABD | 83 4E 83 8D 81 5B 83 68 8F AB 8C 52 | クロード将軍 |
| 4 | 0x0ACA | 83 94 83 42 83 49 83 89 | ヴィオラ |
| 5 | 0x0AD3 | 83 5F 83 82 83 93 | ダモン |
| 6 | 0x0ADA | 83 54 83 4C | サキ |
| 7 | 0x0ADF | 83 5B 83 8B 83 4D 83 45 83 58 | ゼルギウス |
| 8 | 0x0AEA | 83 86 83 8A 83 45 83 58 8E 6D 8A AF | ユリウス士官 |
| 9 | 0x0AF7 | 83 77 83 8B 83 78 83 8B 83 67 8E 6D 8A AF | ヘルベルト士官 |
| 10 | 0x0B06 | 83 54 83 93 83 66 83 42 83 41 8E 51 96 64 | サンディア参謀 |
| 11 | 0x0B15 | 83 74 83 8D 83 58 83 67 95 94 91 E0 92 B7 | フロスト部隊長 |

These raw CP932 entries match the 12-entry prefix values seen in adjacent free-map sections; their section24 offsets are independently recorded above.

## Eight event descriptors and exact nested-body bounds

| Event | Descriptor section/file | Type | Selector | +19 s8 | +20 s8 | Appearance +6 | Commands | Native body section | Wire | Native | Native SHA-256 |
|---:|---|---:|---:|---:|---:|---:|---:|---|---:|---:|---|
| 0 | 0x19B9 / 0x303B9 | 4 | 1 | 39 | 15 | 0 | 344 | [0x19D9,0x24A3) | 2,762 | 2,418 | 94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf |
| 1 | 0x24A3 / 0x30EA3 | 4 | 4 | 0 | 0 | 0 | 7 | [0x24C3,0x24F7) | 52 | 45 | c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f |
| 2 | 0x24F7 / 0x30EF7 | 4 | 4 | 2 | 0 | 0 | 5 | [0x2517,0x253F) | 40 | 35 | 8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91 |
| 3 | 0x253F / 0x30F3F | 4 | 4 | 1 | 0 | 0 | 5 | [0x255F,0x2587) | 40 | 35 | 8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64 |
| 4 | 0x2587 / 0x30F87 | 4 | 4 | 3 | 0 | 0 | 5 | [0x25A7,0x25CF) | 40 | 35 | 36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07 |
| 5 | 0x25CF / 0x30FCF | 4 | 5 | 4 | 0 | 0 | 99 | [0x25EF,0x28E8) | 761 | 662 | 4f4cc7eafd8b7ecfdc2f78413fdd997ce6f01817790400fb9880bb27bb9116e8 |
| 6 | 0x28E8 / 0x312E8 | 4 | 7 | 0 | 0 | 0 | 5 | [0x2908,0x2927) | 31 | 26 | 35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9 |
| 7 | 0x2927 / 0x31327 | 1 | 0 | 0 | 0 | 0 | 3 | [0x2947,0x2955) | 14 | 11 | 88d57596876c45c245494a4f47d7d01225b36b9ca712954c1c285cc69c38f711 |

All eight descriptors have appearance byte +6 equal to zero. The nested streams chain to the next descriptor and the final type1 body ends exactly at0x2955.

## Preliminary native-trigger grouping — caller trace still open

- Event0 is type4/selector1. Its signed +19..+20 word is 0x270F, the selector1 wildcard used by the shared turnEnd predicate. The 344-command body is the next native caller/body trace target.
- Events1–4 are type4/selector4 with signed +19 values0,2,1,3; the shared SetGameEnd selector4 path compares this byte to the state index. Exact section24 caller/body semantics remain to be traced.
- Event5 is type4/selector5 with +19=4, the shared wildcard accepted by SetBaseUser's valid-base owner-change path. Its 99-command body remains open.
- Event6 is type4/selector7 with +19=0; its exact SetGameEnd selector7 predicate and five-command body remain open.
- Event7 is type1 and passes the +6=0 appearance gate; its three-command body is deferred through Script+0x118/RunStartScript, as established for the same native type1 mechanism in section25.

These are selector-level leads from the native descriptor fields and previously decoded shared handlers, not claims that any event was reached in a live match.

## Confirmed / inferred / open

**Confirmed from original bytes and independent parser replay:** top-level section bounds and SHA; dimension factors18×18; trailing spans and exact control offset0xAAB; mode0/control0x0C; all12 CP932 prefix entry boundaries; cursor table0xB24 and first signed delta+26; all256 chained signed-BE16 reads; event-count byte at0x19B8; all8 exact-end descriptors; all nested-body counts, bounds, lengths and SHA values; final cursor exactly0x2955 with zero section trailing bytes.

**Inferred:** event0's +19..+20=0x270F likely selects the shared turnEnd wildcard path; events1–4 are likely SetGameEnd state results; event5 likely SetBaseUser wildcard; event6 likely SetGameEnd selector7; event7 uses deferred type1 start. These are native selector-to-handler family matches, not a decoded event body/caller trace.

**Open:** exact section24 caller PCs/argument paths; all8 nested command bodies and their ARMv6/ARMv7 effects; runtime branch/flag/base/army values; localized text and player-facing meaning; displayed Map ID.

## Next bounded native task

Trace section24 event0's type4/selector1 caller route in paired ARMv6/ARMv7, then decode its 344-command body directly from original bytes. Preserve the 0x270F wildcard semantics and every branch target; do not infer a displayed Map ID.
