#pragma once

#include <string>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/** @brief Document buffer mode — RGB layers vs native CMYK8 layers. */
enum class PixelColorMode : uint8_t { RGB = 0, CMYK = 1 };

/**
 * @brief Pixel canvas meta + dirty flags for the effect pipeline.
 * @details No FBO / GPU handles - present buffers live in CPixelOutputRaster.
 * `colorMode` is the layer-store mode (not the ICC Dest profile on CProject).
 */
struct CPixelCanvas {
	int width = 640;
	int height = 480;
	int colorMode = static_cast<int>(PixelColorMode::RGB);
	float bgR = 1.f;
	float bgG = 1.f;
	float bgB = 1.f;
	float bgA = 1.f;
	std::string title = "Untitled";
	bool exportWithTimestamp = true;
	bool preferGpu = true; ///< IMAGE / DRAW / GENERATE stay on the GPU when available
	/// Host owns width and height. Media open and the live tick must not replace them.
	bool sizeLocked = false;
	bool sourceDirty = true;
	bool imageFiltersDirty = true;
	bool drawFiltersDirty = true;
	bool needsRender = true;

	bool isCmyk() const { return colorMode == static_cast<int>(PixelColorMode::CMYK); }

	void markAllDirty() {
		sourceDirty = true;
		imageFiltersDirty = true;
		drawFiltersDirty = true;
		needsRender = true;
	}

	std::vector<sProp> GetProperties() {
		static constexpr const char* kModeNames[] = {"RGB", "CMYK"};
		return {{0, "Width", EPT_INT, &width},
				{1, "Height", EPT_INT, &height},
				{2, "Color Mode", EPT_ENUM, &colorMode, kModeNames, 2},
				{3, "Bg R", EPT_FLOAT, &bgR},
				{4, "Bg G", EPT_FLOAT, &bgG},
				{5, "Bg B", EPT_FLOAT, &bgB},
				{6, "Bg A", EPT_FLOAT, &bgA},
				{7, "Title", EPT_STRING, &title},
				{8, "Export Timestamp", EPT_BOOL, &exportWithTimestamp},
				{9, "Prefer GPU", EPT_BOOL, &preferGpu}};
	}
};

} // namespace ecs
} // namespace rigkit
