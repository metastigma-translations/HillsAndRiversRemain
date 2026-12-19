# Research status

## Current cross-stage status — 2026-12-19

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Latest verified native RE evidence checkpoint:** section24's structural directory is independently parsed from original freemap.dat: bounds `[0x2EA00,0x31355)`, size0x2955, SHA `5a9d1533…cf9c91dc6`, dimension factors18×18, mode0/control0x0C,12 CP932 entries,256 signed-BE16 cursor reads, event-count offset0x19B8/count8, and eight exact-end descriptors/zero trailing bytes. Event0 is selector1 wildcard0x270F with344 commands. Section25's17 event streams have been independently source-replay closed.

## freemap.dat section26 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section26 / zero-based index25; bounds `[0x33776,0x35A22)`, size `0x22AC`; section SHA-256 `3f9125da26fd8ffc6f563c8a2e2e3fadc2c2a29d1f63f7d7e61412bff55a6818`.
- **Directory:** 27×27; mode0/control0x0C; 12 CP932 entries at section offsets `0x1100..0x1169`; cursor table at `0x1178`, first signed-BE16 delta+26; all256 chained reads end at event-count `0x1D4C` (file `0x354C2`), count7.
- **Events:** event0 type4/selector1, signed BE16 +19..+20=`0x001D`, 9 commands; event1 type0 immediate,2 commands; event2 type4/selector4/+19=0,7 commands; event3 type4/selector4/+19=2,16 commands; event4 type4/selector4/+19=1,16 commands; event5 type1 deferred,3 commands; event6 type4/selector5/+19=4 wildcard,99 commands. Total152 commands /1,151 wire bytes /999 native bytes.
- **Exact body hashes/bounds:** event0 `[0x1D6D,0x1DAB)`, native SHA `5cb8dedccd138db037fd1a085f7e710cde864c75afd944dc735ead72bdaf5d5d`; event1 `[0x1DCB,0x1DD5)`, `00abc6af8cfe6d6816acd21b64b0182f65a10853e0c250f6b54f3f18276a871b`; event2 `[0x1DF5,0x1E29)`, `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f`; event3 `[0x1E49,0x1EC7)`, `b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02`; event4 `[0x1EE7,0x1F65)`, `b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1`; event5 `[0x1F85,0x1F93)`, `34358024259a3bbda592eeff3a909faaac88ade7b18ec5bb4edff23abe1b28a7`; event6 `[0x1FB3,0x22AC)`, `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.
- **Evidence boundary:** directory structure is Confirmed. Caller/order semantics and event body operations remain open. No Map ID is assigned by index arithmetic.
- **Next:** trace section26's selector1/4/5 callers and type0/type1 scheduling; decode event6's99-command selector5 body. Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section26 — native callers and initial event lifecycle (2026-12-19)

- **Caller matrix:** event0 type4/selector1/signedBE16 turn29 is selected by `turnEnd()` before the turn-count increment (V7 `0x1D550`, V6 `0x1E1F0`). Events2/3/4 selector4 map to SetGameEnd states0/2/1 using `(4,4,state,0)`. Event6 selector5/+19=4 wildcard is selected by SetBaseUser only for a valid BASE_DATA row with oldOwner != newOwner, with EventCheck preceding the owner store (V7 `0x2CF38`, V6 `0x2DEB0`).
- **LoadMapEvent:** after ScriptStackClear (V7 `0x741D0`, V6 `0x75A14`), ScriptInit, and before returning, descriptors reach EventDataInit. Type0 calls ReserveScript; type1 writes Script+0x118. All section26 descriptors have +6=0.
- **Corrected ReserveScript:** when Script+0x108==-1 it directly initializes active event state and sets +0x108=index (V7 `0x70C5C..0x70C80`, V6 `0x72484..0x724A8`), bypassing the queue. When an event is active, it scans 16 queue slots and writes the first -1; it has no duplicate-index guard. This corrects the previous generic description that every type0 record is queued.
- **Type0 event1:** two opcode9 commands set BASE_DATA[80] and BASE_DATA[8] base_type_index to -1. Event1 is the first appearing type0 descriptor after StackClear and therefore becomes active directly.
- **Initial data:** BASE_DATA[8] at section+0x8F / file `0x33805`: `00 FF 05 FF 12 07 FF 00 00 00 00 00 00 00`; BASE_DATA[80] at section+0x47F / file `0x33BF5`: `00 FF 05 46 FF FF 51 00 00 00 00 00 00 00`. Both start type0, owner-1, neutral soldier5.
- **Event0 turn29:** nine source commands. It restores each base_type_index to0, sets each owner to0 using opcode11, then sets each soldier count to30 using opcode10. Between the two base transitions it calls `mapReWrite` with exact pairs `(0,8)` and `(8,0)`, respectively. These pairs were decoded from command bytes +2/+3; an earlier shorthand that described both as `(8,0)` is corrected.
- **Event6 trigger and queue:** each opcode11 calls AddSoldier then SetBaseUser. Both bases are valid after their preceding opcode9 restoration and both old owners -1 differ from new owner0, so both calls invoke `EventCheck(4,5,0,0)` and match event6 wildcard4. When event0 is active, the ordinary ReserveScript path scans free queue slots without deduplication; if two entries are free, event index6 can be queued twice. This is conditional on queue capacity; no live queue state is claimed.
- **Event6 source identity:** body `[0x1FB3,0x22AC)`, file `[0x35729,0x35A22)`,99 commands,761 wire bytes,662 native bytes, SHA `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`. Exact literals: command1 neutral count>=17; commands6,18,30,42 high per-state counts>=32. Exactly five native command strings differ from section28/29; other94 are byte-identical.
- **Research:** Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.


## freemap.dat section26 event6 — complete selector5 body (2026-12-19)

- **Source stream:** section `[0x33776,0x35A22)`; descriptor index6 at `0x1F93`; command stream `[0x1FB3,0x22AC)` / file `[0x35729,0x35A22)`. Exactly99 records,761 wire bytes,662 native bytes; concatenated native SHA-256 `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.
- **Five source-specific thresholds:** command1 neutral count>=17; commands6,18,30,42 base counts for states0,3,2,1 respectively >=32. All low count predicates remain<=4. Only five command strings differ from section28 event4/section29 event5;94 are byte-identical by command index.
- **Branch behavior:** neutral>=17 jumps to cmd98; otherwise high candidates states0,3,2,1 then low candidates same order. Candidate gates require the matching entry-state and two group0 bits clear. Count-pass candidates run tone/generalMessage/tone/flag updates then jump to common cmd97/cmd98. Counts5..31 meet neither high nor low threshold.
- **Original asymmetries:** High D cmd39 entry-state index2 vs count/message state1; Low D cmd95 clears group0 bit16 rather than17 and sets bit24. Do not normalize these.
- **Research:** Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.


## Section26 nested-command count correction (2026-12-19)

The structural note previously displayed147 as the sum of all section26 event commands. Re-adding the seven descriptor counts (9+2+7+16+16+3+99) gives **152**. The1,151 wire-byte total,999 native-byte total, all individual per-event counts, command-stream hashes, exact event end offsets and zero trailing bytes remain correct. Only the arithmetic total row and cross-references were corrected.


## Active native reverse-engineering task

Trace section24 event0's type4/selector1 caller in paired ARMv6/ARMv7, then decode its344-command body directly from original freemap.dat. Preserve its signed BE16 +19..+20=0x270F wildcard semantics and every branch target. Section24 structure/bounds/eight descriptors are in docs/FREEMAP_SECTION24_STRUCTURAL_NOTES.md. Section25 is statically source-replay closed. Do not infer labels or displayed Map ID. Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase it.

## freemap.dat section25 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section25 / zero-based index24; bounds `[0x31355,0x33776)`, size `0x2421`; section SHA-256 `a7781a9ca0f6767aca56699ae5e6799718d9bfde851be4a3143539554a8dadb7`.
- **Directory:** dimension factors30×21; mode0/control0x0C;12 CP932 entries at offsets `0x0F74..0x0FDD`; cursor table begins `0x0FEC`, first signed-BE16 delta+26; all256 chained reads end at event-count `0x1C4C` (file `0x32FA1`), count17.
- **Events:** type4/selector4 events0–3 (7/16/16/16 commands), type4/selector5 event4 (+19=4 wildcard,91 commands), type2 events5 and7–16 (7/10/10/10/1/1/1/1/1/1/1 commands), type1 event6 (7 commands). All+6 appearance bytes are0. Total197 commands,1,460 wire bytes,1,263 native bytes; final cursor0x2421 with no trailing bytes.
- **Event4 source comparison:** native body SHA `b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc`; section body `[0x1E9B,0x2154)`, file `[0x331F0,0x334A9)`. It shares82/91 command strings with section27 event1; differing indexes1,5,16,27,38,49,60,71,82.
- **Next:** trace paired type4 caller paths and decode event4's91-command selector5 owner-change body. Stage0–3 remains65.4% (17/26 weighted points); structural documentation alone does not increase the score.


## freemap.dat section25 — native caller checkpoint (2026-12-19)

- **Selector4 callers:** SetGameEnd invokes EventCheck(4,4,state,0) for state0–3 after entry-bit, ruin-byte and GetSoldier==0 gates, setting Game+A810[state] to1 first. Section25 events0–3 descriptor +19 values0,2,1,3 map to state0,2,1,3 respectively. Paired selector4 call PCs V7/V6: state0 `0x15D1C/0x16830`, state1 `0x15DA0/0x168B4`, state2 `0x15E28/0x1693C`, state3 `0x15EB0/0x169C4`.
- **Selector5 caller:** SetBaseUser V7 entry/call/store `0x2CE2C/0x2CF38/0x2D120`; V6 `0x2DDA4/0x2DEB0/0x2E098`. It calls EventCheck(4,5,newOwner,0) only for a valid BASE_DATA row where oldOwner != newOwner; event4 +19=4 is selector5 wildcard.
- **Event4 source:** descriptor at section `0x1E7B` / file `0x331D0`, type4/selector5/+19=4/+20=0, appearance0, count91. Body `[0x1E9B,0x2154)` / file `[0x331F0,0x334A9)`, wire697/native606, SHA `b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc`.
- **Comparison:** 82/91 command strings are byte-identical to section27 event1. Differing indexes `[1,5,16,27,38,49,60,71,82]` encode neutral threshold11, four high thresholds21 and four low thresholds3. This is a byte comparison; full branch graph remains active.
- **Research:** Stage0–3 remains65.4% (17/26 weighted points); documentation alone does not increase the score.


## freemap.dat section25 event4 — complete selector5 body (2026-12-19)

- **Source:** section event4 body `[0x1E9B,0x2154)` / absolute file `[0x331F0,0x334A9)`,91 original wire/native records,697 wire bytes,606 native bytes; concatenated native SHA-256 `b97e3e5c6b69c5437b924992eba92f6c2e2bba6c4fee85b2a391bc2730994fbc`.
- **Thresholds:** command1 neutral>=11; commands5,16,27,38 high per-state counts>=21 for states0,3,2,1; commands49,60,71,82 low per-state counts<=3 for states0,3,2,1.
- **Branch shape:** global true→cmd90; otherwise high candidates and low candidates in state priority0,3,2,1. Two group0 conditions per candidate branch past it if a gate bit is set. Count-passing blocks run tone/generalMessage/tone/flag updates and merge through cmd89/cmd90. The event has25 ifScript,15 goto,10 shared-advance,8 generalMessage,16 tone and16 flag commands.
- **Source asymmetry:** Low D command87 clears group0 bit16 rather than bit17; preserve.
- **Comparison:** only command indexes1,5,16,27,38,49,60,71,82 differ from section27 event1;82/91 native strings are identical.
- **Evidence:** full byte table, offsets, conditions and branch targets are in `docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §4. No live branch, base count, group0 state, localized output or displayed Map ID is claimed.
- **Research:** Stage0–3 remains65.4% (17/26); documentation does not increase the score.


## freemap.dat section25 — type2 caller map (2026-12-19)

- **Caller census:** eleven eventType2 direct call sites exist in both ARM slices. SetNewHead/ComputerMoveHead/SetComputerBase use selector5; turnEnd uses selector1 at two sites; SetArmyMove and BattleFunc use selector2; SetBattle uses selector3; DamageCalculate uses selectors4,6,5 at three sites.
- **Only selector4 caller:** DamageCalculate V7 `0x2EB90`, V6 `0x2FB3C`, passes EventCheck(2,4,baseIndex,BASE_DATA[baseIndex]+0x1C). It first requires BASE_DATA owner == Game+0xA7E8 and IsSallyBase(baseIndex). It calls ItemDrop, reads +0x1C and calls EventCheck; only afterwards does it clear +0x1C and continue. The other ten call sites cannot match section25 type2 descriptors because their selector argument is not4.
- **CheckBaseEvent:** V7 `0x6FCE4`, V6 `0x7151C`; converts base index to grid center `(3*(i%10)+1,3*trunc(i/10)+1)`, tests descriptor rectangle +2..+5, then selector4 reads signed +19. Value4 is wildcard; otherwise it must equal aux; +20 is ignored.
- **Section25 descriptor match map:** base66→event5 wildcard; base38→events7/12/15 for aux0/1/2; base2→events8/14/10/11 for aux0/1/2/3; base61→events9/13/16 for aux0/1/3. No section25 records match base38 aux3 or base61 aux2. All appearances are unconditional (+6=0).
- **Next:** decode the first wildcard body, event5, seven commands. Research Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event5 — complete type2/selector4 body (2026-12-19)

- **Source:** event5 descriptor section offset `0x2154` / file `0x334A9`, type2/selector4/+19=4 wildcard; rectangle `(19,19,1,1)` maps BASE_DATA[66]; appearance+6=0. Body `[0x2174,0x21A8)` / file `[0x334C9,0x334FD)`, seven commands,52 wire bytes,45 native bytes; concatenated native SHA `a165eb73fae7ea6843d970939b264ae0a1c91e0eee7bb709454085d9215c4d46`.
- **Operations:** tone-in selector1/duration8/wait; generalMessage STATE_DATA[0] with dynamic generalId and base26; tone-out selector0/duration8/wait; set group0 bit0; wait10 (=20 Script/EventCtrl update calls); submit messageScript EventData `(2,136,0,0)`; gameEndScript signed value1 writes Game+A850 and clears the ScriptStack.
- **Evidence boundary:** command bytes, offsets, handlers and ScriptStack clearing are Confirmed. Runtime IsSallyBase gate for base66, +0x1C, generalId/localized message, result1 label and actual live execution remain Open.
- **Next:** decode event7, the rectangle/aux0 type2 script for BASE_DATA[38]. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event7 — complete type2/selector4 body (2026-12-19)

- **Source:** descriptor section offset `0x2206` / file `0x3355B`; type2/selector4, rect `(25,10,1,1)` → BASE_DATA[38], +19=0, +20=0, appearance+6=0. Body `[0x2226,0x2261)` / file `[0x3357B,0x335B6)`, ten commands,59 wire bytes,49 native bytes; SHA `093e766653cf70a6a5cadf7e67099de01b2e1db64fc925851269a54b9af53fc1`.
- **Flow:** wait10; set group0 bit2; if bit1 is set, continue, otherwise goto ScriptFuncEnd; then if bit3 is set, continue, otherwise ScriptFuncEnd. Thus bit2 is set before the two gates and remains set on either failure path.
- **Success path:** messageScript tuple `(2,137,0,0)`; wait10; generalMessage STATE_DATA[0], base11; gameEndScript(0) writes Game+A850=0 and ScriptStackClear.
- **Evidence:** full byte table, offsets and native condition targets are in the section25 native note §6. Runtime flags/branch, IsSallyBase gate, localized text and result0 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event8 — complete type2/selector4 body (2026-12-19)

- **Source:** descriptor section offset `0x2261` / file `0x335B6`; type2/selector4, rectangle `(7,1,1,1)` → BASE_DATA[2], +19=0, +20=0, appearance+6=0. Body `[0x2281,0x22BC)` / file `[0x335D6,0x33611)`, ten commands,59 wire bytes,49 native bytes; concatenated native SHA `a683c8f0dfe9fe20c6dbc378c14898c548fbfcfa11712d23094908a11cbe2f26`.
- **Flow:** wait10; set group0 bit3; if bit1 is set, continue, otherwise goto ScriptFuncEnd; then if bit2 is set continue, otherwise ScriptFuncEnd. Bit3 is set before both gates and remains set on either failure.
- **Success path:** messageScript tuple `(2,137,0,0)`; wait10; generalMessage STATE_DATA[0], base11, dynamic bytes cmd[6..12]=`[0,0,1,0,1,1,1]`; gameEndScript(0) stores Game+A850=0 and clears ScriptStack.
- **Relationship to event7:** event7 sets bit2 and gates bits1/3; event8 sets bit3 and gates bits1/2. Their successful message/result tail is the same; preserve their differing flag operands.
- **Evidence:** full ten-command table and branch graph in `docs/FREEMAP_SECTION25_NATIVE_CALLER_TRACE_NOTES.md` §7. Runtime flags, Sally eligibility, generalId, localized output and result0 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event9 — complete type2/selector4 body (2026-12-19)

- **Source:** descriptor section offset `0x22BC` / file `0x33611`; type2/selector4, rectangle `(4,19,1,1)` → BASE_DATA[61], +19=0, +20=0, appearance+6=0. Body `[0x22DC,0x2317)` / file `[0x33631,0x3366C)`, ten commands,59 wire bytes,49 native bytes; concatenated native SHA `66480e6795bd99bae7c63e1d8821136025fd1f47a612f7af5eacbdc302870828`.
- **Flow:** wait10; set group0 bit1; if bit2 set, continue, otherwise goto ScriptFuncEnd; then if bit3 set continue, otherwise ScriptFuncEnd. Bit1 is set before both gates and remains set on either failure.
- **Success path:** messageScript tuple `(2,137,0,0)`; wait10; generalMessage STATE_DATA[0], base11; gameEndScript(0) writes Game+A850=0 and clears ScriptStack.
- **Pattern:** events7/8/9 map to BASE_DATA[38]/[2]/[61], set group0 bits2/3/1 respectively, and require the other two bits. No user-facing interpretation is assigned.
- **Research:** Stage0–3 remains65.4% (17/26); no percentage change from documentation.


## freemap.dat section25 event10 — original-source flag clear (2026-12-19)

- **Source verification:** `HillsAndRiversRemain-original.zip` SHA-256 `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; extracted `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Descriptor:** section `0x2317`, file `0x3366C`; type2/selector4; rectangle `(7,1,1,1)` → BASE_DATA[2]; +19=2, +20=0, appearance+6=0.
- **Body:** section `[0x2337,0x233D)`, file `[0x3368C,0x33692)`; one six-byte wire record `04 04 00 00 03 00`; native string `04 00 00 03 00`, five bytes, SHA-256 `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`.
- **Effect:** opcode4 `flagScript` calls `EventFlag(0,3,0)`; paired ARMv7/ARMv6 `flagScript` entries `0x701FC/0x71A34`, EventFlag `0x700C4/0x718FC`. Operation0 is `flopClear`, so group0 bit3 is cleared.
- **Boundary:** static descriptor/caller match only; no live Sally-base owner, +0x1C, or group0 bit3 state is claimed. Stage0–3 remains65.4% (17/26 weighted points).


## freemap.dat section25 event11 — auxiliary3 clear-bit branch (2026-12-19)

- **Descriptor:** section `0x233D`, file `0x33692`; type2/selector4, rectangle `(7,1,1,1)` → BASE_DATA[2]; +19=3, +20=0, appearance+6=0.
- **Body:** section `[0x235D,0x2363)`, file `[0x336B2,0x336B8)`; wire `04 04 00 00 03 00`; native `04 00 00 03 00`; native SHA `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`.
- **Effect:** opcode4 → `EventFlag(0,3,0)` → `flopClear` group0 bit3. Paired ARMv7/ARMv6 handler addresses are `flagScript 0x701FC/0x71A34`, `EventFlag 0x700C4/0x718FC`.
- **Comparison:** event10 and11 share the exact body but require auxiliary2 and3 respectively. Static only; no runtime owner/IsSallyBase, +0x1C or flag state is claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event12 — auxiliary1 clear-bit2 branch (2026-12-19)

- **Descriptor:** section `0x2363`, file `0x336B8`; type2/selector4, rectangle `(25,10,1,1)` → BASE_DATA[38]; +19=1, +20=0, appearance+6=0.
- **Body:** section `[0x2383,0x2389)`, file `[0x336D8,0x336DE)`; wire `04 04 00 00 02 00`; native `04 00 00 02 00`; native SHA `1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89`.
- **Effect:** opcode4 → `EventFlag(0,2,0)` → `flopClear` group0 bit2. Paired ARMv7/ARMv6 handler addresses remain flagScript `0x701FC/0x71A34`, EventFlag `0x700C4/0x718FC`.
- **Relation:** event7 sets group0 bit2 at the same BASE_DATA[38] rectangle when auxiliary0; event12 clears it when auxiliary1. Static only; no live owner/IsSallyBase, +0x1C or flag state is claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event13 — auxiliary1 clear-bit1 branch (2026-12-19)

- **Descriptor:** section `0x2389`, file `0x336DE`; type2/selector4, rectangle `(4,19,1,1)` → BASE_DATA[61]; +19=1, +20=0, appearance+6=0.
- **Body:** section `[0x23A9,0x23AF)`, file `[0x336FE,0x33704)`; wire `04 04 00 00 01 00`; native `04 00 00 01 00`; native SHA `b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792`.
- **Effect:** opcode4 → `EventFlag(0,1,0)` → `flopClear` group0 bit1; paired ARMv7/ARMv6 `flagScript 0x701FC/0x71A34`, `EventFlag 0x700C4/0x718FC`.
- **Relation:** event9 sets bit1 at BASE_DATA[61] for auxiliary0; event13 clears it for auxiliary1. Static only; no live owner/IsSallyBase, +0x1C or flag state is claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event14 — auxiliary1 clear-bit3 branch (2026-12-19)

- **Descriptor:** section `0x23AF`, file `0x33704`; type2/selector4, rectangle `(7,1,1,1)` → BASE_DATA[2]; +19=1, +20=0, appearance+6=0.
- **Body:** section `[0x23CF,0x23D5)`, file `[0x33724,0x3372A)`; wire `04 04 00 00 03 00`; native `04 00 00 03 00`; native SHA `d0afec12a37dc429402314a8b81ea7ac000d2d10783428961c6cabc7cf588d3b`.
- **Effect:** opcode4 → `EventFlag(0,3,0)` → `flopClear` group0 bit3.
- **Comparison:** event8 sets bit3 at BASE_DATA[2]/aux0; events14/10/11 clear it for aux1/2/3 respectively. All have identical one-command body bytes; only descriptor auxiliary differs. No runtime execution or scenario label is claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event15 — auxiliary2 clear-bit2 branch (2026-12-19)

- **Descriptor:** section `0x23D5`, file `0x3372A`; type2/selector4, rectangle `(25,10,1,1)` → BASE_DATA[38]; +19=2, +20=0, appearance+6=0.
- **Body:** section `[0x23F5,0x23FB)`, file `[0x3374A,0x33750)`; wire `04 04 00 00 02 00`; native `04 00 00 02 00`; native SHA `1a1dd4d3eb8c45da4a0b93b2e6e6d1fd23f684d29f239702c3959b97c41fad89`.
- **Effect:** opcode4 → `EventFlag(0,2,0)` → `flopClear` group0 bit2.
- **Comparison:** event7 sets bit2 at BASE_DATA[38]/aux0; events12/15 clear it at aux1/2. Their bodies are identical; only descriptor auxiliary values differ. Static only; no runtime owner/IsSallyBase or +0x1C value is claimed. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event16 — auxiliary3 clear-bit1 branch and type2 corpus closure (2026-12-19)

- **Event16:** descriptor section `0x23FB`, file `0x33750`; type2/selector4, rectangle `(4,19,1,1)` → BASE_DATA[61]; +19=3. Body `[0x241B,0x2421)` / file `[0x33770,0x33776)`, wire `04 04 00 00 01 00`; native `04 00 00 01 00`; native SHA `b01cca9e4bf7d0350b3e73f385df1656a5afc36afc58bf0d3e2fde55b2655792`. Effect `EventFlag(0,1,0)` clears group0 bit1.
- **Complete type2/selector4 set:** event5 wildcard at BASE_DATA[66]; events7/12/15 at BASE_DATA[38] with aux0 set bit2, aux1/2 clear bit2; events8/10/11/14 at BASE_DATA[2] with aux0 set bit3, aux1/2/3 clear bit3; events9/13/16 at BASE_DATA[61] with aux0 set bit1, aux1/3 clear bit1. BASE_DATA[38]/aux3 and BASE_DATA[61]/aux2 have no section25 descriptors.
- **Unique caller:** DamageCalculate, with owner==active-state and IsSallyBase gates, passes `EventCheck(2,4,baseIndex,BASE_DATA[baseIndex]+0x1C)`; hasWinner must be false. No actual runtime eligibility is claimed.
- **Next:** trace type1 event6 through Script+0x118 and RunStartScript. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event6 — type1 deferred startup body (2026-12-19)

- **Source:** original archive SHA `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; extracted `freemap.dat` SHA `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Descriptor:** section `0x21A8`, file `0x334FD`, type1, appearance+6=0, selector+18=0, rest zero; exact30-byte content and body are in the section25 native note §16.
- **Scheduling:** EventDataInit V7/V6 `0x73EC4/0x75708`; conditional store to Script+0x118 `0x73F44/0x75788`. RunStartScript V7/V6 `0x70CD0/0x724FC` reads pending index, calls ReserveScript, clears +0x118 and sets +0xB48=1; it does not dispatch nested commands inline. Later EventCtrl executes the reserved body. This differs from section26 type0 immediate-active startup.
- **Body:** section `[0x21C8,0x2206)`, file `[0x3351D,0x3355B)`,7 records,62 wire bytes,55 native bytes; native SHA `d002b51e4f8c8873725030d91426901a4559064e349ac38b1746361ff5d400e6`; wire SHA `f2714f99aa7d2553a6df5c5194265e5006f742679fbf77bf631c6d025d933298`.
- **State/team operations:** opcode3/action3 commands set STATE_DATA+0 for state indices0,2,3,1 to values0,1,1,2, in that exact sequence. For each value RHS must be0..3; if old value differs, `BetrayFunc(stateIndex,RHS)` executes before the common final store; equal values skip the call but still execute the store. Paired BetrayFunc V7/V6 entries `0x2B4C8/0x2C3F4`; its branch details are in `BETRAY_FUNC_NOTES.md`. No initial team values or actual Branch A/B/Sally path is inferred from this DAT body.
- **Presentation commands:** opcode14 sets Game+A7F4 to WinInfo selector0x68; paired handler V7/V6 `0x6F0F0/0x708F4`; WarInfo::setWinRequirementsNo V7/V6 `0x8CC80/0x8E5EC`. Opcode28 wait10 is20 Script/EventCtrl update calls. Opcode0 queues EventData tuple `(2,223,0,0)`; paired handler V7/V6 `0x6F6E0/0x70F0C`. Localized WinInfo/message content and display remain Open.
- **Next:** decode section25 event0, type4/selector4, seven commands. Research Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event0 — selector4/state0 end-result body (2026-12-19)

- **Caller:** SetGameEnd state0 path calls EventCheck(4,4,0,0) only after entry bit0 set, A810[0]==0 and GetSoldier(0)==0; it sets A810[0]=1 before EventCheck. Paired PCs V7 `0x15D1C`, V6 `0x16830`.
- **Descriptor:** section `0x1C4D`, file `0x32FA2`; type4/selector4; rectangle `(0,0,1,1)`; +19=0; appearance+6=0.
- **Body:** section `[0x1C6D,0x1CA1)`, file `[0x32FC2,0x32FF6)`,7 commands,52 wire bytes,45 native bytes; native SHA `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f`; wire SHA `d30ef9eaa85124f9292012b20dad69938ab0bcc4bb251fb81df66f32983bacf3`.
- **Effects:** tone-in and tone-out, each duration8 update passes; generalMessage STATE_DATA[0], base26, first EventData arg1; group0 bit7 set; wait10 (=20 Script/EventCtrl update calls); messageScript EventData `(2,1,0,0)`; gameEndScript(1) writes Game+A850=1 and clears the ScriptStack. The seven source records/conditional generalId field values are in the section25 native note §17.
- **Evidence boundary:** static caller/body/handlers Confirmed; the entry/ruin/soldier gates, generalId, localized output, rendered tone and meaning of numeric result1 remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event1 — selector4/state2 two-path body (2026-12-19)

- **Caller:** SetGameEnd state2 calls EventCheck(4,4,2,0) after entry bit2 set, A810[2]==0 and GetSoldier(2)==0; paired PCs V7 `0x15E28`, V6 `0x1693C`.
- **Descriptor:** section `0x1CA1`, file `0x32FF6`; type4/selector4, rectangle `(0,1,1,1)`, +19=2, appearance+6=0.
- **Body:** section `[0x1CC1,0x1D3F)`, file `[0x33016,0x33094)`,16 commands,126 wire/110 native bytes; native SHA `b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02`; wire SHA `91fb2edb104da2000b0d7e3ba9dcc81481c9a9017d2359f4ecf18a32584d6146`.
- **Condition:** command0 tests GetExpressionVariable(type0,arg0)=GetAliveStateCount()==1; if true, jumps to cmd6; if false, executes commands1–5 and ScriptFuncEnd. GetAliveStateCount counts states entered by A7EC whose A810 ruin flag is false.
- **False branch:** tone-in, generalMessage(STATE_DATA[2],base26), tone-out, set group0 bit9, ScriptFuncEnd; no Game+A850 result write.
- **True branch:** shared advance at cmd6; tone-in, same state2 generalMessage, tone-out, set bit9, wait10, EventData `(2,0,0,0)`, wait10, generalMessage(STATE_DATA[0],base11), gameEndScript(0) writes Game+A850=0 and clears ScriptStack.
- **Evidence boundary:** exact source/handler mechanics Confirmed. Live entry/ruin bytes, branch taken, generalId/text, flag9 meaning and result0 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event2 — selector4/state1 two-path body (2026-12-19)

- **Caller:** SetGameEnd state1 calls EventCheck(4,4,1,0) after entry bit1 set, A810[1]==0 and GetSoldier(1)==0; paired PCs V7 `0x15DA0`, V6 `0x168B4`.
- **Descriptor:** section `0x1D3F`, file `0x33094`; type4/selector4, rectangle `(1,1,1,1)`, +19=1, appearance+6=0.
- **Body:** section `[0x1D5F,0x1DDD)`, file `[0x330B4,0x33132)`,16 commands,126 wire/110 native bytes; native SHA `b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1`; wire SHA `abdff802057e916265be755d46c9c6ccb1d6d9103122e6dcf921be60ff2668ad`.
- **Condition:** command0 tests GetAliveStateCount()==1; true branches to cmd6; false executes cmd1–5 then ScriptFuncEnd. Alive-state count requires A7EC entry bit set and A810 ruin flag clear for each counted state.
- **False branch:** tone-in, generalMessage(STATE_DATA[1],base26), tone-out, set group0 bit10, ScriptFuncEnd; no result write.
- **True branch:** shared advance at cmd6; tone-in, same state1 message, tone-out, set bit10, wait10, EventData `(2,0,0,0)`, wait10, generalMessage(STATE_DATA[0],base11), gameEndScript(0) writes Game+A850=0 and clears ScriptStack.
- **Evidence boundary:** source and handlers Confirmed; live entry/ruin flags, selected branch, general IDs, localized text, group0 bit10 meaning and result0 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 event3 — selector4/state3 two-path body (2026-12-19)

- **Caller:** SetGameEnd state3 calls EventCheck(4,4,3,0) after entry bit3 set, A810[3]==0 and GetSoldier(3)==0; paired PCs V7 `0x15EB0`, V6 `0x169C4`.
- **Descriptor:** section `0x1DDD`, file `0x33132`; type4/selector4, rectangle `(2,1,1,1)`, +19=3, appearance+6=0.
- **Body:** section `[0x1DFD,0x1E7B)`, file `[0x33152,0x331D0)`,16 commands,126 wire/110 native bytes; native SHA `2a506e37ece92d1c7405ae04f124b609138680c7f976c2be41c1510d2dd6be89`; wire SHA `ff5adb40f878b5e7abf40a61a356d257cfb6567c6f784c60c5bc40471cd63ff4`.
- **Condition:** command0 tests GetAliveStateCount()==1; true branches to cmd6; false executes first tone/generalMessage/flag block and ScriptFuncEnd.
- **False branch:** tone-in, generalMessage(STATE_DATA[3],base26), tone-out, set group0 bit8, ScriptFuncEnd; no result write.
- **True branch:** shared advance at cmd6; tone-in, generalMessage(state3/base26), tone-out, wait10, EventData `(2,0,0,0)`, set group0 bit8, wait10, generalMessage(state0/base11), gameEndScript(0) writes Game+A850=0 and clears ScriptStack.
- **Source-specific ordering:** unlike events1/2, event3 sets bit8 after the messageScript tuple on the true branch, not before wait/message. Preserve.
- **Evidence boundary:** source/handler mechanics Confirmed. Live entry/ruin state, branch, general IDs, localized text, bit8 meaning and result0 label remain Open. Stage0–3 remains65.4% (17/26).


## freemap.dat section25 — final independent source replay (2026-12-19)

- **Source:** original archive SHA `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`; extracted freemap.dat SHA `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`.
- **Replay:** all17 descriptor/body streams reparsed from descriptor+0x20, using each wire marker/length/payload. Every body reaches the next descriptor exactly; every per-event count, wire/native size and native SHA matches the structural inventory.
- **Totals:**197 nested commands,1,460 wire bytes,1,263 native command-string bytes; last cursor0x2421 equals section size; zero unconsumed section bytes. All17 appearance bytes +6 are0.
- **Scope:** type4 selectors0–3 state-end bodies0–3, type4/selector5 event4, type2/selector4 bodies event5 and7–16, type1 deferred body event6 are all statically documented. Event3's true path sets group0 bit8 after messageScript, unlike event1/2; retained.
- **Next:** begin section24 outer-boundary/directory structural trace. Stage0–3 remains65.4% (17/26).


## freemap.dat section24 — structural checkpoint (2026-12-19)

- **Source:** original freemap.dat SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section24 / zero-based index23; file bounds `[0x2EA00,0x31355)`, size0x2955; section SHA `5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6c`.
- **Directory:** dimension factors18×18; trailing-span factors18,18; control offset0x0AAB, raw0x0C (mode0);12 CP932 prefix values across groups[4,4,4]; cursor table starts0x0B24, first signed-BE16 delta+26;256 reads end at0x19B8 (file0x303B8), event count8.
- **Events:** event0 type4/selector1/+19..+20=0x270F wildcard,344 commands; events1–4 type4/selector4 states0/2/1/3,7/5/5/5 commands; event5 type4/selector5/+19=4,99 commands; event6 type4/selector7,5 commands; event7 type1 deferred,3 commands. Total473 nested commands,3,740 wire bytes,3,267 native bytes; final cursor exactly0x2955, zero section trailing bytes.
- **Next:** trace event0's paired native caller and 344-command body. No event reachability, player-facing meaning or Map ID is inferred. Stage0–3 remains65.4% (17/26).
