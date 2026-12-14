# Startup BX tail transfer: _exit import resolution

Date: 2026-12-14

## Source identity

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Universal Mach-O SHA-256: fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de.
- Evidence is from both original 32-bit ARM slices, their __TEXT,__text disassembly, __DATA,__nl_symbol_ptr section records and LC_DYSYMTAB indirect-symbol tables.

## ARMv6 startup tail

| Step | Address | Evidence |
|---|---:|---|
| Load PC-relative section displacement | 0x292C | ldr r12, [pc, #0xC] |
| Add architectural PC | 0x2930 | add r12, pc, r12; PC = 0x2938 |
| Dereference non-lazy pointer slot | 0x2934 | ldr r12, [r12] |
| Tail transfer | 0x2938 | bx r12 |
| Literal containing displacement | 0x2940 | 0x000FE7C4 |
| Calculated slot address | 0x1010FC | 0x2938 + 0x000FE7C4 |

## ARMv7 startup tail

| Step | Address | Evidence |
|---|---:|---|
| Load PC-relative section displacement | 0x20C4 | ldr r12, [pc, #0xC] |
| Add architectural PC | 0x20C8 | add r12, pc, r12; PC = 0x20D0 |
| Dereference non-lazy pointer slot | 0x20CC | ldr r12, [r12] |
| Tail transfer | 0x20D0 | bx r12 |
| Literal containing displacement | 0x20D8 | 0x000FCF2C |
| Calculated slot address | 0xFF0FC | 0x20D0 + 0x000FCF2C |

## __nl_symbol_ptr / LC_DYSYMTAB cross-check

The slot addresses resolve to the same section-relative entry in both slices:

| Field | ARMv6 | ARMv7 |
|---|---:|---:|
| Section | __DATA,__nl_symbol_ptr | __DATA,__nl_symbol_ptr |
| Section start | 0x10101C | 0xFF01C |
| Section size | 0x138 | 0x138 |
| reserved1 (indirect-symbol-table base) | 202 | 202 |
| Slot address | 0x1010FC | 0xFF0FC |
| Slot index within section | 56 | 56 |
| Indirect-symbol index | 258 | 258 |
| nlist symbol index | 25241 | 25241 |
| Symbol name | _exit | _exit |
| On-disk slot contents | 0x00000000 | 0x00000000 |

The section's S_NON_LAZY_SYMBOL_POINTERS indirect-symbol entries map slot 56 through reserved1 + 56 = index 258 to nlist symbol 25241, whose name is exactly _exit in both slices. The on-disk pointer word is zero in both architecture images; it is not treated as an already-resolved runtime function address. The symbol identity is established by the indirect-symbol metadata.

## Result and boundary

- The final unowned non-LR BX in Mach-O startup is an indirect tail transfer through the imported _exit non-lazy symbol pointer in both ARM slices.
- This is distinct from the immediately preceding startup BLX call, which resolves through a different non-lazy symbol slot to _main.
- The raw slot contents remain zero in the original file. This note identifies the import target recorded by Mach-O metadata; it does not claim a runtime-bound pointer value or observe process termination.
- After this finding, the only non-LR BX category whose concrete destination remains dependent on runtime receiver class is the set of 23 object-vtable slot dispatches. The other nine non-LR BX groups (four Boost _mfi, five Boost.Function manager) and the startup import symbol are now classified.

Static binary and loader-metadata evidence only; no runtime behavior or termination sequence is claimed.
