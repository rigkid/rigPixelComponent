#pragma once

#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/** @brief Distance space for a color-range selection. */
enum class PixelColorSelectSpace { Rgb = 0, Hsv = 1, Luma = 2 };

/**
 * @brief Color-range selection that bakes to a compositor luma mask.
 * @details Same role as `CPixelMaskPath`: `maskEntity` / `maskPathEntity` point
 * here, and the renderer writes `CPixelLayerMaskRaster` (luma white = keep) so
 * layers and filter steps share one mask path with rigCompositor.
 */
struct CPixelColorSelect {
	std::string name = "Color select";
	int space = static_cast<int>(PixelColorSelectSpace::Rgb);
	float r = 1.f;
	float g = 0.f;
	float b = 0.f;
	float tolerance = 0.25f; ///< 0..1 distance from the target
	float softness = 0.08f;	 ///< 0..1 feather past `tolerance`
	bool invert = false;
	int contentVersion = 0;

	std::vector<sProp> GetProperties() {
		static constexpr const char* kSpaces[] = {"RGB", "HSV", "Luma"};
		return {{0, "Name", EPT_STRING, &name},
				{1, "Space", EPT_ENUM, &space, kSpaces, 3},
				{2, "R", EPT_FLOAT, &r},
				{3, "G", EPT_FLOAT, &g},
				{4, "B", EPT_FLOAT, &b},
				{5, "Tolerance", EPT_FLOAT, &tolerance},
				{6, "Softness", EPT_FLOAT, &softness},
				{7, "Invert", EPT_BOOL, &invert}};
	}
};

} // namespace ecs
} // namespace rigkit
