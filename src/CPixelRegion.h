#pragma once

#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"
#include "CPath.h"

namespace rigkit {
namespace ecs {

/** @brief How a found or drawn region outline is stored. */
enum class PixelRegionFit : int {
	Loose = 0,	  ///< RDP-simplified polyline
	Polyline = 1, ///< Flattened LineTo contour
	Curves = 2	  ///< Potrace cubics kept
};

/** @brief Stroke fill baked inside the region for SVG export. */
enum class PixelRegionFill : int {
	None = 0,
	Hatch = 1,
	CrossHatch = 2,
	Stipple = 3,
	Flow = 4,
	Outline = 5,
	Paint = 6 ///< brush-stroke daubs (PaintStrokes finder)
};

/**
 * @brief Feeder region settings + baked fill strokes (canvas px).
 * @details Outline lives on the same entity as `CPixelMaskPath`. Fill strokes
 * are packed polylines (`fillCounts[i]` points from `fillXy`).
 */
struct CPixelRegion {
	std::string name = "Region";
	int fit = static_cast<int>(PixelRegionFit::Polyline);
	int fill = static_cast<int>(PixelRegionFill::None);
	float paintBrushWidth = 4.f; ///< canvas-px stroke width for Paint fill
	float colorR = 0.f;
	float colorG = 0.f;
	float colorB = 0.f;
	std::vector<float> fillXy;
	std::vector<int> fillCounts;
	CPath outline; ///< Found/drawn contour; cubics kept for Fit::Curves
	int contentVersion = 0;

	int propFillStrokes = 0;

	std::vector<sProp> GetProperties() {
		static constexpr const char* kFits[] = {"Loose", "Polyline", "Curves"};
		static constexpr const char* kFills[] = {"None", "Hatch",	"CrossHatch", "Stipple",
												 "Flow", "Outline", "Paint"};
		propFillStrokes = static_cast<int>(fillCounts.size());
		return {{0, "Name", EPT_STRING, &name},
				{1, "Fit", EPT_ENUM, &fit, kFits, 3},
				{2, "Fill", EPT_ENUM, &fill, kFills, 7},
				{3, "Paint Brush Width", EPT_FLOAT, &paintBrushWidth},
				{4, "Color R", EPT_FLOAT, &colorR},
				{5, "Color G", EPT_FLOAT, &colorG},
				{6, "Color B", EPT_FLOAT, &colorB},
				{7, "Fill Strokes", EPT_INT, &propFillStrokes}};
	}
};

} // namespace ecs
} // namespace rigkit
