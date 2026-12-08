#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/**
 * @brief Projector frame that holds separately placed video textures.
 * @details One output, not the plot canvas. Each `CPixelVideoTexture` is a
 * rectangle on this frame (origin top-left, Y down, 0–1).
 */
struct CPixelMapOutput {
	bool enabled = false;
	int width = 1920;
	int height = 1080;

	std::vector<sProp> GetProperties() {
		return {{0, "Enabled", EPT_BOOL, &enabled},
				{1, "Width", EPT_INT, &width},
				{2, "Height", EPT_INT, &height}};
	}
};

/**
 * @brief One video file drawn into the projection output.
 * @details `x,y,w,h` are normalized on `CPixelMapOutput` (0–1, Y down).
 * Playback clocks stay in systems — `time` is the last presented second.
 */
struct CPixelVideoTexture {
	std::string label = "Video";
	std::string mediaPath;
	/// When set, the slot shows the plot canvas instead of `mediaPath`.
	bool main = false;
	bool loop = true;
	float time = 0.f;
	float x = 0.f;
	float y = 0.f;
	float w = 1.f;
	float h = 1.f;
	int index = 0;

	std::vector<sProp> GetProperties() {
		return {{0, "Label", EPT_STRING, &label}, {1, "Media Path", EPT_STRING, &mediaPath},
				{2, "Main", EPT_BOOL, &main},	  {3, "Loop", EPT_BOOL, &loop},
				{4, "X", EPT_FLOAT, &x},		  {5, "Y", EPT_FLOAT, &y},
				{6, "W", EPT_FLOAT, &w},		  {7, "H", EPT_FLOAT, &h},
				{8, "Index", EPT_INT, &index}};
	}
};

} // namespace ecs
} // namespace rigkit
