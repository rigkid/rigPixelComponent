#pragma once

#include "CPixelWarpGrid.h"

#include <vector>

namespace rigkit {
namespace pixel {

/** @brief Tessellated warp vertex. `x,y` and `u,v` are 0–1. */
struct WarpVert {
	float x = 0.f;
	float y = 0.f;
	float u = 0.f;
	float v = 0.f;
};

inline constexpr int kWarpMinAnchors = 2;
inline constexpr int kWarpMaxAnchors = 9;

/**
 * @brief Fill a unit quad: output corners match content corners.
 * @details Untouched present looks like a screen quad. Spans parked at thirds.
 */
void warpResetUnit(ecs::CPixelWarpGrid& g);

/** @brief Rectangle in output space, content still 0–1. */
void warpFromRect(ecs::CPixelWarpGrid& g, float x, float y, float w, float h);

/**
 * @brief Row-major lattice. `uv` may be null (implicit from the grid).
 * @param xy 2 floats per anchor. `uv` 2 floats per anchor when set.
 */
void warpFromRowMajor(ecs::CPixelWarpGrid& g, int cols, int rows, const float* xy, const float* uv);

/**
 * @brief Quad in TL, TR, BR, BL order (KidVJ pin).
 */
void warpFromQuadTlTrBrBl(ecs::CPixelWarpGrid& g, const ecs::CPixelWarpAnchor p[4]);

/** @brief Clamp counts, resize buffers, park missing spans. */
void warpEnsure(ecs::CPixelWarpGrid& g);

/** @brief Put every handle at one third of its chord. */
void warpParkHandles(ecs::CPixelWarpGrid& g);

/** @brief True when every handle is at thirds (straight edges). */
bool warpHandlesParked(const ecs::CPixelWarpGrid& g);

bool warpValid(const ecs::CPixelWarpGrid& g);

int warpHSpanCount(const ecs::CPixelWarpGrid& g);
int warpVSpanCount(const ecs::CPixelWarpGrid& g);
int warpAt(const ecs::CPixelWarpGrid& g, int c, int r);
int warpHSpanAt(const ecs::CPixelWarpGrid& g, int c, int r);
int warpVSpanAt(const ecs::CPixelWarpGrid& g, int c, int r);

ecs::CPixelWarpAnchor warpEval(const ecs::CPixelWarpGrid& g, float s, float t);

/**
 * @brief Triangle list for one slice. Rebuild when `revision` changes.
 * @param div Samples per cell edge (2–8). Output is 0–1, two triangles per cell quad.
 */
void warpTessellate(const ecs::CPixelWarpGrid& g, int div, std::vector<WarpVert>& out);

/**
 * @brief Split every parallel span at `t` (de Casteljau). Picture stays put.
 * @param horizontal True inserts a column (new anchors along vertical lines).
 * @return False when the grid is already at the max, or the span is out of range.
 */
bool warpInsertDivide(ecs::CPixelWarpGrid& g, bool horizontal, int span, float t);

/** @brief Write row-major `x,y` (and `u,v` when `uv` is set). */
void warpWriteRowMajor(const ecs::CPixelWarpGrid& g, float* xy, float* uv);

} // namespace pixel
} // namespace rigkit
