# Map ID 37 / section 38 — structural trigger/event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Source is the original supplied `freemap.dat`, 329,995 bytes, SHA-256:
`791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.

Map IDs are zero-based while `freemap.dat` section numbers are one-based; Map ID 37 therefore uses section 38.

Section file bounds: `[0x4AAAF,0x4CA16)`, size `0x1F67` (8,039 bytes). Section SHA-256:
`545ac5077deeac30b5e001a8792b32210f62abe426fcf6f9f6629f878aec072f`.

The current-main parser tools were used on the original resource: `tools/inspect_map_pack.py`, `tools/inspect_map_event_directory.py`, and `tools/inspect_map_events.py`. The event parser output reports exact consumption through section offset `0x1F67`, with zero trailing bytes.

## Confirmed section directory path

- Dimension factors at section offsets `0x597/0x598`: `24,24`.
- Control byte at section offset `0x0E9B`: `0x0C`; mode selector 0, prefix byte count 12, grouped as `[4,4,4]`.
- Prefix records begin at `0x0E9C` and end at `0x0F14`.
- The chained signed-BE16 cursor table begins at `0x0F14`; the first signed value is `+26`, producing initial cursor `0x0F30`.
- All 256 chained cursor reads finish at section offset `0x1AB4`, which is also the event-count byte offset. Event count is 7.
- The seven event records and nested streams consume through exclusive section end `0x1F67`; trailing bytes: 0.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0E9C` | 0 | `0x0E9D` |
| 1 | 0 | `0x0E9D` | 6 | `0x0EA4` |
| 2 | 0 | `0x0EA4` | 8 | `0x0EAD` |
| 3 | 0 | `0x0EAD` | 12 | `0x0EBA` |
| 4 | 1 | `0x0EBA` | 8 | `0x0EC3` |
| 5 | 1 | `0x0EC3` | 6 | `0x0ECA` |
| 6 | 1 | `0x0ECA` | 4 | `0x0ECF` |
| 7 | 1 | `0x0ECF` | 10 | `0x0EDA` |
| 8 | 2 | `0x0EDA` | 12 | `0x0EE7` |
| 9 | 2 | `0x0EE7` | 14 | `0x0EF6` |
| 10 | 2 | `0x0EF6` | 14 | `0x0F05` |
| 11 | 2 | `0x0F05` | 14 | `0x0F14` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets are derived by adding section base `0x4AAAF`. The three bytes listed are raw descriptor bytes `+18..+20`; their route meaning is not assigned in this structural checkpoint.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 4 | `0x1AB5` | `0x4C564` | 7 | `04 00 00` | `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f` |
| 1 | 4 | `0x1B09` | `0x4C5B8` | 5 | `04 02 00` | `8bb9611f3c21f7e4fcd57f08401a54f4b58e8ad4f83128ef7c276cce71dfeb91` |
| 2 | 4 | `0x1B51` | `0x4C600` | 5 | `04 01 00` | `8d9b31cc6df2f59ebdc84a112a933ebc641110641d8745a52c6407016083fe64` |
| 3 | 4 | `0x1B99` | `0x4C648` | 5 | `04 03 00` | `36dc5b6bdef462995b8be52e8bfe6436e9b3b98e010e54cd26e3a268bfb70d07` |
| 4 | 1 | `0x1BE1` | `0x4C690` | 3 | `00 00 00` | `51d357b08a97ee1b525cba1aa34098a0a8c0e8282a9ef9866c28969782d38033` |
| 5 | 4 | `0x1C0F` | `0x4C6BE` | 99 | `05 04 00` | `451ad46e592317b10b42f13226bbed440d071c3076fee5fc4a7d24cb3cdcf4b3` |
| 6 | 4 | `0x1F28` | `0x4C9D7` | 5 | `07 00 00` | `35908f87d233218065127179951ba97416109edaf802369fa7e98441c6f744d9` |

Descriptor +18..+20 values are retained as bytes, not used as proof of a caller. In particular, do not assume event-index order is execution order or assign selector semantics before matching native `EventCheck` call arguments and selector-specific readers.

## Evidence boundary

**Confirmed**
- Original source identity and section SHA-256.
- Section 38 bounds, dimensions factors, control/mode byte, prefix count/group sizes and every prefix entry offset/length.
- Full 256-entry chained signed-BE16 cursor walk, event count offset/value, all seven descriptor locations/types/counts, raw +18..+20 bytes, native command-string hashes, exact end-of-section consumption and zero trailing bytes.
- Event 4 is type1 and has three nested records; the remaining six descriptors are type4. These are native numeric types only.

**Open**
- Native caller routes, exact `EventCheck` argument tuples, selector predicates and caller-side gates for events0–3,5,6 in ARMv6 and ARMv7.
- Whether event4/type1 follows the same deferred-start reservation route observed on prior Free Map sections; this must be established from the section and runtime mode path, not assumed.
- Command-level control flow, state mutations, runtime branch values, message labels, resource names and player-facing meaning for all seven bodies.

## Next bounded native action

Audit the six type4 records' native callers and selector-specific routes in both ARMv6 and ARMv7, preserving exact PCs, argument tuples, guard conditions and negative callsite results. Use the raw descriptor bytes only as search leads. Then trace the type1 record's EventDataInit scheduling and relevant RunStartScript path separately. Only after caller/scheduling matches are proven should nested bodies be decoded. Keep the 99-command event5 body for the route actually proved by its native caller; do not assume its descriptor's +18..+20 bytes imply the route without the selector reader proof.
