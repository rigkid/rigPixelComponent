#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ecs/PropertyReflection.h"
#include "CCurve.h"
#include "CPixelLayer.h"
#include "PixelEffectIds.h"

namespace rigkit {
namespace ecs {

/// `parentStep` value meaning "read the preceding step".
inline constexpr uint32_t kPixelEffectNoParent = 0xFFFFFFFFu;
/// `maskEntity` value meaning "no mask - the step lands on the whole canvas".
inline constexpr uint32_t kPixelEffectNoMask = 0xFFFFFFFFu;

struct CPixelEffectStep {
	/// Speaks `rig.pixel.effect_chain` step (`stage`  <->  phase image/draw/generate).
	PixelEffectPhase phase = PixelEffectPhase::Image;
	std::string effectId;
	bool enabled = true;
	/// Effect-specific settings as JSON object text (portable; no ImGui / handles).
	std::string optionsJson = "{}";
	/// Stable id within the chain; survives reorder. Allocated from `CPixelEffectChain::nextId`.
	uint32_t id = 0;
	/**
	 * @brief Id of the step whose result feeds this one, or `kPixelEffectNoParent`.
	 * @details Dataflow, not containment - steps sharing a `parentStep` each read that
	 * same result, which is how a chain branches. The renderer honors it: a step naming
	 * a parent reads that step's cached result instead of the running canvas, and its
	 * output always composites back over the running canvas with per-pixel alpha
	 * (Normal + opacity 1 = source-over, not replace - a branch is a layer return).
	 * Ids that don't resolve (forward / stale) fall back to the preceding step.
	 */
	uint32_t parentStep = kPixelEffectNoParent;
	/// How this step writes into the chain raster (Normal+1 = straight replace).
	int blendMode = static_cast<int>(BlendMode::Normal);
	float opacity = 1.f;
	/**
	 * @brief Entity that bakes a compositor luma mask, or `kPixelEffectNoMask`.
	 * @details Accepts `CPixelMaskPath` (drawn / found region) or `CPixelColorSelect`.
	 * The renderer bakes at canvas size and gates the step's blend write by mask luma
	 * (pixel_sort can also use the mask as interval membership). Unresolvable
	 * entities degrade to unmasked.
	 */
	uint32_t maskEntity = kPixelEffectNoMask;
	bool maskInvert = false;
	/// Box-blur radius on the baked mask in canvas px (soft region edge).
	float maskFeather = 0.f;
};

struct BrightnessContrastSettings {
	float brightness = 0.f;
	float contrast = 1.f;
	float saturation = 1.f;
	float gamma = 1.f;
};

/** @brief HSL-style hue shift + sat/lightness (degrees / multipliers / offset). */
struct HueSaturationSettings {
	float hue = 0.f;		///< Degrees, typically -180..180
	float saturation = 1.f; ///< 0 = grey, 1 = unchanged
	float lightness = 0.f;	///< -1..1 toward black/white
};

/** @brief Photographic exposure in stops, plus offset and display gamma. */
struct ExposureSettings {
	float exposure = 0.f; ///< EV stops; rgb *= 2^exposure
	float offset = 0.f;	  ///< Additive lift after exposure
	float gamma = 1.f;	  ///< Display gamma (>0)
};

/** @brief Input/output levels with midtone gamma (0-1 domain). */
struct LevelsSettings {
	float inBlack = 0.f;
	float inWhite = 1.f;
	float inGamma = 1.f;
	float outBlack = 0.f;
	float outWhite = 1.f;
};

/** @brief Saturation that protects already-vivid pixels (and skin-ish tones). */
struct VibranceSettings {
	float amount = 0.f; ///< -1..1; 0 = unchanged
};

/** @brief Midtone color balance (cyan <-> red, magenta <-> green, yellow <-> blue). */
struct ColorBalanceSettings {
	float cyanRed = 0.f;
	float magentaGreen = 0.f;
	float yellowBlue = 0.f;
	bool preserveLuma = true;
};

/** @brief Unsharp-mask sharpen (3×3 neighbourhood). */
struct SharpenSettings {
	float amount = 1.f; ///< 0 = none, ~1 typical, higher = harder
};

/** @brief Mix current frame with previous (colours catch up slowly). */
struct TrailSettings {
	float amount = 0.85f; ///< 0 = passthrough, ~1 = sticky / slow
};

/** @brief Absolute difference vs previous frame (motion / change glow). */
struct FrameDiffSettings {
	float gain = 2.f;
	bool absolute = true;
};

/** @brief Hold the last frame while `hold` is true (patchable). */
struct FreezeSettings {
	bool hold = false;
};

/** @brief Flash between live and black (or held) at a rate. */
struct StrobeSettings {
	float rateHz = 4.f;
	float duty = 0.5f; ///< fraction of cycle that shows live
};

/** @brief Delayed copy mixed with live (short ring; Pi-capped). */
struct EchoSettings {
	int delayFrames = 3; ///< 1..kEchoDelayMax
	float mix = 0.5f;	 ///< 0 = live, 1 = delayed only
};

struct ThresholdSettings {
	float threshold = 0.5f;
	bool invert = false;
};

enum class DitherType { FloydSteinberg = 0, Bayer4x4 = 1, Ordered2x2 = 2 };

struct DitherSettings {
	int type = static_cast<int>(DitherType::FloydSteinberg);
	int levels = 2;
	/** @brief Block size (1 = per-pixel). Unclamped; size ≥ image to one cell. Per-channel RGB. */
	int size = 1;
};

/**
 * @brief IMAGE box blur. `map` chooses which pixels stay sharp.
 * @details The blur itself is one radius for the whole frame. Brightness, Colour,
 * Depth, and Gradient mix that result with the sharp picture. Depth uses luma
 * (a depth camera is gray: near dark, far light).
 */
struct BlurSettings {
	float radius = 3.f;
	bool horizontal = true;
	bool vertical = true;
	int map = static_cast<int>(BlurMap::All);
	bool invert = false; ///< Flip the map. Ignored when `map` is All
	float keyR = 1.f, keyG = 1.f, keyB = 1.f;
	float tolerance = 0.25f; ///< Colour distance that still counts as the key
	float softness = 0.2f;	 ///< Width of the fade. On a gradient, half the ramp
	float focus = 0.35f;	 ///< Depth value that stays sharp
	float range = 0.15f;	 ///< Depth band around `focus` that stays sharp
	int gradient = static_cast<int>(BlurGradient::Horizontal);
	float position = 0.5f; ///< Where a gradient crosses from sharp to blurred
};

struct EdgeSettings {
	float strength = 1.f;
};

struct TintSettings {
	float r = 1.f, g = 0.8f, b = 0.6f;
	float strength = 1.f;
	bool convertToGrey = false;
};

struct MirrorSettings {
	bool horizontal = true;
	bool vertical = false;
};

struct PosterizeSettings {
	int levels = 4;
};

/**
 * @brief IMAGE `pixel_sort` - Asendorf-style glitch span sorting.
 * @details Each scan (row / column / diagonal / angled) is broken into runs, then
 * each run is reordered by `key`. Interval mode picks how runs break: threshold
 * (key in `[lo, hi]`), edges (`lo` is the Δkey cut), random lengths, or the whole
 * line. `intervalKey` may differ from the sort key (`<0` = same as `key`). A step
 * mask with `maskIntervals` treats outside-mask pixels as run breaks so the sort
 * stays inside the selection (compositor luma / color select / path).
 */
struct PixelSortSettings {
	int axis = static_cast<int>(PixelSortAxis::Horizontal);
	float angleDeg = 0.f; ///< Used when `axis` is Angle
	int key = static_cast<int>(PixelSortKeyMode::Luma);
	int intervalKey = -1; ///< `<0` = same as `key`
	int interval = static_cast<int>(PixelSortInterval::Threshold);
	int channels = static_cast<int>(PixelSortChannels::Together);
	float lo = 0.25f;		   ///< Threshold low / edge cut (0..1)
	float hi = 0.8f;		   ///< Threshold high
	float softness = 0.f;	   ///< Expand the threshold band
	bool invertRange = false;  ///< Sort pixels outside the interval instead
	bool descending = false;   ///< High-to-low within each span
	bool snake = false;		   ///< Flip descending on odd scans
	bool reverseOdd = false;   ///< Reverse the written span on odd scans
	int minSpan = 8;		   ///< Skip runs shorter than this (despeckle)
	int maxSpan = 0;		   ///< Chop runs at this length; 0 = unlimited
	float randomness = 0.f;	   ///< 0..1 fraction of spans skipped (seeded)
	float wrap = 0.f;		   ///< Rotate each sorted span, fraction of its length
	float amount = 1.f;		   ///< Mix of sorted vs original
	bool maskIntervals = true; ///< Step/compositor mask breaks spans (sort-in-selection)
	int seed = 1;
};

/** @brief IMAGE flow-based DoG abstraction (rigPainty). */
struct PaintyAbstractSettings {
	float sigmaE = 1.0f;
	float sigmaG = 1.6f;
	float sigmaR = 2.4f;
	float tau = 0.98f;
	float edgeBoost = 0.35f;
};

struct NoiseSettings {
	float amount = 0.1f;
	bool monochrome = true;
	int seed = 0;
};

/**
 * @brief IMAGE photocopy. Grain is added to luma, then levels crush it.
 * @details Fine hash cells plus one octave of value noise. Specks survive only
 * near the cut. Does not blur; a Blur step ahead of this one softens edges.
 */
struct PhotocopySettings {
	float black = 0.38f;	 ///< Levels black point, 0..1
	float white = 0.68f;	 ///< Levels white point, 0..1
	float gamma = 1.f;		 ///< Midtone. 1 = linear
	int levels = 2;			 ///< Posterize bands after the cut. 2 = black and white
	float grain = 0.22f;	 ///< Fine speck amount, 0..1
	int grainSize = 2;		 ///< Hash cell in pixels. 1 = salt, 2..4 = toner
	float blotch = 0.1f;	 ///< Slow uneven exposure, 0..1
	float blotchSize = 96.f; ///< Value-noise cell in pixels
	int seed = 1;
	bool invert = false;
};

struct VignetteSettings {
	float strength = 0.75f;
	float radius = 0.45f;
	float softness = 0.35f;
};

struct ChromaticSettings {
	float amount = 2.f;
};

/**
 * @brief IMAGE `yc_split` — composite-video luma/chroma separation.
 * @details Luma passes at full bandwidth. Chroma (BT.601 Cb/Cr) is box-blurred
 * horizontally by `chromaBlur` px, delayed `chromaShift` px (positive lags to
 * the right, as on tape), then scaled by `chromaGain` before recombining.
 * `lumaGain` trims the sharp path. Stack two for a full encode/decode pair.
 */
struct YcSplitSettings {
	float chromaBlur = 4.f;	 ///< Horizontal chroma half-width in px, 0 = sharp
	float chromaShift = 2.f; ///< Chroma delay in px (signed)
	float chromaGain = 1.f;
	float lumaGain = 1.f;
};

/**
 * @brief IMAGE `tape_dropout` — oxide-shed streaks on a helical-scan tape.
 * @details Each line is cut into cells of `length` px; a seeded hash of
 * (line, cell, tape frame at 24 Hz) drops a cell with probability `amount`.
 * A dropped cell is replaced by per-pixel grey noise mixed in by `strength`.
 */
struct TapeDropoutSettings {
	float amount = 0.25f;  ///< 0 = clean, 1 = every cell drops
	float length = 48.f;   ///< Streak cell length in px
	float strength = 0.9f; ///< Mix toward the dropout noise, 0..1
	int seed = 1;
};

/**
 * @brief IMAGE `head_switch` — switching noise at the bottom of the frame.
 * @details The last `height` fraction of lines (strongest at the very bottom)
 * is shifted sideways by per-line noise up to `shift` px and mixed with
 * per-pixel noise by `noise`. Above the band the picture is untouched.
 */
struct HeadSwitchSettings {
	float height = 0.06f; ///< Band height, fraction of the frame from the bottom
	float shift = 6.f;	  ///< Max sideways shift in px inside the band
	float noise = 0.6f;	  ///< Noise mix at the bottom line, 0..1
	int seed = 1;
};

/**
 * @brief IMAGE `timebase` — sync and timebase error as one UV remap.
 * @details `roll` plus `rollSpeed` (frame fractions per second) scrolls the
 * picture vertically with wrap. `hShift` slides every line sideways in px.
 * Lines below `tearPos` (0 at the top) take an extra `tearShift` px.
 * `jitter` adds a per-line, per-tape-frame random offset in px.
 */
struct TimebaseSettings {
	float roll = 0.f;	   ///< Static vertical offset, frame fractions
	float rollSpeed = 0.f; ///< Vertical roll speed, frame fractions per second
	float hShift = 0.f;	   ///< Whole-frame horizontal shift in px
	float tearPos = 0.5f;  ///< Tear line, 0 = top of frame
	float tearShift = 0.f; ///< Extra horizontal shift in px below the tear
	float jitter = 0.f;	   ///< Per-line random offset amplitude in px
	int seed = 1;
};

/** @brief IMAGE `ghost` — RF multipath echoes. First echo sits `distance` px right. */
struct GhostSettings {
	float distance = 24.f; ///< First echo offset in px
	float gain = 0.35f;	   ///< First echo strength
	int taps = 3;		   ///< Echo count, 1..4
	float falloff = 0.6f;  ///< Per-echo decay multiplier
};

/**
 * @brief IMAGE `solarize` — Sabattier fold.
 * @details Per channel, tones past `threshold` mix toward their negative by
 * `amount`, ramping across `softness` so the fold is not a hard cut.
 */
struct SolarizeSettings {
	float threshold = 0.5f;
	float amount = 1.f;		///< 0 = untouched, 1 = fully inverted past the threshold
	float softness = 0.05f; ///< Ramp width around the threshold
};

/** @brief IMAGE `color_matrix` — 3x3 channel mixer (identity by default). */
struct ColorMatrixSettings {
	float rR = 1.f, rG = 0.f, rB = 0.f; ///< Output R from R, G, B
	float gR = 0.f, gG = 1.f, gB = 0.f; ///< Output G from R, G, B
	float bR = 0.f, bG = 0.f, bB = 1.f; ///< Output B from R, G, B
};

struct RotateSettings {
	int rotate90Count = 1; ///< 0-3 quarter turns CW
	bool mirrorH = false;
	bool mirrorV = false;
};

struct DuplicateSettings {
	int hCount = 2;
	int vCount = 2;
	bool mirror = true;
};

/**
 * @brief IMAGE `step_repeat` — place N copies on a grid with spacing and per-copy transform.
 * @details Canvas size is unchanged. Copies are source-over composited using source alpha
 * (so a transparent `shape3d` background punches through). Spacing is a fraction of the
 * canvas. `brickX`/`brickY` are half-drop offsets as a fraction of the matching spacing.
 */
struct StepRepeatSettings {
	int countX = 3;
	int countY = 3;
	float spacingX = 0.32f;
	float spacingY = 0.32f;
	float scale = 0.42f;
	float scaleInc = 0.f;
	float rotationDeg = 0.f;
	float rotationInc = 0.f;
	float brickX = 0.5f; ///< Odd-row shift, fraction of spacingX
	float brickY = 0.f;	 ///< Odd-column shift, fraction of spacingY
	float jitter = 0.f;
	int seed = 1;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 0.f;
};

/**
 * @brief Wallpaper groups - same order as ofxOrnament WALLPAPER_GROUP (17).
 * @details GPU path is primary; CPU mirrors for fallback / export parity.
 */
enum class OrnamentGroup {
	P1 = 0,
	P2 = 1,
	PM = 2,
	PG = 3,
	CM = 4,
	PMM = 5,
	PMG = 6,
	PGG = 7,
	CMM = 8,
	P4 = 9,
	P4M = 10,
	P4G = 11,
	P3 = 12,
	P3M1 = 13,
	P31M = 14,
	P6 = 15,
	P6M = 16
};

struct OrnamentSettings {
	int group = static_cast<int>(OrnamentGroup::P4M);
	int tileSize = 128;
	float angleDeg = 0.f;
	float offsetX = 0.f;	   ///< Motif crop shift from centre, px (clamped in bounds)
	float offsetY = 0.f;	   ///< Motif crop shift from centre, px (clamped in bounds)
	float filterOffsetX = 0.f; ///< Wallpaper lattice shift on the canvas, px
	float filterOffsetY = 0.f; ///< Wallpaper lattice shift on the canvas, px
	/// DRAW path only: stroke width when tiling captured geometry.
	float strokeWidth = 1.5f;
};

/** @brief Cell shape for `pixelate` when `drawStyle` is "Normal". */
enum class PixelStyle { Rectangle = 0, Circle = 1, Halftone = 2 };

/** @brief What drives one `pixelate` distribution axis. */
enum class PixelateDistKind {
	Curve = 0,	  ///< The editable `CCurve` places the tile edges
	Sine = 1,	  ///< Waveform window (see `PixelateDistAxis`)
	Triangle = 2, ///< Waveform window
	Saw = 3,	  ///< Waveform window
	Path = 4,	  ///< Loaded path samples, windowed like a wave
	Count = 5
};

/**
 * @brief One `pixelate` distribution axis: a window on a waveform or loaded path.
 * @details Only read when `kind` is not Curve. The window sample is
 * `shape(pos + t / zoom)` with `t` running 0..1 along the axis; `atten` is how hard that
 * sample pulls tile edges off an even spacing (0 = even tiles, 1 = follows the window).
 * `pathSamples` are the loaded path's heights in -1..1, evenly spaced along its length;
 * the file path itself is not kept.
 */
struct PixelateDistAxis {
	int kind = static_cast<int>(PixelateDistKind::Curve);
	float pos = 0.f;   ///< Slide along the waveform (turns on a wave, 0..1 on a path)
	float zoom = 1.f;  ///< 1 = whole shape once across the axis; higher = a shorter slice
	float atten = 1.f; ///< Pull strength, 0..1
	std::vector<float> pathSamples; ///< Path heights in -1..1 (empty = flat)
};

/**
 * @brief DRAW `pixelate` options - one cell per tile.
 * @details Two renderers behind one effect, picked by `drawStyle`. "Normal" paints the
 * sampled colour using the `style` shape and `gapX`/`gapY`. Any separator name from the
 * registry paints CMYK inks instead and uses `mirror` / `strength` / `barGap` /
 * `offset`; `style` and gap do not apply there. `offset` is degrees of advance per
 * cell (pie start angle, wave phase, path start).
 *
 * Distribution: per axis, either `curveX` / `curveY` or a waveform window (`distX` /
 * `distY`) gives one weight per tile. Weights clamp at zero and are normalised so the
 * segment lengths sum to the axis, so edges stay ordered and end on the frame edge.
 * `skewX` / `skewY` are the X and Y axis angles in degrees (0 = today's grid); equal
 * angles spin the grid, different angles shear it into a parallelogram.
 */
struct PixelateSettings {
	int tilesX = 32;
	int tilesY = 32;
	int style = static_cast<int>(PixelStyle::Rectangle);
	float gapX = 0.f;
	float gapY = 0.f;
	std::string drawStyle = "Normal";
	bool mirror = false;
	float strength = 1.f;
	float barGap = 0.f;
	float offset = 0.f; ///< Degrees advanced per cell (pie / waves / path)
	/// X/Y tile distribution curves (`rig.anim.curve`) - used when the axis kind is Curve.
	CCurve curveX{};
	CCurve curveY{};
	PixelateDistAxis distX{};
	PixelateDistAxis distY{};
	float skewX = 0.f; ///< X axis angle, degrees (0 = points right)
	float skewY = 0.f; ///< Y axis angle, degrees (0 = points down)
};

/**
 * @brief DRAW `pixelate_flow` options - squares sized by local flow strength.
 * @details Source luma is averaged per tile, a Sobel over that tile grid gives a flow
 * vector per cell, and each cell draws a square whose side runs `minSize`..`maxSize`
 * (fractions of the cell) with the normalised flow magnitude. Swap min above max to
 * invert (flat areas get the big squares). `smooth` box-blurs the field by that many
 * cells; `rotate` turns each square to its flow direction.
 */
struct PixelateFlowSettings {
	int tilesX = 48;
	int tilesY = 48;
	float minSize = 0.15f; ///< Square side at zero flow, fraction of cell
	float maxSize = 1.f;   ///< Square side at peak flow, fraction of cell (may exceed 1)
	float gain = 2.f;	   ///< Multiplier on normalised magnitude before the size lerp
	int smooth = 1;		   ///< Field box-blur radius in cells
	bool rotate = true;	   ///< Turn squares to the local flow angle
};

/** @brief IMAGE/DRAW bulge-squeeze via transfer curves (shared options shape). */
struct BulgeSettings {
	CCurve curveX{};
	CCurve curveY{};
	float skewX = 0.f;
	float skewY = 0.f;
	float amount = 1.f; ///< Mix of warped vs identity UV/placement
};

/**
 * @brief IMAGE `ripple` — sine displacement, GPU or CPU.
 * @details `directionX` / `directionY` are the crest shift in pixels. The horizontal
 * push follows a sine down the frame; the vertical push follows a sine across it.
 * `phaseOffset` unlocks those two waves. `radial` blends in rings from `center`,
 * scaled by the same direction (1, 1 pushes evenly). `phase` is in turns;
 * `speed` adds turns per second from the document clock.
 */
struct RippleSettings {
	float directionX = 18.f;
	float directionY = 12.f;
	float frequency = 5.f;	   ///< Cycles across the frame
	float phase = 0.f;		   ///< Turns
	float phaseOffset = 0.25f; ///< Extra turns on the vertical wave
	float speed = 0.f;		   ///< Turns per second; 0 stays still
	float radial = 0.f;		   ///< 0 = axis waves, 1 = rings
	float centerX = 0.5f;
	float centerY = 0.5f;
};

/**
 * @brief IMAGE `grid_offset` — slide odd rows and odd columns by a fraction of a cell.
 * @details Frame size stays put. `offsetX` moves every odd row sideways, `offsetY`
 * moves every odd column vertically, each as a fraction of that cell (0.5 is a
 * half drop). A strip that leaves one edge comes back on the other. Zero offset
 * leaves the picture where it was.
 */
struct GridOffsetSettings {
	int cols = 8;
	int rows = 8;
	float offsetX = 0.5f; ///< Odd-row shift, fraction of a column
	float offsetY = 0.f;  ///< Odd-column shift, fraction of a row
};

/**
 * @brief IMAGE `tunnel` — the demoscene donut-mesh tunnel.
 * @details A flat ring of samples. U is the angle around the centre. V is
 * `depth/radius` (mode 0), `depth*log(radius)` (mode 1), or radius itself
 * (mode 2, the donut lying flat). `speed` scrolls V, `spin` turns U.
 * `hole` / `outer` clip the ring in radii of the inscribed circle (0.5
 * reaches the top and bottom). `outer` >= 1 leaves the frame uncut.
 */
struct TunnelSettings {
	float centerX = 0.5f;
	float centerY = 0.5f;
	float speed = 0.25f; ///< V cycles per second
	float spin = 0.02f;	 ///< U turns per second
	float depth = 0.35f; ///< How many times the picture repeats down the tube
	float twist = 0.f;	 ///< Extra U turns proportional to V
	float hole = 0.f;	 ///< Inner radius, 0 = no hole
	float outer = 2.f;	 ///< Outer radius; 2 covers a 16:9 frame
	int mode = 0;		 ///< 0 = 1/r tunnel, 1 = log tunnel, 2 = flat donut
};

/**
 * @brief IMAGE `kaleidoscope` — fold the picture into a pie of mirrored slices.
 * @details Angle around `center` is wrapped into `segments` and reflected, so
 * one wedge fills the frame. `spin` turns the fold. `zoom` scales the radius
 * before the sample (1 leaves the picture at its own size).
 */
struct KaleidoscopeSettings {
	float centerX = 0.5f;
	float centerY = 0.5f;
	int segments = 8;
	float spin = 0.05f; ///< Turns per second
	float zoom = 1.f;
};

struct MeshDrawSettings {
	int gridX = 24;
	int gridY = 24;
	bool drawHorizontal = true;
	bool drawVertical = true;
	bool showCoords = false; ///< Stamp pixel coordinates on a stride of vertices
};

/**
 * @brief DRAW `trunc_tiling` options - edge-to-edge tiling with every corner cut back.
 * @details Cutting each corner by fraction `t` of both adjacent edges opens a gap at
 * every vertex: an n-gon where n tiles meet. A k-gon tile becomes a 2k-gon, so squares
 * open into octagons and triangles into hexagons. `t` runs 0 (tiles closed, no gaps) to
 * 0.5 (cuts meet at edge midpoints). Tiles keep their centroid, which is where the
 * source image is sampled for colour.
 */
struct TruncTilingSettings {
	int base = static_cast<int>(TruncTilingBase::Rosette);
	float edgePx = 48.f;  ///< Tile edge length in output pixels
	float rotation = 0.f; ///< Whole-tiling rotation, degrees
	int drive = static_cast<int>(TruncTilingDrive::Ramp);
	float truncMin = 0.f;	///< Amount at ramp start / darkest source
	float truncMax = 0.42f; ///< Amount at ramp end / brightest source
	float rampAngle = 0.f;	///< Ramp direction, degrees (0 = left to right)
	float inset = 0.f;		///< Extra shrink toward each centroid, fraction of edge
	bool outline = false;
	float outlineWidth = 1.f;
};

/**
 * @brief DRAW `fourier_trace` — region boundaries redrawn as sums of rotating epicycles.
 */
struct FourierTraceSettings {
	float threshold = 0.5f;	   ///< Luma cut that binarises the source before tracing
	bool invert = false;	   ///< Trace bright regions instead of dark ones
	float detail = 0.5f;	   ///< Trace resolution vs source, 0.1..1 — the main speed dial
	int harmonics = 12;		   ///< K, harmonics kept per side (1..kFourierHarmonicMax)
	float rolloff = 0.15f;	   ///< Gaussian taper on high harmonics, 0 = hard cut (rings)
	float phase = 0.f;		   ///< Spin harmonic k by k*phase degrees — animate for epicycle churn
	int samples = 256;		   ///< N, points each contour is resampled to before the DFT
	float minPerimeter = 32.f; ///< Drop contours shorter than this in output px (despeckle)
	int maxContours = 48;	   ///< Keep only the largest N contours (cost ceiling)
	bool traceHoles = true;	   ///< Include interior boundaries, not just outer ones
	int colorMode = static_cast<int>(FourierTraceColor::Source);
	float strokeR = 0.05f, strokeG = 0.05f, strokeB = 0.05f;
	float strokeWidth = 1.5f;
	bool showEpicycles = false; ///< Overlay the construction circles on the largest contour
};

/**
 * @brief DRAW `scan_modulate` — evenly spaced scanlines pushed off-axis by source luma.
 * @details The whole look is one displacement: line `i` rests at a fixed offset and each
 * sample along it moves perpendicular by `amplitude * drive`, so bright regions bunch the
 * lines into ridges and dark regions leave them flat. `carrier*` rides a fine ripple on top
 * of that, amplitude-modulated by the same drive. Additive blending is the default because
 * overlapping ridges are meant to accumulate and clip to white.
 */
struct ScanModulateSettings {
	int lines = 200; ///< Scanlines across the frame (1..kScanModulateLineMax)
	int axis = static_cast<int>(ScanModulateAxis::Horizontal);
	float density = 1.5f;	   ///< Samples per output pixel along each line
	float amplitude = 34.f;	   ///< Displacement in px at full drive
	bool bipolar = false;	   ///< Signed about the rest line instead of pushing one way
	float gamma = 1.f;		   ///< Shapes luma into drive; >1 darkens the midtones
	float smooth = 1.5f;	   ///< Low-pass the drive along the line, px (0 = raw)
	float carrierFreq = 0.f;   ///< Ripple cycles per 100 px along the line
	float carrierAmount = 0.f; ///< Ripple displacement in px at full drive
	float phase = 0.f;		   ///< Degrees; shifts carrier and beads — animate to make it crawl
	float beadFreq = 0.f;	   ///< Beads per 100 px, 0 = solid line
	float beadDuty = 0.55f;	   ///< Fraction of each bead period that is drawn
	float width = 1.1f;		   ///< Core stroke width in px
	float widthDrive = 0.9f;   ///< Extra px of width at full drive
	float floorLevel = 0.f;	   ///< Drive at or below this draws nothing (punches holes)
	int colorMode = static_cast<int>(ScanModulateColor::Source);
	float lineR = 1.f, lineG = 0.42f, lineB = 0.38f; ///< Fixed colour / gradient high end
	float lowR = 0.10f, lowG = 0.01f, lowB = 0.16f;	 ///< Gradient low end
	float saturation = 1.3f;						 ///< Push source colour before stroking
	/// Exposure on the stroke colour, applied last and deliberately left unclamped: under
	/// additive blending this is the dial that takes a normally-lit photo to the neon look.
	float gain = 1.6f;
	float glowRadius = 3.5f;   ///< Halo reach past the core, px
	float glowStrength = 0.6f; ///< Halo intensity at the core edge
	int blend = static_cast<int>(ScanModulateBlend::Additive);
};

/**
 * @brief DRAW `audio_input` — live capture as vector strokes.
 * @details Reads the host audio bus (`rigAudio` publishes `AudioSpectrum`). Waveform is a
 * classic oscilloscope, Spectrum a polyline through FFT bins, XY a stereo
 * Lissajous. Strokes feed the XY scope and later Draw ornament.
 */
struct AudioInputSettings {
	int mode = static_cast<int>(AudioInputMode::Waveform);
	int channel = static_cast<int>(AudioInputChannel::Mix);
	float gain = 1.f;
	float thickness = 2.f;
	float smooth = 0.25f; ///< 0..1 low-pass along the displayed samples
	bool fill = false;	  ///< Spectrum: closed bars instead of a line
	bool mirror = false;  ///< Waveform / spectrum: reflect about the rest line
	float fgR = 0.2f, fgG = 1.f, fgB = 0.45f, fgA = 1.f;
};

/**
 * @brief DRAW `point_cloud` — image samples queried with a nanoflann kd-tree.
 * @details Samples are a weighted reservoir of pixels (gamma-shaped luma, optional invert),
 * so the cloud clumps on the bright parts of the picture.
 * `reach` is a fraction of the short frame side: link length, flock radius, star cap,
 * cluster epsilon, or arrow cap. Zero reach means "no distance limit" for web, flock,
 * and hop. `strength` is flock pull (negative repels), star size, field arrow, or hop
 * wander from nearest toward farthest neighbour.
 * Samples sit on a jittered grid (seed + cell), so a moving picture fades cells in
 * place instead of reshuffling the cloud. Flock keeps a velocity per cell across frames.
 * `bands` plus `hueSpeed` (turns per second) scroll hue stripes across the frame.
 */
struct PointCloudSettings {
	int algo = static_cast<int>(PointCloudAlgo::Web);
	int count = 640;
	float threshold = 0.28f;
	float gamma = 1.f;
	bool invert = false;
	float jitter = 0.2f;
	int seed = 1;
	int neighbors = 3;
	float reach = 0.1f;
	int steps = 4;
	float strength = 0.65f;
	int minPoints = 3; ///< Cluster: other samples required inside `reach`
	int probes = 28;   ///< Field: samples per axis
	float pointSize = 2.f;
	float lineWidth = 1.15f;
	int colorMode = static_cast<int>(PointCloudColor::Bands);
	int bands = 4;			///< Hue stripes across the width (Bands)
	float hueSpeed = 0.08f; ///< Turns per second added to every band
	float strokeR = 0.35f, strokeG = 0.9f, strokeB = 1.f;
	bool keepImage = false;
	bool additive = true;
	float gain = 1.35f;
	bool showCoords = false; ///< Stamp pixel coordinates on a stride of samples
};

/**
 * @brief DRAW `contour` — marching-squares outlines of the picture.
 * @details Same tracer as `fourier_trace`, but the boundaries themselves are
 * the strokes. `detail` downsamples the mask; `simplify` is Ramer–Douglas–Peucker
 * in output pixels (0 keeps the walk).
 */
struct ContourDrawSettings {
	float threshold = 0.5f;
	bool invert = false;
	float detail = 0.35f;
	float simplify = 0.35f;
	float minPerimeter = 32.f;
	int maxContours = 24;
	float strokeR = 0.85f, strokeG = 1.f, strokeB = 0.7f;
	float strokeWidth = 1.5f;
};

/**
 * @brief DRAW `bezier_chrome` — contours drawn as cubics with direct-select handles.
 * @details Same marching-squares walk as `contour`, then each simplified loop becomes
 * Catmull-Rom cubics. Anchors are white-ringed squares, handles are blue knobs on stems,
 * matching the SVG editor's Direct Select chrome. The curve itself uses `stroke`.
 */
struct BezierChromeSettings {
	float threshold = 0.5f;
	bool invert = false;
	float detail = 0.35f;
	float simplify = 0.45f;
	float minPerimeter = 32.f;
	int maxContours = 16;
	float strokeR = 1.f, strokeG = 1.f, strokeB = 1.f;
	float strokeWidth = 1.25f;
	bool showHandles = true;
	float nodePx = 3.5f;
};

/**
 * @brief DRAW `spiral` — one Archimedean spiral offset by sampled luma.
 * @details Radius grows with angle; each sample is pushed out by
 * `(luma - threshold) * amplitude` so the beam is a single continuous path.
 */
struct SpiralDrawSettings {
	int turns = 24;
	int samples = 1024;
	float amplitude = 28.f;
	float threshold = 0.15f;
	float gamma = 1.f;
	bool invert = false;
	float strokeR = 0.85f, strokeG = 1.f, strokeB = 0.7f;
	float strokeWidth = 1.2f;
};

/**
 * @brief DRAW `hatch` — parallel lines kept only where luma is past the cut.
 * @details Empty background does not draw. `angle` is degrees; `minRun` drops
 * specks shorter than that in pixels.
 */
struct HatchSettings {
	float spacing = 6.f;
	float angle = 0.f;
	float threshold = 0.4f;
	int minRun = 4;
	bool invert = false;
	float strokeR = 0.85f, strokeG = 1.f, strokeB = 0.7f;
	float strokeWidth = 1.1f;
};

struct RingsDrawSettings {
	int ringCount = 24;
	float gapRatio = 0.4f;
};

struct LineScanSettings {
	int lineCount = 80;
	bool vertical = false;
	bool sizeFromBrightness = true;
};

struct AsciiSettings {
	int charsX = 80;
	int charsY = 40;
	bool invert = false;
	std::string fontFile;  ///< empty = default; filename under fonts/ or absolute TTF/OTF
	float fontSize = 32.f; ///< atlas bake size (glyphs), not UI size
};

/**
 * @brief POD for the DRAW Python script step.
 * @details `script` is the whole .py source (edited via the host code
 * editor); `scale` is the work-resolution divisor (1..12) applied before
 * the script runs and upscaled back after - the knob that keeps pure-Python
 * per-pixel loops inside the frame budget. Hosts may raise it live when a
 * script is slow; it is the finest divisor the layer will use, not a promise.
 */
struct PythonSettings {
	/// Starter script so a fresh layer draws something interesting at once.
	/// An empty deck is black: a tiny tint on black looks like "nothing loaded",
	/// so this paints a real wave and keeps a floor so the glow stays visible.
	std::string script =
		"# Python layer - DRAW: change the picture with code.\n"
		"# -------------------------------------------------\n"
		"# WHAT YOU SEE: a warm orange wave sliding across the picture (or\n"
		"# across a dark glow if the deck was empty). Change the numbers!\n"
		"#\n"
		"# HOW IT WORKS:\n"
		"#   * `out` starts as a COPY of the incoming picture.\n"
		"#   * `w`, `h` are its size in pixels; `time` counts seconds.\n"
		"#   * set(x, y, r, g, b, a=255, size=1) paints a square of pixels.\n"
		"#   * get_src(x, y) reads the incoming picture; get(x, y) reads out.\n"
		"# TRY THIS: change 160 below, or the 0.07, then watch it move.\n"
		"# -------------------------------------------------\n"
		"import math\n"
		"\n"
		"step = 2  # bigger blocks, faster script; set(..., size=step) fills them\n"
		"for y in range(0, h, step):\n"
		"    for x in range(0, w, step):\n"
		"        wave = 0.5 + 0.5 * math.sin(x * 0.07 + time * 2.0)\n"
		"        r, g, b, a = get_src(x, y)\n"
		"        # Floor: empty (black) decks still glow instead of staying black.\n"
		"        r = max(r, 24)\n"
		"        g = max(g, 10)\n"
		"        b = max(b, 32)\n"
		"        set(x, y, min(255, r + int(160 * wave)), min(255, g + int(50 * wave)),\n"
		"            min(255, b + int(40 * wave)), 255, step)\n";
	/// Work-resolution divisor: script runs on w/scale x h/scale pixels (1..12).
	/// 6 default: at 1080p that is 320x180 - chunky, but live.
	int scale = 6;
};

struct DrawNoiseSettings {
	float amount = 8.f; ///< Pixel displacement
	float scale = 4.f;
	int seed = 0;
};

struct DotsGenSettings {
	int countX = 16;
	int countY = 16;
	float diameter = 8.f;
	float bgR = 1.f, bgG = 1.f, bgB = 1.f, bgA = 1.f;
	float dotR = 0.f, dotG = 0.f, dotB = 0.f, dotA = 1.f;
};

struct StripesGenSettings {
	int count = 12;
	bool horizontal = true;
	float bgR = 1.f, bgG = 1.f, bgB = 1.f, bgA = 1.f;
	float stripeR = 0.f, stripeG = 0.f, stripeB = 0.f, stripeA = 1.f;
};

/**
 * @brief GENERATE `gradient` — two-stop ramp, or a generative colour field.
 * @details `kind` picks the field. Linear with default knobs is the old
 * left-to-right (or top-to-bottom) ramp. Warp bends the field; `timeSpeed`
 * scrolls `phase`. Four corner uses c0..c3 as TL, TR, BL, BR. Other kinds
 * use c0/c1 as the ramp and c2 as an optional mid (`mid` 0..1).
 */
struct GradientGenSettings {
	int kind = static_cast<int>(GradientKind::Linear);
	float r0 = 0.f, g0 = 0.f, b0 = 0.f, a0 = 1.f;
	float r1 = 1.f, g1 = 1.f, b1 = 1.f, a1 = 1.f;
	float r2 = 0.15f, g2 = 0.35f, b2 = 0.85f, a2 = 1.f;
	float r3 = 0.95f, g3 = 0.4f, b3 = 0.15f, a3 = 1.f;
	bool horizontal = true;
	float angle = 0.f; ///< Degrees added to the linear axis
	float centerX = 0.5f;
	float centerY = 0.5f;
	float scale = 1.f;
	float repeat = 1.f;
	float phase = 0.f;
	float timeSpeed = 0.f;
	float warp = 0.f;
	float warpScale = 4.f;
	float gamma = 1.f;
	float mid = 0.f;	 ///< 0 = two-stop; 1 = full mid colour at t=0.5
	float hueSpin = 0.f; ///< Extra hue travel along the ramp (turns)
	bool mirror = false;
};

struct CheckerboardGenSettings {
	int cellsX = 8;
	int cellsY = 8;
	float aR = 1.f, aG = 1.f, aB = 1.f, aA = 1.f;
	float bR = 0.f, bG = 0.f, bB = 0.f, bA = 1.f;
};

/**
 * @brief Classic video-synth XY waveforms (patch freq/phase/amp from nodes).
 * @details Each axis is an independent oscillator; `combine` merges them into luma
 * that tints `fg` over `bg`. `timeSpeed` advances phase from the document clock.
 */
struct WaveformGenSettings {
	int waveX = static_cast<int>(WaveShape::Sine);
	int waveY = static_cast<int>(WaveShape::Sine);
	float freqX = 2.f;
	float freqY = 3.f;
	float phaseX = 0.f; ///< Turns (0-1) plus time*speed
	float phaseY = 0.f;
	float ampX = 1.f;
	float ampY = 1.f;
	int combine = static_cast<int>(WaveCombine::Add);
	float timeSpeed = 0.25f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
	float fgR = 1.f, fgG = 1.f, fgB = 1.f, fgA = 1.f;
};

/** @brief Layered sines plasma (LZX / Vidiot classic). */
struct PlasmaGenSettings {
	float scale = 4.f;
	float timeSpeed = 0.4f;
	float contrast = 1.f;
	float rBias = 0.f, gBias = 0.33f, bBias = 0.66f; ///< Hue offsets into the field
};

/**
 * @brief GENERATE `hyperdim` — coloured surface from a function of u, v, and a slice.
 * @details `creature` picks the function. `slice` is the extra input (added to
 * `time * timeSpeed`), the same idea as scrubbing one axis of a higher-dimensional
 * function. `a`, `b`, and `c` are that creature's three shape knobs, each 0..1.
 * `spin` orbits the camera in revolutions per second. Drag these into the node editor.
 * `audio` is the listen amount for Weierstrass, Taylor, and Fourier
 * (0 plays the series as written, 1 hands each order to bass, mid, and treble).
 */
struct HyperdimGenSettings {
	int creature = static_cast<int>(HyperdimCreature::Clifford);
	float timeSpeed = 0.35f;
	float slice = 0.f;
	float a = 0.45f;
	float b = 0.55f;
	float c = 0.08f;
	float spin = 0.08f;
	float tilt = 0.35f;
	float zoom = 1.f;
	int detail = 28;	 ///< Grid segments per axis, 8..40
	float audio = 0.85f; ///< Series listen, 0..1. Weierstrass, Taylor, Fourier.
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
};

/**
 * @brief GENERATE `cells` — Worley feature points on a jittered grid.
 * @details Each cell keeps the nearest and second-nearest point. The gap
 * between those two distances is the wall (`edge`). `radius` fattens the
 * nearest point into a disc; `falloff` is how soft that disc's rim is.
 * `radius` 0 is cell walls. A large radius with `edge` 0 is bokeh.
 * `timeSpeed` drifts the points inside their cells.
 */
struct CellsGenSettings {
	float scale = 7.f; ///< Cells across the frame
	float timeSpeed = 0.12f;
	float jitter = 1.f;	   ///< 0 = lattice, 1 = points wander the whole cell
	float edge = 0.07f;	   ///< Wall thickness, in cell radii
	float radius = 0.f;	   ///< Disc radius; 0 draws walls only
	float falloff = 0.12f; ///< Disc rim softness
	float bgR = 0.02f, bgG = 0.03f, bgB = 0.04f, bgA = 1.f;
	float fgR = 0.95f, fgG = 0.72f, fgB = 0.28f, fgA = 1.f;
	float edgeR = 0.2f, edgeG = 0.85f, edgeB = 0.78f, edgeA = 1.f;
};

/**
 * @brief GENERATE `text` — variable-font outlines (rigVarFont) as a deck picture.
 * @details Axis values live in `axes` and also as 4-char OpenType tags on the
 * step JSON (`wght`, `wdth`, …) so a Sound patch can drive a master blend.
 * `font` is a filename under the app fonts dir, or an absolute path.
 */
struct TextGenAxis {
	std::string tag; ///< 4-char OpenType tag, e.g. "wght"
	float value = 0.f;
};

struct TextGenSettings {
	std::string text = "TEXT";
	std::string font = "InterVariable.ttf";
	float fontSize = 180.f;
	float thickness = 2.f;
	/// Filled glyphs (Slug on desktop GL; atlas / CPU on Pi). Outline stroke when false.
	bool filled = false;
	/// On-curve squares, off-curve diamonds, and cubic handle lines (outline mode).
	bool handles = true;
	float handleSize = 6.f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
	float fgR = 1.f, fgG = 1.f, fgB = 1.f, fgA = 1.f;
	std::vector<TextGenAxis> axes;
};

/** @brief Parametric XY scope / Lissajous bright curve. */
struct LissajousGenSettings {
	float freqX = 3.f;
	float freqY = 2.f;
	float phase = 0.25f; ///< Turns between X and Y
	float timeSpeed = 0.2f;
	float thickness = 2.5f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
	float fgR = 0.2f, fgG = 1.f, fgB = 0.4f, fgA = 1.f;
};

/** @brief Scrolling raster / TV colour bars. */
struct RasterBarsGenSettings {
	int count = 6;
	float speed = 0.35f;	 ///< Bars / second
	float thickness = 0.35f; ///< Fraction of each band that is lit
	bool horizontal = true;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
	float barR = 1.f, barG = 0.2f, barB = 0.6f, barA = 1.f;
};

/** @brief Full-frame RGB oscillators (wash / key colour). */
struct ColorOscGenSettings {
	float rateR = 0.2f;
	float rateG = 0.31f;
	float rateB = 0.17f;
	float phaseR = 0.f, phaseG = 0.33f, phaseB = 0.66f;
	float amp = 1.f;
	float lift = 0.f; ///< Base level under the osc
};

/**
 * @brief GENERATE `dual_osc` — four pattern oscillators with per-channel mods.
 * @details Each channel is a spatial oscillator: shape, frequency (cycles across
 * the frame), rotation (degrees), polarization (0 cartesian .. 1 polar), scroll
 * (cycles per second), and a fractal domain fold. The internal modulator is a
 * sine whose rate is Hz; the mod* amounts add onto scroll (cycles), rotation
 * (degrees), polarization (0..1), and fractal axis (degrees). Gain is bipolar
 * about mid grey. Luma key, crop, and stretch are per channel. `mix` crossfades
 * A toward the combine with B. `mixC` and `mixD` stack C and D on that
 * picture; 0 leaves the A/B result alone.
 */
struct DualOscGenSettings {
	int shapeA = static_cast<int>(VideoOscShape::Sine);
	int shapeB = static_cast<int>(VideoOscShape::Square);
	float freqA = 3.f;
	float freqB = 5.f;
	float rotationA = 0.f;
	float rotationB = 90.f;
	float polarA = 0.f;
	float polarB = 0.f;
	float scrollA = 0.15f;
	float scrollB = -0.1f;
	float fractalA = 0.f;
	float fractalB = 0.f;
	float fractalAxisA = 0.f;
	float fractalAxisB = 0.f;
	float modRateA = 0.2f;
	float modRateB = 0.13f;
	float modScrollA = 0.f;
	float modScrollB = 0.f;
	float modRotationA = 0.f;
	float modRotationB = 0.f;
	float modPolarA = 0.f;
	float modPolarB = 0.f;
	float modFractalAxisA = 0.f;
	float modFractalAxisB = 0.f;
	float gainA = 1.f;
	float gainB = 1.f;
	float keyLoA = 0.f;
	float keyHiA = 1.f;
	float keyLoB = 0.f;
	float keyHiB = 1.f;
	float cropXA = 0.f;
	float cropYA = 0.f;
	float cropXB = 0.f;
	float cropYB = 0.f;
	float stretchXA = 1.f;
	float stretchYA = 1.f;
	float stretchXB = 1.f;
	float stretchYB = 1.f;
	int sidesA = 5;
	int sidesB = 6;
	int shapeC = static_cast<int>(VideoOscShape::Triangle);
	int shapeD = static_cast<int>(VideoOscShape::Saw);
	float freqC = 7.f;
	float freqD = 2.5f;
	float rotationC = 45.f;
	float rotationD = -20.f;
	float polarC = 0.f;
	float polarD = 0.f;
	float scrollC = 0.08f;
	float scrollD = -0.06f;
	float fractalC = 0.f;
	float fractalD = 0.f;
	float fractalAxisC = 0.f;
	float fractalAxisD = 0.f;
	float modRateC = 0.17f;
	float modRateD = 0.11f;
	float modScrollC = 0.f;
	float modScrollD = 0.f;
	float modRotationC = 0.f;
	float modRotationD = 0.f;
	float modPolarC = 0.f;
	float modPolarD = 0.f;
	float modFractalAxisC = 0.f;
	float modFractalAxisD = 0.f;
	float gainC = 1.f;
	float gainD = 1.f;
	float keyLoC = 0.f;
	float keyHiC = 1.f;
	float keyLoD = 0.f;
	float keyHiD = 1.f;
	float cropXC = 0.f;
	float cropYC = 0.f;
	float cropXD = 0.f;
	float cropYD = 0.f;
	float stretchXC = 1.f;
	float stretchYC = 1.f;
	float stretchXD = 1.f;
	float stretchYD = 1.f;
	int sidesC = 5;
	int sidesD = 4;
	bool enabledA = true;
	bool enabledB = true;
	bool enabledC = true;
	bool rgb = false; ///< A is red, B is green, C is blue
	int combine = static_cast<int>(VideoOscCombine::Add);
	float mix = 0.5f;
	float mixC = 0.f;
	float mixD = 0.f;
	float timeSpeed = 1.f;
	// bgA defaults to 0: the key mask already keys the frame alpha, and an
	// opaque bg would seal the holes the mask punches.
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 0.f;
	float fgR = 1.f, fgG = 1.f, fgB = 1.f, fgA = 1.f;
};

/**
 * @brief GENERATE `lights` — rotating beams, orbiting spots, or a lamp ring.
 * @details `kind` is `LightsKind`. `count` is 1..`kLightsCountMax`. `spin` is
 * revolutions per second. `spread` is beam width or spot radius. `reach` is
 * beam length or orbit radius. `hueSpread` steps hue per lamp.
 */
struct LightsGenSettings {
	int kind = static_cast<int>(LightsKind::Beams);
	int count = 3;
	float spin = 0.08f;
	float spread = 0.18f;
	float reach = 0.85f;
	float softness = 0.35f;
	float intensity = 1.f;
	float hue = 0.08f;
	float hueSpread = 0.12f;
	float originX = 0.f, originY = 0.f;
	float core = 0.045f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
};

/**
 * @brief IMAGE `feedback` — camera-pointed-at-the-screen mix.
 * @details `gain` above 0 mixes in the warped previous output; below 0 mixes in
 * its negative. `zoom` 1 is 1:1 (above 1 zooms in). `rotation` is a fixed
 * degrees offset; `spin` adds degrees per second. Offsets are in frame fractions.
 */
struct FeedbackSettings {
	int mode = static_cast<int>(FeedbackMode::Direct);
	float gain = 0.75f;
	float zoom = 1.02f;
	float rotation = 0.f;
	float spin = 8.f;
	float offsetX = 0.f;
	float offsetY = 0.f;
	float hue = 0.f; ///< Turns of hue rotation on the feedback sample
};

/** @brief IMAGE `oklab` — four-stop palette indexed by luma, lerped in OKLab. */
struct OklabSettings {
	float r0 = 0.05f, g0 = 0.02f, b0 = 0.1f;
	float r1 = 0.85f, g1 = 0.15f, b1 = 0.35f;
	float r2 = 0.95f, g2 = 0.75f, b2 = 0.2f;
	float r3 = 0.85f, g3 = 0.95f, b3 = 1.f;
	float amount = 1.f; ///< 0 = source, 1 = palette
	float hue = 0.f;	///< Extra OKLab a/b rotation, in turns
};

/**
 * @brief IMAGE `luma_bands` — paint three brightness bands with chosen colours.
 * @details Rec.709 luma below `splitLo` becomes the dark colour, above `splitHi`
 * the light colour, and the span between them the mid colour. `softness` feathers
 * the splits. `shade` 0 is a flat replace; 1 keeps grain by scaling around the
 * luma that should show the picked colour (0 dark, the midpoint mid, 1 light).
 * Defaults sit in the empty gaps of a black / grey-plate / white print.
 */
struct LumaBandsSettings {
	float splitLo = 0.22f;
	float splitHi = 0.78f;
	float softness = 0.04f;
	float shade = 0.f;
	float amount = 1.f;
	float darkR = 0.12f, darkG = 0.28f, darkB = 0.86f;
	float midR = 0.90f, midG = 0.42f, midB = 0.14f;
	float lightR = 0.96f, lightG = 0.90f, lightB = 0.55f;
};

/** @brief IMAGE `luma_key` — keep a brightness window. */
struct LumaKeySettings {
	float lo = 0.25f;
	float hi = 1.f;
	float softness = 0.04f;
	bool invert = false;
	/// Multiply RGB by the mask as well as alpha, so the key reads on an opaque preview.
	bool blackOut = true;
};

/**
 * @brief IMAGE `color_key` — mask or repaint pixels whose colour is near a target.
 * @details Distance is Euclidean in RGB, normalised to 0..1. Inside `tolerance`
 * the match is full; it falls to zero across `softness` beyond it. Mask writes
 * the match into alpha; Replace paints the replacement colour instead.
 */
struct ColorKeySettings {
	float keyR = 0.f, keyG = 1.f, keyB = 0.f, keyA = 1.f;
	float tolerance = 0.25f; ///< Fully matched colour distance (0..1)
	float softness = 0.1f;	 ///< Edge width past tolerance where the match fades out
	int mode = 0;			 ///< 0 = mask to transparent, 1 = replace colour
	float repR = 0.f, repG = 0.f, repB = 0.f, repA = 1.f;
	bool invert = false; ///< Key everything except the target colour
};

/** @brief IMAGE `codex_block` — two colors shared by a square. `cell` 0 is the whole frame. */
struct CodexBlockSettings {
	int cell = 32;
};

/** @brief IMAGE `codex_line` — two colors shared along a row or column. `span` 0 is the whole line.
 */
struct CodexLineSettings {
	int span = 0;
	int vertical = 0;
};

/**
 * @brief IMAGE `codex_resize` — downscale, optional unsharp, nearest back to the frame.
 * @details `mode`: 0 nearest, 1 bilinear, 2 area, 3 area + 3x3 unsharp, 4 area + 5x5 unsharp.
 */
struct CodexResizeSettings {
	int mode = 2;
	float scale = 0.25f;
};

/** @brief IMAGE `codex_bits` — bits per channel, then a split of R, G, and B. */
struct CodexBitsSettings {
	int bits = 2;
	int shift = 4;
};

/** @brief IMAGE `codex_palette` — the frame reduced to its most common colours. */
struct CodexPaletteSettings {
	int colors = 4;
};

/** @brief IMAGE `codex_chroma` — shared colour, local brightness. `cell` 0 is the whole frame. */
struct CodexChromaSettings {
	int cell = 16;
};

/** @brief IMAGE `codex_run` — smear a colour while neighbours stay within `slack`. */
struct CodexRunSettings {
	int slack = 32;
	int vertical = 0;
};

/**
 * @brief IMAGE `codex_pair` — two pixels become one sum, the gap returns as noise.
 * @details `bands` snaps each channel before the pair. 2 is the coarse end.
 */
struct CodexPairSettings {
	int bands = 8;
	int vertical = 0;
};

/**
 * @brief IMAGE `codex_gif` — a cell keeps a few colours, dither fills the gap.
 * @details `cell` 0 is one palette for the whole frame. `colors` is 2–16.
 */
struct CodexGifSettings {
	int cell = 16;
	int colors = 8;
	int dither = 24;
};

/**
 * @brief IMAGE `codex_edge` — flats drop to `bands`, edges stay.
 * @details `edge` is the luma gradient that still counts as a line. `keep` is
 * how much of that line is left (0–1).
 */
struct CodexEdgeSettings {
	int bands = 4;
	int edge = 40;
	float keep = 1.f;
};

/**
 * @brief IMAGE `codex_halftone` — tone becomes dot size.
 * @details Each channel is one bit. `cell` is the screen pitch. `grey` uses one
 * screen for all three channels.
 */
struct CodexHalftoneSettings {
	int cell = 8;
	int grey = 0;
};

/**
 * @brief IMAGE `codex_audio` — loudness chooses how many colours survive.
 * @details `source`: 0 level, 1 bass, 2 mid, 3 treble, 4 onset, 5 wave (one
 * band count per row). Silence leaves the picture. `bands` is the loud end.
 */
struct CodexAudioSettings {
	int source = 0;
	float amount = 1.f;
	int bands = 2;
};

/** @brief IMAGE `crop` — inset from each edge, as a fraction of the frame. */
struct CropSettings {
	float left = 0.f;
	float right = 0.f;
	float top = 0.f;
	float bottom = 0.f;
	/// Scale the window up to fill the frame (Hypno-style crop zoom).
	bool zoom = true;
};

/** @brief IMAGE `aspect` — stretch about the centre. 1 = unchanged. */
struct AspectSettings {
	float stretchX = 1.f;
	float stretchY = 1.f;
};

/**
 * @brief IMAGE `height3d` — the picture as a lit solid.
 * @details `channel` picks the value that becomes height (luma / RGB / chroma).
 * `source` is which picture that channel is read from (this step, Deck A/B, or
 * a camera). Colour stays on the step picture except in Channels mode.
 * `mode` is a relief sheet, a grid of columns, needles, or three RGB cards
 * (`Height3dMode`). `cells` 0 is a full-resolution relief; columns and needles
 * treat 0 as a medium grid. Rotation is degrees; `spinSpeed` is revolutions
 * per second about Y. `lightSpin` orbits the key about Y. `shade` mixes the
 * raw pixel colour into the lighting.
 */
struct Height3dSettings {
	int mode = static_cast<int>(Height3dMode::Relief);
	int source = static_cast<int>(Height3dSource::Picture);
	int cameraDevice = 0;
	std::string cameraName;
	int channel = static_cast<int>(Height3dChannel::Luma);
	float height = 0.62f;
	float base = 0.04f; ///< Plinth under the darkest pixel. Card thickness uses `thickness`.
	float gamma = 1.f;
	bool invert = false;
	/// Mirror the extrusion below the picture plane, so the back face carries
	/// the relief too and the solid reads while it turns.
	bool doubleSided = false;
	int cells = 0;
	float thickness = 0.82f;
	float smooth = 0.45f; ///< Relief only: blur the height field, 0 = every pixel.
	float rotX = 50.f;
	float rotY = 24.f;
	float rotZ = 0.f;
	float spinSpeed = 0.06f;
	float camDist = 4.8f;
	float fovDeg = 34.f;
	float size = 1.2f;
	float shade = 0.6f; ///< 0 = flat pixel colour, 1 = full Lambert + spec.
	float lightX = 0.4f, lightY = 0.9f, lightZ = 0.28f;
	float lightSpin = 0.f; ///< Revolutions per second of the key about Y.
	float ambient = 0.32f;
	float specPower = 28.f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 1.f;
	int levels = 0; ///< 0 = continuous height. 2+ posterises the value.
	int marchSteps = 64;
	/// Sphere-trace skip. Relief is not a true distance field; below 1 closes holes.
	float overstep = 0.28f;
};

/**
 * @brief IMAGE `towers` — top-down pole field with sweeping beacons.
 * @details `columns` × `rows` is the formation (`TowerFormation`), clamped to
 * `kTowerPoleMax`. `beacons` rest between poles; `travel` above 0 walks them
 * through the field. `spin` turns each head. A pixel is solid when the
 * chosen channel is at or above `threshold`, or when it is inside a pole.
 * Threshold 1 leaves only the poles casting shadows. `fade` dims a beam as
 * it travels toward `reach`; `bounce` is how much light the poles reflect.
 */
struct TowersSettings {
	int columns = 6;
	int rows = 4;
	int formation = static_cast<int>(TowerFormation::Grid);
	int beacons = 2;
	float spin = 0.12f;
	float travel = 0.f;
	float spread = 0.16f;
	float reach = 0.7f;
	float fade = 0.5f;	 ///< Beam dimming across its reach (0 = even to the edge)
	float bounce = 0.5f; ///< Light the poles reflect back (0 = flat dark poles)
	float poleSize = 0.028f;
	float softness = 0.35f;
	float hue = 0.08f;
	float hueSpread = 0.1f;
	float ambient = 0.22f;
	float intensity = 1.f;
	float threshold = 1.f;
	int channel = static_cast<int>(TowerChannel::Luma);
	int marchSteps = 16;
};

/**
 * @brief How a picture with its own aspect meets the canvas.
 * @details Fit H locks the width (crop or pad the height). Fit V locks the height.
 * Stretch fills both axes.
 */
enum class FrameFit : int {
	FitH = 0,
	FitV = 1,
	Stretch = 2,
};

/**
 * @brief GENERATE `webcam` — the live camera as a chain picture.
 * @details Later steps sample this frame. A 3D Shape in Wrap mode uses it as In.
 * `width` / `height` of 0 keep the Preferences > Video capture size.
 * `fit` is a FrameFit. Stretch fills the canvas.
 */
struct WebcamGenSettings {
	int device = 0;
	std::string deviceName;
	int width = 0;
	int height = 0;
	int fit = static_cast<int>(FrameFit::Stretch);
};

/**
 * @brief GENERATE `image` — a still file as a chain picture (document feed).
 * @details `fit` is a FrameFit. Stretch fills the canvas. `asset` is optional
 * `CAssetRef` entity id for packaged media. `cropX/Y/W/H` select a sub-rectangle
 * of the picture in 0..1 (the default 0,0,1,1 is the whole picture); Crop Canvas
 * narrows it so the visible content survives a smaller canvas.
 */
struct ImageGenSettings {
	std::string mediaPath;
	int fit = static_cast<int>(FrameFit::Stretch);
	uint32_t asset = 0;
	float cropX = 0.f;
	float cropY = 0.f;
	float cropW = 1.f;
	float cropH = 1.f;
};

/**
 * @brief GENERATE `sequence` — a directory of stills as a chain picture.
 * @details `cropX/Y/W/H` as on `ImageGenSettings`.
 */
struct SequenceGenSettings {
	std::string mediaPath; ///< Directory of PNG/JPEG/BMP frames
	float fps = 12.f;
	int frame = 0;
	bool loop = true;
	int fit = static_cast<int>(FrameFit::Stretch);
	uint32_t asset = 0;
	float cropX = 0.f;
	float cropY = 0.f;
	float cropW = 1.f;
	float cropH = 1.f;
};

/**
 * @brief GENERATE `cast` — inbound cast receive as a chain picture.
 * @details Host wires the grab via pack-level cast hook; this POD only stores
 * the listen label / service name.
 */
struct CastGenSettings {
	std::string label = "PixelPlotter";
	int fit = static_cast<int>(FrameFit::Stretch);
};

/**
 * @brief Named seek point on a GENERATE `video` step.
 * @details Media marks, not show Cues. The operator jumps here; GO does not.
 */
struct VideoMark {
	std::string name;
	float time = 0.f;
};

/**
 * @brief GENERATE `video` — a movie or `.plate` as a chain picture.
 * @details Several of these play at once in one document. `outSec` <= 0 means
 * the file end. `marks` are seek points on this layer.
 * `fit` is a FrameFit. Stretch fills the canvas.
 */
struct VideoGenSettings {
	std::string mediaPath;
	float inSec = 0.f;
	float outSec = 0.f; ///< <= 0 means end of file
	bool loop = true;
	float rate = 1.f;
	bool playing = true;
	float time = 0.f;
	int fit = static_cast<int>(FrameFit::Stretch);
	std::vector<VideoMark> marks;
};

/**
 * @brief GENERATE `shape3d` — raymarched SDF primitive on a (usually transparent) background.
 * @details `size` scales the whole object. `radius` / `thickness` / `twist` / `turns` /
 * `segments` remap per shape (major/minor radii, strip width, helix pitch, knot P/Q,
 * link count). `dimension` morphs the Platonic family (0 tetra .. 4 dodeca).
 * Rotation is degrees; `spinSpeed` is revolutions per second about Y.
 * `lightSpin` orbits the key about Y (0 keeps the saved direction).
 */
struct Shape3dGenSettings {
	int shape = static_cast<int>(Shape3dKind::Cube);
	int stripStyle = static_cast<int>(PaperStripStyle::Twisted);
	float rotX = 25.f;
	float rotY = 35.f;
	float rotZ = 0.f;
	float spinSpeed = 0.15f;
	float camDist = 4.2f;
	float fovDeg = 36.f;
	float size = 1.f;
	float radius = 0.75f;
	float thickness = 0.22f;
	float twist = 2.f;
	float turns = 4.f;
	float segments = 3.f;
	/// Platonic morph 0..4: tetra, octa, cube, icosa, dodeca. Audio-drive this.
	float dimension = 0.f;
	float albedoR = 1.f, albedoG = 0.55f, albedoB = 0.18f;
	float albedo2R = 0.2f, albedo2G = 0.35f, albedo2B = 0.95f;
	float lightX = 0.45f, lightY = 0.85f, lightZ = 0.35f;
	float lightSpin = 0.f; ///< Revolutions per second of the key about Y.
	float ambient = 0.2f;
	float specPower = 24.f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 0.f;
	int marchSteps = 64;
	/// Sphere-trace skip. Twist/curl warps are not 1-Lipschitz SDFs, so values
	/// above 1 punch holes and fold lighting; below 1 tightens the sheet.
	float overstep = 1.f;
	/// Divide warped distances by a Lipschitz bound (solid paper). Off keeps
	/// the leaky twist/curl look.
	bool warpCorrect = false;
	/// 0 = Lit, 1 = Toon, 2 = Wire, 3 = Toon+wire (`Shape3dShade`).
	int shade = 0;
	float lineWidth = 1.5f; ///< Wire / UV-cage thickness in pixels.
	int toonBands = 4;		///< Quantised Lambert steps when toon is on.
	/// UV isoline density (0 = off). Smooth shapes (helix, donut) need this;
	/// platonics already crease from the SDF.
	float wireUv = 0.f;
	/// 0 = albedo only, 1 = wrap In: on the surface, 2 = paint In: on wires,
	/// 3 = treat In: as a 1D waveform along U and ride it on the UV cage.
	int texMode = 0;
	float texScaleU = 1.f;	///< Texture tiles along the shape's u (length / around).
	float texScaleV = 1.f;	///< Texture tiles along the shape's v (circumference / width).
	float texScrollU = 0.f; ///< UV cycles per second; animates the wrap along u.
	float texScrollV = 0.f;
	float texMix = 1.f; ///< 0 = albedo colours .. 1 = texture only (lighting still applies).
};

/**
 * @brief GENERATE `obj` — a Wavefront mesh as a lit picture.
 * @details `meshPath` is the file. Spin / size / skew are play values on this
 * step, not on the catalog record. Rotation is degrees; `spinSpeed` is
 * revolutions per second about Y. `skewX` / `skewY` are shear degrees applied
 * after scale, before rotation. `lightSpin` orbits the key about Y.
 */
struct ObjGenSettings {
	std::string meshPath;
	float rotX = 25.f;
	float rotY = 35.f;
	float rotZ = 0.f;
	float spinSpeed = 0.15f;
	float size = 1.f;
	float skewX = 0.f;
	float skewY = 0.f;
	float camDist = 4.2f;
	float fovDeg = 36.f;
	float albedoR = 1.f, albedoG = 0.55f, albedoB = 0.18f;
	float lightX = 0.45f, lightY = 0.85f, lightZ = 0.35f;
	float lightSpin = 0.f; ///< Revolutions per second of the key about Y.
	float ambient = 0.2f;
	float specPower = 24.f;
	float bgR = 0.f, bgG = 0.f, bgB = 0.f, bgA = 0.f;
};

/**
 * @brief Runtime mirror of a numeric step option for node-graph @c ref\.* writes.
 * @details Not serialized - rebuilt from `optionsJson` via `pullEffectDriveSlots`.
 * Prop names are @c \#\<stepId\>\.\<effectId\>\.\<key\> (stable across reorder).
 */
struct PixelDriveSlot {
	uint32_t stepId = 0;
	std::string key;
	std::string propName;
	float f = 0.f;
	int i = 0;
	bool b = false;
	/// Value seen in `optionsJson` at pull time. A slot only writes back when a
	/// modulator has moved it off this baseline, so plain UI edits are not clobbered.
	float baseF = 0.f;
	int baseI = 0;
	bool baseB = false;
	propTypes type = EPT_FLOAT;
};

/**
 * @brief Ordered effect steps; each step carries its own `optionsJson`.
 */
struct CPixelEffectChain {
	std::vector<CPixelEffectStep> steps;
	/// Next id allocator for steps. Ids are never reused, so orphans stay orphans.
	uint32_t nextId = 1;
	/// Live float/int/bool knobs for modulators (see `pullEffectDriveSlots`).
	std::vector<PixelDriveSlot> driveSlots;

	/** @brief Give any step without an id one, so `parentStep` has something to name. */
	void ensureStepIds();

	void ensureStarterDefaults();

	std::vector<sProp> GetProperties() {
		std::vector<sProp> out;
		out.reserve(driveSlots.size());
		for (size_t n = 0; n < driveSlots.size(); ++n) {
			auto& s = driveSlots[n];
			void* data = &s.f;
			if (s.type == EPT_INT || s.type == EPT_UINT) {
				data = &s.i;
			} else if (s.type == EPT_BOOL) {
				data = &s.b;
			}
			out.push_back({static_cast<uint32_t>(n), s.propName, s.type, data});
		}
		return out;
	}
};

} // namespace ecs
} // namespace rigkit
