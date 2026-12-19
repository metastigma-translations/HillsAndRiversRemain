# freemap.dat section27 — structural checkpoint

Date: 2026-12-19

## Source identity

- Original `freemap.dat` SHA-256: `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- One-based section27 / zero-based index26.
- File bounds: `[0x35A22,0x379F3)`; size `0x1FD1` (8,145 bytes).
- Section SHA-256: `e2fb9e3dff76b82cd79c5250522231ee5ace00a0a47a5351ac09169e5c8cbdea`.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Dimension factors | 21 × 21 |
| Product | 441 |
| dataEnd / control offset | `0x0C7F` |
| Raw control byte | `0x0C` (mode0, 12-entry prefix) |
| Prefix payload start | `0x0C80` |
| Prefix entries | 12 |
| Cursor table start | `0x0CF8` |
| First signed-BE16 delta | +26 |
| Chained signed-BE16 reads | 256 |
| Cursor / event-count offset | `0x1B8C` |
| Event-count byte file offset | `0x375AE` |
| Event count | 6 |
| Event descriptors start | `0x1B8D` |
| Last consumed section offset | `0x1FD1` |
| Trailing bytes | 0 |

The 12 length-prefixed CP932 entries match the common Free Map prefix used by nearby sections: empty; アラン; ディーン; クロード将軍; ヴィオラ; ダモン; サキ; ゼルギウス; ユリウス士官; ヘルベルト士官; サンディア参謀; フロスト部隊長. Their section-relative length-byte offsets are `0x0C80,0x0C81,0x0C88,0x0C91,0x0C9E,0x0CA7,0x0CAE,0x0CB3,0x0CBE,0x0CCB,0x0CDA,0x0CE9`.

## Event descriptors and nested command bounds

| Event index | Descriptor offset | File offset | Type (+1) | Selector (+18, type4) | +19 | Appearance (+6) | Commands | Native command bounds (section) | Wire bytes | Native bytes | Native SHA-256 |
|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---|
| 0 | `0x1B8D` | `0x375AF` | 4 | 4 | 0 | 0 | 7 | `[0x1BAD,0x1BE1)` | 52 | 45 | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | `0x1BE1` | `0x37603` | 4 | 5 | 4 | 0 | 91 | `[0x1C01,0x1EBA)` | 697 | 606 | `0e1876636e54cd25b1b83dc7e9223345b0b83e0af96fa80212ad71704e7d0112` |
| 2 | `0x1EBA` | `0x378DC` | 4 | 4 | 2 | 0 | 5 | `[0x1EDA,0x1F02)` | 40 | 35 | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 3 | `0x1F02` | `0x37924` | 4 | 4 | 3 | 0 | 5 | `[0x1F22,0x1F4A)` | 40 | 35 | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 4 | `0x1F4A` | `0x3796C` | 4 | 4 | 1 | 0 | 5 | `[0x1F6A,0x1F92)` | 40 | 35 | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 5 | `0x1F92` | `0x379B4` | 4 | 7 | 0 | 0 | 5 | `[0x1FB2,0x1FD1)` | 31 | 26 | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |
| **Total** | | | | | | | **118** | | **900** | **782** | |

All six event descriptors have appearance byte +6 equal to zero; the common `IsEventAppear` helper therefore takes its immediate-success branch if each record is examined. The type bytes/selectors are retained as numeric evidence; no event execution order is inferred from descriptor index.

## Evidence boundary

**Confirmed from original bytes and independent bounded parser replay:** outer pack section bounds, source and section SHA values, 21×21 dimension factors, mode0/control0x0C prefix, 12 CP932 entry boundaries, all 256 chained signed-BE16 cursor advances, event-count byte, six 30-byte descriptors, all six nested counts and exact stream endings with zero trailing bytes.

**Not yet established:** native caller routes for the four selector4 records, selector5 event1, or selector7 event5; whether the descriptors are ever selected during play; event reservation/order; nested command semantics; runtime owner/count/flag values; visible/audio/localized behavior.

The section number is not used as a player-facing Map ID in this note. Although nearby later sections have a documented zero-based Map ID relation, section27 itself still requires a loader-selection/caller proof before assigning a displayed ID.

## Next bounded native task

Trace the section27 type4 caller routes against ARMv6/ARMv7 and decode event1's 91-command selector5/SetBaseUser owner-change body. Then decode the four short selector4 records and short selector7 record only where each is matched to its actual caller. Preserve the section-specific offsets, operands, branch anomalies and negative callsite results.
