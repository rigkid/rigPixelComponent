#include "rigPixelComponent.h"

#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "ecs/MEcs.h"
#include "CPixelAdjustment.h"
#include "CPixelBrush.h"
#include "CPixelCanvas.h"
#include "CPixelColorSelect.h"
#include "CPixelEffectChain.h"
#include "CPixelLayer.h"
#include "CPixelLayerEffects.h"
#include "CPixelMapOutput.h"
#include "CPixelMaskPath.h"
#include "CPixelPages.h"
#include "CPixelRaster.h"
#include "CPixelRegion.h"
#include "CPixelSelection.h"
#include "CPixelWarpGrid.h"

#include <spdlog/spdlog.h>

namespace rigkit {

rigPixelComponent::rigPixelComponent() : IPack("rigPixelComponent") {}

bool rigPixelComponent::init() {
	spdlog::info("[rigPixelComponent] init (data-only)");
	return true;
}

void rigPixelComponent::setup() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	ecs->registerComponent<ecs::CPixelBrush>("PixelBrush", true);
	ecs->registerComponent<ecs::CPixelBrushLibrary>("PixelBrushLibrary", true);
	ecs->registerComponent<ecs::CPixelCanvas>("PixelCanvas", true);
	ecs->registerComponent<ecs::CPixelEffectChain>("PixelEffectChain", true);
	ecs->registerComponent<ecs::CPixelWorkingRaster>("PixelWorkingRaster", true);
	ecs->registerComponent<ecs::CPixelOutputRaster>("PixelOutputRaster", true);
	ecs->registerComponent<ecs::CPixelLayer>("PixelLayer", true);
	ecs->registerComponent<ecs::CPixelAdjustment>("PixelAdjustment", true);
	ecs->registerComponent<ecs::CPixelLayerEffects>("PixelLayerEffects", true);
	ecs->registerComponent<ecs::CPixelLayerRaster>("PixelLayerRaster", true);
	ecs->registerComponent<ecs::CPixelLayerMaskRaster>("PixelLayerMaskRaster", true);
	ecs->registerComponent<ecs::CPixelMaskPath>("PixelMaskPath", true);
	ecs->registerComponent<ecs::CPixelColorSelect>("PixelColorSelect", true);
	ecs->registerComponent<ecs::CPixelRegion>("PixelRegion", true);
	ecs->registerComponent<ecs::CPixelSelection>("PixelSelection", false);
	ecs->registerComponent<ecs::CPixelPages>("PixelPages", true);
	ecs->registerComponent<ecs::CPixelComposite>("PixelComposite", true);
	ecs->registerComponent<ecs::CPixelCompositeRaster>("PixelCompositeRaster", true);
	ecs->registerComponent<ecs::CPixelMapOutput>("PixelMapOutput", true);
	ecs->registerComponent<ecs::CPixelVideoTexture>("PixelVideoTexture", true);
	ecs->registerComponent<ecs::CPixelWarpGrid>("PixelWarpGrid", true);

	// .rig codecs for these PODs are filed by rigPixel (the code pack); effect codecs by
	// rigPixelFx.
	spdlog::info("[rigPixelComponent] registered pixel component types");
}

} // namespace rigkit

namespace {
struct rigPixelComponentRegistrar {
	rigPixelComponentRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigPixelComponent", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigPixelComponent>());
		});
	}
};
static rigPixelComponentRegistrar rigPixelComponent_auto_reg;
} // namespace
