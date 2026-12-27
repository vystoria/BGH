# Third-party code and assets

[Русский](THIRD_PARTY.ru.md)

This project is a C port of the bootscreennx web generator. Below is what was taken from where,
and under which license it is distributed.

## bootscreennx — MIT

- https://github.com/KnivezOfficial/bootscreennx (the base of this port)
- Authors: Sebastián Contreras, Harry Peach. Copyright (c) 2019.
- Lineage: [sebascontre/bootscreen3ds](https://github.com/sebascontre/bootscreen3ds) →
  [HarryPeach/bootscreennx](https://github.com/HarryPeach/bootscreennx) →
  [D3fau4/bootscreennx](https://github.com/D3fau4/bootscreennx) →
  [KnivezOfficial/bootscreennx](https://github.com/KnivezOfficial/bootscreennx).

What was taken:

- `src/render.c`, `src/render.h`: `assets/js/core.js` translated from JS to C, with the same
  coordinates, the 1280×720 screen size, the 9×16 CP437 font and the drawing order of lines and logos.
- `src/sprites.h`: a raster copy of `assets/img/symbols.png` (Energy Star and CFW logos).
- CFW presets and screen texts (`src/render.c`).
- `test/reference/assets/{js/core.js,css,img,font}`: unchanged upstream files, used only by the
  pixel test and not included in the `.nro`. `test/reference/index.html` is a cut-down test page based
  on upstream; `test/reference/shoot.py` is this project's own script.

## Perfect DOS VGA 437 — Freeware

- Author: Zeh Fernando, http://www.fatorcaos.com.br (2002–2003).
- `src/font437.h`: derived from the font (glyph bitmaps).
- `test/reference/assets/font/*`: the font files from upstream.

## jQuery — MIT

- `test/reference/assets/js/jquery.min.js`, for tests only.

## American Megatrends logo

- `src/ami_logo.h`: the American Megatrends logo from the official SVG on Wikimedia Commons
  (`American_Megatrends_logo.svg`), rasterized to 384×102 and reduced to the VGA palette
  (#FF5555 / #FFFFFF).
- American Megatrends and the AMI logo are trademarks of American Megatrends, Inc. They are used only
  to make the alternative layout recognizable.

## Other

- hekate and Atmosphère belong to their authors; the logos belong to their projects.
- The screen and its styling recreate an old BIOS / the hekate boot screen and are not affiliated with
  Nintendo, the EPA or American Megatrends.

## curl, zlib

Linked into the `.nro` for the in-app update (devkitPro `switch-curl`, `switch-zlib`).
curl: [license](licenses/curl.txt). zlib: [zlib license](https://zlib.net/zlib_license.html).
