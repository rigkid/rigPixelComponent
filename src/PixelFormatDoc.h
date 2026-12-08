#pragma once

/**
 * @file
 * @brief Portable layered / flat raster IR for PixelDoc side-format codecs.
 * @details Side-format codecs (still, PSD, PDF, ...) fill or consume this bag.
 * PixelDoc commits it into ECS layers or fills it from the live session.
 * Not an ECS component and not a `.rig` document codec.
 */

#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {
namespace pixel {

/**
 * @brief One raster / section record in a PixelFormatDoc.
 * @details Bounds are document pixels. `samples` is tightly packed 8-bit at
 * `w` x `h`: RGB docs use R,G,B,A; CMYK docs use C,M,Y,K (no per-pixel alpha).
 * `blendMode` matches `ecs::BlendMode` ordinals (`CRenderBlend.h`).
 * `sectionType` mirrors Photoshop lsct: 0 = raster, 1 = open folder,
 * 2 = closed folder, 3 = bounding divider.
 */
struct FormatLayer {
	std::string name = "Layer";
	bool visible = true;
	float opacity = 1.f;
	bool clipping = false;
	int blendMode = 0;
	int sectionType = 0;
	int left = 0;
	int top = 0;
	int w = 0;
	int h = 0;
	std::vector<uint8_t> samples;

	bool hasMask = false;
	int maskLeft = 0;
	int maskTop = 0;
	int maskW = 0;
	int maskH = 0;
	std::vector<uint8_t> maskLuma;
	bool maskDefaultWhite = true;
};

/**
 * @brief Side-format raster document exchanged with PixelFormatRegistry codecs.
 * @details Layered formats (PSD) use `layers`. Flat still / PDF export uses
 * `present` (`width` x `height` x 4). `colorMode` matches Photoshop: 3 = RGB,
 * 4 = CMYK.
 */
struct FormatDoc {
	int width = 0;
	int height = 0;
	int colorMode = 3;
	std::vector<FormatLayer> layers;
	std::vector<uint8_t> present;
	std::string presentIccPath;
};

} // namespace pixel
} // namespace rigkit
