# pixeldata

![preview](img/preview.png)

Interactive showcase for **rigPixelComponent**:

- **CPixelWarpGrid** (`warpTessellate` / `warpEval` / `warpInsertDivide`) - drag any anchor or cubic Bezier handle (outer or interior) on the 3x3 projection lattice, subdivide, or reset.
- **PixelEffectRegistry** - three demo codecs (`gradient`, `oklab`, `pixelate`) filed on `effectRegistry(*ecs)`. The chain steps are generic (`effectId` plus hand-written `optionsJson`); edit skew and tile count inline or via drive slots in **Properties** (`flushEffectDriveSlots` / `pullEffectDriveSlots`). No effect pack is linked.
- **CPixelEffectChain** and **CPixelLayer** stack - toggle step checkboxes (`GEN` / `IMG` / `DRW`) and layer visibility (`Tone Grade`, `Ink Overprint`, `Plot Base`, `Vignette Mask`), or edit `CPixelAdjustment`, `CPixelLayerEffects`, and `CPixelMaskPath` in **Properties** for immediate visual updates.
- **CPixelCanvas** and **CPixelPages** - switch between `Poster` (1280x720) and `Detail` (640x640) pages, or edit backdrop color and `RGB` / `CMYK` mode in **Properties**.
- **CPixelBrush** and **CPixelBrushLibrary** - switch brush presets, edit color, size, hardness, opacity, and spacing inline or in **Properties**, and drag across the brush pad to test strokes (double-click to reset).
- **PixelFormatRegistry** - registers demo `.png` / `.jpg` / `.psd` codec descriptors on `formatRegistry(*ecs)` with a live `Dry-run .psd export` action.

## Build

From a RigKit host checkout:

```bash
cmake -S packs/rigPixelComponent/examples/pixeldata -B packs/rigPixelComponent/examples/pixeldata/build
cmake --build packs/rigPixelComponent/examples/pixeldata/build --target example-pixeldata
./packs/rigPixelComponent/examples/pixeldata/build/bin/example-pixeldata
```
