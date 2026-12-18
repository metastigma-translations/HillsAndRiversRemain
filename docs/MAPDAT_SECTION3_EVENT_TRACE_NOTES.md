# map.dat section 3 — Story stage2 structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Bundled `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, 0x3C header.

Story section indices are zero-based in `Game+0xA7E0`; the DAT section count is one-based. Story stage2 therefore selects zero-based section index2, i.e. section3.

Section3 file bounds: `[0x2E75,0x4438)`, size `0x15C3` (5,571 bytes). Section SHA-256: `82a4b59bac23cade9dff269a75a8fed1260c5435b0c3b394d2641c0faac72eaa`.

Current-main parser implementations were inspected and mirrored against the original resource:
- `tools/inspect_map_pack.py`: blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`;
- `tools/inspect_map_event_directory.py`: blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`;
- `tools/inspect_map_events.py`: blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598`: `15,15`.
- Native post-span control location: `0x59B + 4 × (15 × 15) = 0x91F`.
- Control byte at `0x91F`: `0x04` (signed +4). Low two bits select mode0; unsigned prefix byte count is4.
- Prefix payload begins at `0x920`. Mode0 groups entries in fours; this section has one group of four entries. Each prefix record advances the cursor by `length+1`.
- Chained signed-BE16 table begins at section offset `0x944`; first signed delta is `+358`, giving the first next cursor `0x0AAC`.
- All 256 chained signed-BE16 reads complete. The last cursor and event-count byte offset are both `0x129B`; event count is6.
- First event descriptor begins at `0x129C`; six descriptors and their nested strings consume through exclusive section end `0x15C3`; trailing bytes:0.

### Prefix entry offsets

| Entry | Group | Section offset | File offset | Length | Next section offset |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0920` | `0x3795` | 0 | `0x0921` |
| 1 | 0 | `0x0921` | `0x3796` | 12 | `0x092E` |
| 2 | 0 | `0x092E` | `0x37A3` | 6 | `0x0935` |
| 3 | 0 | `0x0935` | `0x37AA` | 14 | `0x0944` |

Cursor table start file offset: `0x37B9`. Event-count byte file offset: `0x4110`.

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x2E75`. Native command hashes cover concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Nested commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x129C` | `0x4111` | 6 | `00 00 00` | `9f3678c8c587680b791d4305d3f8d31860089736a8589364cf3d0859e1c99e2e` |
| 1 | 1 | `0x12E5` | `0x415A` | 26 | `00 00 00` | `fe6578d71718adb48f9d8ceabd352f140c7b78c70fdcd3db7435e09972c43082` |
| 2 | 4 | `0x1394` | `0x4209` | 24 | `03 01 02` | `1a57a9f57a06d7229121435acd3c208a6450d68bb7ff272b3a9eab15edef1afe` |
| 3 | 4 | `0x142D` | `0x42A2` | 23 | `04 01 00` | `0a70809903a59302acaced1367749112153267f3acae78e3a7c0834560fc80b2` |
| 4 | 4 | `0x14D0` | `0x4345` | 4 | `04 00 00` | `73511b47a16d0e644b727ba698a0b2c92f00e590e0dd82373a94bf38a5d5ceeb` |
| 5 | 4 | `0x1504` | `0x4379` | 23 | `05 04 00` | `eae561e482cb2081bca924e7f6206f1648cbd090e8e3a136bc922fe67149860f` |

Numeric type inventory: event0/type0, event1/type1, and type4 events2–5. Raw +18..+20 values are retained as search leads only; no selector/caller claims are made here.

## Evidence boundary

**Confirmed**
- Original archive and map.dat identities, version1/13-section pack, section3 bounds/size/hash, 15×15 extents.
- Native post-span control/mode, prefix group width/count and all four prefix entries.
- Complete 256-read signed-BE16 cursor chain, event-count offset/value, all six descriptor offsets/types/counts/raw +18..+20 bytes, native command hashes and exact consumption to section end with zero trailing bytes.

**Open**
- Direct paired-architecture proof that the non-final Story transition advances from `Game+0xA7E0=1` to2 before `GameStart(false)` selects section3.
- EventDataInit immediate/deferred startup scheduling and the stage2 RunStartScript release path.
- Native caller routes and selector readers for type4 events2–5. Event2's `03 01 02` remains opaque until the matching selector branch and call arguments are independently identified.
- Command-level control flow, runtime predicates, state mutations, message/resource names and player-facing meaning for all six bodies.

## Next bounded native action

Trace the Story stage2 progression caller and startup pair first. Then match type4 events2–5 against paired ARMv6/ARMv7 EventCheck callers and selector-specific readers, preserving exact PCs, argument tuples and caller-side gates. Do not assign routes from event index or raw descriptor bytes alone. Decode nested bodies only after the caller/startup routes are proven.
