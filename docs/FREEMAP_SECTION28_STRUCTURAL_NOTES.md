# freemap.dat section28 — structural checkpoint

Date: 2026-12-19

## Source identity

- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- One-based section28 / zero-based index27.
- File bounds: `[0x379F3,0x39843)`; size `0x1E50` (7,760 bytes).
- Section SHA-256: `741e77d6e4c9b9996588c7dbc6509a28d9bf4a3ba391dbc312c7dfa723b10341`.

The adjacent already-traced section29 begins at file offset `0x39843`; there is no gap or overlap. Based on the established resource-section ↔ map-ID relation observed for sections17,19,29–40, section28 corresponds to Map ID27; this display mapping is an inference from the observed index relationship, not a result of a runtime selection capture.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Dimension factors | 24 × 18 |
| Product | 432 |
| dataEnd / control offset | `0x0C5B` |
| Raw control byte | `0x0C` (mode0, 12-entry prefix) |
| Prefix payload start | `0x0C5C` |
| Prefix entries | 12 |
| Cursor table start | `0x0CD4` |
| Chained signed-BE16 reads | 256 |
| Event-count byte offset | `0x1886` |
| Event count | 8 |
| Event descriptors start | `0x1887` |
| Last consumed section offset | `0x1E50` |
| Trailing bytes | 0 |

The 12 CP932 prefix names and byte strings match section29 exactly:
empty; アラン; ディーン; クロード将軍; ヴィオラ; ダモン; サキ; ゼルギウス; ユリウス士官; ヘルベルト士官; サンディア参謀; フロスト部隊長.

## Event descriptors

| Event index | Descriptor offset | Type (signed +1) | Selector (+18, type4 only) | Anchor / value (+19) | Appearance byte (+6) | Nested commands | Command stream bounds |
|---:|---:|---:|---:|---:|---:|---:|---|
| 0 | `0x1887` | 4 | 4 | 0 | 0 | 7 | `[0x18A7,0x18DB)` |
| 1 | `0x18DB` | 4 | 4 | 2 | 0 | 5 | `[0x18FB,0x1923)` |
| 2 | `0x1923` | 4 | 4 | 1 | 0 | 5 | `[0x1943,0x196B)` |
| 3 | `0x196B` | 4 | 4 | 3 | 0 | 5 | `[0x198B,0x19B3)` |
| 4 | `0x19B3` | 4 | 5 | 4 | 0 | 99 | `[0x19D3,0x1CCC)` |
| 5 | `0x1CCC` | 4 | 1 | 39 | 0 | 33 | `[0x1CEC,0x1DE3)` |
| 6 | `0x1DE3` | 1 | — | — | 0 | 3 | `[0x1E03,0x1E11)` |
| 7 | `0x1E11` | 4 | 7 | 0 | 0 | 5 | `[0x1E31,0x1E50)` |
| **Total** | | | | | | **162** | |

The event types are seven type4 records and one type1 record. All eight descriptor appearance bytes are zero. The type4 selector distribution is selector4 ×4, selector5 ×1, selector1 ×1, and selector7 ×1.

## Evidence boundary

**Confirmed from original bytes and independent bounded parser replay:** outer pack section boundaries, SHA values, 24×18 dimension factors, mode0/control0x0C prefix, 12 CP932 entries, all256 chained signed-BE16 cursor advances, event-count byte, all eight descriptors, each nested-command count, exact stream end and zero trailing bytes.

**Not yet established:** caller routes and runtime gates for selectors1/4/5/7 in this specific section; event reservation/order; type1 deferred consumption; nested command semantics; runtime owner/count/flag values; visible/audio/localized behavior.

The descriptor order is not assumed to be execution order. The zero appearance byte proves only that the common IsEventAppear gate takes its immediate branch; it does not prove that the event is selected by a caller.

## Next bounded native task

Map the four type4 selector routes (4,5,1,7) to exact paired ARMv6/ARMv7 callers and evaluate descriptor-specific arguments. Then decode the seven-command state0 event and the three-command type1 record before proceeding to the 99-command selector5 body and 33-command selector1 body. Preserve all numeric IDs and do not infer a player-facing name.
