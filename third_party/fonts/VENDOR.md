# Vendored fonts (test assets only)

| File | Origin | License |
|---|---|---|
| `Hack-Regular.ttf` | https://github.com/emilk/egui `crates/epaint_default_fonts/fonts/Hack-Regular.ttf` (egui 0.38.1) | MIT, see `Hack-Regular.LICENSE.txt` |

## Why

The golden demo needs a **scalable** font to distinguish the two font modules: the built-in
ProggyClean is a 13 px pixel font, so `stb_truetype` and FreeType produce identical bitmaps and a
broken FreeType module would go unnoticed (measured: 300/300 identical frames).

Hack at 22 px produces different glyphs for the two rasterizers, which makes the font module
choice observable in the golden hash.

These files are test assets, not part of any shipped module.
