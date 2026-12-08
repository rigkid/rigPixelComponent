#pragma once

#include <cstdint>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/**
 * @brief One lattice vertex of a projector warp.
 * @details `x,y` is where the light lands (normalized output, origin top-left).
 * `u,v` is which picture texel is sampled (0–1, v=0 at the top).
 */
struct CPixelWarpAnchor {
	float x = 0.f;
	float y = 0.f;
	float u = 0.f;
	float v = 0.f;
};

/**
 * @brief Cubic handles on one grid edge, as offsets from the two anchors.
 * @details Start + `out` is P1. End + `in` is P2. Parked at thirds of the chord
 * so a fresh grid is a straight corner pin.
 */
struct CPixelWarpSpan {
	float outX = 0.f;
	float outY = 0.f;
	float inX = 0.f;
	float inY = 0.f;
};

/**
 * @brief Bicubic warp lattice for a video / mix slice.
 * @details `cols` and `rows` are anchor counts (2 is a corner pin). Anchors are
 * row-major, row 0 at the top. Horizontal spans are `rows * (cols-1)`; vertical
 * spans are `cols * (rows-1)`. Empty spans mean parked (straight) handles.
 */
struct CPixelWarpGrid {
	int cols = 2;
	int rows = 2;
	std::vector<CPixelWarpAnchor> anchors;
	std::vector<CPixelWarpSpan> hSpans;
	std::vector<CPixelWarpSpan> vSpans;
	uint32_t revision = 0;

	int propAnchorCount = 0;

	std::vector<sProp> GetProperties() {
		propAnchorCount = static_cast<int>(anchors.size());
		return {{0, "Columns", EPT_INT, &cols},
				{1, "Rows", EPT_INT, &rows},
				{2, "Anchors", EPT_INT, &propAnchorCount}};
	}
};

} // namespace ecs
} // namespace rigkit
