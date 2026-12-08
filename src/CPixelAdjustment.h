#pragma once

/**
 * @file
 * @brief Non-destructive colour adjustment on a pixel layer (`PixelLayerKind::Adjustment`).
 * @details Data only. Curves remaps use `CCurve` (same POD as `rig.anim.curve`);
 * Levels uses input/output black-white + midtone gamma (0..1 domain).
 * Brightness/Contrast and Hue/Saturation mirror the IMAGE filter knobs.
 * Evaluation lives in the host composite path.
 */

#include "ecs/PropertyReflection.h"
#include "CCurve.h"

namespace rigkit {
namespace ecs {

/** @brief Which adjustment the layer runs. Append only. */
enum class PixelAdjustmentKind {
	Curves = 0,				///< Master + per-channel transfer curves (RGB or CMYK)
	Levels = 1,				///< Input/output levels with midtone gamma
	BrightnessContrast = 2, ///< Brightness, contrast, saturation, gamma
	HueSaturation = 3		///< Hue shift + saturation multiplier + lightness
};

/**
 * @brief Adjustment payload on a layer entity (alongside `CPixelLayer`).
 * @details For Curves: `master` remaps every colour channel first, then
 * `channels[0..n]` remap R/G/B (n=3) or C/M/Y/K (n=4). Alpha is never remapped.
 * For Levels: `inBlack`/`inWhite`/`inGamma`/`outBlack`/`outWhite` remap every
 * colour sample the same way (master Levels). Document `PixelColorMode` chooses
 * which labels the editor shows for Curves; the POD keeps four channel slots so
 * RGB and CMYK documents share one component.
 * Brightness/Contrast and Hue/Saturation use the float fields below; unused
 * fields stay at identity defaults.
 */
struct CPixelAdjustment {
	int kind = static_cast<int>(PixelAdjustmentKind::Curves);
	CCurve master{};
	CCurve channels[4]{};
	float inBlack = 0.f;
	float inWhite = 1.f;
	float inGamma = 1.f;
	float outBlack = 0.f;
	float outWhite = 1.f;
	float brightness = 0.f;
	float contrast = 1.f;
	float saturation = 1.f;
	float gamma = 1.f;
	float hue = 0.f;		   ///< Degrees, typically -180..180
	float hslSaturation = 1.f; ///< 0 = grey, 1 = unchanged
	float lightness = 0.f;	   ///< -1..1 toward black/white

	std::vector<sProp> GetProperties() {
		static constexpr const char* kKinds[] = {"Curves", "Levels", "Brightness/Contrast",
												 "Hue/Saturation"};
		return {{0, "Kind", EPT_ENUM, &kind, kKinds, 4},
				{1, "In Black", EPT_FLOAT, &inBlack},
				{2, "In White", EPT_FLOAT, &inWhite},
				{3, "In Gamma", EPT_FLOAT, &inGamma},
				{4, "Out Black", EPT_FLOAT, &outBlack},
				{5, "Out White", EPT_FLOAT, &outWhite},
				{6, "Brightness", EPT_FLOAT, &brightness},
				{7, "Contrast", EPT_FLOAT, &contrast},
				{8, "Saturation", EPT_FLOAT, &saturation},
				{9, "Gamma", EPT_FLOAT, &gamma},
				{10, "Hue", EPT_FLOAT, &hue},
				{11, "HSL Saturation", EPT_FLOAT, &hslSaturation},
				{12, "Lightness", EPT_FLOAT, &lightness}};
	}
};

} // namespace ecs
} // namespace rigkit
