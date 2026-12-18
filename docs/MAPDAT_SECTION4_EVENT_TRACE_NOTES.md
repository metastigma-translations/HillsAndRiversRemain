# map.dat section 4 — Story stage3 structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, header size `0x3C`.

Story section indices are zero-based in `Game+0xA7E0`; the DAT header indexes sections one-based. Story stage3's expected next resource is section index3, which is the fourth indexed section.

Section4 file bounds `[0x4438,0x63CB)`, size `0x1F93` (8,051 bytes). Section SHA-256 `a4754531f04b29496a8f88c774e22f36a3e24cb502f88ec0181f08e1a231e9b0`.

Current-main parser implementations were inspected for this pass: `tools/inspect_map_pack.py` blob `82ce90cce04eb35cfb128000328bb63e82e8e2ab`; `tools/inspect_map_event_directory.py` blob `a29f53fa87f25f2bf35d07005b896cfa1d3a1b8d`; `tools/inspect_map_events.py` blob `5250bd9f204d6d9f8fe1a731ae035ca73f4e59ab`. The source bytes were parsed using the same read-only layouts; a full independent implementation/live run of the CLI wrappers was not performed in this container.

## Confirmed section directory path

- Extent bytes at section offsets `0x597/0x598`: `21,21`.
- Native post-span control location: `0x59B + 4 × (21 × 21) = 0x0C7F`.
- Control byte at `0x0C7F`: `0x08`; low two bits select mode0, unsigned prefix count is8.
- Prefix payload begins at `0x0C80`. Mode0 groups entries in fours; this section has two groups of four. Each prefix entry advances by `length+1`.
- Chained signed-BE16 cursor table begins at section offset `0x0CD6`; first signed delta is `+246`, yielding initial cursor `0x0DCE`.
- All 256 chained signed-BE16 reads complete. The last read is at `0x18EF`, delta0, producing event-count offset `0x18F1`. Event count is8.
- First descriptor begins at section offset `0x18F2`; all eight descriptors and nested command vectors consume through exclusive section end `0x1F93`; trailing bytes0.

### Prefix entry offsets

| Entry | Group | Section offset | File offset | Length | Next section offset |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x0C80` | `0x50B8` | 0 | `0x0C81` |
| 1 | 0 | `0x0C81` | `0x50B9` | 12 | `0x0C8E` |
| 2 | 0 | `0x0C8E` | `0x50C6` | 12 | `0x0C9B` |
| 3 | 0 | `0x0C9B` | `0x50D3` | 6 | `0x0CA2` |
| 4 | 1 | `0x0CA2` | `0x50DA` | 12 | `0x0CAF` |
| 5 | 1 | `0x0CAF` | `0x50E7` | 8 | `0x0CB8` |
| 6 | 1 | `0x0CB8` | `0x50F0` | 14 | `0x0CC7` |
| 7 | 1 | `0x0CC7` | `0x50FF` | 14 | `0x0CD6` |

Cursor table file offset: `0x510E`. Event-count byte file offset: `0x5D29`.

## Complete 256-read cursor trace

Each token is `readOffset:signedBE16Delta>nextCursor`, section-relative and hexadecimal. Each following read begins at the preceding nextCursor. The 32 lines correspond to groups of eight reads in native loop order.

```text
G00: 0CD6:+246>0DCE; 0DCE:+172>0E7C; 0E7C:+10>0E88; 0E88:+46>0EB8; 0EB8:+34>0EDC; 0EDC:+24>0EF6; 0EF6:+38>0F1E; 0F1E:+26>0F3A
G01: 0F3A:+78>0F8A; 0F8A:+102>0FF2; 0FF2:+64>1034; 1034:+102>109C; 109C:+106>1108; 1108:+12>1116; 1116:+44>1144; 1144:+52>117A
G02: 117A:+20>1190; 1190:+82>11E4; 11E4:+148>127A; 127A:+6>1282; 1282:+94>12E2; 12E2:+42>130E; 130E:+84>1364; 1364:+106>13D0
G03: 13D0:+42>13FC; 13FC:+112>146E; 146E:+26>148A; 148A:+66>14CE; 14CE:+6>14D6; 14D6:+21>14ED; 14ED:+26>1509; 1509:+26>1525
G04: 1525:+0>1527; 1527:+114>159B; 159B:+128>161D; 161D:+0>161F; 161F:+0>1621; 1621:+0>1623; 1623:+0>1625; 1625:+0>1627
G05: 1627:+0>1629; 1629:+0>162B; 162B:+0>162D; 162D:+0>162F; 162F:+34>1653; 1653:+34>1677; 1677:+0>1679; 1679:+0>167B
G06: 167B:+0>167D; 167D:+0>167F; 167F:+0>1681; 1681:+0>1683; 1683:+0>1685; 1685:+0>1687; 1687:+0>1689; 1689:+0>168B
G07: 168B:+0>168D; 168D:+0>168F; 168F:+0>1691; 1691:+0>1693; 1693:+0>1695; 1695:+0>1697; 1697:+0>1699; 1699:+0>169B
G08: 169B:+0>169D; 169D:+0>169F; 169F:+0>16A1; 16A1:+0>16A3; 16A3:+0>16A5; 16A5:+0>16A7; 16A7:+0>16A9; 16A9:+0>16AB
G09: 16AB:+0>16AD; 16AD:+0>16AF; 16AF:+0>16B1; 16B1:+0>16B3; 16B3:+0>16B5; 16B5:+0>16B7; 16B7:+0>16B9; 16B9:+0>16BB
G10: 16BB:+0>16BD; 16BD:+0>16BF; 16BF:+0>16C1; 16C1:+0>16C3; 16C3:+0>16C5; 16C5:+0>16C7; 16C7:+0>16C9; 16C9:+0>16CB
G11: 16CB:+0>16CD; 16CD:+0>16CF; 16CF:+0>16D1; 16D1:+0>16D3; 16D3:+0>16D5; 16D5:+0>16D7; 16D7:+0>16D9; 16D9:+0>16DB
G12: 16DB:+0>16DD; 16DD:+0>16DF; 16DF:+0>16E1; 16E1:+0>16E3; 16E3:+28>1701; 1701:+0>1703; 1703:+0>1705; 1705:+0>1707
G13: 1707:+0>1709; 1709:+32>172B; 172B:+0>172D; 172D:+28>174B; 174B:+0>174D; 174D:+0>174F; 174F:+0>1751; 1751:+0>1753
G14: 1753:+0>1755; 1755:+0>1757; 1757:+0>1759; 1759:+30>1779; 1779:+0>177B; 177B:+30>179B; 179B:+0>179D; 179D:+0>179F
G15: 179F:+40>17C9; 17C9:+0>17CB; 17CB:+26>17E7; 17E7:+0>17E9; 17E9:+0>17EB; 17EB:+0>17ED; 17ED:+0>17EF; 17EF:+0>17F1
G16: 17F1:+0>17F3; 17F3:+0>17F5; 17F5:+0>17F7; 17F7:+0>17F9; 17F9:+0>17FB; 17FB:+0>17FD; 17FD:+0>17FF; 17FF:+0>1801
G17: 1801:+0>1803; 1803:+0>1805; 1805:+0>1807; 1807:+0>1809; 1809:+0>180B; 180B:+0>180D; 180D:+0>180F; 180F:+0>1811
G18: 1811:+0>1813; 1813:+0>1815; 1815:+0>1817; 1817:+0>1819; 1819:+0>181B; 181B:+0>181D; 181D:+0>181F; 181F:+0>1821
G19: 1821:+0>1823; 1823:+0>1825; 1825:+0>1827; 1827:+0>1829; 1829:+0>182B; 182B:+0>182D; 182D:+0>182F; 182F:+0>1831
G20: 1831:+0>1833; 1833:+0>1835; 1835:+0>1837; 1837:+0>1839; 1839:+0>183B; 183B:+0>183D; 183D:+0>183F; 183F:+0>1841
G21: 1841:+0>1843; 1843:+0>1845; 1845:+0>1847; 1847:+0>1849; 1849:+0>184B; 184B:+0>184D; 184D:+0>184F; 184F:+0>1851
G22: 1851:+0>1853; 1853:+0>1855; 1855:+0>1857; 1857:+0>1859; 1859:+0>185B; 185B:+0>185D; 185D:+0>185F; 185F:+0>1861
G23: 1861:+0>1863; 1863:+0>1865; 1865:+0>1867; 1867:+0>1869; 1869:+0>186B; 186B:+0>186D; 186D:+0>186F; 186F:+0>1871
G24: 1871:+0>1873; 1873:+0>1875; 1875:+0>1877; 1877:+0>1879; 1879:+0>187B; 187B:+0>187D; 187D:+0>187F; 187F:+0>1881
G25: 1881:+0>1883; 1883:+0>1885; 1885:+0>1887; 1887:+0>1889; 1889:+0>188B; 188B:+0>188D; 188D:+0>188F; 188F:+0>1891
G26: 1891:+0>1893; 1893:+0>1895; 1895:+0>1897; 1897:+0>1899; 1899:+0>189B; 189B:+0>189D; 189D:+0>189F; 189F:+0>18A1
G27: 18A1:+0>18A3; 18A3:+0>18A5; 18A5:+0>18A7; 18A7:+0>18A9; 18A9:+0>18AB; 18AB:+0>18AD; 18AD:+0>18AF; 18AF:+0>18B1
G28: 18B1:+0>18B3; 18B3:+0>18B5; 18B5:+0>18B7; 18B7:+0>18B9; 18B9:+0>18BB; 18BB:+0>18BD; 18BD:+0>18BF; 18BF:+0>18C1
G29: 18C1:+0>18C3; 18C3:+0>18C5; 18C5:+0>18C7; 18C7:+0>18C9; 18C9:+0>18CB; 18CB:+0>18CD; 18CD:+0>18CF; 18CF:+0>18D1
G30: 18D1:+0>18D3; 18D3:+0>18D5; 18D5:+0>18D7; 18D7:+0>18D9; 18D9:+0>18DB; 18DB:+0>18DD; 18DD:+0>18DF; 18DF:+0>18E1
G31: 18E1:+0>18E3; 18E3:+0>18E5; 18E5:+0>18E7; 18E7:+0>18E9; 18E9:+0>18EB; 18EB:+0>18ED; 18ED:+0>18EF; 18EF:+0>18F1
```

## Confirmed event directory

Descriptor offsets are section-relative; file offsets add section base `0x4438`. Native command SHA-256 covers concatenated marker+payload strings, with the signed-length wire byte excluded.

| Event | Type | Descriptor section offset | Descriptor file offset | Commands | Raw descriptor +18..+20 | Native command-string SHA-256 |
|---:|---:|---:|---:|---:|---|---|
| 0 | 0 | `0x18F2` | `0x5D2A` | 6 | `00 00 00` | `2b05bf02918b0a8a34efbca7f60e45eff6e2a650efab3b6cf859551e1567aa18` |
| 1 | 1 | `0x193B` | `0x5D73` | 37 | `00 00 00` | `11e600070ec5d692ef810c0058fcdc40aebf7c75909b67e2999034741c887996` |
| 2 | 4 | `0x1A1F` | `0x5E57` | 25 | `03 01 03` | `7c3be36bbe81740b57ca1a55babc068cd7e7decf45b8821868b10672316b81ba` |
| 3 | 4 | `0x1ABA` | `0x5EF2` | 41 | `04 02 00` | `f7b4d15ba7c33a1edc723cb86855d43125b6e1c849ae94a4e028ecce9bc007c5` |
| 4 | 4 | `0x1BB9` | `0x5FF1` | 31 | `03 01 02` | `bb284712fa8cdcf9085fdf48a0e4171c71d0868313719fb69c23daa276efecd0` |
| 5 | 4 | `0x1C75` | `0x60AD` | 4 | `04 00 00` | `0bba125bb078cf36819a8945f889a275acbf195d95474bcecd0aedcf5a7d0467` |
| 6 | 4 | `0x1CA9` | `0x60E1` | 65 | `05 04 00` | `80964938d8ec6e02bf972d09d223c5f392174f113975bda7d1b267fdd7906a5f` |
| 7 | 4 | `0x1E94` | `0x62CC` | 41 | `04 01 00` | `37d57d907177199664b23a8fb5a6d96f612f1963cd1cd1cac5e084a6cb287c33` |

Numeric type inventory: type0 event0; type1 event1; type4 events2–7. Event2/event4 both have raw `+18=3`, but distinct +19/+20 values `(1,3)` and `(1,2)`. These bytes remain raw until the selector3 reader and caller arguments are proven. No routes are assigned in this structural checkpoint.

## Evidence boundary

**Confirmed**
- Original archive/map.dat identity, version1/13-section pack header, section4 bounds/size/hash, 21×21 extents.
- Native post-span control offset/value, mode0, two four-entry prefix groups and all eight prefix entry lengths/offsets.
- Full 256-read signed-BE16 cursor chain (complete compact read/delta/next-cursor trace above), event-count offset/value, all eight descriptor locations/types/counts/raw +18..+20 values, native command hashes and exact parse to section end with zero trailing bytes.

**Open**
- Paired ARMv6/ARMv7 Story stage2→stage3 Result transition and exact `Game+0xA7E0` increment/section selection path.
- Section4 type0/type1 EventDataInit scheduling and which process/YAS transition releases the deferred type1 entry.
- Native caller/selector matches and caller-side guard conditions for type4 events2–7. Event2/event4 selector3 candidate values are especially unresolved.
- Command-level control flow, runtime predicates, state mutations, presentation, localized content and player-facing meaning for all eight event bodies.

## Next bounded native action

Trace the non-final Story transition from stage2 index2 to stage3 index3 in both ARMv6 and ARMv7, prove that `GameStart(false)` selects `map.dat` zero-based section3, then establish section4's immediate type0/deferred type1 reservation and release timing. Separately match each type4 event2–7 against the true EventCheck caller tuples and selector-specific readers; do not infer selector3 solely from +18=3 or transfer state numbering from section3. Decode command bodies only after their callers/scheduling paths are proven.
