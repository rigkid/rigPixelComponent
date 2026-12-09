#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ecs/PropertyReflection.h"
#include "CPixelLayer.h"

namespace rigkit {
namespace ecs {

/** @brief Effect chain phase: Image reads and rewrites the raster, Draw paints over it, Generate
 * creates it. */
enum class PixelEffectPhase { Image = 0, Draw = 1, Generate = 2 };

/// `parentStep` value meaning "read the preceding step".
inline constexpr uint32_t kPixelEffectNoParent = 0xFFFFFFFFu;
/// `maskEntity` value meaning "no mask - the step lands on the whole canvas".
inline constexpr uint32_t kPixelEffectNoMask = 0xFFFFFFFFu;

struct CPixelEffectStep {
	/// Speaks `rig.pixel.effect_chain` step (`stage`  <->  phase image/draw/generate).
	PixelEffectPhase phase = PixelEffectPhase::Image;
	std::string effectId;
	bool enabled = true;
	/// Effect-specific settings as JSON object text (portable; no ImGui / handles).
	std::string optionsJson = "{}";
	/// Stable id within the chain; survives reorder. Allocated from `CPixelEffectChain::nextId`.
	uint32_t id = 0;
	/**
	 * @brief Id of the step whose result feeds this one, or `kPixelEffectNoParent`.
	 * @details Dataflow, not containment - steps sharing a `parentStep` each read that
	 * same result, which is how a chain branches. The renderer honors it: a step naming
	 * a parent reads that step's cached result instead of the running canvas, and its
	 * output always composites back over the running canvas with per-pixel alpha
	 * (Normal + opacity 1 = source-over, not replace - a branch is a layer return).
	 * Ids that don't resolve (forward / stale) fall back to the preceding step.
	 */
	uint32_t parentStep = kPixelEffectNoParent;
	/// How this step writes into the chain raster (Normal+1 = straight replace).
	int blendMode = static_cast<int>(BlendMode::Normal);
	float opacity = 1.f;
	/**
	 * @brief Entity that bakes a compositor luma mask, or `kPixelEffectNoMask`.
	 * @details Accepts `CPixelMaskPath` (drawn / found region) or `CPixelColorSelect`.
	 * The renderer bakes at canvas size and gates the step's blend write by mask luma
	 * (pixel_sort can also use the mask as interval membership). Unresolvable
	 * entities degrade to unmasked.
	 */
	uint32_t maskEntity = kPixelEffectNoMask;
	bool maskInvert = false;
	/// Box-blur radius on the baked mask in canvas px (soft region edge).
	float maskFeather = 0.f;
};

/**
 * @brief Runtime mirror of a numeric step option for node-graph @c ref\.* writes.
 * @details Not serialized - rebuilt from `optionsJson` via `pullEffectDriveSlots`.
 * Prop names are @c \#\<stepId\>\.\<effectId\>\.\<key\> (stable across reorder).
 */
struct PixelDriveSlot {
	uint32_t stepId = 0;
	std::string key;
	std::string propName;
	float f = 0.f;
	int i = 0;
	bool b = false;
	/// Value seen in `optionsJson` at pull time. A slot only writes back when a
	/// modulator has moved it off this baseline, so plain UI edits are not clobbered.
	float baseF = 0.f;
	int baseI = 0;
	bool baseB = false;
	propTypes type = EPT_FLOAT;
};

/**
 * @brief Ordered effect steps; each step carries its own `optionsJson`.
 */
struct CPixelEffectChain {
	std::vector<CPixelEffectStep> steps;
	/// Next id allocator for steps. Ids are never reused, so orphans stay orphans.
	uint32_t nextId = 1;
	/// Live float/int/bool knobs for modulators (see `pullEffectDriveSlots`).
	std::vector<PixelDriveSlot> driveSlots;

	/** @brief Give any step without an id one, so `parentStep` has something to name. */
	void ensureStepIds();

	std::vector<sProp> GetProperties() {
		std::vector<sProp> out;
		out.reserve(driveSlots.size());
		for (size_t n = 0; n < driveSlots.size(); ++n) {
			auto& s = driveSlots[n];
			void* data = &s.f;
			if (s.type == EPT_INT || s.type == EPT_UINT) {
				data = &s.i;
			} else if (s.type == EPT_BOOL) {
				data = &s.b;
			}
			out.push_back({static_cast<uint32_t>(n), s.propName, s.type, data});
		}
		return out;
	}
};

} // namespace ecs
} // namespace rigkit
