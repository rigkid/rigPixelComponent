#pragma once

/**
 * @file
 * @brief Shared placement math for DRAW `pixelate`: the edge map and the axis frame.
 * @details Pure functions over `PixelateSettings` so the CPU filter, the GPU edges, the
 * scope strokes, and the curve editor all read one definition and cannot drift.
 *
 * Placement rule: every segment distance is non-negative and the distances sum to the
 * axis, so edge coordinates stay ordered and the last edge lands exactly on the end of
 * the texture. Weights clamp at zero and are normalised by their sum.
 */

#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

#include "CCurve.h"
#include "CPixelEffectChain.h"

namespace rigkit {
namespace pixel {

/** @brief Samples in the edge map LUT shared by CPU and GPU paths. */
inline constexpr int kPixelateLut = 128;

/** @brief Waveform / path sample in -1..1 at window phase `t` (turns on a wave). */
inline float pixelateDistShape(const ecs::PixelateDistAxis& a, float t) {
	switch (static_cast<ecs::PixelateDistKind>(a.kind)) {
	case ecs::PixelateDistKind::Sine:
		return std::sin(t * 6.28318530718f);
	case ecs::PixelateDistKind::Triangle: {
		const float f = t - std::floor(t);
		return f < 0.5f ? (f * 4.f - 1.f) : (3.f - f * 4.f);
	}
	case ecs::PixelateDistKind::Saw: {
		const float f = t - std::floor(t);
		return 1.f - f * 2.f;
	}
	case ecs::PixelateDistKind::Path: {
		// A path is finite: clamp to its ends instead of wrapping.
		if (a.pathSamples.empty()) {
			return 0.f;
		}
		if (a.pathSamples.size() == 1) {
			return a.pathSamples.front();
		}
		const float x = std::clamp(t, 0.f, 1.f) * static_cast<float>(a.pathSamples.size() - 1);
		const size_t i0 = static_cast<size_t>(x);
		const size_t i1 = std::min(i0 + 1, a.pathSamples.size() - 1);
		const float u = x - static_cast<float>(i0);
		return a.pathSamples[i0] * (1.f - u) + a.pathSamples[i1] * u;
	}
	case ecs::PixelateDistKind::Curve:
	default:
		return 0.f;
	}
}

/**
 * @brief Build the normalised edge map for one axis.
 * @details `lut[i]` is the position (0..1) along the axis of parameter `t = i / (n-1)`.
 * Monotone, `lut[0] = 0`, `lut[n-1] = 1`. Curve kind: weights are the curve's positive
 * deltas (a rising 0..1 curve is unchanged). Wave / path kind: weights are
 * `1 + atten * shape(pos + t / zoom)` at each segment midpoint.
 */
inline void buildPixelateEdgeLut(const ecs::CCurve& curve, const ecs::PixelateDistAxis& axis,
								 float* lut, int n) {
	n = std::max(2, n);
	const int segs = n - 1;
	const bool useCurve = axis.kind == static_cast<int>(ecs::PixelateDistKind::Curve);
	const float zoom = std::max(0.01f, axis.zoom);
	const float atten = std::clamp(axis.atten, 0.f, 1.f);
	float sum = 0.f;
	for (int i = 0; i < segs; ++i) {
		float w;
		if (useCurve) {
			const float t0 = i / static_cast<float>(segs);
			const float t1 = (i + 1) / static_cast<float>(segs);
			w = curve::eval(curve, t1) - curve::eval(curve, t0);
		} else {
			const float tm = (i + 0.5f) / static_cast<float>(segs);
			w = 1.f + atten * pixelateDistShape(axis, axis.pos + tm / zoom);
		}
		w = std::max(0.f, w);
		lut[i + 1] = w; // stash the weight; turned into a running sum below
		sum += w;
	}
	lut[0] = 0.f;
	if (sum <= 1e-12f) {
		for (int i = 1; i < n; ++i) {
			lut[i] = i / static_cast<float>(segs);
		}
		return;
	}
	float acc = 0.f;
	for (int i = 1; i < n; ++i) {
		acc += lut[i] / sum;
		lut[i] = std::min(1.f, acc);
	}
	lut[n - 1] = 1.f;
}

/** @brief Edge position for parameter `t` (0..1) from an edge map LUT. */
inline float samplePixelateEdgeLut(const float* lut, int n, float t) {
	t = std::clamp(t, 0.f, 1.f);
	const float f = t * static_cast<float>(n - 1);
	const int i0 = std::min(static_cast<int>(f), n - 2);
	const float u = f - static_cast<float>(i0);
	return lut[i0] * (1.f - u) + lut[i0 + 1] * u;
}

/**
 * @brief Tile edge i of `tiles` after the 1 px floor.
 * @details When `axisPx` is greater than `tiles`, each tile keeps 1 px and the
 * remaining `axisPx - tiles` px is shared by the LUT weights. Otherwise edges
 * are even (`i / tiles`). `edge_0 = 0`, `edge_tiles = 1`.
 */
inline float pixelateEdgeAt(const float* lut, int n, int tiles, int i, float axisPx) {
	tiles = std::max(1, tiles);
	i = std::clamp(i, 0, tiles);
	if (axisPx <= static_cast<float>(tiles)) {
		return i / static_cast<float>(tiles);
	}
	const float w = samplePixelateEdgeLut(lut, n, i / static_cast<float>(tiles));
	return (static_cast<float>(i) + (axisPx - static_cast<float>(tiles)) * w) / axisPx;
}

/** @brief Ordered edges 0 to `tiles`, each in 0..1, including both ends. */
inline void pixelateAxisEdges(const ecs::CCurve& curve, const ecs::PixelateDistAxis& axis,
							  int tiles, float axisPx, std::vector<float>& edges) {
	tiles = std::max(1, tiles);
	float lut[kPixelateLut];
	buildPixelateEdgeLut(curve, axis, lut, kPixelateLut);
	edges.resize(static_cast<size_t>(tiles + 1));
	for (int i = 0; i <= tiles; ++i) {
		edges[static_cast<size_t>(i)] = pixelateEdgeAt(lut, kPixelateLut, tiles, i, axisPx);
	}
}

/**
 * @brief Write the axis's edge map into `c` as a few Bezier anchors.
 * @details Only meaningful for wave / path kinds; leaves a Curve axis alone.
 * Anchors sit at 0, 1, and extrema / discontinuities of the weight (capped at 48).
 */
inline void fillPixelateCurveFromDist(ecs::CCurve& c, const ecs::PixelateDistAxis& axis) {
	if (axis.kind == static_cast<int>(ecs::PixelateDistKind::Curve)) {
		return;
	}
	float lut[kPixelateLut];
	buildPixelateEdgeLut(c, axis, lut, kPixelateLut);

	const float zoom = std::max(0.01f, axis.zoom);
	const float atten = std::clamp(axis.atten, 0.f, 1.f);
	const bool saw = axis.kind == static_cast<int>(ecs::PixelateDistKind::Saw);
	auto weightAt = [&](float t) -> float {
		return std::max(0.f, 1.f + atten * pixelateDistShape(axis, axis.pos + t / zoom));
	};

	constexpr int kInt = 256;
	float sumW = 0.f;
	for (int i = 0; i < kInt; ++i) {
		const float tm = (i + 0.5f) / static_cast<float>(kInt);
		sumW += weightAt(tm);
	}
	const float invInt = (sumW > 1e-12f) ? (static_cast<float>(kInt) / sumW) : 0.f;
	auto slopeAt = [&](float t) -> float { return weightAt(std::clamp(t, 0.f, 1.f)) * invInt; };

	constexpr int kScan = 256;
	std::vector<float> ts;
	ts.push_back(0.f);
	float prevW = weightAt(0.f);
	for (int i = 1; i < kScan; ++i) {
		const float t = i / static_cast<float>(kScan);
		const float w = weightAt(t);
		const float tPrev = (i - 1) / static_cast<float>(kScan);
		const float tNext = std::min(1.f, (i + 1) / static_cast<float>(kScan));
		const float wPrev = weightAt(tPrev);
		const float wNext = weightAt(tNext);
		const bool peak = (w >= wPrev && w > wNext) || (w > wPrev && w >= wNext);
		const bool trough = (w <= wPrev && w < wNext) || (w < wPrev && w <= wNext);
		const bool jump = std::fabs(w - prevW) > 0.75f;
		if (peak || trough || jump) {
			ts.push_back(t);
		}
		prevW = w;
	}
	ts.push_back(1.f);
	std::sort(ts.begin(), ts.end());
	ts.erase(std::unique(ts.begin(), ts.end(),
						 [](float a, float b) { return std::fabs(a - b) < 1e-4f; }),
			 ts.end());

	constexpr int kCap = 48;
	if (static_cast<int>(ts.size()) > kCap) {
		ts.clear();
		for (int i = 0; i < kCap; ++i) {
			ts.push_back(i / static_cast<float>(kCap - 1));
		}
	}

	c.points.clear();
	c.handles.clear();
	c.points.reserve(ts.size());
	c.handles.reserve(ts.size());
	for (float t : ts) {
		c.points.emplace_back(t, samplePixelateEdgeLut(lut, kPixelateLut, t));
		c.handles.push_back({});
	}
	for (size_t i = 0; i < ts.size(); ++i) {
		const float t = ts[i];
		constexpr float kEps = 1e-3f;
		const float slIn = slopeAt(std::max(0.f, t - kEps));
		const float slOut = slopeAt(std::min(1.f, t + kEps));
		const bool broken = saw && std::fabs(slOut - slIn) > 0.25f;
		const float slMir = 0.5f * (slIn + slOut);
		if (i > 0) {
			const float dx = ts[i] - ts[i - 1];
			c.handles[i].in.x = -dx / 3.f;
			c.handles[i].in.y = (broken ? slIn : slMir) * c.handles[i].in.x;
		}
		if (i + 1 < ts.size()) {
			const float dx = ts[i + 1] - ts[i];
			c.handles[i].out.x = dx / 3.f;
			c.handles[i].out.y = (broken ? slOut : slMir) * c.handles[i].out.x;
		}
	}
	c.interp = ecs::CCurve::Interp::Bezier;
	c.preset = ecs::CCurve::Preset::Custom;
	curve::ensureValid(c);
}

/**
 * @brief Axis frame from the two skew angles.
 * @details `dirX` is the X axis direction, `dirY` the Y axis direction, both in output UV
 * space (0..1 on each side). At 0 / 0 this is the identity. `det` near zero means the axes
 * are parallel and the cells have no area.
 */
struct PixelateFrame {
	glm::vec2 dirX{1.f, 0.f};
	glm::vec2 dirY{0.f, 1.f};
	float det = 1.f;
	bool identity = true;
	float axisPxX = 0.f;
	float axisPxY = 0.f;
};

inline PixelateFrame pixelateFrame(float skewXDeg, float skewYDeg) {
	PixelateFrame f;
	constexpr float kDeg = 0.01745329252f;
	const float ax = skewXDeg * kDeg;
	const float ay = skewYDeg * kDeg;
	f.dirX = {std::cos(ax), std::sin(ax)};
	f.dirY = {-std::sin(ay), std::cos(ay)};
	f.det = f.dirX.x * f.dirY.y - f.dirY.x * f.dirX.y;
	f.identity = std::fabs(f.dirX.x - 1.f) < 1e-6f && std::fabs(f.dirX.y) < 1e-6f &&
				 std::fabs(f.dirY.x) < 1e-6f && std::fabs(f.dirY.y - 1.f) < 1e-6f;
	return f;
}

/** @brief Pixel lengths of the two axes in output space. */
inline void pixelateFrameSetAxisPx(PixelateFrame& f, glm::vec2 outSize) {
	f.axisPxX = glm::length(f.dirX * outSize);
	f.axisPxY = glm::length(f.dirY * outSize);
}

/** @brief Cells have measurable area (axes are not parallel). */
inline bool pixelateFrameUsable(const PixelateFrame& f) {
	return std::fabs(f.det) > 1e-5f;
}

/** @brief Distribution-space (u, v) to output UV through the frame. */
inline glm::vec2 pixelateToUv(const PixelateFrame& f, float u, float v) {
	return glm::vec2(0.5f) + (u - 0.5f) * f.dirX + (v - 0.5f) * f.dirY;
}

/**
 * @brief Radius in pixels of the circle inscribed in one cell.
 * @details `pw` / `ph` are the cell's extents in distribution space (after the gap). The
 * cell is a parallelogram with sides `pw * dirX` and `ph * dirY` in pixels; the inscribed
 * diameter is the smaller of its two heights. Axis-aligned, this is the usual
 * `min(width, height) / 2`.
 */
inline float pixelateCellRadius(const PixelateFrame& f, glm::vec2 outSize, float pw, float ph) {
	const glm::vec2 dx = f.dirX * outSize;
	const glm::vec2 dy = f.dirY * outSize;
	const float cross = std::fabs(dx.x * dy.y - dx.y * dy.x);
	const float lx = std::max(1e-6f, glm::length(dx));
	const float ly = std::max(1e-6f, glm::length(dy));
	return 0.5f * std::min(ph * cross / lx, pw * cross / ly);
}

/** @brief Output UV back to distribution space. Caller checks `pixelateFrameUsable`. */
inline glm::vec2 pixelateFromUv(const PixelateFrame& f, glm::vec2 uv) {
	const glm::vec2 p = uv - glm::vec2(0.5f);
	const float lx = (f.dirY.y * p.x - f.dirY.x * p.y) / f.det;
	const float ly = (-f.dirX.y * p.x + f.dirX.x * p.y) / f.det;
	return {lx + 0.5f, ly + 0.5f};
}

} // namespace pixel
} // namespace rigkit
