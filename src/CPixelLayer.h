#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"
#include "CRenderBlend.h"

namespace rigkit {
namespace ecs {

enum class PixelLayerKind {
	Plot = 0,		  ///< Protected plot canvas (from DRAW pipeline)
	OverlayImage = 1, ///< Loaded RGBA image
	Solid = 2,
	Group = 3,	   ///< Bake-group: children composite into this, then blit (ofx MaskSource::None)
	Adjustment = 4 ///< Non-destructive colour remap (`CPixelAdjustment`); no paint raster
};

/**
 * @brief Mask source - thin ofxCompositorKit MaskSource subset (Pi-cheap).
 * @details ImageLuma = paint/FBO luma. LayerAlpha = another layer/group alpha
 * (SubtreeAlpha without OF ceremony). PathEntity = bake `CPixelMaskPath` into
 * `CPixelLayerMaskRaster` (sampled as luma). ColorSelect = bake
 * `CPixelColorSelect` into the same luma raster the compositor already samples
 * (`rig.pixel.layer` still writes `path` + the entity — color select is a mask
 * entity, not a new contract enum).
 */
enum class PixelMaskSource {
	None = 0,
	ImageLuma = 1,
	LayerAlpha = 2,
	PathEntity = 3,
	ColorSelect = 4
};

inline constexpr uint32_t kPixelLayerNoParent = 0xFFFFFFFFu;

/**
 * @brief One compositor layer - data only.
 * @details Plot is protected. Groups bake children (same parent) then blend onto the stack.
 * `parent` stores EnTT entity id or kPixelLayerNoParent for roots.
 */
struct CPixelLayer {
	std::string name = "Layer";
	int index = 0; ///< Draw order among siblings (bottom to top)
	bool visible = true;
	bool locked = false;		 ///< Editor guard - does not affect GPU
	bool protectedLayer = false; ///< Plot layer - not deletable
	PixelLayerKind kind = PixelLayerKind::OverlayImage;
	int blendMode = static_cast<int>(BlendMode::Normal);
	float opacity = 1.f;
	float fillOpacity = 1.f; ///< Pixel coverage only (`opacity` also gates effects)
	int labelColor = 0;		 ///< 0 = none, 1..7 = Red..Violet (organizational)
	std::string imagePath;	 ///< Runtime cache; persist via `image` + `CAssetRef`
	uint32_t image = kPixelLayerNoParent;
	float solidR = 1.f, solidG = 1.f, solidB = 1.f, solidA = 1.f;

	int maskSource = static_cast<int>(PixelMaskSource::None);
	std::string maskPath;						   ///< Runtime luma path; persist via `maskAsset`
	uint32_t maskAsset = kPixelLayerNoParent;	   ///< Luma `CAssetRef` entity
	uint32_t maskLayer = kPixelLayerNoParent;	   ///< LayerAlpha: source layer/group entity id
	uint32_t maskPathEntity = kPixelLayerNoParent; ///< PathEntity: CPixelMaskPath entity id
	bool invertMask = false;
	bool maskLinked = true; ///< Layer/mask move together when true
	/**
	 * @brief Clip this layer to another layer's coverage (Photoshop-style clipping).
	 * @details Absent / `kPixelLayerNoParent` = unclipped. Host UI may default
	 * Alt-click to the sibling below by writing that entity id - the field is
	 * not limited to that sibling.
	 */
	uint32_t clipTo = kPixelLayerNoParent;

	uint32_t parent = kPixelLayerNoParent; ///< Parent group entity id, or none
	int contentVersion = 0;		///< Bump when raster / mask / solid / children bake changes
	bool groupBakeDirty = true; ///< Group: rebuild baked child stack

	std::vector<sProp> GetProperties() {
		// Chrome (name / visible / blend / order) lives on CName / CLayer /
		// CRenderVisibility / CRenderBlend — do not re-own it here.
		return {
			{0, "Solid R", EPT_FLOAT, &solidR},		   {1, "Solid G", EPT_FLOAT, &solidG},
			{2, "Solid B", EPT_FLOAT, &solidB},		   {3, "Solid A", EPT_FLOAT, &solidA},
			{4, "Invert Mask", EPT_BOOL, &invertMask}, {5, "Fill Opacity", EPT_FLOAT, &fillOpacity},
			{6, "Label Color", EPT_INT, &labelColor},  {7, "Mask Linked", EPT_BOOL, &maskLinked},
			{8, "Clip To", EPT_UINT, &clipTo}};
	}
};

/** @brief Interleaved layer store: RGBA8 (screen) or CMYK8 (press). */
enum class PixelRasterFormat : uint8_t { RGBA8 = 0, CMYK8 = 1 };

/**
 * @brief Per-layer buffer for overlays / baked groups (not for the Plot layer).
 * @details `rgba` holds 4 samples/pixel for both formats (name kept for call-site
 * stability; when `format` is CMYK8 the samples are C,M,Y,K).
 */
struct CPixelLayerRaster {
	int w = 0;
	int h = 0;
	int format = static_cast<int>(PixelRasterFormat::RGBA8);
	std::vector<uint8_t> rgba;

	bool empty() const { return w <= 0 || h <= 0 || rgba.size() < static_cast<size_t>(w * h * 4); }

	bool isCmyk() const { return format == static_cast<int>(PixelRasterFormat::CMYK8); }

	void resize(int width, int height) {
		w = width;
		h = height;
		rgba.assign(static_cast<size_t>(w * h * 4), 0);
	}

	void resize(int width, int height, PixelRasterFormat fmt) {
		format = static_cast<int>(fmt);
		resize(width, height);
	}

	std::vector<sProp> GetProperties() {
		static constexpr const char* kFmt[] = {"RGBA8", "CMYK8"};
		return {{0, "Width", EPT_INT, &w},
				{1, "Height", EPT_INT, &h},
				{2, "Format", EPT_ENUM, &format, kFmt, 2}};
	}
};

/**
 * @brief Optional luminance mask raster (alpha multiplier). Handles stay out - bytes only.
 */
struct CPixelLayerMaskRaster {
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba; ///< RGBA; luma = 0.299R+0.587G+0.114B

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

/**
 * @brief Composite meta on the scene root.
 */
struct CPixelComposite {
	bool enabled = true;
	bool dirty = true;

	std::vector<sProp> GetProperties() { return {{0, "Enabled", EPT_BOOL, &enabled}}; }
};

/**
 * @brief Final present/export raster after layer composite.
 */
struct CPixelCompositeRaster {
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
