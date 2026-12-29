# Notices

## Nintendo Switch Port
The native Nintendo Switch host (`switch_port/`), EGL/GLES2 integration, `clkrst` dynamic clock profiles, `TinyTexCache` HUD optimization, offscreen-to-backbuffer depth clear synchronization, `audout` audio backend, Twin-Stick/Touchscreen/`swkbd` input mapping, and built-in cheat hotkeys were created by **Bonano** and are released under the MIT License.

## Upstream Runtime & Recompilation Foundation
The guest runtime (`runtime/guest`), Direct3D 9 to OpenGL ES layer (`runtime/d3d9_gles`), handheld host (`runtime/host`), glibc compatibility code (`runtime/compat`), `runtime/native`, and `scripts/run_lift.py` originate from the NFSU2 static recompilation project (<https://github.com/manuelpllull/nfsu2-recompiled-r36s>, MIT License) and were adapted for *Alien Shooter 2: Reloaded* by `badcats72` (`alienshooter2-portmaster`, MIT License).

The static recompiler lifter is `pcrecomp` (<https://github.com/sp00nznet/pcrecomp>, MIT License).
MojoShader (zlib License) is compiled from `third_party/mojoshader`.

No game code or copyrighted game assets are included in this repository: lifted C sources must be generated from your own legally owned `AlienShooter.exe`.

## libvorbis
`runtime/native/as2_native.c` ports libvorbis 1.2.0's `mdct.c` and `lsp.c`/`lookup.c` float path, and `runtime/native/vorbis_lookup_data.h` is its `lookup_data.h`: Copyright (c) 2002-2007 Xiph.org Foundation, BSD-style license (<https://github.com/xiph/vorbis/blob/master/COPYING>).

## stb_truetype
`third_party/stb/stb_truetype.h` (v1.26, Sean Barrett) is public domain (or MIT).

## DejaVu Fonts
The DejaVu TrueType fonts (`DejaVuSansCondensed-Bold.ttf`, `DejaVuSansMono-Bold.ttf`) distributed in the binary release package are licensed under the permissive Bitstream Vera / DejaVu Fonts License (<https://dejavu-fonts.github.io/License.html>).
