#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace rigkit {
namespace ecs {

/**
 * @brief Editor selection mask for the pixel paint tools (session only).
 * @details One byte per canvas pixel (0 or 255). Floating pixels hold a lift
 * from move or paste until they are stamped back. Not portable and not saved
 * with the document — register with `portable = false`.
 */
struct CPixelSelection {
	static constexpr bool kNoProperties = true;

	int w = 0;
	int h = 0;
	std::vector<uint8_t> mask;
	int contentVersion = 0;

	bool floating = false;
	int floatX = 0;
	int floatY = 0;
	int floatW = 0;
	int floatH = 0;
	std::vector<uint8_t> floatRgba;

	bool empty() const {
		return w <= 0 || h <= 0 || mask.size() < static_cast<size_t>(w) * static_cast<size_t>(h);
	}

	/** @brief True when at least one pixel is selected. */
	bool active() const {
		if (empty()) {
			return false;
		}
		for (uint8_t v : mask) {
			if (v) {
				return true;
			}
		}
		return false;
	}

	void clear() {
		mask.assign(static_cast<size_t>(std::max(0, w)) * static_cast<size_t>(std::max(0, h)), 0);
		clearFloat();
		++contentVersion;
	}

	void clearFloat() {
		floating = false;
		floatX = floatY = floatW = floatH = 0;
		floatRgba.clear();
	}

	void resize(int width, int height) {
		w = std::max(0, width);
		h = std::max(0, height);
		mask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
		clearFloat();
		++contentVersion;
	}
};

} // namespace ecs
} // namespace rigkit
