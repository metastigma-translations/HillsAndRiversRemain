# Windows Free Map playtest setup

The companion repository \`metastigma-translations/HillsAndRiversRemainFiles\`
contains the original iOS app resources. The app resources are stored in four
ZIP files under:

\`Payload/国破れて山河.app/\`

- \`dat.zip\` — \`freemap.dat\`, \`map.dat\`, and the other native data tables.
- \`yas.zip\` — 74 shared native YAS animations, including Cannon/Bomb and
  Teleporter sequences.
- \`png.zip\` — shared CgBI/PNG texture atlases, including
  \`cannon_001.png\`, \`effect_001.png\`, and \`effect_003.png\`.
- \`English.lproj.zip\` — the original \`English.lproj\` directory, including
  \`Game.strings\`, Free Map dialogue/localization, and stage assets.

## Prepare the folder

Clone both repositories, then run this from the code repository using Python
3.10 or newer:

\`\`\`powershell
py tools\prepare_free_map_resources.py --app-dir "..\HillsAndRiversRemainFiles\Payload\国破れて山河.app" --output-dir "..\HRR-FreeMapResources"
\`\`\`

The script verifies the four source archives, safely extracts their entries,
checks the mandatory Free Map/YAS/atlas/localization files, and writes
\`resource_manifest.json\` plus \`RUN_VIEWER.txt\`. It refuses to overwrite an
existing output by default; add \`--overwrite\` when deliberately refreshing it.

## Launch the current SDL3 viewer

Build or download the Windows x86/x64 viewer from the implementation PR, then
run it with a section index from 0 through 39:

\`\`\`powershell
.\hnr_sdl3_free_map_viewer.exe "..\HRR-FreeMapResources\freemap.dat" 31 "..\HRR-FreeMapResources\English.lproj"
\`\`\`

The value \`31\` is only an example section index; select the map section you
intend to test. The YAS/PNG assets are placed beside \`freemap.dat\`, while the
language directory is supplied as the optional third positional argument.
This is the current Free Map playtest viewer, not a complete release of every
original game scene or progression screen.
