# rigPixelComponent

![preview](examples/pixeldata/img/preview.png)

Pixel domain POD components plus per-`MEcs` format and effect registries for RigKit.

**Data only.** The pixel session, systems, GPU shaders, and `.rig` codecs live in **rigPixel**; the built-in effects (schemas, options codecs, CPU/GPU runners, ISF) live in **rigPixelFx**; ImGui docks live in **rigPixelUi**. No ImGui, GPU handles, or concrete effect structs live here. Blend modes reuse canonical `ecs::BlendMode` from **rigComponent** (`CRenderBlend.h`).

## What is in this pack

| Group | Types / headers | Role |
|-------|-----------------|------|
| Canvas & pages | `CPixelCanvas`, `CPixelPages`, `CPixelWorkingRaster`, `CPixelOutputRaster`, `CPixelComposite`, `CPixelCompositeRaster` | Document dimensions, RGB / CMYK8 buffer mode, artboard pages, CPU rasters |
| Effect chain | `CPixelEffectChain`, `CPixelEffectStep`, `PixelDriveSlot`, `PixelEffectPhase` | Ordered `GENERATE` / `IMAGE` / `DRAW` pipeline steps. Each step is generic: `effectId` plus `optionsJson`. No effect knows about any other |
| Layers & masks | `CPixelLayer`, `CPixelAdjustment`, `CPixelLayerEffects`, `CPixelLayerRaster`, `CPixelLayerMaskRaster`, `CPixelMaskPath`, `CPixelColorSelect`, `CPixelRegion`, `CPixelSelection` | Compositor layers, clipping (`clipTo`), non-destructive tone adjustments, layer styles, path / color-range masks |
| Brushes | `CPixelBrush`, `CPixelBrushLibrary`, `BrushDefaults.h` | Dab stamps, brush groups, FG/BG paint slots, and built-in General Brushes (disk pack IO lives in **rigPixel** `BrushPack.h`) |
| Projection warp | `CPixelWarpGrid`, `PixelWarpGrid.h`, `CPixelMapOutput`, `CPixelVideoTexture` | Bicubic Coons-patch warp lattice, de Casteljau subdivision, triangle tessellation |
| Format seam | `PixelFormatRegistry.h`, `PixelFormatDoc.h` | Extension-keyed side-format import/export registry (`.png`, `.psd`, `.pdf`, ...); codecs register in `setup()` |
| Effect seam | `PixelEffectRegistry.h` | `(phase, id)`-keyed effect codecs: label, group, default options, modulator drive-slot pull / flush, optional CPU / GPU / poll runners. **rigPixelFx** (or any pack) registers in `setup()`; this pack ships none |

## Example

[pixeldata](examples/pixeldata/) seeds a multi-entity pixel scene (canvas, pages, brushes, a 3-phase effect chain of generic steps with hand-written options, clipped/adjusted layer stack, bicubic warp lattice, demo effect codecs on `effectRegistry`, and registered side-format codecs) and displays a live `warpTessellate` canvas beside the Entities and Properties inspectors.

From a RigKit host checkout:

```bash
cmake -S packs/rigPixelComponent/examples/pixeldata -B packs/rigPixelComponent/examples/pixeldata/build
cmake --build packs/rigPixelComponent/examples/pixeldata/build --target example-pixeldata
./packs/rigPixelComponent/examples/pixeldata/build/bin/example-pixeldata
```

## Style

First-party `src/` and `examples/` are formatted with `clang-format` (never `third_party/`).

```bash
./tools/format.sh
```

See [RigKit Code Style](https://github.com/rigkid/RigKit/blob/main/docs/style.md) for the full formatting policy and hooks setup.

[API/docs](https://rigkid.github.io/rigPixelComponent/)
