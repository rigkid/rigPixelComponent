#pragma once

namespace rigkit {
namespace ecs {

/** @brief Effect chain phase - matches ofxPixelPlotter Image / Draw / Generate. */
enum class PixelEffectPhase { Image = 0, Draw = 1, Generate = 2 };

/** @brief IMAGE effect ids. */
inline constexpr const char* kPixelFxBrightnessContrast = "brightness_contrast";
inline constexpr const char* kPixelFxHueSaturation = "hue_saturation";
inline constexpr const char* kPixelFxExposure = "exposure";
inline constexpr const char* kPixelFxLevels = "levels";
inline constexpr const char* kPixelFxVibrance = "vibrance";
inline constexpr const char* kPixelFxColorBalance = "color_balance";
inline constexpr const char* kPixelFxSharpen = "sharpen";
inline constexpr const char* kPixelFxThreshold = "threshold";
inline constexpr const char* kPixelFxInvert = "invert";
inline constexpr const char* kPixelFxDither = "dither";
inline constexpr const char* kPixelFxBlur = "blur";
/** @brief Max blur radius (UI + CPU). GPU uses multi-pass within kBlurShaderTapMax. */
inline constexpr int kBlurRadiusMax = 500;
/** @brief Fixed GPU separable tap bound (GLSL loop); larger radii stack passes. */
inline constexpr int kBlurShaderTapMax = 64;

/**
 * @brief What scales Image blur. The kernel stays one radius; the map mixes sharp back in.
 * @details Depth reads luma. A depth camera arrives as gray: near is dark, far is light.
 */
enum class BlurMap {
	All = 0,		///< Every pixel takes the full radius
	Brightness = 1, ///< Luma is the amount (dark sharp, light blurred)
	Colour = 2,		///< Near a key colour
	Depth = 3,		///< Sharp at a focus value, blurred away from it
	Gradient = 4,	///< A ramp across the frame
	Count = 5
};

/** @brief Direction of `BlurMap::Gradient`. */
enum class BlurGradient {
	Horizontal = 0,
	Vertical = 1,
	Radial = 2, ///< Sharp at the centre, blurred toward the corners
	Count = 3
};
inline constexpr const char* kPixelFxEdgeDetect = "edge_detect";
inline constexpr const char* kPixelFxTint = "tint";
inline constexpr const char* kPixelFxMirror = "mirror";
inline constexpr const char* kPixelFxPosterize = "posterize";
inline constexpr const char* kPixelFxPaintyAbstract =
	"painty_abstract"; ///< Kyprianidis flow-based DoG
inline constexpr const char* kPixelFxNoise = "noise";
/** @brief IMAGE toner copy: hash grain on the grey, then a levels cut. */
inline constexpr const char* kPixelFxPhotocopy = "photocopy";
inline constexpr const char* kPixelFxVignette = "vignette";
inline constexpr const char* kPixelFxChromaticAberration = "chromatic_aberration";
/** @brief IMAGE composite Y/C: chroma is band-limited, delayed, and regained against sharp luma. */
inline constexpr const char* kPixelFxYcSplit = "yc_split";
/** @brief IMAGE tape dropout: seeded per-line streaks where the oxide sheds. */
inline constexpr const char* kPixelFxTapeDropout = "tape_dropout";
/** @brief IMAGE head-switching noise in the bottom lines of a helical-scan frame. */
inline constexpr const char* kPixelFxHeadSwitch = "head_switch";
/** @brief IMAGE sync/timebase error: vertical roll, horizontal slip, a tear, and per-line jitter.
 */
inline constexpr const char* kPixelFxTimebase = "timebase";
/** @brief IMAGE RF multipath: decaying echoes offset to the right of the picture. */
inline constexpr const char* kPixelFxGhost = "ghost";
/** @brief IMAGE solarize: tones past a threshold fold back toward their negative. */
inline constexpr const char* kPixelFxSolarize = "solarize";
/** @brief IMAGE 3x3 colour matrix: each output channel is a mix of R, G, and B. */
inline constexpr const char* kPixelFxColorMatrix = "color_matrix";
inline constexpr const char* kPixelFxRotate = "rotate";
inline constexpr const char* kPixelFxDuplicate = "duplicate";
inline constexpr const char* kPixelFxStepRepeat =
	"step_repeat"; ///< IMAGE grid of transformed copies
inline constexpr const char* kPixelFxOrnament = "ornament";
inline constexpr const char* kPixelFxBulge = "bulge";	///< IMAGE UV warp via transfer curve
inline constexpr const char* kPixelFxRipple = "ripple"; ///< IMAGE sine displacement
inline constexpr const char* kPixelFxGridOffset =
	"grid_offset"; ///< IMAGE odd rows/columns slid by a fraction of a cell
inline constexpr const char* kPixelFxTunnel = "tunnel"; ///< IMAGE 2D donut-mesh tunnel map
inline constexpr const char* kPixelFxKaleidoscope = "kaleidoscope"; ///< IMAGE radial mirror fold
inline constexpr const char* kPixelFxPixelSort = "pixel_sort";		///< IMAGE glitch span sort

/** @brief Which way `pixel_sort` runs its spans. */
enum class PixelSortAxis {
	Horizontal = 0, ///< sort along rows
	Vertical = 1,	///< sort along columns
	Diagonal = 2,	///< sort along x+y diagonals
	Angle = 3		///< rotate by `angleDeg`, sort rows, rotate back
};

/** @brief Value that selects `pixel_sort` spans and/or orders pixels within them. */
enum class PixelSortKeyMode {
	Luma = 0,
	Hue = 1,
	Saturation = 2,
	Lightness = 3, ///< HSL lightness (max+min)/2
	Chroma = 4,	   ///< max-min
	Red = 5,
	Green = 6,
	Blue = 7,
	Alpha = 8
};

/** @brief How `pixel_sort` breaks a scanline into sortable runs. */
enum class PixelSortInterval {
	Threshold = 0, ///< key in [lo, hi]
	Edges = 1,	   ///< break when |Δkey| exceeds `lo`
	Random = 2,	   ///< seeded random run lengths
	Whole = 3	   ///< the entire scanline is one run
};

/** @brief What `pixel_sort` reorders inside each run. */
enum class PixelSortChannels {
	Together = 0,  ///< keep RGBA pixels intact
	PerChannel = 1 ///< sort R, G, B independently (A stays)
};
/** @brief Vidvox Interactive Shader Format (`.fs` / `.isf`) IMAGE or GENERATE. */
inline constexpr const char* kPixelFxIsf = "isf";
/**
 * @brief Identity pass-through - the chain's "layer" step.
 * @details Output = input. Useful with the step's `blendMode` / `opacity`
 * (adjustment-layer style) and with `parentStep`: a comp step naming an earlier
 * step returns that branch's result to the top of the chain, composited over
 * the running canvas with per-pixel alpha. A comp placed first taps the source
 * so later steps can branch from it by id.
 */
inline constexpr const char* kPixelFxComp = "comp";
/** @brief Temporal IMAGE effects (need previous-frame state on PixelDoc). */
inline constexpr const char* kPixelFxTrail = "trail";
inline constexpr const char* kPixelFxFrameDiff = "frame_diff";
inline constexpr const char* kPixelFxFreeze = "freeze";
inline constexpr const char* kPixelFxStrobe = "strobe";
inline constexpr const char* kPixelFxEcho = "echo";
/** @brief Cap echo ring length (Pi RAM). */
inline constexpr int kEchoDelayMax = 8;

/** @brief DRAW effect ids. */
inline constexpr const char* kPixelFxPixelate = "pixelate";
inline constexpr const char* kPixelFxPixelateFlow =
	"pixelate_flow"; ///< DRAW squares sized by flow strength
inline constexpr const char* kPixelFxMesh = "mesh";
inline constexpr const char* kPixelFxRings = "rings";
inline constexpr const char* kPixelFxLineScan = "line_scan";
inline constexpr const char* kPixelFxAscii = "ascii";
/**
 * @brief DRAW user Python script over the raster.
 * @details The script text lives in the step options (`script`). Execution is
 * a host-registered draw hook (rigPython in RigVJ); without a hook the step
 * passes its input through and logs once. Pure Python is slow at canvas
 * size, so `scale` runs the script on a downsampled copy.
 */
inline constexpr const char* kPixelFxPython = "python";
inline constexpr const char* kPixelFxDrawNoise = "draw_noise";	   ///< DRAW spatial displacement
inline constexpr const char* kPixelFxDrawBulge = "draw_bulge";	   ///< DRAW curve distribution warp
inline constexpr const char* kPixelFxTruncTiling = "trunc_tiling"; ///< DRAW corner-cut tiling morph
inline constexpr const char* kPixelFxFourierTrace =
	"fourier_trace"; ///< DRAW epicycle contour trace
inline constexpr const char* kPixelFxScanModulate =
	"scan_modulate"; ///< DRAW luma-displaced scanlines
inline constexpr const char* kPixelFxAudioInput =
	"audio_input"; ///< DRAW live capture waveform / spectrum / XY
inline constexpr const char* kPixelFxPointCloud =
	"point_cloud"; ///< DRAW nanoflann neighbourhood on image samples
inline constexpr const char* kPixelFxContour =
	"contour"; ///< DRAW marching-squares outlines of the picture
inline constexpr const char* kPixelFxBezierChrome =
	"bezier_chrome"; ///< DRAW contour cubics with direct-select anchors and handles
inline constexpr const char* kPixelFxSpiral = "spiral"; ///< DRAW one luma-offset Archimedean spiral
inline constexpr const char* kPixelFxHatch =
	"hatch"; ///< DRAW parallel lines only where the picture is ink

/** @brief Contours kept after ranking by perimeter. */
inline constexpr int kContourCountMax = 64;
/** @brief Turns on the spiral path. */
inline constexpr int kSpiralTurnMax = 80;
/** @brief Samples along the spiral (also the XY-scope budget). */
inline constexpr int kSpiralSampleMax = 2048;
/** @brief Parallel hatch lines across the frame. */
inline constexpr int kHatchLineMax = 256;

/** @brief Sample cap for `point_cloud` (kd-tree build + stroke cost). */
inline constexpr int kPointCloudCountMax = 4096;
/** @brief Neighbours requested per sample in web / flock / hop. */
inline constexpr int kPointCloudNeighborMax = 16;
/** @brief Flock iterations / hop length cap. */
inline constexpr int kPointCloudStepMax = 12;
/** @brief Field-probe grid cap per axis. */
inline constexpr int kPointCloudProbeMax = 64;
/** @brief Hue stripes across the frame for `point_cloud` Bands colour. */
inline constexpr int kPointCloudBandMax = 16;

/** @brief Which neighbourhood `point_cloud` draws. */
enum class PointCloudAlgo {
	Web = 0,	  ///< Link each sample to its k nearest neighbours
	Flock = 1,	  ///< Boids around each sample: separate, align, pull, spring home
	Stars = 2,	  ///< Disc radius is the distance to the nearest sample
	Clusters = 3, ///< DBSCAN groups, spokes from each centroid
	Field = 4,	  ///< Probe grid pointing at the nearest sample
	Hop = 5,	  ///< Walk the neighbour list
	Count = 6
};

/** @brief How `point_cloud` colours strokes. */
enum class PointCloudColor {
	Source = 0,	 ///< Colour under the sample
	Density = 1, ///< Hue from distance to the nearest neighbour
	Cycle = 2,	 ///< Golden-angle hue by index, or by cluster
	Fixed = 3,
	Bands = 4, ///< Hue stripes across the frame, shifted by time × speed
	Count = 5
};

/**
 * @brief Harmonic cap for `fourier_trace`.
 * @details Reconstruction costs O(points * (2K+1)); this bounds the worst case and keeps
 * the coefficient buffers a fixed size.
 */
inline constexpr int kFourierHarmonicMax = 128;

/** @brief How `fourier_trace` colours each reconstructed curve. */
enum class FourierTraceColor {
	Source = 0,	 ///< sample the source image under each curve point
	Fixed = 1,	 ///< one stroke colour for every curve
	Harmonic = 2 ///< hue from the contour's dominant harmonic magnitude
};

/**
 * @brief Scanline cap for `scan_modulate`.
 * @details Cost is linear in lines * samples-per-line, and the ribbon has to fit in one
 * vertex buffer; this bounds both.
 */
inline constexpr int kScanModulateLineMax = 2048;

/** @brief How `scan_modulate` colours each scanline. */
enum class ScanModulateColor {
	Source = 0,	  ///< sample the source image under each point
	Fixed = 1,	  ///< one stroke colour for every line
	Gradient = 2, ///< lerp low->high colour by the luma driving the displacement
	Spectrum = 3  ///< hue from luma, for the neon look the reference leans on
};

/** @brief Which way `scan_modulate` runs its lines, and therefore which axis displaces. */
enum class ScanModulateAxis {
	Horizontal = 0, ///< lines run left-to-right, displaced vertically
	Vertical = 1	///< lines run top-to-bottom, displaced horizontally
};

/** @brief How `scan_modulate` composites strokes onto the canvas. */
enum class ScanModulateBlend {
	Additive = 0, ///< crowded lines accumulate and blow out to white
	Alpha = 1	  ///< strokes overwrite; keeps flat colour on light backgrounds
};

/** @brief What `audio_input` traces from the live capture bus. */
enum class AudioInputMode {
	Waveform = 0, ///< Oscilloscope: time on X, amplitude on Y
	Spectrum = 1, ///< FFT magnitudes as a polyline (and optional bars)
	XY = 2,		  ///< Stereo Lissajous: Left vs Right
	Count = 3
};

/** @brief Which capture channel(s) `audio_input` reads. */
enum class AudioInputChannel {
	Mix = 0, ///< (L+R)/2
	Left = 1,
	Right = 2,
	Split = 3, ///< Two traces (L / R), stacked on waveform / spectrum
	Count = 4
};

/** @brief Base tilings offered by `trunc_tiling`. */
enum class TruncTilingBase {
	Square = 0,		///< 4.4.4.4
	Triangular = 1, ///< 3.3.3.3.3.3
	Hexagonal = 2,	///< 6.6.6
	SnubSquare = 3, ///< 3.3.4.3.4 - squares hinged corner-to-corner, rhombic gaps
	/**
	 * @brief 3^6 rosette ringed by six squares, plus a square at each cell centre.
	 * @details Cell is a square of side 2+sqrt(3) holding 7 squares and 16 triangles.
	 * Not a uniform tiling - one rosette vertex to fourteen 3.3.4.3.4 vertices.
	 */
	Rosette = 4,
	Count = 5
};

/** @brief What drives the truncation amount across the canvas. */
enum class TruncTilingDrive {
	Uniform = 0, ///< one amount everywhere
	Ramp = 1,	 ///< linear ramp along `rampAngle`
	Luma = 2	 ///< source brightness at each tile centre
};

/** @brief GENERATE effect ids. */
inline constexpr const char* kPixelFxDots = "dots";
inline constexpr const char* kPixelFxStripes = "stripes";
inline constexpr const char* kPixelFxGradient = "gradient";
/**
 * @brief Shapes drawn by GENERATE `gradient`.
 * @details Linear keeps the two-stop ramp (horizontal / vertical / angled).
 * Radial, Angular, and Diamond are distance fields from `center`. Four corner
 * blends four colours across the frame. Warp and clock knobs apply to all.
 */
enum class GradientKind {
	Linear = 0,
	Radial = 1,
	Angular = 2,
	Diamond = 3,
	FourCorner = 4,
	Count = 5
};
inline constexpr const char* kPixelFxCheckerboard = "checkerboard";
inline constexpr const char* kPixelFxWaveform = "waveform"; ///< XY waveform video synth
inline constexpr const char* kPixelFxPlasma = "plasma";
inline constexpr const char* kPixelFxCells =
	"cells"; ///< Worley cells: walls, or soft discs when radius is up
inline constexpr const char* kPixelFxLissajous = "lissajous";
/** @brief Variable-font outlines (rigVarFont) as a GENERATE picture + XY strokes. */
inline constexpr const char* kPixelFxText = "text";
inline constexpr const char* kPixelFxRasterBars = "raster_bars";
inline constexpr const char* kPixelFxColorOsc = "color_osc";
/** @brief Two video-synth oscillators (shape, rotation, polar, fractal, internal mods). */
inline constexpr const char* kPixelFxDualOsc = "dual_osc";
inline constexpr const char* kPixelFxLights =
	"lights"; ///< GENERATE rotating beams, spots, or a lamp ring
inline constexpr const char* kPixelFxShape3d = "shape3d"; ///< SDF raymarched 3D primitive

/**
 * @brief Surfaces drawn by a function of (u, v) plus one extra slice.
 * @details The slice is `time * timeSpeed + slice`. A, B, and C stay the same
 * three knobs; what they do depends on the creature.
 */
enum class HyperdimCreature {
	Clifford = 0, ///< 4D Clifford torus, stereographic projection
	Shell = 1,	  ///< Log spiral tube
	Flower = 2,	  ///< Petal disc
	Mobius = 3,	  ///< Strip with half-twists
	Klein = 4,	  ///< Figure-8 Klein bottle
	Urchin = 5,	  ///< Sphere with radial spikes
	Hopf = 6,	  ///< One torus of a Hopf fibration, rotated in 4D
	/**
	 * @brief Weierstrass sum on a sphere.
	 * @details Bass, mid, and treble scale successive octaves when `audio` is up.
	 */
	Weierstrass = 7,
	/**
	 * @brief Cubic Taylor patch.
	 * @details Linear, quadratic, and cubic terms. The mix drives those three orders.
	 */
	Taylor = 8,
	/**
	 * @brief Fourier surface, first through third harmonic.
	 * @details Bass, mid, and treble scale those harmonics when `audio` is up.
	 */
	Fourier = 9,
	Count = 10
};

/** @brief GENERATE coloured parametric surface. Patch `slice`, `a`, `b`, `c`. */
inline constexpr const char* kPixelFxHyperdim = "hyperdim";
inline constexpr const char* kPixelFxObj = "obj";		///< Wavefront mesh as a GENERATE picture
inline constexpr const char* kPixelFxWebcam = "webcam"; ///< Live camera frame as a GENERATE step
inline constexpr const char* kPixelFxVideo =
	"video"; ///< Movie / plate as a GENERATE step (one decoder per step)
/** @brief GENERATE still image as a chain picture (document feed). */
inline constexpr const char* kPixelFxImage = "image";
/** @brief GENERATE image-sequence directory as a chain picture. */
inline constexpr const char* kPixelFxSequence = "sequence";
/** @brief GENERATE inbound cast (AirPlay / peer) as a chain picture. */
inline constexpr const char* kPixelFxCast = "cast";

/** @brief IMAGE feedback: warp the previous output and mix it back with bipolar gain. */
inline constexpr const char* kPixelFxFeedback = "feedback";
/** @brief IMAGE palette remap through OKLab (perceptually even stops). */
inline constexpr const char* kPixelFxOklab = "oklab";
/** @brief IMAGE brightness window written into alpha (and optionally RGB). */
inline constexpr const char* kPixelFxLumaKey = "luma_key";
/** @brief IMAGE colour-distance key: mask out or repaint pixels near a colour. */
inline constexpr const char* kPixelFxColorKey = "color_key";
/** @brief IMAGE replace three luma bands (dark / mid / light) with chosen colours. */
inline constexpr const char* kPixelFxLumaBands = "luma_bands";
/** @brief IMAGE crop window; optional zoom-to-fill. */
inline constexpr const char* kPixelFxCrop = "crop";
/** @brief IMAGE square of pixels reduced to two shared colors. */
inline constexpr const char* kPixelFxCodexBlock = "codex_block";
/** @brief IMAGE row or column reduced to two shared colors. */
inline constexpr const char* kPixelFxCodexLine = "codex_line";
/** @brief IMAGE downscale kernel, shown nearest-neighbour back at frame size. */
inline constexpr const char* kPixelFxCodexResize = "codex_resize";
/** @brief IMAGE keep a few bits per channel, with R, G, and B slid apart. */
inline constexpr const char* kPixelFxCodexBits = "codex_bits";
/** @brief IMAGE reduce the frame to its most common colours. */
inline constexpr const char* kPixelFxCodexPalette = "codex_palette";
/** @brief IMAGE one shared colour per cell, brightness left on the pixel. */
inline constexpr const char* kPixelFxCodexChroma = "codex_chroma";
/** @brief IMAGE smear a colour along a run while neighbours stay close. */
inline constexpr const char* kPixelFxCodexRun = "codex_run";
/** @brief IMAGE pair pixels, keep the sum, refill the low-high gap at random. */
inline constexpr const char* kPixelFxCodexPair = "codex_pair";
/** @brief IMAGE a cell shares a few colours; ordered dither paints the rest. */
inline constexpr const char* kPixelFxCodexGif = "codex_gif";
/** @brief IMAGE posterize the flats and leave the edges. */
inline constexpr const char* kPixelFxCodexEdge = "codex_edge";
/** @brief IMAGE clustered-dot screens. Each channel is on or off; tone is the dot. */
inline constexpr const char* kPixelFxCodexHalftone = "codex_halftone";
/** @brief IMAGE crush the picture with the live audio bus. */
inline constexpr const char* kPixelFxCodexAudio = "codex_audio";
/** @brief IMAGE non-uniform scale about the centre. */
inline constexpr const char* kPixelFxAspect = "aspect";
/**
 * @brief IMAGE picture as a 3D solid. A channel (luma, RGB, chroma) becomes height.
 * @details Modes: relief surface, columns, needles, or three RGB cards.
 */
inline constexpr const char* kPixelFxHeight3d = "height3d";
/**
 * @brief IMAGE top-down pole field. Beacons sweep and cast shadows from poles
 * and from bright parts of the picture.
 */
inline constexpr const char* kPixelFxTowers = "towers";

/** @brief Lamps in GENERATE `lights` (GLSL ES loop bound). */
inline constexpr int kLightsCountMax = 8;

/** @brief How `lights` draws the lamps. */
enum class LightsKind { Beams = 0, Spots = 1, Ring = 2, Count = 3 };

/** @brief Pole layout for IMAGE `towers`. */
enum class TowerFormation { Grid = 0, Staggered = 1, Hex = 2, Rings = 3, Count = 4 };

/** @brief Which picture value `towers` treats as a solid (casts a shadow). */
enum class TowerChannel { Luma = 0, Alpha = 1, Count = 2 };

/** @brief Pole cap for `towers` (GLSL ES loop bound). Columns × rows is clamped to this. */
inline constexpr int kTowerPoleMax = 48;
/** @brief Beacons on the pole field (GLSL ES loop bound). */
inline constexpr int kTowerBeaconMax = 8;
/** @brief Picture-shadow walk for `towers` (GLSL ES loop bound). */
inline constexpr int kTowerMarchMax = 24;

/** @brief Compile-time raymarch cap (GLSL ES loop bound). `marchSteps` may be lower. */
inline constexpr int kShape3dMarchMax = 80;
/** @brief Compile-time raymarch cap for `height3d` (GLSL ES loop bound). */
inline constexpr int kHeight3dMarchMax = 64;
/** @brief Grid cap for `height3d` columns / needles / faceted relief. */
inline constexpr int kHeight3dCellMax = 128;
/** @brief Compile-time step-and-repeat cell cap per axis (GLSL ES loop bound). */
inline constexpr int kStepRepeatCellMax = 8;

/** @brief Shapes offered by `shape3d`. */
enum class Shape3dKind {
	Cube = 0,
	Donut = 1,
	PaperStrip = 2,
	Helix = 3,
	TorusKnot = 4,
	Tube = 5,
	ChainLinks = 6,
	/// Family of platonic solids; `dimension` morphs tetra, octa, cube, icosa, then dodeca.
	Platonic = 7,
	Count = 8
};

/** @brief Lighting / stroke look for `shape3d`. */
enum class Shape3dShade { Lit = 0, Toon = 1, Wire = 2, ToonWire = 3, Count = 4 };

/** @brief Paper-strip sub-styles for `shape3d`. */
enum class PaperStripStyle { Twisted = 0, Mobius = 1, Curled = 2, Count = 3 };

/** @brief Waveform shapes for `waveform` X/Y oscillators. */
enum class WaveShape { Sine = 0, Triangle = 1, Saw = 2, Square = 3, Noise = 4, Count = 5 };

/** @brief How X and Y oscillator values combine. */
enum class WaveCombine { Add = 0, Multiply = 1, Min = 2, Max = 3, Screen = 4, Count = 5 };

/** @brief Patterns drawn by one channel of `dual_osc`. */
enum class VideoOscShape {
	Sine = 0,
	Triangle = 1,
	Saw = 2,
	Square = 3,
	Circle = 4,
	Poly = 5,
	Audio = 6, ///< Live capture waveform, indexed by the oscillator phase
	Count = 7
};

/** @brief How `dual_osc` mixes channel A into channel B. */
enum class VideoOscCombine { Add = 0, Multiply = 1, Screen = 2, Difference = 3, Count = 4 };

/**
 * @brief How `feedback` reshapes the previous frame before the gain mix.
 * @details Direct samples the warped frame. Edge keeps the highpass. Glitch
 * quantises. Invert starts from the negative; gain is still bipolar on top.
 */
enum class FeedbackMode { Direct = 0, Edge = 1, Glitch = 2, Invert = 3, Count = 4 };

/** @brief Solids drawn by `height3d`. */
enum class Height3dMode {
	Relief = 0,	  ///< Continuous sheet; pixel value is the surface height
	Columns = 1,  ///< One box per cell, extruded by that cell's colour
	Needles = 2,  ///< One pin per cell
	Channels = 3, ///< Red, green and blue as three stacked cards
	Count = 4
};

/** @brief Which pixel value `height3d` turns into height. */
enum class Height3dChannel {
	Luma = 0,
	Red = 1,
	Green = 2,
	Blue = 3,
	Chroma = 4, ///< max(RGB) − min(RGB)
	Max = 5,
	Count = 6
};

/** @brief Which picture `height3d` reads as height. Colour stays on the step. */
enum class Height3dSource {
	Picture = 0, ///< The step's own input
	DeckA = 1,
	DeckB = 2,
	Camera = 3,
	Count = 4
};

} // namespace ecs
} // namespace rigkit
