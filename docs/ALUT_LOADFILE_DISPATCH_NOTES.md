# ALUT _loadFile indirect codec dispatch — paired ARMv6 / ARMv7

## Finding

The two remaining indirect calls attributed to ALUT are not unresolved generic callbacks. Both are calls through locally stored codec function pointers selected by the file-container parser and read from the Mach-O __DATA,__nl_symbol_ptr section.

| Site | ARMv6 | ARMv7 | Register | Owner |
|---|---:|---:|---|---|
| WAVE data codec | 0x0000BA80 | 0x0000B184 | BLX r5 | _loadFile |
| AU data codec | 0x0000BCAC | 0x0000B3B0 | BLX r4 | _loadFile |

The paired _loadFile entries begin at ARMv6 0x0000B794 and ARMv7 0x0000AE98. Both implementations have the same parser and pointer-selection branch shape.

## 1. Codec pointer table in the original Mach-O

The five codec pointers are contiguous entries in __DATA,__nl_symbol_ptr. The pointers themselves contain direct addresses of the corresponding N_FUN functions.

| Codec | ARMv6 pointer slot → function | ARMv7 pointer slot → function |
|---|---|---|
| __alutCodecULaw | 0x001010C4 → 0x0000AD40 | 0x000FF0C4 → 0x0000A464 |
| __alutCodecPCM16 | 0x001010C8 → 0x0000AE08 | 0x000FF0C8 → 0x0000A52C |
| __alutCodecALaw | 0x001010CC → 0x0000ABC0 | 0x000FF0CC → 0x0000A2E4 |
| __alutCodecPCM8s | 0x001010D0 → 0x0000AF58 | 0x000FF0D0 → 0x0000A67C |
| __alutCodecLinear | 0x001010D4 → 0x0000B0B4 | 0x000FF0D4 → 0x0000A7D8 |

The v6 section begins at 0x0010101C and the v7 section at 0x000FF01C. The table entries were read from the original Mach-O file contents, not inferred from the literal names of adjacent functions. The branch-local PC-relative literal sequence computes these exact slots before loading the target register.

## 2. Filename gate and raw-data bypass

At ARMv6 0xB7A8–0xB840 and ARMv7 0xAEAC–0xAF44, _loadFile obtains the input filename and compares its final three characters case-insensitively with “wav” using _safeToLower.

If the suffix is not WAV, the loader reads the remaining stream bytes and calls __alutCodecLinear directly:
- ARMv6 read/call: 0xB854 / 0xB87C
- ARMv7 read/call: 0xAF5C / 0xAF80

This raw-file branch is a direct BL, not one of the two BLX sites in the indirect-call census.

For the WAV suffix, the parser reads the first four-byte signature. RIFF enters the WAVE parser. A non-RIFF signature takes the AU path, where the parser explicitly compares the original word against the .snd magic before accepting that header layout.

## 3. WAVE path — first BLX site

### Header fields and parser gates

The WAVE path reads:
- RIFF size at local stack +0x08;
- WAVE form tag at +0x0C;
- WAVE format tag (wFormatTag) at +0x34;
- channel count at +0x32;
- sample rate at +0x10;
- average-byte-rate at +0x14;
- block alignment at +0x30;
- bits per sample at +0x04.

All reads of the WAVE format fields are paired across ARMv6/ARMv7. The code skips any remaining format-chunk extension bytes after the 16-byte base format structure. It then scans subsequent RIFF chunks, skips non-data chunks and their odd-byte padding, and waits for the “data” chunk.

Only WAVE format tags 1 (integer PCM) and 7 (μ-law) set the codec register for the eventual first BLX. Other tags go to the existing unsupported-format error path (ALUT error value 528); no additional codec is inferred.

### Function-pointer selection

For format tag 1:
- If bitsPerSample equals 8, r5 is loaded from the Linear slot.
- Otherwise _endianess() is called. In this supplied executable, the helper is exactly “mov r0,#0; bx lr” in both slices (ARMv6 0xB728, ARMv7 0xAE2C). Therefore the zero branch selects Linear.
- The nonzero _endianess branch would load the PCM16 slot, but it is unreachable in this binary because _endianess always returns zero.

For format tag 7:
- r5 is loaded from the ULAW slot.
- The halfword bitsPerSample local is doubled before the eventual call, making the codec output-depth argument 16 for an 8-bit μ-law stream.

Paired selection sites:
| Meaning | ARMv6 | ARMv7 | Target slot |
|---|---:|---:|---|
| PCM endian-dependent branch | 0xB9F4–0xBA04 | 0xB0F8–0xB108 | PCM16 0x1010C8 / 0xFF0C8 on nonzero; Linear 0x1010D4 / 0xFF0D4 on zero |
| μ-law format-tag 7 | 0xBA14–0xBA24 | 0xB118–0xB128 | ULAW 0x1010C4 / 0xFF0C4 |

### First indirect call and argument contract

The parser calls InputStreamRead with the data-chunk length. That helper allocates exactly the requested byte count, fills it using _streamRead, returns the buffer pointer, and frees/returns null on read failure.

The indirect codec call is:
- ARMv6 0xBA80: BLX r5
- ARMv7 0xB184: BLX r5

The call arguments are:
| Argument | Source at call | Meaning established by the read/consumer path |
|---|---|---|
| r0 | return from __alutInputStreamRead | allocated sample-data buffer |
| r1 | [sp +0x08] | data-chunk byte length |
| r2 | halfword [sp +0x32] | channel count |
| r3 | halfword [sp +0x04] | output bits per sample; doubled for WAVE μ-law |
| stack[sp] | float conversion of [sp +0x10] | sample rate |

For the sample-rate conversion, ARMv7 uses VMOV plus VCVT.F32.U32 before the VSTR. ARMv6 contains the same VFP instruction words in the disassembly as raw .long values at 0xBA74–0xBA7C. This is a float derived from the unsigned 32-bit sample-rate field, not the raw sample-rate integer passed as a fifth register argument.

## 4. AU path — second BLX site

### Header structure and fields

For a non-RIFF file, the parser compares the initial four-byte signature against .snd. Once that gate succeeds, it reads the remaining big-endian 32-bit header words into stack locals:

| Local | AU field | Use |
|---:|---|---|
| +0x14 | data offset | bytes from file start to sample data |
| +0x10 | data size | sample byte count; -1 means derive from stream remaining length |
| +0x0C | encoding | selects codec branch |
| +0x08 | sample rate | converted to float for buffer metadata |
| +0x04 | channel count | forwarded to codec |

The parser requires a positive data size, a data offset greater than 23, a positive sample rate and a positive channel count. It skips dataOffset - 24 bytes after the fixed six-word AU header. For data size -1, it calculates remaining stream length minus the data offset instead of using a fixed byte count.

### Encoding switch and pointer selection

The switch uses encoding - 1 as an index, accepting indices 0 through 26. The concrete supported branches are:

| AU encoding | ARMv6 selection | ARMv7 selection | Codec slot | Output bit depth argument |
|---:|---|---|---|---:|
| 1 — μ-law | 0xBC28–0xBC2C | 0xB32C–0xB330 | ULAW 0x1010C4 / 0xFF0C4 | 16 |
| 2 — signed linear PCM 8-bit | 0xBC34–0xBC3C | 0xB338–0xB340 | PCM8s 0x1010D0 / 0xFF0D0 | 8 |
| 3 — linear PCM 16-bit | 0xBC44–0xBC60 | 0xB348–0xB364 | Linear on _endianess()==1; PCM16 otherwise | 16 |
| 27 — A-law | 0xBC24→0xBC70–0xBC74 | 0xB328→0xB374–0xB378 | ALaw 0x1010CC / 0xFF0CC | 16 |

The endian helper returns zero in both architecture slices. Therefore AU encoding 3 selects PCM16 in the supplied executable; the Linear branch exists in the instructions but is unreachable with this helper implementation. AU encodings 4–26 go to the unsupported-format error path (error value 528). The table's final in-range case, encoding 27, is the A-law selection, not the PCM16 selection.

### Second indirect call and argument contract

The loader reads exactly the selected AU data size into a newly allocated buffer, then calls:
- ARMv6 0xBCAC: BLX r4
- ARMv7 0xB3B0: BLX r4

| Argument | Source at call | Meaning |
|---|---|---|
| r0 | return from __alutInputStreamRead | allocated sample-data buffer |
| r1 | r6 | selected AU data byte count |
| r2 | [sp +0x04] | channel count |
| r3 | r5 | output bits per sample (8 or 16) |
| stack[sp] | float conversion of [sp +0x08] | sample rate |

The AU sample-rate path uses VCVT.F32.S32 because the field is read with the signed big-endian integer helper. The positive-value gate executes before the conversion.

## 5. Codec bodies and the shared buffer-data contract

The four codec transformations selected by these paths are independently visible in their function bodies:

- Linear forwards the input buffer and byte count unchanged to __alutBufferDataConstruct.
- PCM16 swaps bytes in each 16-bit sample before constructing the output object. It doubles the input byte count for the allocated output buffer.
- PCM8s subtracts 128 from each byte in place, converting the signed 8-bit source values to the unsigned byte range expected by the later AL format path.
- ULAW and ALaw decode each 8-bit companded sample into a 16-bit sample buffer, then forward that buffer to __alutBufferDataConstruct.

__alutBufferDataConstruct allocates a 20-byte structure. Its writes are confirmed by the constructor and later consumers:

| Structure offset | Value | Independent consumer |
|---:|---|---|
| +0x00 | data buffer pointer | __alutBufferDataDestroy frees it |
| +0x04 | data byte length | passed to AL buffer data |
| +0x08 | channel count | __alutGetFormat / __alutFormatConstruct |
| +0x0C | output bits per sample | __alutGetFormat / __alutFormatConstruct |
| +0x10 | sample-rate float | __alutPassBufferData converts it to integer AL frequency |

This closes the five-argument codec ABI at both indirect sites; it does not rely on guessing argument types from a C++ declaration.

## 6. Paired-address summary and remaining indirect sites

The two ALUT BLX instruction sites per architecture now have a complete producer → pointer slot → codec target set → argument contract:

| Site | ARMv6 | ARMv7 | Proven source |
|---|---:|---:|---|
| WAVE | 0xBA80 | 0xB184 | WAVE format-tag / bit-depth branches |
| AU | 0xBCAC | 0xB3B0 | AU encoding switch |

The original Mach-O source SHA-256 is fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de; the paired STABS function catalogue SHA-256 is f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a.

After adding these two sites to the previous 61-site contextual classification, 63 of the 65 BLX-register sites per slice have a traced dispatch role. Two remain outside the completed analyses:
- boost::_mfi::cmf0<bool, yas::Animation> — ARMv6 0xDEF50, ARMv7 0xDD1AC;
- one unattributed startup/dyld helper — ARMv6 0x2928, ARMv7 0x20C0.

The animation callback still needs its member-pointer producer and bound target traced. The unattributed site must remain separate until it is assigned to an owning symbol or dyld helper path.


## Final census update

The two ALUT codec-dispatch sites described above were part of the former 63/65 intermediate checkpoint. Both remaining sites are now also resolved in FUNCTION_INDIRECT_FINAL_REMAINDER_NOTES.md: the SplashAnimationList cmf0 predicate calls yas::Animation::isPlayEnd() const, and the startup BLX is start → _main, not a dyld helper. The complete BLX-register census is now 65/65 per architecture, with no unresolved BLX-register sites. The ALUT-specific branch, slot and argument analysis in this file remains unchanged.
