# GNU Unifont

The port's overlays (training, replays, the netplay menu, the name box) draw ASCII with their own 5 by 7 font and
every other character with GNU Unifont, so names and notes in any language show. The files here are Unifont 18.0.01,
unchanged, from <https://unifoundry.com/pub/unifont/unifont-18.0.01/>:

- `unifont-18.0.01.hex.gz`: the Basic Multilingual Plane, 8 by 16 and 16 by 16 pixel glyphs
  (`font-builds/unifont-18.0.01.hex.gz`);
- `unifont-combining-18.0.01.txt`: the combining characters and how far left each is drawn
  (`font/precompiled/` in `unifont-18.0.01.tar.gz`);
- `OFL-1.1.txt`: the SIL Open Font License 1.1 (in `unifont-18.0.01.tar.gz`).

`tools/c/cmd/gen_unifont.c` (relative to the repository root) makes the build's glyph table from the first two
(`unifont_data.c` in the build's `gen/` folder). The port builds and runs this C generator on the build machine;
it is built by the standalone `tools/c/host` project on every host (native Windows included). Uppercase mappings and decompositions follow
GNU libunistring's Unicode data (Unicode 17 with libunistring 1.4.2, matching the Python 3.15 reference).
The install puts the font license in `licenses/unifont/`.

## Copyright and license

Copyright (C) 1998-2026 Roman Czyborra, Paul Hardy, Qianqian Fang, Andrew Miller, Johnnie Weaver, David Corbett,
Ælla Chiana Moskopp, Rebecca Bettencourt, Minseo Lee, Ho-Seok Ee, et al.

Since version 13.0.04 Unifont is dual licensed: the SIL Open Font License version 1.1 (`OFL-1.1.txt`), and the GNU
GPL version 2 or later with the GNU Font Embedding Exception. The port uses it under the OFL.
