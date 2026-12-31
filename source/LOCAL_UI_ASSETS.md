# Optional local UI asset conversion (private use)

The normal MCM source/package does not contain Rockstar's textures or fonts.
The compatibility renderer has an optional local-only skin, which the player may prepare from
resources extracted from their own game installation. Do not publish copies
of the generated game-derived artwork or fonts with the mod.

## Verified source reference (GTA build 1.0.2.1)
* scaleform_fontlib.rpf: hash_59491bd4a284bc97.gfx, 926563 bytes, GFX.
  GTA Art Deco Regular, Condensed Bold and Condensed Heavy include all 66
  Cyrillic letters and the Latin alphabet. The converter preserves quadratic
  outline paths, advance metrics and true Unicode cmap, plus Latin-1 aliases
  needed by VISE 1.2.0's custom font range.
* scaleform_platform_xbsx.rpf: hash_12b1b22302df9d6f.gfx, 28148 bytes.
  VISE's runtime game atlas uses it already. Real A/B/X/Y bitmap dimensions
  (with two pixels of raster padding) are 42x42; LB/RB 42x27. Fit the
  actual atlas aspect ratio rather than stretch.
* Texture set 0xF12C8D5E71C5119B: exact arrows 64x64 BC3.
* Texture set 0x75C5206AEF67001B: exact slider nub 12x44 BC1.
* Texture set 0x97AF5E91D0CF2A75: selected EN row 960x128 BC7.
  The original image has a baked English label; the converter replaces only
  that label's rectangle in the opaque white region. The actual gradient
  and transparency remain. Other textures and map resources are not used.

## Convert locally

Reproducible local conversion (Python + fontTools + Pillow; use VISE 1.2.0's
MIT-licensed scripts/ui_kit_swf_font.py from its published source for parsing):

    python source/tools/convert_local_game_font.py <your-gfx> <vise-source>/scripts/ui_kit_swf_font.py <local_game_folder>
    python source/tools/convert_local_game_textures.py --tabs <your-tabs> --controls <your-controls> --screens <your-screens> --out <local_game_folder>

## Install or revert the optional skin

Copy the resulting seven files to packages/mcm/assets/local_game in your own
installation. If the optional files are absent or unavailable, the MCM retains
the existing OFL/system font and procedural art fallback. Only bounded reads
occur at initialization; four RGBA canvases upload once and are reused.
The primary native settings screen uses game-owned widgets and does not need this skin. The compatibility renderer uses its existing geometry and optional local textures.

To revert, close GTA and move the optional `assets/local_game` directory outside the package. Do not remove the bundled OFL font or change other mods. No personal conversion is needed for normal use or adapter development.
