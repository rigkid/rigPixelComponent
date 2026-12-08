#pragma once

#include <cstring>
#include <string>

#include "PixelEffectIds.h"

namespace rigkit {
namespace ecs {

/** @brief One addable chain effect - display label, phase, effect id. */
struct PixelEffectCatalogEntry {
	const char* label;
	PixelEffectPhase phase;
	const char* id;
};

/**
 * @brief Every chain effect, for "Add effect" menus (PixelPlotter panel, KidVJ stack).
 * @details Labels are `Phase: Name`; strip up to the first `: ` for a short name.
 * ISF appears once per phase it can run in - hosts that add ISF through a file
 * picker (KidVJ Library) usually skip those entries.
 */
inline constexpr PixelEffectCatalogEntry kPixelEffectCatalog[] = {
	{"Generate: Dots", PixelEffectPhase::Generate, kPixelFxDots},
	{"Generate: Stripes", PixelEffectPhase::Generate, kPixelFxStripes},
	{"Generate: Gradient", PixelEffectPhase::Generate,
	 kPixelFxGradient}, // linear / radial / angular / diamond / four corner
	{"Generate: Checkerboard", PixelEffectPhase::Generate, kPixelFxCheckerboard},
	{"Generate: Waveform XY", PixelEffectPhase::Generate, kPixelFxWaveform},
	{"Generate: Plasma", PixelEffectPhase::Generate, kPixelFxPlasma},
	{"Generate: Cells", PixelEffectPhase::Generate, kPixelFxCells},
	{"Generate: Lissajous", PixelEffectPhase::Generate, kPixelFxLissajous},
	{"Generate: Text", PixelEffectPhase::Generate, kPixelFxText},
	{"Generate: Raster Bars", PixelEffectPhase::Generate, kPixelFxRasterBars},
	{"Generate: Color Osc", PixelEffectPhase::Generate, kPixelFxColorOsc},
	{"Generate: Oscillators", PixelEffectPhase::Generate, kPixelFxDualOsc},
	{"Generate: Lights", PixelEffectPhase::Generate, kPixelFxLights},
	{"Generate: 3D Shape", PixelEffectPhase::Generate, kPixelFxShape3d},
	{"Generate: Hyperdim", PixelEffectPhase::Generate, kPixelFxHyperdim},
	{"Generate: OBJ", PixelEffectPhase::Generate, kPixelFxObj},
	{"Generate: Image", PixelEffectPhase::Generate, kPixelFxImage},
	{"Generate: Sequence", PixelEffectPhase::Generate, kPixelFxSequence},
	{"Generate: Webcam", PixelEffectPhase::Generate, kPixelFxWebcam},
	{"Generate: Video", PixelEffectPhase::Generate, kPixelFxVideo},
	{"Generate: Cast", PixelEffectPhase::Generate, kPixelFxCast},
	{"Generate: ISF shader", PixelEffectPhase::Generate, kPixelFxIsf},
	{"Image: ISF shader", PixelEffectPhase::Image, kPixelFxIsf},
	{"Image: Comp (layer)", PixelEffectPhase::Image, kPixelFxComp},
	{"Image: Brightness/Contrast", PixelEffectPhase::Image, kPixelFxBrightnessContrast},
	{"Image: Hue/Saturation", PixelEffectPhase::Image, kPixelFxHueSaturation},
	{"Image: Exposure", PixelEffectPhase::Image, kPixelFxExposure},
	{"Image: Levels", PixelEffectPhase::Image, kPixelFxLevels},
	{"Image: Vibrance", PixelEffectPhase::Image, kPixelFxVibrance},
	{"Image: Color Balance", PixelEffectPhase::Image, kPixelFxColorBalance},
	{"Image: Sharpen", PixelEffectPhase::Image, kPixelFxSharpen},
	{"Image: Trail", PixelEffectPhase::Image, kPixelFxTrail},
	{"Image: Frame Diff", PixelEffectPhase::Image, kPixelFxFrameDiff},
	{"Image: Freeze", PixelEffectPhase::Image, kPixelFxFreeze},
	{"Image: Strobe", PixelEffectPhase::Image, kPixelFxStrobe},
	{"Image: Echo", PixelEffectPhase::Image, kPixelFxEcho},
	{"Image: Feedback", PixelEffectPhase::Image, kPixelFxFeedback},
	{"Image: OKLab palette", PixelEffectPhase::Image, kPixelFxOklab},
	{"Image: Luma key", PixelEffectPhase::Image, kPixelFxLumaKey},
	{"Image: Color key", PixelEffectPhase::Image, kPixelFxColorKey},
	{"Image: Band color", PixelEffectPhase::Image, kPixelFxLumaBands},
	{"Image: Crop", PixelEffectPhase::Image, kPixelFxCrop},
	{"Compression: Block", PixelEffectPhase::Image, kPixelFxCodexBlock},
	{"Compression: Line", PixelEffectPhase::Image, kPixelFxCodexLine},
	{"Compression: Resize", PixelEffectPhase::Image, kPixelFxCodexResize},
	{"Compression: Bits", PixelEffectPhase::Image, kPixelFxCodexBits},
	{"Compression: Palette", PixelEffectPhase::Image, kPixelFxCodexPalette},
	{"Compression: Chroma", PixelEffectPhase::Image, kPixelFxCodexChroma},
	{"Compression: Run", PixelEffectPhase::Image, kPixelFxCodexRun},
	{"Compression: Pair", PixelEffectPhase::Image, kPixelFxCodexPair},
	{"Compression: GIF", PixelEffectPhase::Image, kPixelFxCodexGif},
	{"Compression: Edge", PixelEffectPhase::Image, kPixelFxCodexEdge},
	{"Compression: Halftone", PixelEffectPhase::Image, kPixelFxCodexHalftone},
	{"Compression: Audio", PixelEffectPhase::Image, kPixelFxCodexAudio},
	{"Image: Aspect stretch", PixelEffectPhase::Image, kPixelFxAspect},
	{"Image: 3D Height", PixelEffectPhase::Image, kPixelFxHeight3d},
	{"Image: Signal towers", PixelEffectPhase::Image, kPixelFxTowers},
	{"Image: Threshold", PixelEffectPhase::Image, kPixelFxThreshold},
	{"Image: Invert", PixelEffectPhase::Image, kPixelFxInvert},
	{"Image: Dither", PixelEffectPhase::Image, kPixelFxDither},
	{"Image: Blur", PixelEffectPhase::Image, kPixelFxBlur},
	{"Image: Edge", PixelEffectPhase::Image, kPixelFxEdgeDetect},
	{"Image: Tint", PixelEffectPhase::Image, kPixelFxTint},
	{"Image: Mirror", PixelEffectPhase::Image, kPixelFxMirror},
	{"Image: Posterize", PixelEffectPhase::Image, kPixelFxPosterize},
	{"Image: Pixel sort", PixelEffectPhase::Image, kPixelFxPixelSort},
	{"Image: Painty abstract", PixelEffectPhase::Image, kPixelFxPaintyAbstract},
	{"Image: Noise", PixelEffectPhase::Image, kPixelFxNoise},
	{"Image: Photocopy", PixelEffectPhase::Image, kPixelFxPhotocopy},
	{"Image: Vignette", PixelEffectPhase::Image, kPixelFxVignette},
	{"Image: Chromatic", PixelEffectPhase::Image, kPixelFxChromaticAberration},
	{"Image: Y/C split", PixelEffectPhase::Image, kPixelFxYcSplit},
	{"Image: Tape dropout", PixelEffectPhase::Image, kPixelFxTapeDropout},
	{"Image: Head switch", PixelEffectPhase::Image, kPixelFxHeadSwitch},
	{"Image: Timebase", PixelEffectPhase::Image, kPixelFxTimebase},
	{"Image: Ghost", PixelEffectPhase::Image, kPixelFxGhost},
	{"Image: Solarize", PixelEffectPhase::Image, kPixelFxSolarize},
	{"Image: Color matrix", PixelEffectPhase::Image, kPixelFxColorMatrix},
	{"Image: Rotate", PixelEffectPhase::Image, kPixelFxRotate},
	{"Image: Duplicate", PixelEffectPhase::Image, kPixelFxDuplicate},
	{"Image: Step & Repeat", PixelEffectPhase::Image, kPixelFxStepRepeat},
	{"Image: Ornament", PixelEffectPhase::Image, kPixelFxOrnament},
	{"Image: Bulge/Squeeze", PixelEffectPhase::Image, kPixelFxBulge},
	{"Image: Ripple", PixelEffectPhase::Image, kPixelFxRipple},
	{"Image: Grid offset", PixelEffectPhase::Image, kPixelFxGridOffset},
	{"Image: Tunnel", PixelEffectPhase::Image, kPixelFxTunnel},
	{"Image: Kaleidoscope", PixelEffectPhase::Image, kPixelFxKaleidoscope},
	{"Draw: Pixelate", PixelEffectPhase::Draw, kPixelFxPixelate},
	{"Draw: Pixelate flow", PixelEffectPhase::Draw, kPixelFxPixelateFlow},
	{"Draw: Mesh", PixelEffectPhase::Draw, kPixelFxMesh},
	{"Draw: Truncated tiling", PixelEffectPhase::Draw, kPixelFxTruncTiling},
	{"Draw: Fourier trace", PixelEffectPhase::Draw, kPixelFxFourierTrace},
	{"Draw: Contour", PixelEffectPhase::Draw, kPixelFxContour},
	{"Draw: Bezier handles", PixelEffectPhase::Draw, kPixelFxBezierChrome},
	{"Draw: Spiral", PixelEffectPhase::Draw, kPixelFxSpiral},
	{"Draw: Hatch", PixelEffectPhase::Draw, kPixelFxHatch},
	{"Draw: Scan modulate", PixelEffectPhase::Draw, kPixelFxScanModulate},
	{"Draw: Audio Input", PixelEffectPhase::Draw, kPixelFxAudioInput},
	{"Draw: Point cloud", PixelEffectPhase::Draw, kPixelFxPointCloud},
	{"Draw: Ornament", PixelEffectPhase::Draw, kPixelFxOrnament},
	{"Draw: Python", PixelEffectPhase::Draw, kPixelFxPython},
	{"Draw: Rings", PixelEffectPhase::Draw, kPixelFxRings},
	{"Draw: Line scan", PixelEffectPhase::Draw, kPixelFxLineScan},
	{"Draw: Ascii", PixelEffectPhase::Draw, kPixelFxAscii},
	{"Draw: Noise displace", PixelEffectPhase::Draw, kPixelFxDrawNoise},
	{"Draw: Bulge/Squeeze", PixelEffectPhase::Draw, kPixelFxDrawBulge},
};

inline constexpr int kPixelEffectCatalogCount =
	static_cast<int>(sizeof(kPixelEffectCatalog) / sizeof(kPixelEffectCatalog[0]));

/**
 * @brief Short display name for an effect step ("Blur"), or null when unknown.
 * @details Matches phase + id against the catalog and strips the `Phase: ` prefix.
 */
inline const char* pixelEffectShortLabel(const std::string& effectId, PixelEffectPhase phase) {
	for (const auto& e : kPixelEffectCatalog) {
		if (e.phase == phase && effectId == e.id) {
			const char* colon = std::strchr(e.label, ':');
			return (colon && colon[1] == ' ') ? colon + 2 : e.label;
		}
	}
	return nullptr;
}

} // namespace ecs
} // namespace rigkit
