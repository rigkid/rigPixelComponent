#include "PixelEffectOptions.h"

#include "EntityProperty.h"
#include "TextGen.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace rigkit {
namespace pixel {

json encodeCurveJson(const ecs::CCurve& c) {
	json pts = json::array();
	for (const auto& p : c.points) {
		pts.push_back(json::array({p.x, p.y}));
	}
	json out = json{{"points", pts},
					{"interp", curve::interpId(c.interp)},
					{"preset", curve::presetId(c.preset)}};
	if (c.interp == ecs::CCurve::Interp::Bezier) {
		json hs = json::array();
		for (const auto& h : c.handles) {
			hs.push_back(
				{{"in", json::array({h.in.x, h.in.y})}, {"out", json::array({h.out.x, h.out.y})}});
		}
		out["handles"] = std::move(hs);
	}
	return out;
}

void decodeCurveJson(const json& j, ecs::CCurve& c) {
	if (!j.is_object()) {
		return;
	}
	if (j.contains("preset") && j["preset"].is_string()) {
		c.preset = curve::presetFromId(j["preset"].get<std::string>());
	}
	if (j.contains("interp") && j["interp"].is_string()) {
		c.interp = curve::interpFromId(j["interp"].get<std::string>());
	} else if (j.contains("interpolation") && j["interpolation"].is_string()) {
		c.interp = curve::interpFromId(j["interpolation"].get<std::string>());
	}
	if (j.contains("points") && j["points"].is_array() && j["points"].size() >= 2) {
		c.points.clear();
		for (const auto& pt : j["points"]) {
			if (pt.is_array() && pt.size() >= 2) {
				c.points.emplace_back(pt[0].get<float>(), pt[1].get<float>());
			}
		}
		if (c.preset != ecs::CCurve::Preset::Custom && j.contains("preset")) {
			// keep authored points; mark custom only when points diverge later
		}
	} else if (c.preset != ecs::CCurve::Preset::Custom) {
		curve::applyPreset(c, c.preset);
	}
	if (j.contains("handles") && j["handles"].is_array()) {
		c.handles.clear();
		for (const auto& h : j["handles"]) {
			ecs::CCurve::Handle hd;
			if (h.is_object()) {
				if (h.contains("in") && h["in"].is_array() && h["in"].size() >= 2) {
					hd.in = {h["in"][0].get<float>(), h["in"][1].get<float>()};
				}
				if (h.contains("out") && h["out"].is_array() && h["out"].size() >= 2) {
					hd.out = {h["out"][0].get<float>(), h["out"][1].get<float>()};
				}
			}
			c.handles.push_back(hd);
		}
	}
	curve::ensureValid(c);
}

namespace {

std::string legacyPlotStyleName(int style) {
	switch (style) {
	case 0:
		return "Separate Bars 01";
	case 1:
		return "Separate Rings 01";
	case 2:
		return "Separate Pie 01";
	case 3:
		return "Separate Rect 01";
	case 4:
		return "Separate Waves 01";
	case 5:
		return "Separate Screen 01";
	default:
		return "Normal";
	}
}

bool optionsEmpty(const std::string& s) {
	if (s.empty()) {
		return true;
	}
	try {
		const auto j = json::parse(s);
		return !j.is_object() || j.empty();
	} catch (...) {
		return true;
	}
}

void readRgb(const json& j, const char* key, float& r, float& g, float& b) {
	if (!j.contains(key) || !j[key].is_array() || j[key].size() < 3) {
		return;
	}
	r = j[key][0].get<float>();
	g = j[key][1].get<float>();
	b = j[key][2].get<float>();
}

json rgbArr(float r, float g, float b) {
	return json::array({r, g, b});
}

void readRgba(const json& j, const char* key, float& r, float& g, float& b, float& a) {
	if (!j.contains(key) || !j[key].is_array() || j[key].size() < 3) {
		return;
	}
	r = j[key][0].get<float>();
	g = j[key][1].get<float>();
	b = j[key][2].get<float>();
	if (j[key].size() >= 4) {
		a = j[key][3].get<float>();
	}
}

json rgbaArr(float r, float g, float b, float a) {
	return json::array({r, g, b, a});
}

} // namespace

json parseOptions(const std::string& optionsJson) {
	try {
		auto j = json::parse(optionsJson.empty() ? "{}" : optionsJson);
		if (!j.is_object()) {
			return json::object();
		}
		return j;
	} catch (...) {
		return json::object();
	}
}

namespace {

struct LiveKey {
	const std::string* json = nullptr;
	uint32_t id = 0;
	bool operator==(const LiveKey& o) const { return json == o.json && id == o.id; }
};

struct LiveKeyHash {
	size_t operator()(const LiveKey& k) const {
		return std::hash<const void*>{}(k.json) ^ (std::hash<uint32_t>{}(k.id) + 0x9e3779b9u);
	}
};

struct LiveOptions {
	json parsed;
	size_t size = 0;
	bool ready = false;
	bool dirty = false;
};

std::unordered_map<LiveKey, LiveOptions, LiveKeyHash> g_live;

LiveKey liveKey(const ecs::CPixelEffectStep& step) {
	return {&step.optionsJson, step.id};
}

LiveOptions& liveEntry(const ecs::CPixelEffectStep& step) {
	if (g_live.size() > 256) {
		g_live.clear();
	}
	LiveOptions& e = g_live[liveKey(step)];
	if (e.ready && !e.dirty && e.size != step.optionsJson.size()) {
		e.ready = false;
	}
	if (!e.ready) {
		e.parsed = parseOptions(step.optionsJson);
		e.size = step.optionsJson.size();
		e.ready = true;
		e.dirty = false;
	}
	return e;
}

} // namespace

const json& liveOptions(const ecs::CPixelEffectStep& step) {
	return liveEntry(step).parsed;
}

json& mutableLiveOptions(ecs::CPixelEffectStep& step) {
	LiveOptions& e = liveEntry(step);
	e.dirty = true;
	return e.parsed;
}

void syncLiveOptionsToJson(ecs::CPixelEffectStep& step) {
	const auto it = g_live.find(liveKey(step));
	if (it == g_live.end() || !it->second.dirty) {
		return;
	}
	step.optionsJson = it->second.parsed.dump();
	it->second.size = step.optionsJson.size();
	it->second.dirty = false;
}

void invalidateLiveOptions(const ecs::CPixelEffectStep& step) {
	g_live.erase(liveKey(step));
}

void storeOptions(ecs::CPixelEffectStep& step, const json& options) {
	step.optionsJson = options.dump();
	LiveOptions& e = g_live[liveKey(step)];
	e.parsed = options;
	e.size = step.optionsJson.size();
	e.ready = true;
	e.dirty = false;
}

std::string defaultOptionsJson(const std::string& effectId, ecs::PixelEffectPhase phase) {
	using namespace ecs;
	if (phase == PixelEffectPhase::Image) {
		if (effectId == kPixelFxBrightnessContrast) {
			return encodeBrightnessContrast({});
		}
		if (effectId == kPixelFxHueSaturation) {
			return encodeHueSaturation({});
		}
		if (effectId == kPixelFxExposure) {
			return encodeExposure({});
		}
		if (effectId == kPixelFxLevels) {
			return encodeLevels({});
		}
		if (effectId == kPixelFxVibrance) {
			return encodeVibrance({});
		}
		if (effectId == kPixelFxColorBalance) {
			return encodeColorBalance({});
		}
		if (effectId == kPixelFxSharpen) {
			return encodeSharpen({});
		}
		if (effectId == kPixelFxTrail) {
			return encodeTrail({});
		}
		if (effectId == kPixelFxFrameDiff) {
			return encodeFrameDiff({});
		}
		if (effectId == kPixelFxFreeze) {
			return encodeFreeze({});
		}
		if (effectId == kPixelFxStrobe) {
			return encodeStrobe({});
		}
		if (effectId == kPixelFxEcho) {
			return encodeEcho({});
		}
		if (effectId == kPixelFxFeedback) {
			return encodeFeedback({});
		}
		if (effectId == kPixelFxOklab) {
			return encodeOklab({});
		}
		if (effectId == kPixelFxLumaKey) {
			return encodeLumaKey({});
		}
		if (effectId == kPixelFxColorKey) {
			return encodeColorKey({});
		}
		if (effectId == kPixelFxLumaBands) {
			return encodeLumaBands({});
		}
		if (effectId == kPixelFxCrop) {
			return encodeCrop({});
		}
		if (effectId == kPixelFxCodexBlock) {
			return encodeCodexBlock({});
		}
		if (effectId == kPixelFxCodexLine) {
			return encodeCodexLine({});
		}
		if (effectId == kPixelFxCodexResize) {
			return encodeCodexResize({});
		}
		if (effectId == kPixelFxCodexBits) {
			return encodeCodexBits({});
		}
		if (effectId == kPixelFxCodexPalette) {
			return encodeCodexPalette({});
		}
		if (effectId == kPixelFxCodexChroma) {
			return encodeCodexChroma({});
		}
		if (effectId == kPixelFxCodexRun) {
			return encodeCodexRun({});
		}
		if (effectId == kPixelFxCodexPair) {
			return encodeCodexPair({});
		}
		if (effectId == kPixelFxCodexGif) {
			return encodeCodexGif({});
		}
		if (effectId == kPixelFxCodexEdge) {
			return encodeCodexEdge({});
		}
		if (effectId == kPixelFxCodexHalftone) {
			return encodeCodexHalftone({});
		}
		if (effectId == kPixelFxCodexAudio) {
			return encodeCodexAudio({});
		}
		if (effectId == kPixelFxAspect) {
			return encodeAspect({});
		}
		if (effectId == kPixelFxHeight3d) {
			return encodeHeight3d({});
		}
		if (effectId == kPixelFxTowers) {
			return encodeTowers({});
		}
		if (effectId == kPixelFxThreshold) {
			return encodeThreshold({});
		}
		if (effectId == kPixelFxDither) {
			return encodeDither({});
		}
		if (effectId == kPixelFxBlur) {
			return encodeBlur({});
		}
		if (effectId == kPixelFxEdgeDetect) {
			return encodeEdge({});
		}
		if (effectId == kPixelFxTint) {
			return encodeTint({});
		}
		if (effectId == kPixelFxMirror) {
			return encodeMirror({});
		}
		if (effectId == kPixelFxPosterize) {
			return encodePosterize({});
		}
		if (effectId == kPixelFxPixelSort) {
			return encodePixelSort({});
		}
		if (effectId == kPixelFxPaintyAbstract) {
			return encodePaintyAbstract({});
		}
		if (effectId == kPixelFxNoise) {
			return encodeNoise({});
		}
		if (effectId == kPixelFxPhotocopy) {
			return encodePhotocopy({});
		}
		if (effectId == kPixelFxVignette) {
			return encodeVignette({});
		}
		if (effectId == kPixelFxChromaticAberration) {
			return encodeChromatic({});
		}
		if (effectId == kPixelFxYcSplit) {
			return encodeYcSplit({});
		}
		if (effectId == kPixelFxTapeDropout) {
			return encodeTapeDropout({});
		}
		if (effectId == kPixelFxHeadSwitch) {
			return encodeHeadSwitch({});
		}
		if (effectId == kPixelFxTimebase) {
			return encodeTimebase({});
		}
		if (effectId == kPixelFxGhost) {
			return encodeGhost({});
		}
		if (effectId == kPixelFxSolarize) {
			return encodeSolarize({});
		}
		if (effectId == kPixelFxColorMatrix) {
			return encodeColorMatrix({});
		}
		if (effectId == kPixelFxRotate) {
			return encodeRotate({});
		}
		if (effectId == kPixelFxDuplicate) {
			return encodeDuplicate({});
		}
		if (effectId == kPixelFxStepRepeat) {
			return encodeStepRepeat({});
		}
		if (effectId == kPixelFxOrnament) {
			return encodeOrnament({});
		}
		if (effectId == kPixelFxBulge) {
			return encodeBulge({});
		}
		if (effectId == kPixelFxRipple) {
			return encodeRipple({});
		}
		if (effectId == kPixelFxGridOffset) {
			return encodeGridOffset({});
		}
		if (effectId == kPixelFxTunnel) {
			return encodeTunnel({});
		}
		if (effectId == kPixelFxKaleidoscope) {
			return encodeKaleidoscope({});
		}
		if (effectId == kPixelFxIsf) {
			return json{{"path", ""}, {"source", ""}, {"meta", json::array()}}.dump();
		}
		return "{}";
	}
	if (phase == PixelEffectPhase::Draw) {
		if (effectId == kPixelFxPixelate) {
			return encodePixelate({});
		}
		if (effectId == kPixelFxPixelateFlow) {
			return encodePixelateFlow({});
		}
		if (effectId == kPixelFxMesh) {
			return encodeMesh({});
		}
		if (effectId == kPixelFxTruncTiling) {
			return encodeTruncTiling({});
		}
		if (effectId == kPixelFxFourierTrace) {
			return encodeFourierTrace({});
		}
		if (effectId == kPixelFxScanModulate) {
			return encodeScanModulate({});
		}
		if (effectId == kPixelFxAudioInput) {
			return encodeAudioInput({});
		}
		if (effectId == kPixelFxPointCloud) {
			return encodePointCloud({});
		}
		if (effectId == kPixelFxContour) {
			return encodeContour({});
		}
		if (effectId == kPixelFxBezierChrome) {
			return encodeBezierChrome({});
		}
		if (effectId == kPixelFxSpiral) {
			return encodeSpiral({});
		}
		if (effectId == kPixelFxHatch) {
			return encodeHatch({});
		}
		if (effectId == kPixelFxOrnament) {
			return encodeOrnament({});
		}
		if (effectId == kPixelFxRings) {
			return encodeRings({});
		}
		if (effectId == kPixelFxLineScan) {
			return encodeLineScan({});
		}
		if (effectId == kPixelFxAscii) {
			return encodeAscii({});
		}
		if (effectId == kPixelFxPython) {
			return encodePython({});
		}
		if (effectId == kPixelFxDrawNoise || effectId == "noise") {
			return encodeDrawNoise({});
		}
		if (effectId == kPixelFxDrawBulge) {
			return encodeBulge({});
		}
		return "{}";
	}
	// Generate
	if (effectId == kPixelFxDots || effectId == "dots") {
		return encodeDots({});
	}
	if (effectId == kPixelFxStripes || effectId == "stripes") {
		return encodeStripes({});
	}
	if (effectId == kPixelFxGradient || effectId == "gradient") {
		return encodeGradient({});
	}
	if (effectId == kPixelFxCheckerboard || effectId == "checkerboard") {
		return encodeCheckerboard({});
	}
	if (effectId == kPixelFxWaveform) {
		return encodeWaveform({});
	}
	if (effectId == kPixelFxPlasma) {
		return encodePlasma({});
	}
	if (effectId == kPixelFxHyperdim) {
		return encodeHyperdim({});
	}
	if (effectId == kPixelFxCells) {
		return encodeCells({});
	}
	if (effectId == kPixelFxLissajous) {
		return encodeLissajous({});
	}
	if (effectId == kPixelFxText) {
		return encodeTextGen({});
	}
	if (effectId == kPixelFxRasterBars) {
		return encodeRasterBars({});
	}
	if (effectId == kPixelFxColorOsc) {
		return encodeColorOsc({});
	}
	if (effectId == kPixelFxDualOsc) {
		return encodeDualOsc({});
	}
	if (effectId == kPixelFxLights) {
		return encodeLights({});
	}
	if (effectId == kPixelFxShape3d) {
		return encodeShape3d({});
	}
	if (effectId == kPixelFxObj) {
		return encodeObjGen({});
	}
	if (effectId == kPixelFxWebcam) {
		return encodeWebcamGen({});
	}
	if (effectId == kPixelFxVideo) {
		return encodeVideoGen({});
	}
	if (effectId == kPixelFxImage) {
		return encodeImageGen({});
	}
	if (effectId == kPixelFxSequence) {
		return encodeSequenceGen({});
	}
	if (effectId == kPixelFxCast) {
		return encodeCastGen({});
	}
	if (effectId == kPixelFxIsf) {
		return json{{"path", ""}, {"source", ""}, {"meta", json::array()}, {"generator", true}}
			.dump();
	}
	json o;
	o["family"] = "pixel";
	o["name"] = effectId;
	return o.dump();
}

void ensureStepOptions(ecs::CPixelEffectStep& step) {
	if (!optionsEmpty(step.optionsJson)) {
		return;
	}
	step.optionsJson = defaultOptionsJson(step.effectId, step.phase);
}

ecs::CPixelEffectStep makeEffectStep(ecs::PixelEffectPhase phase, const std::string& effectId,
									 bool enabled) {
	ecs::CPixelEffectStep s;
	s.phase = phase;
	s.effectId = effectId;
	s.enabled = enabled;
	s.optionsJson = defaultOptionsJson(effectId, phase);
	return s;
}

ecs::BrightnessContrastSettings decodeBrightnessContrast(const std::string& optionsJson) {
	ecs::BrightnessContrastSettings s;
	const auto j = parseOptions(optionsJson);
	s.brightness = j.value("brightness", s.brightness);
	s.contrast = j.value("contrast", s.contrast);
	s.saturation = j.value("saturation", s.saturation);
	s.gamma = j.value("gamma", s.gamma);
	return s;
}

std::string encodeBrightnessContrast(const ecs::BrightnessContrastSettings& s) {
	return json{{"brightness", s.brightness},
				{"contrast", s.contrast},
				{"saturation", s.saturation},
				{"gamma", s.gamma}}
		.dump();
}

ecs::HueSaturationSettings decodeHueSaturation(const std::string& optionsJson) {
	ecs::HueSaturationSettings s;
	const auto j = parseOptions(optionsJson);
	s.hue = j.value("hue", s.hue);
	s.saturation = j.value("saturation", s.saturation);
	s.lightness = j.value("lightness", s.lightness);
	return s;
}

std::string encodeHueSaturation(const ecs::HueSaturationSettings& s) {
	return json{{"hue", s.hue}, {"saturation", s.saturation}, {"lightness", s.lightness}}.dump();
}

ecs::ExposureSettings decodeExposure(const std::string& optionsJson) {
	ecs::ExposureSettings s;
	const auto j = parseOptions(optionsJson);
	s.exposure = j.value("exposure", s.exposure);
	s.offset = j.value("offset", s.offset);
	s.gamma = j.value("gamma", s.gamma);
	return s;
}

std::string encodeExposure(const ecs::ExposureSettings& s) {
	return json{{"exposure", s.exposure}, {"offset", s.offset}, {"gamma", s.gamma}}.dump();
}

ecs::LevelsSettings decodeLevels(const std::string& optionsJson) {
	ecs::LevelsSettings s;
	const auto j = parseOptions(optionsJson);
	s.inBlack = j.value("inBlack", s.inBlack);
	s.inWhite = j.value("inWhite", s.inWhite);
	s.inGamma = j.value("inGamma", s.inGamma);
	s.outBlack = j.value("outBlack", s.outBlack);
	s.outWhite = j.value("outWhite", s.outWhite);
	return s;
}

std::string encodeLevels(const ecs::LevelsSettings& s) {
	return json{{"inBlack", s.inBlack},
				{"inWhite", s.inWhite},
				{"inGamma", s.inGamma},
				{"outBlack", s.outBlack},
				{"outWhite", s.outWhite}}
		.dump();
}

ecs::VibranceSettings decodeVibrance(const std::string& optionsJson) {
	ecs::VibranceSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeVibrance(const ecs::VibranceSettings& s) {
	return json{{"amount", s.amount}}.dump();
}

ecs::ColorBalanceSettings decodeColorBalance(const std::string& optionsJson) {
	ecs::ColorBalanceSettings s;
	const auto j = parseOptions(optionsJson);
	s.cyanRed = j.value("cyanRed", s.cyanRed);
	s.magentaGreen = j.value("magentaGreen", s.magentaGreen);
	s.yellowBlue = j.value("yellowBlue", s.yellowBlue);
	s.preserveLuma = j.value("preserveLuma", s.preserveLuma);
	return s;
}

std::string encodeColorBalance(const ecs::ColorBalanceSettings& s) {
	return json{{"cyanRed", s.cyanRed},
				{"magentaGreen", s.magentaGreen},
				{"yellowBlue", s.yellowBlue},
				{"preserveLuma", s.preserveLuma}}
		.dump();
}

ecs::SharpenSettings decodeSharpen(const std::string& optionsJson) {
	ecs::SharpenSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeSharpen(const ecs::SharpenSettings& s) {
	return json{{"amount", s.amount}}.dump();
}

ecs::TrailSettings decodeTrail(const std::string& optionsJson) {
	ecs::TrailSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeTrail(const ecs::TrailSettings& s) {
	return json{{"amount", s.amount}}.dump();
}

ecs::FrameDiffSettings decodeFrameDiff(const std::string& optionsJson) {
	ecs::FrameDiffSettings s;
	const auto j = parseOptions(optionsJson);
	s.gain = j.value("gain", s.gain);
	s.absolute = j.value("absolute", s.absolute);
	return s;
}

std::string encodeFrameDiff(const ecs::FrameDiffSettings& s) {
	return json{{"gain", s.gain}, {"absolute", s.absolute}}.dump();
}

ecs::FreezeSettings decodeFreeze(const std::string& optionsJson) {
	ecs::FreezeSettings s;
	const auto j = parseOptions(optionsJson);
	s.hold = j.value("hold", s.hold);
	return s;
}

std::string encodeFreeze(const ecs::FreezeSettings& s) {
	return json{{"hold", s.hold}}.dump();
}

ecs::StrobeSettings decodeStrobe(const std::string& optionsJson) {
	ecs::StrobeSettings s;
	const auto j = parseOptions(optionsJson);
	s.rateHz = j.value("rateHz", s.rateHz);
	s.duty = j.value("duty", s.duty);
	return s;
}

std::string encodeStrobe(const ecs::StrobeSettings& s) {
	return json{{"rateHz", s.rateHz}, {"duty", s.duty}}.dump();
}

ecs::EchoSettings decodeEcho(const std::string& optionsJson) {
	ecs::EchoSettings s;
	const auto j = parseOptions(optionsJson);
	s.delayFrames = j.value("delayFrames", s.delayFrames);
	s.mix = j.value("mix", s.mix);
	return s;
}

std::string encodeEcho(const ecs::EchoSettings& s) {
	return json{{"delayFrames", s.delayFrames}, {"mix", s.mix}}.dump();
}

ecs::ThresholdSettings decodeThreshold(const std::string& optionsJson) {
	ecs::ThresholdSettings s;
	const auto j = parseOptions(optionsJson);
	s.threshold = j.value("threshold", s.threshold);
	s.invert = j.value("invert", s.invert);
	return s;
}

std::string encodeThreshold(const ecs::ThresholdSettings& s) {
	return json{{"threshold", s.threshold}, {"invert", s.invert}}.dump();
}

ecs::DitherSettings decodeDither(const std::string& optionsJson) {
	ecs::DitherSettings s;
	const auto j = parseOptions(optionsJson);
	s.type = j.value("type", s.type);
	s.levels = j.value("levels", s.levels);
	s.size = j.value("size", s.size);
	return s;
}

std::string encodeDither(const ecs::DitherSettings& s) {
	return json{{"type", s.type}, {"levels", s.levels}, {"size", s.size}}.dump();
}

ecs::BlurSettings decodeBlur(const std::string& optionsJson) {
	ecs::BlurSettings s;
	const auto j = parseOptions(optionsJson);
	s.radius = j.value("radius", j.value("amount", s.radius));
	s.horizontal = j.value("horizontal", s.horizontal);
	s.vertical = j.value("vertical", s.vertical);
	s.map = j.value("map", s.map);
	s.invert = j.value("invert", s.invert);
	s.keyR = j.value("keyR", s.keyR);
	s.keyG = j.value("keyG", s.keyG);
	s.keyB = j.value("keyB", s.keyB);
	s.tolerance = j.value("tolerance", s.tolerance);
	s.softness = j.value("softness", s.softness);
	s.focus = j.value("focus", s.focus);
	s.range = j.value("range", s.range);
	s.gradient = j.value("gradient", s.gradient);
	s.position = j.value("position", s.position);
	return s;
}

std::string encodeBlur(const ecs::BlurSettings& s) {
	return json{{"radius", s.radius},		{"horizontal", s.horizontal},
				{"vertical", s.vertical},	{"map", s.map},
				{"invert", s.invert},		{"keyR", s.keyR},
				{"keyG", s.keyG},			{"keyB", s.keyB},
				{"tolerance", s.tolerance}, {"softness", s.softness},
				{"focus", s.focus},			{"range", s.range},
				{"gradient", s.gradient},	{"position", s.position}}
		.dump();
}

ecs::EdgeSettings decodeEdge(const std::string& optionsJson) {
	ecs::EdgeSettings s;
	const auto j = parseOptions(optionsJson);
	s.strength = j.value("strength", s.strength);
	return s;
}

std::string encodeEdge(const ecs::EdgeSettings& s) {
	return json{{"strength", s.strength}}.dump();
}

ecs::TintSettings decodeTint(const std::string& optionsJson) {
	ecs::TintSettings s;
	const auto j = parseOptions(optionsJson);
	s.r = j.value("r", s.r);
	s.g = j.value("g", s.g);
	s.b = j.value("b", s.b);
	s.strength = j.value("strength", s.strength);
	s.convertToGrey = j.value("convertToGrey", s.convertToGrey);
	return s;
}

std::string encodeTint(const ecs::TintSettings& s) {
	return json{{"r", s.r},
				{"g", s.g},
				{"b", s.b},
				{"strength", s.strength},
				{"convertToGrey", s.convertToGrey}}
		.dump();
}

ecs::MirrorSettings decodeMirror(const std::string& optionsJson) {
	ecs::MirrorSettings s;
	const auto j = parseOptions(optionsJson);
	s.horizontal = j.value("horizontal", s.horizontal);
	s.vertical = j.value("vertical", s.vertical);
	return s;
}

std::string encodeMirror(const ecs::MirrorSettings& s) {
	return json{{"horizontal", s.horizontal}, {"vertical", s.vertical}}.dump();
}

ecs::PosterizeSettings decodePosterize(const std::string& optionsJson) {
	ecs::PosterizeSettings s;
	const auto j = parseOptions(optionsJson);
	s.levels = j.value("levels", s.levels);
	return s;
}

std::string encodePosterize(const ecs::PosterizeSettings& s) {
	return json{{"levels", s.levels}}.dump();
}

ecs::PixelSortSettings decodePixelSort(const std::string& optionsJson) {
	ecs::PixelSortSettings s;
	const auto j = parseOptions(optionsJson);
	s.axis = j.value("axis", s.axis);
	s.angleDeg = j.value("angleDeg", s.angleDeg);
	s.key = j.value("key", s.key);
	s.intervalKey = j.value("intervalKey", s.intervalKey);
	s.interval = j.value("interval", s.interval);
	s.channels = j.value("channels", s.channels);
	s.lo = j.value("lo", s.lo);
	s.hi = j.value("hi", s.hi);
	s.softness = j.value("softness", s.softness);
	s.invertRange = j.value("invertRange", s.invertRange);
	s.descending = j.value("descending", s.descending);
	s.snake = j.value("snake", s.snake);
	s.reverseOdd = j.value("reverseOdd", s.reverseOdd);
	s.minSpan = j.value("minSpan", s.minSpan);
	s.maxSpan = j.value("maxSpan", s.maxSpan);
	s.randomness = j.value("randomness", s.randomness);
	s.wrap = j.value("wrap", s.wrap);
	s.amount = j.value("amount", s.amount);
	s.maskIntervals = j.value("maskIntervals", s.maskIntervals);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodePixelSort(const ecs::PixelSortSettings& s) {
	return json{{"axis", s.axis},
				{"angleDeg", s.angleDeg},
				{"key", s.key},
				{"intervalKey", s.intervalKey},
				{"interval", s.interval},
				{"channels", s.channels},
				{"lo", s.lo},
				{"hi", s.hi},
				{"softness", s.softness},
				{"invertRange", s.invertRange},
				{"descending", s.descending},
				{"snake", s.snake},
				{"reverseOdd", s.reverseOdd},
				{"minSpan", s.minSpan},
				{"maxSpan", s.maxSpan},
				{"randomness", s.randomness},
				{"wrap", s.wrap},
				{"amount", s.amount},
				{"maskIntervals", s.maskIntervals},
				{"seed", s.seed}}
		.dump();
}

ecs::PaintyAbstractSettings decodePaintyAbstract(const std::string& optionsJson) {
	ecs::PaintyAbstractSettings s;
	const auto j = parseOptions(optionsJson);
	s.sigmaE = j.value("sigmaE", s.sigmaE);
	s.sigmaG = j.value("sigmaG", s.sigmaG);
	s.sigmaR = j.value("sigmaR", s.sigmaR);
	s.tau = j.value("tau", s.tau);
	s.edgeBoost = j.value("edgeBoost", s.edgeBoost);
	return s;
}

std::string encodePaintyAbstract(const ecs::PaintyAbstractSettings& s) {
	return json{{"sigmaE", s.sigmaE},
				{"sigmaG", s.sigmaG},
				{"sigmaR", s.sigmaR},
				{"tau", s.tau},
				{"edgeBoost", s.edgeBoost}}
		.dump();
}

ecs::NoiseSettings decodeNoise(const std::string& optionsJson) {
	ecs::NoiseSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	s.monochrome = j.value("monochrome", s.monochrome);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodeNoise(const ecs::NoiseSettings& s) {
	return json{{"amount", s.amount}, {"monochrome", s.monochrome}, {"seed", s.seed}}.dump();
}

ecs::PhotocopySettings decodePhotocopy(const std::string& optionsJson) {
	ecs::PhotocopySettings s;
	const auto j = parseOptions(optionsJson);
	s.black = j.value("black", s.black);
	s.white = j.value("white", s.white);
	s.gamma = j.value("gamma", s.gamma);
	s.levels = j.value("levels", s.levels);
	s.grain = j.value("grain", s.grain);
	s.grainSize = j.value("grainSize", s.grainSize);
	s.blotch = j.value("blotch", s.blotch);
	s.blotchSize = j.value("blotchSize", s.blotchSize);
	s.seed = j.value("seed", s.seed);
	s.invert = j.value("invert", s.invert);
	return s;
}

std::string encodePhotocopy(const ecs::PhotocopySettings& s) {
	return json{{"black", s.black},	  {"white", s.white},			{"gamma", s.gamma},
				{"levels", s.levels}, {"grain", s.grain},			{"grainSize", s.grainSize},
				{"blotch", s.blotch}, {"blotchSize", s.blotchSize}, {"seed", s.seed},
				{"invert", s.invert}}
		.dump();
}

ecs::VignetteSettings decodeVignette(const std::string& optionsJson) {
	ecs::VignetteSettings s;
	const auto j = parseOptions(optionsJson);
	s.strength = j.value("strength", s.strength);
	s.radius = j.value("radius", s.radius);
	s.softness = j.value("softness", s.softness);
	return s;
}

std::string encodeVignette(const ecs::VignetteSettings& s) {
	return json{{"strength", s.strength}, {"radius", s.radius}, {"softness", s.softness}}.dump();
}

ecs::ChromaticSettings decodeChromatic(const std::string& optionsJson) {
	ecs::ChromaticSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeChromatic(const ecs::ChromaticSettings& s) {
	return json{{"amount", s.amount}}.dump();
}

ecs::YcSplitSettings decodeYcSplit(const std::string& optionsJson) {
	ecs::YcSplitSettings s;
	const auto j = parseOptions(optionsJson);
	s.chromaBlur = j.value("chromaBlur", s.chromaBlur);
	s.chromaShift = j.value("chromaShift", s.chromaShift);
	s.chromaGain = j.value("chromaGain", s.chromaGain);
	s.lumaGain = j.value("lumaGain", s.lumaGain);
	return s;
}

std::string encodeYcSplit(const ecs::YcSplitSettings& s) {
	return json{{"chromaBlur", s.chromaBlur},
				{"chromaShift", s.chromaShift},
				{"chromaGain", s.chromaGain},
				{"lumaGain", s.lumaGain}}
		.dump();
}

ecs::TapeDropoutSettings decodeTapeDropout(const std::string& optionsJson) {
	ecs::TapeDropoutSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", s.amount);
	s.length = j.value("length", s.length);
	s.strength = j.value("strength", s.strength);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodeTapeDropout(const ecs::TapeDropoutSettings& s) {
	return json{
		{"amount", s.amount}, {"length", s.length}, {"strength", s.strength}, {"seed", s.seed}}
		.dump();
}

ecs::HeadSwitchSettings decodeHeadSwitch(const std::string& optionsJson) {
	ecs::HeadSwitchSettings s;
	const auto j = parseOptions(optionsJson);
	s.height = j.value("height", s.height);
	s.shift = j.value("shift", s.shift);
	s.noise = j.value("noise", s.noise);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodeHeadSwitch(const ecs::HeadSwitchSettings& s) {
	return json{{"height", s.height}, {"shift", s.shift}, {"noise", s.noise}, {"seed", s.seed}}
		.dump();
}

ecs::TimebaseSettings decodeTimebase(const std::string& optionsJson) {
	ecs::TimebaseSettings s;
	const auto j = parseOptions(optionsJson);
	s.roll = j.value("roll", s.roll);
	s.rollSpeed = j.value("rollSpeed", s.rollSpeed);
	s.hShift = j.value("hShift", s.hShift);
	s.tearPos = j.value("tearPos", s.tearPos);
	s.tearShift = j.value("tearShift", s.tearShift);
	s.jitter = j.value("jitter", s.jitter);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodeTimebase(const ecs::TimebaseSettings& s) {
	return json{{"roll", s.roll},		{"rollSpeed", s.rollSpeed}, {"hShift", s.hShift},
				{"tearPos", s.tearPos}, {"tearShift", s.tearShift}, {"jitter", s.jitter},
				{"seed", s.seed}}
		.dump();
}

ecs::GhostSettings decodeGhost(const std::string& optionsJson) {
	ecs::GhostSettings s;
	const auto j = parseOptions(optionsJson);
	s.distance = j.value("distance", s.distance);
	s.gain = j.value("gain", s.gain);
	s.taps = j.value("taps", s.taps);
	s.falloff = j.value("falloff", s.falloff);
	return s;
}

std::string encodeGhost(const ecs::GhostSettings& s) {
	return json{
		{"distance", s.distance}, {"gain", s.gain}, {"taps", s.taps}, {"falloff", s.falloff}}
		.dump();
}

ecs::SolarizeSettings decodeSolarize(const std::string& optionsJson) {
	ecs::SolarizeSettings s;
	const auto j = parseOptions(optionsJson);
	s.threshold = j.value("threshold", s.threshold);
	s.amount = j.value("amount", s.amount);
	s.softness = j.value("softness", s.softness);
	return s;
}

std::string encodeSolarize(const ecs::SolarizeSettings& s) {
	return json{{"threshold", s.threshold}, {"amount", s.amount}, {"softness", s.softness}}.dump();
}

ecs::ColorMatrixSettings decodeColorMatrix(const std::string& optionsJson) {
	ecs::ColorMatrixSettings s;
	const auto j = parseOptions(optionsJson);
	s.rR = j.value("rR", s.rR);
	s.rG = j.value("rG", s.rG);
	s.rB = j.value("rB", s.rB);
	s.gR = j.value("gR", s.gR);
	s.gG = j.value("gG", s.gG);
	s.gB = j.value("gB", s.gB);
	s.bR = j.value("bR", s.bR);
	s.bG = j.value("bG", s.bG);
	s.bB = j.value("bB", s.bB);
	return s;
}

std::string encodeColorMatrix(const ecs::ColorMatrixSettings& s) {
	return json{{"rR", s.rR}, {"rG", s.rG}, {"rB", s.rB}, {"gR", s.gR}, {"gG", s.gG},
				{"gB", s.gB}, {"bR", s.bR}, {"bG", s.bG}, {"bB", s.bB}}
		.dump();
}

ecs::RotateSettings decodeRotate(const std::string& optionsJson) {
	ecs::RotateSettings s;
	const auto j = parseOptions(optionsJson);
	s.rotate90Count = j.value("rotate90Count", s.rotate90Count);
	s.mirrorH = j.value("mirrorH", j.value("horizontalMirror", s.mirrorH));
	s.mirrorV = j.value("mirrorV", j.value("verticalMirror", s.mirrorV));
	return s;
}

std::string encodeRotate(const ecs::RotateSettings& s) {
	return json{{"rotate90Count", s.rotate90Count}, {"mirrorH", s.mirrorH}, {"mirrorV", s.mirrorV}}
		.dump();
}

ecs::DuplicateSettings decodeDuplicate(const std::string& optionsJson) {
	ecs::DuplicateSettings s;
	const auto j = parseOptions(optionsJson);
	s.hCount = j.value("hCount", s.hCount);
	s.vCount = j.value("vCount", s.vCount);
	s.mirror = j.value("mirror", s.mirror);
	return s;
}

std::string encodeDuplicate(const ecs::DuplicateSettings& s) {
	return json{{"hCount", s.hCount}, {"vCount", s.vCount}, {"mirror", s.mirror}}.dump();
}

ecs::StepRepeatSettings decodeStepRepeat(const std::string& optionsJson) {
	ecs::StepRepeatSettings s;
	const auto j = parseOptions(optionsJson);
	s.countX = j.value("countX", s.countX);
	s.countY = j.value("countY", s.countY);
	s.spacingX = j.value("spacingX", s.spacingX);
	s.spacingY = j.value("spacingY", s.spacingY);
	s.scale = j.value("scale", s.scale);
	s.scaleInc = j.value("scaleInc", s.scaleInc);
	s.rotationDeg = j.value("rotationDeg", s.rotationDeg);
	s.rotationInc = j.value("rotationInc", s.rotationInc);
	s.brickX = j.value("brickX", s.brickX);
	s.brickY = j.value("brickY", s.brickY);
	s.jitter = j.value("jitter", s.jitter);
	s.seed = j.value("seed", s.seed);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	return s;
}

std::string encodeStepRepeat(const ecs::StepRepeatSettings& s) {
	return json{{"countX", s.countX},
				{"countY", s.countY},
				{"spacingX", s.spacingX},
				{"spacingY", s.spacingY},
				{"scale", s.scale},
				{"scaleInc", s.scaleInc},
				{"rotationDeg", s.rotationDeg},
				{"rotationInc", s.rotationInc},
				{"brickX", s.brickX},
				{"brickY", s.brickY},
				{"jitter", s.jitter},
				{"seed", s.seed},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)}}
		.dump();
}

ecs::OrnamentSettings decodeOrnament(const std::string& optionsJson) {
	ecs::OrnamentSettings s;
	const auto j = parseOptions(optionsJson);
	s.group = j.value("group", j.value("wallpaperGroup", s.group));
	s.tileSize = j.value("tileSize", s.tileSize);
	s.angleDeg = j.value("angleDeg", j.value("angle", s.angleDeg));
	s.offsetX = j.value("offsetX", s.offsetX);
	s.offsetY = j.value("offsetY", s.offsetY);
	s.filterOffsetX = j.value("filterOffsetX", s.filterOffsetX);
	s.filterOffsetY = j.value("filterOffsetY", s.filterOffsetY);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	return s;
}

std::string encodeOrnament(const ecs::OrnamentSettings& s) {
	return json{{"group", s.group},
				{"tileSize", s.tileSize},
				{"angleDeg", s.angleDeg},
				{"offsetX", s.offsetX},
				{"offsetY", s.offsetY},
				{"filterOffsetX", s.filterOffsetX},
				{"filterOffsetY", s.filterOffsetY},
				{"strokeWidth", s.strokeWidth}}
		.dump();
}

namespace {

// Flat keys (`distXKind`, `distXPos`, ...) so drive slots can write them one at a time.
void decodePixelateDistAxis(const json& j, const char* prefix, ecs::PixelateDistAxis& a) {
	const std::string p = prefix;
	a.kind = std::clamp(j.value(p + "Kind", a.kind), 0,
						static_cast<int>(ecs::PixelateDistKind::Count) - 1);
	a.pos = j.value(p + "Pos", a.pos);
	a.zoom = j.value(p + "Zoom", a.zoom);
	a.atten = j.value(p + "Atten", a.atten);
	const std::string pathKey = p + "Path";
	if (j.contains(pathKey) && j[pathKey].is_array()) {
		a.pathSamples.clear();
		for (const auto& v : j[pathKey]) {
			if (v.is_number()) {
				a.pathSamples.push_back(std::clamp(v.get<float>(), -1.f, 1.f));
			}
		}
	}
}

void encodePixelateDistAxis(json& j, const char* prefix, const ecs::PixelateDistAxis& a) {
	const std::string p = prefix;
	j[p + "Kind"] = a.kind;
	j[p + "Pos"] = a.pos;
	j[p + "Zoom"] = a.zoom;
	j[p + "Atten"] = a.atten;
	if (!a.pathSamples.empty()) {
		j[p + "Path"] = a.pathSamples;
	}
}

} // namespace

ecs::PixelateSettings decodePixelate(const std::string& optionsJson) {
	ecs::PixelateSettings s;
	curve::applyPreset(s.curveX, ecs::CCurve::Preset::Linear);
	curve::applyPreset(s.curveY, ecs::CCurve::Preset::Linear);
	const auto j = parseOptions(optionsJson);
	s.tilesX = j.value("tilesX", s.tilesX);
	s.tilesY = j.value("tilesY", s.tilesY);
	s.style = j.value("style", s.style);
	if (j.contains("gapX") || j.contains("gapY")) {
		s.gapX = j.value("gapX", s.gapX);
		s.gapY = j.value("gapY", s.gapY);
	} else if (j.contains("gapRatio")) {
		if (j["gapRatio"].is_array() && j["gapRatio"].size() >= 2) {
			s.gapX = j["gapRatio"][0].get<float>();
			s.gapY = j["gapRatio"][1].get<float>();
		} else {
			const float g = j["gapRatio"].get<float>();
			s.gapX = g;
			s.gapY = g;
		}
	}
	if (j.contains("drawStyle") && j["drawStyle"].is_string()) {
		s.drawStyle = j["drawStyle"].get<std::string>();
	} else if (j.contains("pixelStyle") && j["pixelStyle"].is_string()) {
		s.drawStyle = j["pixelStyle"].get<std::string>();
	}
	s.mirror = j.value("mirror", s.mirror);
	s.strength = j.value("strength", s.strength);
	s.barGap = j.value("barGap", s.barGap);
	s.offset = j.value("offset", s.offset);
	if (j.contains("curveX")) {
		decodeCurveJson(j["curveX"], s.curveX);
	}
	if (j.contains("curveY")) {
		decodeCurveJson(j["curveY"], s.curveY);
	}
	// Older steps stored a -1..1 shear with no unit; atan turns it into the same
	// visual angle in degrees (1 stays 45). New saves tag `skewUnit`.
	const bool skewDeg = j.value("skewUnit", std::string()) == "deg";
	auto readSkew = [&](const char* key, float cur) {
		if (!j.contains(key) || !j[key].is_number()) {
			return cur;
		}
		const float v = j[key].get<float>();
		return skewDeg ? v : std::atan(v) * 57.2957795131f;
	};
	s.skewX = readSkew("skewX", s.skewX);
	s.skewY = readSkew("skewY", s.skewY);
	decodePixelateDistAxis(j, "distX", s.distX);
	decodePixelateDistAxis(j, "distY", s.distY);
	if (j.contains("curveXPreset")) {
		curve::applyPreset(s.curveX, static_cast<ecs::CCurve::Preset>(j.value("curveXPreset", 0)));
	}
	if (j.contains("curveYPreset")) {
		curve::applyPreset(s.curveY, static_cast<ecs::CCurve::Preset>(j.value("curveYPreset", 0)));
	}
	return s;
}

std::string encodePixelate(const ecs::PixelateSettings& s) {
	json j{{"tilesX", s.tilesX},
		   {"tilesY", s.tilesY},
		   {"style", s.style},
		   {"gapX", s.gapX},
		   {"gapY", s.gapY},
		   {"drawStyle", s.drawStyle},
		   {"mirror", s.mirror},
		   {"strength", s.strength},
		   {"barGap", s.barGap},
		   {"offset", s.offset},
		   {"curveX", encodeCurveJson(s.curveX)},
		   {"curveY", encodeCurveJson(s.curveY)},
		   {"skewUnit", "deg"},
		   {"skewX", s.skewX},
		   {"skewY", s.skewY}};
	encodePixelateDistAxis(j, "distX", s.distX);
	encodePixelateDistAxis(j, "distY", s.distY);
	return j.dump();
}

ecs::PixelateFlowSettings decodePixelateFlow(const std::string& optionsJson) {
	ecs::PixelateFlowSettings s;
	const auto j = parseOptions(optionsJson);
	s.tilesX = j.value("tilesX", s.tilesX);
	s.tilesY = j.value("tilesY", s.tilesY);
	s.minSize = j.value("minSize", s.minSize);
	s.maxSize = j.value("maxSize", s.maxSize);
	s.gain = j.value("gain", s.gain);
	s.smooth = j.value("smooth", s.smooth);
	s.rotate = j.value("rotate", s.rotate);
	return s;
}

std::string encodePixelateFlow(const ecs::PixelateFlowSettings& s) {
	return json{{"tilesX", s.tilesX},	{"tilesY", s.tilesY}, {"minSize", s.minSize},
				{"maxSize", s.maxSize}, {"gain", s.gain},	  {"smooth", s.smooth},
				{"rotate", s.rotate}}
		.dump();
}

ecs::BulgeSettings decodeBulge(const std::string& optionsJson) {
	ecs::BulgeSettings s;
	curve::applyPreset(s.curveX, ecs::CCurve::Preset::Bulge);
	curve::applyPreset(s.curveY, ecs::CCurve::Preset::Bulge);
	const auto j = parseOptions(optionsJson);
	if (j.contains("curveX")) {
		decodeCurveJson(j["curveX"], s.curveX);
	}
	if (j.contains("curveY")) {
		decodeCurveJson(j["curveY"], s.curveY);
	}
	s.skewX = j.value("skewX", s.skewX);
	s.skewY = j.value("skewY", s.skewY);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeBulge(const ecs::BulgeSettings& s) {
	return json{{"curveX", encodeCurveJson(s.curveX)},
				{"curveY", encodeCurveJson(s.curveY)},
				{"skewX", s.skewX},
				{"skewY", s.skewY},
				{"amount", s.amount}}
		.dump();
}

ecs::RippleSettings decodeRipple(const std::string& optionsJson) {
	ecs::RippleSettings s;
	const auto j = parseOptions(optionsJson);
	s.directionX = j.value("directionX", s.directionX);
	s.directionY = j.value("directionY", s.directionY);
	s.frequency = j.value("frequency", s.frequency);
	s.phase = j.value("phase", s.phase);
	s.phaseOffset = j.value("phaseOffset", s.phaseOffset);
	s.speed = j.value("speed", s.speed);
	s.radial = j.value("radial", s.radial);
	s.centerX = j.value("centerX", s.centerX);
	s.centerY = j.value("centerY", s.centerY);
	return s;
}

std::string encodeRipple(const ecs::RippleSettings& s) {
	return json{
		{"directionX", s.directionX}, {"directionY", s.directionY},	  {"frequency", s.frequency},
		{"phase", s.phase},			  {"phaseOffset", s.phaseOffset}, {"speed", s.speed},
		{"radial", s.radial},		  {"centerX", s.centerX},		  {"centerY", s.centerY}}
		.dump();
}

ecs::GridOffsetSettings decodeGridOffset(const std::string& optionsJson) {
	ecs::GridOffsetSettings s;
	const auto j = parseOptions(optionsJson);
	s.cols = std::clamp(j.value("cols", s.cols), 1, 256);
	s.rows = std::clamp(j.value("rows", s.rows), 1, 256);
	s.offsetX = j.value("offsetX", s.offsetX);
	s.offsetY = j.value("offsetY", s.offsetY);
	return s;
}

std::string encodeGridOffset(const ecs::GridOffsetSettings& s) {
	return json{{"cols", std::clamp(s.cols, 1, 256)},
				{"rows", std::clamp(s.rows, 1, 256)},
				{"offsetX", s.offsetX},
				{"offsetY", s.offsetY}}
		.dump();
}

ecs::TunnelSettings decodeTunnel(const std::string& optionsJson) {
	ecs::TunnelSettings s;
	const auto j = parseOptions(optionsJson);
	s.centerX = j.value("centerX", s.centerX);
	s.centerY = j.value("centerY", s.centerY);
	s.speed = j.value("speed", s.speed);
	s.spin = j.value("spin", s.spin);
	s.depth = j.value("depth", s.depth);
	s.twist = j.value("twist", s.twist);
	s.hole = j.value("hole", s.hole);
	s.outer = j.value("outer", s.outer);
	s.mode = j.value("mode", s.mode);
	return s;
}

std::string encodeTunnel(const ecs::TunnelSettings& s) {
	return json{{"centerX", s.centerX}, {"centerY", s.centerY}, {"speed", s.speed},
				{"spin", s.spin},		{"depth", s.depth},		{"twist", s.twist},
				{"hole", s.hole},		{"outer", s.outer},		{"mode", s.mode}}
		.dump();
}

ecs::KaleidoscopeSettings decodeKaleidoscope(const std::string& optionsJson) {
	ecs::KaleidoscopeSettings s;
	const auto j = parseOptions(optionsJson);
	s.centerX = j.value("centerX", s.centerX);
	s.centerY = j.value("centerY", s.centerY);
	s.segments = j.value("segments", s.segments);
	s.spin = j.value("spin", s.spin);
	s.zoom = j.value("zoom", s.zoom);
	return s;
}

std::string encodeKaleidoscope(const ecs::KaleidoscopeSettings& s) {
	return json{{"centerX", s.centerX},
				{"centerY", s.centerY},
				{"segments", s.segments},
				{"spin", s.spin},
				{"zoom", s.zoom}}
		.dump();
}

ecs::MeshDrawSettings decodeMesh(const std::string& optionsJson) {
	ecs::MeshDrawSettings s;
	const auto j = parseOptions(optionsJson);
	s.gridX = j.value("gridX", s.gridX);
	s.gridY = j.value("gridY", s.gridY);
	s.drawHorizontal = j.value("drawHorizontal", s.drawHorizontal);
	s.drawVertical = j.value("drawVertical", s.drawVertical);
	s.showCoords = j.value("showCoords", s.showCoords);
	return s;
}

std::string encodeMesh(const ecs::MeshDrawSettings& s) {
	return json{{"gridX", s.gridX},
				{"gridY", s.gridY},
				{"drawHorizontal", s.drawHorizontal},
				{"drawVertical", s.drawVertical},
				{"showCoords", s.showCoords}}
		.dump();
}

ecs::TruncTilingSettings decodeTruncTiling(const std::string& optionsJson) {
	ecs::TruncTilingSettings s;
	const auto j = parseOptions(optionsJson);
	s.base = j.value("base", s.base);
	s.edgePx = j.value("edgePx", s.edgePx);
	s.rotation = j.value("rotation", s.rotation);
	s.drive = j.value("drive", s.drive);
	s.truncMin = j.value("truncMin", s.truncMin);
	s.truncMax = j.value("truncMax", s.truncMax);
	s.rampAngle = j.value("rampAngle", s.rampAngle);
	s.inset = j.value("inset", s.inset);
	s.outline = j.value("outline", s.outline);
	s.outlineWidth = j.value("outlineWidth", s.outlineWidth);
	return s;
}

std::string encodeTruncTiling(const ecs::TruncTilingSettings& s) {
	return json{{"base", s.base},			{"edgePx", s.edgePx},
				{"rotation", s.rotation},	{"drive", s.drive},
				{"truncMin", s.truncMin},	{"truncMax", s.truncMax},
				{"rampAngle", s.rampAngle}, {"inset", s.inset},
				{"outline", s.outline},		{"outlineWidth", s.outlineWidth}}
		.dump();
}

ecs::FourierTraceSettings decodeFourierTrace(const std::string& optionsJson) {
	ecs::FourierTraceSettings s;
	const auto j = parseOptions(optionsJson);
	s.threshold = j.value("threshold", s.threshold);
	s.invert = j.value("invert", s.invert);
	s.detail = j.value("detail", s.detail);
	s.harmonics = j.value("harmonics", s.harmonics);
	s.rolloff = j.value("rolloff", s.rolloff);
	s.phase = j.value("phase", s.phase);
	s.samples = j.value("samples", s.samples);
	s.minPerimeter = j.value("minPerimeter", s.minPerimeter);
	s.maxContours = j.value("maxContours", s.maxContours);
	s.traceHoles = j.value("traceHoles", s.traceHoles);
	s.colorMode = j.value("colorMode", s.colorMode);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	s.showEpicycles = j.value("showEpicycles", s.showEpicycles);
	return s;
}

std::string encodeFourierTrace(const ecs::FourierTraceSettings& s) {
	return json{{"threshold", s.threshold},		{"invert", s.invert},
				{"detail", s.detail},			{"harmonics", s.harmonics},
				{"rolloff", s.rolloff},			{"phase", s.phase},
				{"samples", s.samples},			{"minPerimeter", s.minPerimeter},
				{"maxContours", s.maxContours}, {"traceHoles", s.traceHoles},
				{"colorMode", s.colorMode},		{"strokeR", s.strokeR},
				{"strokeG", s.strokeG},			{"strokeB", s.strokeB},
				{"strokeWidth", s.strokeWidth}, {"showEpicycles", s.showEpicycles}}
		.dump();
}

ecs::ScanModulateSettings decodeScanModulate(const std::string& optionsJson) {
	ecs::ScanModulateSettings s;
	const auto j = parseOptions(optionsJson);
	s.lines = j.value("lines", s.lines);
	s.axis = j.value("axis", s.axis);
	s.density = j.value("density", s.density);
	s.amplitude = j.value("amplitude", s.amplitude);
	s.bipolar = j.value("bipolar", s.bipolar);
	s.gamma = j.value("gamma", s.gamma);
	s.smooth = j.value("smooth", s.smooth);
	s.carrierFreq = j.value("carrierFreq", s.carrierFreq);
	s.carrierAmount = j.value("carrierAmount", s.carrierAmount);
	s.phase = j.value("phase", s.phase);
	s.beadFreq = j.value("beadFreq", s.beadFreq);
	s.beadDuty = j.value("beadDuty", s.beadDuty);
	s.width = j.value("width", s.width);
	s.widthDrive = j.value("widthDrive", s.widthDrive);
	s.floorLevel = j.value("floorLevel", s.floorLevel);
	s.colorMode = j.value("colorMode", s.colorMode);
	s.lineR = j.value("lineR", s.lineR);
	s.lineG = j.value("lineG", s.lineG);
	s.lineB = j.value("lineB", s.lineB);
	s.lowR = j.value("lowR", s.lowR);
	s.lowG = j.value("lowG", s.lowG);
	s.lowB = j.value("lowB", s.lowB);
	s.saturation = j.value("saturation", s.saturation);
	s.gain = j.value("gain", s.gain);
	s.glowRadius = j.value("glowRadius", s.glowRadius);
	s.glowStrength = j.value("glowStrength", s.glowStrength);
	s.blend = j.value("blend", s.blend);
	return s;
}

std::string encodeScanModulate(const ecs::ScanModulateSettings& s) {
	return json{{"lines", s.lines},
				{"axis", s.axis},
				{"density", s.density},
				{"amplitude", s.amplitude},
				{"bipolar", s.bipolar},
				{"gamma", s.gamma},
				{"smooth", s.smooth},
				{"carrierFreq", s.carrierFreq},
				{"carrierAmount", s.carrierAmount},
				{"phase", s.phase},
				{"beadFreq", s.beadFreq},
				{"beadDuty", s.beadDuty},
				{"width", s.width},
				{"widthDrive", s.widthDrive},
				{"floorLevel", s.floorLevel},
				{"colorMode", s.colorMode},
				{"lineR", s.lineR},
				{"lineG", s.lineG},
				{"lineB", s.lineB},
				{"lowR", s.lowR},
				{"lowG", s.lowG},
				{"lowB", s.lowB},
				{"saturation", s.saturation},
				{"gain", s.gain},
				{"glowRadius", s.glowRadius},
				{"glowStrength", s.glowStrength},
				{"blend", s.blend}}
		.dump();
}

ecs::AudioInputSettings decodeAudioInput(const std::string& optionsJson) {
	ecs::AudioInputSettings s;
	const auto j = parseOptions(optionsJson);
	s.mode = j.value("mode", s.mode);
	s.channel = j.value("channel", s.channel);
	s.gain = j.value("gain", s.gain);
	s.thickness = j.value("thickness", s.thickness);
	s.smooth = j.value("smooth", s.smooth);
	s.fill = j.value("fill", s.fill);
	s.mirror = j.value("mirror", s.mirror);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	return s;
}

std::string encodeAudioInput(const ecs::AudioInputSettings& s) {
	return json{{"mode", s.mode},	  {"channel", s.channel},
				{"gain", s.gain},	  {"thickness", s.thickness},
				{"smooth", s.smooth}, {"fill", s.fill},
				{"mirror", s.mirror}, {"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)}}
		.dump();
}

ecs::PointCloudSettings decodePointCloud(const std::string& optionsJson) {
	ecs::PointCloudSettings s;
	const auto j = parseOptions(optionsJson);
	s.algo = j.value("algo", s.algo);
	s.count = j.value("count", s.count);
	s.threshold = j.value("threshold", s.threshold);
	s.gamma = j.value("gamma", s.gamma);
	s.invert = j.value("invert", s.invert);
	s.jitter = j.value("jitter", s.jitter);
	s.seed = j.value("seed", s.seed);
	s.neighbors = j.value("neighbors", s.neighbors);
	s.reach = j.value("reach", s.reach);
	s.steps = j.value("steps", s.steps);
	s.strength = j.value("strength", s.strength);
	s.minPoints = j.value("minPoints", s.minPoints);
	s.probes = j.value("probes", s.probes);
	s.pointSize = j.value("pointSize", s.pointSize);
	s.lineWidth = j.value("lineWidth", s.lineWidth);
	s.colorMode = j.value("colorMode", s.colorMode);
	s.bands = j.value("bands", s.bands);
	s.hueSpeed = j.value("hueSpeed", s.hueSpeed);
	readRgb(j, "stroke", s.strokeR, s.strokeG, s.strokeB);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.keepImage = j.value("keepImage", s.keepImage);
	s.additive = j.value("additive", s.additive);
	s.gain = j.value("gain", s.gain);
	s.showCoords = j.value("showCoords", s.showCoords);
	return s;
}

std::string encodePointCloud(const ecs::PointCloudSettings& s) {
	return json{{"algo", s.algo},
				{"count", s.count},
				{"threshold", s.threshold},
				{"gamma", s.gamma},
				{"invert", s.invert},
				{"jitter", s.jitter},
				{"seed", s.seed},
				{"neighbors", s.neighbors},
				{"reach", s.reach},
				{"steps", s.steps},
				{"strength", s.strength},
				{"minPoints", s.minPoints},
				{"probes", s.probes},
				{"pointSize", s.pointSize},
				{"lineWidth", s.lineWidth},
				{"colorMode", s.colorMode},
				{"bands", s.bands},
				{"hueSpeed", s.hueSpeed},
				{"stroke", rgbArr(s.strokeR, s.strokeG, s.strokeB)},
				{"strokeR", s.strokeR},
				{"strokeG", s.strokeG},
				{"strokeB", s.strokeB},
				{"keepImage", s.keepImage},
				{"additive", s.additive},
				{"gain", s.gain},
				{"showCoords", s.showCoords}}
		.dump();
}

ecs::ContourDrawSettings decodeContour(const std::string& optionsJson) {
	ecs::ContourDrawSettings s;
	const auto j = parseOptions(optionsJson);
	s.threshold = j.value("threshold", s.threshold);
	s.invert = j.value("invert", s.invert);
	s.detail = j.value("detail", s.detail);
	s.simplify = j.value("simplify", s.simplify);
	s.minPerimeter = j.value("minPerimeter", s.minPerimeter);
	s.maxContours = j.value("maxContours", s.maxContours);
	readRgb(j, "stroke", s.strokeR, s.strokeG, s.strokeB);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	return s;
}

std::string encodeContour(const ecs::ContourDrawSettings& s) {
	return json{{"threshold", s.threshold},
				{"invert", s.invert},
				{"detail", s.detail},
				{"simplify", s.simplify},
				{"minPerimeter", s.minPerimeter},
				{"maxContours", s.maxContours},
				{"stroke", rgbArr(s.strokeR, s.strokeG, s.strokeB)},
				{"strokeWidth", s.strokeWidth}}
		.dump();
}

ecs::BezierChromeSettings decodeBezierChrome(const std::string& optionsJson) {
	ecs::BezierChromeSettings s;
	const auto j = parseOptions(optionsJson);
	s.threshold = j.value("threshold", s.threshold);
	s.invert = j.value("invert", s.invert);
	s.detail = j.value("detail", s.detail);
	s.simplify = j.value("simplify", s.simplify);
	s.minPerimeter = j.value("minPerimeter", s.minPerimeter);
	s.maxContours = j.value("maxContours", s.maxContours);
	readRgb(j, "stroke", s.strokeR, s.strokeG, s.strokeB);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	s.showHandles = j.value("showHandles", s.showHandles);
	s.nodePx = j.value("nodePx", s.nodePx);
	return s;
}

std::string encodeBezierChrome(const ecs::BezierChromeSettings& s) {
	return json{{"threshold", s.threshold},
				{"invert", s.invert},
				{"detail", s.detail},
				{"simplify", s.simplify},
				{"minPerimeter", s.minPerimeter},
				{"maxContours", s.maxContours},
				{"stroke", rgbArr(s.strokeR, s.strokeG, s.strokeB)},
				{"strokeR", s.strokeR},
				{"strokeG", s.strokeG},
				{"strokeB", s.strokeB},
				{"strokeWidth", s.strokeWidth},
				{"showHandles", s.showHandles},
				{"nodePx", s.nodePx}}
		.dump();
}

ecs::SpiralDrawSettings decodeSpiral(const std::string& optionsJson) {
	ecs::SpiralDrawSettings s;
	const auto j = parseOptions(optionsJson);
	s.turns = j.value("turns", s.turns);
	s.samples = j.value("samples", s.samples);
	s.amplitude = j.value("amplitude", s.amplitude);
	s.threshold = j.value("threshold", s.threshold);
	s.gamma = j.value("gamma", s.gamma);
	s.invert = j.value("invert", s.invert);
	readRgb(j, "stroke", s.strokeR, s.strokeG, s.strokeB);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	return s;
}

std::string encodeSpiral(const ecs::SpiralDrawSettings& s) {
	return json{{"turns", s.turns},
				{"samples", s.samples},
				{"amplitude", s.amplitude},
				{"threshold", s.threshold},
				{"gamma", s.gamma},
				{"invert", s.invert},
				{"stroke", rgbArr(s.strokeR, s.strokeG, s.strokeB)},
				{"strokeWidth", s.strokeWidth}}
		.dump();
}

ecs::HatchSettings decodeHatch(const std::string& optionsJson) {
	ecs::HatchSettings s;
	const auto j = parseOptions(optionsJson);
	s.spacing = j.value("spacing", s.spacing);
	s.angle = j.value("angle", s.angle);
	s.threshold = j.value("threshold", s.threshold);
	s.minRun = j.value("minRun", s.minRun);
	s.invert = j.value("invert", s.invert);
	readRgb(j, "stroke", s.strokeR, s.strokeG, s.strokeB);
	s.strokeR = j.value("strokeR", s.strokeR);
	s.strokeG = j.value("strokeG", s.strokeG);
	s.strokeB = j.value("strokeB", s.strokeB);
	s.strokeWidth = j.value("strokeWidth", s.strokeWidth);
	return s;
}

std::string encodeHatch(const ecs::HatchSettings& s) {
	return json{{"spacing", s.spacing},		   {"angle", s.angle},
				{"threshold", s.threshold},	   {"minRun", s.minRun},
				{"invert", s.invert},		   {"stroke", rgbArr(s.strokeR, s.strokeG, s.strokeB)},
				{"strokeWidth", s.strokeWidth}}
		.dump();
}

ecs::RingsDrawSettings decodeRings(const std::string& optionsJson) {
	ecs::RingsDrawSettings s;
	const auto j = parseOptions(optionsJson);
	s.ringCount = j.value("ringCount", s.ringCount);
	s.gapRatio = j.value("gapRatio", s.gapRatio);
	return s;
}

std::string encodeRings(const ecs::RingsDrawSettings& s) {
	return json{{"ringCount", s.ringCount}, {"gapRatio", s.gapRatio}}.dump();
}

ecs::LineScanSettings decodeLineScan(const std::string& optionsJson) {
	ecs::LineScanSettings s;
	const auto j = parseOptions(optionsJson);
	s.lineCount = j.value("lineCount", s.lineCount);
	s.vertical = j.value("vertical", s.vertical);
	s.sizeFromBrightness = j.value("sizeFromBrightness", s.sizeFromBrightness);
	return s;
}

std::string encodeLineScan(const ecs::LineScanSettings& s) {
	return json{{"lineCount", s.lineCount},
				{"vertical", s.vertical},
				{"sizeFromBrightness", s.sizeFromBrightness}}
		.dump();
}

ecs::AsciiSettings decodeAscii(const std::string& optionsJson) {
	ecs::AsciiSettings s;
	const auto j = parseOptions(optionsJson);
	s.charsX = j.value("charsX", s.charsX);
	s.charsY = j.value("charsY", s.charsY);
	s.invert = j.value("invert", s.invert);
	s.fontFile = j.value("fontFile", s.fontFile);
	s.fontSize = j.value("fontSize", s.fontSize);
	if (j.contains("cellSize") && !j.contains("charsX")) {
		const int cell = std::max(1, j.value("cellSize", 8));
		s.charsX = std::max(1, 640 / cell);
		s.charsY = std::max(1, 480 / cell);
	}
	return s;
}

std::string encodeAscii(const ecs::AsciiSettings& s) {
	return json{{"charsX", s.charsX},
				{"charsY", s.charsY},
				{"invert", s.invert},
				{"fontFile", s.fontFile},
				{"fontSize", s.fontSize}}
		.dump();
}

ecs::DrawNoiseSettings decodeDrawNoise(const std::string& optionsJson) {
	ecs::DrawNoiseSettings s;
	const auto j = parseOptions(optionsJson);
	s.amount = j.value("amount", j.value("amplitude", s.amount));
	s.scale = j.value("scale", s.scale);
	s.seed = j.value("seed", s.seed);
	return s;
}

std::string encodeDrawNoise(const ecs::DrawNoiseSettings& s) {
	return json{{"amount", s.amount}, {"scale", s.scale}, {"seed", s.seed}}.dump();
}

ecs::PythonSettings decodePython(const std::string& optionsJson) {
	ecs::PythonSettings s;
	const auto j = parseOptions(optionsJson);
	s.script = j.value("script", s.script);
	s.scale = std::clamp(j.value("scale", s.scale), 1, 12);
	return s;
}

std::string encodePython(const ecs::PythonSettings& s) {
	return json{{"script", s.script}, {"scale", std::clamp(s.scale, 1, 12)}}.dump();
}

ecs::DotsGenSettings decodeDots(const std::string& optionsJson) {
	ecs::DotsGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.countX = j.value("countX", s.countX);
	s.countY = j.value("countY", s.countY);
	s.diameter = j.value("diameter", s.diameter);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "dot", s.dotR, s.dotG, s.dotB, s.dotA);
	// Scalar overrides win over the packed arrays - drive slots write these.
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.dotR = j.value("dotR", s.dotR);
	s.dotG = j.value("dotG", s.dotG);
	s.dotB = j.value("dotB", s.dotB);
	s.dotA = j.value("dotA", s.dotA);
	return s;
}

std::string encodeDots(const ecs::DotsGenSettings& s) {
	return json{{"countX", s.countX},
				{"countY", s.countY},
				{"diameter", s.diameter},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"dot", rgbaArr(s.dotR, s.dotG, s.dotB, s.dotA)}}
		.dump();
}

ecs::StripesGenSettings decodeStripes(const std::string& optionsJson) {
	ecs::StripesGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.count = j.value("count", s.count);
	s.horizontal = j.value("horizontal", s.horizontal);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "stripe", s.stripeR, s.stripeG, s.stripeB, s.stripeA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.stripeR = j.value("stripeR", s.stripeR);
	s.stripeG = j.value("stripeG", s.stripeG);
	s.stripeB = j.value("stripeB", s.stripeB);
	s.stripeA = j.value("stripeA", s.stripeA);
	return s;
}

std::string encodeStripes(const ecs::StripesGenSettings& s) {
	return json{{"count", s.count},
				{"horizontal", s.horizontal},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"stripe", rgbaArr(s.stripeR, s.stripeG, s.stripeB, s.stripeA)}}
		.dump();
}

ecs::GradientGenSettings decodeGradient(const std::string& optionsJson) {
	ecs::GradientGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.kind = j.value("kind", s.kind);
	s.horizontal = j.value("horizontal", s.horizontal);
	s.angle = j.value("angle", s.angle);
	s.centerX = j.value("centerX", s.centerX);
	s.centerY = j.value("centerY", s.centerY);
	s.scale = j.value("scale", s.scale);
	s.repeat = j.value("repeat", s.repeat);
	s.phase = j.value("phase", s.phase);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	s.warp = j.value("warp", s.warp);
	s.warpScale = j.value("warpScale", s.warpScale);
	s.gamma = j.value("gamma", s.gamma);
	s.mid = j.value("mid", s.mid);
	s.hueSpin = j.value("hueSpin", s.hueSpin);
	s.mirror = j.value("mirror", s.mirror);
	readRgba(j, "c0", s.r0, s.g0, s.b0, s.a0);
	readRgba(j, "c1", s.r1, s.g1, s.b1, s.a1);
	readRgba(j, "c2", s.r2, s.g2, s.b2, s.a2);
	readRgba(j, "c3", s.r3, s.g3, s.b3, s.a3);
	s.r0 = j.value("r0", s.r0);
	s.g0 = j.value("g0", s.g0);
	s.b0 = j.value("b0", s.b0);
	s.a0 = j.value("a0", s.a0);
	s.r1 = j.value("r1", s.r1);
	s.g1 = j.value("g1", s.g1);
	s.b1 = j.value("b1", s.b1);
	s.a1 = j.value("a1", s.a1);
	s.r2 = j.value("r2", s.r2);
	s.g2 = j.value("g2", s.g2);
	s.b2 = j.value("b2", s.b2);
	s.a2 = j.value("a2", s.a2);
	s.r3 = j.value("r3", s.r3);
	s.g3 = j.value("g3", s.g3);
	s.b3 = j.value("b3", s.b3);
	s.a3 = j.value("a3", s.a3);
	return s;
}

std::string encodeGradient(const ecs::GradientGenSettings& s) {
	return json{{"kind", s.kind},
				{"horizontal", s.horizontal},
				{"angle", s.angle},
				{"centerX", s.centerX},
				{"centerY", s.centerY},
				{"scale", s.scale},
				{"repeat", s.repeat},
				{"phase", s.phase},
				{"timeSpeed", s.timeSpeed},
				{"warp", s.warp},
				{"warpScale", s.warpScale},
				{"gamma", s.gamma},
				{"mid", s.mid},
				{"hueSpin", s.hueSpin},
				{"mirror", s.mirror},
				{"c0", rgbaArr(s.r0, s.g0, s.b0, s.a0)},
				{"c1", rgbaArr(s.r1, s.g1, s.b1, s.a1)},
				{"c2", rgbaArr(s.r2, s.g2, s.b2, s.a2)},
				{"c3", rgbaArr(s.r3, s.g3, s.b3, s.a3)}}
		.dump();
}

ecs::CheckerboardGenSettings decodeCheckerboard(const std::string& optionsJson) {
	ecs::CheckerboardGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.cellsX = j.value("cellsX", s.cellsX);
	s.cellsY = j.value("cellsY", s.cellsY);
	readRgba(j, "a", s.aR, s.aG, s.aB, s.aA);
	readRgba(j, "b", s.bR, s.bG, s.bB, s.bA);
	s.aR = j.value("aR", s.aR);
	s.aG = j.value("aG", s.aG);
	s.aB = j.value("aB", s.aB);
	s.aA = j.value("aA", s.aA);
	s.bR = j.value("bR", s.bR);
	s.bG = j.value("bG", s.bG);
	s.bB = j.value("bB", s.bB);
	s.bA = j.value("bA", s.bA);
	return s;
}

std::string encodeCheckerboard(const ecs::CheckerboardGenSettings& s) {
	return json{{"cellsX", s.cellsX},
				{"cellsY", s.cellsY},
				{"a", rgbaArr(s.aR, s.aG, s.aB, s.aA)},
				{"b", rgbaArr(s.bR, s.bG, s.bB, s.bA)}}
		.dump();
}

ecs::WaveformGenSettings decodeWaveform(const std::string& optionsJson) {
	ecs::WaveformGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.waveX = j.value("waveX", s.waveX);
	s.waveY = j.value("waveY", s.waveY);
	s.freqX = j.value("freqX", s.freqX);
	s.freqY = j.value("freqY", s.freqY);
	s.phaseX = j.value("phaseX", s.phaseX);
	s.phaseY = j.value("phaseY", s.phaseY);
	s.ampX = j.value("ampX", s.ampX);
	s.ampY = j.value("ampY", s.ampY);
	s.combine = j.value("combine", s.combine);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	return s;
}

std::string encodeWaveform(const ecs::WaveformGenSettings& s) {
	return json{{"waveX", s.waveX},
				{"waveY", s.waveY},
				{"freqX", s.freqX},
				{"freqY", s.freqY},
				{"phaseX", s.phaseX},
				{"phaseY", s.phaseY},
				{"ampX", s.ampX},
				{"ampY", s.ampY},
				{"combine", s.combine},
				{"timeSpeed", s.timeSpeed},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)}}
		.dump();
}

ecs::PlasmaGenSettings decodePlasma(const std::string& optionsJson) {
	ecs::PlasmaGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.scale = j.value("scale", s.scale);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	s.contrast = j.value("contrast", s.contrast);
	s.rBias = j.value("rBias", s.rBias);
	s.gBias = j.value("gBias", s.gBias);
	s.bBias = j.value("bBias", s.bBias);
	return s;
}

std::string encodePlasma(const ecs::PlasmaGenSettings& s) {
	return json{{"scale", s.scale}, {"timeSpeed", s.timeSpeed}, {"contrast", s.contrast},
				{"rBias", s.rBias}, {"gBias", s.gBias},			{"bBias", s.bBias}}
		.dump();
}

ecs::HyperdimGenSettings decodeHyperdim(const std::string& optionsJson) {
	ecs::HyperdimGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.creature = std::clamp(j.value("creature", s.creature), 0,
							static_cast<int>(ecs::HyperdimCreature::Count) - 1);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	s.slice = j.value("slice", s.slice);
	s.a = j.value("a", s.a);
	s.b = j.value("b", s.b);
	s.c = j.value("c", s.c);
	s.spin = j.value("spin", s.spin);
	s.tilt = j.value("tilt", s.tilt);
	s.zoom = j.value("zoom", s.zoom);
	s.detail = std::clamp(j.value("detail", s.detail), 8, 40);
	s.audio = j.value("audio", s.audio);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	return s;
}

std::string encodeHyperdim(const ecs::HyperdimGenSettings& s) {
	return json{{"creature", s.creature},
				{"timeSpeed", s.timeSpeed},
				{"slice", s.slice},
				{"a", s.a},
				{"b", s.b},
				{"c", s.c},
				{"spin", s.spin},
				{"tilt", s.tilt},
				{"zoom", s.zoom},
				{"detail", s.detail},
				{"audio", s.audio},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)}}
		.dump();
}

ecs::CellsGenSettings decodeCells(const std::string& optionsJson) {
	ecs::CellsGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.scale = j.value("scale", s.scale);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	s.jitter = j.value("jitter", s.jitter);
	s.edge = j.value("edge", s.edge);
	s.radius = j.value("radius", s.radius);
	s.falloff = j.value("falloff", s.falloff);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	readRgba(j, "edgeCol", s.edgeR, s.edgeG, s.edgeB, s.edgeA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	s.edgeR = j.value("edgeR", s.edgeR);
	s.edgeG = j.value("edgeG", s.edgeG);
	s.edgeB = j.value("edgeB", s.edgeB);
	s.edgeA = j.value("edgeA", s.edgeA);
	return s;
}

std::string encodeCells(const ecs::CellsGenSettings& s) {
	return json{{"scale", s.scale},
				{"timeSpeed", s.timeSpeed},
				{"jitter", s.jitter},
				{"edge", s.edge},
				{"radius", s.radius},
				{"falloff", s.falloff},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)},
				{"edgeCol", rgbaArr(s.edgeR, s.edgeG, s.edgeB, s.edgeA)}}
		.dump();
}

ecs::LissajousGenSettings decodeLissajous(const std::string& optionsJson) {
	ecs::LissajousGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.freqX = j.value("freqX", s.freqX);
	s.freqY = j.value("freqY", s.freqY);
	s.phase = j.value("phase", s.phase);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	s.thickness = j.value("thickness", s.thickness);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	return s;
}

std::string encodeLissajous(const ecs::LissajousGenSettings& s) {
	return json{{"freqX", s.freqX},
				{"freqY", s.freqY},
				{"phase", s.phase},
				{"timeSpeed", s.timeSpeed},
				{"thickness", s.thickness},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)}}
		.dump();
}

namespace {

bool isTextGenAxisKey(const std::string& key) {
	return key.size() == 4 && key != "text" && key != "font";
}

} // namespace

ecs::TextGenSettings decodeTextGen(const std::string& optionsJson) {
	ecs::TextGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.text = j.value("text", s.text);
	s.font = j.value("font", s.font);
	s.fontSize = j.value("fontSize", s.fontSize);
	s.thickness = j.value("thickness", s.thickness);
	s.filled = j.value("filled", s.filled);
	s.handles = j.value("handles", s.handles);
	s.handleSize = j.value("handleSize", s.handleSize);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	if (j.contains("axes") && j["axes"].is_array()) {
		for (const auto& row : j["axes"]) {
			ecs::TextGenAxis ax;
			ax.tag = row.value("tag", std::string{});
			ax.value = row.value("value", 0.f);
			if (isTextGenAxisKey(ax.tag)) {
				s.axes.push_back(std::move(ax));
			}
		}
	}
	for (auto it = j.begin(); it != j.end(); ++it) {
		if (!isTextGenAxisKey(it.key()) || !it.value().is_number()) {
			continue;
		}
		bool have = false;
		for (auto& ax : s.axes) {
			if (ax.tag == it.key()) {
				ax.value = it.value().get<float>();
				have = true;
				break;
			}
		}
		if (!have) {
			s.axes.push_back({it.key(), it.value().get<float>()});
		}
	}
	return s;
}

std::string encodeTextGen(const ecs::TextGenSettings& s) {
	json j{{"text", s.text},
		   {"font", s.font},
		   {"fontSize", s.fontSize},
		   {"thickness", s.thickness},
		   {"filled", s.filled},
		   {"handles", s.handles},
		   {"handleSize", s.handleSize},
		   {"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
		   {"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)}};
	for (const auto& ax : s.axes) {
		if (isTextGenAxisKey(ax.tag)) {
			j[ax.tag] = ax.value;
		}
	}
	return j.dump();
}

ecs::RasterBarsGenSettings decodeRasterBars(const std::string& optionsJson) {
	ecs::RasterBarsGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.count = j.value("count", s.count);
	s.speed = j.value("speed", s.speed);
	s.thickness = j.value("thickness", s.thickness);
	s.horizontal = j.value("horizontal", s.horizontal);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "bar", s.barR, s.barG, s.barB, s.barA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.barR = j.value("barR", s.barR);
	s.barG = j.value("barG", s.barG);
	s.barB = j.value("barB", s.barB);
	s.barA = j.value("barA", s.barA);
	return s;
}

std::string encodeRasterBars(const ecs::RasterBarsGenSettings& s) {
	return json{{"count", s.count},
				{"speed", s.speed},
				{"thickness", s.thickness},
				{"horizontal", s.horizontal},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"bar", rgbaArr(s.barR, s.barG, s.barB, s.barA)}}
		.dump();
}

ecs::ColorOscGenSettings decodeColorOsc(const std::string& optionsJson) {
	ecs::ColorOscGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.rateR = j.value("rateR", s.rateR);
	s.rateG = j.value("rateG", s.rateG);
	s.rateB = j.value("rateB", s.rateB);
	s.phaseR = j.value("phaseR", s.phaseR);
	s.phaseG = j.value("phaseG", s.phaseG);
	s.phaseB = j.value("phaseB", s.phaseB);
	s.amp = j.value("amp", s.amp);
	s.lift = j.value("lift", s.lift);
	return s;
}

std::string encodeColorOsc(const ecs::ColorOscGenSettings& s) {
	return json{{"rateR", s.rateR},	  {"rateG", s.rateG},	{"rateB", s.rateB},
				{"phaseR", s.phaseR}, {"phaseG", s.phaseG}, {"phaseB", s.phaseB},
				{"amp", s.amp},		  {"lift", s.lift}}
		.dump();
}

ecs::DualOscGenSettings decodeDualOsc(const std::string& optionsJson) {
	ecs::DualOscGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.shapeA = j.value("shapeA", s.shapeA);
	s.shapeB = j.value("shapeB", s.shapeB);
	s.freqA = j.value("freqA", s.freqA);
	s.freqB = j.value("freqB", s.freqB);
	s.rotationA = j.value("rotationA", s.rotationA);
	s.rotationB = j.value("rotationB", s.rotationB);
	s.polarA = j.value("polarA", s.polarA);
	s.polarB = j.value("polarB", s.polarB);
	s.scrollA = j.value("scrollA", s.scrollA);
	s.scrollB = j.value("scrollB", s.scrollB);
	s.fractalA = j.value("fractalA", s.fractalA);
	s.fractalB = j.value("fractalB", s.fractalB);
	s.fractalAxisA = j.value("fractalAxisA", s.fractalAxisA);
	s.fractalAxisB = j.value("fractalAxisB", s.fractalAxisB);
	s.modRateA = j.value("modRateA", s.modRateA);
	s.modRateB = j.value("modRateB", s.modRateB);
	s.modScrollA = j.value("modScrollA", s.modScrollA);
	s.modScrollB = j.value("modScrollB", s.modScrollB);
	s.modRotationA = j.value("modRotationA", s.modRotationA);
	s.modRotationB = j.value("modRotationB", s.modRotationB);
	s.modPolarA = j.value("modPolarA", s.modPolarA);
	s.modPolarB = j.value("modPolarB", s.modPolarB);
	s.modFractalAxisA = j.value("modFractalAxisA", s.modFractalAxisA);
	s.modFractalAxisB = j.value("modFractalAxisB", s.modFractalAxisB);
	s.gainA = j.value("gainA", s.gainA);
	s.gainB = j.value("gainB", s.gainB);
	s.keyLoA = j.value("keyLoA", s.keyLoA);
	s.keyHiA = j.value("keyHiA", s.keyHiA);
	s.keyLoB = j.value("keyLoB", s.keyLoB);
	s.keyHiB = j.value("keyHiB", s.keyHiB);
	s.cropXA = j.value("cropXA", s.cropXA);
	s.cropYA = j.value("cropYA", s.cropYA);
	s.cropXB = j.value("cropXB", s.cropXB);
	s.cropYB = j.value("cropYB", s.cropYB);
	s.stretchXA = j.value("stretchXA", s.stretchXA);
	s.stretchYA = j.value("stretchYA", s.stretchYA);
	s.stretchXB = j.value("stretchXB", s.stretchXB);
	s.stretchYB = j.value("stretchYB", s.stretchYB);
	s.sidesA = j.value("sidesA", s.sidesA);
	s.sidesB = j.value("sidesB", s.sidesB);
	s.shapeC = j.value("shapeC", s.shapeC);
	s.shapeD = j.value("shapeD", s.shapeD);
	s.freqC = j.value("freqC", s.freqC);
	s.freqD = j.value("freqD", s.freqD);
	s.rotationC = j.value("rotationC", s.rotationC);
	s.rotationD = j.value("rotationD", s.rotationD);
	s.polarC = j.value("polarC", s.polarC);
	s.polarD = j.value("polarD", s.polarD);
	s.scrollC = j.value("scrollC", s.scrollC);
	s.scrollD = j.value("scrollD", s.scrollD);
	s.fractalC = j.value("fractalC", s.fractalC);
	s.fractalD = j.value("fractalD", s.fractalD);
	s.fractalAxisC = j.value("fractalAxisC", s.fractalAxisC);
	s.fractalAxisD = j.value("fractalAxisD", s.fractalAxisD);
	s.modRateC = j.value("modRateC", s.modRateC);
	s.modRateD = j.value("modRateD", s.modRateD);
	s.modScrollC = j.value("modScrollC", s.modScrollC);
	s.modScrollD = j.value("modScrollD", s.modScrollD);
	s.modRotationC = j.value("modRotationC", s.modRotationC);
	s.modRotationD = j.value("modRotationD", s.modRotationD);
	s.modPolarC = j.value("modPolarC", s.modPolarC);
	s.modPolarD = j.value("modPolarD", s.modPolarD);
	s.modFractalAxisC = j.value("modFractalAxisC", s.modFractalAxisC);
	s.modFractalAxisD = j.value("modFractalAxisD", s.modFractalAxisD);
	s.gainC = j.value("gainC", s.gainC);
	s.gainD = j.value("gainD", s.gainD);
	s.keyLoC = j.value("keyLoC", s.keyLoC);
	s.keyHiC = j.value("keyHiC", s.keyHiC);
	s.keyLoD = j.value("keyLoD", s.keyLoD);
	s.keyHiD = j.value("keyHiD", s.keyHiD);
	s.cropXC = j.value("cropXC", s.cropXC);
	s.cropYC = j.value("cropYC", s.cropYC);
	s.cropXD = j.value("cropXD", s.cropXD);
	s.cropYD = j.value("cropYD", s.cropYD);
	s.stretchXC = j.value("stretchXC", s.stretchXC);
	s.stretchYC = j.value("stretchYC", s.stretchYC);
	s.stretchXD = j.value("stretchXD", s.stretchXD);
	s.stretchYD = j.value("stretchYD", s.stretchYD);
	s.sidesC = j.value("sidesC", s.sidesC);
	s.sidesD = j.value("sidesD", s.sidesD);
	s.enabledA = j.value("enabledA", s.enabledA);
	s.enabledB = j.value("enabledB", s.enabledB);
	s.enabledC = j.value("enabledC", s.enabledC);
	s.rgb = j.value("rgb", s.rgb);
	s.combine = j.value("combine", s.combine);
	s.mix = j.value("mix", s.mix);
	s.mixC = j.value("mixC", s.mixC);
	s.mixD = j.value("mixD", s.mixD);
	s.timeSpeed = j.value("timeSpeed", s.timeSpeed);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	readRgba(j, "fg", s.fgR, s.fgG, s.fgB, s.fgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.fgR = j.value("fgR", s.fgR);
	s.fgG = j.value("fgG", s.fgG);
	s.fgB = j.value("fgB", s.fgB);
	s.fgA = j.value("fgA", s.fgA);
	return s;
}

std::string encodeDualOsc(const ecs::DualOscGenSettings& s) {
	return json{{"shapeA", s.shapeA},
				{"shapeB", s.shapeB},
				{"freqA", s.freqA},
				{"freqB", s.freqB},
				{"rotationA", s.rotationA},
				{"rotationB", s.rotationB},
				{"polarA", s.polarA},
				{"polarB", s.polarB},
				{"scrollA", s.scrollA},
				{"scrollB", s.scrollB},
				{"fractalA", s.fractalA},
				{"fractalB", s.fractalB},
				{"fractalAxisA", s.fractalAxisA},
				{"fractalAxisB", s.fractalAxisB},
				{"modRateA", s.modRateA},
				{"modRateB", s.modRateB},
				{"modScrollA", s.modScrollA},
				{"modScrollB", s.modScrollB},
				{"modRotationA", s.modRotationA},
				{"modRotationB", s.modRotationB},
				{"modPolarA", s.modPolarA},
				{"modPolarB", s.modPolarB},
				{"modFractalAxisA", s.modFractalAxisA},
				{"modFractalAxisB", s.modFractalAxisB},
				{"gainA", s.gainA},
				{"gainB", s.gainB},
				{"keyLoA", s.keyLoA},
				{"keyHiA", s.keyHiA},
				{"keyLoB", s.keyLoB},
				{"keyHiB", s.keyHiB},
				{"cropXA", s.cropXA},
				{"cropYA", s.cropYA},
				{"cropXB", s.cropXB},
				{"cropYB", s.cropYB},
				{"stretchXA", s.stretchXA},
				{"stretchYA", s.stretchYA},
				{"stretchXB", s.stretchXB},
				{"stretchYB", s.stretchYB},
				{"sidesA", s.sidesA},
				{"sidesB", s.sidesB},
				{"shapeC", s.shapeC},
				{"shapeD", s.shapeD},
				{"freqC", s.freqC},
				{"freqD", s.freqD},
				{"rotationC", s.rotationC},
				{"rotationD", s.rotationD},
				{"polarC", s.polarC},
				{"polarD", s.polarD},
				{"scrollC", s.scrollC},
				{"scrollD", s.scrollD},
				{"fractalC", s.fractalC},
				{"fractalD", s.fractalD},
				{"fractalAxisC", s.fractalAxisC},
				{"fractalAxisD", s.fractalAxisD},
				{"modRateC", s.modRateC},
				{"modRateD", s.modRateD},
				{"modScrollC", s.modScrollC},
				{"modScrollD", s.modScrollD},
				{"modRotationC", s.modRotationC},
				{"modRotationD", s.modRotationD},
				{"modPolarC", s.modPolarC},
				{"modPolarD", s.modPolarD},
				{"modFractalAxisC", s.modFractalAxisC},
				{"modFractalAxisD", s.modFractalAxisD},
				{"gainC", s.gainC},
				{"gainD", s.gainD},
				{"keyLoC", s.keyLoC},
				{"keyHiC", s.keyHiC},
				{"keyLoD", s.keyLoD},
				{"keyHiD", s.keyHiD},
				{"cropXC", s.cropXC},
				{"cropYC", s.cropYC},
				{"cropXD", s.cropXD},
				{"cropYD", s.cropYD},
				{"stretchXC", s.stretchXC},
				{"stretchYC", s.stretchYC},
				{"stretchXD", s.stretchXD},
				{"stretchYD", s.stretchYD},
				{"sidesC", s.sidesC},
				{"sidesD", s.sidesD},
				{"enabledA", s.enabledA},
				{"enabledB", s.enabledB},
				{"enabledC", s.enabledC},
				{"rgb", s.rgb},
				{"combine", s.combine},
				{"mix", s.mix},
				{"mixC", s.mixC},
				{"mixD", s.mixD},
				{"timeSpeed", s.timeSpeed},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"fg", rgbaArr(s.fgR, s.fgG, s.fgB, s.fgA)}}
		.dump();
}

ecs::FeedbackSettings decodeFeedback(const std::string& optionsJson) {
	ecs::FeedbackSettings s;
	const auto j = parseOptions(optionsJson);
	s.mode = j.value("mode", s.mode);
	s.gain = j.value("gain", s.gain);
	s.zoom = j.value("zoom", s.zoom);
	s.rotation = j.value("rotation", s.rotation);
	s.spin = j.value("spin", s.spin);
	s.offsetX = j.value("offsetX", s.offsetX);
	s.offsetY = j.value("offsetY", s.offsetY);
	s.hue = j.value("hue", s.hue);
	return s;
}

std::string encodeFeedback(const ecs::FeedbackSettings& s) {
	return json{{"mode", s.mode},		  {"gain", s.gain}, {"zoom", s.zoom},
				{"rotation", s.rotation}, {"spin", s.spin}, {"offsetX", s.offsetX},
				{"offsetY", s.offsetY},	  {"hue", s.hue}}
		.dump();
}

ecs::OklabSettings decodeOklab(const std::string& optionsJson) {
	ecs::OklabSettings s;
	const auto j = parseOptions(optionsJson);
	readRgb(j, "c0", s.r0, s.g0, s.b0);
	readRgb(j, "c1", s.r1, s.g1, s.b1);
	readRgb(j, "c2", s.r2, s.g2, s.b2);
	readRgb(j, "c3", s.r3, s.g3, s.b3);
	s.r0 = j.value("r0", s.r0);
	s.g0 = j.value("g0", s.g0);
	s.b0 = j.value("b0", s.b0);
	s.r1 = j.value("r1", s.r1);
	s.g1 = j.value("g1", s.g1);
	s.b1 = j.value("b1", s.b1);
	s.r2 = j.value("r2", s.r2);
	s.g2 = j.value("g2", s.g2);
	s.b2 = j.value("b2", s.b2);
	s.r3 = j.value("r3", s.r3);
	s.g3 = j.value("g3", s.g3);
	s.b3 = j.value("b3", s.b3);
	s.amount = j.value("amount", s.amount);
	s.hue = j.value("hue", s.hue);
	return s;
}

std::string encodeOklab(const ecs::OklabSettings& s) {
	return json{{"c0", rgbArr(s.r0, s.g0, s.b0)},
				{"c1", rgbArr(s.r1, s.g1, s.b1)},
				{"c2", rgbArr(s.r2, s.g2, s.b2)},
				{"c3", rgbArr(s.r3, s.g3, s.b3)},
				{"amount", s.amount},
				{"hue", s.hue}}
		.dump();
}

ecs::LumaBandsSettings decodeLumaBands(const std::string& optionsJson) {
	ecs::LumaBandsSettings s;
	const auto j = parseOptions(optionsJson);
	readRgb(j, "dark", s.darkR, s.darkG, s.darkB);
	readRgb(j, "mid", s.midR, s.midG, s.midB);
	readRgb(j, "light", s.lightR, s.lightG, s.lightB);
	s.darkR = j.value("darkR", s.darkR);
	s.darkG = j.value("darkG", s.darkG);
	s.darkB = j.value("darkB", s.darkB);
	s.midR = j.value("midR", s.midR);
	s.midG = j.value("midG", s.midG);
	s.midB = j.value("midB", s.midB);
	s.lightR = j.value("lightR", s.lightR);
	s.lightG = j.value("lightG", s.lightG);
	s.lightB = j.value("lightB", s.lightB);
	s.splitLo = j.value("splitLo", s.splitLo);
	s.splitHi = j.value("splitHi", s.splitHi);
	s.softness = j.value("softness", s.softness);
	s.shade = j.value("shade", s.shade);
	s.amount = j.value("amount", s.amount);
	return s;
}

std::string encodeLumaBands(const ecs::LumaBandsSettings& s) {
	return json{{"dark", rgbArr(s.darkR, s.darkG, s.darkB)},
				{"mid", rgbArr(s.midR, s.midG, s.midB)},
				{"light", rgbArr(s.lightR, s.lightG, s.lightB)},
				{"splitLo", s.splitLo},
				{"splitHi", s.splitHi},
				{"softness", s.softness},
				{"shade", s.shade},
				{"amount", s.amount}}
		.dump();
}

ecs::LumaKeySettings decodeLumaKey(const std::string& optionsJson) {
	ecs::LumaKeySettings s;
	const auto j = parseOptions(optionsJson);
	s.lo = j.value("lo", s.lo);
	s.hi = j.value("hi", s.hi);
	s.softness = j.value("softness", s.softness);
	s.invert = j.value("invert", s.invert);
	s.blackOut = j.value("blackOut", s.blackOut);
	return s;
}

std::string encodeLumaKey(const ecs::LumaKeySettings& s) {
	return json{{"lo", s.lo},
				{"hi", s.hi},
				{"softness", s.softness},
				{"invert", s.invert},
				{"blackOut", s.blackOut}}
		.dump();
}

ecs::ColorKeySettings decodeColorKey(const std::string& optionsJson) {
	ecs::ColorKeySettings s;
	const auto j = parseOptions(optionsJson);
	readRgba(j, "key", s.keyR, s.keyG, s.keyB, s.keyA);
	s.keyR = j.value("keyR", s.keyR);
	s.keyG = j.value("keyG", s.keyG);
	s.keyB = j.value("keyB", s.keyB);
	s.keyA = j.value("keyA", s.keyA);
	s.tolerance = j.value("tolerance", s.tolerance);
	s.softness = j.value("softness", s.softness);
	s.mode = j.value("mode", s.mode);
	readRgba(j, "replace", s.repR, s.repG, s.repB, s.repA);
	s.repR = j.value("repR", s.repR);
	s.repG = j.value("repG", s.repG);
	s.repB = j.value("repB", s.repB);
	s.repA = j.value("repA", s.repA);
	s.invert = j.value("invert", s.invert);
	return s;
}

std::string encodeColorKey(const ecs::ColorKeySettings& s) {
	return json{{"key", rgbaArr(s.keyR, s.keyG, s.keyB, s.keyA)},
				{"tolerance", s.tolerance},
				{"softness", s.softness},
				{"mode", s.mode},
				{"replace", rgbaArr(s.repR, s.repG, s.repB, s.repA)},
				{"invert", s.invert}}
		.dump();
}

ecs::CropSettings decodeCrop(const std::string& optionsJson) {
	ecs::CropSettings s;
	const auto j = parseOptions(optionsJson);
	s.left = j.value("left", s.left);
	s.right = j.value("right", s.right);
	s.top = j.value("top", s.top);
	s.bottom = j.value("bottom", s.bottom);
	s.zoom = j.value("zoom", s.zoom);
	return s;
}

std::string encodeCrop(const ecs::CropSettings& s) {
	return json{{"left", s.left},
				{"right", s.right},
				{"top", s.top},
				{"bottom", s.bottom},
				{"zoom", s.zoom}}
		.dump();
}

ecs::CodexBlockSettings decodeCodexBlock(const std::string& optionsJson) {
	ecs::CodexBlockSettings s;
	const auto j = parseOptions(optionsJson);
	s.cell = j.value("cell", s.cell);
	return s;
}

std::string encodeCodexBlock(const ecs::CodexBlockSettings& s) {
	return json{{"cell", s.cell}}.dump();
}

ecs::CodexLineSettings decodeCodexLine(const std::string& optionsJson) {
	ecs::CodexLineSettings s;
	const auto j = parseOptions(optionsJson);
	s.span = j.value("span", s.span);
	s.vertical = j.value("vertical", s.vertical);
	return s;
}

std::string encodeCodexLine(const ecs::CodexLineSettings& s) {
	return json{{"span", s.span}, {"vertical", s.vertical}}.dump();
}

ecs::CodexResizeSettings decodeCodexResize(const std::string& optionsJson) {
	ecs::CodexResizeSettings s;
	const auto j = parseOptions(optionsJson);
	s.mode = j.value("mode", s.mode);
	s.scale = j.value("scale", s.scale);
	return s;
}

std::string encodeCodexResize(const ecs::CodexResizeSettings& s) {
	return json{{"mode", s.mode}, {"scale", s.scale}}.dump();
}

ecs::CodexBitsSettings decodeCodexBits(const std::string& optionsJson) {
	ecs::CodexBitsSettings s;
	const auto j = parseOptions(optionsJson);
	s.bits = j.value("bits", s.bits);
	s.shift = j.value("shift", s.shift);
	return s;
}

std::string encodeCodexBits(const ecs::CodexBitsSettings& s) {
	return json{{"bits", s.bits}, {"shift", s.shift}}.dump();
}

ecs::CodexPaletteSettings decodeCodexPalette(const std::string& optionsJson) {
	ecs::CodexPaletteSettings s;
	const auto j = parseOptions(optionsJson);
	s.colors = j.value("colors", s.colors);
	return s;
}

std::string encodeCodexPalette(const ecs::CodexPaletteSettings& s) {
	return json{{"colors", s.colors}}.dump();
}

ecs::CodexChromaSettings decodeCodexChroma(const std::string& optionsJson) {
	ecs::CodexChromaSettings s;
	const auto j = parseOptions(optionsJson);
	s.cell = j.value("cell", s.cell);
	return s;
}

std::string encodeCodexChroma(const ecs::CodexChromaSettings& s) {
	return json{{"cell", s.cell}}.dump();
}

ecs::CodexRunSettings decodeCodexRun(const std::string& optionsJson) {
	ecs::CodexRunSettings s;
	const auto j = parseOptions(optionsJson);
	s.slack = j.value("slack", s.slack);
	s.vertical = j.value("vertical", s.vertical);
	return s;
}

std::string encodeCodexRun(const ecs::CodexRunSettings& s) {
	return json{{"slack", s.slack}, {"vertical", s.vertical}}.dump();
}

ecs::CodexPairSettings decodeCodexPair(const std::string& optionsJson) {
	ecs::CodexPairSettings s;
	const auto j = parseOptions(optionsJson);
	s.bands = j.value("bands", s.bands);
	s.vertical = j.value("vertical", s.vertical);
	return s;
}

std::string encodeCodexPair(const ecs::CodexPairSettings& s) {
	return json{{"bands", s.bands}, {"vertical", s.vertical}}.dump();
}

ecs::CodexGifSettings decodeCodexGif(const std::string& optionsJson) {
	ecs::CodexGifSettings s;
	const auto j = parseOptions(optionsJson);
	s.cell = j.value("cell", s.cell);
	s.colors = j.value("colors", s.colors);
	s.dither = j.value("dither", s.dither);
	return s;
}

std::string encodeCodexGif(const ecs::CodexGifSettings& s) {
	return json{{"cell", s.cell}, {"colors", s.colors}, {"dither", s.dither}}.dump();
}

ecs::CodexEdgeSettings decodeCodexEdge(const std::string& optionsJson) {
	ecs::CodexEdgeSettings s;
	const auto j = parseOptions(optionsJson);
	s.bands = j.value("bands", s.bands);
	s.edge = j.value("edge", s.edge);
	s.keep = j.value("keep", s.keep);
	return s;
}

std::string encodeCodexEdge(const ecs::CodexEdgeSettings& s) {
	return json{{"bands", s.bands}, {"edge", s.edge}, {"keep", s.keep}}.dump();
}

ecs::CodexHalftoneSettings decodeCodexHalftone(const std::string& optionsJson) {
	ecs::CodexHalftoneSettings s;
	const auto j = parseOptions(optionsJson);
	s.cell = j.value("cell", s.cell);
	s.grey = j.value("grey", s.grey);
	return s;
}

std::string encodeCodexHalftone(const ecs::CodexHalftoneSettings& s) {
	return json{{"cell", s.cell}, {"grey", s.grey}}.dump();
}

ecs::CodexAudioSettings decodeCodexAudio(const std::string& optionsJson) {
	ecs::CodexAudioSettings s;
	const auto j = parseOptions(optionsJson);
	s.source = j.value("source", s.source);
	s.amount = j.value("amount", s.amount);
	s.bands = j.value("bands", s.bands);
	return s;
}

std::string encodeCodexAudio(const ecs::CodexAudioSettings& s) {
	return json{{"source", s.source}, {"amount", s.amount}, {"bands", s.bands}}.dump();
}

ecs::AspectSettings decodeAspect(const std::string& optionsJson) {
	ecs::AspectSettings s;
	const auto j = parseOptions(optionsJson);
	s.stretchX = j.value("stretchX", s.stretchX);
	s.stretchY = j.value("stretchY", s.stretchY);
	return s;
}

std::string encodeAspect(const ecs::AspectSettings& s) {
	return json{{"stretchX", s.stretchX}, {"stretchY", s.stretchY}}.dump();
}

ecs::Height3dSettings decodeHeight3d(const std::string& optionsJson) {
	ecs::Height3dSettings s;
	const auto j = parseOptions(optionsJson);
	s.mode = j.value("mode", s.mode);
	s.source = j.value("source", s.source);
	s.cameraDevice = j.value("cameraDevice", s.cameraDevice);
	s.cameraName = j.value("cameraName", s.cameraName);
	s.channel = j.value("channel", s.channel);
	s.height = j.value("height", s.height);
	s.base = j.value("base", s.base);
	s.gamma = j.value("gamma", s.gamma);
	s.invert = j.value("invert", s.invert);
	s.doubleSided = j.value("doubleSided", s.doubleSided);
	s.cells = j.value("cells", s.cells);
	s.thickness = j.value("thickness", s.thickness);
	s.smooth = j.value("smooth", s.smooth);
	s.rotX = j.value("rotX", s.rotX);
	s.rotY = j.value("rotY", s.rotY);
	s.rotZ = j.value("rotZ", s.rotZ);
	s.spinSpeed = j.value("spinSpeed", s.spinSpeed);
	s.camDist = j.value("camDist", s.camDist);
	s.fovDeg = j.value("fovDeg", s.fovDeg);
	s.size = j.value("size", s.size);
	s.shade = j.value("shade", s.shade);
	readRgb(j, "light", s.lightX, s.lightY, s.lightZ);
	s.lightX = j.value("lightX", s.lightX);
	s.lightY = j.value("lightY", s.lightY);
	s.lightZ = j.value("lightZ", s.lightZ);
	s.lightSpin = j.value("lightSpin", s.lightSpin);
	s.ambient = j.value("ambient", s.ambient);
	s.specPower = j.value("specPower", s.specPower);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.levels = j.value("levels", s.levels);
	s.marchSteps = j.value("marchSteps", s.marchSteps);
	s.overstep = j.value("overstep", s.overstep);
	return s;
}

std::string encodeHeight3d(const ecs::Height3dSettings& s) {
	return json{{"mode", s.mode},
				{"source", s.source},
				{"cameraDevice", s.cameraDevice},
				{"cameraName", s.cameraName},
				{"channel", s.channel},
				{"height", s.height},
				{"base", s.base},
				{"gamma", s.gamma},
				{"invert", s.invert},
				{"doubleSided", s.doubleSided},
				{"cells", s.cells},
				{"thickness", s.thickness},
				{"smooth", s.smooth},
				{"rotX", s.rotX},
				{"rotY", s.rotY},
				{"rotZ", s.rotZ},
				{"spinSpeed", s.spinSpeed},
				{"camDist", s.camDist},
				{"fovDeg", s.fovDeg},
				{"size", s.size},
				{"shade", s.shade},
				{"light", rgbArr(s.lightX, s.lightY, s.lightZ)},
				{"lightSpin", s.lightSpin},
				{"ambient", s.ambient},
				{"specPower", s.specPower},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"levels", s.levels},
				{"marchSteps", s.marchSteps},
				{"overstep", s.overstep}}
		.dump();
}

ecs::WebcamGenSettings decodeWebcamGen(const std::string& optionsJson) {
	ecs::WebcamGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.device = j.value("device", s.device);
	s.deviceName = j.value("deviceName", s.deviceName);
	s.width = j.value("width", s.width);
	s.height = j.value("height", s.height);
	s.fit = j.value("fit", s.fit);
	if (s.fit < 0 || s.fit > static_cast<int>(ecs::FrameFit::Stretch)) {
		s.fit = static_cast<int>(ecs::FrameFit::Stretch);
	}
	return s;
}

std::string encodeWebcamGen(const ecs::WebcamGenSettings& s) {
	return json{{"device", s.device},
				{"deviceName", s.deviceName},
				{"width", s.width},
				{"height", s.height},
				{"fit", s.fit}}
		.dump();
}

ecs::VideoGenSettings decodeVideoGen(const std::string& optionsJson) {
	ecs::VideoGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.mediaPath = j.value("mediaPath", s.mediaPath);
	s.inSec = j.value("inSec", s.inSec);
	s.outSec = j.value("outSec", s.outSec);
	s.loop = j.value("loop", s.loop);
	s.rate = j.value("rate", s.rate);
	s.playing = j.value("playing", s.playing);
	s.time = j.value("time", s.time);
	s.fit = j.value("fit", s.fit);
	if (s.fit < 0 || s.fit > static_cast<int>(ecs::FrameFit::Stretch)) {
		s.fit = static_cast<int>(ecs::FrameFit::Stretch);
	}
	s.marks.clear();
	if (j.contains("marks") && j["marks"].is_array()) {
		for (const auto& m : j["marks"]) {
			if (!m.is_object()) {
				continue;
			}
			ecs::VideoMark mark;
			mark.name = m.value("name", std::string());
			mark.time = m.value("time", 0.f);
			s.marks.push_back(std::move(mark));
		}
	}
	return s;
}

std::string encodeVideoGen(const ecs::VideoGenSettings& s) {
	json marks = json::array();
	for (const auto& m : s.marks) {
		marks.push_back(json{{"name", m.name}, {"time", m.time}});
	}
	return json{{"mediaPath", s.mediaPath}, {"inSec", s.inSec}, {"outSec", s.outSec},
				{"loop", s.loop},			{"rate", s.rate},	{"playing", s.playing},
				{"time", s.time},			{"fit", s.fit},		{"marks", std::move(marks)}}
		.dump();
}

/** @brief Clamp a normalized crop rect into 0..1 with at least a sliver of area. */
static void sanitizeCropRect(float& x, float& y, float& w, float& h) {
	x = std::clamp(x, 0.f, 0.999f);
	y = std::clamp(y, 0.f, 0.999f);
	w = std::clamp(w, 0.001f, 1.f - x);
	h = std::clamp(h, 0.001f, 1.f - y);
}

ecs::ImageGenSettings decodeImageGen(const std::string& optionsJson) {
	ecs::ImageGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.mediaPath = j.value("mediaPath", s.mediaPath);
	s.fit = j.value("fit", s.fit);
	if (s.fit < 0 || s.fit > static_cast<int>(ecs::FrameFit::Stretch)) {
		s.fit = static_cast<int>(ecs::FrameFit::Stretch);
	}
	s.asset = j.value("asset", s.asset);
	s.cropX = j.value("cropX", s.cropX);
	s.cropY = j.value("cropY", s.cropY);
	s.cropW = j.value("cropW", s.cropW);
	s.cropH = j.value("cropH", s.cropH);
	sanitizeCropRect(s.cropX, s.cropY, s.cropW, s.cropH);
	return s;
}

std::string encodeImageGen(const ecs::ImageGenSettings& s) {
	return json{{"mediaPath", s.mediaPath}, {"fit", s.fit},		{"asset", s.asset},
				{"cropX", s.cropX},			{"cropY", s.cropY}, {"cropW", s.cropW},
				{"cropH", s.cropH}}
		.dump();
}

ecs::SequenceGenSettings decodeSequenceGen(const std::string& optionsJson) {
	ecs::SequenceGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.mediaPath = j.value("mediaPath", s.mediaPath);
	s.fps = j.value("fps", s.fps);
	s.frame = j.value("frame", s.frame);
	s.loop = j.value("loop", s.loop);
	s.fit = j.value("fit", s.fit);
	if (s.fit < 0 || s.fit > static_cast<int>(ecs::FrameFit::Stretch)) {
		s.fit = static_cast<int>(ecs::FrameFit::Stretch);
	}
	s.asset = j.value("asset", s.asset);
	s.cropX = j.value("cropX", s.cropX);
	s.cropY = j.value("cropY", s.cropY);
	s.cropW = j.value("cropW", s.cropW);
	s.cropH = j.value("cropH", s.cropH);
	sanitizeCropRect(s.cropX, s.cropY, s.cropW, s.cropH);
	return s;
}

std::string encodeSequenceGen(const ecs::SequenceGenSettings& s) {
	return json{{"mediaPath", s.mediaPath}, {"fps", s.fps},		{"frame", s.frame},
				{"loop", s.loop},			{"fit", s.fit},		{"asset", s.asset},
				{"cropX", s.cropX},			{"cropY", s.cropY}, {"cropW", s.cropW},
				{"cropH", s.cropH}}
		.dump();
}

ecs::CastGenSettings decodeCastGen(const std::string& optionsJson) {
	ecs::CastGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.label = j.value("label", s.label);
	s.fit = j.value("fit", s.fit);
	if (s.fit < 0 || s.fit > static_cast<int>(ecs::FrameFit::Stretch)) {
		s.fit = static_cast<int>(ecs::FrameFit::Stretch);
	}
	return s;
}

std::string encodeCastGen(const ecs::CastGenSettings& s) {
	return json{{"label", s.label}, {"fit", s.fit}}.dump();
}

ecs::Shape3dGenSettings decodeShape3d(const std::string& optionsJson) {
	ecs::Shape3dGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.shape = j.value("shape", s.shape);
	s.stripStyle = j.value("stripStyle", s.stripStyle);
	s.rotX = j.value("rotX", s.rotX);
	s.rotY = j.value("rotY", s.rotY);
	s.rotZ = j.value("rotZ", s.rotZ);
	s.spinSpeed = j.value("spinSpeed", s.spinSpeed);
	s.camDist = j.value("camDist", s.camDist);
	s.fovDeg = j.value("fovDeg", s.fovDeg);
	s.size = j.value("size", s.size);
	s.radius = j.value("radius", s.radius);
	s.thickness = j.value("thickness", s.thickness);
	s.twist = j.value("twist", s.twist);
	s.turns = j.value("turns", s.turns);
	s.segments = j.value("segments", s.segments);
	s.dimension = j.value("dimension", s.dimension);
	readRgb(j, "albedo", s.albedoR, s.albedoG, s.albedoB);
	readRgb(j, "albedo2", s.albedo2R, s.albedo2G, s.albedo2B);
	readRgb(j, "light", s.lightX, s.lightY, s.lightZ);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.albedoR = j.value("albedoR", s.albedoR);
	s.albedoG = j.value("albedoG", s.albedoG);
	s.albedoB = j.value("albedoB", s.albedoB);
	s.albedo2R = j.value("albedo2R", s.albedo2R);
	s.albedo2G = j.value("albedo2G", s.albedo2G);
	s.albedo2B = j.value("albedo2B", s.albedo2B);
	s.lightX = j.value("lightX", s.lightX);
	s.lightY = j.value("lightY", s.lightY);
	s.lightZ = j.value("lightZ", s.lightZ);
	s.lightSpin = j.value("lightSpin", s.lightSpin);
	s.ambient = j.value("ambient", s.ambient);
	s.specPower = j.value("specPower", s.specPower);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	s.marchSteps = j.value("marchSteps", s.marchSteps);
	s.overstep = j.value("overstep", s.overstep);
	s.warpCorrect = j.value("warpCorrect", s.warpCorrect);
	s.shade = j.value("shade", s.shade);
	s.lineWidth = j.value("lineWidth", s.lineWidth);
	s.toonBands = j.value("toonBands", s.toonBands);
	s.wireUv = j.value("wireUv", s.wireUv);
	s.texMode = j.value("texMode", s.texMode);
	s.texScaleU = j.value("texScaleU", s.texScaleU);
	s.texScaleV = j.value("texScaleV", s.texScaleV);
	s.texScrollU = j.value("texScrollU", s.texScrollU);
	s.texScrollV = j.value("texScrollV", s.texScrollV);
	s.texMix = j.value("texMix", s.texMix);
	return s;
}

std::string encodeShape3d(const ecs::Shape3dGenSettings& s) {
	return json{{"shape", s.shape},
				{"stripStyle", s.stripStyle},
				{"rotX", s.rotX},
				{"rotY", s.rotY},
				{"rotZ", s.rotZ},
				{"spinSpeed", s.spinSpeed},
				{"camDist", s.camDist},
				{"fovDeg", s.fovDeg},
				{"size", s.size},
				{"radius", s.radius},
				{"thickness", s.thickness},
				{"twist", s.twist},
				{"turns", s.turns},
				{"segments", s.segments},
				{"dimension", s.dimension},
				{"albedo", rgbArr(s.albedoR, s.albedoG, s.albedoB)},
				{"albedo2", rgbArr(s.albedo2R, s.albedo2G, s.albedo2B)},
				{"light", rgbArr(s.lightX, s.lightY, s.lightZ)},
				{"lightSpin", s.lightSpin},
				{"ambient", s.ambient},
				{"specPower", s.specPower},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)},
				{"marchSteps", s.marchSteps},
				{"overstep", s.overstep},
				{"warpCorrect", s.warpCorrect},
				{"shade", s.shade},
				{"lineWidth", s.lineWidth},
				{"toonBands", s.toonBands},
				{"wireUv", s.wireUv},
				{"texMode", s.texMode},
				{"texScaleU", s.texScaleU},
				{"texScaleV", s.texScaleV},
				{"texScrollU", s.texScrollU},
				{"texScrollV", s.texScrollV},
				{"texMix", s.texMix}}
		.dump();
}

ecs::ObjGenSettings decodeObjGen(const std::string& optionsJson) {
	ecs::ObjGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.meshPath = j.value("meshPath", s.meshPath);
	s.rotX = j.value("rotX", s.rotX);
	s.rotY = j.value("rotY", s.rotY);
	s.rotZ = j.value("rotZ", s.rotZ);
	s.spinSpeed = j.value("spinSpeed", s.spinSpeed);
	s.size = j.value("size", s.size);
	s.skewX = j.value("skewX", s.skewX);
	s.skewY = j.value("skewY", s.skewY);
	s.camDist = j.value("camDist", s.camDist);
	s.fovDeg = j.value("fovDeg", s.fovDeg);
	readRgb(j, "albedo", s.albedoR, s.albedoG, s.albedoB);
	readRgb(j, "light", s.lightX, s.lightY, s.lightZ);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.albedoR = j.value("albedoR", s.albedoR);
	s.albedoG = j.value("albedoG", s.albedoG);
	s.albedoB = j.value("albedoB", s.albedoB);
	s.lightX = j.value("lightX", s.lightX);
	s.lightY = j.value("lightY", s.lightY);
	s.lightZ = j.value("lightZ", s.lightZ);
	s.lightSpin = j.value("lightSpin", s.lightSpin);
	s.ambient = j.value("ambient", s.ambient);
	s.specPower = j.value("specPower", s.specPower);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	return s;
}

std::string encodeObjGen(const ecs::ObjGenSettings& s) {
	return json{{"meshPath", s.meshPath},
				{"rotX", s.rotX},
				{"rotY", s.rotY},
				{"rotZ", s.rotZ},
				{"spinSpeed", s.spinSpeed},
				{"size", s.size},
				{"skewX", s.skewX},
				{"skewY", s.skewY},
				{"camDist", s.camDist},
				{"fovDeg", s.fovDeg},
				{"albedo", rgbArr(s.albedoR, s.albedoG, s.albedoB)},
				{"light", rgbArr(s.lightX, s.lightY, s.lightZ)},
				{"lightSpin", s.lightSpin},
				{"ambient", s.ambient},
				{"specPower", s.specPower},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)}}
		.dump();
}

ecs::LightsGenSettings decodeLights(const std::string& optionsJson) {
	ecs::LightsGenSettings s;
	const auto j = parseOptions(optionsJson);
	s.kind = j.value("kind", s.kind);
	s.count = j.value("count", s.count);
	s.spin = j.value("spin", s.spin);
	s.spread = j.value("spread", s.spread);
	s.reach = j.value("reach", s.reach);
	s.softness = j.value("softness", s.softness);
	s.intensity = j.value("intensity", s.intensity);
	s.hue = j.value("hue", s.hue);
	s.hueSpread = j.value("hueSpread", s.hueSpread);
	s.originX = j.value("originX", s.originX);
	s.originY = j.value("originY", s.originY);
	s.core = j.value("core", s.core);
	readRgba(j, "bg", s.bgR, s.bgG, s.bgB, s.bgA);
	s.bgR = j.value("bgR", s.bgR);
	s.bgG = j.value("bgG", s.bgG);
	s.bgB = j.value("bgB", s.bgB);
	s.bgA = j.value("bgA", s.bgA);
	return s;
}

std::string encodeLights(const ecs::LightsGenSettings& s) {
	return json{{"kind", s.kind},
				{"count", s.count},
				{"spin", s.spin},
				{"spread", s.spread},
				{"reach", s.reach},
				{"softness", s.softness},
				{"intensity", s.intensity},
				{"hue", s.hue},
				{"hueSpread", s.hueSpread},
				{"originX", s.originX},
				{"originY", s.originY},
				{"core", s.core},
				{"bg", rgbaArr(s.bgR, s.bgG, s.bgB, s.bgA)}}
		.dump();
}

ecs::TowersSettings decodeTowers(const std::string& optionsJson) {
	ecs::TowersSettings s;
	const auto j = parseOptions(optionsJson);
	s.columns = j.value("columns", s.columns);
	s.rows = j.value("rows", s.rows);
	s.formation = j.value("formation", s.formation);
	s.beacons = j.value("beacons", s.beacons);
	s.spin = j.value("spin", s.spin);
	s.travel = j.value("travel", s.travel);
	s.spread = j.value("spread", s.spread);
	s.reach = j.value("reach", s.reach);
	s.fade = j.value("fade", s.fade);
	s.bounce = j.value("bounce", s.bounce);
	s.poleSize = j.value("poleSize", s.poleSize);
	s.softness = j.value("softness", s.softness);
	s.hue = j.value("hue", s.hue);
	s.hueSpread = j.value("hueSpread", s.hueSpread);
	s.ambient = j.value("ambient", s.ambient);
	s.intensity = j.value("intensity", s.intensity);
	s.threshold = j.value("threshold", s.threshold);
	s.channel = j.value("channel", s.channel);
	s.marchSteps = j.value("marchSteps", s.marchSteps);
	return s;
}

std::string encodeTowers(const ecs::TowersSettings& s) {
	return json{{"columns", s.columns},
				{"rows", s.rows},
				{"formation", s.formation},
				{"beacons", s.beacons},
				{"spin", s.spin},
				{"travel", s.travel},
				{"spread", s.spread},
				{"reach", s.reach},
				{"fade", s.fade},
				{"bounce", s.bounce},
				{"poleSize", s.poleSize},
				{"softness", s.softness},
				{"hue", s.hue},
				{"hueSpread", s.hueSpread},
				{"ambient", s.ambient},
				{"intensity", s.intensity},
				{"threshold", s.threshold},
				{"channel", s.channel},
				{"marchSteps", s.marchSteps}}
		.dump();
}

void migrateLegacyBagsOntoSteps(ecs::CPixelEffectChain& chain, const json& legacyBags) {
	using namespace ecs;
	auto bagAsOptions = [&](const char* key) -> std::string {
		if (!legacyBags.contains(key)) {
			return "{}";
		}
		return legacyBags[key].dump();
	};

	for (auto& step : chain.steps) {
		if (!optionsEmpty(step.optionsJson)) {
			continue;
		}
		const std::string& id = step.effectId;
		if (id == kPixelFxBrightnessContrast && legacyBags.contains("brightnessContrast")) {
			step.optionsJson = bagAsOptions("brightnessContrast");
		} else if (id == kPixelFxThreshold && legacyBags.contains("threshold")) {
			step.optionsJson = bagAsOptions("threshold");
		} else if (id == kPixelFxDither && legacyBags.contains("dither")) {
			step.optionsJson = bagAsOptions("dither");
		} else if (id == kPixelFxBlur && legacyBags.contains("blur")) {
			step.optionsJson = bagAsOptions("blur");
		} else if (id == kPixelFxEdgeDetect && legacyBags.contains("edge")) {
			step.optionsJson = bagAsOptions("edge");
		} else if (id == kPixelFxTint && legacyBags.contains("tint")) {
			step.optionsJson = bagAsOptions("tint");
		} else if (id == kPixelFxMirror && legacyBags.contains("mirror")) {
			step.optionsJson = bagAsOptions("mirror");
		} else if (id == kPixelFxPosterize && legacyBags.contains("posterize")) {
			step.optionsJson = bagAsOptions("posterize");
		} else if (id == kPixelFxNoise && legacyBags.contains("noise")) {
			step.optionsJson = bagAsOptions("noise");
		} else if (id == kPixelFxVignette && legacyBags.contains("vignette")) {
			step.optionsJson = bagAsOptions("vignette");
		} else if (id == kPixelFxChromaticAberration && legacyBags.contains("chromatic")) {
			step.optionsJson = bagAsOptions("chromatic");
		} else if (id == kPixelFxRotate && legacyBags.contains("rotate")) {
			step.optionsJson = bagAsOptions("rotate");
		} else if (id == kPixelFxDuplicate && legacyBags.contains("duplicate")) {
			step.optionsJson = bagAsOptions("duplicate");
		} else if (id == kPixelFxOrnament && legacyBags.contains("ornament")) {
			step.optionsJson = bagAsOptions("ornament");
		} else if (id == kPixelFxPixelate && legacyBags.contains("pixelate")) {
			step.optionsJson = bagAsOptions("pixelate");
		} else if (id == kPixelFxMesh && legacyBags.contains("mesh")) {
			step.optionsJson = bagAsOptions("mesh");
		} else if (id == kPixelFxRings && legacyBags.contains("rings")) {
			step.optionsJson = bagAsOptions("rings");
		} else if (id == kPixelFxLineScan && legacyBags.contains("lineScan")) {
			step.optionsJson = bagAsOptions("lineScan");
		} else if (id == kPixelFxAscii && legacyBags.contains("ascii")) {
			step.optionsJson = bagAsOptions("ascii");
		} else if (id == "plot_pixel" && legacyBags.contains("plotPixel")) {
			step.optionsJson = bagAsOptions("plotPixel");
		} else if ((id == kPixelFxDrawNoise || id == "noise") &&
				   step.phase == PixelEffectPhase::Draw && legacyBags.contains("drawNoise")) {
			step.optionsJson = bagAsOptions("drawNoise");
		} else if ((id == kPixelFxDots || id == "dots") && legacyBags.contains("dots")) {
			step.optionsJson = bagAsOptions("dots");
		} else if ((id == kPixelFxStripes || id == "stripes") && legacyBags.contains("stripes")) {
			step.optionsJson = bagAsOptions("stripes");
		} else if ((id == kPixelFxGradient || id == "gradient") &&
				   legacyBags.contains("gradient")) {
			step.optionsJson = bagAsOptions("gradient");
		} else if ((id == kPixelFxCheckerboard || id == "checkerboard") &&
				   legacyBags.contains("checkerboard")) {
			step.optionsJson = bagAsOptions("checkerboard");
		}
	}

	for (auto& step : chain.steps) {
		ensureStepOptions(step);
	}
}

void normalizeLegacySteps(ecs::CPixelEffectChain& chain) {
	using namespace ecs;
	// Legacy effect id - kept local so the live registry no longer speaks it.
	constexpr const char* kLegacyPlotPixel = "plot_pixel";

	for (auto& step : chain.steps) {
		if (step.effectId != kLegacyPlotPixel) {
			continue;
		}

		const auto j = parseOptions(step.optionsJson);
		PixelateSettings s;
		s.tilesX = j.value("tilesX", s.tilesX);
		s.tilesY = j.value("tilesY", s.tilesY);
		s.mirror = j.value("mirror", s.mirror);
		s.strength = j.value("strength", s.strength);
		s.barGap = j.value("barGap", s.barGap);
		// Resolve separator name BEFORE rewriting the id - pixelate's `style` is a shape enum.
		if (j.contains("pixelStyle") && j["pixelStyle"].is_string()) {
			s.drawStyle = j["pixelStyle"].get<std::string>();
		} else if (j.contains("pixelType") && j["pixelType"].is_string()) {
			s.drawStyle = j["pixelType"].get<std::string>();
		} else if (j.contains("style") && j["style"].is_number_integer()) {
			s.drawStyle = legacyPlotStyleName(j["style"].get<int>());
		} else if (j.contains("drawStyle") && j["drawStyle"].is_string()) {
			s.drawStyle = j["drawStyle"].get<std::string>();
		}
		// Shape stays at Rectangle default - legacy plot_pixel had no shape enum.
		s.style = static_cast<int>(PixelStyle::Rectangle);
		step.effectId = kPixelFxPixelate;
		step.optionsJson = encodePixelate(s);
	}
}

namespace {

void addDriveFloat(std::vector<ecs::PixelDriveSlot>& out, const ecs::CPixelEffectStep& step,
				   const char* key, float v) {
	ecs::PixelDriveSlot s;
	s.stepId = step.id;
	s.key = key;
	s.propName = "#" + std::to_string(step.id) + "." + step.effectId + "." + key;
	s.type = EPT_FLOAT;
	s.f = v;
	s.baseF = v;
	out.push_back(std::move(s));
}

void addDriveInt(std::vector<ecs::PixelDriveSlot>& out, const ecs::CPixelEffectStep& step,
				 const char* key, int v) {
	ecs::PixelDriveSlot s;
	s.stepId = step.id;
	s.key = key;
	s.propName = "#" + std::to_string(step.id) + "." + step.effectId + "." + key;
	s.type = EPT_INT;
	s.i = v;
	s.baseI = v;
	out.push_back(std::move(s));
}

void addDriveBool(std::vector<ecs::PixelDriveSlot>& out, const ecs::CPixelEffectStep& step,
				  const char* key, bool v) {
	ecs::PixelDriveSlot s;
	s.stepId = step.id;
	s.key = key;
	s.propName = "#" + std::to_string(step.id) + "." + step.effectId + "." + key;
	s.type = EPT_BOOL;
	s.b = v;
	s.baseB = v;
	out.push_back(std::move(s));
}

/**
 * @brief Three channel slots named `<prefix> R/G/B` for one colour option.
 * @details `ref.color` writes `<prop> R` / `<prop> G` / `<prop> B`, so a colour field
 * dragged as `#<id>.<fx>.<prefix>` (EPT_COLOR payload) lands on these slots, while each
 * channel stays individually addressable by `ref.float`. Keys are the scalar JSON keys
 * the decoder reads as overrides of the packed array form.
 */
void addDriveColor(std::vector<ecs::PixelDriveSlot>& out, const ecs::CPixelEffectStep& step,
				   const char* prefix, const char* keyR, const char* keyG, const char* keyB,
				   float r, float g, float b) {
	const std::string base = "#" + std::to_string(step.id) + "." + step.effectId + "." + prefix;
	auto add = [&](const char* key, const char* channel, float v) {
		ecs::PixelDriveSlot s;
		s.stepId = step.id;
		s.key = key;
		s.propName = base + " " + channel;
		s.type = EPT_FLOAT;
		s.f = v;
		s.baseF = v;
		out.push_back(std::move(s));
	};
	add(keyR, "R", r);
	add(keyG, "G", g);
	add(keyB, "B", b);
}

void appendDriveSlotsForStep(const ecs::CPixelEffectStep& step,
							 std::vector<ecs::PixelDriveSlot>& out) {
	using namespace ecs;
	const std::string& id = step.effectId;
	// Step-level fields shared by every effect. "opacity" lives on the step
	// itself (not optionsJson) - flushEffectDriveSlots special-cases it.
	addDriveFloat(out, step, "opacity", step.opacity);
	if (id == kPixelFxBrightnessContrast) {
		const auto s = decodeBrightnessContrast(step.optionsJson);
		addDriveFloat(out, step, "brightness", s.brightness);
		addDriveFloat(out, step, "contrast", s.contrast);
		addDriveFloat(out, step, "saturation", s.saturation);
		addDriveFloat(out, step, "gamma", s.gamma);
	} else if (id == kPixelFxHueSaturation) {
		const auto s = decodeHueSaturation(step.optionsJson);
		addDriveFloat(out, step, "hue", s.hue);
		addDriveFloat(out, step, "saturation", s.saturation);
		addDriveFloat(out, step, "lightness", s.lightness);
	} else if (id == kPixelFxExposure) {
		const auto s = decodeExposure(step.optionsJson);
		addDriveFloat(out, step, "exposure", s.exposure);
		addDriveFloat(out, step, "offset", s.offset);
		addDriveFloat(out, step, "gamma", s.gamma);
	} else if (id == kPixelFxLevels) {
		const auto s = decodeLevels(step.optionsJson);
		addDriveFloat(out, step, "inBlack", s.inBlack);
		addDriveFloat(out, step, "inWhite", s.inWhite);
		addDriveFloat(out, step, "inGamma", s.inGamma);
		addDriveFloat(out, step, "outBlack", s.outBlack);
		addDriveFloat(out, step, "outWhite", s.outWhite);
	} else if (id == kPixelFxVibrance) {
		const auto s = decodeVibrance(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
	} else if (id == kPixelFxColorBalance) {
		const auto s = decodeColorBalance(step.optionsJson);
		addDriveFloat(out, step, "cyanRed", s.cyanRed);
		addDriveFloat(out, step, "magentaGreen", s.magentaGreen);
		addDriveFloat(out, step, "yellowBlue", s.yellowBlue);
		addDriveBool(out, step, "preserveLuma", s.preserveLuma);
	} else if (id == kPixelFxSharpen) {
		const auto s = decodeSharpen(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
	} else if (id == kPixelFxTrail) {
		const auto s = decodeTrail(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
	} else if (id == kPixelFxFrameDiff) {
		const auto s = decodeFrameDiff(step.optionsJson);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveBool(out, step, "absolute", s.absolute);
	} else if (id == kPixelFxFreeze) {
		const auto s = decodeFreeze(step.optionsJson);
		addDriveBool(out, step, "hold", s.hold);
	} else if (id == kPixelFxStrobe) {
		const auto s = decodeStrobe(step.optionsJson);
		addDriveFloat(out, step, "rateHz", s.rateHz);
		addDriveFloat(out, step, "duty", s.duty);
	} else if (id == kPixelFxEcho) {
		const auto s = decodeEcho(step.optionsJson);
		addDriveInt(out, step, "delayFrames", s.delayFrames);
		addDriveFloat(out, step, "mix", s.mix);
	} else if (id == kPixelFxFeedback) {
		const auto s = decodeFeedback(step.optionsJson);
		addDriveInt(out, step, "mode", s.mode);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveFloat(out, step, "zoom", s.zoom);
		addDriveFloat(out, step, "rotation", s.rotation);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "offsetX", s.offsetX);
		addDriveFloat(out, step, "offsetY", s.offsetY);
		addDriveFloat(out, step, "hue", s.hue);
	} else if (id == kPixelFxOklab) {
		const auto s = decodeOklab(step.optionsJson);
		addDriveColor(out, step, "c0", "r0", "g0", "b0", s.r0, s.g0, s.b0);
		addDriveColor(out, step, "c1", "r1", "g1", "b1", s.r1, s.g1, s.b1);
		addDriveColor(out, step, "c2", "r2", "g2", "b2", s.r2, s.g2, s.b2);
		addDriveColor(out, step, "c3", "r3", "g3", "b3", s.r3, s.g3, s.b3);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveFloat(out, step, "hue", s.hue);
	} else if (id == kPixelFxLumaKey) {
		const auto s = decodeLumaKey(step.optionsJson);
		addDriveFloat(out, step, "lo", s.lo);
		addDriveFloat(out, step, "hi", s.hi);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveBool(out, step, "invert", s.invert);
		addDriveBool(out, step, "blackOut", s.blackOut);
	} else if (id == kPixelFxColorKey) {
		const auto s = decodeColorKey(step.optionsJson);
		addDriveColor(out, step, "key", "keyR", "keyG", "keyB", s.keyR, s.keyG, s.keyB);
		addDriveFloat(out, step, "tolerance", s.tolerance);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveInt(out, step, "mode", s.mode);
		addDriveColor(out, step, "replace", "repR", "repG", "repB", s.repR, s.repG, s.repB);
		addDriveBool(out, step, "invert", s.invert);
	} else if (id == kPixelFxLumaBands) {
		const auto s = decodeLumaBands(step.optionsJson);
		addDriveColor(out, step, "dark", "darkR", "darkG", "darkB", s.darkR, s.darkG, s.darkB);
		addDriveColor(out, step, "mid", "midR", "midG", "midB", s.midR, s.midG, s.midB);
		addDriveColor(out, step, "light", "lightR", "lightG", "lightB", s.lightR, s.lightG,
					  s.lightB);
		addDriveFloat(out, step, "splitLo", s.splitLo);
		addDriveFloat(out, step, "splitHi", s.splitHi);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveFloat(out, step, "shade", s.shade);
		addDriveFloat(out, step, "amount", s.amount);
	} else if (id == kPixelFxCrop) {
		const auto s = decodeCrop(step.optionsJson);
		addDriveFloat(out, step, "left", s.left);
		addDriveFloat(out, step, "right", s.right);
		addDriveFloat(out, step, "top", s.top);
		addDriveFloat(out, step, "bottom", s.bottom);
		addDriveBool(out, step, "zoom", s.zoom);
	} else if (id == kPixelFxCodexBlock) {
		const auto s = decodeCodexBlock(step.optionsJson);
		addDriveInt(out, step, "cell", s.cell);
	} else if (id == kPixelFxCodexLine) {
		const auto s = decodeCodexLine(step.optionsJson);
		addDriveInt(out, step, "span", s.span);
		addDriveInt(out, step, "vertical", s.vertical);
	} else if (id == kPixelFxCodexResize) {
		const auto s = decodeCodexResize(step.optionsJson);
		addDriveInt(out, step, "mode", s.mode);
		addDriveFloat(out, step, "scale", s.scale);
	} else if (id == kPixelFxCodexBits) {
		const auto s = decodeCodexBits(step.optionsJson);
		addDriveInt(out, step, "bits", s.bits);
		addDriveInt(out, step, "shift", s.shift);
	} else if (id == kPixelFxCodexPalette) {
		const auto s = decodeCodexPalette(step.optionsJson);
		addDriveInt(out, step, "colors", s.colors);
	} else if (id == kPixelFxCodexChroma) {
		const auto s = decodeCodexChroma(step.optionsJson);
		addDriveInt(out, step, "cell", s.cell);
	} else if (id == kPixelFxCodexRun) {
		const auto s = decodeCodexRun(step.optionsJson);
		addDriveInt(out, step, "slack", s.slack);
		addDriveInt(out, step, "vertical", s.vertical);
	} else if (id == kPixelFxCodexPair) {
		const auto s = decodeCodexPair(step.optionsJson);
		addDriveInt(out, step, "bands", s.bands);
		addDriveInt(out, step, "vertical", s.vertical);
	} else if (id == kPixelFxCodexGif) {
		const auto s = decodeCodexGif(step.optionsJson);
		addDriveInt(out, step, "cell", s.cell);
		addDriveInt(out, step, "colors", s.colors);
		addDriveInt(out, step, "dither", s.dither);
	} else if (id == kPixelFxCodexEdge) {
		const auto s = decodeCodexEdge(step.optionsJson);
		addDriveInt(out, step, "bands", s.bands);
		addDriveInt(out, step, "edge", s.edge);
		addDriveFloat(out, step, "keep", s.keep);
	} else if (id == kPixelFxCodexHalftone) {
		const auto s = decodeCodexHalftone(step.optionsJson);
		addDriveInt(out, step, "cell", s.cell);
		addDriveInt(out, step, "grey", s.grey);
	} else if (id == kPixelFxCodexAudio) {
		const auto s = decodeCodexAudio(step.optionsJson);
		addDriveInt(out, step, "source", s.source);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveInt(out, step, "bands", s.bands);
	} else if (id == kPixelFxAspect) {
		const auto s = decodeAspect(step.optionsJson);
		addDriveFloat(out, step, "stretchX", s.stretchX);
		addDriveFloat(out, step, "stretchY", s.stretchY);
	} else if (id == kPixelFxHeight3d) {
		const auto s = decodeHeight3d(step.optionsJson);
		addDriveInt(out, step, "mode", s.mode);
		addDriveInt(out, step, "source", s.source);
		addDriveInt(out, step, "channel", s.channel);
		addDriveFloat(out, step, "height", s.height);
		addDriveFloat(out, step, "base", s.base);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveBool(out, step, "invert", s.invert);
		addDriveBool(out, step, "doubleSided", s.doubleSided);
		addDriveInt(out, step, "cells", s.cells);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveFloat(out, step, "smooth", s.smooth);
		addDriveFloat(out, step, "rotX", s.rotX);
		addDriveFloat(out, step, "rotY", s.rotY);
		addDriveFloat(out, step, "rotZ", s.rotZ);
		addDriveFloat(out, step, "spinSpeed", s.spinSpeed);
		addDriveFloat(out, step, "camDist", s.camDist);
		addDriveFloat(out, step, "fovDeg", s.fovDeg);
		addDriveFloat(out, step, "size", s.size);
		addDriveFloat(out, step, "shade", s.shade);
		addDriveFloat(out, step, "lightX", s.lightX);
		addDriveFloat(out, step, "lightY", s.lightY);
		addDriveFloat(out, step, "lightZ", s.lightZ);
		addDriveFloat(out, step, "lightSpin", s.lightSpin);
		addDriveFloat(out, step, "ambient", s.ambient);
		addDriveFloat(out, step, "specPower", s.specPower);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveFloat(out, step, "bgA", s.bgA);
		addDriveInt(out, step, "levels", s.levels);
		addDriveInt(out, step, "marchSteps", s.marchSteps);
		addDriveFloat(out, step, "overstep", s.overstep);
	} else if (id == kPixelFxTowers) {
		const auto s = decodeTowers(step.optionsJson);
		addDriveInt(out, step, "columns", s.columns);
		addDriveInt(out, step, "rows", s.rows);
		addDriveInt(out, step, "formation", s.formation);
		addDriveInt(out, step, "beacons", s.beacons);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "travel", s.travel);
		addDriveFloat(out, step, "spread", s.spread);
		addDriveFloat(out, step, "reach", s.reach);
		addDriveFloat(out, step, "fade", s.fade);
		addDriveFloat(out, step, "bounce", s.bounce);
		addDriveFloat(out, step, "poleSize", s.poleSize);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveFloat(out, step, "hue", s.hue);
		addDriveFloat(out, step, "hueSpread", s.hueSpread);
		addDriveFloat(out, step, "ambient", s.ambient);
		addDriveFloat(out, step, "intensity", s.intensity);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveInt(out, step, "channel", s.channel);
		addDriveInt(out, step, "marchSteps", s.marchSteps);
	} else if (id == kPixelFxThreshold) {
		const auto s = decodeThreshold(step.optionsJson);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveBool(out, step, "invert", s.invert);
	} else if (id == kPixelFxDither) {
		const auto s = decodeDither(step.optionsJson);
		addDriveInt(out, step, "type", s.type);
		addDriveInt(out, step, "levels", s.levels);
		addDriveInt(out, step, "size", s.size);
	} else if (id == kPixelFxBlur) {
		const auto s = decodeBlur(step.optionsJson);
		addDriveFloat(out, step, "radius", s.radius);
		addDriveBool(out, step, "horizontal", s.horizontal);
		addDriveBool(out, step, "vertical", s.vertical);
		addDriveInt(out, step, "map", s.map);
		addDriveBool(out, step, "invert", s.invert);
		addDriveColor(out, step, "key", "keyR", "keyG", "keyB", s.keyR, s.keyG, s.keyB);
		addDriveFloat(out, step, "tolerance", s.tolerance);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveFloat(out, step, "focus", s.focus);
		addDriveFloat(out, step, "range", s.range);
		addDriveInt(out, step, "gradient", s.gradient);
		addDriveFloat(out, step, "position", s.position);
	} else if (id == kPixelFxEdgeDetect) {
		const auto s = decodeEdge(step.optionsJson);
		addDriveFloat(out, step, "strength", s.strength);
	} else if (id == kPixelFxTint) {
		const auto s = decodeTint(step.optionsJson);
		addDriveColor(out, step, "color", "r", "g", "b", s.r, s.g, s.b);
		addDriveFloat(out, step, "strength", s.strength);
		addDriveBool(out, step, "convertToGrey", s.convertToGrey);
	} else if (id == kPixelFxMirror) {
		const auto s = decodeMirror(step.optionsJson);
		addDriveBool(out, step, "horizontal", s.horizontal);
		addDriveBool(out, step, "vertical", s.vertical);
	} else if (id == kPixelFxPosterize) {
		const auto s = decodePosterize(step.optionsJson);
		addDriveInt(out, step, "levels", s.levels);
	} else if (id == kPixelFxPixelSort) {
		const auto s = decodePixelSort(step.optionsJson);
		addDriveInt(out, step, "axis", s.axis);
		addDriveFloat(out, step, "angleDeg", s.angleDeg);
		addDriveInt(out, step, "key", s.key);
		addDriveInt(out, step, "intervalKey", s.intervalKey);
		addDriveInt(out, step, "interval", s.interval);
		addDriveInt(out, step, "channels", s.channels);
		addDriveFloat(out, step, "lo", s.lo);
		addDriveFloat(out, step, "hi", s.hi);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveBool(out, step, "invertRange", s.invertRange);
		addDriveBool(out, step, "descending", s.descending);
		addDriveBool(out, step, "snake", s.snake);
		addDriveBool(out, step, "reverseOdd", s.reverseOdd);
		addDriveInt(out, step, "minSpan", s.minSpan);
		addDriveInt(out, step, "maxSpan", s.maxSpan);
		addDriveFloat(out, step, "randomness", s.randomness);
		addDriveFloat(out, step, "wrap", s.wrap);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveBool(out, step, "maskIntervals", s.maskIntervals);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxPaintyAbstract) {
		const auto s = decodePaintyAbstract(step.optionsJson);
		addDriveFloat(out, step, "sigmaE", s.sigmaE);
		addDriveFloat(out, step, "sigmaG", s.sigmaG);
		addDriveFloat(out, step, "sigmaR", s.sigmaR);
		addDriveFloat(out, step, "tau", s.tau);
		addDriveFloat(out, step, "edgeBoost", s.edgeBoost);
	} else if (id == kPixelFxNoise) {
		const auto s = decodeNoise(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveBool(out, step, "monochrome", s.monochrome);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxPhotocopy) {
		const auto s = decodePhotocopy(step.optionsJson);
		addDriveFloat(out, step, "black", s.black);
		addDriveFloat(out, step, "white", s.white);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveInt(out, step, "levels", s.levels);
		addDriveFloat(out, step, "grain", s.grain);
		addDriveInt(out, step, "grainSize", s.grainSize);
		addDriveFloat(out, step, "blotch", s.blotch);
		addDriveFloat(out, step, "blotchSize", s.blotchSize);
		addDriveInt(out, step, "seed", s.seed);
		addDriveBool(out, step, "invert", s.invert);
	} else if (id == kPixelFxVignette) {
		const auto s = decodeVignette(step.optionsJson);
		addDriveFloat(out, step, "strength", s.strength);
		addDriveFloat(out, step, "radius", s.radius);
		addDriveFloat(out, step, "softness", s.softness);
	} else if (id == kPixelFxChromaticAberration) {
		const auto s = decodeChromatic(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
	} else if (id == kPixelFxYcSplit) {
		const auto s = decodeYcSplit(step.optionsJson);
		addDriveFloat(out, step, "chromaBlur", s.chromaBlur);
		addDriveFloat(out, step, "chromaShift", s.chromaShift);
		addDriveFloat(out, step, "chromaGain", s.chromaGain);
		addDriveFloat(out, step, "lumaGain", s.lumaGain);
	} else if (id == kPixelFxTapeDropout) {
		const auto s = decodeTapeDropout(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveFloat(out, step, "length", s.length);
		addDriveFloat(out, step, "strength", s.strength);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxHeadSwitch) {
		const auto s = decodeHeadSwitch(step.optionsJson);
		addDriveFloat(out, step, "height", s.height);
		addDriveFloat(out, step, "shift", s.shift);
		addDriveFloat(out, step, "noise", s.noise);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxTimebase) {
		const auto s = decodeTimebase(step.optionsJson);
		addDriveFloat(out, step, "roll", s.roll);
		addDriveFloat(out, step, "rollSpeed", s.rollSpeed);
		addDriveFloat(out, step, "hShift", s.hShift);
		addDriveFloat(out, step, "tearPos", s.tearPos);
		addDriveFloat(out, step, "tearShift", s.tearShift);
		addDriveFloat(out, step, "jitter", s.jitter);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxGhost) {
		const auto s = decodeGhost(step.optionsJson);
		addDriveFloat(out, step, "distance", s.distance);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveInt(out, step, "taps", s.taps);
		addDriveFloat(out, step, "falloff", s.falloff);
	} else if (id == kPixelFxSolarize) {
		const auto s = decodeSolarize(step.optionsJson);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveFloat(out, step, "softness", s.softness);
	} else if (id == kPixelFxColorMatrix) {
		const auto s = decodeColorMatrix(step.optionsJson);
		addDriveFloat(out, step, "rR", s.rR);
		addDriveFloat(out, step, "rG", s.rG);
		addDriveFloat(out, step, "rB", s.rB);
		addDriveFloat(out, step, "gR", s.gR);
		addDriveFloat(out, step, "gG", s.gG);
		addDriveFloat(out, step, "gB", s.gB);
		addDriveFloat(out, step, "bR", s.bR);
		addDriveFloat(out, step, "bG", s.bG);
		addDriveFloat(out, step, "bB", s.bB);
	} else if (id == kPixelFxRotate) {
		const auto s = decodeRotate(step.optionsJson);
		addDriveInt(out, step, "rotate90Count", s.rotate90Count);
		addDriveBool(out, step, "mirrorH", s.mirrorH);
		addDriveBool(out, step, "mirrorV", s.mirrorV);
	} else if (id == kPixelFxDuplicate) {
		const auto s = decodeDuplicate(step.optionsJson);
		addDriveInt(out, step, "hCount", s.hCount);
		addDriveInt(out, step, "vCount", s.vCount);
		addDriveBool(out, step, "mirror", s.mirror);
	} else if (id == kPixelFxStepRepeat) {
		const auto s = decodeStepRepeat(step.optionsJson);
		addDriveInt(out, step, "countX", s.countX);
		addDriveInt(out, step, "countY", s.countY);
		addDriveFloat(out, step, "spacingX", s.spacingX);
		addDriveFloat(out, step, "spacingY", s.spacingY);
		addDriveFloat(out, step, "scale", s.scale);
		addDriveFloat(out, step, "scaleInc", s.scaleInc);
		addDriveFloat(out, step, "rotationDeg", s.rotationDeg);
		addDriveFloat(out, step, "rotationInc", s.rotationInc);
		addDriveFloat(out, step, "brickX", s.brickX);
		addDriveFloat(out, step, "brickY", s.brickY);
		addDriveFloat(out, step, "jitter", s.jitter);
		addDriveInt(out, step, "seed", s.seed);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveFloat(out, step, "bgA", s.bgA);
	} else if (id == kPixelFxOrnament) {
		const auto s = decodeOrnament(step.optionsJson);
		addDriveInt(out, step, "group", s.group);
		addDriveInt(out, step, "tileSize", s.tileSize);
		addDriveFloat(out, step, "angleDeg", s.angleDeg);
		addDriveFloat(out, step, "offsetX", s.offsetX);
		addDriveFloat(out, step, "offsetY", s.offsetY);
		addDriveFloat(out, step, "filterOffsetX", s.filterOffsetX);
		addDriveFloat(out, step, "filterOffsetY", s.filterOffsetY);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
	} else if (id == kPixelFxPixelate) {
		const auto s = decodePixelate(step.optionsJson);
		addDriveInt(out, step, "tilesX", s.tilesX);
		addDriveInt(out, step, "tilesY", s.tilesY);
		addDriveInt(out, step, "style", s.style);
		addDriveFloat(out, step, "gapX", s.gapX);
		addDriveFloat(out, step, "gapY", s.gapY);
		addDriveBool(out, step, "mirror", s.mirror);
		addDriveFloat(out, step, "strength", s.strength);
		addDriveFloat(out, step, "barGap", s.barGap);
		addDriveFloat(out, step, "offset", s.offset);
		addDriveFloat(out, step, "skewX", s.skewX);
		addDriveFloat(out, step, "skewY", s.skewY);
		addDriveInt(out, step, "curveXPreset", static_cast<int>(s.curveX.preset));
		addDriveInt(out, step, "curveYPreset", static_cast<int>(s.curveY.preset));
		addDriveInt(out, step, "distXKind", s.distX.kind);
		addDriveFloat(out, step, "distXPos", s.distX.pos);
		addDriveFloat(out, step, "distXZoom", s.distX.zoom);
		addDriveFloat(out, step, "distXAtten", s.distX.atten);
		addDriveInt(out, step, "distYKind", s.distY.kind);
		addDriveFloat(out, step, "distYPos", s.distY.pos);
		addDriveFloat(out, step, "distYZoom", s.distY.zoom);
		addDriveFloat(out, step, "distYAtten", s.distY.atten);
	} else if (id == kPixelFxPixelateFlow) {
		const auto s = decodePixelateFlow(step.optionsJson);
		addDriveInt(out, step, "tilesX", s.tilesX);
		addDriveInt(out, step, "tilesY", s.tilesY);
		addDriveFloat(out, step, "minSize", s.minSize);
		addDriveFloat(out, step, "maxSize", s.maxSize);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveInt(out, step, "smooth", s.smooth);
		addDriveBool(out, step, "rotate", s.rotate);
	} else if (id == kPixelFxMesh) {
		const auto s = decodeMesh(step.optionsJson);
		addDriveInt(out, step, "gridX", s.gridX);
		addDriveInt(out, step, "gridY", s.gridY);
		addDriveBool(out, step, "drawHorizontal", s.drawHorizontal);
		addDriveBool(out, step, "drawVertical", s.drawVertical);
		addDriveBool(out, step, "showCoords", s.showCoords);
	} else if (id == kPixelFxTruncTiling) {
		const auto s = decodeTruncTiling(step.optionsJson);
		addDriveInt(out, step, "base", s.base);
		addDriveFloat(out, step, "edgePx", s.edgePx);
		addDriveFloat(out, step, "rotation", s.rotation);
		addDriveInt(out, step, "drive", s.drive);
		addDriveFloat(out, step, "truncMin", s.truncMin);
		addDriveFloat(out, step, "truncMax", s.truncMax);
		addDriveFloat(out, step, "rampAngle", s.rampAngle);
		addDriveFloat(out, step, "inset", s.inset);
		addDriveBool(out, step, "outline", s.outline);
		addDriveFloat(out, step, "outlineWidth", s.outlineWidth);
	} else if (id == kPixelFxFourierTrace) {
		const auto s = decodeFourierTrace(step.optionsJson);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveBool(out, step, "invert", s.invert);
		addDriveFloat(out, step, "detail", s.detail);
		addDriveInt(out, step, "harmonics", s.harmonics);
		addDriveFloat(out, step, "rolloff", s.rolloff);
		addDriveFloat(out, step, "phase", s.phase);
		addDriveInt(out, step, "samples", s.samples);
		addDriveFloat(out, step, "minPerimeter", s.minPerimeter);
		addDriveInt(out, step, "maxContours", s.maxContours);
		addDriveBool(out, step, "traceHoles", s.traceHoles);
		addDriveInt(out, step, "colorMode", s.colorMode);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
		addDriveBool(out, step, "showEpicycles", s.showEpicycles);
	} else if (id == kPixelFxScanModulate) {
		const auto s = decodeScanModulate(step.optionsJson);
		addDriveInt(out, step, "lines", s.lines);
		addDriveInt(out, step, "axis", s.axis);
		addDriveFloat(out, step, "density", s.density);
		addDriveFloat(out, step, "amplitude", s.amplitude);
		addDriveBool(out, step, "bipolar", s.bipolar);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveFloat(out, step, "smooth", s.smooth);
		addDriveFloat(out, step, "carrierFreq", s.carrierFreq);
		addDriveFloat(out, step, "carrierAmount", s.carrierAmount);
		addDriveFloat(out, step, "phase", s.phase);
		addDriveFloat(out, step, "beadFreq", s.beadFreq);
		addDriveFloat(out, step, "beadDuty", s.beadDuty);
		addDriveFloat(out, step, "width", s.width);
		addDriveFloat(out, step, "widthDrive", s.widthDrive);
		addDriveFloat(out, step, "floorLevel", s.floorLevel);
		addDriveInt(out, step, "colorMode", s.colorMode);
		addDriveColor(out, step, "line", "lineR", "lineG", "lineB", s.lineR, s.lineG, s.lineB);
		addDriveColor(out, step, "low", "lowR", "lowG", "lowB", s.lowR, s.lowG, s.lowB);
		addDriveFloat(out, step, "saturation", s.saturation);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveFloat(out, step, "glowRadius", s.glowRadius);
		addDriveFloat(out, step, "glowStrength", s.glowStrength);
		addDriveInt(out, step, "blend", s.blend);
	} else if (id == kPixelFxAudioInput) {
		const auto s = decodeAudioInput(step.optionsJson);
		addDriveInt(out, step, "mode", s.mode);
		addDriveInt(out, step, "channel", s.channel);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveFloat(out, step, "smooth", s.smooth);
		addDriveBool(out, step, "fill", s.fill);
		addDriveBool(out, step, "mirror", s.mirror);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
	} else if (id == kPixelFxPointCloud) {
		const auto s = decodePointCloud(step.optionsJson);
		addDriveInt(out, step, "algo", s.algo);
		addDriveInt(out, step, "count", s.count);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveBool(out, step, "invert", s.invert);
		addDriveFloat(out, step, "jitter", s.jitter);
		addDriveInt(out, step, "seed", s.seed);
		addDriveInt(out, step, "neighbors", s.neighbors);
		addDriveFloat(out, step, "reach", s.reach);
		addDriveInt(out, step, "steps", s.steps);
		addDriveFloat(out, step, "strength", s.strength);
		addDriveInt(out, step, "minPoints", s.minPoints);
		addDriveInt(out, step, "probes", s.probes);
		addDriveFloat(out, step, "pointSize", s.pointSize);
		addDriveFloat(out, step, "lineWidth", s.lineWidth);
		addDriveInt(out, step, "colorMode", s.colorMode);
		addDriveInt(out, step, "bands", s.bands);
		addDriveFloat(out, step, "hueSpeed", s.hueSpeed);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveBool(out, step, "keepImage", s.keepImage);
		addDriveBool(out, step, "additive", s.additive);
		addDriveFloat(out, step, "gain", s.gain);
		addDriveBool(out, step, "showCoords", s.showCoords);
	} else if (id == kPixelFxContour) {
		const auto s = decodeContour(step.optionsJson);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveBool(out, step, "invert", s.invert);
		addDriveFloat(out, step, "detail", s.detail);
		addDriveFloat(out, step, "simplify", s.simplify);
		addDriveFloat(out, step, "minPerimeter", s.minPerimeter);
		addDriveInt(out, step, "maxContours", s.maxContours);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
	} else if (id == kPixelFxBezierChrome) {
		const auto s = decodeBezierChrome(step.optionsJson);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveBool(out, step, "invert", s.invert);
		addDriveFloat(out, step, "detail", s.detail);
		addDriveFloat(out, step, "simplify", s.simplify);
		addDriveFloat(out, step, "minPerimeter", s.minPerimeter);
		addDriveInt(out, step, "maxContours", s.maxContours);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
		addDriveBool(out, step, "showHandles", s.showHandles);
		addDriveFloat(out, step, "nodePx", s.nodePx);
	} else if (id == kPixelFxSpiral) {
		const auto s = decodeSpiral(step.optionsJson);
		addDriveInt(out, step, "turns", s.turns);
		addDriveInt(out, step, "samples", s.samples);
		addDriveFloat(out, step, "amplitude", s.amplitude);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveBool(out, step, "invert", s.invert);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
	} else if (id == kPixelFxHatch) {
		const auto s = decodeHatch(step.optionsJson);
		addDriveFloat(out, step, "spacing", s.spacing);
		addDriveFloat(out, step, "angle", s.angle);
		addDriveFloat(out, step, "threshold", s.threshold);
		addDriveInt(out, step, "minRun", s.minRun);
		addDriveBool(out, step, "invert", s.invert);
		addDriveColor(out, step, "stroke", "strokeR", "strokeG", "strokeB", s.strokeR, s.strokeG,
					  s.strokeB);
		addDriveFloat(out, step, "strokeWidth", s.strokeWidth);
	} else if (id == kPixelFxRings) {
		const auto s = decodeRings(step.optionsJson);
		addDriveInt(out, step, "ringCount", s.ringCount);
		addDriveFloat(out, step, "gapRatio", s.gapRatio);
	} else if (id == kPixelFxLineScan) {
		const auto s = decodeLineScan(step.optionsJson);
		addDriveInt(out, step, "lineCount", s.lineCount);
		addDriveBool(out, step, "vertical", s.vertical);
		addDriveBool(out, step, "sizeFromBrightness", s.sizeFromBrightness);
	} else if (id == kPixelFxAscii) {
		const auto s = decodeAscii(step.optionsJson);
		addDriveInt(out, step, "charsX", s.charsX);
		addDriveInt(out, step, "charsY", s.charsY);
		addDriveBool(out, step, "invert", s.invert);
		addDriveFloat(out, step, "fontSize", s.fontSize);
	} else if (id == kPixelFxDrawNoise) {
		const auto s = decodeDrawNoise(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveFloat(out, step, "scale", s.scale);
		addDriveInt(out, step, "seed", s.seed);
	} else if (id == kPixelFxTunnel) {
		const auto s = decodeTunnel(step.optionsJson);
		addDriveFloat(out, step, "speed", s.speed);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "depth", s.depth);
		addDriveFloat(out, step, "twist", s.twist);
		addDriveFloat(out, step, "hole", s.hole);
		addDriveInt(out, step, "mode", s.mode);
	} else if (id == kPixelFxKaleidoscope) {
		const auto s = decodeKaleidoscope(step.optionsJson);
		addDriveInt(out, step, "segments", s.segments);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "zoom", s.zoom);
		addDriveFloat(out, step, "centerX", s.centerX);
		addDriveFloat(out, step, "centerY", s.centerY);
	} else if (id == kPixelFxRipple) {
		const auto s = decodeRipple(step.optionsJson);
		addDriveFloat(out, step, "directionX", s.directionX);
		addDriveFloat(out, step, "directionY", s.directionY);
		addDriveFloat(out, step, "frequency", s.frequency);
		addDriveFloat(out, step, "phase", s.phase);
		addDriveFloat(out, step, "phaseOffset", s.phaseOffset);
		addDriveFloat(out, step, "speed", s.speed);
		addDriveFloat(out, step, "radial", s.radial);
		addDriveFloat(out, step, "centerX", s.centerX);
		addDriveFloat(out, step, "centerY", s.centerY);
	} else if (id == kPixelFxGridOffset) {
		const auto s = decodeGridOffset(step.optionsJson);
		addDriveInt(out, step, "cols", s.cols);
		addDriveInt(out, step, "rows", s.rows);
		addDriveFloat(out, step, "offsetX", s.offsetX);
		addDriveFloat(out, step, "offsetY", s.offsetY);
	} else if (id == kPixelFxBulge || id == kPixelFxDrawBulge) {
		const auto s = decodeBulge(step.optionsJson);
		addDriveFloat(out, step, "amount", s.amount);
		addDriveFloat(out, step, "skewX", s.skewX);
		addDriveFloat(out, step, "skewY", s.skewY);
		addDriveInt(out, step, "curveXPreset", static_cast<int>(s.curveX.preset));
		addDriveInt(out, step, "curveYPreset", static_cast<int>(s.curveY.preset));
	} else if (id == kPixelFxDots) {
		const auto s = decodeDots(step.optionsJson);
		addDriveInt(out, step, "countX", s.countX);
		addDriveInt(out, step, "countY", s.countY);
		addDriveFloat(out, step, "diameter", s.diameter);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "dot", "dotR", "dotG", "dotB", s.dotR, s.dotG, s.dotB);
	} else if (id == kPixelFxStripes) {
		const auto s = decodeStripes(step.optionsJson);
		addDriveInt(out, step, "count", s.count);
		addDriveBool(out, step, "horizontal", s.horizontal);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "stripe", "stripeR", "stripeG", "stripeB", s.stripeR, s.stripeG,
					  s.stripeB);
	} else if (id == kPixelFxGradient) {
		const auto s = decodeGradient(step.optionsJson);
		addDriveInt(out, step, "kind", s.kind);
		addDriveColor(out, step, "color0", "r0", "g0", "b0", s.r0, s.g0, s.b0);
		addDriveColor(out, step, "color1", "r1", "g1", "b1", s.r1, s.g1, s.b1);
		addDriveColor(out, step, "color2", "r2", "g2", "b2", s.r2, s.g2, s.b2);
		addDriveColor(out, step, "color3", "r3", "g3", "b3", s.r3, s.g3, s.b3);
		addDriveBool(out, step, "horizontal", s.horizontal);
		addDriveFloat(out, step, "angle", s.angle);
		addDriveFloat(out, step, "centerX", s.centerX);
		addDriveFloat(out, step, "centerY", s.centerY);
		addDriveFloat(out, step, "scale", s.scale);
		addDriveFloat(out, step, "repeat", s.repeat);
		addDriveFloat(out, step, "phase", s.phase);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveFloat(out, step, "warp", s.warp);
		addDriveFloat(out, step, "warpScale", s.warpScale);
		addDriveFloat(out, step, "gamma", s.gamma);
		addDriveFloat(out, step, "mid", s.mid);
		addDriveFloat(out, step, "hueSpin", s.hueSpin);
		addDriveBool(out, step, "mirror", s.mirror);
	} else if (id == kPixelFxCheckerboard) {
		const auto s = decodeCheckerboard(step.optionsJson);
		addDriveInt(out, step, "cellsX", s.cellsX);
		addDriveInt(out, step, "cellsY", s.cellsY);
		addDriveColor(out, step, "colorA", "aR", "aG", "aB", s.aR, s.aG, s.aB);
		addDriveColor(out, step, "colorB", "bR", "bG", "bB", s.bR, s.bG, s.bB);
	} else if (id == kPixelFxWaveform) {
		const auto s = decodeWaveform(step.optionsJson);
		addDriveInt(out, step, "waveX", s.waveX);
		addDriveInt(out, step, "waveY", s.waveY);
		addDriveFloat(out, step, "freqX", s.freqX);
		addDriveFloat(out, step, "freqY", s.freqY);
		addDriveFloat(out, step, "phaseX", s.phaseX);
		addDriveFloat(out, step, "phaseY", s.phaseY);
		addDriveFloat(out, step, "ampX", s.ampX);
		addDriveFloat(out, step, "ampY", s.ampY);
		addDriveInt(out, step, "combine", s.combine);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
	} else if (id == kPixelFxPlasma) {
		const auto s = decodePlasma(step.optionsJson);
		addDriveFloat(out, step, "scale", s.scale);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveFloat(out, step, "contrast", s.contrast);
		addDriveFloat(out, step, "rBias", s.rBias);
		addDriveFloat(out, step, "gBias", s.gBias);
		addDriveFloat(out, step, "bBias", s.bBias);
	} else if (id == kPixelFxHyperdim) {
		const auto s = decodeHyperdim(step.optionsJson);
		addDriveInt(out, step, "creature", s.creature);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveFloat(out, step, "slice", s.slice);
		addDriveFloat(out, step, "a", s.a);
		addDriveFloat(out, step, "b", s.b);
		addDriveFloat(out, step, "c", s.c);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "tilt", s.tilt);
		addDriveFloat(out, step, "zoom", s.zoom);
		addDriveInt(out, step, "detail", s.detail);
		addDriveFloat(out, step, "audio", s.audio);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveFloat(out, step, "bgA", s.bgA);
	} else if (id == kPixelFxCells) {
		const auto s = decodeCells(step.optionsJson);
		addDriveFloat(out, step, "scale", s.scale);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveFloat(out, step, "jitter", s.jitter);
		addDriveFloat(out, step, "edge", s.edge);
		addDriveFloat(out, step, "radius", s.radius);
		addDriveFloat(out, step, "falloff", s.falloff);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
		addDriveColor(out, step, "edgeCol", "edgeR", "edgeG", "edgeB", s.edgeR, s.edgeG, s.edgeB);
	} else if (id == kPixelFxLissajous) {
		const auto s = decodeLissajous(step.optionsJson);
		addDriveFloat(out, step, "freqX", s.freqX);
		addDriveFloat(out, step, "freqY", s.freqY);
		addDriveFloat(out, step, "phase", s.phase);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
	} else if (id == kPixelFxText) {
		const auto s = decodeTextGen(step.optionsJson);
		addDriveFloat(out, step, "fontSize", s.fontSize);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveBool(out, step, "filled", s.filled);
		addDriveBool(out, step, "handles", s.handles);
		addDriveFloat(out, step, "handleSize", s.handleSize);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
		TextFontAxis info[24];
		int n = 0;
		if (auto inspect = textFontInspect()) {
			const char* font = s.font.empty() ? "InterVariable.ttf" : s.font.c_str();
			n = inspect(font, info, 24);
		}
		if (n > 0) {
			for (int i = 0; i < n; ++i) {
				float v = info[i].def;
				for (const auto& ax : s.axes) {
					if (ax.tag == info[i].tag) {
						v = ax.value;
						break;
					}
				}
				addDriveFloat(out, step, info[i].tag, v);
			}
		} else {
			for (const auto& ax : s.axes) {
				if (ax.tag.size() == 4) {
					addDriveFloat(out, step, ax.tag.c_str(), ax.value);
				}
			}
		}
	} else if (id == kPixelFxRasterBars) {
		const auto s = decodeRasterBars(step.optionsJson);
		addDriveInt(out, step, "count", s.count);
		addDriveFloat(out, step, "speed", s.speed);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveBool(out, step, "horizontal", s.horizontal);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "bar", "barR", "barG", "barB", s.barR, s.barG, s.barB);
	} else if (id == kPixelFxColorOsc) {
		const auto s = decodeColorOsc(step.optionsJson);
		addDriveFloat(out, step, "rateR", s.rateR);
		addDriveFloat(out, step, "rateG", s.rateG);
		addDriveFloat(out, step, "rateB", s.rateB);
		addDriveFloat(out, step, "phaseR", s.phaseR);
		addDriveFloat(out, step, "phaseG", s.phaseG);
		addDriveFloat(out, step, "phaseB", s.phaseB);
		addDriveFloat(out, step, "amp", s.amp);
		addDriveFloat(out, step, "lift", s.lift);
	} else if (id == kPixelFxDualOsc) {
		const auto s = decodeDualOsc(step.optionsJson);
		addDriveInt(out, step, "shapeA", s.shapeA);
		addDriveInt(out, step, "shapeB", s.shapeB);
		addDriveFloat(out, step, "freqA", s.freqA);
		addDriveFloat(out, step, "freqB", s.freqB);
		addDriveFloat(out, step, "rotationA", s.rotationA);
		addDriveFloat(out, step, "rotationB", s.rotationB);
		addDriveFloat(out, step, "polarA", s.polarA);
		addDriveFloat(out, step, "polarB", s.polarB);
		addDriveFloat(out, step, "scrollA", s.scrollA);
		addDriveFloat(out, step, "scrollB", s.scrollB);
		addDriveFloat(out, step, "fractalA", s.fractalA);
		addDriveFloat(out, step, "fractalB", s.fractalB);
		addDriveFloat(out, step, "fractalAxisA", s.fractalAxisA);
		addDriveFloat(out, step, "fractalAxisB", s.fractalAxisB);
		addDriveFloat(out, step, "modRateA", s.modRateA);
		addDriveFloat(out, step, "modRateB", s.modRateB);
		addDriveFloat(out, step, "modScrollA", s.modScrollA);
		addDriveFloat(out, step, "modScrollB", s.modScrollB);
		addDriveFloat(out, step, "modRotationA", s.modRotationA);
		addDriveFloat(out, step, "modRotationB", s.modRotationB);
		addDriveFloat(out, step, "modPolarA", s.modPolarA);
		addDriveFloat(out, step, "modPolarB", s.modPolarB);
		addDriveFloat(out, step, "modFractalAxisA", s.modFractalAxisA);
		addDriveFloat(out, step, "modFractalAxisB", s.modFractalAxisB);
		addDriveFloat(out, step, "gainA", s.gainA);
		addDriveFloat(out, step, "gainB", s.gainB);
		addDriveFloat(out, step, "keyLoA", s.keyLoA);
		addDriveFloat(out, step, "keyHiA", s.keyHiA);
		addDriveFloat(out, step, "keyLoB", s.keyLoB);
		addDriveFloat(out, step, "keyHiB", s.keyHiB);
		addDriveFloat(out, step, "cropXA", s.cropXA);
		addDriveFloat(out, step, "cropYA", s.cropYA);
		addDriveFloat(out, step, "cropXB", s.cropXB);
		addDriveFloat(out, step, "cropYB", s.cropYB);
		addDriveFloat(out, step, "stretchXA", s.stretchXA);
		addDriveFloat(out, step, "stretchYA", s.stretchYA);
		addDriveFloat(out, step, "stretchXB", s.stretchXB);
		addDriveFloat(out, step, "stretchYB", s.stretchYB);
		addDriveInt(out, step, "sidesA", s.sidesA);
		addDriveInt(out, step, "sidesB", s.sidesB);
		addDriveInt(out, step, "shapeC", s.shapeC);
		addDriveInt(out, step, "shapeD", s.shapeD);
		addDriveFloat(out, step, "freqC", s.freqC);
		addDriveFloat(out, step, "freqD", s.freqD);
		addDriveFloat(out, step, "rotationC", s.rotationC);
		addDriveFloat(out, step, "rotationD", s.rotationD);
		addDriveFloat(out, step, "polarC", s.polarC);
		addDriveFloat(out, step, "polarD", s.polarD);
		addDriveFloat(out, step, "scrollC", s.scrollC);
		addDriveFloat(out, step, "scrollD", s.scrollD);
		addDriveFloat(out, step, "fractalC", s.fractalC);
		addDriveFloat(out, step, "fractalD", s.fractalD);
		addDriveFloat(out, step, "fractalAxisC", s.fractalAxisC);
		addDriveFloat(out, step, "fractalAxisD", s.fractalAxisD);
		addDriveFloat(out, step, "modRateC", s.modRateC);
		addDriveFloat(out, step, "modRateD", s.modRateD);
		addDriveFloat(out, step, "modScrollC", s.modScrollC);
		addDriveFloat(out, step, "modScrollD", s.modScrollD);
		addDriveFloat(out, step, "modRotationC", s.modRotationC);
		addDriveFloat(out, step, "modRotationD", s.modRotationD);
		addDriveFloat(out, step, "modPolarC", s.modPolarC);
		addDriveFloat(out, step, "modPolarD", s.modPolarD);
		addDriveFloat(out, step, "modFractalAxisC", s.modFractalAxisC);
		addDriveFloat(out, step, "modFractalAxisD", s.modFractalAxisD);
		addDriveFloat(out, step, "gainC", s.gainC);
		addDriveFloat(out, step, "gainD", s.gainD);
		addDriveFloat(out, step, "keyLoC", s.keyLoC);
		addDriveFloat(out, step, "keyHiC", s.keyHiC);
		addDriveFloat(out, step, "keyLoD", s.keyLoD);
		addDriveFloat(out, step, "keyHiD", s.keyHiD);
		addDriveFloat(out, step, "cropXC", s.cropXC);
		addDriveFloat(out, step, "cropYC", s.cropYC);
		addDriveFloat(out, step, "cropXD", s.cropXD);
		addDriveFloat(out, step, "cropYD", s.cropYD);
		addDriveFloat(out, step, "stretchXC", s.stretchXC);
		addDriveFloat(out, step, "stretchYC", s.stretchYC);
		addDriveFloat(out, step, "stretchXD", s.stretchXD);
		addDriveFloat(out, step, "stretchYD", s.stretchYD);
		addDriveInt(out, step, "sidesC", s.sidesC);
		addDriveInt(out, step, "sidesD", s.sidesD);
		addDriveBool(out, step, "enabledA", s.enabledA);
		addDriveBool(out, step, "enabledB", s.enabledB);
		addDriveBool(out, step, "enabledC", s.enabledC);
		addDriveBool(out, step, "rgb", s.rgb);
		addDriveInt(out, step, "combine", s.combine);
		addDriveFloat(out, step, "mix", s.mix);
		addDriveFloat(out, step, "mixC", s.mixC);
		addDriveFloat(out, step, "mixD", s.mixD);
		addDriveFloat(out, step, "timeSpeed", s.timeSpeed);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveColor(out, step, "fg", "fgR", "fgG", "fgB", s.fgR, s.fgG, s.fgB);
	} else if (id == kPixelFxLights) {
		const auto s = decodeLights(step.optionsJson);
		addDriveInt(out, step, "kind", s.kind);
		addDriveInt(out, step, "count", s.count);
		addDriveFloat(out, step, "spin", s.spin);
		addDriveFloat(out, step, "spread", s.spread);
		addDriveFloat(out, step, "reach", s.reach);
		addDriveFloat(out, step, "softness", s.softness);
		addDriveFloat(out, step, "intensity", s.intensity);
		addDriveFloat(out, step, "hue", s.hue);
		addDriveFloat(out, step, "hueSpread", s.hueSpread);
		addDriveFloat(out, step, "originX", s.originX);
		addDriveFloat(out, step, "originY", s.originY);
		addDriveFloat(out, step, "core", s.core);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
	} else if (id == kPixelFxShape3d) {
		const auto s = decodeShape3d(step.optionsJson);
		addDriveInt(out, step, "shape", s.shape);
		addDriveInt(out, step, "stripStyle", s.stripStyle);
		addDriveFloat(out, step, "rotX", s.rotX);
		addDriveFloat(out, step, "rotY", s.rotY);
		addDriveFloat(out, step, "rotZ", s.rotZ);
		addDriveFloat(out, step, "spinSpeed", s.spinSpeed);
		addDriveFloat(out, step, "camDist", s.camDist);
		addDriveFloat(out, step, "fovDeg", s.fovDeg);
		addDriveFloat(out, step, "size", s.size);
		addDriveFloat(out, step, "radius", s.radius);
		addDriveFloat(out, step, "thickness", s.thickness);
		addDriveFloat(out, step, "twist", s.twist);
		addDriveFloat(out, step, "turns", s.turns);
		addDriveFloat(out, step, "segments", s.segments);
		addDriveFloat(out, step, "dimension", s.dimension);
		addDriveColor(out, step, "albedo", "albedoR", "albedoG", "albedoB", s.albedoR, s.albedoG,
					  s.albedoB);
		addDriveColor(out, step, "albedo2", "albedo2R", "albedo2G", "albedo2B", s.albedo2R,
					  s.albedo2G, s.albedo2B);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveFloat(out, step, "bgA", s.bgA);
		addDriveFloat(out, step, "lightX", s.lightX);
		addDriveFloat(out, step, "lightY", s.lightY);
		addDriveFloat(out, step, "lightZ", s.lightZ);
		addDriveFloat(out, step, "lightSpin", s.lightSpin);
		addDriveFloat(out, step, "ambient", s.ambient);
		addDriveFloat(out, step, "specPower", s.specPower);
		addDriveInt(out, step, "marchSteps", s.marchSteps);
		addDriveFloat(out, step, "overstep", s.overstep);
		addDriveBool(out, step, "warpCorrect", s.warpCorrect);
		addDriveInt(out, step, "shade", s.shade);
		addDriveFloat(out, step, "lineWidth", s.lineWidth);
		addDriveInt(out, step, "toonBands", s.toonBands);
		addDriveFloat(out, step, "wireUv", s.wireUv);
		addDriveInt(out, step, "texMode", s.texMode);
		addDriveFloat(out, step, "texScaleU", s.texScaleU);
		addDriveFloat(out, step, "texScaleV", s.texScaleV);
		addDriveFloat(out, step, "texScrollU", s.texScrollU);
		addDriveFloat(out, step, "texScrollV", s.texScrollV);
		addDriveFloat(out, step, "texMix", s.texMix);
	} else if (id == kPixelFxObj) {
		const auto s = decodeObjGen(step.optionsJson);
		addDriveFloat(out, step, "rotX", s.rotX);
		addDriveFloat(out, step, "rotY", s.rotY);
		addDriveFloat(out, step, "rotZ", s.rotZ);
		addDriveFloat(out, step, "spinSpeed", s.spinSpeed);
		addDriveFloat(out, step, "size", s.size);
		addDriveFloat(out, step, "skewX", s.skewX);
		addDriveFloat(out, step, "skewY", s.skewY);
		addDriveFloat(out, step, "camDist", s.camDist);
		addDriveFloat(out, step, "fovDeg", s.fovDeg);
		addDriveColor(out, step, "albedo", "albedoR", "albedoG", "albedoB", s.albedoR, s.albedoG,
					  s.albedoB);
		addDriveColor(out, step, "bg", "bgR", "bgG", "bgB", s.bgR, s.bgG, s.bgB);
		addDriveFloat(out, step, "bgA", s.bgA);
		addDriveFloat(out, step, "lightX", s.lightX);
		addDriveFloat(out, step, "lightY", s.lightY);
		addDriveFloat(out, step, "lightZ", s.lightZ);
		addDriveFloat(out, step, "lightSpin", s.lightSpin);
		addDriveFloat(out, step, "ambient", s.ambient);
		addDriveFloat(out, step, "specPower", s.specPower);
	} else if (id == kPixelFxVideo) {
		const auto s = decodeVideoGen(step.optionsJson);
		addDriveFloat(out, step, "time", s.time);
		addDriveFloat(out, step, "rate", s.rate);
		addDriveFloat(out, step, "inSec", s.inSec);
		addDriveFloat(out, step, "outSec", s.outSec);
		addDriveBool(out, step, "playing", s.playing);
		addDriveBool(out, step, "loop", s.loop);
	} else if (id == kPixelFxIsf) {
		const json& j = liveOptions(step);
		if (j.contains("meta") && j["meta"].is_array()) {
			for (const auto& m : j["meta"]) {
				const std::string name = m.value("name", "");
				const std::string type = m.value("type", "float");
				if (name.empty()) {
					continue;
				}
				if (type == "bool" || type == "event") {
					addDriveBool(out, step, name.c_str(), j.value(name, false));
				} else if (type == "long") {
					addDriveInt(out, step, name.c_str(), j.value(name, 0));
				} else if (type == "color") {
					addDriveColor(out, step, name.c_str(), (name + "R").c_str(),
								  (name + "G").c_str(), (name + "B").c_str(),
								  j.value(name + "R", 1.f), j.value(name + "G", 1.f),
								  j.value(name + "B", 1.f));
				} else if (type == "point2D") {
					addDriveFloat(out, step, (name + "X").c_str(), j.value(name + "X", 0.f));
					addDriveFloat(out, step, (name + "Y").c_str(), j.value(name + "Y", 0.f));
				} else {
					addDriveFloat(out, step, name.c_str(), j.value(name, 0.f));
				}
			}
		}
	}
}

} // namespace

void pullEffectDriveSlots(ecs::CPixelEffectChain& chain) {
	chain.ensureStepIds();
	std::vector<ecs::PixelDriveSlot> next;
	next.reserve(chain.steps.size() * 4);
	for (auto& step : chain.steps) {
		ensureStepOptions(step);
		appendDriveSlotsForStep(step, next);
	}
	chain.driveSlots = std::move(next);
	rigkit::ecs::invalidateEntityPropertyCache();
}

bool flushEffectDriveSlots(ecs::CPixelEffectChain& chain) {
	bool changed = false;
	for (auto& step : chain.steps) {
		const json* j = &liveOptions(step);
		bool stepChanged = false;
		auto mut = [&]() -> json& {
			json& m = mutableLiveOptions(step);
			j = &m;
			return m;
		};
		for (const auto& slot : chain.driveSlots) {
			if (slot.stepId != step.id) {
				continue;
			}
			// Step-level field: writes step.opacity directly, never optionsJson.
			if (slot.key == "opacity") {
				if (slot.type == EPT_FLOAT && std::abs(slot.f - slot.baseF) > 1e-5f &&
					std::abs(step.opacity - slot.f) > 1e-5f) {
					step.opacity = std::clamp(slot.f, 0.f, 1.f);
					changed = true;
				}
				continue;
			}
			// Only a slot a modulator moved off its pull-time baseline has anything to
			// say. Backfilling untouched keys would fight any encoder that does not
			// round-trip them and would re-dirty the document every frame.
			if (slot.type == EPT_FLOAT || slot.type == EPT_DOUBLE) {
				if (std::abs(slot.f - slot.baseF) <= 1e-5f) {
					continue;
				}
				const float prev = j->value(slot.key, slot.f);
				if (!j->contains(slot.key) || std::abs(prev - slot.f) > 1e-5f) {
					mut()[slot.key] = slot.f;
					stepChanged = true;
				}
			} else if (slot.type == EPT_INT || slot.type == EPT_UINT) {
				if (slot.i == slot.baseI) {
					continue;
				}
				const int prev = j->value(slot.key, slot.i);
				if (!j->contains(slot.key) || prev != slot.i) {
					mut()[slot.key] = slot.i;
					stepChanged = true;
				}
			} else if (slot.type == EPT_BOOL) {
				if (slot.b == slot.baseB) {
					continue;
				}
				const bool prev = j->value(slot.key, slot.b);
				if (!j->contains(slot.key) || prev != slot.b) {
					mut()[slot.key] = slot.b;
					stepChanged = true;
				}
			}
		}
		if (stepChanged) {
			// ISF embeds the shader source in optionsJson; skip dump() every
			// frame and leave the live object dirty until save.
			if (!j->contains("source") && step.optionsJson.size() <= 4096) {
				storeOptions(step, *j);
			}
			changed = true;
		}
	}
	return changed;
}

} // namespace pixel
} // namespace rigkit

namespace rigkit {
namespace ecs {

void CPixelEffectChain::ensureStepIds() {
	for (auto& step : steps) {
		if (step.id == 0) {
			step.id = nextId++;
		} else if (step.id >= nextId) {
			nextId = step.id + 1;
		}
	}
}

void CPixelEffectChain::ensureStarterDefaults() {
	if (!steps.empty()) {
		return;
	}
	steps.push_back(pixel::makeEffectStep(PixelEffectPhase::Generate, kPixelFxDots, true));
	steps.push_back(pixel::makeEffectStep(PixelEffectPhase::Image, kPixelFxDither, true));
	steps.push_back(pixel::makeEffectStep(PixelEffectPhase::Draw, kPixelFxPixelate, true));
	ensureStepIds();
}

} // namespace ecs
} // namespace rigkit
