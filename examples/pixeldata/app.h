#pragma once

#include "core/U_core.h"

class PixelDataApp : public rigkit::IApp {
  public:
	PixelDataApp();
	void setup() override;
	void update(float dt) override;
	void draw() override;

  private:
	bool m_capture = false;
	int m_frames = 0;
};
