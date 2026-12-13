# Save.strings key 4 — Items acquired count macro (source checkpoint)

Date: 2026-12-13

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Resource: `Payload/国破れて山河.app/English.lproj/Save.strings`.
- File size: 201 bytes.
- Save.strings SHA-256: `6d4eb0704a8906811f8aba0312488664c63045aba8cc2ccb4fabe09a45d920a2`.
- Format: binary property list; five string entries.

## First independently confirmed fact

The exact resource entry is:

| Key | Exact value | Token bytes |
|---:|---|---|
| `4` | `Items acquired: [num]` | `[num]` = five ASCII bytes |

The other four source entries are:

| Key | Exact value |
|---:|---|
| `0` | `Save data so far?` |
| `1` | `Overwrite this saved data?` |
| `2` | `Continue without saving?` |
| `3` | `Proceed to the next stage?` |

This checkpoint records the original resource bytes and exact decoded value only. It does **not** yet assign a native caller, count argument, replacement function, or output sink to key 4.

## Next bounded native question

In ARMv6 and ARMv7, find the actual lookup for key `4` from the `Save` localization table; then trace the source of the integer passed to the `[num]` replacement and the final text/texture consumer. Keep this distinct from the already-documented `suspendSave/suspendLoad` serialization of STATE_DATA and Script vectors: those are persistence payload paths, not evidence that the `Save.strings` confirmation/count text is consumed.
