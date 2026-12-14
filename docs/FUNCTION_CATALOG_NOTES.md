# ARMv6/ARMv7 function catalogue

Generated from the original application executable in `Hills and Rivers Remain.zip`.

- ZIP SHA-256: `a4820bdb048a47739296afd367b4b501422d328605fe03f3ba98e31bd0b8ae62`
- Mach-O SHA-256: `fd922082187a435164d9eefb453f1197a68e59f063d83900e2354645dc09e0de`
- ZIP member: `Hills and Rivers Remain/Payload/国破れて山河.app/国破れて山河`

The extractor reads FAT32, 32-bit ARM Mach-O load commands and STABS. Named `N_FUN` records are paired with the following empty `N_FUN` size record; `N_SO` and `N_OSO` preserve compiler source/object paths. Function ranges must fit inside `__TEXT,__text`, and the two slices must match by exact (symbol, source path).

## Verified result

- ARMv6: 4,251 functions across 152 source paths.
- ARMv7: 4,251 functions across 152 source paths.
- Paired symbol/source entries: 4,251.
- Demangled C++ entries: 7,658 across both slices.
- Function sizes differ in 967 paired functions.
- All 8,502 spans are positive, inside `__text`, and non-overlapping.

Artifacts: `FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz` (8,502 rows), `FUNCTION_CATALOG_ARMV6_ARMV7_PAIRED.csv.xz` (4,251 rows), and `FUNCTION_CATALOG_MANIFEST.json`. The two compressed CSVs are deterministic XZ streams.

Reproduce with:

```sh
unzip -p "Hills and Rivers Remain.zip" 'Hills and Rivers Remain/Payload/国破れて山河.app/国破れて山河' > game_macho
python tools/inspect_macho_function_catalog.py game_macho --source-archive "Hills and Rivers Remain.zip" --source-archive-member 'Hills and Rivers Remain/Payload/国破れて山河.app/国破れて山河' --csv docs/FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz --manifest docs/FUNCTION_CATALOG_MANIFEST.json
xz -dc docs/FUNCTION_CATALOG_ARMV6_ARMV7.csv.xz > FUNCTION_CATALOG_ARMV6_ARMV7.csv
```
