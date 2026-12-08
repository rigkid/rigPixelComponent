#include "PixelWarpGrid.h"

#include <algorithm>
#include <cmath>

namespace rigkit {
namespace pixel {
namespace {

struct V2 {
	float x = 0.f;
	float y = 0.f;
};

V2 operator+(V2 a, V2 b) {
	return {a.x + b.x, a.y + b.y};
}

V2 operator-(V2 a, V2 b) {
	return {a.x - b.x, a.y - b.y};
}

V2 operator*(V2 a, float s) {
	return {a.x * s, a.y * s};
}

V2 lerp(V2 a, V2 b, float t) {
	return a + (b - a) * t;
}

V2 xyOf(const ecs::CPixelWarpAnchor& a) {
	return {a.x, a.y};
}

V2 uvOf(const ecs::CPixelWarpAnchor& a) {
	return {a.u, a.v};
}

void setXy(ecs::CPixelWarpAnchor& a, V2 p) {
	a.x = p.x;
	a.y = p.y;
}

constexpr float kParkEps = 1.5e-4f;

int clampAnchors(int n) {
	return std::clamp(n, kWarpMinAnchors, kWarpMaxAnchors);
}

V2 bezier(V2 p0, V2 p1, V2 p2, V2 p3, float t) {
	const float u = 1.f - t;
	const float uu = u * u;
	const float tt = t * t;
	return p0 * (uu * u) + p1 * (3.f * uu * t) + p2 * (3.f * u * tt) + p3 * (tt * t);
}

void parkSpan(ecs::CPixelWarpSpan& sp, V2 a, V2 b) {
	const V2 d = (b - a) * (1.f / 3.f);
	sp.outX = d.x;
	sp.outY = d.y;
	sp.inX = -d.x;
	sp.inY = -d.y;
}

bool spanParked(const ecs::CPixelWarpSpan& sp, V2 a, V2 b) {
	const V2 d = (b - a) * (1.f / 3.f);
	return std::fabs(sp.outX - d.x) < kParkEps && std::fabs(sp.outY - d.y) < kParkEps &&
		   std::fabs(sp.inX + d.x) < kParkEps && std::fabs(sp.inY + d.y) < kParkEps;
}

V2 spanStart(const ecs::CPixelWarpAnchor& a, const ecs::CPixelWarpSpan& sp) {
	return {a.x + sp.outX, a.y + sp.outY};
}

V2 spanEnd(const ecs::CPixelWarpAnchor& b, const ecs::CPixelWarpSpan& sp) {
	return {b.x + sp.inX, b.y + sp.inY};
}

struct Cubic {
	V2 p0, p1, p2, p3;
};

Cubic hCubic(const ecs::CPixelWarpGrid& g, int c, int r) {
	const auto& a = g.anchors[static_cast<size_t>(warpAt(g, c, r))];
	const auto& b = g.anchors[static_cast<size_t>(warpAt(g, c + 1, r))];
	const auto& sp = g.hSpans[static_cast<size_t>(warpHSpanAt(g, c, r))];
	return {xyOf(a), spanStart(a, sp), spanEnd(b, sp), xyOf(b)};
}

Cubic vCubic(const ecs::CPixelWarpGrid& g, int c, int r) {
	const auto& a = g.anchors[static_cast<size_t>(warpAt(g, c, r))];
	const auto& b = g.anchors[static_cast<size_t>(warpAt(g, c, r + 1))];
	const auto& sp = g.vSpans[static_cast<size_t>(warpVSpanAt(g, c, r))];
	return {xyOf(a), spanStart(a, sp), spanEnd(b, sp), xyOf(b)};
}

V2 evalCubic(const Cubic& c, float t) {
	return bezier(c.p0, c.p1, c.p2, c.p3, t);
}

V2 coons(float s, float t, const Cubic& bottom, const Cubic& top, const Cubic& left,
		 const Cubic& right, V2 p00, V2 p10, V2 p01, V2 p11) {
	const V2 b = evalCubic(bottom, s);
	const V2 tp = evalCubic(top, s);
	const V2 l = evalCubic(left, t);
	const V2 r = evalCubic(right, t);
	return b * (1.f - t) + tp * t + l * (1.f - s) + r * s - p00 * ((1.f - s) * (1.f - t)) -
		   p10 * (s * (1.f - t)) - p01 * ((1.f - s) * t) - p11 * (s * t);
}

V2 bilinear(float s, float t, V2 p00, V2 p10, V2 p01, V2 p11) {
	const V2 top = lerp(p00, p10, s);
	const V2 bot = lerp(p01, p11, s);
	return lerp(top, bot, t);
}

ecs::CPixelWarpSpan splitLeft(const Cubic& c, float t, V2 mid) {
	const V2 a = lerp(c.p0, c.p1, t);
	const V2 b = lerp(c.p1, c.p2, t);
	const V2 d = lerp(a, b, t);
	ecs::CPixelWarpSpan sp;
	sp.outX = a.x - c.p0.x;
	sp.outY = a.y - c.p0.y;
	sp.inX = d.x - mid.x;
	sp.inY = d.y - mid.y;
	return sp;
}

ecs::CPixelWarpSpan splitRight(const Cubic& c, float t, V2 mid) {
	const V2 b = lerp(c.p1, c.p2, t);
	const V2 e = lerp(c.p2, c.p3, t);
	const V2 f = lerp(b, e, t);
	ecs::CPixelWarpSpan sp;
	sp.outX = f.x - mid.x;
	sp.outY = f.y - mid.y;
	sp.inX = e.x - c.p3.x;
	sp.inY = e.y - c.p3.y;
	return sp;
}

V2 splitPoint(const Cubic& c, float t) {
	return evalCubic(c, t);
}

} // namespace

int warpHSpanCount(const ecs::CPixelWarpGrid& g) {
	return std::max(0, g.rows) * std::max(0, g.cols - 1);
}

int warpVSpanCount(const ecs::CPixelWarpGrid& g) {
	return std::max(0, g.cols) * std::max(0, g.rows - 1);
}

int warpAt(const ecs::CPixelWarpGrid& g, int c, int r) {
	return r * g.cols + c;
}

int warpHSpanAt(const ecs::CPixelWarpGrid& g, int c, int r) {
	return r * (g.cols - 1) + c;
}

int warpVSpanAt(const ecs::CPixelWarpGrid& g, int c, int r) {
	return c * (g.rows - 1) + r;
}

void warpParkHandles(ecs::CPixelWarpGrid& g) {
	if (!warpValid(g)) {
		return;
	}
	g.hSpans.resize(static_cast<size_t>(warpHSpanCount(g)));
	g.vSpans.resize(static_cast<size_t>(warpVSpanCount(g)));
	for (int r = 0; r < g.rows; ++r) {
		for (int c = 0; c < g.cols - 1; ++c) {
			parkSpan(g.hSpans[static_cast<size_t>(warpHSpanAt(g, c, r))],
					 xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r))]),
					 xyOf(g.anchors[static_cast<size_t>(warpAt(g, c + 1, r))]));
		}
	}
	for (int c = 0; c < g.cols; ++c) {
		for (int r = 0; r < g.rows - 1; ++r) {
			parkSpan(g.vSpans[static_cast<size_t>(warpVSpanAt(g, c, r))],
					 xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r))]),
					 xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r + 1))]));
		}
	}
}

void warpEnsure(ecs::CPixelWarpGrid& g) {
	g.cols = clampAnchors(g.cols);
	g.rows = clampAnchors(g.rows);
	const int n = g.cols * g.rows;
	if (static_cast<int>(g.anchors.size()) != n) {
		g.anchors.assign(static_cast<size_t>(n), {});
		const int denomC = std::max(1, g.cols - 1);
		const int denomR = std::max(1, g.rows - 1);
		for (int r = 0; r < g.rows; ++r) {
			const float v = static_cast<float>(r) / static_cast<float>(denomR);
			for (int c = 0; c < g.cols; ++c) {
				const float u = static_cast<float>(c) / static_cast<float>(denomC);
				auto& a = g.anchors[static_cast<size_t>(warpAt(g, c, r))];
				a.x = u;
				a.y = v;
				a.u = u;
				a.v = v;
			}
		}
	}
	const int hs = warpHSpanCount(g);
	const int vs = warpVSpanCount(g);
	if (static_cast<int>(g.hSpans.size()) != hs || static_cast<int>(g.vSpans.size()) != vs) {
		g.hSpans.assign(static_cast<size_t>(hs), {});
		g.vSpans.assign(static_cast<size_t>(vs), {});
		warpParkHandles(g);
	}
}

bool warpValid(const ecs::CPixelWarpGrid& g) {
	if (g.cols < kWarpMinAnchors || g.rows < kWarpMinAnchors || g.cols > kWarpMaxAnchors ||
		g.rows > kWarpMaxAnchors) {
		return false;
	}
	if (static_cast<int>(g.anchors.size()) != g.cols * g.rows) {
		return false;
	}
	if (static_cast<int>(g.hSpans.size()) != warpHSpanCount(g)) {
		return false;
	}
	if (static_cast<int>(g.vSpans.size()) != warpVSpanCount(g)) {
		return false;
	}
	return true;
}

bool warpHandlesParked(const ecs::CPixelWarpGrid& g) {
	if (!warpValid(g)) {
		return true;
	}
	for (int r = 0; r < g.rows; ++r) {
		for (int c = 0; c < g.cols - 1; ++c) {
			if (!spanParked(g.hSpans[static_cast<size_t>(warpHSpanAt(g, c, r))],
							xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r))]),
							xyOf(g.anchors[static_cast<size_t>(warpAt(g, c + 1, r))]))) {
				return false;
			}
		}
	}
	for (int c = 0; c < g.cols; ++c) {
		for (int r = 0; r < g.rows - 1; ++r) {
			if (!spanParked(g.vSpans[static_cast<size_t>(warpVSpanAt(g, c, r))],
							xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r))]),
							xyOf(g.anchors[static_cast<size_t>(warpAt(g, c, r + 1))]))) {
				return false;
			}
		}
	}
	return true;
}

void warpResetUnit(ecs::CPixelWarpGrid& g) {
	g.cols = 2;
	g.rows = 2;
	g.anchors.assign(4, {});
	g.anchors[0] = {0.f, 0.f, 0.f, 0.f};
	g.anchors[1] = {1.f, 0.f, 1.f, 0.f};
	g.anchors[2] = {0.f, 1.f, 0.f, 1.f};
	g.anchors[3] = {1.f, 1.f, 1.f, 1.f};
	g.hSpans.assign(2, {});
	g.vSpans.assign(2, {});
	warpParkHandles(g);
	++g.revision;
}

void warpFromRect(ecs::CPixelWarpGrid& g, float x, float y, float w, float h) {
	g.cols = 2;
	g.rows = 2;
	g.anchors.assign(4, {});
	g.anchors[0] = {x, y, 0.f, 0.f};
	g.anchors[1] = {x + w, y, 1.f, 0.f};
	g.anchors[2] = {x, y + h, 0.f, 1.f};
	g.anchors[3] = {x + w, y + h, 1.f, 1.f};
	g.hSpans.assign(2, {});
	g.vSpans.assign(2, {});
	warpParkHandles(g);
	++g.revision;
}

void warpFromRowMajor(ecs::CPixelWarpGrid& g, int cols, int rows, const float* xy,
					  const float* uv) {
	g.cols = clampAnchors(cols);
	g.rows = clampAnchors(rows);
	g.anchors.resize(static_cast<size_t>(g.cols * g.rows));
	const int denomC = std::max(1, g.cols - 1);
	const int denomR = std::max(1, g.rows - 1);
	for (int r = 0; r < g.rows; ++r) {
		for (int c = 0; c < g.cols; ++c) {
			const int i = warpAt(g, c, r);
			auto& a = g.anchors[static_cast<size_t>(i)];
			if (xy) {
				a.x = xy[i * 2];
				a.y = xy[i * 2 + 1];
			} else {
				a.x = static_cast<float>(c) / static_cast<float>(denomC);
				a.y = static_cast<float>(r) / static_cast<float>(denomR);
			}
			if (uv) {
				a.u = uv[i * 2];
				a.v = uv[i * 2 + 1];
			} else {
				a.u = static_cast<float>(c) / static_cast<float>(denomC);
				a.v = static_cast<float>(r) / static_cast<float>(denomR);
			}
		}
	}
	g.hSpans.assign(static_cast<size_t>(warpHSpanCount(g)), {});
	g.vSpans.assign(static_cast<size_t>(warpVSpanCount(g)), {});
	warpParkHandles(g);
	++g.revision;
}

void warpFromQuadTlTrBrBl(ecs::CPixelWarpGrid& g, const ecs::CPixelWarpAnchor p[4]) {
	g.cols = 2;
	g.rows = 2;
	g.anchors = {p[0], p[1], p[3], p[2]};
	g.hSpans.assign(2, {});
	g.vSpans.assign(2, {});
	warpParkHandles(g);
	++g.revision;
}

void warpWriteRowMajor(const ecs::CPixelWarpGrid& g, float* xy, float* uv) {
	if (!warpValid(g)) {
		return;
	}
	for (int i = 0; i < g.cols * g.rows; ++i) {
		const auto& a = g.anchors[static_cast<size_t>(i)];
		if (xy) {
			xy[i * 2] = a.x;
			xy[i * 2 + 1] = a.y;
		}
		if (uv) {
			uv[i * 2] = a.u;
			uv[i * 2 + 1] = a.v;
		}
	}
}

ecs::CPixelWarpAnchor warpEval(const ecs::CPixelWarpGrid& g, float s, float t) {
	ecs::CPixelWarpAnchor out;
	if (!warpValid(g)) {
		return out;
	}
	s = std::clamp(s, 0.f, 1.f);
	t = std::clamp(t, 0.f, 1.f);
	const int cellsC = g.cols - 1;
	const int cellsR = g.rows - 1;
	float fc = s * static_cast<float>(cellsC);
	float fr = t * static_cast<float>(cellsR);
	int c0 = std::min(static_cast<int>(std::floor(fc)), cellsC - 1);
	int r0 = std::min(static_cast<int>(std::floor(fr)), cellsR - 1);
	if (s >= 1.f) {
		c0 = cellsC - 1;
		fc = static_cast<float>(cellsC);
	}
	if (t >= 1.f) {
		r0 = cellsR - 1;
		fr = static_cast<float>(cellsR);
	}
	const float ts = fc - static_cast<float>(c0);
	const float tt = fr - static_cast<float>(r0);
	const auto& p00 = g.anchors[static_cast<size_t>(warpAt(g, c0, r0))];
	const auto& p10 = g.anchors[static_cast<size_t>(warpAt(g, c0 + 1, r0))];
	const auto& p01 = g.anchors[static_cast<size_t>(warpAt(g, c0, r0 + 1))];
	const auto& p11 = g.anchors[static_cast<size_t>(warpAt(g, c0 + 1, r0 + 1))];
	const V2 xy = coons(ts, tt, hCubic(g, c0, r0), hCubic(g, c0, r0 + 1), vCubic(g, c0, r0),
						vCubic(g, c0 + 1, r0), xyOf(p00), xyOf(p10), xyOf(p01), xyOf(p11));
	const V2 uv = bilinear(ts, tt, uvOf(p00), uvOf(p10), uvOf(p01), uvOf(p11));
	out.x = xy.x;
	out.y = xy.y;
	out.u = uv.x;
	out.v = uv.y;
	return out;
}

void warpTessellate(const ecs::CPixelWarpGrid& g, int div, std::vector<WarpVert>& out) {
	out.clear();
	if (!warpValid(g)) {
		return;
	}
	div = std::clamp(div, 2, 8);
	const int cellsC = g.cols - 1;
	const int cellsR = g.rows - 1;
	out.reserve(static_cast<size_t>(cellsC * cellsR * div * div * 6));
	auto at = [&](int c0, int r0, int i, int j) {
		const float s = static_cast<float>(i) / static_cast<float>(div);
		const float t = static_cast<float>(j) / static_cast<float>(div);
		const auto& p00 = g.anchors[static_cast<size_t>(warpAt(g, c0, r0))];
		const auto& p10 = g.anchors[static_cast<size_t>(warpAt(g, c0 + 1, r0))];
		const auto& p01 = g.anchors[static_cast<size_t>(warpAt(g, c0, r0 + 1))];
		const auto& p11 = g.anchors[static_cast<size_t>(warpAt(g, c0 + 1, r0 + 1))];
		const V2 xy = coons(s, t, hCubic(g, c0, r0), hCubic(g, c0, r0 + 1), vCubic(g, c0, r0),
							vCubic(g, c0 + 1, r0), xyOf(p00), xyOf(p10), xyOf(p01), xyOf(p11));
		const V2 uv = bilinear(s, t, uvOf(p00), uvOf(p10), uvOf(p01), uvOf(p11));
		return WarpVert{xy.x, xy.y, uv.x, uv.y};
	};
	for (int r = 0; r < cellsR; ++r) {
		for (int c = 0; c < cellsC; ++c) {
			for (int j = 0; j < div; ++j) {
				for (int i = 0; i < div; ++i) {
					const WarpVert p00 = at(c, r, i, j);
					const WarpVert p10 = at(c, r, i + 1, j);
					const WarpVert p11 = at(c, r, i + 1, j + 1);
					const WarpVert p01 = at(c, r, i, j + 1);
					out.push_back(p00);
					out.push_back(p10);
					out.push_back(p11);
					out.push_back(p00);
					out.push_back(p11);
					out.push_back(p01);
				}
			}
		}
	}
}

bool warpInsertDivide(ecs::CPixelWarpGrid& g, bool horizontal, int span, float t) {
	if (!warpValid(g)) {
		return false;
	}
	t = std::clamp(t, 0.05f, 0.95f);
	if (horizontal) {
		if (g.cols >= kWarpMaxAnchors || span < 0 || span >= g.cols - 1) {
			return false;
		}
		ecs::CPixelWarpGrid next = g;
		next.cols = g.cols + 1;
		next.anchors.assign(static_cast<size_t>(next.cols * next.rows), {});
		next.hSpans.assign(static_cast<size_t>(warpHSpanCount(next)), {});
		next.vSpans.assign(static_cast<size_t>(warpVSpanCount(next)), {});
		for (int r = 0; r < g.rows; ++r) {
			int dst = 0;
			for (int c = 0; c < g.cols; ++c) {
				next.anchors[static_cast<size_t>(warpAt(next, dst, r))] =
					g.anchors[static_cast<size_t>(warpAt(g, c, r))];
				++dst;
				if (c == span) {
					const Cubic cub = hCubic(g, span, r);
					const V2 mid = splitPoint(cub, t);
					const auto& a = g.anchors[static_cast<size_t>(warpAt(g, span, r))];
					const auto& b = g.anchors[static_cast<size_t>(warpAt(g, span + 1, r))];
					ecs::CPixelWarpAnchor m;
					setXy(m, mid);
					m.u = a.u + (b.u - a.u) * t;
					m.v = a.v + (b.v - a.v) * t;
					next.anchors[static_cast<size_t>(warpAt(next, dst, r))] = m;
					next.hSpans[static_cast<size_t>(warpHSpanAt(next, span, r))] =
						splitLeft(cub, t, mid);
					next.hSpans[static_cast<size_t>(warpHSpanAt(next, span + 1, r))] =
						splitRight(cub, t, mid);
					++dst;
				} else if (c < g.cols - 1) {
					const int dstSpan = c < span ? c : c + 1;
					next.hSpans[static_cast<size_t>(warpHSpanAt(next, dstSpan, r))] =
						g.hSpans[static_cast<size_t>(warpHSpanAt(g, c, r))];
				}
			}
		}
		for (int c = 0; c < g.cols; ++c) {
			const int dstC = c <= span ? c : c + 1;
			for (int r = 0; r < g.rows - 1; ++r) {
				next.vSpans[static_cast<size_t>(warpVSpanAt(next, dstC, r))] =
					g.vSpans[static_cast<size_t>(warpVSpanAt(g, c, r))];
			}
		}
		for (int r = 0; r < next.rows - 1; ++r) {
			parkSpan(next.vSpans[static_cast<size_t>(warpVSpanAt(next, span + 1, r))],
					 xyOf(next.anchors[static_cast<size_t>(warpAt(next, span + 1, r))]),
					 xyOf(next.anchors[static_cast<size_t>(warpAt(next, span + 1, r + 1))]));
		}
		++next.revision;
		g = std::move(next);
		return true;
	}

	if (g.rows >= kWarpMaxAnchors || span < 0 || span >= g.rows - 1) {
		return false;
	}
	ecs::CPixelWarpGrid next = g;
	next.rows = g.rows + 1;
	next.anchors.assign(static_cast<size_t>(next.cols * next.rows), {});
	next.hSpans.assign(static_cast<size_t>(warpHSpanCount(next)), {});
	next.vSpans.assign(static_cast<size_t>(warpVSpanCount(next)), {});
	for (int c = 0; c < g.cols; ++c) {
		int dst = 0;
		for (int r = 0; r < g.rows; ++r) {
			next.anchors[static_cast<size_t>(warpAt(next, c, dst))] =
				g.anchors[static_cast<size_t>(warpAt(g, c, r))];
			++dst;
			if (r == span) {
				const Cubic cub = vCubic(g, c, span);
				const V2 mid = splitPoint(cub, t);
				const auto& a = g.anchors[static_cast<size_t>(warpAt(g, c, span))];
				const auto& b = g.anchors[static_cast<size_t>(warpAt(g, c, span + 1))];
				ecs::CPixelWarpAnchor m;
				setXy(m, mid);
				m.u = a.u + (b.u - a.u) * t;
				m.v = a.v + (b.v - a.v) * t;
				next.anchors[static_cast<size_t>(warpAt(next, c, dst))] = m;
				next.vSpans[static_cast<size_t>(warpVSpanAt(next, c, span))] =
					splitLeft(cub, t, mid);
				next.vSpans[static_cast<size_t>(warpVSpanAt(next, c, span + 1))] =
					splitRight(cub, t, mid);
				++dst;
			} else if (r < g.rows - 1) {
				const int dstSpan = r < span ? r : r + 1;
				next.vSpans[static_cast<size_t>(warpVSpanAt(next, c, dstSpan))] =
					g.vSpans[static_cast<size_t>(warpVSpanAt(g, c, r))];
			}
		}
	}
	for (int r = 0; r < g.rows; ++r) {
		const int dstR = r <= span ? r : r + 1;
		for (int c = 0; c < g.cols - 1; ++c) {
			next.hSpans[static_cast<size_t>(warpHSpanAt(next, c, dstR))] =
				g.hSpans[static_cast<size_t>(warpHSpanAt(g, c, r))];
		}
	}
	for (int c = 0; c < next.cols - 1; ++c) {
		parkSpan(next.hSpans[static_cast<size_t>(warpHSpanAt(next, c, span + 1))],
				 xyOf(next.anchors[static_cast<size_t>(warpAt(next, c, span + 1))]),
				 xyOf(next.anchors[static_cast<size_t>(warpAt(next, c + 1, span + 1))]));
	}
	++next.revision;
	g = std::move(next);
	return true;
}

} // namespace pixel
} // namespace rigkit
