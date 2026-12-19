# freemap.dat section25 — structural checkpoint

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section25 / zero-based index24.
- File bounds: [0x31355,0x33776); size 0x2421 (9,249 bytes).
- Section SHA-256: a7781a9ca0f6767aca56699ae5e6799718d9bfde851be4a3143539554a8dadb7.

## Confirmed native-format directory

| Item | Value |
|---|---:|
| Dimension factors | 30 × 21 |
| Product | 630 |
| dataEnd / control offset | 0x0F73 |
| Raw control byte | 0x0C (mode0, 12-entry prefix) |
| Prefix payload start | 0x0F74 |
| Prefix entries | 12 |
| Cursor table start | 0x0FEC |
| First signed-BE16 delta | +26 |
| Chained signed-BE16 reads | 256 |
| Cursor / event-count offset | 0x1C4C |
| Event-count byte file offset | 0x32FA1 |
| Event count | 17 |
| Last consumed section offset | 0x2421 |
| Trailing bytes | 0 |

The 12 prefix entries are length-prefixed CP932 values:

| Index | Section offset | Raw bytes | Decoded entry |
|---:|---:|---|---|
| 0 | 0x0F74 | empty | empty |
| 1 | 0x0F75 | 83 41 83 89 83 93 | アラン |
| 2 | 0x0F7C | 83 66 83 42 81 5B 83 93 | ディーン |
| 3 | 0x0F85 | 83 4E 83 8D 81 5B 83 68 8F AB 8C 52 | クロード将軍 |
| 4 | 0x0F92 | 83 94 83 42 83 49 83 89 | ヴィオラ |
| 5 | 0x0F9B | 83 5F 83 82 83 93 | ダモン |
| 6 | 0x0FA2 | 83 54 83 4C | サキ |
| 7 | 0x0FA7 | 83 5B 83 8B 83 4D 83 45 83 58 | ゼルギウス |
| 8 | 0x0FB2 | 83 86 83 8A 83 45 83 58 8E 6D 8A AF | ユリウス士官 |
| 9 | 0x0FBF | 83 77 83 8B 83 78 83 8B 83 67 8E 6D 8A AF | ヘルベルト士官 |
| 10 | 0x0FCE | 83 54 83 93 83 66 83 42 83 41 8E 51 96 64 | サンディア参謀 |
| 11 | 0x0FDD | 83 74 83 8D 83 58 83 67 95 94 91 E0 92 B7 | フロスト部隊長 |

## Event descriptors and nested command bounds

| Event | Descriptor offset | File offset | Type (+1) | Selector (+18) | +19 s8 | +20 s8 | Appearance (+6) | Commands | Native body bounds | Wire | Native | Native SHA-256 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|---|
| 0 | 0x1C4D | 0x32FA2 | 4 | 4 | 0 | 0 | 0 | 7 | [0x1C6D,0x1CA1) | 52 | 45 | c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f |
| 1 | 0x1CA1 | 0x32FF6 | 4 | 4 | 2 | 0 | 0 | 16 | [0x1CC1,0x1D3F) | 126 | 110 | b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02 |
| 2 | 0x1D3F | 0x33094 | 4 | 4 | 1 | 0 | 0 | 16 | [0x1D5F,0x1DDD) | 126 | 110 | b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1 |
| 3 | 0x1DDD | 0x33132 | 4 | 4 | 3 | 0 | 0 | 16 | [0x1DFD,0x1E7B) | 126 | 110 | 2a506e37ece92d1c7405ae04f124b609138680c7f976c2be41c1510d2dd6be89 |
| 4 | 0x1E7B | 0x331D0 | 4 | 5 | 4 | 0 | 0 | 91 | [0x1E9B,0x2154) | 697 | 606 | b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc |
| 5 | 0x2154 | 0x334A9 | 2 | 4 | 4 | 0 | 0 | 7 | [0x2174,0x21A8) | 52 | 45 | a165eb73fae7ea6843d970939b264ae0a1c91e0eee7bb709454085d9215c4d46 |
| 6 | 0x21A8 | 0x334FD | 1 | 0 | 0 | 0 | 0 | 7 | [0x21C8,0x2206) | 62 | 55 | d002b51e4f8c8873725030d91426901a4559064e349ac38b1746361ff5d400e6 |
| 7 | 0x2206 | 0x3355B | 2 | 4 | 0 | 0 | 0 | 10 | [0x2226,0x2261) | 59 | 49 | 093e766653cf70a6a5cadf7e67099de01b2e1db64fc925851269a54b9af53fc1 |
| 8 | 0x2261 | 0x335B6 | 2 | 4 | 0 | 0 | 0 | 10 | [0x2281,0x22BC) | 59 | 49 | a683c8f0dfe9fe20c6dbc378c14898c548fbfcfa11712d23094908a11cbe2f26 |
| 9 | 0x22BC | 0x33611 | 2 | 4 | 0 | 0 | 0 | 10 | [0x22DC,0x2317) | 59 | 49 | 66480e6795bd99bae7c63e1d8821136025fd1f47a612f7af5eacbdc302870828 |
| 10 | 0x2317 | 0x3366C | 2 | 4 | 2 | 0 | 0 | 1 | [0x2337,0x233D) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 11 | 0x233D | 0x33692 | 2 | 4 | 3 | 0 | 0 | 1 | [0x235D,0x2363) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 12 | 0x2363 | 0x336B8 | 2 | 4 | 1 | 0 | 0 | 1 | [0x2383,0x2389) | 6 | 5 | 1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89 |
| 13 | 0x2389 | 0x336DE | 2 | 4 | 1 | 0 | 0 | 1 | [0x23A9,0x23AF) | 6 | 5 | b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792 |
| 14 | 0x23AF | 0x33704 | 2 | 4 | 1 | 0 | 0 | 1 | [0x23CF,0x23D5) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 15 | 0x23D5 | 0x3372A | 2 | 4 | 2 | 0 | 0 | 1 | [0x23F5,0x23FB) | 6 | 5 | 1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89 |
| 16 | 0x23FB | 0x33750 | 2 | 4 | 3 | 0 | 0 | 1 | [0x241B,0x2421) | 6 | 5 | b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792 |
| **Total** | | | | | | | | **197** | | **1,460** | **1,263** | |

Every descriptor has appearance byte +6 equal to zero; its IsEventAppear branch passes immediately when evaluated. The nested streams chain to the exclusive end of the next descriptor and the final cursor equals0x2421 with zero trailing bytes.

## Preliminary native-trigger grouping

- Events0–3 are type4/selector4 records whose signed +19 values are0,2,1,3 respectively. The paired SetGameEnd call chain uses EventCheck(4,4,state,0), so these records map to state0, state2, state1 and state3. Event0–3 bodies are short-to-medium scripts with7/16/16/16 commands.
- Event4 is type4/selector5, descriptor +19=4. This is the selector5 wildcard used by SetBaseUser for a valid BASE_DATA ownership change. Its body has91 commands and is the next native trace target.
- Event6 is type1 and passes the appearance gate; EventDataInit stores its index6 into Script+0x118 for later RunStartScript release.
- Events5 and7–16 are type2 records, which dispatch through CheckBaseEvent. Their external caller paths, predicates and nested bodies are not decoded by this structural checkpoint.
- No displayed Map ID is assigned from the section index.

## Comparison lead for event4 — not yet a semantic trace

Section25 event4 and section27 event1 each contain91 nested commands. An independent native-string comparison from the original freemap.dat finds82 byte-identical command strings and nine differing strings. The differing section25 command indexes are1,5,16,27,38,49,60,71,82. This is only a comparison fingerprint; the section25 event4 branch graph and native caller route still require a paired ARMv6/ARMv7 trace.

## Evidence boundary

**Confirmed from original bytes and independent bounded parser replay:** outer section bounds and hashes, 30×21 dimension factors, mode0/control0x0C prefix, 12 CP932 entry boundaries, all256 chained signed-BE16 cursor advances, event-count byte, all17 30-byte descriptors, all197 nested commands and exact stream endings with zero trailing bytes.

**Open:** SetGameEnd and SetBaseUser exact selection behavior for this section's descriptors; selector5 event4 command semantics and runtime branch selection; type2 CheckBaseEvent caller predicates and body effects; type1 event6 presentation; runtime base/turn/flag/generalId values and any player-facing meaning. No live execution is claimed.

## Next bounded native task

Trace the section25 type4 caller routes in ARMv6/ARMv7, then decode event4's91-command selector5 owner-change body directly from original bytes. Compare its nine differing strings with section27 event1 and the other 82 common strings; preserve every threshold, branch target and source asymmetry. Do not infer a displayed Map ID from section index alone.



## Final independent source replay — all17 event bodies (2026-12-19)

### Source identity and replay method

- Original archive SHA-256: a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62.
- Extracted freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- Section25 bounds [0x31355,0x33776); size0x2421; section SHA-256 a7781a9ca0f6767aca56699ae5e6799718d9bfde851be4a3143539554a8dadb7.
- Independently replayed the 17 descriptor indices in file order. For each event, started at descriptor+0x20, read each nested wire record as marker + length byte + payload, formed the native command string as marker + payload, and continued until the next descriptor offset. Every body cursor terminated exactly at its next descriptor start.
- Compared per-event command count, body bounds, wire/native lengths and native SHA-256 against the individual source rows in this structural note. No mismatch was found.

### Complete replay result

| Event | Descriptor section/file | Type | Selector | Signed +19 | +20 | Appearance +6 | Commands | Body section interval | Body file interval | Wire | Native | Native SHA-256 |
|---:|---|---:|---:|---:|---:|---:|---:|---|---|---:|---:|---|
| 0 | 0x1C4D / 0x32FA2 | 4 | 4 | 0 | 0 | 0 | 7 | [0x1C6D,0x1CA1) | [0x32FC2,0x32FF6) | 52 | 45 | c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f |
| 1 | 0x1CA1 / 0x32FF6 | 4 | 4 | 2 | 0 | 0 | 16 | [0x1CC1,0x1D3F) | [0x33016,0x33094) | 126 | 110 | b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02 |
| 2 | 0x1D3F / 0x33094 | 4 | 4 | 1 | 0 | 0 | 16 | [0x1D5F,0x1DDD) | [0x330B4,0x33132) | 126 | 110 | b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1 |
| 3 | 0x1DDD / 0x33132 | 4 | 4 | 3 | 0 | 0 | 16 | [0x1DFD,0x1E7B) | [0x33152,0x331D0) | 126 | 110 | 2a506e37ece92d1c7405ae04f124b609138680c7f976c2be41c1510d2dd6be89 |
| 4 | 0x1E7B / 0x331D0 | 4 | 5 | 4 | 0 | 0 | 91 | [0x1E9B,0x2154) | [0x331F0,0x334A9) | 697 | 606 | b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc |
| 5 | 0x2154 / 0x334A9 | 2 | 4 | 4 | 0 | 0 | 7 | [0x2174,0x21A8) | [0x334C9,0x334FD) | 52 | 45 | a165eb73fae7ea6843d970939b264ae0a1c91e0eee7bb709454085d9215c4d46 |
| 6 | 0x21A8 / 0x334FD | 1 | 0 | 0 | 0 | 0 | 7 | [0x21C8,0x2206) | [0x3351D,0x3355B) | 62 | 55 | d002b51e4f8c8873725030d91426901a4559064e349ac38b1746361ff5d400e6 |
| 7 | 0x2206 / 0x3355B | 2 | 4 | 0 | 0 | 0 | 10 | [0x2226,0x2261) | [0x3357B,0x335B6) | 59 | 49 | 093e766653cf70a6a5cadf7e67099de01b2e1db64fc925851269a54b9af53fc1 |
| 8 | 0x2261 / 0x335B6 | 2 | 4 | 0 | 0 | 0 | 10 | [0x2281,0x22BC) | [0x335D6,0x33611) | 59 | 49 | a683c8f0dfe9fe20c6dbc378c14898c548fbfcfa11712d23094908a11cbe2f26 |
| 9 | 0x22BC / 0x33611 | 2 | 4 | 0 | 0 | 0 | 10 | [0x22DC,0x2317) | [0x33631,0x3366C) | 59 | 49 | 66480e6795bd99bae7c63e1d8821136025fd1f47a612f7af5eacbdc302870828 |
| 10 | 0x2317 / 0x3366C | 2 | 4 | 2 | 0 | 0 | 1 | [0x2337,0x233D) | [0x3368C,0x33692) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 11 | 0x233D / 0x33692 | 2 | 4 | 3 | 0 | 0 | 1 | [0x235D,0x2363) | [0x336B2,0x336B8) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 12 | 0x2363 / 0x336B8 | 2 | 4 | 1 | 0 | 0 | 1 | [0x2383,0x2389) | [0x336D8,0x336DE) | 6 | 5 | 1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89 |
| 13 | 0x2389 / 0x336DE | 2 | 4 | 1 | 0 | 0 | 1 | [0x23A9,0x23AF) | [0x336FE,0x33704) | 6 | 5 | b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792 |
| 14 | 0x23AF / 0x33704 | 2 | 4 | 1 | 0 | 0 | 1 | [0x23CF,0x23D5) | [0x33724,0x3372A) | 6 | 5 | d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b |
| 15 | 0x23D5 / 0x3372A | 2 | 4 | 2 | 0 | 0 | 1 | [0x23F5,0x23FB) | [0x3374A,0x33750) | 6 | 5 | 1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89 |
| 16 | 0x23FB / 0x33750 | 2 | 4 | 3 | 0 | 0 | 1 | [0x241B,0x2421) | [0x33770,0x33776) | 6 | 5 | b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792 |
| **Total** | | | | | | | **197** | | | **1,460** | **1,263** | |

The 17 body streams account for exactly197 nested commands,1,460 wire bytes and1,263 native command-string bytes. The last body ends at section offset0x2421, which equals the section size exactly: there are zero unconsumed bytes inside section25. Every descriptor appearance byte +6 is zero, and every section25 selector4 type2 descriptor has +20=0.

### Corpus-level cross-checks

- The exact 17 individual native SHA-256 values above match the per-event structural inventory. The type4/selector4 bodies0–3, type4/selector5 body4, type2/selector4 bodies5 and7–16, and type1 body6 are all independently replayed.
- The complete handler/caller evidence and event-specific branch/order semantics are in FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md. In particular, event1 and event2 share the GetAliveStateCount()==1 graph but select STATE_DATA[2]/bit9 versus STATE_DATA[1]/bit10; event3 uses STATE_DATA[3]/bit8 and moves the set-bit command after the true-branch messageScript; that ordering difference is preserved.
- Section25 is now **statically decoded and source-replay closed** at the descriptor/body layer. Runtime entry/ruin flags, type2 Sally-base owner/+0x1C reachability, actual RunStartScript transition, generalId/message lookup, localized presentation, and result-selector labels remain Open. No live match execution is claimed.
