#include "PixelEffectRegistry.h"

#include "ecs/MEcs.h"
#include "EntityProperty.h"

#include <algorithm>
#include <cmath>

namespace rigkit {
namespace pixel {
namespace {

constexpr float kDriveEps = 1e-5f;

bool optionsEmpty(const std::string& json) {
	return json.empty() || json == "{}";
}

} // namespace

std::string PixelEffectRegistry::keyOf(ecs::PixelEffectPhase phase, const std::string& id) {
	std::string key;
	key.reserve(id.size() + 2);
	key.push_back(static_cast<char>('0' + static_cast<int>(phase)));
	key.push_back('\0');
	key += id;
	return key;
}

void PixelEffectRegistry::registerEffect(PixelEffectCodec codec) {
	if (codec.id.empty()) {
		return;
	}
	std::string key = keyOf(codec.phase, codec.id);
	const auto it = m_byKey.find(key);
	if (it == m_byKey.end()) {
		m_order.push_back(key);
		m_byKey.emplace(std::move(key), std::move(codec));
		return;
	}
	it->second = std::move(codec);
}

const PixelEffectCodec* PixelEffectRegistry::findEffect(ecs::PixelEffectPhase phase,
														const std::string& id) const {
	const auto it = m_byKey.find(keyOf(phase, id));
	return it == m_byKey.end() ? nullptr : &it->second;
}

std::vector<const PixelEffectCodec*> PixelEffectRegistry::catalog() const {
	std::vector<const PixelEffectCodec*> out;
	out.reserve(m_order.size());
	for (const std::string& key : m_order) {
		const auto it = m_byKey.find(key);
		if (it != m_byKey.end()) {
			out.push_back(&it->second);
		}
	}
	return out;
}

std::string PixelEffectRegistry::defaultOptionsJson(ecs::PixelEffectPhase phase,
													const std::string& id) const {
	const PixelEffectCodec* codec = findEffect(phase, id);
	if (!codec || !codec->defaultOptionsJson) {
		return "{}";
	}
	std::string json = codec->defaultOptionsJson();
	return json.empty() ? std::string("{}") : json;
}

void PixelEffectRegistry::pullEffectDriveSlots(ecs::CPixelEffectChain& chain) const {
	chain.ensureStepIds();
	std::vector<ecs::PixelDriveSlot> next;
	next.reserve(chain.steps.size() * 4);
	for (auto& step : chain.steps) {
		const PixelEffectCodec* codec = findEffect(step.phase, step.effectId);
		if (codec && optionsEmpty(step.optionsJson)) {
			step.optionsJson = defaultOptionsJson(step.phase, step.effectId);
		}
		// Step-level field shared by every effect: lives on the step, not optionsJson.
		ecs::PixelDriveSlot opacity;
		opacity.stepId = step.id;
		opacity.key = "opacity";
		opacity.propName = "#" + std::to_string(step.id) + "." + step.effectId + ".opacity";
		opacity.type = EPT_FLOAT;
		opacity.f = step.opacity;
		opacity.baseF = step.opacity;
		next.push_back(std::move(opacity));
		if (codec && codec->pullDriveSlots) {
			codec->pullDriveSlots(step, next);
		}
	}
	chain.driveSlots = std::move(next);
	rigkit::ecs::invalidateEntityPropertyCache();
}

bool PixelEffectRegistry::flushEffectDriveSlots(ecs::CPixelEffectChain& chain) const {
	bool changed = false;
	for (auto& step : chain.steps) {
		for (const auto& slot : chain.driveSlots) {
			if (slot.stepId != step.id || slot.key != "opacity") {
				continue;
			}
			if (slot.type == EPT_FLOAT && std::abs(slot.f - slot.baseF) > kDriveEps &&
				std::abs(step.opacity - slot.f) > kDriveEps) {
				step.opacity = std::clamp(slot.f, 0.f, 1.f);
				changed = true;
			}
		}
		const PixelEffectCodec* codec = findEffect(step.phase, step.effectId);
		if (codec && codec->flushDriveSlots && codec->flushDriveSlots(step, chain.driveSlots)) {
			changed = true;
		}
	}
	return changed;
}

bool PixelEffectRegistry::pollEffects(MEcs& ecs, ecs::CPixelEffectChain& chain, float dt) const {
	bool fresh = false;
	for (const std::string& key : m_order) {
		const auto it = m_byKey.find(key);
		if (it != m_byKey.end() && it->second.poll && it->second.poll(ecs, chain, dt)) {
			fresh = true;
		}
	}
	return fresh;
}

PixelEffectRegistry& effectRegistry(MEcs& ecs) {
	return ecs.hostCtx().emplace<PixelEffectRegistry>();
}

const PixelEffectRegistry& effectRegistry(const MEcs& ecs) {
	return const_cast<MEcs&>(ecs).hostCtx().emplace<PixelEffectRegistry>();
}

void pullEffectDriveSlots(MEcs& host, ecs::CPixelEffectChain& chain) {
	effectRegistry(host).pullEffectDriveSlots(chain);
}

bool flushEffectDriveSlots(MEcs& host, ecs::CPixelEffectChain& chain) {
	return effectRegistry(host).flushEffectDriveSlots(chain);
}

} // namespace pixel
} // namespace rigkit
