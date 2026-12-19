# Research status

## Current cross-stage status — 2026-12-19

- **Active priority:** reverse-engineer the original ARMv6/ARMv7 executable. Owner direction supersedes the older implementation-first default.
- **Latest verified native RE evidence checkpoint:**  original `freemap.dat` section26 is structurally validated in `docs/FREEMAP_SECTION26_STRUCTURAL_NOTES.md`: bounds `[0x33776,0x35A22)`, size `0x22AC`, SHA `3f9125da…55a6818`, dimensions27×27, mode0/control0x0C,12 CP932 prefixes, 256 chained signed-BE16 reads, seven exact-end descriptors,147 nested commands and zero trailing. Event0 selector1 has signed BE16 +19..+20 =0x001D; event6 selector5 uses wildcard4; event1 type0 immediate; event5 type1 deferred.

## freemap.dat section26 — structural checkpoint (2026-12-19)

- **Source:** original `freemap.dat` SHA-256 `791110da6b6aaa48499e423d8e63a2aa6ecec9dfbad7c22a1b6d4dce095ea089`; one-based section26 / zero-based index25; bounds `[0x33776,0x35A22)`, size `0x22AC`; section SHA-256 `3f9125da26fd8ffc6f563c8a2e2e3fadc2c2a29d1f63f7d7e61412bff55a6818`.
- **Directory:** 27×27; mode0/control0x0C; 12 CP932 entries at section offsets `0x1100..0x1169`; cursor table at `0x1178`, first signed-BE16 delta+26; all256 chained reads end at event-count `0x1D4C` (file `0x354C2`), count7.
- **Events:** event0 type4/selector1, signed BE16 +19..+20=`0x001D`, 9 commands; event1 type0 immediate,2 commands; event2 type4/selector4/+19=0,7 commands; event3 type4/selector4/+19=2,16 commands; event4 type4/selector4/+19=1,16 commands; event5 type1 deferred,3 commands; event6 type4/selector5/+19=4 wildcard,99 commands. Total147 commands /1,151 wire bytes /999 native bytes.
- **Exact body hashes/bounds:** event0 `[0x1D6D,0x1DAB)`, native SHA `5cb8dedccd138db037fd1a085f7e710cde864c75afd944dc735ead72bdaf5d5d`; event1 `[0x1DCB,0x1DD5)`, `00abc6af8cfe6d6816acd21b64b0182f65a10853e0c250f6b54f3f18276a871b`; event2 `[0x1DF5,0x1E29)`, `c4c10c6bab6c45c251ff385fdebfba9000b98e77ad660cb7a32e860ceb678b9f`; event3 `[0x1E49,0x1EC7)`, `b23c8e3b4dcd92d204ea72cc957f1da23e210bf359d4d5161500098bcfc5af02`; event4 `[0x1EE7,0x1F65)`, `b8fc3e8a99f85c46677bbea1613cdb12c872c5f8f33bb48533430aaf0eb180c1`; event5 `[0x1F85,0x1F93)`, `34358024259a3bbda592eeff3a909faaac88ade7b18ec5bb4edff23abe1b28a7`; event6 `[0x1FB3,0x22AC)`, `c576de47300159042b1831b8f967ca7e4cc582e3ce9ba311cfb5238188ae62c8`.
- **Evidence boundary:** directory structure is Confirmed. Caller/order semantics and event body operations remain open. No Map ID is assigned by index arithmetic.
- **Next:** trace section26's selector1/4/5 callers and type0/type1 scheduling; decode event6's99-command selector5 body. Stage0–3 remains65.4% (17/26); no percentage change from documentation.
