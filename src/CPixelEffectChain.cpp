#include "CPixelEffectChain.h"

namespace rigkit {
namespace ecs {

void CPixelEffectChain::ensureStepIds() {
	for (auto& step : steps) {
		if (step.id == 0) {
			step.id = nextId++;
		} else if (step.id >= nextId) {
			nextId = step.id + 1;
		}
	}
}

} // namespace ecs
} // namespace rigkit
