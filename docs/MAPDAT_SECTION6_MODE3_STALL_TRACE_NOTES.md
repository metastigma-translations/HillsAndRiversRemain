# map.dat section 6 — native mode-3 prefix-loop stall checkpoint

Date: 2026-12-19

## Source and section identity

Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.

Original `map.dat`: 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; indexed header bytes `00 01 00 0D 00 00 00 3C` decode as version1, 13 sections, header size0x3C.

Section6 is zero-based section index5 / one-based section number6. File bounds `[0x8395,0xA832)`, size `0x249D` (9,373 bytes), SHA-256 `331ce123ab9574278836bfb67d41aa215011242beb27db0d96358c8479a08ae1`; extent factors at section offsets `0x597/0x598` are 21,21.

Current-main parser blobs: `tools/inspect_map_pack.py` 82ce90cce04eb35cfb128000328bb63e82e8e2ab; `tools/inspect_map_event_directory.py` a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d; `tools/inspect_map_events.py` 5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab.

## Confirmed post-span control and mode

- `dataEnd = 0x59B + 4 × 21 × 21 = 0x0C7F`.
- Raw control byte at section offset `0x0C7F` is `0x07`.
- Low two bits select native prefix mode3; full unsigned value7 is the loop-counter bound.
- Prefix cursor begins at section offset `0x0C80`.
- Mode3 consumes three length-prefixed entries per iteration, each cursor step being `cursor += 1 + length`.

## Paired native counter/cursor behavior

The paired ARMv6/ARMv7 trace in `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md` establishes separate loop state:
- progress counter: stack `sp+0x08`;
- full unsigned bound: `sp+0xF8`;
- mode selector: `sp+0x44`;
- byte cursor: `sp+0x30`.

Loop comparison: ARMv7 `0x6D0AC–0x6D0B8`, ARMv6 `0x6E870–0x6E87C`. It continues while progress counter < bound. Mode3's second-entry path resets the progress counter to literal2 (V7 `0x6D358/0x6D364`, V6 `0x6EB40/0x6EB4C`); the third-entry path increments it to3 (V7 `0x6D394–0x6D39C`, V6 `0x6EB78–0x6EB80`) and branches back (V7 `0x6D3A0`, V6 `0x6EB84`).

For the first group the counter goes 0→1→2→3. For every completed subsequent group it goes 3→4→2→3. Therefore, for bound7, every completed group leaves the comparison value at3 and the loop condition `3 < 7` remains true. The counter stalls at3; the byte cursor does not stall.

## Bounded replay over the actual section6 bytes

The first raw groups confirm the native length-byte cursor calculation:

| Iteration | Entry1 offset/length→next | Entry2 | Entry3 | Cursor after group | Counter after group |
|---:|---|---|---|---:|---:|
| 1 | `0x0C80`,0→`0x0C81` | `0x0C81`,12→`0x0C8E` | `0x0C8E`,6→`0x0C95` | `0x0C95` | 3 |
| 2 | `0x0C95`,12→`0x0CA2` | `0x0CA2`,8→`0x0CAB` | `0x0CAB`,8→`0x0CB4` | `0x0CB4` | 3 |

A bounded replay against the original section bytes continues the same three-entry stepping until iteration200:
- after199 full groups the prefix cursor reaches `0x249D`, exactly the section string size;
- iteration200 entry1 requests `0x249D`, the string-end position, whose `std::string` const index denotes the terminating NUL/zero length; cursor advances to `0x249E`;
- iteration200 entry2 then requests `0x249E`, the first index strictly greater than section size;
- there were598 length-byte reads before that out-of-range request, with one additional request exactly at the string size.

This is a static byte/cursor calculation. It is not a claim about a deterministic runtime exception, return value, crash or live device observation at the out-of-range string access.

## Parser and event-directory boundary

The current `inspect_map_event_directory.py` explicitly rejects mode3 when raw control >3: its error describes the native counter reset-to-three and bound-unreachable condition. `inspect_map_events.py` calls that directory tracer first, so it also rejects section6 before parsing any event descriptors.

On the native path as established by the paired disassembly, the prefix loop has no valid exit for control0x07. Consequently the subsequent 256 chained signed-BE16 cursor reads, event-count byte and `Script::LoadMapEvent` are not reached by a valid in-bounds prefix parse. Do not synthesize a table start, event count, event types, descriptors or nested command bodies by using a bounded/forced cursor or by assuming the next data at a guessed offset is an event directory.

The wider paired trace covers map.dat sections6–9: sections6–8 have control0x07 (mode3/bound7), section9 has control0x0B (mode3/bound11). This section6 note records the first concrete section instance; details for sections7–9 and the terminating mode3/bound3 comparator are in `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.

**Confirmed:** section6 source identity/bounds/hash, mode3/control7, counter stall at3, continuing byte cursor, and first out-of-range request at relative index0x249E on iteration200 entry2.

**Open:** any alternative/recovery path in the full Story startup/load process; whether the malformed/incompatible prefix data is encountered on a live session; runtime outcome of the out-of-range `std::string` access; semantic ownership of prefix payloads. No event directory is confirmed for section6.

## Next bounded native action

Check whether any caller bypasses the common mode3 prefix loop for these Story sections or supplies an alternate section/control buffer. If no alternate path exists, keep sections6–9 classified as blocked before event-directory parsing and continue only with source-backed investigation of the native failure boundary; do not decode speculative events from bytes after the stalled prefix.
