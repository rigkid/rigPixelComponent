#pragma once

#include <string>

#include "core/json.h"
#include "CPixelEffectChain.h"

namespace rigkit {
namespace pixel {

/** @brief Default options object text for a new chain step. */
std::string defaultOptionsJson(const std::string& effectId, ecs::PixelEffectPhase phase);

/** @brief Fill empty / "{}" options from defaults for this step's effectId. */
void ensureStepOptions(ecs::CPixelEffectStep& step);

/** @brief Parse step options; returns empty object on failure. */
json parseOptions(const std::string& optionsJson);

/**
 * @brief Cached parse of @p step.optionsJson (no copy of the source blob).
 * @details Re-parses only when the stored string changes. Flush can mutate the
 * returned object via `mutableLiveOptions` without dumping the full JSON.
 */
const json& liveOptions(const ecs::CPixelEffectStep& step);
json& mutableLiveOptions(ecs::CPixelEffectStep& step);
/** @brief If live options are ahead of `optionsJson`, dump them (save path). */
void syncLiveOptionsToJson(ecs::CPixelEffectStep& step);
void invalidateLiveOptions(const ecs::CPixelEffectStep& step);

/** @brief Dump options object into step.optionsJson. */
void storeOptions(ecs::CPixelEffectStep& step, const json& options);

ecs::BrightnessContrastSettings decodeBrightnessContrast(const std::string& optionsJson);
std::string encodeBrightnessContrast(const ecs::BrightnessContrastSettings& s);

ecs::HueSaturationSettings decodeHueSaturation(const std::string& optionsJson);
std::string encodeHueSaturation(const ecs::HueSaturationSettings& s);

ecs::ExposureSettings decodeExposure(const std::string& optionsJson);
std::string encodeExposure(const ecs::ExposureSettings& s);

ecs::LevelsSettings decodeLevels(const std::string& optionsJson);
std::string encodeLevels(const ecs::LevelsSettings& s);

ecs::VibranceSettings decodeVibrance(const std::string& optionsJson);
std::string encodeVibrance(const ecs::VibranceSettings& s);

ecs::ColorBalanceSettings decodeColorBalance(const std::string& optionsJson);
std::string encodeColorBalance(const ecs::ColorBalanceSettings& s);

ecs::SharpenSettings decodeSharpen(const std::string& optionsJson);
std::string encodeSharpen(const ecs::SharpenSettings& s);

ecs::TrailSettings decodeTrail(const std::string& optionsJson);
std::string encodeTrail(const ecs::TrailSettings& s);

ecs::FrameDiffSettings decodeFrameDiff(const std::string& optionsJson);
std::string encodeFrameDiff(const ecs::FrameDiffSettings& s);

ecs::FreezeSettings decodeFreeze(const std::string& optionsJson);
std::string encodeFreeze(const ecs::FreezeSettings& s);

ecs::StrobeSettings decodeStrobe(const std::string& optionsJson);
std::string encodeStrobe(const ecs::StrobeSettings& s);

ecs::EchoSettings decodeEcho(const std::string& optionsJson);
std::string encodeEcho(const ecs::EchoSettings& s);

ecs::ThresholdSettings decodeThreshold(const std::string& optionsJson);
std::string encodeThreshold(const ecs::ThresholdSettings& s);

ecs::DitherSettings decodeDither(const std::string& optionsJson);
std::string encodeDither(const ecs::DitherSettings& s);

ecs::BlurSettings decodeBlur(const std::string& optionsJson);
std::string encodeBlur(const ecs::BlurSettings& s);

ecs::EdgeSettings decodeEdge(const std::string& optionsJson);
std::string encodeEdge(const ecs::EdgeSettings& s);

ecs::TintSettings decodeTint(const std::string& optionsJson);
std::string encodeTint(const ecs::TintSettings& s);

ecs::MirrorSettings decodeMirror(const std::string& optionsJson);
std::string encodeMirror(const ecs::MirrorSettings& s);

ecs::PosterizeSettings decodePosterize(const std::string& optionsJson);
std::string encodePosterize(const ecs::PosterizeSettings& s);

ecs::PixelSortSettings decodePixelSort(const std::string& optionsJson);
std::string encodePixelSort(const ecs::PixelSortSettings& s);

ecs::PaintyAbstractSettings decodePaintyAbstract(const std::string& optionsJson);
std::string encodePaintyAbstract(const ecs::PaintyAbstractSettings& s);

ecs::NoiseSettings decodeNoise(const std::string& optionsJson);
std::string encodeNoise(const ecs::NoiseSettings& s);

ecs::PhotocopySettings decodePhotocopy(const std::string& optionsJson);
std::string encodePhotocopy(const ecs::PhotocopySettings& s);

ecs::VignetteSettings decodeVignette(const std::string& optionsJson);
std::string encodeVignette(const ecs::VignetteSettings& s);

ecs::ChromaticSettings decodeChromatic(const std::string& optionsJson);
std::string encodeChromatic(const ecs::ChromaticSettings& s);

ecs::YcSplitSettings decodeYcSplit(const std::string& optionsJson);
std::string encodeYcSplit(const ecs::YcSplitSettings& s);

ecs::TapeDropoutSettings decodeTapeDropout(const std::string& optionsJson);
std::string encodeTapeDropout(const ecs::TapeDropoutSettings& s);

ecs::HeadSwitchSettings decodeHeadSwitch(const std::string& optionsJson);
std::string encodeHeadSwitch(const ecs::HeadSwitchSettings& s);

ecs::TimebaseSettings decodeTimebase(const std::string& optionsJson);
std::string encodeTimebase(const ecs::TimebaseSettings& s);

ecs::GhostSettings decodeGhost(const std::string& optionsJson);
std::string encodeGhost(const ecs::GhostSettings& s);

ecs::SolarizeSettings decodeSolarize(const std::string& optionsJson);
std::string encodeSolarize(const ecs::SolarizeSettings& s);

ecs::ColorMatrixSettings decodeColorMatrix(const std::string& optionsJson);
std::string encodeColorMatrix(const ecs::ColorMatrixSettings& s);

ecs::RotateSettings decodeRotate(const std::string& optionsJson);
std::string encodeRotate(const ecs::RotateSettings& s);

ecs::DuplicateSettings decodeDuplicate(const std::string& optionsJson);
std::string encodeDuplicate(const ecs::DuplicateSettings& s);

ecs::StepRepeatSettings decodeStepRepeat(const std::string& optionsJson);
std::string encodeStepRepeat(const ecs::StepRepeatSettings& s);

ecs::OrnamentSettings decodeOrnament(const std::string& optionsJson);
std::string encodeOrnament(const ecs::OrnamentSettings& s);

ecs::PixelateSettings decodePixelate(const std::string& optionsJson);
std::string encodePixelate(const ecs::PixelateSettings& s);

ecs::PixelateFlowSettings decodePixelateFlow(const std::string& optionsJson);
std::string encodePixelateFlow(const ecs::PixelateFlowSettings& s);

ecs::MeshDrawSettings decodeMesh(const std::string& optionsJson);
std::string encodeMesh(const ecs::MeshDrawSettings& s);

ecs::TruncTilingSettings decodeTruncTiling(const std::string& optionsJson);
std::string encodeTruncTiling(const ecs::TruncTilingSettings& s);

ecs::FourierTraceSettings decodeFourierTrace(const std::string& optionsJson);
std::string encodeFourierTrace(const ecs::FourierTraceSettings& s);

ecs::ScanModulateSettings decodeScanModulate(const std::string& optionsJson);
std::string encodeScanModulate(const ecs::ScanModulateSettings& s);

ecs::AudioInputSettings decodeAudioInput(const std::string& optionsJson);
std::string encodeAudioInput(const ecs::AudioInputSettings& s);

ecs::PointCloudSettings decodePointCloud(const std::string& optionsJson);
std::string encodePointCloud(const ecs::PointCloudSettings& s);

ecs::ContourDrawSettings decodeContour(const std::string& optionsJson);
std::string encodeContour(const ecs::ContourDrawSettings& s);

ecs::BezierChromeSettings decodeBezierChrome(const std::string& optionsJson);
std::string encodeBezierChrome(const ecs::BezierChromeSettings& s);

ecs::SpiralDrawSettings decodeSpiral(const std::string& optionsJson);
std::string encodeSpiral(const ecs::SpiralDrawSettings& s);

ecs::HatchSettings decodeHatch(const std::string& optionsJson);
std::string encodeHatch(const ecs::HatchSettings& s);

ecs::RingsDrawSettings decodeRings(const std::string& optionsJson);
std::string encodeRings(const ecs::RingsDrawSettings& s);

ecs::LineScanSettings decodeLineScan(const std::string& optionsJson);
std::string encodeLineScan(const ecs::LineScanSettings& s);

ecs::AsciiSettings decodeAscii(const std::string& optionsJson);
std::string encodeAscii(const ecs::AsciiSettings& s);

ecs::DrawNoiseSettings decodeDrawNoise(const std::string& optionsJson);
std::string encodeDrawNoise(const ecs::DrawNoiseSettings& s);

/** @brief Decode the DRAW Python step options: `script` source + `scale`. */
ecs::PythonSettings decodePython(const std::string& optionsJson);
std::string encodePython(const ecs::PythonSettings& s);

ecs::BulgeSettings decodeBulge(const std::string& optionsJson);
std::string encodeBulge(const ecs::BulgeSettings& s);

ecs::RippleSettings decodeRipple(const std::string& optionsJson);
std::string encodeRipple(const ecs::RippleSettings& s);

ecs::GridOffsetSettings decodeGridOffset(const std::string& optionsJson);
std::string encodeGridOffset(const ecs::GridOffsetSettings& s);

ecs::TunnelSettings decodeTunnel(const std::string& optionsJson);
std::string encodeTunnel(const ecs::TunnelSettings& s);

ecs::KaleidoscopeSettings decodeKaleidoscope(const std::string& optionsJson);
std::string encodeKaleidoscope(const ecs::KaleidoscopeSettings& s);

json encodeCurveJson(const ecs::CCurve& c);
void decodeCurveJson(const json& j, ecs::CCurve& c);

ecs::DotsGenSettings decodeDots(const std::string& optionsJson);
std::string encodeDots(const ecs::DotsGenSettings& s);

ecs::StripesGenSettings decodeStripes(const std::string& optionsJson);
std::string encodeStripes(const ecs::StripesGenSettings& s);

ecs::GradientGenSettings decodeGradient(const std::string& optionsJson);
std::string encodeGradient(const ecs::GradientGenSettings& s);

ecs::CheckerboardGenSettings decodeCheckerboard(const std::string& optionsJson);
std::string encodeCheckerboard(const ecs::CheckerboardGenSettings& s);

ecs::WaveformGenSettings decodeWaveform(const std::string& optionsJson);
std::string encodeWaveform(const ecs::WaveformGenSettings& s);

ecs::PlasmaGenSettings decodePlasma(const std::string& optionsJson);
std::string encodePlasma(const ecs::PlasmaGenSettings& s);

ecs::HyperdimGenSettings decodeHyperdim(const std::string& optionsJson);
std::string encodeHyperdim(const ecs::HyperdimGenSettings& s);

ecs::CellsGenSettings decodeCells(const std::string& optionsJson);
std::string encodeCells(const ecs::CellsGenSettings& s);

ecs::LissajousGenSettings decodeLissajous(const std::string& optionsJson);
std::string encodeLissajous(const ecs::LissajousGenSettings& s);

ecs::TextGenSettings decodeTextGen(const std::string& optionsJson);
std::string encodeTextGen(const ecs::TextGenSettings& s);

ecs::RasterBarsGenSettings decodeRasterBars(const std::string& optionsJson);
std::string encodeRasterBars(const ecs::RasterBarsGenSettings& s);

ecs::ColorOscGenSettings decodeColorOsc(const std::string& optionsJson);
std::string encodeColorOsc(const ecs::ColorOscGenSettings& s);

ecs::DualOscGenSettings decodeDualOsc(const std::string& optionsJson);
std::string encodeDualOsc(const ecs::DualOscGenSettings& s);

ecs::LightsGenSettings decodeLights(const std::string& optionsJson);
std::string encodeLights(const ecs::LightsGenSettings& s);

ecs::FeedbackSettings decodeFeedback(const std::string& optionsJson);
std::string encodeFeedback(const ecs::FeedbackSettings& s);

ecs::OklabSettings decodeOklab(const std::string& optionsJson);
std::string encodeOklab(const ecs::OklabSettings& s);

ecs::LumaKeySettings decodeLumaKey(const std::string& optionsJson);
std::string encodeLumaKey(const ecs::LumaKeySettings& s);

ecs::ColorKeySettings decodeColorKey(const std::string& optionsJson);
std::string encodeColorKey(const ecs::ColorKeySettings& s);

ecs::LumaBandsSettings decodeLumaBands(const std::string& optionsJson);
std::string encodeLumaBands(const ecs::LumaBandsSettings& s);

ecs::CropSettings decodeCrop(const std::string& optionsJson);
std::string encodeCrop(const ecs::CropSettings& s);

ecs::CodexBlockSettings decodeCodexBlock(const std::string& optionsJson);
std::string encodeCodexBlock(const ecs::CodexBlockSettings& s);

ecs::CodexLineSettings decodeCodexLine(const std::string& optionsJson);
std::string encodeCodexLine(const ecs::CodexLineSettings& s);

ecs::CodexResizeSettings decodeCodexResize(const std::string& optionsJson);
std::string encodeCodexResize(const ecs::CodexResizeSettings& s);

ecs::CodexBitsSettings decodeCodexBits(const std::string& optionsJson);
std::string encodeCodexBits(const ecs::CodexBitsSettings& s);

ecs::CodexPaletteSettings decodeCodexPalette(const std::string& optionsJson);
std::string encodeCodexPalette(const ecs::CodexPaletteSettings& s);

ecs::CodexChromaSettings decodeCodexChroma(const std::string& optionsJson);
std::string encodeCodexChroma(const ecs::CodexChromaSettings& s);

ecs::CodexRunSettings decodeCodexRun(const std::string& optionsJson);
std::string encodeCodexRun(const ecs::CodexRunSettings& s);

ecs::CodexPairSettings decodeCodexPair(const std::string& optionsJson);
std::string encodeCodexPair(const ecs::CodexPairSettings& s);

ecs::CodexGifSettings decodeCodexGif(const std::string& optionsJson);
std::string encodeCodexGif(const ecs::CodexGifSettings& s);

ecs::CodexEdgeSettings decodeCodexEdge(const std::string& optionsJson);
std::string encodeCodexEdge(const ecs::CodexEdgeSettings& s);

ecs::CodexHalftoneSettings decodeCodexHalftone(const std::string& optionsJson);
std::string encodeCodexHalftone(const ecs::CodexHalftoneSettings& s);

ecs::CodexAudioSettings decodeCodexAudio(const std::string& optionsJson);
std::string encodeCodexAudio(const ecs::CodexAudioSettings& s);

ecs::AspectSettings decodeAspect(const std::string& optionsJson);
std::string encodeAspect(const ecs::AspectSettings& s);

ecs::Height3dSettings decodeHeight3d(const std::string& optionsJson);
std::string encodeHeight3d(const ecs::Height3dSettings& s);

ecs::TowersSettings decodeTowers(const std::string& optionsJson);
std::string encodeTowers(const ecs::TowersSettings& s);

ecs::Shape3dGenSettings decodeShape3d(const std::string& optionsJson);
std::string encodeShape3d(const ecs::Shape3dGenSettings& s);

ecs::ObjGenSettings decodeObjGen(const std::string& optionsJson);
std::string encodeObjGen(const ecs::ObjGenSettings& s);

ecs::WebcamGenSettings decodeWebcamGen(const std::string& optionsJson);
std::string encodeWebcamGen(const ecs::WebcamGenSettings& s);

ecs::VideoGenSettings decodeVideoGen(const std::string& optionsJson);
std::string encodeVideoGen(const ecs::VideoGenSettings& s);

ecs::ImageGenSettings decodeImageGen(const std::string& optionsJson);
std::string encodeImageGen(const ecs::ImageGenSettings& s);

ecs::SequenceGenSettings decodeSequenceGen(const std::string& optionsJson);
std::string encodeSequenceGen(const ecs::SequenceGenSettings& s);

ecs::CastGenSettings decodeCastGen(const std::string& optionsJson);
std::string encodeCastGen(const ecs::CastGenSettings& s);

/**
 * @brief Build a step with defaults filled.
 */
ecs::CPixelEffectStep makeEffectStep(ecs::PixelEffectPhase phase, const std::string& effectId,
									 bool enabled = true);

/**
 * @brief Hydrate empty step options from a legacy chain-level settings object.
 * @details Keys match old serializer bag names (dither, pixelate, ...).
 */
void migrateLegacyBagsOntoSteps(ecs::CPixelEffectChain& chain, const json& legacyBags);

/**
 * @brief Rewrite stored `plot_pixel` steps onto `pixelate`, keeping the separator style.
 * @details Resolves the legacy int `style` collision before the effectId is rewritten.
 */
void normalizeLegacySteps(ecs::CPixelEffectChain& chain);

/**
 * @brief Rebuild `chain.driveSlots` from each step's `optionsJson` (JSON to slots).
 * @details Call before `applyRefWrites` so UI edits and Ref targets stay aligned.
 */
void pullEffectDriveSlots(ecs::CPixelEffectChain& chain);

/**
 * @brief Write modulator-moved `driveSlots` back into each step's `optionsJson`.
 * @details Only slots a `ref.*` write pushed off their pull-time baseline are stored,
 * so an edit made in the UI after the last pull survives instead of being reverted.
 * @return True when any step options changed (caller should dirty the canvas).
 */
bool flushEffectDriveSlots(ecs::CPixelEffectChain& chain);

} // namespace pixel
} // namespace rigkit
