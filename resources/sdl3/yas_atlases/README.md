# Optional original YAS texture atlases

Place the original, unmodified atlas PNGs in this directory when they become
available:

- `cannon_001.png`
- `effect_001.png`
- `effect_003.png`

The SDL3 build decodes either Apple CgBI or standard non-interlaced RGBA8 PNG
at build time and embeds premultiplied RGBA pixels into the viewer. No Python
or SDL_image runtime dependency is introduced.

The supplied reduced game archive contains the corresponding YAS animation
files but not these three PNG atlases. Do not substitute unrelated or
reconstructed artwork. With an atlas missing, its generated resource view is
empty and the SDL renderer keeps drawing the frame's YAS destination geometry.
