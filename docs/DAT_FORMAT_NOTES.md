# Indexed DAT container — initial recovered structure

Status: the outer offset-table structure is verified for map.dat, trial_map.dat, tgs2009_map.dat, and freemap.dat. The payload encoding within individual sections has not yet been decoded.

## Native binary evidence

The ARMv7 executable retains these helpers:

| Method | Address | Behavior |
|---|---:|---|
| FileManager::GetBuffTo2Byte(std::string const&, int) | 0x77cc8 | Reads a two-byte big-endian value |
| FileManager::GetBuffTo4Byte(std::string const&, int) | 0x77ce0 | Reads a four-byte big-endian value |
| FileManager::ReadBuffPackData(std::string const&, int, int) | 0x77d80 | Reads the packed resource index/boundary data |
| MapData::readPackData(int) const | 0x6beec | Selects and reads packed map-data resources |

GetBuffTo2Byte combines the first source byte as the high byte and the second as the low byte. GetBuffTo4Byte uses the same big-endian ordering for four bytes. ReadBuffPackData calls these helpers for its version and offset/boundary reads.

## Outer header

The indexed files begin with an 8-byte big-endian prefix:

| Offset | Width | Field |
|---|---:|---|
| 0x00 | u16 BE | version |
| 0x02 | u16 BE | section_count |
| 0x04 | u32 BE | header_size |

The offset table immediately follows at 0x08 and contains section_count unsigned 32-bit big-endian end offsets.

The header-size invariant is:

header_size = 8 + 4 * section_count

The first section begins immediately at header_size. Each table entry is the exclusive end offset of that section. The next section starts at the preceding end offset. The final table entry equals the complete file size.

For section i:

- start[0] = header_size
- start[i] = end[i - 1] for i > 0
- size[i] = end[i] - start[i]

The table stores end offsets, not section-start offsets.

## Confirmed files

| File | Size | Version | Sections | Header size | Final offset |
|---|---:|---:|---:|---:|---:|
| map.dat | 105,397 | 1 | 13 | 0x3C | 0x19BB5 |
| trial_map.dat | 99,671 | 1 | 12 | 0x38 | 0x18557 |
| tgs2009_map.dat | 106,114 | 1 | 13 | 0x3C | 0x19E82 |
| freemap.dat | 329,995 | 1 | 40 | 0xA8 | 0x5090B |

All four files pass:
- header size equals 8 + 4 * section_count;
- offsets are strictly increasing;
- no section boundary is before the header or beyond the file;
- the final end offset equals the file length exactly.

Several section lengths repeat across map.dat, trial_map.dat, and tgs2009_map.dat. This is a useful lead for comparing the section payload schemas, but does not yet prove that each section has the same semantic identity.

## Deliberately different file

stage.dat is 420 bytes and does not have this indexed-header signature. Do not feed it to this parser or treat its first bytes as a section count. It requires its own separate format investigation.

## Inspector

tools/inspect_map_pack.py is read-only. It decodes the big-endian header and end-offset table, derives section starts/lengths, and validates all file boundaries. It does not interpret or rewrite section payloads.

Run:

    python tools/inspect_map_pack.py path/to/map.dat
    python tools/inspect_map_pack.py path/to/map.dat --json
    python -m unittest discover -s tests -v

Five tests cover normal parsing and malformed header size, non-monotonic offsets, out-of-file offsets, and an incorrect final boundary.

## Next bounded task

Trace the remaining inner section decoding in FileManager::ReadBuffPackData and compare only the first section from map.dat and trial_map.dat. Establish its packed record schema before attempting to decode every section or build a map model.
