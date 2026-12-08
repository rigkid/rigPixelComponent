#pragma once

/**
 * @file
 * @brief Layer effects on a pixel layer (data only).
 * @details Color Overlay, Stroke, Drop Shadow. Evaluation lives in the composite path.
 */

#include "ecs/PropertyReflection.h"

#include <vector>

namespace rigkit {
namespace ecs {

/**
 * @brief Layer style payload on a layer entity (alongside CPixelLayer).
 * @details Opacity gates pixels+fx; Fill gates pixels only. Effects are Pi-cheap CPU bakes.
 */
struct CPixelLayerEffects {
	bool colorOverlay = false;
	float overlayR = 1.f, overlayG = 0.f, overlayB = 0.f, overlayA = 1.f;
	float overlayOpacity = 1.f;

	bool stroke = false;
	float strokeR = 0.f, strokeG = 0.f, strokeB = 0.f, strokeA = 1.f;
	float strokeOpacity = 1.f;
	int strokeSize = 1;

	bool dropShadow = false;
	float shadowR = 0.f, shadowG = 0.f, shadowB = 0.f, shadowA = 1.f;
	float shadowOpacity = 0.75f;
	int shadowOffsetX = 4;
	int shadowOffsetY = 4;
	int shadowBlur = 4;

	bool anyEnabled() const { return colorOverlay || stroke || dropShadow; }

	std::vector<sProp> GetProperties() {
		return {{0, "Color Overlay", EPT_BOOL, &colorOverlay},
				{1, "Overlay Opacity", EPT_FLOAT, &overlayOpacity},
				{2, "Stroke", EPT_BOOL, &stroke},
				{3, "Stroke Size", EPT_INT, &strokeSize},
				{4, "Drop Shadow", EPT_BOOL, &dropShadow},
				{5, "Shadow Opacity", EPT_FLOAT, &shadowOpacity}};
	}
};

} // namespace ecs
} // namespace rigkit
