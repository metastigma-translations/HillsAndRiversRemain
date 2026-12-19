# freemap.dat section 29 — structural checkpoint

Date: 2026-12-19

## Source identity

- Original extracted app archive: `HillsAndRiversRemain-original-extracted.zip`.
- `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Section number: 29 (one-based); zero-based pack index 28.
- File bounds: `[0x39843,0x3BFAE)`; size `0x276B` (10,091 bytes).
- Section SHA-256: `a4b2f57db41646b184124e48ba35aef454f668de7c8b8bc1371996436bac93b6`.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Grid area product | 900 = 30 × 30 |
| dataEnd / control offset | `0x13AB` |
| Raw control byte | `0x0C` (mode 0, prefix bound 12) |
| Prefix payload start | `0x13AC` |
| Prefix entries | 12 |
| Cursor table start | `0x1424` |
| First signed-BE16 delta | +26 |
| Chained signed-BE16 reads | 256 |
| Event-count byte offset | `0x22B8` |
| Event count | 7 |
| Event descriptors start | `0x22B9` |
| Last consumed section offset | `0x276B` |
| Trailing bytes | 0 |

The 12 length-prefixed CP932 entries decode as:

| Index | Section offset | Raw bytes | Decoded entry |
|---:|---:|---|---|
| 0 | `0x13AC` | empty | empty |
| 1 | `0x13AD` | `83 41 83 89 83 93` | アラン |
| 2 | `0x13B4` | `83 66 83 42 81 5B 83 93` | ディーン |
| 3 | `0x13BD` | `83 4E 83 8D 81 5B 83 68 8F AB 8C 52` | クロード将軍 |
| 4 | `0x13CA` | `83 94 83 42 83 49 83 89` | ヴィオラ |
| 5 | `0x13D3` | `83 5F 83 82 83 93` | ダモン |
| 6 | `0x13DA` | `83 54 83 4C` | サキ |
| 7 | `0x13DF` | `83 5B 83 8B 83 4D 83 45 83 58` | ゼルギウス |
| 8 | `0x13EA` | `83 86 83 8A 83 45 83 58 8E 6D 8A AF` | ユリウス士官 |
| 9 | `0x13F7` | `83 77 83 8B 83 78 83 8B 83 67 8E 6D 8A AF` | ヘルベルト士官 |
| 10 | `0x1406` | `83 54 83 93 83 66 83 42 83 41 8E 51 96 64` | サンディア参謀 |
| 11 | `0x1415` | `83 74 83 8D 83 58 83 67 95 94 91 E0 92 B7` | フロスト部隊長 |

All seven descriptors and all nested records fit the containing section exactly:

| Event index | Descriptor offset | Type byte (signed) | Nested command count | Descriptor bytes |
|---:|---:|---:|---:|---|
| 0 | `0x22B9` | 4 | 7 | `00 04 1D 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 00 00 00 00 00 00 00 00 00 00 00` |
| 1 | `0x230D` | 4 | 5 | `01 04 1B 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 02 00 00 00 00 00 00 00 00 00 00` |
| 2 | `0x2355` | 4 | 5 | `02 04 1C 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 01 00 00 00 00 00 00 00 00 00 00` |
| 3 | `0x239D` | 4 | 5 | `03 04 1D 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 04 03 00 00 00 00 00 00 00 00 00 00` |
| 4 | `0x23E5` | 1 | 3 | `05 01 19 01 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00` |
| 5 | `0x2413` | 4 | 99 | `06 04 1D 02 01 01 00 00 01 00 00 05 00 00 00 00 00 06 05 04 00 00 00 00 00 00 00 00 00 00` |
| 6 | `0x272C` | 4 | 5 | `04 04 17 06 01 01 00 00 00 00 00 00 00 00 00 00 00 00 07 00 00 00 00 00 00 00 00 00 00 00` |

Total nested commands: **129**. Event type distribution: six type-4 descriptors and one type-1 descriptor.

## Evidence boundary

**Confirmed:** all values above are from the supplied original `freemap.dat` bytes and an independent bounded replay of the native mode-0 prefix, all 256 signed-BE16 cursor advances, and the nested event parser. The section consumes exactly to its end.

**Not yet established:** native caller/selector mapping for all seven descriptors, which events are immediate/deferred/triggered, command semantics, event order, runtime values, UI/audio behavior, or any player-facing meaning for numeric descriptor fields.

The directory structure alone does not establish an execution order.

## Next bounded native task

Trace the native caller and descriptor gates for events 0–6, then decode the seven-command/type-4 and five-command/type-4 records first. Map the type-1/event4 three-command startup record to the actual immediate/deferred queue path. Then trace the 99-command type-4 event5 through confirmed ARMv6/ARMv7 handlers. Keep the event indices and selector/flag operands numeric until their readers prove their roles.
