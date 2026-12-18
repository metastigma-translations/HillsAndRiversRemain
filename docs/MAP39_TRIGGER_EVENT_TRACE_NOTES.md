# Map ID 39 / section 40 — structural event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Original supplied `freemap.dat`: 329,995 bytes, SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while DAT section numbers are one-based; Map ID39 uses section40.

Section file bounds: `[0x4ECAF,0x5090B)`, size `0x1C5C` (7,260 bytes). Section SHA-256: `c613a09e770678f1dedc41d28fe7d150982b51d296b3fb595f489fc6c03aabfe`.

Dimension factors at section offsets `0x597/0x598`: `21,15`.

The current-main parser implementations were checked and mirrored on the original resource: `tools/inspect_map_pack.py` (blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`), `tools/inspect_map_event_directory.py` (blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`), and `tools/inspect_map_events.py` (blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`). Section40's nested parser consumes exactly through `0x1C5C`; no trailing bytes remain.

## Confirmed section directory path

- Post-span control byte at section offset `0x0A87`: `0x0C`; mode selector0, prefix byte count12, grouped `[4,4,4]`.
- Prefix records start at `0x0A88` and finish at `0x0B00`.
- Chained signed-BE16 cursor table begins at `0x0B00`; first signed value is `+26`, producing initial cursor `0x0B1C`.
- All 256 chained reads finish at section offset `0x1702`, which is also the event-count byte offset. Event count: `9`.
- Nine descriptors and all nested strings consume through exclusive section end `0x1C5C`; trailing bytes: `0`.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0A88` | 0 | `0x0A89` |
| 1 | 0 | `0x0A89` | 6 | `0x0A90` |
| 2 | 0 | `0x0A90` | 8 | `0x0A99` |
| 3 | 0 | `0x0A99` | 12 | `0x0AA6` |
| 4 | 1 | `0x0AA6` | 8 | `0x0AAF` |
| 5 | 1 | `0x0AAF` | 6 | `0x0AB6` |
| 6 | 1 | `0x0AB6` | 4 | `0x0ABB` |
| 7 | 1 | `0x0ABB` | 10 | `0x0AC6` |
| 8 | 2 | `0x0AC6` | 12 | `0x0AD3` |
| 9 | 2 | `0x0AD3` | 14 | `0x0AE2` |
| 10 | 2 | `0x0AE2` | 14 | `0x0AF1` |
| 11 | 2 | `0x0AF1` | 14 | `0x0B00` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets are derived by adding section base `0x4ECAF`. Raw descriptor +18..+20 bytes are preserved without assigning selector meaning. Native command hashes cover concatenated marker+payload strings (signed-length wire bytes excluded).

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1703` | `0x503B2` | 15 | `01 27 0F` | `9cbaead0f92f6605f487d864217014722a572166e3735ff24e41c223a0677fcd` |
| 1 | 0 | `0x1785` | `0x50434` | 1 | `00 00 00` | `44ca277bfc77dbe8db50ce08d33458870c10dbe8ce9e83b45c3c69fe3607f840` |
| 2 | 4 | `0x17AA` | `0x50459` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 3 | 4 | `0x17F2` | `0x504A1` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 4 | 4 | `0x183A` | `0x504E9` | 5 | `04 03 00` | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 5 | 1 | `0x1882` | `0x50531` | 3 | `00 00 00` | `8471de12bcfc061e28ef2b413f63c671fbf28fb42f7ab3d90833e719523d4ea3` |
| 6 | 4 | `0x18B0` | `0x5055F` | 99 | `05 04 00` | `c792eb09c8fd3f88d2943a43b60c190e86c8e761c76a0630d01016e784a2db83` |
| 7 | 4 | `0x1BC9` | `0x50878` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 8 | 4 | `0x1C1D` | `0x508CC` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

### Structural cross-map matches

- Events2 and3 command-string hashes exactly match Map38 events1 and2 respectively; event7 exactly matches Map38 event0; event8 exactly matches Map38 event4. This is a byte-level comparison only and does not assign routes by analogy.
- Event4 command hash `36dc...` is the same five-command body as the selector7 reference-state0 script already seen in Map37 event7; event8 hash `3590...` is the same short selector7 body seen in Map37 event6. Do not equate their descriptors' selector readers merely because command bodies match.
- The 99-command event6 hash differs from Map38 event3's 99-command stream; any reuse of graph semantics requires a separate complete comparison.

## Evidence boundary

**Confirmed**
- Source file identity, section40 bounds/size/hash, dimension factors, post-span control/mode, all twelve prefix entry offsets/lengths, complete 256-read cursor chain, event-count offset/value, all nine descriptor offsets/types/counts/raw +18..+20 bytes and native command hashes.
- All nine nested bodies parse to the exclusive end `0x1C5C`, zero trailing bytes.
- Numeric event-type inventory: type0 event1; type1 event5; type4 events0,2,3,4,6,7,8.

**Open**
- Native caller routes, selector readers, EventCheck arguments and caller-side guards for all type4 descriptors.
- Type0/type1 startup reservation and Map ID39's actual updateMapView/RunStartScript path.
- Command-level control flow, runtime gates, state/flag/audio/effect side effects and player-facing meaning for all nine bodies.

## Next bounded native action

Audit Map39's type4 descriptors against actual ARMv6/ARMv7 callers and selector readers, preserving exact PCs, argument tuples, selector predicates, caller guards and negative callsite results. The raw +18..+20 bytes and body hashes are search leads, not proof. Separately trace the immediate type0 event1 and deferred type1 event5 scheduling, including Map ID39's second updateMapView mask path. Only after each route is established should the nested bodies be decoded. Keep event0's +18=1 / +19..+20=0x270F distinct from the ordinary selector4/5/7 records until its caller is proven.
