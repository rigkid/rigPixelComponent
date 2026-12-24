#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/json.h"
#include "core/pack/MPack.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/CCurve.h"
#include "packs/rigComponent/src/CRenderBlend.h"
#include "packs/rigComponent/src/CSelection.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigPixelComponent/src/BrushDefaults.h"
#include "packs/rigPixelComponent/src/CPixelAdjustment.h"
#include "packs/rigPixelComponent/src/CPixelBrush.h"
#include "packs/rigPixelComponent/src/CPixelCanvas.h"
#include "packs/rigPixelComponent/src/CPixelColorSelect.h"
#include "packs/rigPixelComponent/src/CPixelEffectChain.h"
#include "packs/rigPixelComponent/src/CPixelLayer.h"
#include "packs/rigPixelComponent/src/CPixelLayerEffects.h"
#include "packs/rigPixelComponent/src/CPixelMaskPath.h"
#include "packs/rigPixelComponent/src/CPixelPages.h"
#include "packs/rigPixelComponent/src/CPixelWarpGrid.h"
#include "packs/rigPixelComponent/src/PixelEffectRegistry.h"
#include "packs/rigPixelComponent/src/PixelFormatRegistry.h"
#include "packs/rigPixelComponent/src/PixelWarpGrid.h"
#include "packs/rigPixelComponent/src/rigPixelComponent.h"
#include "packs/rigSystems/src/rigSystems.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

// This example never links an effect pack. The chain steps are generic (effectId plus
// hand-written optionsJson) and the demo codecs below stand in for what rigPixelFx files.
using json = rigkit::json;

constexpr const char* kFxGradient = "gradient";
constexpr const char* kFxOklab = "oklab";
constexpr const char* kFxPixelate = "pixelate";

void selectEntity(rigkit::MEcs& ecs, entt::entity target) {
	for (auto e : ecs.view<rigkit::ecs::CSelection>()) {
		ecs.getComponent<rigkit::ecs::CSelection>(e).isSelected = (e == target);
	}
	if (target == entt::null || !ecs.registry().valid(target)) {
		return;
	}
	if (!ecs.hasComponent<rigkit::ecs::CSelection>(target)) {
		rigkit::ecs::CSelection sel;
		sel.isSelected = true;
		ecs.addComponent<rigkit::ecs::CSelection>(target, sel);
	} else {
		ecs.getComponent<rigkit::ecs::CSelection>(target).isSelected = true;
	}
}

entt::entity selectedEntity(rigkit::MEcs& ecs) {
	for (auto e : ecs.view<rigkit::ecs::CSelection>()) {
		if (ecs.getComponent<rigkit::ecs::CSelection>(e).isSelected && ecs.registry().valid(e)) {
			return e;
		}
	}
	return entt::null;
}

struct SceneGrade {
	bool genEnabled = true;
	bool imgEnabled = true;
	float imgOpacity = 1.f;
	bool drawPixelateEnabled = true;
	bool baseVisible = true;
	float baseOpacity = 1.f;
	bool cmyk = false;
	float canvasAspect = 16.f / 9.f;
	ImU32 bgCol = IM_COL32(20, 22, 28, 255);
	const rigkit::ecs::CPixelLayer* gradeLayer = nullptr;
	const rigkit::ecs::CPixelAdjustment* gradeAdj = nullptr;
	const rigkit::ecs::CPixelLayer* paintLayer = nullptr;
	const rigkit::ecs::CPixelLayerEffects* paintFx = nullptr;
};

SceneGrade readSceneGrade(rigkit::MEcs& ecs) {
	SceneGrade sg;
	const auto canvasEnt = ecs.findEntity("pixel-canvas");
	if (canvasEnt != entt::null) {
		if (ecs.hasComponent<rigkit::ecs::CPixelCanvas>(canvasEnt)) {
			const auto& c = ecs.getComponent<rigkit::ecs::CPixelCanvas>(canvasEnt);
			sg.cmyk = c.isCmyk();
			sg.canvasAspect =
				(c.width > 0 && c.height > 0)
					? std::clamp(static_cast<float>(c.width) / static_cast<float>(c.height), 0.4f,
								 2.5f)
					: (16.f / 9.f);
			sg.bgCol = ImGui::ColorConvertFloat4ToU32(ImVec4(std::clamp(c.bgR, 0.f, 1.f),
															 std::clamp(c.bgG, 0.f, 1.f),
															 std::clamp(c.bgB, 0.f, 1.f), 1.f));
		}
		if (ecs.hasComponent<rigkit::ecs::CPixelEffectChain>(canvasEnt)) {
			const auto& chain = ecs.getComponent<rigkit::ecs::CPixelEffectChain>(canvasEnt);
			for (const auto& step : chain.steps) {
				if (step.effectId == kFxGradient) {
					sg.genEnabled = step.enabled;
				} else if (step.effectId == kFxOklab) {
					sg.imgEnabled = step.enabled;
					sg.imgOpacity = std::clamp(step.opacity, 0.f, 1.f);
				} else if (step.effectId == kFxPixelate) {
					sg.drawPixelateEnabled = step.enabled;
				}
			}
		}
	}
	const auto baseEnt = ecs.findEntity("layer-base");
	if (baseEnt != entt::null && ecs.hasComponent<rigkit::ecs::CPixelLayer>(baseEnt)) {
		const auto& l = ecs.getComponent<rigkit::ecs::CPixelLayer>(baseEnt);
		sg.baseVisible = l.visible;
		sg.baseOpacity = std::clamp(l.opacity, 0.f, 1.f);
	}
	const auto gradeEnt = ecs.findEntity("layer-grade");
	if (gradeEnt != entt::null && ecs.hasComponent<rigkit::ecs::CPixelLayer>(gradeEnt)) {
		sg.gradeLayer = &ecs.getComponent<rigkit::ecs::CPixelLayer>(gradeEnt);
		if (ecs.hasComponent<rigkit::ecs::CPixelAdjustment>(gradeEnt)) {
			sg.gradeAdj = &ecs.getComponent<rigkit::ecs::CPixelAdjustment>(gradeEnt);
		}
	}
	const auto paintEnt = ecs.findEntity("layer-paint");
	if (paintEnt != entt::null && ecs.hasComponent<rigkit::ecs::CPixelLayer>(paintEnt)) {
		sg.paintLayer = &ecs.getComponent<rigkit::ecs::CPixelLayer>(paintEnt);
		if (ecs.hasComponent<rigkit::ecs::CPixelLayerEffects>(paintEnt)) {
			sg.paintFx = &ecs.getComponent<rigkit::ecs::CPixelLayerEffects>(paintEnt);
		}
	}
	return sg;
}

void rotateHue(float& r, float& g, float& b, float deg) {
	if (std::fabs(deg) < 1e-3f) {
		return;
	}
	const float a = deg * 0.01745329252f;
	const float c = std::cos(a);
	const float s = std::sin(a);
	const float nr = (0.213f + c * 0.787f - s * 0.213f) * r +
					 (0.715f - c * 0.715f - s * 0.715f) * g +
					 (0.072f - c * 0.072f + s * 0.928f) * b;
	const float ng = (0.213f - c * 0.213f + s * 0.143f) * r +
					 (0.715f + c * 0.285f + s * 0.140f) * g +
					 (0.072f - c * 0.072f - s * 0.283f) * b;
	const float nb = (0.213f - c * 0.213f - s * 0.787f) * r +
					 (0.715f - c * 0.715f + s * 0.715f) * g +
					 (0.072f + c * 0.928f + s * 0.072f) * b;
	r = std::clamp(nr, 0.f, 1.f);
	g = std::clamp(ng, 0.f, 1.f);
	b = std::clamp(nb, 0.f, 1.f);
}

ImU32 sampleSceneColor(const SceneGrade& sg, float u, float v, float checkerBoost) {
	u = std::clamp(u, 0.f, 1.f);
	v = std::clamp(v, 0.f, 1.f);

	float r = 0.25f + 0.55f * u;
	float g = 0.25f + 0.55f * u;
	float b = 0.28f + 0.52f * u;

	if (sg.genEnabled) {
		// Base linear two-corner diagonal ramp before OKLab grading.
		const float baseR = 0.18f + 0.62f * v;
		const float baseG = 0.24f + 0.44f * u;
		const float baseB = 0.48f - 0.18f * v + 0.24f * u;
		r = baseR;
		g = baseG;
		b = baseB;
	}

	if (sg.imgEnabled && sg.imgOpacity > 0.f) {
		// Warm sunset-to-teal OKLab-style four-corner field.
		const float tlR = 0.14f, tlG = 0.24f, tlB = 0.54f;
		const float trR = 0.14f, trG = 0.72f, trB = 0.78f;
		const float blR = 0.78f, blG = 0.24f, blB = 0.34f;
		const float brR = 0.96f, brG = 0.68f, brB = 0.24f;
		const float palR = (tlR + (trR - tlR) * u) * (1.f - v) + (blR + (brR - blR) * u) * v;
		const float palG = (tlG + (trG - tlG) * u) * (1.f - v) + (blG + (brG - blG) * u) * v;
		const float palB = (tlB + (trB - tlB) * u) * (1.f - v) + (blB + (brB - blB) * u) * v;
		const float w = sg.imgOpacity;
		r = r * (1.f - w) + palR * w;
		g = g * (1.f - w) + palG * w;
		b = b * (1.f - w) + palB * w;
	}

	// Apply live Tone Grade adjustment layer when visible.
	if (sg.gradeLayer && sg.gradeLayer->visible && sg.gradeAdj) {
		const auto& adj = *sg.gradeAdj;
		const float w = std::clamp(sg.gradeLayer->opacity, 0.f, 1.f);
		float ar = r, ag = g, ab = b;
		const auto kind = static_cast<rigkit::ecs::PixelAdjustmentKind>(adj.kind);
		if (kind == rigkit::ecs::PixelAdjustmentKind::Curves) {
			ar = rigkit::curve::eval(adj.master, ar);
			ag = rigkit::curve::eval(adj.master, ag);
			ab = rigkit::curve::eval(adj.master, ab);
			ar = std::clamp((ar - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f);
			ag = std::clamp((ag - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f);
			ab = std::clamp((ab - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f);
		} else if (kind == rigkit::ecs::PixelAdjustmentKind::Levels) {
			const float span = std::max(1e-4f, adj.inWhite - adj.inBlack);
			const float invG = 1.f / std::max(0.05f, adj.inGamma);
			auto remap = [&](float ch) {
				const float t = std::clamp((ch - adj.inBlack) / span, 0.f, 1.f);
				return std::clamp(adj.outBlack + std::pow(t, invG) * (adj.outWhite - adj.outBlack),
								  0.f, 1.f);
			};
			ar = remap(ar);
			ag = remap(ag);
			ab = remap(ab);
		} else if (kind == rigkit::ecs::PixelAdjustmentKind::BrightnessContrast) {
			const float invG = 1.f / std::max(0.05f, adj.gamma);
			ar = std::pow(std::clamp((ar - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f),
						  invG);
			ag = std::pow(std::clamp((ag - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f),
						  invG);
			ab = std::pow(std::clamp((ab - 0.5f) * adj.contrast + 0.5f + adj.brightness, 0.f, 1.f),
						  invG);
			const float l = 0.299f * ar + 0.587f * ag + 0.114f * ab;
			ar = std::clamp(l + (ar - l) * adj.saturation, 0.f, 1.f);
			ag = std::clamp(l + (ag - l) * adj.saturation, 0.f, 1.f);
			ab = std::clamp(l + (ab - l) * adj.saturation, 0.f, 1.f);
		} else if (kind == rigkit::ecs::PixelAdjustmentKind::HueSaturation) {
			rotateHue(ar, ag, ab, adj.hue);
			const float l = 0.299f * ar + 0.587f * ag + 0.114f * ab;
			ar = std::clamp(l + (ar - l) * adj.hslSaturation + adj.lightness, 0.f, 1.f);
			ag = std::clamp(l + (ag - l) * adj.hslSaturation + adj.lightness, 0.f, 1.f);
			ab = std::clamp(l + (ab - l) * adj.hslSaturation + adj.lightness, 0.f, 1.f);
		}
		r = r * (1.f - w) + ar * w;
		g = g * (1.f - w) + ag * w;
		b = b * (1.f - w) + ab * w;
	}

	// Optional Color Overlay from Ink Overprint layer effects.
	if (sg.paintLayer && sg.paintLayer->visible && sg.paintFx && sg.paintFx->colorOverlay) {
		const float ow = std::clamp(sg.paintFx->overlayOpacity * sg.paintLayer->opacity, 0.f, 1.f);
		r = r * (1.f - ow) + std::clamp(sg.paintFx->overlayR, 0.f, 1.f) * ow;
		g = g * (1.f - ow) + std::clamp(sg.paintFx->overlayG, 0.f, 1.f) * ow;
		b = b * (1.f - ow) + std::clamp(sg.paintFx->overlayB, 0.f, 1.f) * ow;
	}

	// Simulate slightly softer CMYK press gamut when Color Mode is CMYK.
	if (sg.cmyk) {
		const float l = 0.299f * r + 0.587f * g + 0.114f * b;
		r = l + (r - l) * 0.72f;
		g = l + (g - l) * 0.72f;
		b = l + (b - l) * 0.72f;
	}

	r = std::clamp(r * checkerBoost, 0.f, 1.f);
	g = std::clamp(g * checkerBoost, 0.f, 1.f);
	b = std::clamp(b * checkerBoost, 0.f, 1.f);
	const float alpha = sg.baseVisible ? sg.baseOpacity : 0.14f;
	return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, alpha));
}

void drawBrushDab(ImDrawList* dl, ImVec2 center, float radius, float r, float g, float b,
				  float opacity, float hardness) {
	constexpr int kRings = 6;
	const float soft = std::max(0.08f, 1.f - std::clamp(hardness, 0.f, 1.f));
	for (int k = kRings; k >= 1; --k) {
		const float frac = static_cast<float>(k) / static_cast<float>(kRings);
		const float falloff = std::clamp((1.f - frac) / soft, 0.f, 1.f);
		const float alpha = std::clamp(opacity, 0.f, 1.f) * (0.14f + 0.86f * falloff) * 0.45f;
		const ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, alpha));
		dl->AddCircleFilled(center, std::max(1.5f, radius * frac), col, 20);
	}
}

void seedCurvedWarp(rigkit::ecs::CPixelWarpGrid& g) {
	rigkit::pixel::warpFromRect(g, 0.08f, 0.11f, 0.84f, 0.78f);
	rigkit::pixel::warpInsertDivide(g, true, 0, 0.5f);
	rigkit::pixel::warpInsertDivide(g, false, 0, 0.5f);

	// Arch top and bottom edges slightly so bicubic curvature reads immediately.
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 0, 0))].x = 0.12f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 0, 0))].y = 0.16f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 1, 0))].y = 0.06f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 2, 0))].x = 0.90f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 2, 0))].y = 0.14f;

	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 1, 1))].x = 0.53f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 1, 1))].y = 0.45f;

	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 0, 2))].x = 0.07f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 0, 2))].y = 0.84f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 1, 2))].y = 0.93f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 2, 2))].x = 0.92f;
	g.anchors[static_cast<size_t>(rigkit::pixel::warpAt(g, 2, 2))].y = 0.86f;

	rigkit::pixel::warpParkHandles(g);
	// Pull top/bottom horizontal handles into a smooth arch.
	auto& topL = g.hSpans[static_cast<size_t>(rigkit::pixel::warpHSpanAt(g, 0, 0))];
	topL.outY -= 0.05f;
	topL.inY -= 0.03f;
	auto& topR = g.hSpans[static_cast<size_t>(rigkit::pixel::warpHSpanAt(g, 1, 0))];
	topR.outY -= 0.03f;
	topR.inY -= 0.05f;
	auto& botL = g.hSpans[static_cast<size_t>(rigkit::pixel::warpHSpanAt(g, 0, 2))];
	botL.outY += 0.05f;
	botL.inY += 0.02f;
	auto& botR = g.hSpans[static_cast<size_t>(rigkit::pixel::warpHSpanAt(g, 1, 2))];
	botR.outY += 0.02f;
	botR.inY += 0.05f;
	// Subtle outward bow on the left/right edges so vertical cubic handles stand clear.
	auto& leftT = g.vSpans[static_cast<size_t>(rigkit::pixel::warpVSpanAt(g, 0, 0))];
	leftT.outX -= 0.03f;
	leftT.inX -= 0.02f;
	auto& leftB = g.vSpans[static_cast<size_t>(rigkit::pixel::warpVSpanAt(g, 0, 1))];
	leftB.outX -= 0.02f;
	leftB.inX -= 0.03f;
	auto& rightT = g.vSpans[static_cast<size_t>(rigkit::pixel::warpVSpanAt(g, 2, 0))];
	rightT.outX += 0.03f;
	rightT.inX += 0.02f;
	auto& rightB = g.vSpans[static_cast<size_t>(rigkit::pixel::warpVSpanAt(g, 2, 1))];
	rightB.outX += 0.02f;
	rightB.inX += 0.03f;
	++g.revision;
}

const char* phaseTag(rigkit::ecs::PixelEffectPhase phase) {
	switch (phase) {
	case rigkit::ecs::PixelEffectPhase::Generate:
		return "GEN";
	case rigkit::ecs::PixelEffectPhase::Image:
		return "IMG";
	case rigkit::ecs::PixelEffectPhase::Draw:
		return "DRW";
	}
	return "FX";
}

ImVec4 phaseColor(rigkit::ecs::PixelEffectPhase phase) {
	switch (phase) {
	case rigkit::ecs::PixelEffectPhase::Generate:
		return ImVec4(0.24f, 0.72f, 0.86f, 1.f);
	case rigkit::ecs::PixelEffectPhase::Image:
		return ImVec4(0.92f, 0.56f, 0.24f, 1.f);
	case rigkit::ecs::PixelEffectPhase::Draw:
		return ImVec4(0.56f, 0.82f, 0.38f, 1.f);
	}
	return ImVec4(0.7f, 0.7f, 0.7f, 1.f);
}

const char* layerKindLabel(rigkit::ecs::PixelLayerKind kind) {
	switch (kind) {
	case rigkit::ecs::PixelLayerKind::Plot:
		return "Plot";
	case rigkit::ecs::PixelLayerKind::OverlayImage:
		return "Overlay";
	case rigkit::ecs::PixelLayerKind::Solid:
		return "Solid";
	case rigkit::ecs::PixelLayerKind::Group:
		return "Group";
	case rigkit::ecs::PixelLayerKind::Adjustment:
		return "Adjust";
	}
	return "Layer";
}

const char* adjustmentKindLabel(int kind) {
	switch (static_cast<rigkit::ecs::PixelAdjustmentKind>(kind)) {
	case rigkit::ecs::PixelAdjustmentKind::Curves:
		return "Curves";
	case rigkit::ecs::PixelAdjustmentKind::Levels:
		return "Levels";
	case rigkit::ecs::PixelAdjustmentKind::BrightnessContrast:
		return "Bright/Contrast";
	case rigkit::ecs::PixelAdjustmentKind::HueSaturation:
		return "Hue/Sat";
	}
	return "Adjust";
}

// Numeric keys of a step's optionsJson as drive slots. Generic: no effect-specific code.
void pullJsonSlots(const rigkit::ecs::CPixelEffectStep& step,
				   std::vector<rigkit::ecs::PixelDriveSlot>& out,
				   std::initializer_list<std::pair<const char*, float>> keys) {
	const json opts = json::parse(step.optionsJson, nullptr, false);
	for (const auto& [key, fallback] : keys) {
		rigkit::ecs::PixelDriveSlot s;
		s.stepId = step.id;
		s.key = key;
		s.propName = "#" + std::to_string(step.id) + "." + step.effectId + "." + key;
		s.type = EPT_FLOAT;
		s.f = opts.is_object() ? opts.value(key, fallback) : fallback;
		s.baseF = s.f;
		out.push_back(std::move(s));
	}
}

// Writes slots a modulator moved off their pull-time baseline back into the JSON.
bool flushJsonSlots(rigkit::ecs::CPixelEffectStep& step,
					const std::vector<rigkit::ecs::PixelDriveSlot>& slots) {
	json opts = json::parse(step.optionsJson, nullptr, false);
	if (!opts.is_object()) {
		opts = json::object();
	}
	bool changed = false;
	for (const auto& s : slots) {
		if (s.stepId != step.id || s.key == "opacity" || s.type != EPT_FLOAT ||
			std::fabs(s.f - s.baseF) <= 1e-5f) {
			continue;
		}
		opts[s.key] = s.f;
		changed = true;
	}
	if (changed) {
		step.optionsJson = opts.dump();
	}
	return changed;
}

void registerDemoEffects(rigkit::MEcs& ecs) {
	auto& reg = rigkit::pixel::effectRegistry(ecs);
	rigkit::pixel::PixelEffectCodec gradient;
	gradient.id = kFxGradient;
	gradient.label = "Gradient";
	gradient.group = "Generate";
	gradient.phase = rigkit::ecs::PixelEffectPhase::Generate;
	gradient.needsClock = true;
	gradient.defaultOptionsJson = [] {
		return std::string(R"({"kind":0,"angle":0.0,"timeSpeed":0.0})");
	};
	gradient.pullDriveSlots = [](const rigkit::ecs::CPixelEffectStep& step,
								 std::vector<rigkit::ecs::PixelDriveSlot>& out) {
		pullJsonSlots(step, out, {{"angle", 0.f}, {"timeSpeed", 0.f}});
	};
	gradient.flushDriveSlots = flushJsonSlots;
	reg.registerEffect(std::move(gradient));

	rigkit::pixel::PixelEffectCodec oklab;
	oklab.id = kFxOklab;
	oklab.label = "OKLab palette";
	oklab.group = "Image";
	oklab.phase = rigkit::ecs::PixelEffectPhase::Image;
	oklab.defaultOptionsJson = [] { return std::string(R"({"amount":1.0,"hue":0.0})"); };
	oklab.pullDriveSlots = [](const rigkit::ecs::CPixelEffectStep& step,
							  std::vector<rigkit::ecs::PixelDriveSlot>& out) {
		pullJsonSlots(step, out, {{"amount", 1.f}, {"hue", 0.f}});
	};
	oklab.flushDriveSlots = flushJsonSlots;
	reg.registerEffect(std::move(oklab));

	rigkit::pixel::PixelEffectCodec pixelate;
	pixelate.id = kFxPixelate;
	pixelate.label = "Pixelate";
	pixelate.group = "Draw";
	pixelate.phase = rigkit::ecs::PixelEffectPhase::Draw;
	pixelate.defaultOptionsJson = [] {
		return std::string(R"({"tilesX":32,"tilesY":32,"skewX":0.0,"skewY":0.0})");
	};
	pixelate.pullDriveSlots = [](const rigkit::ecs::CPixelEffectStep& step,
								 std::vector<rigkit::ecs::PixelDriveSlot>& out) {
		pullJsonSlots(step, out,
					  {{"tilesX", 32.f}, {"tilesY", 32.f}, {"skewX", 0.f}, {"skewY", 0.f}});
	};
	pixelate.flushDriveSlots = flushJsonSlots;
	reg.registerEffect(std::move(pixelate));
}

class PixelDataPanel : public rigkit::ImGuiPanel {
  public:
	PixelDataPanel() : ImGuiPanel("Pixel Data", ImGuiWindowFlags_NoCollapse) {}

  protected:
	void renderContents() override;

  private:
	void syncLiveComponents(rigkit::MEcs& ecs);
	void drawWarpCard(rigkit::MEcs& ecs, const SceneGrade& sg, float canvasHeight);
	void drawPixelateCard(rigkit::MEcs& ecs, const SceneGrade& sg, float canvasHeight);
	void drawChainAndLayersCard(rigkit::MEcs& ecs);
	void drawBrushesAndFormatsCard(rigkit::MEcs& ecs);

	enum class WarpDragKind { None, Anchor, Handle };

	WarpDragKind m_dragKind = WarpDragKind::None;
	int m_dragIndex = -1;
	bool m_dragSpanHoriz = true;
	bool m_dragHandleOut = true;
	int m_syncedBrushIdx = 0;
	bool m_showMaskOverlay = false;
	std::string m_formatDryRunStatus;
	std::vector<ImVec2> m_userStroke;
	std::vector<rigkit::pixel::WarpVert> m_warpVerts;
};

void PixelDataPanel::syncLiveComponents(rigkit::MEcs& ecs) {
	const auto canvasEnt = ecs.findEntity("pixel-canvas");
	if (canvasEnt == entt::null) {
		return;
	}
	// Round-trip Properties edits on CPixelEffectChain drive slots back to optionsJson.
	if (ecs.hasComponent<rigkit::ecs::CPixelEffectChain>(canvasEnt)) {
		auto& chain = ecs.getComponent<rigkit::ecs::CPixelEffectChain>(canvasEnt);
		if (rigkit::pixel::flushEffectDriveSlots(ecs, chain)) {
			rigkit::pixel::pullEffectDriveSlots(ecs, chain);
		}
	}
	// Keep CPixelBrush (inspected in Properties) synced with CPixelBrushLibrary::current().
	if (ecs.hasComponent<rigkit::ecs::CPixelBrushLibrary>(canvasEnt) &&
		ecs.hasComponent<rigkit::ecs::CPixelBrush>(canvasEnt)) {
		auto& lib = ecs.getComponent<rigkit::ecs::CPixelBrushLibrary>(canvasEnt);
		auto& brush = ecs.getComponent<rigkit::ecs::CPixelBrush>(canvasEnt);
		if (!lib.brushes.empty()) {
			const int clamped = std::clamp(lib.active, 0, static_cast<int>(lib.brushes.size()) - 1);
			lib.active = clamped;
			if (clamped != m_syncedBrushIdx) {
				brush = lib.brushes[static_cast<size_t>(clamped)];
				m_syncedBrushIdx = clamped;
			} else {
				lib.brushes[static_cast<size_t>(clamped)] = brush;
			}
		}
	}
}

void PixelDataPanel::renderContents() {
	auto* engine = getEngine();
	auto* ecs = engine ? engine->getECSManager() : nullptr;
	if (!ecs) {
		return;
	}

	syncLiveComponents(*ecs);
	const SceneGrade sg = readSceneGrade(*ecs);

	ImGui::TextDisabled("Drag warp anchors/handles, toggle chain/layers, or edit brushes and "
						"Properties to see live POD feedback.");
	ImGui::Spacing();

	const float availH = ImGui::GetContentRegionAvail().y;
	const float canvasH = std::clamp(availH * 0.40f, 180.f, 250.f);

	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(10.f, 4.f));
	if (ImGui::BeginTable("pixel_visuals", 2, ImGuiTableFlags_SizingStretchSame)) {
		ImGui::TableNextColumn();
		drawWarpCard(*ecs, sg, canvasH);
		ImGui::TableNextColumn();
		drawPixelateCard(*ecs, sg, canvasH);
		ImGui::EndTable();
	}

	ImGui::Spacing();

	if (ImGui::BeginTable("pixel_details", 2, ImGuiTableFlags_SizingStretchSame)) {
		ImGui::TableNextColumn();
		drawChainAndLayersCard(*ecs);
		ImGui::TableNextColumn();
		drawBrushesAndFormatsCard(*ecs);
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();
}

void PixelDataPanel::drawWarpCard(rigkit::MEcs& ecs, const SceneGrade& sg, float canvasHeight) {
	const auto warpEntity = ecs.findEntity("warp-slice");
	if (warpEntity == entt::null || !ecs.hasComponent<rigkit::ecs::CPixelWarpGrid>(warpEntity)) {
		return;
	}
	auto& g = ecs.getComponent<rigkit::ecs::CPixelWarpGrid>(warpEntity);
	rigkit::pixel::warpEnsure(g);

	ImGui::SeparatorText("CPixelWarpGrid  (warpTessellate)");
	ImGui::AlignTextToFramePadding();
	ImGui::Text("%dx%d lattice", g.cols, g.rows);
	ImGui::SameLine();
	if (ImGui::SmallButton("Subdivide") && g.cols < 5 && g.rows < 5) {
		rigkit::pixel::warpInsertDivide(g, true, 0, 0.5f);
		rigkit::pixel::warpInsertDivide(g, false, 0, 0.5f);
		m_dragKind = WarpDragKind::None;
		m_dragIndex = -1;
		selectEntity(ecs, warpEntity);
	}
	ImGui::SameLine();
	if (ImGui::SmallButton("Reset##warp")) {
		seedCurvedWarp(g);
		m_dragKind = WarpDragKind::None;
		m_dragIndex = -1;
		selectEntity(ecs, warpEntity);
	}

	const float width = std::max(120.f, ImGui::GetContentRegionAvail().x);
	const ImVec2 p0 = ImGui::GetCursorScreenPos();
	const ImVec2 p1(p0.x + width, p0.y + canvasHeight);
	ImGui::InvisibleButton("##warp_canvas", ImVec2(width, canvasHeight));
	const bool hovered = ImGui::IsItemHovered();
	const bool active = ImGui::IsItemActive();

	auto toScreen = [&](float nx, float ny) -> ImVec2 {
		return ImVec2(p0.x + nx * width, p0.y + ny * canvasHeight);
	};

	// Collect all horizontal and vertical cubic Bezier handles (outer and interior)
	// for zero-lag hit-testing and dragging before we tessellate the surface.
	struct HandleRef {
		bool horiz = true;
		bool isOuter = true;
		int spanIdx = 0;
		bool isOut = true;
		int anchorIdx = 0;
		ImVec2 handlePos{};
	};
	std::vector<HandleRef> handles;
	handles.reserve(static_cast<size_t>(g.rows * (g.cols - 1) * 2 + g.cols * (g.rows - 1) * 2));
	for (int r = 0; r < g.rows; ++r) {
		const bool outer = (r == 0 || r == g.rows - 1);
		for (int c = 0; c < g.cols - 1; ++c) {
			const int aIdx = rigkit::pixel::warpAt(g, c, r);
			const int bIdx = rigkit::pixel::warpAt(g, c + 1, r);
			const int spIdx = rigkit::pixel::warpHSpanAt(g, c, r);
			const auto& a = g.anchors[static_cast<size_t>(aIdx)];
			const auto& b = g.anchors[static_cast<size_t>(bIdx)];
			const auto& sp = g.hSpans[static_cast<size_t>(spIdx)];
			handles.push_back(
				{true, outer, spIdx, true, aIdx, toScreen(a.x + sp.outX, a.y + sp.outY)});
			handles.push_back(
				{true, outer, spIdx, false, bIdx, toScreen(b.x + sp.inX, b.y + sp.inY)});
		}
	}
	for (int c = 0; c < g.cols; ++c) {
		const bool outer = (c == 0 || c == g.cols - 1);
		for (int r = 0; r < g.rows - 1; ++r) {
			const int aIdx = rigkit::pixel::warpAt(g, c, r);
			const int bIdx = rigkit::pixel::warpAt(g, c, r + 1);
			const int spIdx = rigkit::pixel::warpVSpanAt(g, c, r);
			const auto& a = g.anchors[static_cast<size_t>(aIdx)];
			const auto& b = g.anchors[static_cast<size_t>(bIdx)];
			const auto& sp = g.vSpans[static_cast<size_t>(spIdx)];
			handles.push_back(
				{false, outer, spIdx, true, aIdx, toScreen(a.x + sp.outX, a.y + sp.outY)});
			handles.push_back(
				{false, outer, spIdx, false, bIdx, toScreen(b.x + sp.inX, b.y + sp.inY)});
		}
	}

	const ImVec2 mouse = ImGui::GetIO().MousePos;
	WarpDragKind hoverKind = WarpDragKind::None;
	int hoverIdx = -1;
	bool hoverHoriz = true;
	bool hoverOut = true;
	if (hovered) {
		float bestDist2 = 14.f * 14.f;
		for (const auto& h : handles) {
			const float dx = mouse.x - h.handlePos.x;
			const float dy = mouse.y - h.handlePos.y;
			const float d2 = dx * dx + dy * dy;
			if (d2 < bestDist2) {
				bestDist2 = d2;
				hoverKind = WarpDragKind::Handle;
				hoverIdx = h.spanIdx;
				hoverHoriz = h.horiz;
				hoverOut = h.isOut;
			}
		}
		for (int i = 0; i < static_cast<int>(g.anchors.size()); ++i) {
			const ImVec2 pt =
				toScreen(g.anchors[static_cast<size_t>(i)].x, g.anchors[static_cast<size_t>(i)].y);
			const float dx = mouse.x - pt.x;
			const float dy = mouse.y - pt.y;
			const float d2 = dx * dx + dy * dy;
			if (d2 < bestDist2) {
				bestDist2 = d2;
				hoverKind = WarpDragKind::Anchor;
				hoverIdx = i;
			}
		}
		if (hoverKind != WarpDragKind::None) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		}
	}

	if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		m_dragKind = hoverKind;
		m_dragIndex = hoverIdx;
		m_dragSpanHoriz = hoverHoriz;
		m_dragHandleOut = hoverOut;
		selectEntity(ecs, warpEntity);
	}
	if (active && m_dragKind == WarpDragKind::Anchor && m_dragIndex >= 0 &&
		m_dragIndex < static_cast<int>(g.anchors.size())) {
		auto& a = g.anchors[static_cast<size_t>(m_dragIndex)];
		a.x = std::clamp((mouse.x - p0.x) / width, 0.02f, 0.98f);
		a.y = std::clamp((mouse.y - p0.y) / canvasHeight, 0.02f, 0.98f);
		++g.revision;
	} else if (active && m_dragKind == WarpDragKind::Handle) {
		const float nx = std::clamp((mouse.x - p0.x) / width, -0.25f, 1.25f);
		const float ny = std::clamp((mouse.y - p0.y) / canvasHeight, -0.25f, 1.25f);
		auto& spans = m_dragSpanHoriz ? g.hSpans : g.vSpans;
		if (m_dragIndex >= 0 && m_dragIndex < static_cast<int>(spans.size())) {
			int aIdx = -1;
			if (m_dragSpanHoriz) {
				const int r = m_dragIndex / (g.cols - 1);
				const int c = m_dragIndex % (g.cols - 1);
				aIdx = rigkit::pixel::warpAt(g, m_dragHandleOut ? c : c + 1, r);
			} else {
				const int c = m_dragIndex / (g.rows - 1);
				const int r = m_dragIndex % (g.rows - 1);
				aIdx = rigkit::pixel::warpAt(g, c, m_dragHandleOut ? r : r + 1);
			}
			if (aIdx >= 0 && aIdx < static_cast<int>(g.anchors.size())) {
				const auto& anchor = g.anchors[static_cast<size_t>(aIdx)];
				auto& sp = spans[static_cast<size_t>(m_dragIndex)];
				if (m_dragHandleOut) {
					sp.outX = nx - anchor.x;
					sp.outY = ny - anchor.y;
				} else {
					sp.inX = nx - anchor.x;
					sp.inY = ny - anchor.y;
				}
				++g.revision;
			}
		}
	} else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
		m_dragKind = WarpDragKind::None;
		m_dragIndex = -1;
	}

	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(p0, p1, sg.bgCol, 4.f);
	dl->PushClipRect(p0, p1, true);

	// Subtle background reference grid.
	for (int i = 1; i < 8; ++i) {
		const float t = static_cast<float>(i) / 8.f;
		dl->AddLine(ImVec2(p0.x + t * width, p0.y), ImVec2(p0.x + t * width, p1.y),
					IM_COL32(255, 255, 255, 16));
		dl->AddLine(ImVec2(p0.x, p0.y + t * canvasHeight), ImVec2(p1.x, p0.y + t * canvasHeight),
					IM_COL32(255, 255, 255, 16));
	}

	rigkit::pixel::warpTessellate(g, 6, m_warpVerts);

	// Optional Drop Shadow from Ink Overprint CPixelLayerEffects.
	if (sg.paintLayer && sg.paintLayer->visible && sg.paintFx && sg.paintFx->dropShadow) {
		const float ox = static_cast<float>(sg.paintFx->shadowOffsetX) * 1.5f;
		const float oy = static_cast<float>(sg.paintFx->shadowOffsetY) * 1.5f;
		const float a = std::clamp(sg.paintFx->shadowOpacity * sg.paintLayer->opacity, 0.f, 1.f);
		const ImU32 shCol = ImGui::ColorConvertFloat4ToU32(
			ImVec4(sg.paintFx->shadowR, sg.paintFx->shadowG, sg.paintFx->shadowB, a * 0.65f));
		for (size_t i = 0; i + 5 < m_warpVerts.size(); i += 6) {
			const ImVec2 q0 = toScreen(m_warpVerts[i].x, m_warpVerts[i].y);
			const ImVec2 q1 = toScreen(m_warpVerts[i + 1].x, m_warpVerts[i + 1].y);
			const ImVec2 q2 = toScreen(m_warpVerts[i + 2].x, m_warpVerts[i + 2].y);
			const ImVec2 q3 = toScreen(m_warpVerts[i + 5].x, m_warpVerts[i + 5].y);
			dl->AddQuadFilled(ImVec2(q0.x + ox, q0.y + oy), ImVec2(q1.x + ox, q1.y + oy),
							  ImVec2(q2.x + ox, q2.y + oy), ImVec2(q3.x + ox, q3.y + oy), shCol);
		}
	}

	// Tessellated bicubic surface shaded by live scene palette + grade.
	for (size_t i = 0; i + 5 < m_warpVerts.size(); i += 6) {
		const auto& v0 = m_warpVerts[i];
		const auto& v1 = m_warpVerts[i + 1];
		const auto& v2 = m_warpVerts[i + 2];
		const auto& v3 = m_warpVerts[i + 5];
		const float mu = 0.25f * (v0.u + v1.u + v2.u + v3.u);
		const float mv = 0.25f * (v0.v + v1.v + v2.v + v3.v);
		const int cu = static_cast<int>(std::floor(mu * 12.f));
		const int cv = static_cast<int>(std::floor(mv * 12.f));
		const float checker = ((cu + cv) & 1) ? 1.0f : 0.86f;
		const ImU32 col = sampleSceneColor(sg, mu, mv, checker);
		dl->AddQuadFilled(toScreen(v0.x, v0.y), toScreen(v1.x, v1.y), toScreen(v2.x, v2.y),
						  toScreen(v3.x, v3.y), col);
	}

	// Crisp lattice isolines (and optional perimeter stroke from CPixelLayerEffects).
	constexpr int kCurveSamples = 24;
	const bool fxStroke =
		(sg.paintLayer && sg.paintLayer->visible && sg.paintFx && sg.paintFx->stroke);
	const ImU32 wireCol = IM_COL32(240, 246, 255, 130);
	const ImU32 strokeCol =
		fxStroke ? ImGui::ColorConvertFloat4ToU32(ImVec4(
					   std::clamp(sg.paintLayer->solidR, 0.f, 1.f),
					   std::clamp(sg.paintLayer->solidG, 0.f, 1.f),
					   std::clamp(sg.paintLayer->solidB, 0.f, 1.f),
					   std::clamp(sg.paintFx->strokeOpacity * sg.paintLayer->opacity, 0.f, 1.f)))
				 : wireCol;
	const float strokeW =
		fxStroke ? std::clamp(static_cast<float>(sg.paintFx->strokeSize), 1.f, 6.f) : 1.25f;

	for (int r = 0; r < g.rows; ++r) {
		const bool outer = (r == 0 || r == g.rows - 1);
		const float t = static_cast<float>(r) / static_cast<float>(std::max(1, g.rows - 1));
		ImVec2 prev{};
		for (int i = 0; i <= kCurveSamples; ++i) {
			const float s = static_cast<float>(i) / static_cast<float>(kCurveSamples);
			const auto pt = rigkit::pixel::warpEval(g, s, t);
			const ImVec2 cur = toScreen(pt.x, pt.y);
			if (i > 0) {
				dl->AddLine(prev, cur, (outer && fxStroke) ? strokeCol : wireCol,
							(outer && fxStroke) ? strokeW : 1.25f);
			}
			prev = cur;
		}
	}
	for (int c = 0; c < g.cols; ++c) {
		const bool outer = (c == 0 || c == g.cols - 1);
		const float s = static_cast<float>(c) / static_cast<float>(std::max(1, g.cols - 1));
		ImVec2 prev{};
		for (int i = 0; i <= kCurveSamples; ++i) {
			const float t = static_cast<float>(i) / static_cast<float>(kCurveSamples);
			const auto pt = rigkit::pixel::warpEval(g, s, t);
			const ImVec2 cur = toScreen(pt.x, pt.y);
			if (i > 0) {
				dl->AddLine(prev, cur, (outer && fxStroke) ? strokeCol : wireCol,
							(outer && fxStroke) ? strokeW : 1.25f);
			}
			prev = cur;
		}
	}

	// Draw cubic handle stems & knobs (outer in warm gold, interior in sky blue).
	for (const auto& h : handles) {
		const auto& anchor = g.anchors[static_cast<size_t>(h.anchorIdx)];
		const auto& sp = (h.horiz ? g.hSpans : g.vSpans)[static_cast<size_t>(h.spanIdx)];
		const ImVec2 pa = toScreen(anchor.x, anchor.y);
		const ImVec2 ph = toScreen(anchor.x + (h.isOut ? sp.outX : sp.inX),
								   anchor.y + (h.isOut ? sp.outY : sp.inY));
		const bool isDragged = (m_dragKind == WarpDragKind::Handle && m_dragIndex == h.spanIdx &&
								m_dragSpanHoriz == h.horiz && m_dragHandleOut == h.isOut);
		const bool isHovered = (hoverKind == WarpDragKind::Handle && hoverIdx == h.spanIdx &&
								hoverHoriz == h.horiz && hoverOut == h.isOut);
		const ImU32 baseStem =
			h.isOuter ? IM_COL32(255, 220, 120, 175) : IM_COL32(140, 210, 255, 130);
		const ImU32 baseKnob =
			h.isOuter ? IM_COL32(255, 215, 105, 240) : IM_COL32(150, 218, 255, 215);
		dl->AddLine(pa, ph, isDragged ? IM_COL32(255, 235, 140, 245) : baseStem,
					isDragged ? 1.5f : 1.f);
		const float hr = isDragged ? 4.5f : (isHovered ? 4.f : (h.isOuter ? 3.f : 2.6f));
		const ImU32 hCol = isDragged ? IM_COL32(255, 245, 170, 255) : baseKnob;
		dl->AddCircleFilled(ph, hr, hCol);
		dl->AddCircle(ph, hr, IM_COL32(20, 24, 34, 220), 0, 1.f);
	}

	// Anchor squares.
	for (int i = 0; i < static_cast<int>(g.anchors.size()); ++i) {
		const ImVec2 pt =
			toScreen(g.anchors[static_cast<size_t>(i)].x, g.anchors[static_cast<size_t>(i)].y);
		const bool isDragged = (m_dragKind == WarpDragKind::Anchor && m_dragIndex == i);
		const bool isHovered = (hoverKind == WarpDragKind::Anchor && hoverIdx == i);
		const float r = isDragged ? 5.f : (isHovered ? 4.5f : 4.f);
		const ImU32 fill = isDragged ? IM_COL32(255, 200, 70, 255) : IM_COL32(255, 255, 255, 255);
		dl->AddRectFilled(ImVec2(pt.x - r, pt.y - r), ImVec2(pt.x + r, pt.y + r), fill, 1.f);
		dl->AddRect(ImVec2(pt.x - r, pt.y - r), ImVec2(pt.x + r, pt.y + r),
					IM_COL32(20, 24, 34, 240), 1.f, 0, 1.5f);
	}

	if (sg.cmyk) {
		dl->AddText(ImVec2(p0.x + 8.f, p0.y + 6.f), IM_COL32(255, 220, 120, 220), "CMYK8");
	}

	dl->PopClipRect();
	dl->AddRect(p0, p1, IM_COL32(72, 80, 96, 180), 4.f);
}

void PixelDataPanel::drawPixelateCard(rigkit::MEcs& ecs, const SceneGrade& sg, float canvasHeight) {
	const auto canvasEntity = ecs.findEntity("pixel-canvas");
	if (canvasEntity == entt::null ||
		!ecs.hasComponent<rigkit::ecs::CPixelEffectChain>(canvasEntity)) {
		return;
	}
	auto& chain = ecs.getComponent<rigkit::ecs::CPixelEffectChain>(canvasEntity);
	rigkit::ecs::CPixelEffectStep* pixStep = nullptr;
	for (auto& step : chain.steps) {
		if (step.effectId == kFxPixelate) {
			pixStep = &step;
			break;
		}
	}
	if (!pixStep) {
		return;
	}

	// The pack does not know this effect: the card reads and writes the step JSON itself.
	json opts = json::parse(pixStep->optionsJson, nullptr, false);
	if (!opts.is_object()) {
		opts = json::object();
	}
	int tilesX = opts.value("tilesX", 14);
	int tilesY = opts.value("tilesY", 10);
	float skewX = opts.value("skewX", 0.f);
	float skewY = opts.value("skewY", 0.f);

	ImGui::SeparatorText("Step options  (CPixelEffectChain optionsJson)");
	const float fs = ImGui::GetFontSize();
	bool changed = false;
	ImGui::SetNextItemWidth(fs * 4.8f);
	changed |= ImGui::DragFloat("Skew X##pix", &skewX, 0.4f, -25.f, 25.f, "%.0f deg");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(fs * 4.8f);
	changed |= ImGui::DragFloat("Skew Y##pix", &skewY, 0.4f, -25.f, 25.f, "%.0f deg");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(fs * 3.6f);
	if (ImGui::DragInt("Tiles##pix", &tilesX, 0.2f, 4, 28)) {
		tilesY = std::max(4, (tilesX * 3) / 4);
		changed = true;
	}
	if (changed) {
		opts["tilesX"] = tilesX;
		opts["tilesY"] = tilesY;
		opts["skewX"] = skewX;
		opts["skewY"] = skewY;
		pixStep->optionsJson = opts.dump();
		rigkit::pixel::pullEffectDriveSlots(ecs, chain);
	}

	const float width = std::max(120.f, ImGui::GetContentRegionAvail().x);
	const ImVec2 p0 = ImGui::GetCursorScreenPos();
	const ImVec2 p1(p0.x + width, p0.y + canvasHeight);
	ImGui::InvisibleButton("##pixelate_canvas", ImVec2(width, canvasHeight));
	if (ImGui::IsItemClicked()) {
		selectEntity(ecs, canvasEntity);
	}

	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(p0, p1, sg.bgCol, 4.f);
	dl->PushClipRect(p0, p1, true);

	const float maxW = width * 0.84f;
	const float maxH = canvasHeight * 0.80f;
	float innerW = maxW;
	float innerH = innerW / sg.canvasAspect;
	if (innerH > maxH) {
		innerH = maxH;
		innerW = innerH * sg.canvasAspect;
	}
	const float padX = (width - innerW) * 0.5f;
	const float padY = (canvasHeight - innerH) * 0.5f;

	if (sg.drawPixelateEnabled) {
		// Even tiles on skewed axes: X points `skewX` degrees off right, Y `skewY` off down.
		const float ax = skewX * 0.01745329252f;
		const float ay = skewY * 0.01745329252f;
		const ImVec2 axisX(std::cos(ax), std::sin(ax));
		const ImVec2 axisY(-std::sin(ay), std::cos(ay));
		const ImVec2 mid(p0.x + padX + innerW * 0.5f, p0.y + padY + innerH * 0.5f);
		auto uvToScreen = [&](float u, float v) -> ImVec2 {
			const float du = (u - 0.5f) * innerW;
			const float dv = (v - 0.5f) * innerH;
			return ImVec2(mid.x + axisX.x * du + axisY.x * dv, mid.y + axisX.y * du + axisY.y * dv);
		};

		const int nx = std::max(1, tilesX);
		const int ny = std::max(1, tilesY);
		for (int y = 0; y < ny; ++y) {
			const float v0 = static_cast<float>(y) / static_cast<float>(ny);
			const float v1 = static_cast<float>(y + 1) / static_cast<float>(ny);
			const float vc = 0.5f * (v0 + v1);
			for (int x = 0; x < nx; ++x) {
				const float u0 = static_cast<float>(x) / static_cast<float>(nx);
				const float u1 = static_cast<float>(x + 1) / static_cast<float>(nx);
				const float uc = 0.5f * (u0 + u1);
				const float du = (u1 - u0) * 0.06f;
				const float dv = (v1 - v0) * 0.06f;
				const float waveShade = 0.88f + 0.12f * std::sin((uc * 6.f + vc * 4.f));
				const ImU32 col = sampleSceneColor(sg, uc, vc, waveShade);
				dl->AddQuadFilled(uvToScreen(u0 + du, v0 + dv), uvToScreen(u1 - du, v0 + dv),
								  uvToScreen(u1 - du, v1 - dv), uvToScreen(u0 + du, v1 - dv), col);
			}
		}
	} else {
		// Smooth continuous preview when the DRAW step is disabled.
		constexpr int kGrid = 16;
		for (int y = 0; y < kGrid; ++y) {
			const float v0 = static_cast<float>(y) / static_cast<float>(kGrid);
			const float v1 = static_cast<float>(y + 1) / static_cast<float>(kGrid);
			for (int x = 0; x < kGrid; ++x) {
				const float u0 = static_cast<float>(x) / static_cast<float>(kGrid);
				const float u1 = static_cast<float>(x + 1) / static_cast<float>(kGrid);
				const ImU32 col = sampleSceneColor(sg, 0.5f * (u0 + u1), 0.5f * (v0 + v1), 1.f);
				dl->AddRectFilled(ImVec2(p0.x + padX + u0 * innerW, p0.y + padY + v0 * innerH),
								  ImVec2(p0.x + padX + u1 * innerW, p0.y + padY + v1 * innerH),
								  col);
			}
		}
	}

	// Optional CPixelMaskPath polygon overlay when mask-focus is selected or toggled on.
	const auto maskEnt = ecs.findEntity("mask-focus");
	if (maskEnt != entt::null && (m_showMaskOverlay || selectedEntity(ecs) == maskEnt) &&
		ecs.hasComponent<rigkit::ecs::CPixelMaskPath>(maskEnt)) {
		const auto& mp = ecs.getComponent<rigkit::ecs::CPixelMaskPath>(maskEnt);
		const int nPts = static_cast<int>(mp.xy.size() / 2);
		if (nPts >= 2) {
			float cw = 1280.f;
			float ch = 720.f;
			if (ecs.hasComponent<rigkit::ecs::CPixelCanvas>(canvasEntity)) {
				const auto& c = ecs.getComponent<rigkit::ecs::CPixelCanvas>(canvasEntity);
				cw = std::max(1.f, static_cast<float>(c.width));
				ch = std::max(1.f, static_cast<float>(c.height));
			}
			std::vector<ImVec2> pts;
			pts.reserve(static_cast<size_t>(nPts));
			for (int i = 0; i < nPts; ++i) {
				const float nx = mp.xy[static_cast<size_t>(i * 2)] / cw;
				const float ny = mp.xy[static_cast<size_t>(i * 2 + 1)] / ch;
				pts.emplace_back(p0.x + padX + nx * innerW, p0.y + padY + ny * innerH);
			}
			if (mp.filled && nPts >= 3) {
				const ImU32 fill =
					mp.subtract ? IM_COL32(240, 80, 80, 60) : IM_COL32(110, 210, 255, 55);
				dl->AddConvexPolyFilled(pts.data(), nPts, fill);
			}
			const ImU32 lineCol =
				mp.subtract ? IM_COL32(255, 110, 110, 230) : IM_COL32(130, 225, 255, 235);
			const float lw = std::clamp(mp.strokeWidth * 0.14f, 1.f, 4.f);
			dl->AddPolyline(pts.data(), nPts, lineCol, mp.closed ? ImDrawFlags_Closed : 0, lw);
		}
	}

	dl->PopClipRect();
	dl->AddRect(p0, p1, IM_COL32(72, 80, 96, 180), 4.f);
}

void PixelDataPanel::drawChainAndLayersCard(rigkit::MEcs& ecs) {
	const auto sel = selectedEntity(ecs);

	// Effect chain with live enable checkboxes.
	const auto canvasEntity = ecs.findEntity("pixel-canvas");
	if (canvasEntity != entt::null &&
		ecs.hasComponent<rigkit::ecs::CPixelEffectChain>(canvasEntity)) {
		auto& chain = ecs.getComponent<rigkit::ecs::CPixelEffectChain>(canvasEntity);
		ImGui::SeparatorText("CPixelEffectChain");
		const auto& effects = rigkit::pixel::effectRegistry(ecs);
		ImGui::TextDisabled("%d steps  |  %d drive slots  |  %d registered effects",
							static_cast<int>(chain.steps.size()),
							static_cast<int>(chain.driveSlots.size()),
							static_cast<int>(effects.catalog().size()));
		for (size_t i = 0; i < chain.steps.size(); ++i) {
			auto& step = chain.steps[i];
			const auto* codec = effects.findEffect(step.phase, step.effectId);
			const char* label = codec ? codec->label.c_str() : step.effectId.c_str();
			const char* blend =
				rigkit::ecs::blendModeLabel(static_cast<rigkit::ecs::BlendMode>(step.blendMode));
			ImGui::PushID(static_cast<int>(step.id));
			ImGui::Checkbox("##en", &step.enabled);
			ImGui::SameLine();
			ImGui::TextColored(phaseColor(step.phase), "[%s]", phaseTag(step.phase));
			ImGui::SameLine();
			ImGui::Text("#%u  %s", step.id, label);
			ImGui::SameLine();
			ImGui::TextDisabled("(%s %.0f%%)", blend, step.opacity * 100.f);
			ImGui::PopID();
		}
	}

	ImGui::Spacing();
	ImGui::SeparatorText("CPixelLayer Stack");

	// Seeded layers top-to-bottom with live visibility toggles + click-to-inspect.
	struct LayerRow {
		entt::entity entity;
		int index = 0;
	};
	std::vector<LayerRow> rows;
	for (auto e : ecs.view<rigkit::ecs::CPixelLayer>()) {
		rows.push_back({e, ecs.getComponent<rigkit::ecs::CPixelLayer>(e).index});
	}
	std::sort(rows.begin(), rows.end(),
			  [](const LayerRow& a, const LayerRow& b) { return a.index > b.index; });

	for (const auto& row : rows) {
		auto& layer = ecs.getComponent<rigkit::ecs::CPixelLayer>(row.entity);
		const char* blend =
			rigkit::ecs::blendModeLabel(static_cast<rigkit::ecs::BlendMode>(layer.blendMode));
		std::string line = layer.name + "  [" + layerKindLabel(layer.kind);
		if (layer.clipTo != rigkit::ecs::kPixelLayerNoParent) {
			line += ", clip";
		}
		if (ecs.hasComponent<rigkit::ecs::CPixelAdjustment>(row.entity)) {
			const auto& adj = ecs.getComponent<rigkit::ecs::CPixelAdjustment>(row.entity);
			line += std::string(", ") + adjustmentKindLabel(adj.kind);
		}
		if (ecs.hasComponent<rigkit::ecs::CPixelLayerEffects>(row.entity)) {
			const auto& fx = ecs.getComponent<rigkit::ecs::CPixelLayerEffects>(row.entity);
			if (fx.anyEnabled()) {
				line += ", fx";
			}
		}
		line += "]";
		char suffix[64];
		std::snprintf(suffix, sizeof(suffix), "  %s %.0f%%", blend, layer.opacity * 100.f);
		line += suffix;

		ImGui::PushID(static_cast<int>(entt::to_integral(row.entity)));
		ImGui::Checkbox("##vis", &layer.visible);
		ImGui::SameLine();
		if (ImGui::Selectable(line.c_str(), sel == row.entity)) {
			selectEntity(ecs, row.entity);
		}
		ImGui::PopID();
	}

	const auto maskEntity = ecs.findEntity("mask-focus");
	if (maskEntity != entt::null && ecs.hasComponent<rigkit::ecs::CPixelMaskPath>(maskEntity)) {
		const auto& mp = ecs.getComponent<rigkit::ecs::CPixelMaskPath>(maskEntity);
		char buf[128];
		std::snprintf(buf, sizeof(buf), "%s  [MaskPath, %d pts + ColorSelect]", mp.name.c_str(),
					  static_cast<int>(mp.xy.size() / 2));
		ImGui::Checkbox("##mask_vis", &m_showMaskOverlay);
		ImGui::SameLine();
		if (ImGui::Selectable(buf, sel == maskEntity)) {
			selectEntity(ecs, maskEntity);
		}
	}
}

void PixelDataPanel::drawBrushesAndFormatsCard(rigkit::MEcs& ecs) {
	const auto canvasEntity = ecs.findEntity("pixel-canvas");
	const auto sel = selectedEntity(ecs);

	if (canvasEntity != entt::null && ecs.hasComponent<rigkit::ecs::CPixelCanvas>(canvasEntity)) {
		auto& c = ecs.getComponent<rigkit::ecs::CPixelCanvas>(canvasEntity);
		ImGui::SeparatorText("CPixelCanvas & CPixelPages");
		char buf[128];
		std::snprintf(buf, sizeof(buf), "%s  |  %dx%d %s", c.title.c_str(), c.width, c.height,
					  c.isCmyk() ? "CMYK" : "RGB");
		if (ImGui::Selectable(buf, sel == canvasEntity, 0, ImVec2(0.f, 0.f))) {
			selectEntity(ecs, canvasEntity);
		}
		if (ecs.hasComponent<rigkit::ecs::CPixelPages>(canvasEntity)) {
			auto& pages = ecs.getComponent<rigkit::ecs::CPixelPages>(canvasEntity);
			for (int i = 0; i < static_cast<int>(pages.pages.size()); ++i) {
				if (i > 0) {
					ImGui::SameLine();
				}
				const auto& pg = pages.pages[static_cast<size_t>(i)];
				const bool activePage = (pages.activePageIndex == i);
				if (activePage) {
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.36f, 0.44f, 1.f));
				}
				char lbl[64];
				std::snprintf(lbl, sizeof(lbl), "%s (%dx%d)##pg%d", pg.name.c_str(), pg.width,
							  pg.height, i);
				if (ImGui::SmallButton(lbl)) {
					pages.activePageIndex = i;
					c.width = pg.width;
					c.height = pg.height;
					selectEntity(ecs, canvasEntity);
				}
				if (activePage) {
					ImGui::PopStyleColor();
				}
			}
		}
	}

	ImGui::Spacing();

	if (canvasEntity != entt::null &&
		ecs.hasComponent<rigkit::ecs::CPixelBrushLibrary>(canvasEntity) &&
		ecs.hasComponent<rigkit::ecs::CPixelBrush>(canvasEntity)) {
		auto& lib = ecs.getComponent<rigkit::ecs::CPixelBrushLibrary>(canvasEntity);
		auto& activeBrush = ecs.getComponent<rigkit::ecs::CPixelBrush>(canvasEntity);
		ImGui::SeparatorText("CPixelBrush & CPixelBrushLibrary");
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const int count = static_cast<int>(lib.brushes.size());
		const float gap = 8.f;
		const float availW = std::max(120.f, ImGui::GetContentRegionAvail().x);
		const float cardW = count > 0 ? std::floor((availW - gap * static_cast<float>(count - 1)) /
												   static_cast<float>(count))
									  : availW;
		const float lineH = ImGui::GetTextLineHeight();
		const float cardH = std::max(50.f, lineH * 2.6f);
		for (int i = 0; i < count; ++i) {
			const auto& b = lib.brushes[static_cast<size_t>(i)];
			if (i > 0) {
				ImGui::SameLine(0.f, gap);
			}
			const ImVec2 cardPos = ImGui::GetCursorScreenPos();
			const ImVec2 cardSize(cardW, cardH);
			const ImVec2 cardMax(cardPos.x + cardSize.x, cardPos.y + cardSize.y);
			ImGui::PushID(i);
			if (ImGui::InvisibleButton("##brush", cardSize)) {
				lib.active = i;
				activeBrush = lib.brushes[static_cast<size_t>(i)];
				m_syncedBrushIdx = i;
				selectEntity(ecs, canvasEntity);
			}
			const bool isActive = (lib.active == i);
			const ImU32 bg = isActive ? IM_COL32(46, 58, 78, 255) : IM_COL32(30, 34, 42, 255);
			const ImU32 border =
				isActive ? IM_COL32(105, 175, 255, 240) : IM_COL32(66, 74, 88, 180);
			dl->AddRectFilled(cardPos, cardMax, bg, 4.f);
			dl->PushClipRect(cardPos, cardMax, true);

			const float swatchR = std::clamp(b.size * 0.28f, 5.f, 15.f);
			const ImVec2 center(cardPos.x + 21.f, cardPos.y + cardH * 0.5f);
			drawBrushDab(dl, center, swatchR, b.color.rgba.r, b.color.rgba.g, b.color.rgba.b,
						 b.opacity, b.hardness);

			const float textX = cardPos.x + 40.f;
			const float textTop = cardPos.y + (cardH - lineH * 2.f - 2.f) * 0.5f;
			dl->AddText(ImVec2(textX, textTop), IM_COL32(236, 240, 248, 255), b.name.c_str());
			char meta[32];
			std::snprintf(meta, sizeof(meta), "%.0fpx  %.0f%%", b.size, b.hardness * 100.f);
			dl->AddText(ImVec2(textX, textTop + lineH + 2.f), IM_COL32(154, 164, 182, 255), meta);

			dl->PopClipRect();
			dl->AddRect(cardPos, cardMax, border, 4.f, 0, isActive ? 1.5f : 1.f);
			ImGui::PopID();
		}

		// Inline live brush editors (mirror directly to Properties -> PixelBrush).
		const float fs = ImGui::GetFontSize();
		float col[3] = {activeBrush.color.rgba.r, activeBrush.color.rgba.g,
						activeBrush.color.rgba.b};
		if (ImGui::ColorEdit3("##brush_col", col,
							  ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
			activeBrush.color =
				rigkit::ecs::CColor::fromRgba({col[0], col[1], col[2], activeBrush.color.rgba.a});
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fs * 4.2f);
		ImGui::DragFloat("##b_size", &activeBrush.size, 0.5f, 4.f, 72.f, "Sz %.0f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fs * 4.5f);
		ImGui::SliderFloat("##b_hard", &activeBrush.hardness, 0.f, 1.f, "Hd %.2f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fs * 4.5f);
		ImGui::SliderFloat("##b_opac", &activeBrush.opacity, 0.05f, 1.f, "Op %.2f");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(fs * 4.5f);
		ImGui::SliderFloat("##b_spac", &activeBrush.spacing, 0.1f, 1.5f, "Sp %.2f");
		if (!lib.brushes.empty()) {
			lib.brushes[static_cast<size_t>(lib.active)] = activeBrush;
		}

		// Live interactive brush stroke pad (drag to paint, double-click to reset demo wave).
		const float padW = std::max(120.f, ImGui::GetContentRegionAvail().x);
		const float padH = 44.f;
		const ImVec2 sp0 = ImGui::GetCursorScreenPos();
		const ImVec2 sp1(sp0.x + padW, sp0.y + padH);
		ImGui::InvisibleButton("##brush_pad", ImVec2(padW, padH));
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("Drag to test brush stroke; double-click to reset");
		}
		if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
			m_userStroke.clear();
		} else if (ImGui::IsItemActive()) {
			const ImVec2 m = ImGui::GetIO().MousePos;
			const ImVec2 rel((m.x - sp0.x) / padW, (m.y - sp0.y) / padH);
			if (m_userStroke.empty()) {
				m_userStroke.push_back(rel);
			} else {
				const ImVec2& last = m_userStroke.back();
				const float dx = (rel.x - last.x) * padW;
				const float dy = (rel.y - last.y) * padH;
				if (dx * dx + dy * dy >= 9.f && m_userStroke.size() < 256) {
					m_userStroke.push_back(rel);
				}
			}
		}

		dl->AddRectFilled(sp0, sp1, IM_COL32(20, 22, 28, 255), 4.f);
		dl->PushClipRect(sp0, sp1, true);
		const bool useBg = (lib.paintSlot == 1);
		const glm::vec4 dabRgba = useBg ? lib.background.rgba : activeBrush.color.rgba;
		const float dr = dabRgba.r;
		const float dg = dabRgba.g;
		const float db = dabRgba.b;
		const float dabR = std::clamp(activeBrush.size * 0.34f, 3.f, 18.f);
		const float stepPx = std::max(3.f, dabR * 2.f * std::clamp(activeBrush.spacing, 0.1f, 2.f));

		if (m_userStroke.empty()) {
			const int dabs = std::clamp(static_cast<int>((padW - 32.f) / stepPx), 6, 96);
			for (int k = 0; k <= dabs; ++k) {
				const float t = static_cast<float>(k) / static_cast<float>(std::max(1, dabs));
				const float sx = sp0.x + 18.f + t * (padW - 36.f);
				const float sy = sp0.y + padH * 0.5f + std::sin(t * 6.2831853f) * (padH * 0.24f);
				const float scat =
					activeBrush.scatter * 12.f * std::sin(static_cast<float>(k) * 12.9898f);
				drawBrushDab(dl, ImVec2(sx, sy + scat), dabR, dr, dg, db,
							 activeBrush.opacity * activeBrush.flow, activeBrush.hardness);
			}
		} else {
			for (size_t k = 0; k < m_userStroke.size(); ++k) {
				const ImVec2 pt(sp0.x + m_userStroke[k].x * padW, sp0.y + m_userStroke[k].y * padH);
				drawBrushDab(dl, pt, dabR, dr, dg, db, activeBrush.opacity * activeBrush.flow,
							 activeBrush.hardness);
			}
		}
		dl->PopClipRect();
		dl->AddRect(sp0, sp1, IM_COL32(66, 74, 88, 180), 4.f);
	}

	ImGui::Spacing();
	ImGui::SeparatorText("PixelFormatRegistry");
	const auto& reg = rigkit::pixel::formatRegistry(ecs);
	const auto imports = reg.importExtensions();
	const auto exports = reg.exportExtensions();
	auto joinExts = [](const std::vector<std::string>& list) {
		std::string out;
		for (size_t i = 0; i < list.size(); ++i) {
			if (i > 0) {
				out += ", ";
			}
			out += list[i];
		}
		return out.empty() ? std::string("(none)") : out;
	};
	ImGui::Text("Import: %s  |  Export: %s", joinExts(imports).c_str(), joinExts(exports).c_str());
	if (ImGui::SmallButton("Dry-run .psd export")) {
		if (const auto* codec = reg.findExporter(".psd")) {
			rigkit::pixel::FormatDoc doc;
			if (canvasEntity != entt::null &&
				ecs.hasComponent<rigkit::ecs::CPixelCanvas>(canvasEntity)) {
				const auto& c = ecs.getComponent<rigkit::ecs::CPixelCanvas>(canvasEntity);
				doc.width = c.width;
				doc.height = c.height;
				doc.colorMode = c.isCmyk() ? 4 : 3;
			}
			for (auto e : ecs.view<rigkit::ecs::CPixelLayer>()) {
				const auto& l = ecs.getComponent<rigkit::ecs::CPixelLayer>(e);
				rigkit::pixel::FormatLayer fl;
				fl.name = l.name;
				fl.visible = l.visible;
				fl.opacity = l.opacity;
				fl.blendMode = l.blendMode;
				doc.layers.push_back(std::move(fl));
			}
			rigkit::pixel::FormatExportContext ctx;
			ctx.ecs = &ecs;
			const bool ok = codec->exportFn("dry-run.psd", doc, ctx);
			char msg[128];
			std::snprintf(msg, sizeof(msg), "%s: %dx%d %s, %d layers", ok ? "OK" : "Skipped",
						  doc.width, doc.height, doc.colorMode == 4 ? "CMYK" : "RGB",
						  static_cast<int>(doc.layers.size()));
			m_formatDryRunStatus = msg;
		}
	}
	if (!m_formatDryRunStatus.empty()) {
		ImGui::SameLine();
		ImGui::TextDisabled("%s", m_formatDryRunStatus.c_str());
	}
}

} // namespace

PixelDataApp::PixelDataApp() {
	window().width = 1160;
	window().height = 750;
	window().title = "rigPixelComponent - pixeldata";
}

void PixelDataApp::setup() {
	spdlog::info("pixeldata - rigPixelComponent interactive showcase");
	m_engine->setClearColor(0.08f, 0.09f, 0.12f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigPixelComponent>();
	packs->registerPack<rigkit::rigImGui>();
	packs->initAll();
	packs->setupAll();

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}

	// 1) Root canvas entity: CPixelCanvas + CPixelComposite + CPixelPages +
	//    CPixelBrush + CPixelBrushLibrary + CPixelEffectChain (with live driveSlots).
	const auto canvasEnt = ecs->createEntity("pixel-canvas");

	rigkit::ecs::CPixelCanvas canvas;
	canvas.title = "Poster Study";
	canvas.width = 1280;
	canvas.height = 720;
	canvas.bgR = 0.08f;
	canvas.bgG = 0.09f;
	canvas.bgB = 0.12f;
	canvas.bgA = 1.f;
	canvas.preferGpu = true;
	ecs->addComponent(canvasEnt, canvas);

	rigkit::ecs::CPixelComposite comp;
	comp.enabled = true;
	ecs->addComponent(canvasEnt, comp);

	rigkit::ecs::CPixelPages pages;
	pages.pages.push_back({"Poster", 0, 1280, 720});
	pages.pages.push_back({"Detail", 1, 640, 640});
	pages.activePageIndex = 0;
	ecs->addComponent(canvasEnt, pages);

	rigkit::ecs::CPixelBrushLibrary brushes;
	rigkit::pixel::seedDefaultBrushLibrary(brushes);
	brushes.brushes[0].color = rigkit::ecs::CColor::fromRgba({0.95f, 0.44f, 0.24f, 1.f});
	brushes.brushes[1].color = rigkit::ecs::CColor::fromRgba({0.24f, 0.78f, 0.88f, 1.f});
	brushes.brushes[2].color = rigkit::ecs::CColor::fromRgba({0.96f, 0.76f, 0.28f, 1.f});
	brushes.background = rigkit::ecs::CColor::fromRgba({0.08f, 0.09f, 0.12f, 1.f});
	ecs->addComponent(canvasEnt, brushes.current());
	ecs->addComponent(canvasEnt, brushes);

	// Demo codecs file what an effect pack (rigPixelFx) would: label, defaults, drive slots.
	registerDemoEffects(*ecs);

	rigkit::ecs::CPixelEffectChain chain;
	rigkit::ecs::CPixelEffectStep sGen;
	sGen.phase = rigkit::ecs::PixelEffectPhase::Generate;
	sGen.effectId = kFxGradient;
	sGen.optionsJson = R"({"kind":0,"angle":0.0,"timeSpeed":0.0})";
	chain.steps.push_back(std::move(sGen));

	rigkit::ecs::CPixelEffectStep sImg;
	sImg.phase = rigkit::ecs::PixelEffectPhase::Image;
	sImg.effectId = kFxOklab;
	sImg.optionsJson = R"({"amount":1.0,"hue":0.0})";
	sImg.blendMode = static_cast<int>(rigkit::ecs::BlendMode::Screen);
	sImg.opacity = 0.85f;
	chain.steps.push_back(std::move(sImg));

	rigkit::ecs::CPixelEffectStep sDraw;
	sDraw.phase = rigkit::ecs::PixelEffectPhase::Draw;
	sDraw.effectId = kFxPixelate;
	sDraw.optionsJson = R"({"tilesX":14,"tilesY":10,"skewX":8.0,"skewY":-5.0})";
	chain.steps.push_back(std::move(sDraw));

	chain.ensureStepIds();
	rigkit::pixel::pullEffectDriveSlots(*ecs, chain);
	ecs->addComponent(canvasEnt, std::move(chain));

	// 2) Layer stack: base plot, clipped paint overlay + effects, adjustment, mask.
	const auto layerBase = ecs->createEntity("layer-base");
	rigkit::ecs::CPixelLayer base;
	base.name = "Plot Base";
	base.index = 0;
	base.kind = rigkit::ecs::PixelLayerKind::Plot;
	base.protectedLayer = true;
	ecs->addComponent(layerBase, base);

	const auto layerPaint = ecs->createEntity("layer-paint");
	rigkit::ecs::CPixelLayer paint;
	paint.name = "Ink Overprint";
	paint.index = 1;
	paint.kind = rigkit::ecs::PixelLayerKind::OverlayImage;
	paint.blendMode = static_cast<int>(rigkit::ecs::BlendMode::Multiply);
	paint.opacity = 0.85f;
	paint.fillOpacity = 0.90f;
	paint.clipTo = entt::to_integral(layerBase);
	paint.solidR = 0.95f;
	paint.solidG = 0.44f;
	paint.solidB = 0.24f;
	ecs->addComponent(layerPaint, paint);

	rigkit::ecs::CPixelLayerEffects fx;
	fx.stroke = true;
	fx.strokeSize = 2;
	fx.dropShadow = true;
	fx.shadowOpacity = 0.65f;
	ecs->addComponent(layerPaint, fx);

	const auto layerGrade = ecs->createEntity("layer-grade");
	rigkit::ecs::CPixelLayer grade;
	grade.name = "Tone Grade";
	grade.index = 2;
	grade.kind = rigkit::ecs::PixelLayerKind::Adjustment;
	grade.blendMode = static_cast<int>(rigkit::ecs::BlendMode::Screen);
	grade.opacity = 0.70f;
	ecs->addComponent(layerGrade, grade);

	rigkit::ecs::CPixelAdjustment adj;
	adj.kind = static_cast<int>(rigkit::ecs::PixelAdjustmentKind::Curves);
	adj.contrast = 1.08f;
	ecs->addComponent(layerGrade, adj);

	const auto maskEnt = ecs->createEntity("mask-focus");
	rigkit::ecs::CPixelMaskPath maskPath;
	maskPath.name = "Vignette Mask";
	maskPath.closed = true;
	maskPath.filled = true;
	maskPath.xy = {320.f, 120.f, 960.f, 120.f, 1120.f, 360.f,
				   960.f, 600.f, 320.f, 600.f, 160.f,  360.f};
	ecs->addComponent(maskEnt, maskPath);

	rigkit::ecs::CPixelColorSelect colorSel;
	colorSel.name = "Warm Key";
	colorSel.space = static_cast<int>(rigkit::ecs::PixelColorSelectSpace::Hsv);
	colorSel.r = 0.95f;
	colorSel.g = 0.44f;
	colorSel.b = 0.24f;
	colorSel.tolerance = 0.28f;
	ecs->addComponent(maskEnt, colorSel);

	// 3) Projector warp lattice entity (3x3 bicubic surface).
	const auto warpEnt = ecs->createEntity("warp-slice");
	rigkit::ecs::CPixelWarpGrid warp;
	seedCurvedWarp(warp);
	ecs->addComponent(warpEnt, std::move(warp));

	// 4) Side-format codec registry seam (demo descriptors).
	auto& formats = rigkit::pixel::formatRegistry(*ecs);
	rigkit::pixel::PixelFormatCodec stillCodec;
	stillCodec.label = "Still Image";
	stillCodec.extensions = {".png", ".jpg"};
	stillCodec.exportNeedsPresent = true;
	stillCodec.importFn = [](const std::string&, const rigkit::pixel::FormatImportContext&,
							 rigkit::pixel::FormatDoc&) {
		return rigkit::pixel::FormatImportResult{false, true};
	};
	stillCodec.exportFn = [](const std::string&, const rigkit::pixel::FormatDoc& doc,
							 const rigkit::pixel::FormatExportContext&) {
		return doc.width > 0 && doc.height > 0;
	};
	formats.registerFormat(std::move(stillCodec));

	rigkit::pixel::PixelFormatCodec psdCodec;
	psdCodec.label = "Layered PSD";
	psdCodec.extensions = {".psd"};
	psdCodec.exportNeedsPresent = true;
	psdCodec.exportNeedsLayers = true;
	psdCodec.importFn = [](const std::string&, const rigkit::pixel::FormatImportContext&,
						   rigkit::pixel::FormatDoc&) {
		return rigkit::pixel::FormatImportResult{false, true};
	};
	psdCodec.exportFn = [](const std::string&, const rigkit::pixel::FormatDoc& doc,
						   const rigkit::pixel::FormatExportContext&) {
		return doc.width > 0 && doc.height > 0 && !doc.layers.empty();
	};
	formats.registerFormat(std::move(psdCodec));

	// Default selection so Properties opens populated.
	selectEntity(*ecs, canvasEnt);

	// 5) Dock layout: Pixel Data on left (68%), Entities (top) + Properties (bottom) on right.
	if (auto* mui = dynamic_cast<rigkit::Mui*>(m_engine->getUiManager())) {
		mui->addHostPanel(rigkit::HostPanel::Entities);
		mui->addHostPanel(rigkit::HostPanel::Properties);
		if (auto* wm = mui->getWindowManager()) {
			wm->createWindow<PixelDataPanel>();
			wm->showWindow("Pixel Data");
		}
		mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
			ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
			if (!node) {
				return;
			}
			if (node->IsSplitNode()) {
				mui->setDockLayoutBuilder(nullptr);
				return;
			}
			const ImGuiViewport* vp = ImGui::GetMainViewport();
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);

			ImGuiID mainId = 0;
			ImGuiID rightId = 0;
			ImGuiID rightTopId = 0;
			ImGuiID rightBotId = 0;
			ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.32f, &rightId, &mainId);
			ImGui::DockBuilderSplitNode(rightId, ImGuiDir_Up, 0.28f, &rightTopId, &rightBotId);

			ImGui::DockBuilderDockWindow("Pixel Data", mainId);
			ImGui::DockBuilderDockWindow("Entities", rightTopId);
			ImGui::DockBuilderDockWindow("Properties", rightBotId);
			ImGui::DockBuilderFinish(dockspaceId);
			mui->setDockLayoutBuilder(nullptr);
		});
	}

	if (const char* cap = std::getenv("RIGKIT_CAPTURE_PREVIEW")) {
		m_capture = (cap[0] != '\0' && cap[0] != '0');
	}
}

void PixelDataApp::update(float) {
	++m_frames;
	if (!m_capture || !m_engine) {
		return;
	}
	if (m_frames == 30) {
		if (auto* mui = dynamic_cast<rigkit::Mui*>(m_engine->getUiManager())) {
			mui->requestExportPng();
		}
	} else if (m_frames == 35) {
		if (GLFWwindow* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
	}
}

void PixelDataApp::draw() {}
