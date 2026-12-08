#pragma once

#include "core/pack/IPack.h"

namespace rigkit {

/**
 * @brief Pixel domain data pack - POD components and format registry seam.
 */
class rigPixelComponent : public IPack {
  public:
	rigPixelComponent();
	bool init() override;
	void setup() override;
};

} // namespace rigkit
