# YAS texture-record whole-image consumer census — ARMv6 / ARMv7

Date: 2026-12-13

## Source identity and scope

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Original universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- Both complete ARMv7 and ARMv6 `__TEXT,__text` disassemblies were scanned independently.
- Scope: determine whether the candidate 32-byte texture-record offsets `+0x08`, `+0x0A`, `+0x18`, `+0x1A`, and `+0x1C..+0x1E` are read anywhere outside the already mapped `yas::Animation::draw()` and `yas::Animation::loadTexture()` methods.
- A candidate immediate offset was treated as a record-field read only after establishing a pointer path from the owning `yas::Animation` object's texture-record table pointer at `Animation+0x58`. Unrelated uses of the same immediate offsets in other object layouts were not attributed to YAS records.

## Texture-table pointer lifecycle and direct xrefs

The `Animation+0x58` member is the owner pointer to the 32-byte texture-record table. All direct owner-field accesses in the paired YAS member implementations are:

| Operation | ARMv7 VA | ARMv6 VA | Result / purpose |
|---|---:|---:|---|
| constructor initialization | `0x78DD8` | `0x7A638` | writes null to `Animation+0x58` |
| `open()` reset | `0x788C8` | `0x7A120` | writes null before loading a new resource |
| `close()` pointer load | `0x78650` | `0x79EB0` | obtains owned table allocation for release |
| `close()` free call | `0x7866C` | `0x79ED0` | `SysMemory_Free(table)`; no record field dereference |
| `close()` clear | `0x78670` | `0x79ED4` | resets `Animation+0x58` to null |
| `loadTexture()` table install | `0x78FCC` | `0x7A824` | stores the newly allocated table buffer |
| `loadTexture()` table-pointer load | `0x79008` | `0x7A860` | reads the table base for indexed name-slot resolution |
| `draw()` table-pointer load | `0x793A0` | `0x7ABF4` | reads the table base used to form texture-record addresses |

The full-text owner-field scan found no additional YAS `Animation+0x58` access outside these constructor/open/close/loadTexture/draw sites. Other instructions in the image that use an immediate displacement of `0x58` belong to unrelated object layouts and do not have provenance to this YAS table.

## Record-table creation is a raw copy, not a field consumer

`Animation::open()` resets the table pointer; `Animation::loadTexture()` allocates the texture-record table and copies its raw 32-byte records from the resource into that allocation:

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| allocate texture-record table | `0x78FBC` | `0x7A814` |
| store allocation at `Animation+0x58` | `0x78FCC` | `0x7A824` |
| copy resource bytes into allocated record table | `0x78FD4` | `0x7A82C` |

The copy preserves the complete 32-byte records. It does not inspect the candidate halfwords/bytes as fields.

The `Animation` copy constructor was also inspected (ARMv7 entry `0x81790`, ARMv6 entry `0x83050`). It copies `AnimationWork`, the texture shared-pointer map at `+0x68`, `TextureInfo` map at `+0x84`, and the other owned vectors/callbacks. It does not load or copy the raw texture-record table pointer at `Animation+0x58`; it is not an additional record consumer.

## Proven record-pointer paths

### `yas::Animation::loadTexture(ipl::Texture*)`

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| method entry | `0x78EB8` | `0x7A710` |
| load `Animation+0x58` | `0x79008` | `0x7A860` |
| indexed record read (`record[index * 32] + 0x00`) | `0x79058` | `0x7A8B0` |

The indexed instruction is `ldr r0, [r2, r3, lsl #5]` in ARMv7 and the same effective addressing in ARMv6. It reads only the leading u32 name-slot index at record offset `+0x00`. The other `+0x08` reads in this method are from the independent frame-record stream (frame duration/count and the list of texture-record indices); they are not texture-record offset `+0x08`.

### `yas::Animation::draw() const`

| Operation | ARMv7 VA | ARMv6 VA |
|---|---:|---:|
| method entry | `0x7932C` | `0x7AB80` |
| load `Animation+0x58` | `0x793A0` | `0x7ABF4` |
| read texture-record index from current frame's index list | `0x793A4` | `0x7ABF8` |
| multiply index by 32 | `0x793AC` | `0x7AC00` |
| form record pointer | `0x793B0` | `0x7AC04` |
| read record u32 at `+0x00` for texture lookup | `0x793B8` | `0x7AC0C` |

After the pointer is formed, every load through the record pointer (`r4`) in the complete draw method was enumerated. The complete set of record offsets read is:

| Texture-record offset | ARMv7 load VAs | ARMv6 load VAs |
|---:|---|---|
| `+0x00` | `0x793B8` | `0x7AC0C` |
| `+0x04` | `0x79520`, `0x795F4`, `0x796E0`, `0x79774` | `0x7AD64`, `0x7AE34`, `0x7AF1C`, `0x7AFB0` |
| `+0x06` | `0x7950C`, `0x795DC`, `0x796C8`, `0x7975C` | `0x7AD60`, `0x7AE30`, `0x7AF18`, `0x7AFAC` |
| `+0x0C` | `0x79518`, `0x795EC`, `0x796D8`, `0x7976C` | `0x7AD68`, `0x7AE38`, `0x7AF20`, `0x7AFB4` |
| `+0x0E` | `0x7951C`, `0x795F0`, `0x796DC`, `0x79770` | `0x7AD6C`, `0x7AE3C`, `0x7AF24`, `0x7AFB8` |
| `+0x10` | `0x79474` | `0x7ACC4` |
| `+0x12` | `0x79480` | `0x7ACBC` |
| `+0x14` | `0x79464` | `0x7ACB8` |
| `+0x16` | `0x79468` | `0x7ACC0` |
| `+0x1F` | `0x793F4` | `0x7AC48` |

No load through the proven record pointer reads `+0x08`, `+0x0A`, `+0x18`, `+0x1A`, or any byte in `+0x1C..+0x1E`.

## Whole-image negative result and evidence boundary

**Confirmed negative result:** in the supplied executable, the only consumers of the YAS texture-record table with established pointer provenance are `Animation::loadTexture()` and `Animation::draw()`. `loadTexture()` reads only `+0x00`; `draw()` reads only the offsets enumerated above. `Animation::close()` only frees the table allocation. `Animation::open()` copies its bytes without interpreting the candidate fields. The copy constructor does not copy/read the raw table pointer.

Therefore `+0x08`, `+0x0A`, `+0x18`, `+0x1A`, and `+0x1C..+0x1E` remain opaque in this binary. Their observed value distributions are not evidence of semantic meaning. The conclusion is specific to the supplied ARMv6/ARMv7 executable and this record-table pointer provenance; it does not rule out code outside the supplied executable or an unrelated future format implementation.