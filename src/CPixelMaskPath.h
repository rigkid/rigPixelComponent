#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/**
 * @brief Polyline / polygon used as a PathEntity mask source - data only.
 * @details Canvas-space points (`xy` as x0,y0,x1,y1,...), or normalized
 * output space when the path is a projector hole. Baked into
 * `CPixelLayerMaskRaster` by rigPixelPlotter (luma white = keep).
 * `cubics` is 4 floats per segment (c1x,c1y,c2x,c2y); empty means linear.
 * `subtract` punches a hole (black inside) instead of keeping the fill.
 */
struct CPixelMaskPath {
	std::string name = "MaskPath";
	std::vector<float> xy;
	std::vector<float> cubics;
	float strokeWidth = 16.f;
	bool closed = true;
	bool filled = true;
	bool subtract = false;
	int contentVersion = 0;

	int propPointCount = 0;

	std::vector<sProp> GetProperties() {
		propPointCount = static_cast<int>(xy.size() / 2);
		return {{0, "Name", EPT_STRING, &name},
				{1, "Points", EPT_INT, &propPointCount},
				{2, "Stroke Width", EPT_FLOAT, &strokeWidth},
				{3, "Closed", EPT_BOOL, &closed},
				{4, "Filled", EPT_BOOL, &filled},
				{5, "Subtract", EPT_BOOL, &subtract}};
	}
};

} // namespace ecs
} // namespace rigkit
