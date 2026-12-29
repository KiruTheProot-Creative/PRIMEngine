// nineslice.h : a small picture stretched into a box of any size the pixel art way (the stone and iron UI): its corners keep their
// size, its edges and its middle REPEAT (never stretched), each of its pixels `px` screen pixels big. Also a strip that repeats
// sideways and is cut at a value (a bar's fill).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct SliceQuad { float x0, y0, x1, y1, u0, v0, u1, v1; };

// the screen pixels one picture pixel gets: whole numbers only, 3 at 1920 x 1080 (2 at 720p, 4 at 1440p, 6 at 4K)
inline float bigPixel(float s) { return std::max(1.f, std::round(3 * s)); }

namespace sliceimpl {
struct Span { float a, b, u, v; };   // screen a..b shows the picture's pixels u..v
inline void repeat(std::vector<Span>& out, float a, float b, float u, float v, float px) {
    const float step = (v - u) * px; if (step <= 0 || b <= a) return;
    for (float x = a; x < b - 1e-3f; x += step) { const float e = std::min(b, x + step); out.push_back({ x, e, u, u + (e - x) / px }); }
}
inline std::vector<Span> axis(float a, float b, float size, float border, float px, int& first, int& last) {
    std::vector<Span> s; const float c = std::min(border * px, (b - a) * 0.5f);   // (a box smaller than its two corners: both cut in the middle)
    if (c > 0) s.push_back({ a, a + c, 0, c / px });
    first = (int)s.size(); repeat(s, a + c, b - c, border, size - border, px); last = (int)s.size();
    if (c > 0) s.push_back({ b - c, b, size - c / px, size });
    return s;
}
}
// the quads of a w x h picture (borders bx left and right, by top and bottom, in its own pixels) over the box; middle: the inside too
inline std::vector<SliceQuad> nineSlice(int w, int h, int bx, int by, float x0, float y0, float x1, float y1, float px, bool middle = true) {
    std::vector<SliceQuad> q; if (w <= 0 || h <= 0 || x1 <= x0 || y1 <= y0 || px <= 0) return q;
    int fx, lx, fy, ly; const auto X = sliceimpl::axis(x0, x1, (float)w, (float)bx, px, fx, lx), Y = sliceimpl::axis(y0, y1, (float)h, (float)by, px, fy, ly);
    for (int j = 0; j < (int)Y.size(); j++) for (int i = 0; i < (int)X.size(); i++) {
        if (!middle && i >= fx && i < lx && j >= fy && j < ly) continue;
        q.push_back({ X[i].a, Y[j].a, X[i].b, Y[j].b, X[i].u / w, Y[j].u / h, X[i].v / w, Y[j].v / h });
    }
    return q;
}
