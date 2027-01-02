# stb_image

This directory vendors stb_image v2.34 from
https://github.com/nothings/stb/blob/1da9ade1e66195252114f5da497f244704a6c58d/stb_image.h

The upstream header is public domain (or MIT licensed at the recipient's
option); its complete license notice is retained at the end of stb_image.h.

The HRR runtime compiles it with STBI_ONLY_PNG to decode the standard PNG
assets already stored in the expanded game filesystem. PNG files are read
unchanged; no output bitmap files are created.
