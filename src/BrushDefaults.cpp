#include "BrushDefaults.h"

#include <algorithm>
#include <utility>

namespace rigkit {
namespace pixel {

void ensureBrushGroup(ecs::CPixelBrushLibrary& lib, const std::string& group) {
	if (group.empty()) {
		return;
	}
	if (std::find(lib.groups.begin(), lib.groups.end(), group) == lib.groups.end()) {
		lib.groups.push_back(group);
	}
}

void seedDefaultBrushLibrary(ecs::CPixelBrushLibrary& out) {
	static constexpr const char* kGroup = "General Brushes";
	out.packName = kGroup;
	out.packDir.clear();
	out.groups = {kGroup};
	out.active = 0;
	out.brushes.clear();

	auto add = [&](const char* name, float size, float hardness, float opacity, float flow,
				   float spacing, float scatter, float angleJitter) {
		ecs::CPixelBrush b;
		b.name = name;
		b.group = kGroup;
		b.size = size;
		b.hardness = hardness;
		b.opacity = opacity;
		b.flow = flow;
		b.spacing = spacing;
		b.scatter = scatter;
		b.angleJitter = angleJitter;
		out.brushes.push_back(std::move(b));
	};

	add("Hard Round", 20.f, 1.0f, 1.0f, 1.0f, 0.20f, 0.0f, 0.f);
	add("Soft Round", 48.f, 0.20f, 0.85f, 1.0f, 0.18f, 0.0f, 0.f);
	add("Ink Pen", 8.f, 0.95f, 1.0f, 1.0f, 0.12f, 0.0f, 0.f);
	add("Airbrush Soft", 72.f, 0.05f, 0.50f, 0.35f, 0.15f, 0.0f, 0.f);
	add("Spatter", 14.f, 0.80f, 0.85f, 1.0f, 0.55f, 1.15f, 90.f);
	add("Charcoal Grain", 32.f, 0.45f, 0.75f, 0.70f, 0.22f, 0.25f, 45.f);
}

} // namespace pixel
} // namespace rigkit
