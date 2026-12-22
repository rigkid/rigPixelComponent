#pragma once

/**
 * @file
 * @brief Per-MEcs registry of pixel effect codecs (id, defaults, drive slots, runners).
 * @details An effect pack (rigPixelFx, or any third-party pack) files one
 * `PixelEffectCodec` per effect id in setup(). The pixel session (rigPixel) looks
 * effects up by `(phase, id)` instead of hard-coding them, and drive slots for node
 * graph writes are pulled and flushed through the codecs. The registry carries no
 * built-in effects, no GPU types, and no file IO. It is not a `.rig` document codec
 * and not an ECS Update/Draw system.
 */

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "CPixelEffectChain.h"
#include "CPixelRaster.h"

namespace rigkit {

class MEcs;

namespace ecs {
struct CPixelLayerMaskRaster;
}

namespace pixel {

/** @brief GPU ping-pong target owned by the effect pack; opaque to this registry. */
class GpuPingPong;

/**
 * @brief Inputs for one effect run on a raster.
 * @details `raster` is read and rewritten in place (CPU runners). `input` is the optional
 * branch source (a step's `In:` parent or the running canvas). Texture fields are opaque
 * backend ids (`rendering::TextureHandle::id`, 0 = none) so this data pack needs no GPU
 * header: `inputTex` is the branch or canvas picture a GENERATE runner may sample,
 * `maskTex` the baked step region mask, `heightTex` a host picture the effect asked for.
 * `mask` is the CPU copy of that mask. `bg` is the canvas colour (r, g, b, a) a DRAW
 * runner paints over. `context` is a per-document object the effect pack understands (the
 * session passes its temporal state); the registry never reads it.
 */
struct PixelEffectRun {
	const ecs::CPixelEffectStep* step = nullptr;
	ecs::CPixelWorkingRaster* raster = nullptr;
	const ecs::CPixelWorkingRaster* input = nullptr;
	int w = 0;
	int h = 0;
	float time = 0.f;
	const ecs::CPixelLayerMaskRaster* mask = nullptr;
	bool maskInvert = false;
	float bg[4] = {0.f, 0.f, 0.f, 1.f};
	unsigned long long inputTex = 0;
	unsigned long long maskTex = 0;
	unsigned long long heightTex = 0;
	void* context = nullptr;
};

/**
 * @brief One effect: identity, defaults, drive slots, and optional runners.
 * @details Only `id`, `phase`, and `label` are required. Every function member may be
 * empty: no `defaultOptionsJson` means "{}", no drive hooks means the step exposes only
 * the generic `opacity` slot. The session runs a step through `gpuRun` (GPU chain walk) or
 * `cpuRun` (CPU chain walk); a codec with neither cannot run that step, and a chain
 * holding one fails the walk that needs it.
 */
struct PixelEffectCodec {
	std::string id;
	std::string label;
	/// Menu group, e.g. "Image", "Draw", "Generate", "Compression".
	std::string group;
	ecs::PixelEffectPhase phase = ecs::PixelEffectPhase::Image;
	/// Options object text for a new step. Empty function means "{}".
	std::function<std::string()> defaultOptionsJson;
	/// Append this step's tweakable options as drive slots (not the generic `opacity`).
	std::function<void(const ecs::CPixelEffectStep&, std::vector<ecs::PixelDriveSlot>&)>
		pullDriveSlots;
	/// Write moved slots for this step back into `optionsJson`. True when the step changed.
	std::function<bool(ecs::CPixelEffectStep&, const std::vector<ecs::PixelDriveSlot>&)>
		flushDriveSlots;
	/// CPU runner. Returns false when the effect could not run on this raster.
	std::function<bool(MEcs&, const PixelEffectRun&)> cpuRun;
	/// GPU runner into resident ping-pong. Returns false to fall back to `cpuRun`.
	std::function<bool(MEcs&, const PixelEffectRun&, GpuPingPong&)> gpuRun;
	/// Per-update hook (live feeds, clocks). True when new picture data arrived.
	std::function<bool(MEcs&, ecs::CPixelEffectChain&, float dt)> poll;
	/// Reads the document clock, so the session must re-render every frame.
	bool needsClock = false;
	/// Has a `gpuRun`; lets menus mark it without calling anything.
	bool hasGpu = false;
};

/**
 * @brief Effect codecs keyed by `(phase, id)` for one MEcs host.
 * @details Stored on ecs.hostCtx() so codecs survive MEcs::exchangeDocument().
 * Re-registering the same `(phase, id)` replaces the codec and keeps its menu position.
 */
class PixelEffectRegistry {
  public:
	void registerEffect(PixelEffectCodec codec);

	/** @return The codec for this effect, or null when none is registered. */
	const PixelEffectCodec* findEffect(ecs::PixelEffectPhase phase, const std::string& id) const;

	/** @brief Every codec in registration order (menu order). */
	std::vector<const PixelEffectCodec*> catalog() const;

	/** @brief Default options text for a new step; "{}" when unknown or not provided. */
	std::string defaultOptionsJson(ecs::PixelEffectPhase phase, const std::string& id) const;

	/**
	 * @brief Rebuild `chain.driveSlots` from each step (generic `opacity` plus codec slots).
	 * @details Gives every step an id, fills empty `optionsJson` from the codec default,
	 * and invalidates the entity property cache so the Properties panel re-reads.
	 */
	void pullEffectDriveSlots(ecs::CPixelEffectChain& chain) const;

	/**
	 * @brief Write modulator-moved slots back into the steps.
	 * @details A slot only writes when a modulator moved it off its pull-time baseline.
	 * @return True when any step changed (caller should dirty the canvas).
	 */
	bool flushEffectDriveSlots(ecs::CPixelEffectChain& chain) const;

	/**
	 * @brief Run every codec `poll` hook once.
	 * @return True when any codec reported new picture data.
	 */
	bool pollEffects(MEcs& host, ecs::CPixelEffectChain& chain, float dt) const;

  private:
	static std::string keyOf(ecs::PixelEffectPhase phase, const std::string& id);

	std::unordered_map<std::string, PixelEffectCodec> m_byKey;
	std::vector<std::string> m_order;
};

/** @brief Effect registry for @p ecs (created on first use). */
PixelEffectRegistry& effectRegistry(MEcs& ecs);
const PixelEffectRegistry& effectRegistry(const MEcs& ecs);

/** @brief `effectRegistry(ecs).pullEffectDriveSlots(chain)`. */
void pullEffectDriveSlots(MEcs& host, ecs::CPixelEffectChain& chain);
/** @brief `effectRegistry(ecs).flushEffectDriveSlots(chain)`. */
bool flushEffectDriveSlots(MEcs& host, ecs::CPixelEffectChain& chain);

} // namespace pixel
} // namespace rigkit
