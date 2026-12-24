#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"
#include "CColor.h"

namespace rigkit {
namespace ecs {

/**
 * @brief Pixel dab stamp - tip image path plus size / opacity / hardness.
 * @details Distinct from plot `CBrush` (physical tip facts). Tip is a PNG,
 * or empty for a procedural round.
 */
struct CPixelBrush {
	std::string name = "Hard Round";
	std::string group = "General Brushes";
	std::string tipPath;
	float size = 32.f;
	float opacity = 1.f;
	float hardness = 0.75f;
	float spacing = 0.25f;
	float scatter = 0.f;
	float angleJitter = 0.f;
	float flow = 1.f;
	/// Paint colour: RGB preview plus the CMYK lane the picker keeps, so CMYK edits survive.
	CColor color = CColor::fromRgba({0.1f, 0.1f, 0.1f, 1.f});

	std::vector<sProp> GetProperties() {
		return {{0, "Name", EPT_STRING, &name},
				{13, "Group", EPT_STRING, &group},
				{1, "Tip Path", EPT_STRING, &tipPath},
				{2, "Size", EPT_FLOAT, &size},
				{3, "Opacity", EPT_FLOAT, &opacity},
				{4, "Hardness", EPT_FLOAT, &hardness},
				{5, "Spacing", EPT_FLOAT, &spacing},
				{6, "Scatter", EPT_FLOAT, &scatter},
				{7, "Angle Jitter", EPT_FLOAT, &angleJitter},
				{8, "Flow", EPT_FLOAT, &flow},
				{9, "Color", EPT_COLOR, &color.rgba}};
	}
};

/**
 * @brief Loaded pixel brush library on the scene.
 * @details Presets carry a `group` folder name; `groups` preserves display order
 *          including empty user-created folders. `active` indexes `brushes`.
 */
struct CPixelBrushLibrary {
	std::string packName = "General Brushes";
	std::string packDir;
	int active = 0;
	std::vector<std::string> groups;
	std::vector<CPixelBrush> brushes;
	/// Back chip. Foreground is the active brush colour.
	CColor background = CColor::fromRgba({1.f, 1.f, 1.f, 1.f});
	/// 0 paints with the brush colour, 1 paints with @c background.
	int paintSlot = 0;
	static constexpr const char* kPaintSlotNames[] = {"Foreground", "Background"};
	static constexpr int kPaintSlotCount = 2;

	const CPixelBrush& current() const {
		if (brushes.empty()) {
			static const CPixelBrush kFallback;
			return kFallback;
		}
		const int i = std::clamp(active, 0, static_cast<int>(brushes.size()) - 1);
		return brushes[static_cast<size_t>(i)];
	}

	CPixelBrush& current() {
		if (brushes.empty()) {
			brushes.push_back({});
			active = 0;
		}
		const int i = std::clamp(active, 0, static_cast<int>(brushes.size()) - 1);
		active = i;
		return brushes[static_cast<size_t>(i)];
	}

	std::vector<sProp> GetProperties() {
		return {{0, "Pack", EPT_STRING, &packName},
				{1, "Active", EPT_INT, &active},
				{2, "Background", EPT_COLOR, &background.rgba},
				{3, "Paint Slot", EPT_ENUM, &paintSlot, kPaintSlotNames, kPaintSlotCount}};
	}
};

} // namespace ecs
} // namespace rigkit
