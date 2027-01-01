# Windows Free Map playtest setup

## Original source layout

The companion repository metastigma-translations/HillsAndRiversRemainFiles stores the original iOS bundle as a real Git tree. The compressed source files are physically located inside:

**Payload/国破れて山河.app/**

The current GitHub tree contains (among other bundle files):

- dat.zip
- yas.zip
- png.zip
- English.lproj.zip
- French.lproj.zip, German.lproj.zip, Japanese.lproj.zip
- Spanish.lproj.7z
- m4a.zip, wav.zip
- pvr.zip.001 through pvr.zip.004

The user's file_catalog.csv describes the fully extracted local directory tree, not the physical GitHub repository tree. Do not use its file rows as proof that those individual files are Git blobs.

## Prepare the Windows viewer's resource folder

Clone both repositories as sibling folders. From the code repository, run with Python 3.10 or newer:

\`\`\`powershell
py tools\prepare_free_map_resources.py --app-dir "..\HillsAndRiversRemainFiles\Payload\国破れて山河.app" --output-dir "..\HRR-FreeMapResources"
\`\`\`

The script reads dat.zip, yas.zip, png.zip and English.lproj.zip from that exact .app directory. It extracts each archive into the output resource root while preserving every member's internal path:

- A root-level member such as freemap.dat or c_hit_001.yas becomes a file directly in HRR-FreeMapResources.
- A member such as English.lproj/Game.strings becomes HRR-FreeMapResources\English.lproj\Game.strings.

No paths are flattened. The script records source ZIP hashes, extracted paths, CRCs and required-resource hashes in resource_manifest.json. It refuses to overwrite an existing output by default; add --overwrite when deliberately refreshing the extracted copy.

## Put the Windows EXE beside the resources

Download the Windows Win32/x86 or x64 hnr_sdl3_free_map_viewer.exe artifact from the active implementation PR's successful CI run. Copy that EXE into HRR-FreeMapResources, beside freemap.dat.

The resulting runtime folder is:

\`\`\`text
HRR-FreeMapResources\
  hnr_sdl3_free_map_viewer.exe
  freemap.dat
  map.dat
  stage.dat
  c_tar_001.yas
  c_sho_001.yas
  c_hit_001.yas
  c_hit_002.yas
  e_sodo_001.yas
  e_jiwa_001.yas
  e_jien_001.yas
  cannon_001.png
  effect_001.png
  effect_003.png
  English.lproj\
    Game.strings
    CommonSentence.strings
    ...
  RUN_VIEWER.bat
  RUN_VIEWER.txt
  resource_manifest.json
\`\`\`

## Launch and path resolution

Double-click RUN_VIEWER.bat. It starts section 31 by default. To choose another section, run RUN_VIEWER.bat 32.

The batch file uses %~dp0, disables delayed expansion, and launches the EXE without passing a data-file path. The viewer calls SDL_GetBasePath() and resolves freemap.dat, the shared YAS files and English.lproj relative to the **directory containing the EXE**. It therefore does not depend on the current working directory used by Explorer, a shortcut, PowerShell or the batch file.

The viewer can also be started explicitly:

\`\`\`powershell
.\hnr_sdl3_free_map_viewer.exe --section 31
\`\`\`

For a resource folder separate from the EXE:

\`\`\`powershell
.\hnr_sdl3_free_map_viewer.exe --resources "D:\HRR-FreeMapResources" --section 31
\`\`\`

The old explicit-file command form remains supported for compatibility:

\`\`\`powershell
.\hnr_sdl3_free_map_viewer.exe "D:\HRR-FreeMapResources\freemap.dat" 31 "D:\HRR-FreeMapResources\English.lproj"
\`\`\`

NaN pair. The native inventory has five slots, so the accepted range is 0–5. The unmodified map defaults are 2 for ordinary maps, 0 for map IDs 11 and 31, and 3 for map ID 18.
- **Continue:** Enter/Space or click/tap the lower panel line. The existing participant mask and General picker follows when its data is not already available.

The selected values are written to the Game difficulty field (+0xA7F0) and SetFreeItem count (+0xA82C) before inventory generation and the Free Map startup script.

## Full-inventory capture rewards

When a capture produces a reward while all five active-state item slots are occupied, the viewer now shows the ItemGet card, followed by the full-inventory message. Dismiss the warning to open the five-slot replacement panel. Select the slot with Up/Down or keys 1–5, then press Enter to replace it; Escape keeps the old items. The same flow is available by mouse/touch. A confirmed replacement changes only that selected slot; cancelling leaves all five original items intact. This is local offline inventory behavior; online `sendStateData()` is not implemented.

## Source assets not yet connected to this viewer

The original PVR, audio and other-language archives are present in the companion repository. This preparation step does not unpack them because the current SDL viewer has not yet connected PVR map-tile rendering, audio playback or non-English localization. Their omission from this staging folder does **not** mean those source resources are absent.

This is the current Free Map playtest viewer, not a claim that every original scene, map-background rendering path, audio path or platform presentation is complete.
