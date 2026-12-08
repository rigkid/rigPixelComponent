#pragma once

/**
 * @file
 * @brief GENERATE Text seam - settings live on the chain; a font codec (e.g.
 * rigPixelPlotter when rigVarFont is linked) installs outline and GPU fill hooks.
 */

#include "CPixelEffectChain.h"

#include <glm/vec2.hpp>
#include <vector>

namespace rigkit {
namespace pixel {

struct TextFontAxis {
	char tag[5]{};
	char name[64]{};
	float min = 0.f;
	float max = 1.f;
	float def = 0.f;
};

using TextOutlineFn = void (*)(const ecs::TextGenSettings& s, float w, float h,
							   std::vector<std::vector<glm::vec2>>& out);
using TextFontInspectFn = int (*)(const char* fontPath, TextFontAxis* out, int cap);
/**
 * @brief Paint filled GENERATE Text into the currently bound draw framebuffer.
 * @details Viewport is already `w`×`h`. Returns true when Slug or the atlas path
 * drew. Pi / GLES2 uses the atlas (or fails so the CPU even-odd fill runs).
 */
using TextGpuFillFn = bool (*)(const ecs::TextGenSettings& s, int w, int h);

inline TextOutlineFn& textOutlineBuilderSlot() {
	static TextOutlineFn fn = nullptr;
	return fn;
}
inline void setTextOutlineBuilder(TextOutlineFn fn) {
	textOutlineBuilderSlot() = fn;
}
inline TextOutlineFn textOutlineBuilder() {
	return textOutlineBuilderSlot();
}

inline TextFontInspectFn& textFontInspectSlot() {
	static TextFontInspectFn fn = nullptr;
	return fn;
}
inline void setTextFontInspect(TextFontInspectFn fn) {
	textFontInspectSlot() = fn;
}
inline TextFontInspectFn textFontInspect() {
	return textFontInspectSlot();
}

inline TextGpuFillFn& textGpuFillSlot() {
	static TextGpuFillFn fn = nullptr;
	return fn;
}
inline void setTextGpuFill(TextGpuFillFn fn) {
	textGpuFillSlot() = fn;
}
inline TextGpuFillFn textGpuFill() {
	return textGpuFillSlot();
}

} // namespace pixel
} // namespace rigkit
