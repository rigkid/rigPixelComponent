#pragma once

#include <cstdint>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/**
 * @brief RGBA working buffer for source + IMAGE filters - data only.
 */
struct CPixelWorkingRaster {
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba;

	bool empty() const { return w <= 0 || h <= 0 || rgba.size() < static_cast<size_t>(w * h * 4); }

	void resize(int width, int height) {
		w = width;
		h = height;
		rgba.assign(static_cast<size_t>(w * h * 4), 255);
	}

	uint8_t* pixel(int x, int y) { return rgba.data() + static_cast<size_t>((y * w + x) * 4); }

	const uint8_t* pixel(int x, int y) const {
		return rgba.data() + static_cast<size_t>((y * w + x) * 4);
	}

	std::vector<sProp> GetProperties() {
		return {{0, "Width", EPT_INT, &w}, {1, "Height", EPT_INT, &h}};
	}
};

/**
 * @brief Final DRAW/canvas RGBA for preview and PNG export - data only.
 */
struct CPixelOutputRaster {
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba;

	bool empty() const { return w <= 0 || h <= 0 || rgba.size() < static_cast<size_t>(w * h * 4); }

	void resize(int width, int height) {
		w = width;
		h = height;
		rgba.assign(static_cast<size_t>(w * h * 4), 255);
	}

	std::vector<sProp> GetProperties() {
		return {{0, "Width", EPT_INT, &w}, {1, "Height", EPT_INT, &h}};
	}
};

} // namespace ecs
} // namespace rigkit
