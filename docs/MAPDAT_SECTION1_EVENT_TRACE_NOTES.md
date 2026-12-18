# map.dat section 1 — first Story resource event checkpoint

Date: 2026-12-18

## Source identity and reproducibility

The original supplied archive has SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Its bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.

Current-main parser blobs used on the original `map.dat`:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

The read-only pack inspector reports version1, 13 sections, header size `0x3C`, strictly increasing exclusive end offsets, final end equal to file size, and validation OK.

Section1 bounds are file offsets `[0x3C,0x1699)`, size `0x165D` (5,725 bytes). Section SHA-256: `74af523f978f756ea9bdc6c798e1cce87557c1e7ad21241094e1124ddb07f0cc`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598` are `15,15`. The native post-span control location is `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F` is `0x05`: low two bits select mode1; unsigned count is five prefix records.
- Prefix payload begins at `0x920`. Mode1 uses five groups of one entry each; each prefix record advances the cursor by `length+1`.
- The chained signed-BE16 table begins at section offset `0x94D`; its first signed value is `+238`, producing initial cursor `0x0A3D`.
- All 256 chained reads end at section offset `0x1237`, which is also the event-count byte offset. Event count is six.
- First descriptor begins at `0x1238`; all six descriptors and nested command vectors consume through exclusive section end `0x1699`; trailing bytes: zero.

### Prefix entry offsets

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | 0 | `0x0921` |
| 1 | 1 | `0x0921` | 12 | `0x092E` |
| 2 | 2 | `0x092E` | 6 | `0x0935` |
| 3 | 3 | `0x0935` | 8 | `0x093E` |
| 4 | 4 | `0x093E` | 14 | `0x094D` |

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x3C`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x1238` | `0x1274` | 9 | `00 00 00` | `c1da88fe4aa2a36a20e09952826a4666ffa75902898716ca123bdf96c88f090d` |
| 1 | 1 | `0x1287` | `0x12C3` | 46 | `00 00 00` | `bdfcb8b10cf2a7b52f47a1b0fb4545ffce16b0f7fd780852688ab9e2caeffb8d` |
| 2 | 4 | `0x1392` | `0x13CE` | 28 | `03 01 04` | `8685281247f0db0aa44cd5073fc546552572d167c0058f0360ec505a22f188a2` |
| 3 | 4 | `0x1441` | `0x147D` | 22 | `04 03 00` | `185b4f3bb4ba07856f61fe045d2b46bad78ff7373071623811d7cbe2abd3c7f2` |
| 4 | 4 | `0x14DC` | `0x1518` | 4 | `04 00 00` | `f5d9061741f7559251ca1ac32dff9bcb5c15001f1b04e4fa79de112fdcfd8d98` |
| 5 | 4 | `0x1510` | `0x154C` | 43 | `05 04 00` | `b1062f4d75c5d230ecc12a285d4af3e5734920e3c7393d36b22f3e99f9c8ac09` |

Numeric event-type inventory: one type0 (event0), one type1 (event1), and four type4 records (events2–5). The raw descriptor bytes are not promoted to caller/selector proof in this structural note. Event2's `03 01 04` is especially kept opaque until the matching native selector reader is found.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, section count13, section1 file bounds/hash, 15×15 dimensions, mode1/control byte, five single-entry prefix groups and exact prefix offsets.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 values, native command hashes, exact event payload consumption to section end and zero trailing bytes.
- All six native event streams are structurally decoded; this does not establish their execution order.

**Open**
- Whether this is selected through the ordinary Story selector0 path and the exact native mapping from Story stage index to `map.dat` section index.
- Native caller routes and selector readers for type4 events2–5, including event2's raw selector byte3.
- Actual EventDataInit scheduling and RunStartScript release path for event0/type0 and event1/type1 in the Story startup transition.
- Command graphs, runtime predicates, state mutations, message/resource names and player-facing meaning for all six bodies.

## Next bounded native action

Trace the Story startup call chain that selects `map.dat` section1 and prove the event0/type0 immediate and event1/type1 deferred reservation/handoff in both ARMv6 and ARMv7. In parallel within this same active map trace, match type4 events2–5 against actual `EventCheck` callers and selector-specific readers, preserving exact PCs, arguments and caller gates. Do not assign routes from event index or raw +18..+20 bytes. Decode the nested bodies only after their callers/scheduling routes are established.
