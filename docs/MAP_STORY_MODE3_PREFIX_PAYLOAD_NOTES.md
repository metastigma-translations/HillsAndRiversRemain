# Story mode-3 recovery — name prefix, cursor table, and map-scroll command

Date: 2026-12-15

> **Correction to the previous checkpoint:** the earlier interpretation of section 9 group 150 entry 2 as an opaque prefix payload was wrong. The native mode-3 loop had already lost alignment by that point. With the correct control-count prefix, offset 0x2723 is inside event 1's 91st nested command, not a prefix record. The earlier note is superseded by this one.

## Source identity

- Original archive SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`.
- Universal Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`.
- map.dat SHA-256: `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`.
- trial_map.dat SHA-256: `4a525f3b33e4b13f96411016e296b9fa6f31c619dfded0069dd3219c4c8be37c`.
- tgs2009_map.dat SHA-256: `aff37299e0fa4bf6711b60a5853d0853b6f659a3532f9315bc77a3cba09630ca`.

## 1. Mode-3 prefix is a CP932 name table

The unsigned control byte at `dataEnd = 0x59B + 4 × width × height` is the exact number of length-prefixed name entries. Each entry is one unsigned length byte followed by that many CP932-compatible bytes. The first entry is empty; the remaining entries decode as Japanese speaker/character names.

| map.dat section (1-based) | Control / entry count | Decoded entries in order | Cursor-table start |
|---:|---:|---|---:|
| 6 | 7 | empty; ユリウス士官; アラン; クロード将軍; ヴィオラ; ディーン; サンディア参謀 | 0xCC3 |
| 7 | 7 | empty; アラン; ディーン; クロード将軍; サンディア参謀; ヴィオラ; フロスト兵 | 0xCC1 |
| 8 | 7 | empty; ヴィオラ; フロスト兵; アラン; ダモン; サキ; 報告兵 | 0x13DB |
| 9 | 11 | empty; ディーン; ヴィオラ; フロスト部隊長; アラン; ？？？; ゼルギウス; ユリウス兵; フロスト兵; サキ; ダモン | 0x1409 |

The same name entries and cursor-table starts occur in the corresponding sections of map.dat, trial_map.dat and tgs2009_map.dat.

## 2. Counterfactual bounded parse validates the intended boundary

The native mode-3 branch remains defective: its progress variable is reset to 2 and then becomes 3 on every three-entry pass. It never reaches control 7 or 11, even though its byte cursor continues advancing. Thus the original executable does not reach the following table for these sections.

As a format-validation experiment, consuming exactly the control byte's number of prefix entries (7 or 11) produces the following deterministic layout in all three packs:

| Section | Prefix count | 256-delta table start | Event-count offset | Event count | Parsed end | Section size |
|---:|---:|---:|---:|---:|---:|---:|
| 6 | 7 | 0xCC3 | 0x1AE5 | 10 | 0x249D | 0x249D |
| 7 | 7 | 0xCC1 | 0x1E9F | 7 | 0x2620 | 0x2620 |
| 8 | 7 | 0x13DB | 0x209F | 9 | 0x2A3F | 0x2A3F |
| 9 | 11 | 0x1409 | 0x2505 | 11 | 0x2ED6 | 0x2ED6 |

From each table start, all 256 signed-BE16 cursor deltas remain in bounds. The resulting event-count byte, all 30-byte descriptors, signed nested-command counts, and every nested command record parse exactly to section end with zero trailing bytes. This independent exact-end validation across four sections and three pack variants strongly confirms that the control byte is the name-entry count and that the table begins immediately after those names. It is a diagnostic reconstruction of the intended data layout, not a claim that the native mode-3 loop successfully performs it.

### 2.1. Section 6 — diagnostic event-directory and nested-body inventory

A second bounded parse was run directly on the original archive's map.dat section 6. The section was sliced from file bounds `[0x8395,0xA832)`; its size is `0x249D` and section SHA-256 is `331ce123ab9574278836bfb67d41aa215011242beb27db0d96358c8479a08ae1`.

Diagnostic prefix/cursor identity:
- dimensions: 21×21; dataEnd/control offset `0xC7F`;
- control `0x07`: low two bits select mode3; unsigned prefix-entry count7;
- seven length-prefixed entries are the CP932 name list recorded in section1 of this note;
- cursor-table start `0xCC3`; first signed BE16 delta is `+320` (`0x0140`), so the first chained cursor is `0xE05`;
- after256 chained signed-BE16 reads, the event-count byte is at `0x1AE5`, value10;
- diagnostic event descriptors and signed nested-command records consume exactly through `0x249D`, with trailing bytes0.

The complete diagnostic event inventory is:

| Event index | Descriptor offset | Descriptor type byte +1 | Appearance byte +6 | Nested command count | Event end | Native marker+payload SHA-256 |
|---:|---:|---:|---:|---:|---:|---|
| 0 | `0x1AE6` | 0 | 0 | 7 | `0x1B34` | `acb38f3dabe914c0b3e7f252c5b22715028f2032248db0497dda57ce2ba49cee` |
| 1 | `0x1B34` | 1 | 0 | 43 | `0x1C36` | `131c462f0a08c005cc2324e96cfff1509b8020163a4878d3ba9d6b2984f9b07a` |
| 2 | `0x1C36` | 4 | 0 | 70 | `0x1DD8` | `41a695e0353d9dda287561ae169735624b01bd47a0eb8b289cebaad64fbc3540` |
| 3 | `0x1DD8` | 4 | 0 | 16 | `0x1E4A` | `cd57eae9d26e933f1f4772e62f8843728ca401ed9de2946292de588bc3994e60` |
| 4 | `0x1E4A` | 4 | 0 | 66 | `0x1FCE` | `ea5a77504520a957e23d0118c54bc8f8d1e347589c7cda3df3dd1bc0c398d4aa` |
| 5 | `0x1FCE` | 4 | 0 | 4 | `0x2002` | `1e1af6f06481bf5c6a7b9b78dfdb37789269e5dcd60aa67005bcc8969454f68a` |
| 6 | `0x2002` | 4 | 0 | 3 | `0x2033` | `caa7cee1f6de0bdaf9503cb8e49edba1da2e3c17fc257a08eba6284bd8d52a2a` |
| 7 | `0x2033` | 4 | 0 | 3 | `0x2064` | `5dec39e224bcd3cfd9e769d2f154ca724f6873b815c9cbda7b5a440c48274399` |
| 8 | `0x2064` | 4 | 0 | 90 | `0x230C` | `24934fd98b17fcc71df3bd9bb560c67b1abb95f3af43816f1160e5c121bb685f` |
| 9 | `0x230C` | 4 | 0 | 68 | `0x249D` | `3c9e1838069c5429df75d837688fdbeef9c6a5d06adb2c08f1af483418d09969` |

For each row, the event type is the signed descriptor byte +1; nested-command hashes cover the concatenated native strings (marker + payload), with each wire signed-length byte excluded, matching the repository event parser's hash convention. All10 descriptors are30 bytes, each nested count is nonnegative, every signed nested-record length is nonnegative, and every record remains within the diagnostic section boundary.

**Evidence label:** this is a deterministic diagnostic reconstruction of the intended section6 data layout. It is not a native execution trace and does not prove that the stock executable reaches event0, event1 or any type4 body in this section: the ARMv6/ARMv7 mode3 progress counter still stalls at3 against bound7 and the byte cursor eventually leaves the logical string.

### 2.2. Section 7 — diagnostic event-directory and nested-body inventory

A bounded diagnostic parse was run directly on original map.dat section 7. File bounds are `[0xA832,0xCE52)`; size `0x2620`; section SHA-256 `a99c8b44a3ebb4859be2f5acd5c5cd76817273928bc3e73f77c617b6c9c89f86`.

Diagnostic prefix/cursor identity:
- dimensions21×21; dataEnd/control offset `0xC7F`;
- control `0x07`: mode3 selector, unsigned prefix count7;
- seven prefix entries decode as: empty; アラン; ディーン; クロード将軍; サンディア参謀; ヴィオラ; フロスト兵 (raw CP932 bytes are in section1's cross-section name table);
- cursor-table start `0xCC1`; first signed BE16 delta is `+194` (`0x00C2`), so the first chained cursor is `0xD85`;
- after256 chained signed-BE16 reads, event-count byte offset is `0x1E9F`, value7;
- the seven descriptors and all nested signed-length records consume through `0x2620`, with trailing bytes0.

Complete diagnostic event inventory:

| Event index | Descriptor offset | Descriptor raw 30 bytes | Type +1 | Appearance +6 | Nested commands | Event end | Native marker+payload SHA-256 |
|---:|---:|---|---:|---:|---:|---:|---|
| 0 | `0x1EA0` | `000009060101000000000000000000000000000000000000000000000000` | 0 | 0 | 6 | `0x1EEA` | `3f74d0f8bcb59e83d3d29dcd51d6edcf5ef2276d76a90a2a5b828e69635fe959` |
| 1 | `0x1EEA` | `01010A060101000000000000000000000000000000000000000000000000` | 1 | 0 | 64 | `0x2074` | `e1a97ee49d87b8e6223066a2fb0ed07f6a52154929aacba940792928ada69998` |
| 2 | `0x2074` | `030409070101000000000000000000000000040200000000000000000000` | 4 | 0 | 95 | `0x22A2` | `6bba37a9bbfd251ae698351cafbbc1d7fe862190b457092fccf2f1eec1d55cd7` |
| 3 | `0x22A2` | `050409080101010100008000000000000000040300000000000000000000` | 4 | 1 | 16 | `0x231C` | `dbfcba68767749beb6fe0342faab3b44a05c25ff96c1952d0b8cc4f0cb1fef08` |
| 4 | `0x231C` | `04040A080101000000000000000000000000040000000000000000000000` | 4 | 0 | 4 | `0x2350` | `307fec346e0900fbe11dd34333e78c1f7f4d9cdaad00142ee5295dd41294a19c` |
| 5 | `0x2350` | `06040A070101000000000000000000000000040100000000000000000000` | 4 | 0 | 4 | `0x2383` | `263a2ab212e5e0dce30492782015388b348a3e0af07e77e4497fa9d1eefca01c` |
| 6 | `0x2383` | `020407110101000001000005000000000006050400000000000000000000` | 4 | 0 | 90 | `0x2620` | `d77f604c65a92c90ce36c3f403637fa1401da24f823f0404eb099ca22097975c` |

For each row, event type is the signed descriptor byte +1. Nested hashes cover the concatenated native strings (marker + payload), with each wire signed-length byte excluded. All seven descriptors are30 bytes; nested counts and signed record lengths are valid; every record fits the section and the final record lands at the exclusive section end.

**Evidence label:** diagnostic intended-format reconstruction only. Appearance byte1 on event3/index3 is retained as a gate value, not evidence that EventDataInit or this event executed. The stock ARMv6/ARMv7 mode3 progress counter still stalls at3 against bound7 and no direct loader bypass exists.

### 2.3. Section 8 — diagnostic event-directory and nested-body inventory

A bounded diagnostic parse was run directly on original map.dat section 8. File bounds are `[0xCE52,0xF891)`; size `0x2A3F`; section SHA-256 `275d73552caa906fae57a37b4db0531a40c6f1ac87de8f7a40e5107b2d43af57`.

Diagnostic prefix/cursor identity:
- dimensions30×30; dataEnd/control offset `0x13AB`;
- control `0x07`: mode3 selector, unsigned prefix count7;
- raw prefix entries in order:

| Entry | Section offset | Length | Raw CP932 bytes | Decoded text |
|---:|---:|---:|---|---|
| 0 | `0x13AC` | 0 | *(empty)* | *(empty)* |
| 1 | `0x13AD` | 6 | `83 94 83 42 83 49` | ヴィオラ |
| 2 | `0x13B4` | 6 | `83 74 83 8D 83 58` | フロスト兵 |
| 3 | `0x13BB` | 4 | `83 41 83 89` | アラン |
| 4 | `0x13C0` | 4 | `83 5F 83 82` | ダモン |
| 5 | `0x13C5` | 2 | `83 54` | サキ |
| 6 | `0x13C8` | 4 | `95 F1 8D 90` | 報告兵 |

- cursor-table start `0x13DB`; first signed BE16 delta is `+180` (`0x00B4`), so the first chained cursor is `0x1491`;
- after256 chained signed-BE16 reads, event-count byte offset is `0x209F`, value9;
- file offset for the event-count byte is `0xEEF1`;
- all nine descriptors and nested signed-length records consume through `0x2A3F`, with trailing bytes0.

Complete diagnostic event inventory:

| Event index | Descriptor offset | Descriptor raw 30 bytes | Type +1 | Appearance +6 | Nested commands | Event end | Native marker+payload SHA-256 |
|---:|---:|---|---:|---:|---:|---:|---|
| 0 | `0x20A0` | `0000070B0101000000000000000000000000000000000000000000000000` | 0 | 0 | 8 | `0x2133` | `470a4d18e11fc7756602b8122df5bce9d1bac783ac92a353c8bb2c8a63483b0a` |
| 1 | `0x2133` | `0304070C0101000000000000000000000000030102000000000000000000` | 4 | 0 | 20 | `0x21BB` | `c59cbee1eaa6db2a0d9074ef528db517b435baa17f3b7695e6091d8d7fb5c989` |
| 2 | `0x21BB` | `0404080C0101000000000000000000000000010009000000000000000000` | 4 | 0 | 131 | `0x24F5` | `54bf81672afbbb1f002122b475499f7ade078ae1a301363610259077b4d7701a` |
| 3 | `0x24F5` | `0504070D0101000000000000000000000000040300000000000000000000` | 4 | 0 | 32 | `0x25C3` | `b0ae5162b10a0a7680cf7b0856a16acf5002122f6b1d3b2f19965b972b437537` |
| 4 | `0x25C3` | `0604080D0101000000000000000000000000040200000000000000000000` | 4 | 0 | 32 | `0x2691` | `8a8322481293340ffd1dde65bd0257b56f2d2dc091bbcabc85e1f1883ae747a9` |
| 5 | `0x2691` | `0704090D0101000000000000000000000000040000000000000000000000` | 4 | 0 | 4 | `0x26C5` | `a0e392d627c74e73827512cdf4445c8402e432f75d6ac1a3bf9d63d2842c97ff` |
| 6 | `0x26C5` | `0804090C0101000000000000000000000000040100000000000000000000` | 4 | 0 | 3 | `0x26F6` | `e005eee6ea126ad852e41b36d7e91d83823259a4fa248edf0fd08643b87a0120` |
| 7 | `0x26F6` | `0101080B0101000000000000000000000000000000000000000000000000` | 1 | 0 | 32 | `0x27B2` | `f52e5b03cf2fa3134a76d4997c7fd86ef24608cf18492ae77df03c92704a2e68` |
| 8 | `0x27B2` | `02040C0A0101000001000005000000000006050400000000000000000000` | 4 | 0 | 96 | `0x2A3F` | `822d4f62a056198e22f06b984fd84e022dde6759aa821a008d496f127970db23` |

For each row, event type is the signed descriptor byte +1. Nested hashes cover the concatenated native strings (marker + payload), with each wire signed-length byte excluded. All nine descriptors are30 bytes; nested counts and signed record lengths are valid; every record fits the section and the final record lands at the exclusive section end.

**Evidence label:** diagnostic intended-format reconstruction only. The reconstructed event ordering/types and appearance byte0 do not establish that EventDataInit, EventCheck, ReserveScript or any nested handler executes. The stock ARMv6/ARMv7 mode3 progress counter still stalls at3 against bound7 and no direct loader bypass exists.

### 2.4. Section 9 — diagnostic event-directory and nested-body inventory

A bounded diagnostic parse was run directly on original map.dat section 9. File bounds are `[0xF891,0x12767)`; size `0x2ED6`; section SHA-256 `8dee6e11cdfa21e32f93bb91c75916d32fa75bff53390cafdafddf719a93907f`.

Diagnostic prefix/cursor identity:
- dimensions30×30; dataEnd/control offset `0x13AB`;
- control `0x0B`: mode3 selector, unsigned prefix count11;
- raw prefix entries in order:

| Entry | Section offset | Length | Raw CP932 bytes | Decoded text |
|---:|---:|---:|---|---|
| 0 | `0x13AC` | 0 | *(empty)* | *(empty)* |
| 1 | `0x13AD` | 8 | `83 66 83 42 81 5B 83 93` | ディーン |
| 2 | `0x13B6` | 8 | `83 94 83 42 83 49 83 89` | ヴィオラ |
| 3 | `0x13BF` | 14 | `83 74 83 8D 83 58 83 67 95 BA 91 E0 92 B7` | フロスト部隊長 |
| 4 | `0x13CE` | 6 | `83 41 83 89 83 93` | アラン |
| 5 | `0x13D5` | 6 | `81 48 81 48 81 48` | ？？？ |
| 6 | `0x13DC` | 10 | `83 5B 83 8B 83 4D 83 45 83 58` | ゼルギウス |
| 7 | `0x13E7` | 10 | `83 86 83 8A 83 45 83 58 95 BA` | ユリウス兵 |
| 8 | `0x13F2` | 10 | `83 74 83 8D 83 58 83 67 95 BA` | フロスト兵 |
| 9 | `0x13FD` | 4 | `83 54 83 4C` | サキ |
| 10 | `0x1402` | 6 | `83 5F 83 82 83 93` | ダモン |

- cursor-table start `0x1409`; first signed BE16 delta is `+422` (`0x01A6`), so the first chained cursor is `0x15B1`;
- after256 chained signed-BE16 reads, event-count byte offset is `0x2505`, value11; its file offset is `0x11D96`;
- all11 descriptors and nested signed-length records consume through `0x2ED6`, with trailing bytes0.

Complete diagnostic event inventory:

| Event index | Descriptor offset | Descriptor raw 30 bytes | Type +1 | Appearance +6 | Nested commands | Event end | Native marker+payload SHA-256 |
|---:|---:|---|---:|---:|---:|---:|---|
| 0 | `0x2506` | `0000030C0101000000000000000000000000000000000000000000000000` | 0 | 0 | 7 | `0x2553` | `afb1e04efefaf2c39c534a32c8ef821bf18a39c4f3e2d18613d351f80628969f` |
| 1 | `0x2553` | `0101040C0101000000000000000000000000000000000000000000000000` | 1 | 0 | 101 | `0x276C` | `d4c11588a5df10ec0a5c57714657741ecd8332e0cd666a49897bb1c1547b85a4` |
| 2 | `0x276C` | `0304030D0101010100000000000000000000030103000000000000000000` | 4 | 1 | 33 | `0x2833` | `870beb64964773fbed4e41842834fe1373dfc3690231b8ddad64cc5c4d6f340f` |
| 3 | `0x2833` | `0404040D0101010100000000000000000000030203000000000000000000` | 4 | 1 | 19 | `0x28AD` | `a9e496df745ff6249a73ff375beafcf5dfd5da271f6eaacf692d6a9538596a4e` |
| 4 | `0x28AD` | `0504050D0101000000000000000000000000030104000000000000000000` | 4 | 0 | 18 | `0x292A` | `3b69fc99001e5f3839945549b85561886bce940616c858d173525f93e9f1ddbd` |
| 5 | `0x292A` | `060207040101010100000000000000000000030103000000000000000000` | 2 | 1 | 81 | `0x2B0C` | `6a49f93cb427dedd1a5403fefb293787a2baea7df35a146767f4d1fffb52891c` |
| 6 | `0x2B0C` | `0704030F0101010100008000000000000000040200000000000000000000` | 4 | 1 | 22 | `0x2BA7` | `ab26414248c6d972310f358720433e766a5b39d5869c0b7feefe26b3a12aa15e` |
| 7 | `0x2BA7` | `0804040F0101000000000000000000000000040000000000000000000000` | 4 | 0 | 4 | `0x2BDB` | `a6558501259b6242a443447125adfccb193ad11a2ef755a7d1e15dfd1db6dd3c` |
| 8 | `0x2BDB` | `0904030E0101000100000000000000000000040100000000000000000000` | 4 | 0 | 7 | `0x2C22` | `8c30b903495c286cbd719b58b7da3a05a8315c0a3b6ef4bdab1119c9d149f88d` |
| 9 | `0x2C22` | `0204040E0101000000000000000000000000040300000000000000000000` | 4 | 0 | 2 | `0x2C4D` | `d81847f12023f140a69fd459f0285765acea3ec29a767e168be6238cc182ab89` |
| 10 | `0x2C4D` | `0A04070B0101000001000005000000000006050400000000000000000000` | 4 | 0 | 87 | `0x2ED6` | `68dc6f6853f7b66067835b579fa0a7279c958e4f63a7deebda584f15dc08ece5` |

For each row, event type is the signed descriptor byte +1. Nested hashes cover concatenated native strings (marker + payload), with each wire signed-length byte excluded. All11 descriptors are30 bytes; each nested count and signed record length is valid; every record fits the section and the final record lands at the exclusive section end.

The previously traced map-scroll record belongs to diagnostic event index1, nested command ordinal90 (zero-based), at section offset `0x2731`; its raw wire bytes/three-pack target difference and opcode24 semantics remain in sections3 and6 above. This inventory does not reclassify that record as natively executed.

**Evidence label:** diagnostic intended-format reconstruction only. Appearance bytes1 on event indices2,3,5,6 are raw descriptor gates, not evidence that EventDataInit, EventCheck, ReserveScript or any nested handler executes. The stock ARMv6/ARMv7 mode3 progress counter still stalls at3 against bound11 and no direct loader bypass exists.

### 2.5. Section 6 event0/type0 — diagnostic startup body native-command decode

**Diagnostic identity:** event index0, descriptor section offset `0x1AE6` / file offset `0x9E7B`; descriptor bytes `00 00 09 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`; type0, appearance byte+6=0, seven nested commands. First command section offset `0x1B06`; native stream ends `0x1B34`. This body is in the diagnostic directory only; the stock mode3 loader does not reach EventDataInit.

The wire record contains `marker, signed payload-length, payload`; the native `std::string` passed to the handler is marker+payload after removing the signed length byte.

| Cmd | Section offset | Wire record | Native string | Native action |
|---:|---:|---|---|---|
| 0 | `0x1B06` | `09 03 FF 37 FF` | `09 FF 37 FF` | opcode9: +1=-1 selects explicit BASE_DATA[55]; +3=-1 removes base type and performs the native cleanup path |
| 1 | `0x1B0B` | `25 06 01 00 03 00 12 02` | `25 01 00 03 00 12 02` | opcode37 category1, target3; EventFlag group2/bit18 expected clear |
| 2 | `0x1B13` | `23 03 01 00 06` | `23 01 00 06` | opcode35 configures skip target6; it does not jump |
| 3 | `0x1B18` | `1F 01 02` | `1F 02` | opcode31 requests BGM track2 |
| 4 | `0x1B1B` | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | opcode2 sentenceScript; payload is ignored; internal cursor +1 plus common cursor +1 |
| 5 | `0x1B2F` | `1C 01 0F` | `1C 0F` | opcode28 wait value15 → stored countdown30; skipped by command4's double advance |
| 6 | `0x1B32` | `2A 00` | `2A` | opcode42 ScriptFuncEnd |

### Event0 conditional cursor path

The ifScript at command1 reads group2/bit18 with operation3/flopCheck and expects the bit clear:
- clear → true branch target3, so command2/skipGoto is bypassed;
- set → false branch falls through to command2, which configures skip target6.

The following BGM command is synchronous. Command4 sentenceScript always increments Script+0x10C itself and returns0; the common ScriptFunc postamble adds the second increment. It therefore skips encoded command5 and resumes at command6/ScriptFuncEnd on either branch. In the reconstructed Story context for section6 the stage cursor is5, not final index9, so sentenceScript does not take the final-Story/sole-survivor ending call; it still performs the same double cursor advance. No EventText/messageScript command exists in this seven-command body, so the mere configured target6 is not evidence that a visible skip button was offered or that a user skip occurred.

**Confirmed native handler semantics applied to diagnostic bytes:** BASE_DATA55 removal command, group2/bit18 clear check, optional skip target6, BGM2 request, sentenceScript double advance, wait15 skipped, ScriptFuncEnd. **Open:** real group2 bit18 NSUserDefaults value, BASE_DATA55 runtime state, actual BGM availability, live EventText/skip state and any execution.

### 2.6. Section 6 event1/type1 — diagnostic deferred startup body native-command decode

**Diagnostic identity:** event index1, descriptor section offset `0x1B34` / file offset `0x9EC9`; descriptor bytes `01 01 0A 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00`; type1, appearance byte+6=0, 43 nested commands. First command section offset `0x1B54`; native stream ends `0x1C36`. If this descriptor were supplied to the Script object, the already-confirmed type1 scheduler would defer it via Script+0x118; this is not evidence that the stock section6 native parser supplies it.

| Cmd | Section offset | Native string (wire length removed) | Native action |
|---:|---:|---|---|
| 0 | `0x1B54` | `29` | opcode41 shared command advance |
| 1 | `0x1B56` | `03 03 00 01 00 00 00 00 00 00 01` | opcode3 expression action3; literal RHS1; target STATE_DATA[1].teamIndex, conditionally BetrayFunc then common store1 |
| 2 | `0x1B62` | `03 03 00 02 00 00 00 00 00 00 01` | opcode3 expression action3; literal RHS1; target STATE_DATA[2].teamIndex |
| 3 | `0x1B6E` | `25 01 00 05 00 12 02` | opcode37 category1 target5; EventFlag group2/bit18 expected clear |
| 4 | `0x1B76` | `23 01 00 2A` | opcode35 configures skip target42; only reached if group2/bit18 was set at command3 |
| 5 | `0x1B7B` | `29` | opcode41 shared command advance |
| 6 | `0x1B7D` | `29` | opcode41 shared command advance |
| 7 | `0x1B7F` | `1C 14` | opcode28 wait20 → stored countdown40 |
| 8 | `0x1B82` | `12 00 0B 02 02 00 03 00 00 00 01 00` | opcode18 effect11/mode2/STATE_DATA[0]/wait1; resolve that state's head-base and play YAS animation, enter state18 (+0x75C=0), release through isPlayEnd |
| 9 | `0x1B8F` | `13 00` | opcode19 shared command advance |
| 10 | `0x1B92` | `1C 0A` | opcode28 wait10 → countdown20 |
| 11 | `0x1B95` | `00 01 1F 01 14 01 01` | opcode0 EventText tuple `(1,1,1,1)` |
| 12 | `0x1B9D` | `1C 05` | opcode28 wait5 → countdown10 |
| 13 | `0x1BA0` | `00 02 A9 00 04 01 02` | opcode0 EventText tuple `(0,2,2,4)` |
| 14 | `0x1BA8` | `1C 05` | opcode28 wait5 → countdown10 |
| 15 | `0x1BAB` | `00 03 1F 01 14 01 01` | opcode0 EventText tuple `(1,3,1,1)` |
| 16 | `0x1BB3` | `1C 05` | opcode28 wait5 → countdown10 |
| 17 | `0x1BB6` | `00 04 A9 00 00 01 02` | opcode0 EventText tuple `(0,4,2,0)` |
| 18 | `0x1BBE` | `1C 0A` | opcode28 wait10 → countdown20 |
| 19 | `0x1BC1` | `00 05 1F 01 14 01 01` | opcode0 EventText tuple `(1,5,1,1)` |
| 20 | `0x1BC9` | `1C 05` | opcode28 wait5 → countdown10 |
| 21 | `0x1BCC` | `00 06 A9 00 02 01 02` | opcode0 EventText tuple `(0,6,2,2)` |
| 22 | `0x1BD4` | `1C 0F` | opcode28 wait15 → countdown30 |
| 23 | `0x1BD7` | `29` | opcode41 shared advance |
| 24 | `0x1BD9` | `29` | opcode41 shared advance |
| 25 | `0x1BDB` | `18 02 00 00 08 00 03` | opcode24 mapScroll selector2; uses STATE_DATA[2].headBaseIndex; enters state24 and waits for MapScrollFunc |
| 26 | `0x1BE3` | `1C 0A` | opcode28 wait10 → countdown20 |
| 27 | `0x1BE6` | `29` | opcode41 shared command advance |
| 28 | `0x1BE8` | `29` | opcode41 shared command advance |
| 29 | `0x1BEA` | `12 00 0B 02 02 02 0F 00 00 00 01 00` | opcode18 effect11/mode2/STATE_DATA[2]/wait1; state18 YAS head-base animation |
| 30 | `0x1BF7` | `13 00` | opcode19 shared command advance |
| 31 | `0x1BFA` | `1C 0A` | opcode28 wait10 → countdown20 |
| 32 | `0x1BFD` | `00 07 A9 00 0A 01 03` | opcode0 EventText tuple `(0,7,3,10)` |
| 33 | `0x1C05` | `1C 05` | opcode28 wait5 → countdown10 |
| 34 | `0x1C08` | `00 08 1F 01 0F 01 04` | opcode0 EventText tuple `(1,8,4,15)` |
| 35 | `0x1C10` | `1C 0A` | opcode28 wait10 → countdown20 |
| 36 | `0x1C13` | `29` | opcode41 shared command advance |
| 37 | `0x1C15` | `18 00 00 00 08 00 03` | opcode24 mapScroll selector0; uses STATE_DATA[0].headBaseIndex; enters state24 and waits for MapScrollFunc |
| 38 | `0x1C1D` | `1C 0A` | opcode28 wait10 → countdown20 |
| 39 | `0x1C20` | `00 09 5B 02 00 01 00` | opcode0 EventText tuple `(2,9,0,0)` |
| 40 | `0x1C28` | `1E 00 01 00 14` | opcode30 bgmFadeScript gate0; synchronous no-op, does not call Manager::playBgm |
| 41 | `0x1C2E` | `04 02 00 12 01` | opcode4 EventFlag(group2,bit18,operation1/set); persists all16 group2 words through SaveData::Skip |
| 42 | `0x1C34` | `2A` | opcode42 ScriptFuncEnd |

The EventText tuples above use the native argument reorder `(command[+3], command[+1], signed(command[+6]), command[+4])`; they are not localized strings or speaker names. The mapScroll payload bytes after +3, effect command +6, and unused message bytes remain numeric/opaque where the corresponding handler does not read them.

### Event1 group2/bit18 branch and skip behavior

Command3 tests persistent EventFlag group2/bit18 expected clear:
- bit18 clear → true branch to command5; command4 is bypassed and no skip target is configured;
- bit18 set → false branch falls through to command4, which configures skip target42.

When that target is configured, each later messageScript calls Game::addEventText; the already-traced native path enables the EventText skip button while Script+0x11C is nonnegative. A real user touch could then request Script::skip to command42. If no skip is requested, the body reaches command41 and sets group2/bit18 (the same value tested at entry), then command42 ends the event. If bit18 was already set, the body leaves it set; a skip to42 bypasses command41 but does not clear the bit. This explains the static once-flag/skip gate in the reconstructed body, but does not prove a live flag value, user touch or actual event execution.

Event0 and Event1 both read group2/bit18 in their first branch checks; Event1 command41 is the only group2/bit18 mutation established by these two diagnostic bodies. This bit also uses the common persistent SaveData::Skip array. Do not assign a player-facing name to bit18.

**Evidence label:** all command/handler associations above are diagnostic/counterfactual reconstruction from the validated intended section6 event directory plus paired native handler contracts. Because the stock section6 mode3 loop stalls before the event directory and has no direct loader bypass, none of these records is claimed to execute in the supplied executable/data pair. Runtime values of group2/bit18, STATE_DATA head bases/teams and BASE_DATA55 remain Open.

## 3. Section 9's two changed bytes are a map-scroll target

After the corrected cursor trace, section 9's event directory begins at 0x2505 with 11 events. The second descriptor (zero-based event index 1) starts at 0x2553, has descriptor type byte +1 = 1, and contains 101 nested commands.

Its nested command ordinal 90 (zero-based) begins at section-relative offset 0x2731:

| Pack | Raw command | Opcode | Payload |
|---|---|---:|---|
| map.dat | `18 06 FF 08 06 08 00 01` | 24 | `FF 08 06 08 00 01` |
| trial_map.dat | `18 06 FF 19 13 08 00 01` | 24 | `FF 19 13 08 00 01` |
| tgs2009_map.dat | `18 06 FF 19 13 08 00 01` | 24 | `FF 19 13 08 00 01` |

The existing ARMv6/ARMv7 opcode-24 audit in `docs/MAP_EVENT_NOTES.md` establishes:
- command byte +1 is a signed target selector;
- selector -1 chooses explicit map-grid coordinates from bytes +2 and +3;
- those bytes are X then Y;
- the handler scans the 100 BASE_DATA records for a matching 10×10 matrix coordinate and uses that record's world point (+0x84/+0x88) as the scroll destination. This matrix is distinct from the map section's 21×21/30×30 tile dimensions.

Therefore the two changed bytes at section-relative offsets 0x2734 and 0x2735 are not arbitrary payload changes:
- map.dat target BASE_DATA matrix: **(8, 6)**, which resolves to base slot 68 and world point (1520, 1024);
- trial_map.dat / tgs2009_map.dat target pair: **(25, 19)**, which is outside the 10×10 BASE_DATA matrix and therefore takes the handler's zero-world-point fallback (0,0).

The remaining payload bytes `08 00 01` are not read by the confirmed opcode-24 handler path. Do not assign semantics to them.

The previous "group 150 / entry 2" framing was an artefact of letting the broken native mode-3 loop consume event bytes as though they were more prefix records. Correct framing identifies this command as event index 1, nested command 90.

## 4. Next bounded question

Resolve the matching BASE_DATA record(s) for matrix coordinates (8,6) and (25,19), then trace the selected record's map-position values into `worldToViewPos` and the Game map-scroll destination. Keep the three-pack comparison separate from runtime file-selection claims: the executable has no exact filename literals for trial_map.dat or tgs2009_map.dat, so those remain comparison fixtures, not proven runtime inputs.


## 5. Resolved BASE_DATA target and invalid-coordinate fallback

The BASE_DATA matrix is 10×10: `indexToMatrix(i)` stores `i%10` at +0x7C and `i/10` at +0x80, while world positions are `160*x+240` and `144*y+160`. Thus map.dat's (8,6) is slot 68 and world point (1520,1024). Trial/tgs (25,19) cannot match any row. The explicit branch scans all 100 rows (stride 0xB4); after no match it loads literal 0.0 into both world-coordinate registers and still calls `worldToViewPos`. Full V6/V7 PCs and the other explicit targets in sections 6–9: `docs/MAP_SCROLLSCRIPT_BASE_TARGET_RESOLUTION.md`.



## 6. Native reachability boundary for section-9 event index 1

### Diagnostic identity — not evidence of runtime execution

The intended/corrected payload reconstruction identifies the following record:

- event directory index: **1** (zero-based);
- descriptor offset: section-relative `0x2553`;
- descriptor byte +1: **1** (numeric type 1);
- descriptor byte +6: **0** (immediate-success appearance byte, if EventDataInit is reached);
- nested command index: **90** (zero-based) of 101;
- command header offset: section-relative `0x2731`;
- wire bytes: `18 06 FF 08 06 08 00 01`;
- opcode: **24**, `Script::mapScrollScript`;
- map.dat payload (8,6) resolves through the 10×10 BASE_DATA matrix to index 68 / world point (1520,1024).

These are facts about the diagnostic reconstruction of the intended event directory. They must not be presented as a native runtime event trace: the stock section parser does not produce this directory through a valid in-bounds parse.

### Native mode-3 parser boundary

For map.dat section 9, the source section is `[0xF891,0x12767)`, length `0x2ED6`. The 30×30 dimensions place the parser control byte at section-relative `0x13AB`; its value is `0x0B` (mode 3, bound 11), with prefix cursor starting at `0x13AC`.

In both ARMv6 and ARMv7, each mode-3 pass reads three length-prefixed entries. The progress counter is initialized to zero, incremented after entry 1, overwritten with literal 2 after entry 2, then incremented to 3 after entry 3. Every completed pass therefore ends at 3; it cannot reach bound 11. The byte cursor is independent and continues to advance by each entry's length+1.

A bounded replay of the actual section bytes reaches the first index strictly greater than the section string size at `0x2EEB` (section-size boundary `0x2ED6`), iteration 193 / entry 3, after 578 length-byte reads. No valid in-bounds prefix-loop exit is present for this section. The 256 chained signed-BE16 cursor reads and the subsequent `Script::LoadMapEvent` call are downstream of that prefix loop and are not reached by a valid in-bounds parse.

**Reachability conclusion:** for the supplied stock map.dat section 9, there is no evidence that the native loader reaches its event directory, `EventDataInit(1)`, `RunStartScript`, `EventCtrl`, or opcode 24. Do not invent a runtime `Game::EventCheck` caller or an event-time camera state for this diagnostic command. The exact native outcome after the first out-of-range string index is not asserted here; the static trace proves the missing valid in-bounds continuation, not a particular crash, exception, or recovery result. Full paired instruction/data trace: `docs/MAP_STORY_MODE3_CURSOR_STALL_NOTES.md`.

### Conditional scheduling if a compatible loader supplies the reconstructed directory

The following is a counterfactual path, useful only if a corrected/alternate loader actually supplies this event descriptor to the native Script object:

1. `EventDataInit(1)` sees type byte +1 = 1; with +6 = 0, its appearance check succeeds and it stores event index 1 in `Script +0x118` (ARMv7 store 0x73F44; ARMv6 0x75788). Type 1 uses the deferred single slot; it does not reserve the event in this initialization branch.
2. On the ordinary Story selector-0 transition, `Game::updateStageAnimation()` completes process 3, sets process selector 1, then calls `RunStartScript()` (ARMv7 0x17160/0x17178; ARMv6 0x17D08/0x17D20).
3. `RunStartScript()` moves the pending index from +0x118 into `ReserveScript(1)`, clears +0x118, then sets `Script +0xB48 = 1`. It does not execute nested commands inline.
4. The next eligible `GameScene()` invokes `EventCtrl()` before `Script::isRun()` and process dispatch. Under this conditional route, the active Game process selector is **1** when the reserved event starts advancing.

This event is **not** triggered by `Game::EventCheck`. Its descriptor type is 1, while the paired EventCheck dispatcher uses event types 2–5. In particular `SetArmyMove` calls `EventCheck(2,2,...)`, which cannot match this type-1 descriptor. The conditional routing evidence is in `docs/MAP_EVENT_NOTES.md` and `docs/STORY_INTRO_EVENT_ORDER_NOTES.md`.

### Conditional touch gates and what the fields mean

These values are initialization/gate facts, not values captured during execution of this unreachable section-9 command:

- `Game::LoadMapData` resets `Game +0xABC0 = 0` (ARMv7 0x37B08; ARMv6 0x38C34).
- Each completed `Game::loadMapTexture()` increments +0xABC0 by one (ARMv7 0x3A630–0x3A63C; ARMv6 0x3B87C–0x3B88C). `Game::update()` calls `loadMapTexture()` while +0xABC0 <= 15 and enters `GameScene()` only when it is >15 (ARMv7 0x3A78C–0x3A79C; ARMv6 0x3B9FC–0x3BA0C). Thus a normally completed texture-loading sequence reaches 16 before the ordinary GameScene update route; this is conditional on successful map/texture loading.
- `Game::GameSceneInit()` sets the scale field `Game +42564` to binary32 0.5 and calls `setDialogMode(0)` (ARMv7 0x38078 / 0x38128; ARMv6 0x391E0 / 0x39294). `setDialogMode` accepts values 0..9 and stores them in `Game +0xA87C` (ARMv7 0x12C50–0x12C58; ARMv6 0x13680–0x13688). Other call paths can change the dialog mode later, so the GameSceneInit value does not prove +0xA87C at a hypothetical command-90 instant.
- `Game::touchMove()` first requires +0xABC0 > 15. If +0xA87C is nonzero it routes to `dialogTouchMove()`; otherwise it checks process +0xA844. Processes 9/15 pass through the Script::isRun guard; other selectors dispatch to `childTouchMove()` (ARMv7 0x2088C–0x20910; ARMv6 0x215FC–0x21670).
- In `childTouchMove()`, process selector **1** takes the immediate return path (ARMv7 0x14310 → 0x14428; ARMv6 0x14DA4 → 0x14EBC). It does not call either pinch-capable helper. The process-6 and process-16 branches are the ones that route to `touchMoveSelectHeadBase` / `touchMoveSelectItemBase`; they are not the conditional section-9 process-1 branch. Dialog mode nonzero takes the separate dialog child route rather than the Game map-pinch dispatch.

**Scale conclusion:** the stock binary/data pair provides no actual command-90 execution window, so there is no actual scale value to report at that command. The baseline after GameSceneInit is 0.5, and the conditional process-1 child touch path does not provide the known process-6/16 pinch bypass. That still does not establish a captured event-time value for the diagnostic command, nor prove what all preceding nested commands would have done to the view state. Keep the final camera calculation conditional on an explicitly stated scale; do not label 0.5 as the observed runtime scale for section 9.


## 7. First out-of-range mode-3 read — native string access and unwind boundary

The first beyond-end request for map.dat section 9 is iteration 193 / third entry at section-string index `0x2EEB`. The paired disassembly shows the operation precisely:

| Action | ARMv7 | ARMv6 |
|---|---:|---:|
| Call imported `std::string::operator[](size_t)` (`__ZNSsixEm`) | `0x6D37C` | `0x6EB60` |
| Immediately dereference returned character pointer with `LDRB` | `0x6D384` | `0x6EB68` |
| Update byte cursor from the fetched unsigned length | `0x6D38C–0x6D39C` | `0x6EB70–0x6EB80` |
| Branch back to counter-vs-control comparison | `0x6D3A0` | `0x6EB84` |

There is **no local comparison of the requested index with the section string's length** between the operator[] call and the byte dereference. The loop bound check at ARMv7 `0x6D0AC–0x6D0B8` / ARMv6 `0x6E870–0x6E87C` compares the stalled progress counter against the parser control bound, not the byte cursor against the string size. Thus the first out-of-range length-byte request is handed to the external string operator and, if it returns, its returned pointer is read as an unsigned length byte and used to advance the cursor.

The operator is the mutable external `std::string::operator[](unsigned long)` symbol `__ZNSsixEm`, not `std::string::at`. Its exact iPhoneOS 4.3 SDK implementation has since been recovered and is documented in section 11: it performs optional copy-on-write handling and returns `data + index` without comparing the index to the logical length. The caller then performs the byte read shown above. The only remaining unknown is the physical result of dereferencing this out-of-range address in the specific heap mapping; do not infer a deterministic byte or a guaranteed fault.

### Exception cleanup boundary

`MapData::LoadMapData` registers an SjLj unwind context (ARMv7 `0x6C234`; ARMv6 `0x6DA00`). Its cleanup path destroys the temporary section string and calls `__Unwind_SjLj_Resume` (ARMv7 `0x6D174`; ARMv6 `0x6E938`), then normal completion has a separate string destructor / `__Unwind_SjLj_Unregister` path (ARMv7 `0x6D178–0x6D18C`; ARMv6 `0x6E93C–0x6E950`). No local catch/recovery branch converts an exception from this area into a normal false return. This describes what happens **if** an exception is thrown; it does not prove that operator[] throws for this index.

**Corrected result (section 11 supersedes the earlier library gap):** the matching iPhoneOS 4.3 SDK's mutable `operator[]` has no bounds check and returns the computed `data+index` reference address; it does not throw `std::out_of_range` for this index. The caller's immediate LDRB is the first physical out-of-bounds memory access. If that memory access itself faults, it is a hardware fault, not a C++ bounds exception; the SjLj cleanup path is relevant only if an actual C++ exception is thrown. The exact byte/fault outcome remains unknown without the allocation/heap mapping. There is still no proven native event-directory / EventCtrl / opcode-24 execution window for stock section 9.


## 8. Apple OSS libstdc++ source cross-check for the imported operator[]

The app Mach-O imports `/usr/lib/libstdc++.6.dylib` with compatibility version 7.0.0 and current version 7.9.0 in both ARM slices. The full iPhoneOS 4.3 SDK dylib with the same install name/version tuple has now been recovered and disassembled; the device's installed OS image itself was not separately extracted.

A period-matched Apple open-source source snapshot provides a strong, but not exact-binary, cross-check:

- Apple repository `apple-oss-distributions/libstdcxx` commit `607a0f564f6e649eccae8d768c765c5b2551de7a` is the `libstdcxx-56` import dated 2011-10-04.
- Its `doc/libstdcxx.plist` identifies upstream GCC `4.2.1`; the project includes both iOS ARMv6 and ARMv7 architecture settings and builds the product as `stdc++.6.0.9`, installed under `/usr/lib/libstdc++.6.dylib`, with compatibility version 7.
- In `include/c++/4.2.1/bits/basic_string.h`, the mutable `operator[](size_type)` is documented as unchecked and implemented as: debug assertions, `_M_leak()`, then `return _M_data()[__pos];`. It does not check `__pos > size()` in the ordinary non-debug path.
- `debug/debug.h` defines both `_GLIBCXX_DEBUG_ASSERT` and `_GLIBCXX_DEBUG_PEDASSERT` as empty macros when `_GLIBCXX_DEBUG` is not defined. The snapshot's Xcode target configurations define `BUILDING_LIBSTDCXX` but do not define `_GLIBCXX_DEBUG`; the target configuration list defaults to Release.

Source links (Apple OSS):
- [Apple source header, mutable string operator[]](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/include/c%2B%2B/4.2.1/bits/basic_string.h#L714-L725)
- [Debug assertion macro switch](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/include/c%2B%2B/4.2.1/debug/debug.h#L60-L117)
- [Apple libstdcxx Xcode project build settings](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/libstdcxx.xcodeproj/project.pbxproj#L1840-L1941)
- [Apple source package provenance](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/doc/libstdcxx.plist)

**Qualification:** the 4.2.1 source snapshots independently support the same implementation, but they are no longer the sole evidence: section 11 contains the full iPhoneOS 4.3 SDK dylib with the exact current-version 7.9.0 / compatibility-version 7.0.0 tuple. The SDK-binary function body is confirmed unchecked in both ARM slices. The remaining distinction is only that the device's installed system image was not byte-compared with the SDK file; no deterministic adjacent byte or actual device fault is asserted.


## 9. Mode-3 progress counter is independent of every returned prefix length

The paired loop body confirms that even if the invalid `operator[]` call returns a byte and execution continues, that byte changes only the next byte-cursor position. It does not choose or modify the progress-counter transition.

For mode 3 (low two control bits = 3), each pass executes this fixed counter sequence:

1. First length-byte request returns a byte; cursor becomes `cursor + 1 + length`, and the progress counter at `sp+0x08` is incremented by one.
2. Since mode is neither 1 nor 2, the second length-byte request is made. Its value advances only the cursor; the progress counter is overwritten with literal 2.
3. The third length-byte request is made. Its value advances only the cursor; the progress counter is incremented from 2 to 3.
4. The loop branches to the counter/bound comparison. It compares only `sp+0x08` with the full control bound; it does not compare the byte cursor with string length.

Paired ARMv7 control flow:
- mode3 branch enters at `0x6D2E4`;
- first-entry counter increment `0x6D314–0x6D328`;
- mode dispatch excludes the mode1 branch at `0x6D318–0x6D334` and the mode2 branch at `0x6D334–0x6D338`;
- second-entry counter reset to 2 at `0x6D358–0x6D368`;
- third-entry counter increment at `0x6D388–0x6D39C`;
- comparison/loop branch at `0x6D0AC–0x6D0B8`, then back to the mode3 body.

Paired ARMv6 control flow:
- mode3 branch enters at `0x6EAC8`;
- first-entry counter increment `0x6EAF4–0x6EB10`;
- mode dispatch excludes mode1 at `0x6EB08–0x6EB18` and mode2 at `0x6EB18–0x6EB1C`;
- second-entry counter reset to 2 at `0x6EB38–0x6EB4C`;
- third-entry counter increment at `0x6EB6C–0x6EB80`;
- comparison/loop branch at `0x6E870–0x6E87C`, then back to the mode3 body.

For section 9 the bound is 11, so every completed mode-3 pass compares 3 against 11 and continues. In particular, at the first out-of-range third-entry request (iteration 193), if `operator[]` returns and the following LDRB completes, the third-entry increment still makes the counter 3. The returned byte can change the next cursor (and thereby the addresses of future invalid requests), but cannot make the progress counter reach 11 or select a normal loop exit.

This is conditional control-flow reasoning after the invalid read: it does not assert that the external operator returns a usable pointer or that the LDRB succeeds. The exact runtime outcome of the invalid access remains unknown. It does establish that **the byte value itself cannot recover the native mode-3 progress counter**.

## 10. SDK/source-era cross-check

The supplied app archive's `Info.plist` records:
- `DTSDKName = iphoneos4.3`;
- `DTSDKBuild = 8F191m`;
- `DTCompiler = 4.2`;
- `DTXcode = 0400`, `DTXcodeBuild = 10M2518`;
- `MinimumOSVersion = 3.0`.

Apple OSS source history contains three nearby `libstdcxx` imports:
- `libstdcxx-52`, commit `a127b06cb220bf9719bd88e8ecd4c35951d24a89`, imported 2011-01-17;
- `libstdcxx-53.4`, commit `b12878ae37c4be87e85a4ce5ccd2799ffc26e269`, imported 2011-05-05;
- `libstdcxx-56`, commit `607a0f564f6e649eccae8d768c765c5b2551de7a`, imported 2011-10-04.

All three snapshots' mutable `basic_string::operator[](size_type)` bodies are the same unchecked implementation (debug assertion macros, `_M_leak()`, then `_M_data()[pos]`). The first two snapshots share the same source blob hash for this header; the third changes the file blob but retains the same function body. The project settings in the available ARMv6/ARMv7 snapshot do not define `_GLIBCXX_DEBUG`, and default to Release.

This makes the unchecked model consistent across the period-matched Apple/GCC 4.2.1 sources. Section 11 additionally identifies and disassembles the full iPhoneOS 4.3 SDK dylib whose install name and version tuple exactly match the app's import. The device runtime image itself remains unextracted, but the SDK implementation is no longer an inference from header source alone.


## 11. Exact iPhoneOS 4.3 SDK libstdc++ binary — operator[] is unchecked in both slices

The previously open exact-library question is now narrowed with the full binary from the matching iPhoneOS 4.3 SDK, not only the Apple header source.

### Binary identity and match to the app's import

Source artifact:
- Repository: `EachAndOther/Legacy-iOS-SDKs`
- File: `iPhoneOS4.3.sdk/usr/lib/libstdc++.6.0.9.dylib`
- GitHub blob SHA-1: `d07a2c87ebf3df74016d4ec69b32afd74d0621b0`
- File size: 1,534,928 bytes.
- The sibling `libstdc++.6.dylib` entry in the SDK is a 21-byte alias file; `libstdc++.6.0.9.dylib` is the full Mach-O image.

The full image is a two-slice FAT Mach-O:
| Architecture | CPU subtype | Slice file offset | Slice size | LC_ID_DYLIB install name | Current / compatibility |
|---|---:|---:|---:|---|---|
| ARMv7 | 9 | `0x1000` | `0xA9910` (694,544) | `/usr/lib/libstdc++.6.dylib` | `7.9.0 / 7.0.0` |
| ARMv6 | 6 | `0xAC000` | `0xCABD0` (830,416) | `/usr/lib/libstdc++.6.dylib` | `7.9.0 / 7.0.0` |

This exactly matches the app Mach-O's two `LC_LOAD_DYLIB` version tuples and install name. The app archive's own `Info.plist` records `DTSDKName=iphoneos4.3`, `DTSDKBuild=8F191m`, and `DTCompiler=4.2`. This is the full iPhoneOS 4.3 SDK dylib with the exact import identity the app requests; the device's installed OS image itself was not independently extracted, so do not claim a byte-for-byte comparison with a particular device firmware filesystem.

Source file: [iPhoneOS 4.3 SDK libstdc++.6.0.9.dylib](https://github.com/EachAndOther/Legacy-iOS-SDKs/blob/master/iPhoneOS4.3.sdk/usr/lib/libstdc%2B%2B.6.0.9.dylib).

### The app calls the mutable operator[] symbol

The section-9 mode-3 caller binds to mutable `std::string::operator[](unsigned long)`, mangled `__ZNSsixEm`, not `at()` and not the const overload:

| Slice | Caller BL to `__ZNSsixEm` | Immediate character read |
|---|---:|---:|
| ARMv7 | `0x6D37C` | `LDRB` at `0x6D384` |
| ARMv6 | `0x6EB60` | `LDRB` at `0x6EB68` |

This is the third-entry length-byte read for map.dat section 9, iteration 193, cursor `0x2EEB`. The string length is `0x2ED6`, so the requested index is `0x15` (21) bytes beyond its logical end.

### Exact SDK machine-code behavior

The mutable function is present as a real defined symbol in both slices:

| Slice | Symbol VA | Instruction set | Nlist section |
|---|---:|---|---:|
| ARMv7 | `0x2F964` | Thumb (`n_desc & N_ARM_THUMB_DEF`) | 1 |
| ARMv6 | `0x45910` | ARM | 1 |

ARMv7 Thumb body (the function is 0x20 bytes, followed by alignment padding):
- Save `this` and the index.
- Load the string data pointer and inspect the word immediately before the character buffer for the copy-on-write state.
- Compare that COW metadata word with zero; on the shared path call `basic_string::_M_leak()`.
- Reload the current data pointer from the string object after the possible detach.
- Add the saved index to the data pointer and return that address.

Relevant exact bytes:
```
b0 b5 02 af 04 46 00 68 0d 46 50 f8 04 3c
00 2b 03 db 20 46 ff f7 b6 ff 20 68 28 44
b0 bd 00 bf
```

ARMv6 body (0x30 bytes):
- Save `this` and the index.
- Load the character-buffer pointer and inspect the COW metadata word at `data-4`.
- Its branch optionally calls `basic_string::_M_leak()`; after that path it reloads the possibly changed data pointer.
- Add the saved index to the data pointer and return.

Relevant exact words:
```
e92d40b0 e28d7008 e5903000 e1a05000
e1a04001 e5132004 e3520000 ba000001
ebffffc8 e5953000 e0840003 e8bd80b0
```

**Critical negative result:** neither mutable implementation compares the supplied index against the string's logical length or capacity, and neither calls the checked `at()` path or throws `std::out_of_range`. The input index is used only in the final data-pointer addition. The optional `_M_leak()` call is COW/writeability handling, not a bounds check. The const overload `__ZNKSsixEm` is also just data-pointer load + index addition + return in both slices, but section 9 uses the mutable `__ZNSsixEm` symbol.

### Consequence for section 9 — corrected failure model

For the stock section-9 invalid cursor, the native sequence is now known up to the physical read:

1. `__ZNSsixEm( string, 0x2EEB )` performs no logical-length check and returns the computed character address after its COW path.
2. The caller immediately executes `LDRB` from that address: ARMv7 `0x6D384`, ARMv6 `0x6EB68`.
3. If the underlying memory read succeeds, the fetched adjacent byte advances the prefix byte cursor. It cannot change the mode-3 progress counter, which still ends each group at 3 and compares against bound 11.
4. If the address is not readable, the CPU can fault at the LDRB. That is a hardware memory-access failure, not a `std::out_of_range` exception from `operator[]`; the C++ SjLj cleanup path is not evidence that such a fault is caught.

**Still open:** the exact physical allocation size class/heap-neighbor bytes and device memory mapping at `data+0x2EEB` are not resolved. Section 12 establishes that this pointer is 0x14 beyond the allocator's requested block size after the parser's working-string clone. The malloc zone may round the physical block upward, so the exact byte and whether the LDRB faults remain unknown. The library still performs no logical-length check and throws no `std::out_of_range`; no successful byte value can make the mode-3 counter reach 11.

This supersedes the earlier section-7 wording that the invalid `operator[]` outcome was unknown due to lack of a matching SDK library implementation. The exact SDK implementation is now available; only the physical result of the following out-of-bounds memory read remains open.


## 12. The parser's working string loses the temporary page-rounded capacity before the first out-of-range read

The earlier capacity calculation applied to the temporary result written by `FileManager::ReadBuffPackData`, but the parser does not use that same `std::string` representation. `MapData::LoadMapData` assigns the returned string into a second local object. Because the producer marks its string representation as leaked before the direct byte copy, `basic_string::assign(const basic_string&)` takes the clone branch of `_M_grab`. That clone drops the extra page-rounded capacity. This distinction determines the actual allocation used by the section-9 prefix parser.

### Paired native construction and copy order

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `MapData::LoadMapData` entry | `0x6C1E4` | `0x6D9B0` |
| Initialize parser's destination `std::string` at `sp+0x1C0` (= `sp+448`) to empty-rep data pointer | `0x6C25C` | `0x6DA28` |
| Call `MapData::readPackData` with temporary sret object at `sp+428` | `0x6C390` | `0x6DB5C` |
| `assign(const std::string&)`: temporary `sp+428` → parser string `sp+448` | `0x6C3A4` | `0x6DB6C` |
| Destroy temporary object at `sp+428` | `0x6C3B4` | `0x6DB80` |
| First mutable `operator[](0)` on parser string `sp+448` | `0x6C404` | `0x6DBD0` |

The parser subsequently keeps using the local object at `sp+448`; the original sret temporary at `sp+428` is destroyed before the prefix parser's first string read.

### 1. ReadBuffPackData's temporary capacity

For section 9, `ReadBuffPackData` computes `length = end - start = 0x2ED6`:
- ARMv7 subtraction/store: `0x77E70–0x77E74`;
- ARMv6 subtraction/store: `0x796CC–0x796D0`.

It initializes the output sret string to the empty-representation data pointer (V7 `0x77E78`; V6 `0x796D4`), then calls `std::string::resize(length, 0)`:
- ARMv7: `0x77E9C`;
- ARMv6: `0x796F8`.

The exact iPhoneOS 4.3 SDK `basic_string::_Rep::_S_create` is present in the recovered dylib:
- ARMv7 Thumb symbol `__ZNSs4_Rep9_S_createEmmRKSaIcE`: VA `0x2E27C`;
- ARMv6 ARM symbol: VA `0x43870`.

Both binary bodies contain the size arithmetic and page-rounding branch corresponding to the Apple GCC 4.2.1 source: `capacity + 13` for `(capacity+1)+sizeof(_Rep)`, `capacity + 29` after adding the 16-byte estimated malloc header, comparison against `0x1000`, and the `0xFFF` remainder mask. `_Rep_base` is exactly three 32-bit words (length, capacity, refcount), so `sizeof(_Rep)=12) on both 32-bit slices; `sizeof(void*)=4).

For the first allocation, `old_capacity=0) (the empty representation) and requested capacity is `0x2ED6`:

| Calculation | Value |
|---|---:|
| Requested character capacity | `0x2ED6` (11,990) |
| Initial allocator size = `(capacity+1)+sizeof(_Rep)` | `0x2EE3` (12,003) |
| Estimated header allowance = `4*sizeof(void*)` | `0x10` (16) |
| Adjusted size before page-rounding | `0x2EF3` (12,019) |
| Extra page-rounding capacity | `0x10D` (269) |
| Temporary `_M_capacity` after rounding | `0x2FE3` (12,259) |
| Temporary allocator request after recomputing size | `0x2FF0` (12,272) |

The temporary string therefore does initially have 269 spare capacity bytes. However, that is **not** the string representation used later by the section parser.

### 2. ReadBuffPackData marks the temporary representation leaked

Immediately after `resize`, ReadBuffPackData reads the representation refcount at `data-4), compares it with zero and calls `std::string::_M_leak_hard()` for the nonnegative state:
- ARMv7 refcount read/compare/call: `0x77EC4–0x77ED8`;
- ARMv6 refcount read/compare/call: `0x79720–0x79734`.

The resize path has just established a nonshared representation with refcount 0. In `_M_leak_hard()`, `_M_is_shared()` is true only for refcount greater than zero; this object is not shared, so the helper does not call `_M_mutate` and does not reallocate. It sets the refcount to -1 (leaked) before ReadBuffPackData copies the section bytes directly into the buffer:
- ARMv7 `__copy_normal` call: `0x77EEC`;
- ARMv6 `__copy_normal` call: `0x79748`.

Thus the temporary returned from ReadBuffPackData has length 0x2ED6, capacity 0x2FE3, and leaked refcount -1.

### 3. MapData::LoadMapData clones the leaked temporary and drops its spare capacity

Apple's exact `basic_string::assign(const basic_string&)` implementation calls `_M_grab`. `_M_grab` uses `_M_refcopy()` only when the source is not leaked and allocator instances compare equal; for a leaked source it calls `_M_clone()`. The clone's requested capacity is `source.length + 0 = 0x2ED6`, and it passes the source capacity `0x2FE3` as `old_capacity` to `_S_create`.

The page-rounding branch in `_S_create` requires the new requested capacity to be **greater than** old capacity. Here `0x2ED6 < 0x2FE3`, so the branch is not taken. The parser's actual working string at `sp+448` therefore has:

| Property | Parser's working string |
|---|---:|
| Logical size | `0x2ED6` (11,990) |
| `std::string::capacity()` | `0x2ED6` (11,990) |
| `_Rep` header | 12 bytes |
| Allocator request | `(0x2ED6+1)+12 = 0x2EE3` (12,003 bytes) |

The temporary at `sp+428` is then destroyed (V7 `0x6C3B4`; V6 `0x6DB80`). The clone at `sp+448` has refcount 0. Its first mutable subscript is the valid `operator[](0)` at V7 `0x6C404) / V6 `0x6DBD0`; `_M_leak_hard()` marks this unique clone leaked without reallocation. Later prefix subscripts, including the first index 0x2EEB, therefore use this exact-capacity parser object; there is no later COW detach to restore the temporary's larger capacity.

### 4. Exact location of the first invalid LDRB

The requested character index is `0x2EEB`, while the parser's working capacity is only `0x2ED6`. The string representation header occupies 12 bytes before the data pointer:

```
allocation base + sizeof(_Rep) + requested index
= base + 0x0C + 0x2EEB
= base + 0x2EF7
```

The allocator request ends at `base + 0x2EE3`. Thus the caller's first invalid character address is `0x14` (20 bytes) beyond the one-past end of the C++ allocation request. The index is 0x15 (21) beyond both logical size and capacity.

The C++ allocation path is no longer an unknown: the first LDRB is outside the parser's requested `std::string` block, but section 13 shows that its address is inside the physical 0x3000 malloc class. Section 14 establishes that the allocator's clear flag is zero, so the byte is not guaranteed to be zero. Its actual value depends on runtime heap contents/history. The larger 0x2FE3 capacity belongs only to a temporary object that has already been cloned and destroyed before parsing.

This section supersedes any interpretation that the first section-9 invalid read was inside the initial page-rounded temporary buffer. Logical string size, parser-object capacity, allocator request size and allocator-rounded physical block size remain separate. Section 14 now closes the allocator clear-flag path.


## 13. iPhoneOS 4.3 scalable-zone allocator rounds the parser request into a 0x3000-byte small-allocation block

The matching SDK's `libsystem_c.dylib` (fat Mach-O blob `9441b388a5666afd54b01a950b77649e40b7fb5e`) contains the real ARMv6 and ARMv7 scalable-zone allocator, including `_szone_malloc_should_clear`, `_small_malloc_from_free_list` and `_szone_good_size`. This closes the physical size-class question for the parser's 0x2EE3-byte `std::string::_Rep` allocation request.

| Function | ARMv6 VA | ARMv7 VA |
|---|---:|---:|
| `_szone_good_size` | `0x3FF50` | `0x3EBCC` |
| `_small_malloc_from_free_list` | `0x438A4` | `0x4232C` |
| `_szone_malloc_should_clear` | `0x44358` | `0x42DD0` |

### Request classification and class calculation

The default scalable-zone path classifies the request against the small-allocation threshold at zone offset `+0x10B0`. The ARMv7 initializer establishes a minimum threshold of `0x3C00` (the alternate initialized value is `0x1FC00`); the request `0x2EE3` is below either threshold and is therefore sent through the small allocator, not `_large_malloc`.

The paired `_szone_malloc_should_clear` implementations derive the small free-list class from the request in 512-byte units:

```
class_index = (size + 0x1FF) >> 9
            = (0x2EE3 + 0x1FF) >> 9
            = 0x30E2 >> 9
            = 0x18  // 24
class_extent = class_index << 9
             = 0x18 << 9
             = 0x3000
```

The resulting class index is passed to `_small_malloc_from_free_list`; the paired `_szone_good_size` functions independently use the same 512-byte class rounding for this range. The ARMv6 and ARMv7 function bodies implement the same request classification and size-class calculation.

### Consequence for the section-9 first invalid subscript

Section 12 established that the parser's working `std::string` allocation request is exactly `0x2EE3` bytes, and that the first invalid character address is allocation-base + `0x2EF7`:

- requested allocation extent: `[base, base + 0x2EE3)`;
- first invalid byte: `base + 0x2EF7`, i.e. `0x14` beyond the requested extent;
- physical small-allocation class extent: `[base, base + 0x3000)`;
- remaining bytes after the invalid byte address to the class end: `0x109`.

Therefore the first invalid `LDRB` is **outside the C++ allocation and string capacity, but inside the allocator's 0x3000-byte small-allocation block**. A page/allocator-boundary fault is not implied by this access. The exact byte value remains unknown: it depends on the actual block's contents and preceding heap history, neither of which is encoded in the static Mach-O. This is still undefined behavior at the C++ string level; allocator padding does not make the subscript valid.

The native mode-3 progress counter remains independent of the returned length byte and stalls at 3 against bound 11. Even if this physical read returns a byte, it does not repair the counter or establish a valid event-directory parse. No EventDataInit/EventCtrl/opcode-24/mapScrollScript execution is claimed for stock section 9.

This section supersedes the section-12 statement that the physical allocator class was still unknown. The exact neighboring byte and live runtime heap state remain Open.

## 14. The physical small-allocation block is not zero-filled by the operator-new path

Section 13 establishes that the parser's 0x2EE3-byte request is rounded by the iPhoneOS 4.3 scalable-zone allocator into a 0x3000-byte class. This section traces the request origin and the allocator's clear flag so that no assumed zero byte is introduced into the cursor reconstruction.

### Request path from _S_create to malloc

1. `basic_string::_Rep::_S_create` calls `_Raw_bytes_alloc(__alloc).allocate(__size)` after calculating `__size = (capacity+1)*sizeof(CharT)+sizeof(_Rep)`.
2. The Apple GCC 4.2.1 `new_allocator<T>::allocate(n)` implementation forwards `n*sizeof(T)` to scalar `::operator new`.
3. This is the raw-byte/char representation allocator, so `sizeof(CharT)=1` and the scalar operator-new request is exactly 0x2EE3 bytes; it is not pre-rounded to 0x3000 by libstdc++.
4. Apple `operator new(size_t)` loops around `::malloc(size)` and invokes the new-handler only if malloc returns null. It does not call calloc or otherwise clear the returned memory.

The source implementations are available in Apple OSS libstdcxx commit `607a0f564f6e649eccae8d768c765c5b2551de7e`:
- [new_allocator.h](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/include/c%2B%2B/4.2.1/ext/new_allocator.h)
- [basic_string.tcc](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/include/c%2B%2B/4.2.1/bits/basic_string.tcc)
- [new_op.cc](https://github.com/apple-oss-distributions/libstdcxx/blob/607a0f564f6e649eccae8d768c765c5b2551de7a/src/new_op.cc)

### Exact SDK operator-new callsites

The recovered full iPhoneOS 4.3 SDK dylib contains scalar `__Znwm` in both slices. Its actual call to the `_malloc` lazy stub resolves through `__picsymbolstub4` / the indirect-symbol table to `_malloc`:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| Scalar `operator new(size_t)`, `__Znwm` | `0x432EC` | `0x63828` |
| Call to `_malloc` stub | BLX at `0x43364` | BL at `0x638E4` |
| `_malloc` stub | `0x44DAC` | `0x65DAC` |
| Indirect-symbol result | `_malloc` (stub index 48) | `_malloc` (stub index 48) |

Thus the C++ request 0x2EE3 reaches the SDK's `_malloc` route.

### Default scalable-zone clear flag

The iPhoneOS 4.3 SDK's zone-zero initializer (`_init__zone0`) creates zone zero through `_malloc_create_zone(0,0)`, whose allocator implementation is the scalable zone. The default `_malloc` path delegates through that zone's allocator entry. The scalable-zone wrapper `_szone_malloc` delegates to `_szone_malloc_should_clear` with the `clear` argument set to **zero** in both architecture slices:

| Function | ARMv7 | ARMv6 |
|---|---:|---:|
| `_init__zone0` | `0x1E804` | `0x1DEC0` |
| `_malloc_create_zone` | `0x67A48` | `0x69CC0` |
| `_create_scalable_zone` | `0x44014` | `0x45608` |
| `_malloc_default_zone` | `0x67BEC` | `0x69F24` |
| `_malloc` | `0x67C10` | `0x69F48` |
| `_szone_malloc` | `0x43FD0` | `0x455C0` |
| `_szone_malloc_should_clear` | `0x42DD0` | `0x44358` |

Exact `_szone_malloc` wrapper bytes:
- ARMv7: `80 b5 00 af 00 22 fe f7 fb fe 80 bd`
- ARMv6: `80 b5 00 af 00 22 fe f7 c7 fe 80 bd`

Both wrappers load `r2=0` before delegating. The 0x3000 class is therefore not explicitly zero-filled by this malloc route. A block may happen to contain zeros if it came from freshly zeroed VM pages, or may contain bytes left by a previous allocation; neither case can be selected from static analysis alone.

### Consequence for the first two invalid prefix reads

The string data begins 12 bytes after the allocator block base, so the highest data index within the 0x3000 physical class is 0x2FF3.

- First invalid length-byte index: 0x2EEB. It is inside the class, with 0x109 bytes remaining from that address to the class end.
- If that first arbitrary byte is L1 in 0..255, the next cursor is `0x2EEB + 1 + L1`, hence it lies in `0x2EEC..0x2FEB`. The second length-byte request also remains inside this same physical class.
- The second arbitrary byte can move a subsequent cursor beyond the 0x3000 class end. No deterministic following cursor or byte can be reconstructed without the live block contents.

Both prefix reads are still outside the C++ string's logical length/capacity, so they remain undefined behavior at the `std::string` interface even though their addresses initially lie inside the malloc class. The mode-3 progress counter remains 3 against bound 11 independently of these byte values. No native event-directory, EventCtrl, opcode-24 or camera execution is established for stock section 9.

**Boundary:** static analysis now resolves the request, exact 0x3000 allocator class and `clear=0` path. Only a live heap capture (or reproducible execution with the same iOS 4.3 allocator state) can reveal the actual first byte and subsequent cursor path.

## 15. Prepared LLDB capture for the first invalid section-9 LDRB

Static analysis has closed the parser string layout and allocator class. The remaining unknown is the actual byte in the original process heap immediately before the read at ARMv7 0x6D384 / ARMv6 0x6EB68.

### Confirmed capture inputs

- MapData::LoadMapData keeps the parser working std::string object at SP+0x1C0 (SP+448) in both slices; section 12 records its construction, assignment and lifetime.
- The object's first 32-bit word is the character data pointer. The _Rep header begins 12 bytes before it and contains length, capacity and refcount.
- At the first invalid read, expected length and capacity are both 0x2ED6; the allocation request is 0x2EE3, and the default scalable-zone class is 0x3000.
- The first invalid character address is data+0x2EEB, which is allocation-base + 0x2EF7. The remaining class extent is 0x109 bytes.

### Capture helper

tools/lldb_capture_section9_heap.py sets one architecture-specific breakpoint immediately before the invalid LDRB. At the stop it reads the local string pointer from SP+0x1C0, validates _Rep length/capacity, and captures exactly 0x3000 bytes starting at the allocation base. The JSONL records the raw block and SHA-256, then replays every length-byte cursor read that remains inside the captured class. Each row carries the parser iteration/entry label (starting at iteration 193, entry 3), section-relative index, class-relative offset, byte and next index. Replay stops before reading the first candidate outside this 0x3000 block; it does not assert whether that neighboring address is mapped or whether the native process faults.

Invocation after attaching LLDB to the original app and independently confirming its executable SHA-256:

    command script import /path/to/lldb_capture_section9_heap.py
    section9-heap-capture --arch armv7 --slide 0x... --binary-sha256 fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de --output /tmp/section9-heap.jsonl
    continue
    section9-heap-capture-stop

Use --arch armv6 for the ARMv6 slice. The --slide value must be the actual ASLR slide for the original app image. The callback pauses execution on the first hit before the LDRB instruction. The helper does not synthesize or initialize heap bytes.
 The LLDB callback uses the error-reporting SetScriptCallbackFunction(name, SBStructuredData) overload and the documented four-argument callback shape; returning True keeps LLDB stopped after capture, and the single breakpoint location is disabled to prevent repeat capture. See the [SBBreakpoint API](https://lldb.llvm.org/python_api/lldb.SBBreakpoint.html) and [breakpoint-triggered scripts](https://lldb.llvm.org/use/tutorials/breakpoint-triggered-scripts.html).

### Validation boundary

tests/test_lldb_capture_section9_heap.py verifies pointer lookup, _Rep validation, full-class capture, the complete in-class length-byte cursor replay, the first candidate outside the block, the all-zero 0x109-byte tail case and fail-closed short reads against synthetic memory. These tests do not exercise live LLDB SBProcess/breakpoint APIs against the original app. Exact-SHA GitHub Actions #2814 for capture-helper commit 8433c5d012aa9a351e6d6d3d60ae35e2d48a884a completed success: sdl3-platform-build, native-progression-tests and python-tests passed, including the synthetic decoder tests. This validates repository build/tests only, not a live LLDB attachment. The first full-cursor replay test run in CI #2816 exposed an over-strict test expectation: a nonzero length byte may move the next candidate past the block end by more than one byte (the fixture reaches offset 0x3049). The replay's reported overshoot is correct; the assertion is corrected to require an offset strictly beyond the block, while the all-zero 0x109-byte-tail test still requires the exact one-past offset 0x3000. No runtime byte value is known until the original iOS 4.3 process is attached and the breakpoint actually hits. The helper captures block contents at that instant; it does not reconstruct prior malloc/free history or claim event-directory, EventCtrl, opcode-24 or mapScrollScript execution.


## Section7 diagnostic command-body trace

The section7 diagnostic event0/type0 (6 commands) and event1/type1 (64 commands) command-level wire/native trace is now in `docs/MAPDAT_SECTION7_STARTUP_TRACE_NOTES.md`; do not reinterpret it as evidence of stock mode3 execution.


## Section8 diagnostic command-body trace

The section8 diagnostic event0/type0 (8 commands) and event7/type1 (32 commands) command-level wire/native trace is saved in `docs/MAPDAT_SECTION8_STARTUP_TRACE_NOTES.md`; do not reinterpret it as evidence of stock mode3 execution.


## Section9 diagnostic startup command trace

The section9 diagnostic event0/type0 (7 commands) and event1/type1 (101 commands) command-level wire/native trace is saved in `docs/MAPDAT_SECTION9_STARTUP_TRACE_NOTES.md`; do not reinterpret it as evidence of stock mode3 event execution.
