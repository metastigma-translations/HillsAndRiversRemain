# Paired ARMv6/ARMv7 direct-call graph

Generated from the original FAT32 Mach-O and the retained STABS function catalogue.

## Reproduction

Extract the Mach-O from the supplied source archive, create the function catalogue, and generate matching LLVM disassemblies:

```sh
python tools/inspect_macho_function_catalog.py game_macho \
  --csv FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz \
  --manifest FUNCTION_CATALOG_MANIFEST.json

llvm-objdump --macho --arch=armv6 -d game_macho > armv6.disasm.txt
llvm-objdump --macho --arch=armv7 -d game_macho > armv7.disasm.txt

python tools/inspect_macho_callgraph.py game_macho \
  --catalog FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz \
  --out-dir function_callgraph \
  --armv6-disassembly armv6.disasm.txt \
  --armv7-disassembly armv7.disasm.txt
```

The optional disassembly arguments enforce exact PC-set equality for every BL/BLX instruction between the binary scan and LLVM's independent disassembly.

## Confirmed counts

| Metric | ARMv6 | ARMv7 |
|---|---:|---:|
| STABS functions | 4,251 | 4,251 |
| Direct BL/BLX-immediate call sites resolved to project functions | 18,658 | 18,658 |
| Direct call sites resolved through `__symbol_stub4` | 6,211 | 6,211 |
| Resolved direct call sites total | 24,869 | 24,869 |
| Unique internal caller → callee edges | 8,857 | 8,857 |
| Unique caller → external stub edges | 4,438 | 4,438 |
| BLX-register indirect-call sites | 65 | 65 |
| BLX-register sites attributed to an STABS function | 64 | 64 |
| Conservative raw branch-shaped candidate words retained separately | 1 | 1 |\n| Manually confirmed literal-pool false positives | 1 | 1 |\n| Genuinely unresolved direct-BL candidates after paired audit | 0 | 0 |
| Functions with direct outgoing calls | 2,618 | 2,618 |
| Functions with direct incoming calls | 3,088 | 3,088 |

The paired edge sets and call multiplicities match exactly between ARMv6 and ARMv7 for internal edges, external stubs, and indirect caller/register groups. The combined edge summary contains 13,295 rows (8,857 internal and 4,438 external).

LLVM 17.0.0 cross-check: every scanned call-instruction PC matched the independent disassembly in both slices. Per slice, LLVM reports 24,870 BL instructions (24,869 resolved plus one unresolved candidate) and 65 BLX-register instructions, for 24,935 BL/BLX PCs; the scanner and disassembly PC sets match with zero missing and zero extra addresses.

## Final raw candidate audit — literal-pool false positives\n\nThe raw unresolved-candidate CSV contains two conservative matches, one per slice. Both are `0xEB851EB8` inside `Scene::Game::toLocalPoint(CGPoint const&) const`; each is the low word of a binary64 literal `0x3F9EB851EB851EB8 = 0.03` reached directly by a PC-relative VFP `VLDR`. Both methods have returned before the literal and the next function begins immediately after the retained STABS span. Thus the raw scanner still reports one branch-shaped word per slice, but the paired audit leaves **zero genuine unresolved direct-BL candidates**. Exact addresses, instruction words, effective-address arithmetic and source hashes are in `docs/FUNCTION_LITERAL_POOL_FALSE_POSITIVES_NOTES.md`. The raw CSV is intentionally retained unchanged as a conservative scan artifact.\n\n## Artifact outputs

The reproducible generator writes four XZ-compressed CSV files and a JSON manifest. The exact generated outputs from the original executable are also saved in the ChatGPT Library under `/ReverseEngineering/`:

- `FUNCTION_CALL_EDGES_ARMV6_ARMV7.csv.xz` — paired edge summary; 13,295 rows.
- `FUNCTION_CALL_SITES_ARMV6_ARMV7.csv.xz` — all resolved direct call sites; 49,738 rows across both slices.
- `FUNCTION_INDIRECT_CALLS_ARMV6_ARMV7.csv.xz` — BLX-register sites; 130 rows across both slices.
- `FUNCTION_UNRESOLVED_BRANCH_CANDIDATES_ARMV6_ARMV7.csv.xz` — unresolved branch-shaped words; two rows, one per slice.
- `FUNCTION_CALLGRAPH_MANIFEST.json` — counts, parity checks and source/output hashes.

All CSV headers are unique. External stub names such as `_objc_msgSend` are preserved as target symbols; demangled target fields remain empty for external symbols.

## Method and boundaries

The scanner reads the complete aligned ARM-state `__TEXT,__text` section from the Mach-O, not textual disassembly. It decodes ARM `BL`, `BLX` immediate, and `BLX` register encodings. Direct targets are resolved only when they equal a retained `N_FUN` function entry or a `__symbol_stub4` entry mapped through `LC_DYSYMTAB` indirect symbols. A target inside a function but not at its `N_FUN` entry is not promoted to a function edge. Branch-shaped words not resolved to a symbol/stub are kept in a separate conservative candidate file and excluded from call counts. The two retained source candidates are independently confirmed literal-pool data, not unresolved executable calls; see the paired false-positive note.

This is a static ARM-state direct-call graph, not a complete runtime call graph. BLX-register instructions are deliberately kept outside direct-call edges; their callsite categories and any proven target provenance are recorded in the separate indirect-call notes/manifests. The complete paired census classifies all 65 BLX-register sites per slice, but some vtable destinations remain receiver-dependent and are not guessed. Register tail transfers (`BX`), conditional non-link branches, indirect Objective-C dispatch semantics, runtime-loaded code, and data-dependent control flow are outside this direct-call graph. Source grouping and call relationships therefore remain a navigation map, not proof that every runtime dispatch path is resolved.

## Input provenance

- Source Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`
- Function catalogue SHA-256: `f5cc78d7a486f2274f44f11ef908bfc09ff3ea93f0ed4d01c7d31acbf201fd3a`


## BX register tail-transfer census

The complete ARMv6/ARMv7 BX Rm inventory is now separate from the direct BL/BLX graph. LLVM 17 confirms 814 BX PCs in ARMv6 and 802 in ARMv7 with zero scanner/disassembly mismatches. Of these, 781/769 are BX LR returns; the remaining 33 per slice are non-LR indirect tail transfers. The 33 paired transfers comprise 23 object-vtable slot dispatches, five tagged Boost.Function manager transfers, four Boost _mfi member-function-pointer transfers and one unowned Mach-O startup transfer. All 32 STABS-attributed groups match by owner, register and function-relative offset. Full paired addresses, slots, instruction patterns and remaining target-resolution work: docs/FUNCTION_BX_TAIL_TRANSFER_NOTES.md. These BX sites are not added to the 24,869 direct BL/BLX-immediate call-site count.


The four Boost _mfi member-pointer BX wrappers now have exact bound-target provenance: Game GetColIdx; Config's BGM/SE/rotate setters (three concrete bound objects share one adapter); and yas::Animation update/draw callbacks. The original source tables, pair words, zero adjustment values and paired caller sites are recorded in docs/FUNCTION_MFI_BX_TARGET_NOTES.md. These targets remain BX tail transfers, not added BLX edges.


The five Boost.Function manager tail dispatches are now resolved from their descriptor word-0 pointers to exact STABS manager entries. Their five signature/table/manager/invoker pairs and direct assignment callers are recorded in docs/FUNCTION_BOOST_MANAGER_BX_TARGET_NOTES.md. Together with the four _mfi member-pointer transfers, all nine non-vtable/non-startup BX tail groups now have concrete target provenance.


The single unowned startup BX tail transfer is now identified as an import through __DATA,__nl_symbol_ptr to _exit in both ARMv6 and ARMv7. V6 slot 0x1010FC and V7 slot 0xFF0FC both map via indirect-symbol index 258 to nlist symbol 25241 (_exit); the original slot word is zero and is not misreported as a runtime target address. See docs/FUNCTION_STARTUP_BX_TARGET_NOTES.md. Concrete dynamic targets remain open for the 23 object-vtable tail sites.


The first object-vtable BX target is now resolved with constructor-backed receiver identity: Scene::Free::restoreTransaction() dispatches through the vptr established by the Scene::Free constructor, and its vtable slot +0x24 contains Scene::Free::completeTransaction() in both slices. See docs/FUNCTION_FREE_VTABLE_BX_TARGET_NOTES.md. Of the 23 object-vtable BX sites, nine now have constructor-backed receiver maps (Scene::Free; both Game dialog sites; both Game child-touch sites; both Menu child-touch sites; and both Explain child-touch sites); 14 still require concrete receiver-class evidence.


Two Game dialog vtable tail sites now have complete constructor-backed branch maps: selectors 3, 4, 5, 6, 7 and 8/9 resolve to ItemGet (after the +0xE90 then +0x0C adjustment), EventMessageWindow, EventText, FullItemMessage, ReplaceItem and TextWindow. Exact move/cancel slot entries: docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The Game dialog selector-3 receiver is now confirmed across all four touch callbacks: each computes Game+0xE90 then +0x0C and dereferences the vptr at Game+0xE9C, the constructor-established embedded ItemGet object. Slots +0x14/+0x18/+0x1C/+0x20 dispatch ItemGet begin/move/end and inherited Base cancel. See docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The paired +0xE90 immediate census records 12 intermediate address calculations per slice, each followed by +0x0C to form the final ItemGet this pointer at Game+0xE9C. This is not a separate pointer field. See docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The ItemGet vtable raw words now resolve Game dialog selector-3 dispatch: the callback branches compute Game+0xE90 then +0x0C to the same Game+0xE9C object whose constructor installs the vptr; all four slot targets are exact STABS entries. This is a resolved receiver, not merely a candidate signature. See docs/FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md.


The Game child-touch pair is now mapped independently from the Game dialog pair. `childTouchMove` and `childTouchCancel` share selector field Game+0xA844; nine embedded receiver classes have constructor-backed vptrs and exact slot targets, while direct MapView/helper, early-return and null-sentinel selector routes remain separately classified. Full paired selector table and constructor/vtable words: `docs/FUNCTION_GAME_CHILD_TOUCH_BX_TARGET_NOTES.md`. The total object-vtable BX closure is now five of 23 sites, with 18 receiver-dependent sites remaining.


Game dialog BLX begin/end dispatch has a selector-specific receiver map under `Game+0xA87C`: ItemGet (selector 3 via `Game+0xE90 +0x0C = Game+0xE9C`), EventMessageWindow (4), EventText (5), FullItemMessage (6), ReplaceItem (7), and TextWindow (8/9 via `Game+0x4188`). Thus `Game+0x4188` is not a universal receiver. Selector-3 raw targets are begin slot +0x14 → `ItemGet::touchBegin` and end slot +0x1C → `ItemGet::touchEnd`; the other selector-specific slot contents remain unassigned unless separately recovered. See `FUNCTION_VTABLE_CALL_NOTES.md`, `FUNCTION_VTABLE_CALL_MANIFEST.json` and `FUNCTION_GAME_DIALOG_BX_TARGET_NOTES.md`.


The Menu child-touch BX pair is now receiver- and target-resolved independently from Game's selectors: Menu+0xDC4 selectors 1/2/5 route to MessageWindow at +0xB80, selector 3 to Config at +0x04, and selector 4 to Explain at +0x290. The exact raw +0x18 move and +0x20 cancel vtable words match the corresponding class methods in both slices. Invalid values use the null-sentinel diagnostic path. Full evidence: `docs/FUNCTION_MENU_CHILD_TOUCH_BX_TARGET_NOTES.md`.


The Explain child-touch BX pair is now receiver- and target-resolved independently: selector field Explain+0x8E4 maps selectors 0/1/>5 to ExplainOverview(+0x04), 2 to ExplainRule(+0x9C), 3 to ExplainControl(+0x134), 4 to ExplainMode(+0x1E0), and 5 to ExplainSpecialBase(+0x28C). The raw vtable +0x18 move and +0x20 cancel words match exact targets in both slices. Explain begin/end BLX share the receiver map, but their +0x14/+0x1C slot words remain separate. Full evidence: `docs/FUNCTION_EXPLAIN_CHILD_TOUCH_BX_TARGET_NOTES.md`.
