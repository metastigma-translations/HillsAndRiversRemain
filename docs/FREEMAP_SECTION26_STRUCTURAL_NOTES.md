# freemap.dat section26 — structural checkpoint

Date: 2026-12-19

## Source identity

- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- One-based section26 / zero-based index25.
- File bounds: `[0x33776,0x35A22)`; size `0x22AC` (8,876 bytes).
- Section SHA-256: `3f9125da26fd8ffc6f563c8a2e2e3fadc2c2a29d1f63f7d7e61412bff55a6818`.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Dimension factors | 27 × 27 |
| Product | 729 |
| dataEnd / control offset | `0x10FF` |
| Raw control byte | `0x0C` (mode0, 12-entry prefix) |
| Prefix payload start | `0x1100` |
| Prefix entries | 12 |
| Cursor table start | `0x1178` |
| First signed-BE16 delta | +26 |
| Chained signed-BE16 reads | 256 |
| Cursor / event-count offset | `0x1D4C` |
| Event-count byte file offset | `0x354C2` |
| Event count | 7 |
| Last consumed section offset | `0x22AC` |
| Trailing bytes | 0 |

The 12 prefix entries are length-prefixed CP932 values:

| Index | Section offset | Raw bytes | Decoded entry |
|---:|---:|---|---|
| 0 | `0x1100` | empty | empty |
| 1 | `0x1101` | `83 41 83 89 83 93` | アラン |
| 2 | `0x1108` | `83 66 83 42 81 5B 83 93` | ディーン |
| 3 | `0x1111` | `83 4E 83 8D 81 5B 83 68 8F AB 8C 52` | クロード将軍 |
| 4 | `0x111E` | `83 94 83 42 83 49 83 89` | ヴィオラ |
| 5 | `0x1127` | `83 5F 83 82 83 93` | ダモン |
| 6 | `0x112E` | `83 54 83 4C` | サキ |
| 7 | `0x1133` | `83 5B 83 8B 83 4D 83 45 83 58` | ゼルギウス |
| 8 | `0x113E` | `83 86 83 8A 83 45 83 58 8E 6D 8A AF` | ユリウス士官 |
| 9 | `0x114B` | `83 77 83 8B 83 78 83 8B 83 67 8E 6D 8A AF` | ヘルベルト士官 |
| 10 | `0x115A` | `83 54 83 93 83 66 83 42 83 41 8E 51 96 64` | サンディア参謀 |
| 11 | `0x1169` | `83 74 83 8D 83 58 83 67 95 94 91 E0 92 B7` | フロスト部隊長 |

## Event descriptors and nested command bounds

| Event index | Descriptor offset | File offset | Type (+1) | Selector (+18) | +19 s8 | +20 s8 | Appearance (+6) | Commands | Native command bounds (section) | Wire bytes | Native bytes | Native SHA-256 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---|
| 0 | `0x1D4D` | `0x354C3` | 4 | 1 | 0 | 29 | 0 | 9 | `[0x1D6D,0x1DAB)` | 62 | 53 | `5cb8dedccd138db037fd1a085f7e710cde864c75afd944dc735ead72bdaf5d5d` |
| 1 | `0x1DAB` | `0x35521` | 0 | 0 | 0 | 0 | 0 | 2 | `[0x1DCB,0x1DD5)` | 10 | 8 | `00abc6af8cfe6d6816acd21b64b0182f65a10853e0c250f6b54f3f18276a871b` |
| 2 | `0x1DD5` | `0x3554B` | 4 | 4 | 0 | 0 | 0 | 7 | `[0x1DF5,0x1E29)` | 52 | 45 | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 3 | `0x1E29` | `0x3559F` | 4 | 4 | 2 | 0 | 0 | 16 | `[0x1E49,0x1EC7)` | 126 | 110 | `b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02` |
| 4 | `0x1EC7` | `0x3563D` | 4 | 4 | 1 | 0 | 0 | 16 | `[0x1EE7,0x1F65)` | 126 | 110 | `b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1` |
| 5 | `0x1F65` | `0x356DB` | 1 | 0 | 0 | 0 | 0 | 3 | `[0x1F85,0x1F93)` | 14 | 11 | `34358024259a3bbda592eeff3a909faaac88ade7b18ec5bb4edff23abe1b28a7` |
| 6 | `0x1F93` | `0x35709` | 4 | 5 | 4 | 0 | 0 | 99 | `[0x1FB3,0x22AC)` | 761 | 662 | `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8` |
| **Total** | | | | | | | | **152** | | **1,151** | **999** | |

Descriptor event0 selector1 has a signed BE16 operand at +19..+20 of `0x001D` (29). Event6 is selector5 with descriptor+19=4, the selector5 wildcard. Event1 has type0 and is a distinct immediate-reservation record; event5 is type1 and is a deferred-start record.

All seven descriptors have appearance byte +6 equal to zero; if examined by EventDataInit/EventCheck, their IsEventAppear branch passes immediately. The native caller and command semantics are not inferred from descriptor order.

## Evidence boundary

**Confirmed from original bytes and independent bounded parser replay:** outer pack section bounds and hashes, 27×27 extent, mode0/control0x0C prefix, 12 CP932 entry boundaries, all256 chained signed-BE16 reads, event-count byte, seven 30-byte descriptors, all seven nested counts and exact stream endings with zero trailing bytes.

Native caller routes, the concrete type0/type1 scheduling behavior, and the initial BASE_DATA → event0 → event6 path are now documented in FREEMAP_SECTION26_NATIVE_CALLER_TRACE_NOTES.md. Runtime queue occupancy, actual event execution/reachability, selected event6 branch, type1 presentation and player-facing map identity remain open.

The section number is not assigned a player-facing Map ID. Loader-selection/runtime evidence is required before naming it.

## Next bounded native task

Complete section26 event6's 99-command wire/native source table and map its branch targets and shared handler behavior against paired ARMv6/ARMv7 code.


## Event command-count sum correction — 2026-12-19

The prior total row showed147 nested commands, but the seven per-event descriptor counts are 9,2,7,16,16,3,99. Their arithmetic sum is **152**, not147. The wire-byte sum remains1,151 and the native-byte sum remains999; all seven streams still end at their recorded next descriptor/body boundary and the final cursor remains exactly0x22AC. This is an arithmetic-only correction; no offsets, bytes, descriptor counts, per-event counts, hashes or semantics change.
