// modelbrick.h : a model as 32 x 32 x 32 little cubes of colour (what reflection rays see of it), made a little at a time: a whole one took
// up to 30 ms, a hitch each time a new model came near. Plain C++, tested on Linux.
#pragma once
#include "meshmodel.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mc {

struct ModelBrick {
    static constexpr int N = 32;
    std::vector<double> acc; size_t at = 0, tris = 0; long budget = 3000000;   // acc: colours added up, and how many; budget: looks at the most (a model of millions of triangles)
    void begin(const MeshModel* m) { acc.assign((size_t)N * N * N * 4, 0.0); at = 0; tris = m ? m->idx.size() / 3 : 0; budget = 3000000; }
    void add(double fx, double fy, double fz, V3 col) {   // fx..: 0..1 inside the model
        const int x = std::clamp((int)(fx * N), 0, N - 1), y = std::clamp((int)(fy * N), 0, N - 1), z = std::clamp((int)(fz * N), 0, N - 1);
        double* a = &acc[(((size_t)z * N + y) * N + x) * 4]; a[0] += col.x; a[1] += col.y; a[2] += col.z; a[3] += 1;
    }
    bool step(const MeshModel& mm, double ms) {   // goes on for about this long; true: all of it is in
        static const std::vector<double> lin = [] { std::vector<double> t(256); for (int i = 0; i < 256; i++) t[i] = std::pow(i / 255.0, 2.2); return t; }();
        const auto t0 = std::chrono::steady_clock::now(); const double sx = std::max(1e-6, (double)mm.sx), sy = std::max(1e-6, (double)mm.sy), sz = std::max(1e-6, (double)mm.sz), cell = std::min({ sx, sy, sz }) / N;
        auto texel = [&](float u, float v) {
            if (mm.tw <= 0 || mm.th <= 0) return V3{ 0.7, 0.7, 0.7 };
            const int tx = ((int)std::floor(u * mm.tw) % mm.tw + mm.tw) % mm.tw, ty = ((int)std::floor(v * mm.th) % mm.th + mm.th) % mm.th; const size_t i = ((size_t)ty * mm.tw + tx) * 4;
            return i + 3 < mm.tex.size() ? V3{ lin[mm.tex[i]], lin[mm.tex[i + 1]], lin[mm.tex[i + 2]] } : V3{ 0.7, 0.7, 0.7 };
        };
        for (; at < tris && budget > 0; at++) {
            if (at % 8 == 0 && at && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() >= ms) return false;
            const MeshVert &A = mm.raw[mm.idx[at * 3]], &B = mm.raw[mm.idx[at * 3 + 1]], &C = mm.raw[mm.idx[at * 3 + 2]]; const V3 a = mm.blockPos(A), b = mm.blockPos(B), c = mm.blockPos(C);
            const double e = std::max({ length(b - a), length(c - a), length(c - b) }); const int n = std::clamp((int)std::ceil(e / cell * 1.5), 1, 48);
            for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++) {
                const double u = (double)i / n, v = (double)j / n; const V3 p = a + (b - a) * u + (c - a) * v;
                const float tu = (float)(A.uv[0] + (B.uv[0] - A.uv[0]) * u + (C.uv[0] - A.uv[0]) * v), tv = (float)(A.uv[1] + (B.uv[1] - A.uv[1]) * u + (C.uv[1] - A.uv[1]) * v);
                add(p.x / sx, p.y / sy, p.z / sz, texel(tu, tv)); budget--;
            }
        }
        return true;
    }
    std::vector<uint8_t> pixels() const {
        std::vector<uint8_t> px((size_t)N * N * N * 4, 0);
        for (size_t i = 0; i < (size_t)N * N * N; i++) { const double* a = &acc[i * 4]; if (a[3] <= 0) continue; for (int k = 0; k < 3; k++) px[i * 4 + k] = (uint8_t)std::clamp((int)std::lround(std::pow(a[k] / a[3], 1 / 2.2) * 255), 0, 255); px[i * 4 + 3] = 255; }
        return px;
    }
};

}
