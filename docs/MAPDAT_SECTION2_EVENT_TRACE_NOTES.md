# map.dat section 2 — next Story resource structural checkpoint

Date: 2026-12-18

## Source identity and reproducibility

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Original `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, header size `0x3C`.

Section2 bounds: file offsets `[0x1699,0x2E75)`, size `0x17DC` (6,108 bytes). Section SHA-256: `9627b42d2d2068a5d66d20740c9337a9280bfb76c10def6c48729a10398bc377`.

Current-main parser blobs used on the original resource:
- `tools/inspect_map_pack.py`: `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598` are `15,15`; the post-span control location is `0x91F`.
- Control byte at `0x91F` is `0x03`: low two bits select mode3; unsigned prefix count is3.
- This is the terminating native mode3/control3 form: one three-entry prefix group advances the native counter to its terminating value3. It is not the mode3/control7-or11 counter-stall case.
- Prefix payload begins at `0x920`. The three prefix records advance by length+1:

| Entry | Group | Section offset | Length | Next offset |
|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | 0 | `0x0921` |
| 1 | 0 | `0x0921` | 6 | `0x0928` |
| 2 | 0 | `0x0928` | 12 | `0x0935` |

- The signed-BE16 cursor table begins at section offset `0x0C95`; its first value is `+290`, producing initial cursor `0x0DB9`.
- All 256 chained signed-BE16 reads finish at section offset `0x14A3`, which is the event-count byte offset. Event count:6.
- All six fixed descriptors and nested command vectors consume through exclusive section end `0x17DC`; trailing bytes:0.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x1699`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x14A4` | `0x2B3D` | 6 | `00 00 00` | `dc0f28c432efde337d735234160234c48fa6e58af992b10b1d57695737eaec5e` |
| 1 | 1 | `0x14ED` | `0x2B86` | 37 | `00 00 00` | `25f5560573fb007452c623fbec2c4515b2841f94f3dbb59fee66cfae8e29db4d` |
| 2 | 4 | `0x15D6` | `0x2C6F` | 20 | `03 01 03` | `cc721cd6f788de7e071fe255f6a9a088068f66bf833c46ff9607deeb6611852e` |
| 3 | 4 | `0x1659` | `0x2CF2` | 20 | `04 02 00` | `ac5664d5a8364b0e9e9ab9ee6aa61c37934a888574965162f43075eb6c1a5ba9` |
| 4 | 4 | `0x16E9` | `0x2D82` | 4 | `04 00 00` | `11f1d47b145ba9455e99ccdce4a3d0050f89a31e08dd9ba77aabf803d493a3a1` |
| 5 | 4 | `0x171D` | `0x2DB6` | 23 | `05 04 00` | `e5c307b2f6ae22daabf2c449f51b9e1299dcd61c81d8c010facf35409eb6f847` |

Numeric event-type inventory: type0 event0; type1 event1; type4 events2–5. The raw +18..+20 values are retained as search leads only; no native caller or selector semantics are inferred from this structural directory.

## Evidence boundary

**Confirmed**
- Original archive/map.dat identities, 13-section pack header, section2 bounds/size/hash, 15×15 extents.
- Native mode3/control3 one-group prefix path with three exact entries, full 256-read cursor chain, event-count offset/value, six descriptor offsets/types/counts/raw +18..+20 values and command hashes.
- All nested command vectors parse to section end exactly, with no trailing bytes.

**Open**
- Native Story transition and the exact runtime path by which section2 is selected (the section index is known in the packed resource; this note does not claim a live stage transition).
- Type0/type1 startup reservation and deferred RunStartScript release path for this section.
- Native caller routes/selector readers for type4 events2–5.
- All six command bodies, runtime gates, state mutations, EventText keys and authored/player-facing meaning.

## Next bounded native action

Verify section2's Story selection/transition path and prove EventDataInit scheduling for event0/type0 and event1/type1 in paired ARMv6/ARMv7. Then match type4 events2–5 against actual EventCheck callsites and selector readers, recording exact PCs, arguments and caller gates. Do not assign routes from event index or raw +18..+20 bytes; in particular, event2's `03 01 03` remains unproven until a selector3 native caller is matched. Decode command bodies only after caller/scheduling proof.
