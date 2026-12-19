# freemap.dat section24 — native selector1 caller trace

Date: 2026-12-19

## Source identity

- Original freemap.dat SHA-256: 791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089.
- One-based section24 / zero-based index23.
- File bounds: [0x2EA00,0x31355); size0x2955.
- Section SHA-256: 5a9d1533ac24e5f3e6d7fc6ff7f1d93e9c9ef3c01fbf0e3adef266cf9c91dc6.
- Structural directory, all eight descriptors and nested body hashes are in FREEMAP_SECTION24_STRUCTURAL_NOTES.md.

## Event0 descriptor — exact selector1 sentinel

- Descriptor section offset 0x19B9; absolute file offset 0x303B9.
- Exact30 bytes:
  00 04 09 00 01 01 00 00 00 00 00 00 00 00 00 00 00 00 01 27 0F 00 00 00 00 00 00 00 00 00.
- Event type byte+1 = 4.
- Rectangle bytes +2..+5 = (9,0,1,1); appearance +6=0.
- Selector byte+18 = 1.
- Signed BE16 at +19..+20 = 0x270F. This is the shared selector1 unconditional wildcard sentinel.
- Nested body begins at section offset0x19D9 / file0x303D9; 344 commands; body ends at section0x24A3 / file0x30EA3. Wire bytes2762; native command-string bytes2418; native SHA-256 94ca254fa7c85bca6097d5c5d3896a32d16dd71217c927edd339637dce64aeaf.

## Paired ARMv6/ARMv7 caller — Scene::Game::turnEnd

The type4 selector1 branch in Script::CheckExtraEvent is:
- ARMv7 branch address 0x6F8B0;
- ARMv6 branch address 0x710E0.

It reads the signed BE16 word at descriptor+19..+20 using FileManager::GetBuffTo2Byte. It returns true immediately when the word is0x270F; otherwise it compares the word for equality with Game::getTurnCount(), which reads Game+0xA7F8. The third EventCheck argument is not used by this selector1 branch. Selector0 is separate and compares signed descriptor byte+19 with EventCheck argument3.

Both executable slices show that Scene::Game::turnEnd() calls:
- EventCheck(eventType=4, selector=1, argument3=0, argument4=0);
- ARMv7 call setup 0x1D540–0x1D550, call site0x1D550;
- ARMv6 setup 0x1E1DC–0x1E1F0, call site0x1E1F0.

This call occurs before turnEnd increments Game+0xA7F8. The ordinary selector1 branch would therefore compare against the pre-increment turn count, but section24 event0's0x270F sentinel bypasses that comparison. Therefore any turnEnd invocation reaches this descriptor's selector predicate, independently of the current numeric turn count, provided the event is scanned and the common EventCheck continuation permits reservation.

## Reservation order and execution boundary

After CheckExtraEvent returns true, Script::EventCheck applies Game::hasWinner(). If a winner already exists, it does not reserve the event. Otherwise it calls ReserveScript(eventIndex=0).

ReserveScript is conditional on Script+0x108:
- if no script is active (+0x108==-1), it directly initializes this as the active script (+0x10C=0, +0x110=-1, +0x11C=-1, +0x108=0);
- if a script is active, it scans the sixteen slots at Script+0xC8 and writes event index0 into the first -1 slot. This queue path has no duplicate-index guard;
- if the active event exists and all sixteen slots are occupied, its separate fallback path applies.

The reservation does not execute the 344-command body inline in turnEnd. Normal Script/EventCtrl processing dispatches it later. The exact active/queue branch and whether a turnEnd call occurred during a live match are runtime questions.

## Confirmed / inferred / open

**Confirmed:** event0 descriptor bytes and exact +19..+20 sentinel0x270F; selector1 CheckExtraEvent semantics in both slices; only described turnEnd call tuple and call PCs; turnEnd checks before turn-counter increment; common hasWinner gate; ReserveScript direct-active vs queue behavior; event0 body size/bounds/native hash.

**Inferred only:** because the descriptor uses the unconditional sentinel, this event is eligible for reservation at every turnEnd while the event list is loaded, if the common winner gate passes. It is not proof that the body actually ran in a particular playthrough or that duplicate reservations were present.

**Open:** whether turnEnd reaches the event in a particular process/match; winner state at that call; active Script+0x108 and queue occupancy; actual 344-command branch path, messages, effects and terminal result; player-facing Map ID.

## Next bounded native task

Decode all344 original section24 event0 wire/native command records directly from freemap.dat, replay the cursor to0x24A3, map every ifScript/goto branch and command handler in paired ARMv6/ARMv7, and retain every source asymmetry. Do not copy adjacent-section event bodies or infer the displayed Map ID.
