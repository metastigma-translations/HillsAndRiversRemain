# Story mode-3 prefix payloads — consumer boundary and opaque records

Date: 2026-12-15

## Source identity

- Original project ZIP SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- map.dat SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- Paired disassemblies: `docs/rev_game/v6_mapload.txt` and `v7_mapload.txt` in the extracted research set; addresses below were checked against both slices.

## 1. Confirmed consumer boundary

The mode-3 prefix loop in `MapData::LoadMapData(bool)` treats each of its three records strictly as a length-prefixed span:

1. It indexes the section string at the current cursor.
2. It loads exactly the one-byte length prefix.
3. It advances the cursor by `1 + length`.
4. It does not copy, decode, compare, or pass any byte from the payload body to a record-specific consumer.

For the third mode-3 branch, the architecture-paired code is:

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| First entry: string index call | 0x6EAE8 | 0x6D304 |
| First entry: length byte load | 0x6EAF0 | 0x6D310 |
| First entry: cursor + 1 + length | 0x6EAFC–0x6EB04 | 0x6D31C–0x6D324 |
| First entry: cursor store | 0x6EB0C | 0x6D328 |
| Second entry: string index call | 0x6EB2C | 0x6D348 |
| Second entry: length byte load | 0x6EB38 | 0x6D354 |
| Second entry: cursor + 1 + length | 0x6EB40–0x6EB48 | 0x6D358–0x6D360 |
| Second entry: cursor store | 0x6EB4C | 0x6D368 |
| Third entry: string index call | 0x6EB5C | 0x6D378 |
| Third entry: length byte load | 0x6EB68 | 0x6D384 |
| Third entry: cursor + 1 + length | 0x6EB70–0x6EB78 | 0x6D388–0x6D390 |
| Third entry: cursor store | 0x6EB7C | 0x6D398 |
| Return to progress comparison | 0x6EB84 → 0x6E870 | 0x6D3A0 → 0x6D0AC |

The exact arithmetic is therefore cursor := cursor + 1 + u8(cursor). The payload body is skipped as an opaque byte span. This is stronger than merely observing that the loop counter stalls: the current function contains no semantic read of these payload bytes.

## 2. What consumes the buffer after a valid prefix exit

When the prefix counter does reach its bound (the control-0x03 baseline in section 2), the same local section string is subsequently used for the map-cell and event stages:

- The post-prefix cursor is the starting position for the chained 256 signed-BE16 map-cell reads via `FileManager::GetBuffTo2Byte`.
- After those reads, `MapData::LoadMapData` calls `Script::LoadMapEvent(std::string const&, int)` with the current post-grid cursor, not with any of the three prefix-record payload starts.

| Operation | ARMv6 | ARMv7 |
|---|---:|---:|
| First post-prefix BE16 read | 0x6E898 | 0x6D0D4 |
| Script::LoadMapEvent call | 0x6E8B4 | 0x6D0F0 |
| Cursor argument loaded for call | 0x6E8A8 | 0x6D0E4 |

The Script call is downstream of the prefix and map-cell spans. No evidence in this call path identifies it as a consumer of the earlier length-prefixed payload bodies. The payload schema/semantic owner is therefore still unknown; do not label these records as event scripts, map names, or any particular resource type.

For sections 6–9, the counter never reaches 7/11 in a valid in-bounds parse, so this post-prefix map-cell/event stage is not reached through a normal bounded parse. The cursor continues through the opaque records and eventually requests an index beyond the section string, as documented in `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.

## 3. Section 9, group 150, entry 2 — raw record

In map.dat section 9 (section-relative offsets), group 150 begins at 0x2712:

| Entry | Length-byte offset | Length | Payload range | Payload bytes |
|---:|---:|---:|---:|---|
| 1 | 0x2712 | 0x10 | 0x2713–0x2722 | `A9 00 12 01 02 1C 01 0F 00 06 11 1F 01 23 01 06` |
| 2 | 0x2723 | 0x1C | 0x2724–0x273F | `01 0F 00 06 12 A9 00 14 01 07 1C 01 0F 18 06 FF 08 06 08 00 01 1C 01 0A 29 00 12 0B` |
| 3 | 0x2740 | 0x00 | empty | empty |

The two previously identified pack differences, section-relative offsets 0x2734 and 0x2735, are payload indices 0x10 and 0x11 within entry 2. map.dat stores `08 06`; trial_map.dat/tgs2009_map.dat store `19 13`. The length byte at 0x2723 remains `0x1C`, and the three-record cursor trace is unchanged.

This is a raw-byte description only. The two bytes and the rest of the payload remain semantically opaque.

## 4. Result and next evidence boundary

Confirmed:
- The mode-3 prefix reader consumes only the one-byte length fields and uses them to skip each body.
- Each completed mode-3 group consists of three length-prefixed spans.
- The next known structured consumer starts after the prefix and 256 map-cell values.
- Section 9 group 150 entry 2 is a 28-byte opaque payload; its two cross-pack differences do not alter framing.

Not confirmed:
- A producer function for these records.
- A semantic schema or type name for any of the three record positions.
- Any consumer elsewhere in the binary that reads these exact payload bodies.

Next bounded step: search all remaining references to the section-buffer string and its file-reader outputs, then compare the same three-record framing in other modes/sections that reach a valid downstream parse. Do not assign semantics from byte patterns alone.
