# Map ID 38 / section 39 — structural event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Source is the original supplied `freemap.dat`, 329,995 bytes, SHA-256:
`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while `freemap.dat` section numbers are one-based; Map ID38 therefore uses section39.

Section file bounds: `[0x4CA16,0x4ECAF)`, size `0x2299` (8,857 bytes). Section SHA-256:
`78e25aff1c8ba71951853790bf8c3e10af117214c3b3c5989b197f10b558233f`.

Section dimension factors at offsets `0x597/0x598` are `27,30`.

The current-main parser tools were run against the original resource: `tools/inspect_map_pack.py`, `tools/inspect_map_event_directory.py`, and `tools/inspect_map_events.py`. The event parser consumes exactly through section offset `0x2299`, with zero trailing bytes.

## Confirmed section directory path

- Control byte at section offset `0x1243` (file offset `0x4DC59`) is `0x0C`; mode selector0, prefix byte count12, grouped `[4,4,4]`.
- Prefix records begin at `0x1244` and end at `0x12BC`.
- The chained signed-BE16 cursor table begins at `0x12BC`; first signed value is `+26`, producing initial cursor `0x12D8`.
- All 256 chained cursor reads finish at section offset `0x1E5C`, which is also the event-count byte offset. Event count is5.
- The five descriptor records and nested streams consume through exclusive section end `0x2299`; trailing bytes0.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x1244` | 0 | `0x1245` |
| 1 | 0 | `0x1245` | 6 | `0x124C` |
| 2 | 0 | `0x124C` | 8 | `0x1255` |
| 3 | 0 | `0x1255` | 12 | `0x1262` |
| 4 | 1 | `0x1262` | 8 | `0x126B` |
| 5 | 1 | `0x126B` | 6 | `0x1272` |
| 6 | 1 | `0x1272` | 4 | `0x1277` |
| 7 | 1 | `0x1277` | 10 | `0x1282` |
| 8 | 2 | `0x1282` | 12 | `0x128F` |
| 9 | 2 | `0x128F` | 14 | `0x129E` |
| 10 | 2 | `0x129E` | 14 | `0x12AD` |
| 11 | 2 | `0x12AD` | 14 | `0x12BC` |

## Confirmed event directory

Descriptor offsets below are section-relative; file offsets are derived by adding section base `0x4CA16`. Bytes +18..+20 are recorded as raw values only. They are not yet treated as proof of a caller or selector.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1E5D` | `0x4E873` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | 4 | `0x1EB1` | `0x4E8C7` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 2 | 4 | `0x1EF9` | `0x4E90F` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 3 | 4 | `0x1F41` | `0x4E957` | 99 | `05 04 00` | `a8faf30b7b5ecf4e39554abfe7bae92d50fdafdfd83002b14013d8fba971057b` |
| 4 | 4 | `0x225A` | `0x4EC70` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

Descriptor +18..+20 values are retained as bytes, not used as caller proof. In particular, do not infer that the three short event bodies with hashes matching Map37 events0–2 share the same route or semantics until their Map38 caller checks are independently matched.

## Comparative facts and evidence boundary

**Confirmed**
- Original source identity and section SHA-256.
- Section39 bounds, size, dimension factors, mode/control byte, twelve prefix entries and every prefix entry offset/length.
- Full 256-entry chained signed-BE16 cursor walk, event-count offset/value, all five descriptor locations/types/counts, raw +18..+20 bytes, native command-string hashes, exact end-of-section consumption and zero trailing bytes.
- All five records are native type4; this section contains no type0 or type1 descriptor.
- Map38 event0/1/2 native command-string hashes are identical to Map37 event0/1/2 respectively. Map38 event3's 99-command stream is different from Map37 event5's 99-command stream. This is a byte-level comparison only.

**Open**
- Native caller routes, exact `EventCheck` argument tuples, selector predicates and caller-side gates for events0–4 in ARMv6 and ARMv7.
- Whether any record is run at startup or through a particular process path; do not infer this from event type alone.
- Command-level control flow, state mutations, runtime branch values, message labels, resource names and player-facing meaning for all five bodies.

## Next bounded native action

Audit all five type4 records against actual native callers in ARMv6 and ARMv7. Match `EventCheck` call arguments and selector-specific readers; record exact PCs, guard predicates, state ownership and negative callsite results. Use the raw +18..+20 fields and shared command hashes only as search leads. Once each route is proven, decode the three short bodies and the distinct 99-command event3 graph. Do not copy Map37's caller assignments or body interpretation without a Map38-specific match.
