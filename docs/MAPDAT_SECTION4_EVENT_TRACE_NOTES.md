# map.dat section 4 — Story stage3 structural event checkpoint

Date: 2026-12-19

## Source identity and reproducibility

Original archive SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`. Bundled `map.dat` is 105,397 bytes, SHA-256 `b6198ab77a9c44d97f655d746ec6d29a0451880ef28b2f272933c89bbb75d177`; version1, 13 sections, header size `0x3C`.

Story section indices are zero-based in `Game+0xA7E0`; the DAT header indexes sections one-based. Story stage3 is the zero-based stage index3 and loads the fourth indexed DAT section (section4) through the Story selector0 path proven in §4.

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

## 4. Story stage2 → stage3 progression and section selection

The paired original universal Mach-O slices show the same non-final Result transition. `Game::updateResult()` reads Game+0xA7E4; in Story selector0 it compares the current stage index at Game+0xA7E0 against final index9. Current section3/stage2 has index2, so the `!=9` branch is taken in both slices:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateResult()` entry | `0x386A4` | `0x39854` |
| Story selector0 gate | `0x386D8–0x386E4` | `0x39888–0x39894` |
| read stage index and compare against9 | `0x386E8–0x386F4` | `0x39898–0x398A4` |
| non-final branch target | `0x38734` | `0x398E4` |
| increment Game+0xA7E0 and clear Game+0xA84C | `0x38744–0x38750` | `0x398F0–0x39900` |
| `GameStart(false)` call | `0x38758` | `0x39908` |
| `GameStart(bool)` entry | `0x37F10` | `0x39064` |
| `GameStart` calls `initState()` | `0x37F28` | `0x3907C` |
| `GameStart` calls `LoadMapData(true)` | `0x37F34` | `0x39088` |
| `Game::LoadMapData(bool)` entry | `0x37A7C` | `0x38B90` |
| `LoadMapData` calls `MapData::LoadMapData(true)` | `0x37BDC` | `0x38D2C` |

The increment is unconditional on the non-final branch: the current stage index2 becomes3 before `GameStart(false)`. `GameStart(false)` passes true to `LoadMapData`; the bool controls the GameStart reset path, not the MapData read flag.

`Game::LoadMapData()` copies Game+0xA7E0 (=3) into temporary `MapData+0x04`. `MapData::Initialize()` clears resource selector `MapData+0x00` to0; no intervening write changes it. `MapData::readPackData(0)` therefore chooses `map.dat`, and the zero-based section index3 selects the fourth indexed section. The indexed header maps that section to file bounds `[0x4438,0x63CB)`, exactly section4 in §§1–3.

**Confirmed:** under the Story selector0/non-final Result path, current index2 increments to3 and `GameStart(false) → LoadMapData(true)` selects `map.dat` section index3 / one-based section4 in both ARMv6 and ARMv7. This is static native-path proof; live Result completion and mode values have not been captured.

## 5. Section4 type0/type1 startup reservation and release

### 5.1 Descriptor appearance bytes and EventDataInit behavior

The full 30-byte descriptors at section offsets `0x18F2` and `0x193B` were read from the original `map.dat`:

| Event | Type | Descriptor offset | +6 | +7 | Nested commands |
|---:|---:|---:|---:|---:|---:|
| 0 | 0 | `0x18F2` | `0` | `0` | `6` |
| 1 | 1 | `0x193B` | `0` | `0` | `37` |

`Script::IsEventAppear()` (ARMv7 `0x73C90`, ARMv6 `0x754D4`) reads descriptor byte +6 and returns success immediately when it is zero; it does not enter `ConditionCheck` on this fast path. Byte +7 is zero but is not consulted by this branch. Thus both startup descriptors pass their appearance gate unconditionally for this file.

`Script::LoadMapEvent()` clears the previous Script stack/pending slot, calls ScriptInit and walks descriptors by index. Paired entry/call points are the shared loader addresses already proven for section3:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Script::LoadMapEvent()` entry | `0x74010` | `0x75854` |
| `ScriptStackClear` call from loader | `0x741D0` | `0x75A14` |
| `ScriptInit` call from loader | `0x741E4` | `0x75A28` |
| `EventDataInit(index)` loop call | `0x74324` | `0x75B68` |
| `EventDataInit()` entry | `0x73EC4` | `0x75708` |
| `IsEventAppear()` entry | `0x73C90` | `0x754D4` |
| type1 pending-index store to Script+0x118 | `0x73F44` | `0x75788` |

Native type dispatch for these two section4 records:
- Event0/type0 passes `IsEventAppear(0)` and `EventDataInit` calls `ReserveScript(0)` immediately. It is the first active/reserved event in the fresh section.
- Event1/type1 passes `IsEventAppear(1)` and EventDataInit stores event index1 in the single deferred slot `Script+0x118`; it does not call `ReserveScript(1)` in the descriptor loop.

Therefore event0 occupies the Script queue before event1 is submitted. The type1 store is a pending handoff, not inline execution of its 37 nested commands.

### 5.2 Story stage-YAS completion releases the deferred event

After the new Story section loads, the ordinary selector0 stage introduction path runs process0 Introduction → process2 FadeIn → process4 MapView → process3 stage YAS. `GameScene` calls EventCtrl/`isRun` before dispatching its process handler. When `Game::updateStageAnimation()` handles the YAS completion, it sets process1 and calls `RunStartScript()` when Game+0xA7E4 is not selector5. Story selector0 passes this gate; the path has no test of the stage index, so the same caller applies to stage3:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `Game::updateStageAnimation()` entry | `0x170C0` | `0x17C68` |
| stage-YAS completion / disposal | `0x17128–0x17154` | `0x17CD0–0x17CFC` |
| set process1 | `0x17160` | `0x17D08` |
| selector check (`Game+0xA7E4 != 5`) | `0x1716C` | `0x17D14` |
| `RunStartScript()` call | `0x17178` | `0x17D20` |
| `RunStartScript()` entry | `0x70CD0` | `0x724FC` |

`RunStartScript()` sees pending index1 at Script+0x118, calls `ReserveScript(1)`, clears +0x118 to -1 and writes byte Script+0xB48=1. It does not execute the 37 commands inline. Because event0 was already reserved during EventDataInit, event1 is appended behind event0 in the 16-slot Script queue.

The RunStartScript call occurs inside the stage-YAS process after that GameScene invocation's EventCtrl/`isRun` pass. The newly reserved type1 event's earliest normal dispatch opportunity is the next eligible GameScene update; if event0 is still active, event1 stays behind it until ScriptFuncEnd queue promotion. The `isRun` gate prevents process1 from advancing through the stage continuation while Script work remains.

**Confirmed:** in Story selector0, section4 event0/type0 is immediately reserved and event1/type1 is stored at +0x118. The stage-YAS completion route calls RunStartScript in both slices and transfers event1 behind event0. The actual live stage/YAS timing has not been captured.

## 6. Native type-4 caller routes for events2–7 (paired ARMv6 / ARMv7)

All six type4 descriptors are matched against actual native EventCheck arguments and the relevant selector readers. Raw +18..+20 bytes are not used as standalone proof.

### 6.1 Event2 and event4 — selector3, SetBattle unequal-owner pair

Both descriptors use selector3 at +18. `CheckExtraEvent` selector3 is ARMv7 `0x6F918`, ARMv6 `0x71148`. It first calls `Game::isBattled(thirdArgument,fourthArgument)` and rejects a pair already marked battled. It then reads descriptor signed bytes +19 and +20 independently; each must match either the third or fourth caller argument, unless that individual byte is sentinel5 (wildcard).

`Scene::Game::SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` only when selected BASE_DATA owner differs from selected ARMY_DATA owner. Paired caller entry and EventCheck sites:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBattle(BASE_DATA&,int)` entry | `0x2B240` | `0x2C168` |
| ARMY_DATA row lookup | `0x2B254–0x2B268` | `0x2C17C–0x2C190` |
| compare BASE_DATA owner with ARMY_DATA owner | `0x2B26C–0x2B27C` | `0x2C194–0x2C1A4` |
| `EventCheck(4,3,armyOwner+1,baseOwner+1)` | `0x2B28C–0x2B2AC` | `0x2C1B4–0x2C1D4` |

Map section4 matching:

| Event | Raw +18..+20 | Required caller owner pair (unordered values) | Required owner IDs (unordered) |
|---:|---|---|---|
| 2 | `03 01 03` | `{1,3}` | `{0,2}` |
| 4 | `03 01 02` | `{1,2}` | `{0,1}` |

The actual caller passes ARMY owner+1 as third argument and BASE owner+1 as fourth; preserve this ordering in the `isBattled` call. Both descriptors require the owner pair to be not-battled and the old/new owner inequality path to be reached.

### 6.2 Events3,5,7 — selector4, SetGameEnd state2,0,1

`Scene::Game::SetGameEnd()` entry is ARMv7 `0x15CA4`, ARMv6 `0x167B8`. The four state blocks test the corresponding Game+0xA7EC bit, the matching completion boolean in Game+0xA810, then call `GetSoldier(state)` and require the result to be zero. The completion boolean is set before EventCheck.

**Fourth-argument correction:** the fourth EventCheck argument is the return value retained from `GetSoldier(state)` after the zero guard. It is zero; it is not a duplicate state index. ARMv7 code visibly sets r3 to the state index but stores r6 (the zero GetSoldier result) at `[sp]` before the call. The same register/stack pattern occurs in ARMv6. Thus Story SetGameEnd calls use `(4,4,state,0)`.

| State | EventCheck arguments | ARMv7 call | ARMv6 call | Matching event |
|---:|---|---:|---:|---:|
| 0 | `(4,4,0,0)` | `0x15D1C` | `0x16830` | event5 (`04 00 00`) |
| 1 | `(4,4,1,0)` | `0x15DA0` | `0x168B4` | event7 (`04 01 00`) |
| 2 | `(4,4,2,0)` | `0x15E28` | `0x1693C` | event3 (`04 02 00`) |

Selector4 is ARMv7 `CheckExtraEvent` branch `0x6F978`, ARMv6 `0x711A8`. It compares descriptor signed byte +19 exactly with EventCheck argument3; descriptor +20 is not read. Therefore event3 maps to state2, event5 to state0, and event7 to state1. These remain conditional checks under the state-bit/completion/GetSoldier gates plus the outer Script::EventCheck `hasWinner()`/queue admission; they are not unconditional triggers.

### 6.3 Event6 — selector5, SetBaseUser guarded owner-change route

Event6 descriptor file offset `0x60E1`, raw +18..+20=`05 04 00`. Selector5 branch is ARMv7 `0x6F984`, ARMv6 `0x711B4`; it reads signed descriptor byte +19 only. Value4 is wildcard; +20 is unused.

`Scene::Game::SetBaseUser(int x,int y,int newOwner)` calls `EventCheck(4,5,newOwner,0)` after coordinate/range validation, after the selected BASE_DATA row passes its leading -1 sentinel guard, and only when its existing owner differs from newOwner:

| Operation | ARMv7 | ARMv6 |
|---|---:|---:|
| `SetBaseUser` entry | `0x2CE2C` | `0x2DDA4` |
| coordinate / range validation | `0x2CE3C–0x2CE9C` | `0x2DDB4–0x2DE14` |
| BASE_DATA lookup / -1 sentinel guard | `0x2CEC4–0x2CF08` | `0x2DE3C–0x2DE80` |
| compare existing owner to newOwner | `0x2CF0C–0x2CF14` | `0x2DE84–0x2DE8C` |
| `EventCheck(4,5,newOwner,0)` | `0x2CF20–0x2CF38` | `0x2DE98–0x2DEB0` |

An invalid/sentinel row or same-owner call bypasses EventCheck. Event6 therefore matches the guarded real owner-change route.

**Confirmed:** all six Map section4 type4 events now have native caller matches in both ARM slices: event2 selector3 SetBattle pair{1,3}; event4 selector3 pair{1,2}; event3/5/7 selector4 SetGameEnd states2/0/1; event6 selector5 SetBaseUser owner change.

**Open:** runtime base/army owner pairs and `isBattled` values; the four SetGameEnd caller state/completion/soldier gates; SetBaseUser actual coordinates/sentinel/owners; outer winner/queue admission; exact command-body branch reachability and user-facing meaning.

## 7. Event0 — six-command immediate type0 startup body

Event0 is the immediate type0 startup record. Section5 proves that `EventDataInit` passes its descriptor appearance fast-path and calls `ReserveScript(0)` before the deferred type1 event1 is submitted by the stage-YAS `RunStartScript` path.

### 7.1 Exact original strings and wire records

All values below were read from the original `map.dat` section4 at descriptor section offset `0x18F2`; nested command stream starts at `0x1912` and ends at `0x193B`. The six native strings are marker+payload; the wire form additionally contains the signed-length byte immediately after the marker.

| Index | Wire record hex | Resulting native string (marker+payload) | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0A 02` | `25 01 00 02 00 0A 02` | Opcode37 ifScript; category1; branch target2; condition payload `00 0A 02`. |
| 1 | `23 03 01 00 05` | `23 01 00 05` | Opcode35 skipGotoScript; permission1; absolute skip destination5. |
| 2 | `1F 01 02` | `1F 02` | Opcode31 bgmPlayScript; request Manager::playBgm(2). |
| 3 | `02 12 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | `02 00 00 C8 00 03 00 00 00 F0 F0 01 FF FF FF 00 00 00 00` | Opcode2 sentenceScript; handler ignores all 18 payload bytes. |
| 4 | `1C 01 0F` | `1C 0F` | Opcode28 waitScript(15); would initialize30 Script wait-update passes if dispatched. It is not reached on the ordinary Story stage3 path. |
| 5 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd; finishes this startup function and allows queued type1 event1 to become active. |

The concatenated marker+payload byte count is35; SHA-256 is `2b05bf02918b0a8a34efbca7f60e45eff6e2a650efab3b6cf859551e1567aa18`, matching the event directory in §3. The nested signed-length wire bytes are not part of that hash.

### 7.2 Category1 condition and optional skip configuration

Command0's condition bytes are `00 0A 02`: signed BE16 bit index10, group selector2 (group2), expected state clear. Category1 invokes `EventFlag(group2, bit10, flopCheck=3)` and compares the returned bit state to zero. Therefore ifScript is true exactly when group2 bit10 is clear.

The opcode37 handler is ARMv7 `0x737AC`, ARMv6 `0x74FF4`; it calls ConditionCheck with operand start at command-string offset+4. On a true condition it stores target−1 in Script+0x10C; the common ScriptFunc postamble increments once, so target2 resumes at command2 and bypasses command1. When bit10 is set, the condition is false, the command cursor falls through to command1.

Command1 is opcode35 `skipGotoScript`, ARMv7 `0x6E198`, ARMv6 `0x6F994`. Permission byte+1 is1 and BE16 destination+2 is5. It stores5 unchanged at Script+0x11C; this configures a future skip destination and does not jump immediately. `Script::isSkipable()` only reports whether +0x11C is configured; a separate `Script::skip()` action consumes it, moves +0x10C to5 and clears the pending target. No actual player/system skip action has been observed. On the clear-bit path command1 is bypassed and no event0 skip target is configured by this body.

### 7.3 BGM request and sentenceScript double cursor advance

Command2 is opcode31 `bgmPlayScript` (ARMv7 `0x6E404`, ARMv6 `0x6FBFC`). Its signed byte+1 is2, passed unchanged to `Manager::playBgm(2)`. The command handler returns synchronously and does not set a wait state. This confirms a playback request only; whether Manager performs a new audible transition depends on its existing-track/availability/guard logic.

Command3 is opcode2 `sentenceScript` (ARMv7 `0x6F5FC`, ARMv6 `0x70E20`). The handler ignores the supplied string pointer and all 18 payload bytes. It increments Script+0x10C itself, then reads Game+0xA7E4. For this Story section the selector is0; it checks Game+0xA7E0 for final stage index9. Section4 is stage index3, so it does not enter the final-stage/`isOwnOnlyAlive()`/`toEndingProcess()` branch. It returns0 synchronously.

Because the handler has already incremented Script+0x10C, the shared ScriptFunc postamble increments it a second time (ARMv7 postamble `0x73B94–0x73BC0`, ARMv6 `0x753D8–0x75404`). When command3 begins at index3, the two increments move the cursor to5. Command4 at index4 (`waitScript(15)`) is therefore skipped, and command5 (`ScriptFuncEnd`) is the next command dispatched. The encoded15 does not mean that event0 executes a30-pass wait.

### 7.4 Complete ordinary-path control flow

```text
command0: group2 bit10 clear?
  true  -> target2 -> command2 BGM2 -> command3 sentenceScript
  false -> command1 configures skip target5 -> command2 BGM2 -> command3 sentenceScript
                                                     |
                                  command3 double-increments cursor
                                                     v
                                   command4 wait15 is bypassed
                                                     v
                                   command5 ScriptFuncEnd
```

If the optional skip action is actually consumed while destination5 is configured, it jumps directly to command5 and bypasses commands2–4; the body alone does not establish that the action is invoked. Without that separate action, both condition paths reach command2, then command3 and command5. Event0 itself does not mutate group2 bit10.

Paired handlers used: ifScript V7/V6 `0x737AC/0x74FF4`; ConditionCheck `0x73408/0x74C50`; EventFlag `0x700C4/0x718FC`; skipGotoScript `0x6E198/0x6F994`; bgmPlayScript `0x6E404/0x6FBFC`; sentenceScript `0x6F5FC/0x70E20`; ScriptFuncEnd `0x70D00/0x7252C`.

**Confirmed:** all six records are decoded and hash-verified. Event0 checks group2 bit10, optionally configures skip5, requests BGM2, then synchronously executes sentenceScript. At Story stage index3 the sentence handler does not take the final-stage branch; its own cursor increment plus the common postamble skips command4 waitScript(15), then command5 ends the event.

**Open:** runtime entry value of group2 bit10; whether skip is actually invoked; actual BGM2 playback outcome; localized or authored meaning of the ignored sentence payload; whether event0 executes in a live stage3 session.

## 8. Event1 — 37-command deferred type1 startup body

Event1 is the type1 record at descriptor section offset `0x193B` / file offset `0x5D73`. Section5 proves that EventDataInit stores pending index1 in Script+0x118 and Story stage-YAS completion calls RunStartScript to reserve it behind the already-active type0 event0.

### 8.1 Exact original strings and wire records

The nested string vector begins at section offset `0x195B` and ends at `0x1A1F`. The concatenated native strings contain159 bytes and hash to `11e600070ec5d692ef810c0058fcdc40aebf7c75909b67e2999034741c887996`, matching the event directory in §3. `Native string` below is marker+payload; `Wire` additionally includes the signed payload-length byte.

| Idx | Wire | Native string | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0A 02` | `25 01 00 02 00 0A 02` | Opcode37 ifScript, category1, target2; condition group2 bit10 expected clear. |
| 1 | `23 03 01 00 24` | `23 01 00 24` | Opcode35 skipGotoScript, permission1, skip target36. |
| 2 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 3 | `1C 01 0A` | `1C 0A` | Opcode28 waitScript(10) =20 wait-update passes. |
| 4 | `18 06 02 00 00 08 00 01` | `18 02 00 00 08 00 01` | Opcode18 effectScript; selector at string+2 is0 (ignored because <=9); no effect and no state18 wait. |
| 5 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 6 | `12 0B 00 0B 02 02 02 12 00 00 00 01 00` | `12 00 0B 02 02 02 12 00 00 00 01 00` | Opcode18 effectScript selector11, mode2, signed STATE_DATA index2, wait flag1; play selected state's head-base YAS animation and wait for completion. |
| 7 | `13 01 00` | `13 00` | Opcode19 has no dedicated handler; shared cursor advance. |
| 8 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 9 | `20 01 22` | `20 22` | Opcode32 sePlayScript selector34 → Manager::playSe(22), non-looping request. |
| 10 | `1C 01 1E` | `1C 1E` | waitScript(30) =60 passes. |
| 11 | `00 06 01 A9 00 0A 01 01` | `00 01 A9 00 0A 01 01` | messageScript → `addEventText(0,1,1,0)`. |
| 12 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 13 | `00 06 02 1F 01 16 01 02` | `00 02 1F 01 16 01 02` | messageScript → `addEventText(1,2,2,22)`. |
| 14 | `1C 01 0F` | `1C 0F` | waitScript(15) =30 passes. |
| 15 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 16 | `18 06 00 00 00 08 00 01` | `18 00 00 00 08 00 01` | Opcode18 effectScript selector0; ignored/no effect/no wait. |
| 17 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 18 | `12 0B 00 0B 02 02 00 09 00 00 00 01 00` | `12 00 0B 02 02 00 09 00 00 00 01 00` | Opcode18 effectScript selector11, mode2, signed STATE_DATA index0, wait flag1; play selected state's head-base YAS animation and wait for completion. |
| 19 | `13 01 00` | `13 00` | Opcode19 has no dedicated handler; shared cursor advance. |
| 20 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 21 | `00 06 03 A9 00 03 01 03` | `00 03 A9 00 03 01 03` | messageScript → `addEventText(0,3,3,3)`. |
| 22 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 23 | `00 06 04 1F 01 14 01 04` | `00 04 1F 01 14 01 04` | messageScript → `addEventText(1,4,4,20)`. |
| 24 | `1C 01 0A` | `1C 0A` | waitScript(10) =20 passes. |
| 25 | `00 06 05 A9 00 00 01 03` | `00 05 A9 00 00 01 03` | messageScript → `addEventText(0,5,3,0)`. |
| 26 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 27 | `00 06 06 1F 01 14 01 04` | `00 06 1F 01 14 01 04` | messageScript → `addEventText(1,6,4,20)`. |
| 28 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 29 | `00 06 07 A9 00 00 01 03` | `00 07 A9 00 00 01 03` | messageScript → `addEventText(0,7,3,0)`. |
| 30 | `1C 01 05` | `1C 05` | waitScript(5) =10 passes. |
| 31 | `00 06 08 1F 01 14 01 04` | `00 08 1F 01 14 01 04` | messageScript → `addEventText(1,8,4,20)`. |
| 32 | `1C 01 0F` | `1C 0F` | waitScript(15) =30 passes. |
| 33 | `00 06 09 5B 02 00 01 00` | `00 09 5B 02 00 01 00` | messageScript → `addEventText(2,9,0,0)`. |
| 34 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | Opcode30 bgmFadeScript gate byte+1=0; immediate no-op, no Manager::playBgm call. |
| 35 | `04 04 02 00 0A 01` | `04 02 00 0A 01` | Opcode4 flagScript: EventFlag group2, bit10, operation1 (set); group2 save path copies the updated words to SaveData::Skip and calls save(). |
| 36 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd; finishes the deferred startup function. |

### 8.2 Condition, skip target and one-time group2 bit

Command0 payload `00 0A 02` is category1 EventFlag test: group2 bit10, expected clear. ifScript stores target−1 only when true, and the common cursor postamble then lands at target2. If bit10 is clear, command1 is bypassed. If bit10 is already set, execution falls through to command1, which sets `Script+0x11C=36`; this enables a later explicit `Script::skip()` to jump to command36, but command1 itself does not jump.

With no separate skip action, both paths execute the same presentation body and reach command35. That command sets group2 bit10 using EventFlag operation1. The group2 mutation tail copies the updated group2 words to `SaveData::Skip` and calls `save()`. Thus the normal-completion path persists bit10 set; a skip action taken at the configured target36 bypasses command35 and does not itself set the bit.

Event0 uses the same group2 bit10 but does not mutate it. The two startup scripts therefore share a gate: event0 conditionally configures skip5, event1 conditionally configures skip36, and normal event1 completion is the script in this pair that sets/saves bit10. This establishes only the native bit/skip relation; no authored name or narrative meaning is assigned to bit10.

### 8.3 Effect, sound, message and wait behavior

Commands4 and16 have effect selector0 at string offset+2. The paired effectScript handlers immediately ignore selectors<=9, so the remaining bytes in those two short strings are not interpreted as a target or wait flag; neither command starts an effect nor sets Script state18.

Commands6 and18 use effect selector11 with mode2. The signed state indices are2 and0 respectively. Mode2 resolves `STATE_DATA[state]+0x04` as that state's head-base index, reads the selected BASE_DATA record's hit-test origin, converts it through `Game::toLocalPoint`, sets the shared Script-owned YAS animation at +0x7C0 visible and plays it. The command's +10 wait flag is1, so effectScript stores Script state18 and yields. EventCtrl's EffectFunc updates that animation; `updateBasePointEffect()` clears state18 when `yas::Animation::isPlayEnd()` becomes true. These are animation-completion waits, not fixed-duration waits. The note does not assign an unavailable resource/display name to the YAS animation.

Command9 selector34 maps through the native 35-entry sePlay selector table to `Manager::playSe(22)`. Manager selects the shared SoundEffect at index22, applies configured volume and calls `SoundEffect::play(false)` (non-looping). This confirms a sound request, not observed audibility or a localized sound name.

There are nine opcode0 EventText submissions. Native argument order is `addEventText(cmd[+3], cmd[+1], signed(cmd[+6]), cmd[+4])`; the exact tuples are retained in the table and are not given localized text labels. messageScript sets Script+0x110=0, increments the command cursor by one and returns1, yielding after each submission; it does not take the common cursor postamble increment.

There are fourteen opcode28 waits. Their encoded values sum to145, so their stored total is290 Script/EventCtrl wait-update passes. This count excludes the two independent state18 YAS completion gates. These are native update passes, not seconds or proven rendered frames.

Command34 is opcode30 with gate byte+1=0; the native handler acts only when that byte equals1, so this record makes no BGM request and does not perform a gradual fade. Command35 is the only flag mutation in this startup body. There are no opcode31 direct BGM play commands, no tone/flash commands and no `gameEndScript` result writer.

### 8.4 Native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| waitScript | `0x6DA08` | `0x6F204` |
| effectScript | `0x72E64` | `0x746A0` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| sePlayScript | `0x6E27C` | `0x6FA74` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| ConditionCheck | `0x73408` | `0x74C50` |
| EventFlag | `0x700C4` | `0x718FC` |
| EffectFunc | `0x733A8` | `0x74B30` |
| updateBasePointEffect | `0x7080C` | `0x7203C` |

The paired ARMv6/ARMv7 handlers use the same command offsets and branch/cursor behavior, the same selector11/mode2 state lookup, the same +10 wait flag, and the same EffectFunc animation-completion release.

**Confirmed:** all37 native strings are decoded and hash-verified. The first condition tests group2 bit10; when already set it configures skip36. Without a skip action the body emits nine numeric EventText records, waits at fourteen fixed waitScript sites (290 Script update passes total), plays the STATE_DATA[2] and STATE_DATA[0] head-base YAS animations with state18 completion waits, requests non-looping SoundEffect index22, performs no-op effect selector0 and inactive BGM fade records, then sets/saves group2 bit10 and ends at command36.

**Open:** initial group2 bit10 value in SaveData::Skip; whether skip is actually requested; runtime STATE_DATA[2]/[0] head-base indices and animation resource availability; SoundEffect22 audibility; localized EventText text; actual stage3 live execution and authored/story meaning.

## 9. Event2 — 25-command selector3 / SetBattle owner-pair `{1,3}` body

Event2 is type4 at descriptor file offset `0x5E57`, raw +18..+20=`03 01 03`. Section6.1 proves its native caller route: `SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` after selected BASE_DATA/ARMY_DATA owners differ. Selector3 requires both descriptor owner bytes to match either caller argument (or sentinel5 wildcard) and `isBattled(third,fourth)==false`. Event2's required unordered caller values are `{1,3}` (actual owner IDs `{0,2}`). The event body below is reached only if the caller and outer EventCheck admission gates pass.

### 9.1 Exact original strings and wire records

Nested stream section offsets: start `0x1A3F`, exclusive end `0x1ABA`; count25. The 98 concatenated marker+payload bytes hash to `7c3be36bbe81740b57ca1a55babc068cd7e7decf45b8821868b10672316b81ba`, matching §3. Wire bytes include the signed-length byte, which is not part of the native string hash.

| Idx | Wire record hex | Native string hex | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0B 02` | `25 01 00 02 00 0B 02` | Opcode37 ifScript, category1, target2; group2 bit11 expected clear. |
| 1 | `23 03 01 00 18` | `23 01 00 18` | Opcode35 skipGotoScript permission1, future skip destination24. |
| 2 | `29 00` | `29` | Opcode41 shared cursor advance. |
| 3 | `1C 01 07` | `1C 07` | Opcode28 waitScript(7)=14 update passes. |
| 4 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Opcode22 toneScript: black tone-in, direction1, duration8, maximum alpha128, wait flag1. |
| 5 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 6 | `20 01 20` | `20 20` | Opcode32 sePlayScript selector32→Manager::playSe(19). |
| 7 | `1C 01 1E` | `1C 1E` | waitScript(30)=60 passes. |
| 8 | `20 01 1C` | `20 1C` | Opcode32 selector28→Manager::playSe(20). |
| 9 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Opcode21 flashScript: RGB input(255,255,255)→stored RGB(127,127,127), duration4 EventCtrl passes, alpha128. |
| 10 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 11 | `20 01 0A` | `20 0A` | Opcode32 selector10→Manager::playSe(8). |
| 12 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Second flashScript: stored RGBA(127,127,127,128), duration4 EventCtrl passes. |
| 13 | `1C 01 0F` | `1C 0F` | waitScript(15)=30 passes. |
| 14 | `00 06 0A A9 00 0A 01 01` | `00 0A A9 00 0A 01 01` | messageScript→`addEventText(0,10,1,10)`. |
| 15 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 16 | `00 06 0B 1F 01 00 01 03` | `00 0B 1F 01 00 01 03` | messageScript→`addEventText(1,11,3,0)`. |
| 17 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 18 | `00 06 0C A9 00 0B 01 01` | `00 0C A9 00 0B 01 01` | messageScript→`addEventText(0,12,1,11)`. |
| 19 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 20 | `00 06 0D 1F 01 00 01 03` | `00 0D 1F 01 00 01 03` | messageScript→`addEventText(1,13,3,0)`. |
| 21 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 22 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Opcode22 toneScript direction0 black tone-out, duration8, maximum alpha128, wait1. |
| 23 | `04 04 02 00 0B 01` | `04 02 00 0B 01` | Opcode4 flagScript: set group2 bit11 (operation1); copies group2 words to SaveData::Skip and calls save(). |
| 24 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd. |

### 9.2 Condition, branch and one-time skip behavior

Command0 payload `00 0B 02` tests EventFlag(group2, bit11, flopCheck=3) against expected clear. If bit11 is clear, the condition is true, ifScript stores target−1 and the shared cursor increment resumes at command2, bypassing command1. If bit11 is already set, execution falls through to command1, which sets `Script+0x11C=24` as an optional future skip destination. This does not jump immediately; a separate `Script::skip()` action is required to consume it.

Without a separate skip action, both condition paths run the same presentation body and reach command23. That final flagScript sets group2 bit11 with EventFlag operation1; the group2 mutation tail persists the updated group2 words to SaveData::Skip and invokes save(). An actual user/system skip would go directly to command24 and bypass the final bit set. Event2 itself does not clear or reset bit11.

### 9.3 Tone, SE, flash, EventText and wait timing

Commands4 and22 form a black tone-in/out pair. ToneScript argument bytes+3..+5 are RGB `(0,0,0)`, +6 maximum alpha128, +7 wait flag1; direction1 fades the black overlay in, direction0 fades it out. Each tone occupies Script state22 until ToneFunc releases it after eight ToneFunc update calls.

The three non-looping sound requests are command selectors32,28,10, which map through the native 35-entry sePlay selector table to SoundEffect indices19,20,8 respectively. `Manager::playSe()` calls `SoundEffect::play(false)`. This establishes requests only, not captured audible playback or resource names.

Each flash command has input RGB `(255,255,255)`. `flashScript` halves the first three channels before storage, so the actual Script RGBA is `(127,127,127,128)`. Byte+4=1 is shifted left2, producing a four-EventCtrl-update countdown. DrawEventCtrl's full-screen 320×480 fillRect is emitted on odd countdown values; the countdown/state21 release proceeds independently from an opcode28 wait. The following waitScript(10) gives 20 Script wait-update passes while the short flash countdown expires. The second flash is followed by waitScript(15), likewise much longer than its four-count flash.

There are nine opcode28 waits; encoded values sum97 and therefore total194 Script/EventCtrl wait-update passes. There are four EventText calls with exact numeric tuples `(0,10,1,10)`, `(1,11,3,0)`, `(0,12,1,11)`, `(1,13,3,0)`. Message labels/speaker strings are unresolved. messageScript sets state0, increments the command cursor once and yields; the command record's EventText arguments are not a duration.

There are no BGM commands, no effectScript commands and no gameEnd result writer. The event finishes with a group2 one-time flag update and ScriptFuncEnd.

### 9.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| waitScript | `0x6DA08` | `0x6F204` |
| toneScript | `0x6D990` | `0x6F18C` |
| sePlayScript | `0x6E27C` | `0x6FA74` |
| flashScript | `0x6D92C` | `0x6F128` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| ConditionCheck | `0x73408` | `0x74C50` |
| EventFlag | `0x700C4` | `0x718FC` |

**Confirmed:** all25 commands hash-match the original section4 event2 directory. The body tests group2 bit11, optionally configures skip24, runs tone-in/3 non-looping SE requests/2 four-update flashes/4 numeric EventText records/tone-out, then sets and saves group2 bit11 and ends. The nine fixed waits sum194 Script wait-update passes; two tone states are completion-gated at eight ToneFunc calls.

**Open:** runtime initial bit11 and skip action; whether SetBattle receives owner pair `{1,3}` and isBattled=false in a live stage3 run; actual audio/flash rendering; localized text and authored purpose of bit11.

## 10. Event4 — 31-command selector3 / SetBattle owner-pair `{1,2}` body

Event4 is the type4 descriptor at section offset `0x1BB9`, file offset `0x5FF1`, raw +18..+20=`03 01 02`. Section6.1 proves its native caller route: `Scene::Game::SetBattle(BASE_DATA&,int)` issues `EventCheck(4,3,armyOwner+1,baseOwner+1)` after selected BASE_DATA/ARMY_DATA owners differ. Selector3 requires both descriptor owner bytes to match either caller argument (or sentinel5 wildcard) and `isBattled(third,fourth)==false`. Event4's required unordered caller values are `{1,2}` (actual owner IDs `{0,1}`), distinct from event2's `{1,3}` pair.

### 10.1 Exact original strings and wire records

Nested stream section offsets: start `0x1BD9`, exclusive end `0x1C75`; count31. Concatenated marker+payload length is `0x9C` (156 bytes), with SHA-256 `bb284712fa8cdcf9085fdf48a0e4171c71d0868313719fb69c23daa276efecd0`, matching the event directory in §3. Wire records below include signed-length bytes; native strings exclude those length bytes.

| Idx | Wire record hex | Native string hex | Decode |
|---:|---|---|---|
| 0 | `25 06 01 00 02 00 0C 02` | `25 01 00 02 00 0C 02` | Opcode37 ifScript, category1, target2; group2 bit12 expected clear. |
| 1 | `23 03 01 00 1E` | `23 01 00 1E` | Opcode35 skipGotoScript permission1, future skip destination30. |
| 2 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 3 | `1C 01 07` | `1C 07` | Opcode28 waitScript(7)=14 wait-update passes. |
| 4 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Opcode22 toneScript: black tone-in, direction1, duration8 ToneFunc calls, max alpha128, wait flag1. |
| 5 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 Script/EventCtrl passes. |
| 6 | `20 01 20` | `20 20` | Opcode32 sePlayScript selector32→Manager::playSe(19). |
| 7 | `1C 01 1E` | `1C 1E` | waitScript(30)=60 passes. |
| 8 | `20 01 0A` | `20 0A` | Opcode32 selector10→Manager::playSe(8). |
| 9 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Opcode21 flashScript: input RGB(255,255,255)→stored RGB(127,127,127), duration4 EventCtrl passes, alpha128. |
| 10 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 11 | `20 01 0A` | `20 0A` | Opcode32 selector10→Manager::playSe(8). |
| 12 | `15 05 FF FF FF 01 80` | `15 FF FF FF 01 80` | Second flashScript: stored RGBA(127,127,127,128), duration4 EventCtrl passes. |
| 13 | `1C 01 0F` | `1C 0F` | waitScript(15)=30 passes. |
| 14 | `00 06 0E A9 00 13 01 05` | `00 0E A9 00 13 01 05` | messageScript→`addEventText(0,14,5,19)`. |
| 15 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 16 | `00 06 0F 1F 01 03 01 03` | `00 0F 1F 01 03 01 03` | messageScript→`addEventText(1,15,3,3)`. |
| 17 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 18 | `00 06 10 A9 00 0F 01 05` | `00 10 A9 00 0F 01 05` | messageScript→`addEventText(0,16,5,15)`. |
| 19 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 20 | `00 06 11 1F 01 00 01 03` | `00 11 1F 01 00 01 03` | messageScript→`addEventText(1,17,3,0)`. |
| 21 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 22 | `00 06 12 A9 00 0F 01 05` | `00 12 A9 00 0F 01 05` | messageScript→`addEventText(0,18,5,15)`. |
| 23 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 24 | `00 06 13 1F 01 02 01 03` | `00 13 1F 01 02 01 03` | messageScript→`addEventText(1,19,3,2)`. |
| 25 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 26 | `00 06 14 A9 00 13 01 05` | `00 14 A9 00 13 01 05` | messageScript→`addEventText(0,20,5,19)`. |
| 27 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 28 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Opcode22 toneScript direction0 black tone-out, duration8, max alpha128, wait flag1. |
| 29 | `04 04 02 00 0C 01` | `04 02 00 0C 01` | Opcode4 flagScript: set group2 bit12, operation1; group2 save path copies updated words to SaveData::Skip and calls save(). |
| 30 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd. |

### 10.2 Condition, skip and persistent group2 flag

Command0 payload `00 0C 02` is category1 EventFlag test: group2 bit12, expected clear. When bit12 is clear, ifScript stores target−1 and the common cursor postamble resumes at command2, bypassing skip configuration. When bit12 is already set, the condition is false and command1 stores absolute skip destination30 in Script+0x11C. That write only enables a later `Script::skip()` action; it does not jump immediately.

Without a separate skip action, both condition paths execute commands2–29. Command29 sets group2 bit12 (EventFlag operation1); the group2 mutation tail copies the updated words to SaveData::Skip and calls save(). Therefore normal completion leaves bit12 set/persisted. If a separate skip action consumes destination30, it jumps to ScriptFuncEnd and bypasses command29; the skip action itself does not mutate the flag.

Event4's one-time bit is group2 bit12. It is distinct from event2's group2 bit11 despite both bodies using the same selector3 caller family and sharing the tone/SE/flash presentation shape. No authored name is assigned to either flag.

### 10.3 Tone, SE, flash, EventText and wait behavior

Commands4 and28 are a black tone-in/out pair. ToneScript arguments +3..+5 are RGB `(0,0,0)`, +6 is maximum alpha128, +7 is wait flag1; direction1 fades the overlay in and direction0 fades it out. Each command enters Script state22 and ToneFunc releases the wait after eight ToneFunc update calls. Tone-in remains active at max alpha until tone-out disables it after its own eight calls.

The three non-looping sound requests are selectors32,10,10, mapping to Manager::playSe indices19,8,8. The Manager path applies configured volume and calls `SoundEffect::play(false)`; actual audibility/resource display names are not captured.

Both flash strings have input RGB `(255,255,255)`. flashScript halves the first three channels, so the actual stored/drawn color is RGBA `(127,127,127,128)`. Byte+4=1 shifts left2 to a four-EventCtrl-update countdown. DrawEventCtrl's full-screen 320×480 fillRect is emitted on odd countdown values; the state21 countdown and rendering run alongside the following waitScript(10/15) countdowns, which are longer than four passes. Do not equate these counters to milliseconds or rendered frame counts without a separate scheduling proof.

There are twelve opcode28 waits. Their encoded values sum112, hence 224 Script/EventCtrl wait-update passes. Two tone commands are separate completion-gated waits of eight ToneFunc update calls each; two flash countdowns are four EventCtrl passes each.

The seven opcode0 EventText tuples are `(0,14,5,19)`, `(1,15,3,3)`, `(0,16,5,15)`, `(1,17,3,0)`, `(0,18,5,15)`, `(1,19,3,2)`, `(0,20,5,19)`. They remain numeric; localized text and story/speaker names are not assigned.

There are no BGM commands, no effectScript records and no game-end result writer in this body. After the final tone-out, it sets/saves group2 bit12 and calls ScriptFuncEnd.

### 10.4 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| skipGotoScript | `0x6E198` | `0x6F994` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| waitScript | `0x6DA08` | `0x6F204` |
| toneScript | `0x6D990` | `0x6F18C` |
| sePlayScript | `0x6E27C` | `0x6FA74` |
| flashScript | `0x6D92C` | `0x6F128` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| ConditionCheck | `0x73408` | `0x74C50` |
| EventFlag | `0x700C4` | `0x718FC` |

**Confirmed:** all31 native command strings from the original resource are accounted for; concatenated body length156 and hash match §3. The 25-command selector3 event2 and 31-command selector3 event4 share the same SetBattle family but use different owner pairs and different EventText/SE payloads. Event4 uses group2 bit12, three SE requests, two gray four-update flashes, seven EventText records, 12 waits totaling224 Script update passes, and a final persistent group2 bit set.

**Open:** live SetBattle owner pair `{1,2}` and `isBattled==false` at caller time; initial group2 bit12 and whether skip is consumed; actual sound/flash rendering; localized EventText text and authored purpose of bit12.

## 11. Event3 — 41-command selector4 / SetGameEnd state2 body

Event3 is the type4 descriptor at section offset `0x1ABA`, file offset `0x5EF2`, raw +18..+20=`04 02 00`. Section6.2 proves the selector4 caller: `Scene::Game::SetGameEnd()` issues `EventCheck(4,4,2,0)` for state2 after its Game+0xA7EC bit/completion/GetSoldier(state)==0 gates. Selector4 compares descriptor signed byte +19 to caller argument3; byte +20 is unused. The caller does not make the nested command graph unconditional; outer `hasWinner()`/queue admission still applies.

### 11.1 Exact original strings and wire records

Nested stream section offsets: start `0x1ADA`, exclusive end `0x1BB9`; count41. Concatenated marker+payload length is182 bytes and SHA-256 is `f7b4d15ba7c33a1edc723cb86855d43125b6e1c849ae94a4e028ecce9bc007c5`, matching §3. Wire records include the signed-length byte, excluded from the native string hash.

| Idx | Wire record hex | Native string hex | Decode |
|---:|---|---|---|
| 0 | `29 00` | `29` | Opcode41, shared cursor advance. |
| 1 | `1C 01 0F` | `1C 0F` | Opcode28 waitScript(15)=30 wait-update passes. |
| 2 | `25 06 01 00 06 00 06 80` | `25 01 00 06 00 06 80` | Opcode37 ifScript, category1, target6; group0 bit6 expected set. |
| 3 | `00 06 2D 1F 01 0C 01 01` | `00 2D 1F 01 0C 01 01` | messageScript→`addEventText(1,45,1,12)`. |
| 4 | `04 04 00 00 07 01` | `04 00 00 07 01` | Opcode4 flagScript: set group0 bit7, operation1. |
| 5 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd; terminates the short branch when group0 bit6 is clear. |
| 6 | `29 00` | `29` | Opcode41 shared cursor advance. |
| 7 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 8 | `00 06 1E 5B 02 00 01 00` | `00 1E 5B 02 00 01 00` | messageScript→`addEventText(2,30,0,0)`. |
| 9 | `1E 04 00 01 00 1E` | `1E 00 01 00 1E` | Opcode30 bgmFadeScript gate byte+1=0; no Manager::playBgm call. |
| 10 | `25 06 01 00 0C 00 0D 02` | `25 01 00 0C 00 0D 02` | Opcode37 ifScript, category1, target12; group2 bit13 expected clear. |
| 11 | `23 03 01 00 27` | `23 01 00 27` | Opcode35 skipGotoScript permission1, future skip target39. |
| 12 | `1F 01 02` | `1F 02` | Opcode31 bgmPlayScript; request Manager::playBgm(2). |
| 13 | `16 07 01 08 00 00 00 80 01` | `16 01 08 00 00 00 80 01` | Opcode22 toneScript: black tone-in, direction1, duration8 ToneFunc calls, max alpha128, wait flag1. |
| 14 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 15 | `00 06 15 A9 00 0A 01 01` | `00 15 A9 00 0A 01 01` | messageScript→`addEventText(0,21,1,10)`. |
| 16 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 17 | `00 06 16 1F 01 16 01 06` | `00 16 1F 01 16 01 06` | messageScript→`addEventText(1,22,6,22)`. |
| 18 | `1C 01 0A` | `1C 0A` | waitScript(10)=20 passes. |
| 19 | `00 06 17 A9 00 0A 01 01` | `00 17 A9 00 0A 01 01` | messageScript→`addEventText(0,23,1,10)`. |
| 20 | `1C 01 14` | `1C 14` | waitScript(20)=40 passes. |
| 21 | `00 06 18 1F 01 17 01 07` | `00 18 1F 01 17 01 07` | messageScript→`addEventText(1,24,7,23)`. |
| 22 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 23 | `00 06 19 A9 00 0F 01 05` | `00 19 A9 00 0F 01 05` | messageScript→`addEventText(0,25,5,15)`. |
| 24 | `1E 04 00 01 00 1E` | `1E 00 01 00 1E` | Opcode30 bgmFadeScript gate0; no Manager::playBgm call. |
| 25 | `00 06 1A 1F 01 14 01 04` | `00 1A 1F 01 14 01 04` | messageScript→`addEventText(1,26,4,20)`. |
| 26 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 27 | `00 06 1B A9 00 02 01 03` | `00 1B A9 00 02 01 03` | messageScript→`addEventText(0,27,3,2)`. |
| 28 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 29 | `00 06 1C 1F 01 14 01 04` | `00 1C 1F 01 14 01 04` | messageScript→`addEventText(1,28,4,20)`. |
| 30 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 31 | `00 06 1D A9 00 00 01 03` | `00 1D A9 00 00 01 03` | messageScript→`addEventText(0,29,3,0)`. |
| 32 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 33 | `00 06 21 1F 01 14 01 04` | `00 21 1F 01 14 01 04` | messageScript→`addEventText(1,33,4,20)`. |
| 34 | `1C 01 05` | `1C 05` | waitScript(5)=10 passes. |
| 35 | `00 06 22 A9 00 00 01 03` | `00 22 A9 00 00 01 03` | messageScript→`addEventText(0,34,3,0)`. |
| 36 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | Opcode30 bgmFadeScript gate0; no Manager::playBgm call. |
| 37 | `16 07 00 08 00 00 00 80 01` | `16 00 08 00 00 00 80 01` | Opcode22 toneScript: black tone-out, direction0, duration8, max alpha128, wait flag1. |
| 38 | `04 04 02 00 0D 01` | `04 02 00 0D 01` | Opcode4 flagScript: set group2 bit13, operation1; group2 save path copies words to SaveData::Skip and calls save(). |
| 39 | `28 01 00` | `28 00` | Opcode40 gameEndScript, numeric result0; writes Game+0xA850=0 and clears the entire Script stack. |
| 40 | `2A 00` | `2A` | Opcode42 ScriptFuncEnd; unreachable in ordinary completion because command39 returns1 and clears the stack. |

### 11.2 Two early gates and complete control-flow graph

Command2 checks category1 payload `00 06 80`: group0 bit6 expected set. If bit6 is set, ifScript branches directly to command6, bypassing commands3–5. If bit6 is clear, execution falls through to command3, submits `EventText(1,45,1,12)`, sets group0 bit7 at command4, and terminates the event immediately at command5 ScriptFuncEnd. The short branch does not execute the later stage2 state2 presentation/result body.

On the long branch, command10 checks category1 payload `00 0D 02`: group2 bit13 expected clear. If clear, it branches directly to command12 and bypasses command11. If already set, command11 configures optional skip destination39 in Script+0x11C. This is not an immediate goto: only a separate `Script::skip()` action consumes it. If that optional skip occurs, it lands at command39 gameEnd result0, bypassing the remaining presentation and the bit13 set. Without a skip action, normal execution continues through command38, which sets/saves bit13, then command39.

All branch targets are forward. There are no gotoScript records or backward edges in this 41-command body. The control-flow graph is:

```text
0 advance -> 1 wait30 -> 2: group0 bit6 set?
                         false -> 3 EventText -> 4 set group0 bit7 -> 5 ScriptFuncEnd
                         true  -> 6 advance -> 7 wait20 -> 8 EventText -> 9 inactive BGM fade
                                   -> 10: group2 bit13 clear?
                                          true  -> 12 BGM2 request
                                          false -> 11 configure optional skip target39 -> 12
                                   -> 13..37 presentation/messages/waits/tone-out
                                   -> 38 set/save group2 bit13
                                   -> 39 gameEnd result0
```

### 11.3 Message, BGM, tone and flag side effects

There are thirteen opcode0 EventText submissions. Native argument order is `addEventText(cmd[+3],cmd[+1],signed(cmd[+6]),cmd[+4])`; all thirteen numeric tuples are preserved in §11.1. No localized string, speaker name or narrative label is assigned.

The long path has twelve opcode28 waits with encoded values `15,10,10,5,10,20,5,5,5,5,5,5`. Their sum is100, hence200 Script/EventCtrl wait-update passes. The short branch executes only command1 waitScript(15), i.e.30 wait-update passes, before its terminal command5. These are native update passes, not seconds or proven rendered frames.

Command13/37 form a black tone-in/out pair: RGB `(0,0,0)`, maximum alpha128, wait flag1, duration8 ToneFunc update calls per fade. Tone-in leaves the black overlay active at maximum alpha until command37 fades it out and ToneFunc disables it. The tone state22 completion waits are separate from the opcode28 wait totals.

Commands9,24,36 are opcode30 `bgmFadeScript` records whose gate byte+1 is0. The native handler acts only when that signed byte equals1; all three records return immediately and make no BGM call. Command12 alone requests `Manager::playBgm(2)` through opcode31. The actual transition remains subject to Manager's already-selected-track/availability guard.

Command4 sets group0 bit7. Command38 sets group2 bit13; this group2 mutation copies the 16 EventFlag words into SaveData::Skip and invokes save(). The two flag writes have different native persistence behavior: group0 bit7 does not use the group2-specific EventFlag save tail.

### 11.4 Terminal result behavior and paired native handlers

Command39 is opcode40 with signed byte+1=0. `gameEndScript` stores numeric value0 to Game+0xA850, calls ScriptStackClear, and returns1. The dispatcher exits the current ScriptFunc immediately; it does not apply the common command-index increment. ScriptStackClear clears all 16 saved script entries and active/control/pending fields. Thus command40 ScriptFuncEnd is unreachable on the normal long path and is not required for completion. The handler alone does not establish a player-facing win/loss label for numeric result0.

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| shared cursor advance | `0x73BB8` | `0x753FC` |
| waitScript | `0x6DA08` | `0x6F204` |
| toneScript | `0x6D990` | `0x6F18C` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| bgmPlayScript | `0x6E404` | `0x6FBFC` |
| flagScript | `0x701FC` | `0x71A34` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |
| ConditionCheck | `0x73408` | `0x74C50` |
| EventFlag | `0x700C4` | `0x718FC` |

The paired ARMv6/ARMv7 implementations use the same category1 bit/group/expected-state encoding, the same target−1 plus common cursor increment, the same EventText argument offsets, the same tone fields, the same exact-one bgmFade gate, and the same opcode40 numeric-result/stack-clear behavior.

**Confirmed:** all41 nested strings are decoded and hash-verified. Command2 creates a short group0 bit6-clear branch that queues EventText and sets group0 bit7 before ScriptFuncEnd. The long bit6-set branch checks group2 bit13, optionally enables skip39 if the bit is already set, requests BGM2, presents 13 numeric EventText records with two black tone phases and fixed waits, sets/saves bit13, then ends with gameEnd result0. The trailing ScriptFuncEnd is unreachable after opcode40 clears ScriptStack.

**Open:** runtime entry values of group0 bit6/bit7 and group2 bit13; whether optional skip is consumed; actual SetGameEnd state2 gate and result consumer; actual BGM/tone rendering and localized EventText; player-facing meaning of bits and numeric result0.

## 12. Event5 — four-command selector4 / SetGameEnd state0 terminal body

Event5 is the type4 descriptor at section offset `0x1C75`, file offset `0x60AD`, raw +18..+20=`04 00 00`. Section6.2 proves the selector4 caller route: SetGameEnd state0 issues `EventCheck(4,4,0,0)` after the Game+0xA7EC state0 bit, unset completion flag and `GetSoldier(0)==0` gates.

### 12.1 Exact original strings and wire records

Nested stream section offsets: start `0x1C95`, exclusive end `0x1CA9`; count4. Concatenated marker+payload length is16 bytes; SHA-256 `0bba125bb078cf36819a8945f889a275acbf195d95474bcecd0aedcf5a7d0467`, matching §3.

| Idx | Wire record hex | Native string hex | Decode |
|---:|---|---|---|
| 0 | `1C 01 0A` | `1C 0A` | Opcode28 waitScript(10)=20 Script/EventCtrl wait-update passes. |
| 1 | `00 06 1F 5B 02 00 01 00` | `00 1F 5B 02 00 01 00` | Opcode0 messageScript→`addEventText(2,31,0,0)`. |
| 2 | `1E 04 00 01 00 14` | `1E 00 01 00 14` | Opcode30 bgmFadeScript, gate byte+1=0; immediate no-op, no Manager::playBgm call. |
| 3 | `28 01 02` | `28 02` | Opcode40 gameEndScript, signed result2; writes Game+0xA850=2, clears the Script stack and returns1. |

### 12.2 Terminal behavior

The body is linear and has no conditional branch or skip configuration. Command0 yields for 20 Script/EventCtrl wait-update passes. Command1 submits exactly `addEventText(2,31,0,0)` and yields through messageScript's own state0/cursor path. Command2 is a no-op because opcode30 only calls Manager::playBgm when signed byte+1 equals1; here it is zero.

Command3 is opcode40 `gameEndScript` (ARMv7 `0x6E7B0`, ARMv6 `0x6FFA8`). Its signed byte+1 is2, so the exact numeric result stored at Game+0xA850 is2. The handler then calls ScriptStackClear, clearing the 16 saved script entries and active/control/pending fields, and returns1. The dispatcher exits the current ScriptFunc immediately. There is no fifth record and no explicit opcode42 ScriptFuncEnd.

The native handler proves only that result selector2 is stored and that the Game's winner/result field becomes non-sentinel. It does not by itself establish the user-facing result label, final-scene meaning or whether a particular Story session reaches this SetGameEnd state0 gate.

### 12.3 Paired native handlers

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| waitScript | `0x6DA08` | `0x6F204` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| bgmFadeScript | `0x6E428` | `0x6FC20` |
| gameEndScript | `0x6E7B0` | `0x6FFA8` |
| ScriptStackClear | `0x6E68C` | `0x6FE84` |

**Confirmed:** all four command records are decoded and hash-verified. Event5 waits20 update passes, submits numeric EventText `(2,31,0,0)`, executes an inactive BGM-fade record, then writes numeric result2 to Game+0xA850 and clears the Script stack. No explicit ScriptFuncEnd follows.

**Open:** live state0 SetGameEnd gate values; actual EventText rendering; player-facing meaning of result2; whether the event is reached during a live Story stage3 run.

## 13. Event7 — 41-command selector4 / SetGameEnd state1 body

Event7 is the type4 descriptor at section offset `0x1E94`, file offset `0x62CC`, raw +18..+20=`04 01 00`. Section6.2 proves the selector4 caller route: `Scene::Game::SetGameEnd()` issues `EventCheck(4,4,1,0)` for state1 after its Game+0xA7EC bit/completion/GetSoldier(1)==0 gates. Selector4 compares descriptor signed byte +19 to caller argument3; byte +20 is unused.

### 13.1 Original body identity and exact differences from event3/state2

- Nested stream section offsets: start `0x1EB4`, exclusive end `0x1F93`; count41.
- Concatenated marker+payload byte count:182; SHA-256 `37d57d907177199664b23a8fb5a6d96f612f1963cd1cd1cac5e084a6cb287c33`, matching the event directory in §3.
- A direct comparison against event3's original native strings (event3 hash `f7b4d15b...bc007c5`) proves commands6–40 are byte-for-byte identical. The two 41-command streams differ at exactly three command indices: 2, 3 and4. This is a raw comparison of native marker+payload bytes, not a conclusion based only on shared opcode pattern.

| Idx | Event7 wire record | Event7 native string | Difference from event3/state2 |
|---:|---|---|---|
| 0 | `29 00` | `29` | Identical. |
| 1 | `1C 01 0F` | `1C 0F` | Identical waitScript(15)=30 passes. |
| 2 | `25 06 01 00 06 00 07 80` | `25 01 00 06 00 07 80` | ifScript category1 target6; group0 bit7 expected set. Event3 checks group0 bit6. |
| 3 | `00 06 2C 1F 01 11 01 05` | `00 2C 1F 01 11 01 05` | messageScript→`addEventText(1,44,5,17)`. Event3 instead submits `(1,45,1,12)`. |
| 4 | `04 04 00 00 06 01` | `04 00 00 06 01` | flagScript sets group0 bit6 (operation1). Event3 sets group0 bit7. |
| 5 | `2A 00` | `2A` | ScriptFuncEnd; ends the short branch when group0 bit7 is clear. Identical terminal opcode to event3's short branch. |

### 13.2 Short branch and shared long branch

Command2 condition payload is `00 07 80`: category1 tests EventFlag(group0, bit7, flopCheck=3) against expected state1. If bit7 is clear, the condition is false and execution falls through to command3, submits `EventText(1,44,5,17)`, sets group0 bit6 at command4, and ends immediately at command5 ScriptFuncEnd. That path executes only the initial waitScript(15)=30 update passes and does not run the remaining 35 commands.

If group0 bit7 is already set, ifScript stores target−1 and the common cursor increment resumes at command6, bypassing commands3–5. From command6 through command40, every native command string is identical to event3/state2's corresponding index6–40. Therefore the long-branch control flow and all its effects are the ones already enumerated in §11.1–§11.4, without assuming that event7 merely shares the same general shape.

On the shared long branch, command10 tests group2 bit13 expected clear. If clear, it branches directly to command12; if set, command11 configures optional skip target39. The separate skip action is required to consume that target. Without a skip action, the shared long body requests BGM2, performs black tone-in/out and the same 13 numeric EventText submissions, then sets/saves group2 bit13 and executes gameEndScript result0 at command39. Opcode40 clears ScriptStack and returns1, so command40 ScriptFuncEnd is unreachable on normal long-branch completion.

### 13.3 Complete behavior and state changes

- **Short path (`group0 bit7 == 0`):** wait30 update passes → `addEventText(1,44,5,17)` → set group0 bit6 → ScriptFuncEnd. It does not set group0 bit7 or group2 bit13.
- **Long path (`group0 bit7 == 1`, with no explicit skip):** executes commands6–40 identical to event3/state2. It includes the shared group2 bit13 conditional/optional skip, BGM2 request, black tone-in/out, 13 EventText submissions, twelve waitScript commands totaling200 wait-update passes, inactive bgmFade records, set/save group2 bit13, then gameEnd result0.
- **Optional skip:** only configured at command11 when group2 bit13 was already set. If `Script::skip()` consumes it, the cursor moves directly to command39, so the script writes result0 and clears ScriptStack without running the remaining long-branch presentation or command38's group2 set. Bit13 was already set on that skip-enabled path.

Event7's changed group0 pair is the inverse of event3's changed pair: its short branch tests bit7 and sets bit6. The long branch's group2 bit13 behavior, messages, wait values, tone, BGM gate and numeric result are byte-identical to event3. No player-facing name or authored relationship is inferred from this data.

### 13.4 Paired native handler verification

All opcodes used in event7 are the same handlers used by event3 (§11.4): ifScript V7/V6 `0x737AC/0x74FF4`; shared advance `0x73BB8/0x753FC`; waitScript `0x6DA08/0x6F204`; messageScript `0x6F6E0/0x70F0C`; flagScript `0x701FC/0x71A34`; ScriptFuncEnd `0x70D00/0x7252C`; ConditionCheck `0x73408/0x74C50`; EventFlag `0x700C4/0x718FC`; and all handlers in event3's shared command range6–40 (tone, bgmFade, bgmPlay and gameEnd) have the paired ARMv6/ARMv7 addresses recorded in §11.4.

**Confirmed:** all41 event7 records are accounted for; body hash matches the directory. Only commands2–4 differ from event3/state2. The state1 short branch tests group0 bit7, submits `EventText(1,44,5,17)`, sets group0 bit6 and ends. When bit7 is set, commands6–40 are byte-identical to event3's long branch, including its bit13/skip gate, wait total200, tone/BGM/EventText sequence, persisted group2 bit13 and numeric game-end result0.

**Open:** runtime entry values of group0 bit6/bit7 and group2 bit13; actual SetGameEnd state1 gate; whether optional skip is consumed; actual BGM/tone/text outcome; and player-facing meaning of result0 and the flag pair.

## 14. Event6 — 65-command selector5 / SetBaseUser owner-change graph

Event6 is the type4 descriptor at section offset `0x1CA9`, file offset `0x60E1`, raw +18..+20=`05 04 00`. Section6.3 proves its caller: `SetBaseUser(int x,int y,newOwner)` reaches `EventCheck(4,5,newOwner,0)` after coordinate/range validation, after the selected BASE_DATA row passes the leading -1 sentinel guard, and only when its existing owner differs from `newOwner`. Selector5 reads descriptor signed byte +19 only; value4 is the wildcard.

### 14.1 Native stream integrity and opcode inventory

- Nested stream section offsets: start `0x1CC9`, exclusive end `0x1E94`; count65.
- Concatenated marker+payload bytes:394; SHA-256 `80964938d8ec6e02bf972d09d223c5f392174f113975bda7d1b267fdd7906a5f`, matching the event directory in §3.
- The 65 strings have this opcode inventory: 15 ifScript, 11 gotoScript, 8 shared cursor advances, 12 toneScript, 6 messageScript, 12 flagScript, one ScriptFuncEnd. There are no waitScript, effectScript, flashScript, SoundEffect or BGM commands.

### 14.2 Complete native command list

All strings below are marker+payload with the signed-length wire byte excluded. The descriptor's native-string hash covers their concatenation.

| Idx | Native string hex | Decode / operands |
|---:|---|---|
| 0 | `29` | Opcode41 shared cursor advance. |
| 1 | `25 00 00 40 01 00 00 04 00 00 00 00 00 0A` | Opcode37 ifScript category0, target64; GetExpressionVariable(type1,arg0)=neutral-base count; operator4 with literal10, native B<=A order ⇒ neutral count>=10. |
| 2 | `29` | Opcode41 shared advance. |
| 3 | `25 01 00 0C 00 00 80` | Opcode37 category1 target12; group0 bit0 expected set. |
| 4 | `25 00 00 06 01 00 03 04 00 00 00 00 00 17` | Opcode37 category0 target6; type1 arg3=state2 base count; operator4/literal23 ⇒ count>=23. |
| 5 | `26 00 0C` | Opcode38 gotoScript target12. |
| 6 | `16 01 06 00 00 00 80 01` | Tone-in: direction1, duration6, RGB(0,0,0), max alpha128, wait1. |
| 7 | `00 73 A9 00 0B 01 01` | messageScript→`addEventText(0,115,1,11)`. |
| 8 | `16 00 06 00 00 00 80 01` | Tone-out: direction0, duration6, RGB(0,0,0), max alpha128, wait1. |
| 9 | `04 00 00 00 01` | flagScript: set group0 bit0. |
| 10 | `04 00 00 03 00` | flagScript: clear group0 bit3. |
| 11 | `26 00 3F` | gotoScript target63; exits action branch A. |
| 12 | `29` | Opcode41 shared advance. |
| 13 | `25 01 00 17 00 06 80` | ifScript category1 target23; group0 bit6 expected set. |
| 14 | `25 01 00 17 00 01 80` | ifScript category1 target23; group0 bit1 expected set. |
| 15 | `25 00 00 11 01 00 02 04 00 00 00 00 00 17` | ifScript category0 target17; type1 arg2=state1 base count; operator4/literal23 ⇒ count>=23. |
| 16 | `26 00 17` | gotoScript target23. |
| 17 | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128/wait1. |
| 18 | `00 78 A9 00 0F 01 05` | messageScript→`addEventText(0,120,5,15)`. |
| 19 | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128/wait1. |
| 20 | `04 00 00 01 01` | flagScript: set group0 bit1. |
| 21 | `04 00 00 04 00` | flagScript: clear group0 bit4. |
| 22 | `26 00 3F` | gotoScript target63; exits action branch B. |
| 23 | `29` | Opcode41 shared advance. |
| 24 | `25 01 00 2B 00 02 80` | ifScript category1 target43; group0 bit2 expected set. |
| 25 | `25 00 00 1B 01 00 01 04 00 00 00 00 00 17` | ifScript category0 target27; type1 arg1=state0 base count; operator4/literal23 ⇒ count>=23. |
| 26 | `26 00 2B` | gotoScript target43. |
| 27 | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128/wait1. |
| 28 | `00 69 A9 00 01 01 03` | messageScript→`addEventText(0,105,3,1)`. |
| 29 | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128/wait1. |
| 30 | `04 00 00 02 01` | flagScript: set group0 bit2. |
| 31 | `04 00 00 05 00` | flagScript: clear group0 bit5. |
| 32 | `26 00 3F` | gotoScript target63; exits action branch C. |
| 33 | `29` | Opcode41 shared advance. |
| 34 | `25 01 00 2B 00 05 80` | ifScript category1 target43; group0 bit5 expected set. |
| 35 | `25 00 00 25 01 00 03 05 00 00 00 00 00 05` | ifScript category0 target37; type1 arg3=state2 base count; operator5/literal5 ⇒ count<=5. |
| 36 | `26 00 2B` | gotoScript target43. |
| 37 | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128/wait1. |
| 38 | `00 75 A9 00 0C 01 01` | messageScript→`addEventText(0,117,1,12)`. |
| 39 | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128/wait1. |
| 40 | `04 00 00 00 00` | flagScript: clear group0 bit0. |
| 41 | `04 00 00 03 01` | flagScript: set group0 bit3. |
| 42 | `26 00 3F` | gotoScript target63; exits action branch D. |
| 43 | `29` | Opcode41 shared advance. |
| 44 | `25 01 00 36 00 06 80` | ifScript category1 target54; group0 bit6 expected set. |
| 45 | `25 01 00 36 00 04 80` | ifScript category1 target54; group0 bit4 expected set. |
| 46 | `25 00 00 30 01 00 02 05 00 00 00 00 00 05` | ifScript category0 target48; type1 arg2=state1 base count; operator5/literal5 ⇒ count<=5. |
| 47 | `26 00 36` | gotoScript target54. |
| 48 | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128/wait1. |
| 49 | `00 7A A9 00 11 01 05` | messageScript→`addEventText(0,122,5,17)`. |
| 50 | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128/wait1. |
| 51 | `04 00 00 01 00` | flagScript: clear group0 bit1. |
| 52 | `04 00 00 04 01` | flagScript: set group0 bit4. |
| 53 | `26 00 3F` | gotoScript target63; exits action branch E. |
| 54 | `29` | Opcode41 shared advance. |
| 55 | `25 01 00 3F 00 05 80` | ifScript category1 target63; group0 bit5 expected set. |
| 56 | `25 00 00 3A 01 00 01 05 00 00 00 00 00 05` | ifScript category0 target58; type1 arg1=state0 base count; operator5/literal5 ⇒ count<=5. |
| 57 | `26 00 3F` | gotoScript target63. |
| 58 | `16 01 06 00 00 00 80 01` | Tone-in, duration6, black RGB/max alpha128/wait1. |
| 59 | `00 6B A9 00 02 01 03` | messageScript→`addEventText(0,107,3,2)`. |
| 60 | `16 00 06 00 00 00 80 01` | Tone-out, duration6, black RGB/max alpha128/wait1. |
| 61 | `04 00 00 02 00` | flagScript: clear group0 bit2. |
| 62 | `04 00 00 05 01` | flagScript: set group0 bit5. |
| 63 | `29` | Opcode41 shared advance. |
| 64 | `2A` | Opcode42 ScriptFuncEnd. |

### 14.3 Native predicates and complete branch order

The category0 comparisons use ConditionCheck operand order B op A: the second/literal operand is compared against the first GetExpressionVariable result. Type1 argument0 is neutral-base count; arguments1,2,3 are base counts for states0,1,2 respectively. Thus operator4/literal23 means count>=23; operator5/literal5 means count<=5.

Command1 is a global short-circuit: neutral-base count>=10 branches directly to command64 ScriptFuncEnd. When the neutral count is below10, the remaining groups are checked in order:

| Group | Marker guards (a set bit skips this branch) | Count predicate | Selected state | Action body | Flag transition | Exit |
|---|---|---|---:|---|---|---|
| A / high | group0 bit0 must be clear | baseCount(state2)>=23 | 2 | commands6–10 | set bit0; clear bit3 | goto63 |
| B / high | group0 bits6 and1 must both be clear | baseCount(state1)>=23 | 1 | commands17–21 | set bit1; clear bit4 | goto63 |
| C / high | group0 bit2 must be clear | baseCount(state0)>=23 | 0 | commands27–31 | set bit2; clear bit5 | goto63 |
| D / low | group0 bit5 must be clear | baseCount(state2)<=5 | 2 | commands37–41 | clear bit0; set bit3 | goto63 |
| E / low | group0 bits6 and4 must both be clear | baseCount(state1)<=5 | 1 | commands48–52 | clear bit1; set bit4 | goto63 |
| F / low | group0 bit5 must be clear | baseCount(state0)<=5 | 0 | commands58–62 | clear bit2; set bit5 | fall through63 |

Each ifScript false edge uses the paired gotoScript to skip to the next group. A successful body exits to command63, so **at most one** of the six presentation bodies runs on a single event invocation. If no body qualifies, execution reaches command63 directly and ends at command64. All 26 conditional/unconditional branch edges are forward; there are no loops or back-edges.

The group0 flag pairs are complementary high/low markers:
- state2: high sets bit0 and clears bit3; low clears bit0 and sets bit3;
- state1: high sets bit1 and clears bit4; low clears bit1 and sets bit4;
- state0: high sets bit2 and clears bit5; low clears bit2 and sets bit5.

The extra bit6 guard is present in both state1 groups and is not changed by any of these six bodies. Preserve this cross-group guard as raw native behavior; no semantic label is assigned to it.

### 14.4 Presentation, native timing and persistence

Each selected body performs exactly tone-in → one numeric EventText submission → tone-out → two group0 flag mutations. All twelve tone strings use RGB `(0,0,0)`, maximum alpha128, duration6 ToneFunc update calls and wait flag1. Direction1 fades the black overlay in; direction0 fades it out and disables it after the sixth ToneFunc update. Because each chosen body has one pair, a single event invocation reaches at most twelve ToneFunc calls. No fixed opcode28 wait, flash, SoundEffect or BGM command exists in this event.

The six possible EventText tuples are `(0,115,1,11)`, `(0,120,5,15)`, `(0,105,3,1)`, `(0,117,1,12)`, `(0,122,5,17)`, and `(0,107,3,2)`. They correspond to state2 high, state1 high, state0 high, state2 low, state1 low, state0 low respectively. No localized names/speaker strings are assigned.

All mutations in this body target group0. They do not use the group2-specific EventFlag→SaveData::Skip copy/save tail; do not claim these marker-pair updates are persisted by that path. The current native evidence proves the Script EventFlag mutations only.

### 14.5 Paired native handler verification

| Handler | ARMv7 | ARMv6 |
|---|---:|---:|
| ifScript | `0x737AC` | `0x74FF4` |
| gotoScript | `0x6E138` | `0x6F934` |
| toneScript | `0x6D990` | `0x6F18C` |
| messageScript | `0x6F6E0` | `0x70F0C` |
| flagScript | `0x701FC` | `0x71A34` |
| GetExpressionVariable | `0x70240` | `0x71A78` |
| ConditionCheck | `0x73408` | `0x74C50` |
| EventFlag | `0x700C4` | `0x718FC` |
| ScriptFuncEnd | `0x70D00` | `0x7252C` |

Both architecture slices use the same expression operands, B-op-A numeric comparison order, EventFlag group0 checks/writes, branch target−1 plus shared cursor increment, tone RGB/alpha/wait fields and EventText argument offsets. Exact branch/cursor handling is described in the generic shared notes.

**Confirmed:** all65 native strings are accounted for and the concatenated length/hash match §3. neutralBaseCount>=10 ends early. Otherwise six ordered state/count predicates (state2/1/0 high>=23, then state2/1/0 low<=5) select at most one tone/EventText/tone action; each action exchanges one group0 high/low marker pair and jumps to the common ScriptFuncEnd. The graph has 26 forward branch edges and no cycles. There are no fixed waits, SE, BGM, flash or effectScript commands.

**Open:** live neutral/state base counts and group0 markers; actual SetBaseUser owner-change occurrences; which branch is selected at runtime; actual tone rendering and EventText content; authored meanings/persistence of group0 marker pairs.
