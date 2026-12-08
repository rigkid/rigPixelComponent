#pragma once

#include <string>
#include "CPixelBrush.h"

namespace rigkit {
namespace pixel {

/** @brief Seed the built-in General Brushes group (procedural round/soft/ink/airbrush/spatter). */
void seedDefaultBrushLibrary(ecs::CPixelBrushLibrary& out);

/** @brief Ensure `group` appears in `lib.groups` without duplicating it. */
void ensureBrushGroup(ecs::CPixelBrushLibrary& lib, const std::string& group);

} // namespace pixel
} // namespace rigkit
