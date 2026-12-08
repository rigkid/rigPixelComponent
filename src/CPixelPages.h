#pragma once

#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {
namespace ecs {

/**
 * @brief One artboard page inside a pixel document (ofxDocumentKit page subset).
 * @details Size is pixels. Active page bridges to `CPixelCanvas` width/height.
 */
struct CPixelPage {
	std::string name = "Page";
	int index = 0;
	int width = 640;
	int height = 480;
};

/**
 * @brief Page list on the pixel scene root - data only.
 */
struct CPixelPages {
	std::vector<CPixelPage> pages;
	int activePageIndex = 0;

	int propPageCount = 0;

	std::vector<sProp> GetProperties() {
		propPageCount = static_cast<int>(pages.size());
		return {{0, "Pages", EPT_INT, &propPageCount},
				{1, "Active Page", EPT_INT, &activePageIndex}};
	}
};

} // namespace ecs
} // namespace rigkit
