#include "cape.h"
#include <algorithm>
#include <cmath>

namespace mc {

bool CapeShape::from(const MeshModel& m) {
    *this = CapeShape{}; if (m.raw.size() < 24 || !m.clips.empty()) return false;
    std::vector<float> us, vs; auto put = [](std::vector<float>& l, float x) { for (float y : l) if (std::fabs(y - x) < 2e-3f) return; l.push_back(x); };
    for (const MeshVert& v : m.raw) if (v.uv[0] < 0.499f) { put(us, v.uv[0]); put(vs, v.uv[1]); }
    std::sort(us.begin(), us.end()); std::sort(vs.begin(), vs.end()); cols = (int)us.size(); rows = (int)vs.size(); if (cols < 3 || rows < 3 || cols > 40 || rows > 60) return *this = CapeShape{}, false;
    const size_t n = (size_t)(cols * rows); std::vector<V3> out(n), in(n); std::vector<char> has(n, 0); uvOut.assign(n * 2, 0); uvIn.assign(n * 2, 0);
    auto at = [](const std::vector<float>& l, float x) { size_t b = 0; for (size_t i = 1; i < l.size(); i++) if (std::fabs(l[i] - x) < std::fabs(l[b] - x)) b = i; return (int)b; };
    for (const MeshVert& v : m.raw) if (v.uv[0] < 0.499f) { const size_t i = (size_t)(at(vs, v.uv[1]) * cols + at(us, v.uv[0])); out[i] = { v.p[0], v.p[1], v.p[2] }; uvOut[i * 2] = v.uv[0]; uvOut[i * 2 + 1] = v.uv[1]; has[i] = 1; }
    for (char h : has) if (!h) return *this = CapeShape{}, false;   // (not a whole grid)
    bool inside = false; for (size_t i = 0; i < n; i++) { double best = 1e9; for (const MeshVert& v : m.raw) if (v.uv[0] >= 0.499f) { const double d = length(V3{ v.p[0], v.p[1], v.p[2] } - out[i]); if (d < best) { best = d; in[i] = { v.p[0], v.p[1], v.p[2] }; uvIn[i * 2] = v.uv[0]; uvIn[i * 2 + 1] = v.uv[1]; inside = true; } } }
    if (!inside) { in = out; uvIn = uvOut; }
    if (out[0].y < out[(size_t)((rows - 1) * cols)].y) return *this = CapeShape{}, false;   // (it has to hang down)
    rest.resize(n); for (size_t i = 0; i < n; i++) rest[i] = (out[i] + in[i]) * 0.5; return true;
}

static V3 curve(V3 a, V3 b, V3 c, V3 d, double t) { return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * 0.5; }
static V3 sample(const std::vector<V3>& g, int C, int R, double u, double v, bool round) {   // the grid at (u columns, v rows): straight between its points, or a curve through them
    const int c = std::clamp((int)std::floor(u), 0, C - 2), r = std::clamp((int)std::floor(v), 0, R - 2); const double s = u - c, t = v - r;
    if (!round) { const V3 a = g[r * C + c] + (g[r * C + c + 1] - g[r * C + c]) * s, b = g[(r + 1) * C + c] + (g[(r + 1) * C + c + 1] - g[(r + 1) * C + c]) * s; return a + (b - a) * t; }
    auto get = [&](int cc, int rr) { auto row = [&](int q) { return cc < 0 ? g[q * C] * 2 - g[q * C + 1] : cc >= C ? g[q * C + C - 1] * 2 - g[q * C + C - 2] : g[q * C + cc]; }; return rr < 0 ? row(0) * 2 - row(1) : rr >= R ? row(R - 1) * 2 - row(R - 2) : row(rr); };
    V3 q[4]; for (int k = 0; k < 4; k++) q[k] = curve(get(c - 1, r - 1 + k), get(c, r - 1 + k), get(c + 1, r - 1 + k), get(c + 2, r - 1 + k), s); return curve(q[0], q[1], q[2], q[3], t);
}
static float sampleUv(const std::vector<float>& g, int C, int R, double u, double v, int k) {
    const int c = std::clamp((int)std::floor(u), 0, C - 2), r = std::clamp((int)std::floor(v), 0, R - 2); const double s = u - c, t = v - r; auto at = [&](int cc, int rr) { return (double)g[(size_t)(rr * C + cc) * 2 + k]; };
    return (float)((at(c, r) * (1 - s) + at(c + 1, r) * s) * (1 - t) + (at(c, r + 1) * (1 - s) + at(c + 1, r + 1) * s) * t);
}

void Cape::make(const CapeShape& s, int q) {
    *this = Cape{}; if (s.cols < 2) return;
    cols = q == CapeLow ? 4 : q == CapeUltra ? s.cols * 2 - 1 : s.cols; rows = q == CapeLow ? 5 : q == CapeUltra ? s.rows * 2 - 1 : s.rows; split = q == CapeLow ? 1 : q == CapeMedium ? 1 : q == CapeHigh ? 4 : 3; round = q >= CapeHigh;
    rest.resize((size_t)(cols * rows)); uvOut.resize(rest.size() * 2); uvIn.resize(rest.size() * 2);
    for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) { const double u = c * (s.cols - 1.0) / (cols - 1), v = r * (s.rows - 1.0) / (rows - 1); const size_t i = (size_t)(r * cols + c); rest[i] = sample(s.rest, s.cols, s.rows, u, v, q == CapeUltra); for (int k = 0; k < 2; k++) { uvOut[i * 2 + k] = sampleUv(s.uvOut, s.cols, s.rows, u, v, k); uvIn[i * 2 + k] = sampleUv(s.uvIn, s.cols, s.rows, u, v, k); } }
    auto link = [&](int c, int r, int c2, int r2, float k, bool only) { if (c2 < 0 || c2 >= cols || r2 >= rows) return; const int a = r * cols + c, b = r2 * cols + c2; links.push_back({ a, b, length(rest[a] - rest[b]), k, only }); };
    const int far = q == CapeUltra ? 4 : 2;   // (its stiffness reaches over the same way at every level: two pieces of the model's grid)
    for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
        link(c, r, c + 1, r, 1, false); link(c, r, c, r + 1, 1, false); link(c, r, c + 1, r + 1, 0.5f, false); link(c, r, c - 1, r + 1, 0.5f, false);
        if (q != CapeLow) { link(c, r, c + far, r, -1, false); link(c, r, c, r + far, -1, false); }   // (-1: the cloth's own stiffness)
        if (q == CapeUltra) { link(c, r, c + 2, r, 0.30f, false); link(c, r, c, r + 2, 0.22f, false); link(c, r, c, r + 2, 1, true); }
    }
}

V3 capeOut(V3 p, const std::vector<BodyBox>& body, double by, V3 back) {
    for (const BodyBox& b : body) {
        const V3 ax[3] = { b.x, b.y, b.z }; const V3 d = p - b.c; if (dot(d, d) > 2 * (dot(b.x, b.x) + dot(b.y, b.y) + dot(b.z, b.z)) + 2 * by * by) continue; double at[3], L[3]; bool in = true;
        for (int k = 0; k < 3 && in; k++) { L[k] = length(ax[k]); if (L[k] < 1e-6) { in = false; break; } at[k] = dot(d, ax[k]) / L[k]; in = std::fabs(at[k]) < L[k] + by; }
        if (!in) continue; double best = 1e9; V3 move{ 0, 0, 0 };
        for (int k = 0; k < 3; k++) for (int s = -1; s <= 1; s += 2) { const V3 n = ax[k] * (s / L[k]); const double out = L[k] + by - at[k] * s, dear = out + (1 - dot(n, back)) * by * 2.2; if (dear < best) { best = dear; move = n * out; } }
        p = p + move;
    }
    return p;
}

void Cape::small_(double h, const CapeCloth& c, V3 back, const std::vector<BodyBox>& body, double floor, V3 wind, double px) {
    const int n = cols * rows; const double keep = std::exp(-0.9 * h);
    for (int i = cols; i < n; i++) {
        const int col = i % cols, row = i / cols; V3 v = (p[i] - was[i]) * (keep / h);
        const V3 e = p[row * cols + std::min(cols - 1, col + 1)] - p[row * cols + std::max(0, col - 1)], f = p[std::min(rows - 1, row + 1) * cols + col] - p[(row - 1) * cols + col]; V3 nr = cross(e, f); const double nl = length(nr);
        if (nl > 1e-9) { nr = nr * (1 / nl); const double s = dot(v - wind, nr) / px, push = std::min(std::fabs(s) * c.air * std::fabs(s) * h, std::fabs(s) * 0.5); v = v - nr * ((s > 0 ? push : -push) * px); }   // (the air against its face)
        const double sp = length(v); if (sp > 40) v = v * (40 / sp); was[i] = p[i]; p[i] = p[i] + v * h; p[i].y -= c.gravity * px * h * h;
    }
    const V3 mid = (p[0] + p[cols - 1]) * 0.5;
    for (int i = cols; i < n; i++) {   // two gentle helpers: what hangs in front of him comes back behind him; what lies above the point it hangs from slides down
        const double front = -dot(p[i] - mid, back); if (front > 0.5 * px) { const V3 m = back * ((front - 0.5 * px) * 0.10); p[i] = p[i] + m; was[i] = was[i] + m * 0.5; }
        const double over = p[i].y - p[i - cols].y; if (over > 0 && length(p[i] - was[i]) < 60 * px * h) { p[i].y -= over * 0.10; was[i].y -= over * 0.05; }
    }
    const int rounds = cols > 9 ? 16 : 10; for (int round_ = 0; round_ < rounds; round_++) {
        for (const Link& l : links) {
            V3 d = p[l.b] - p[l.a]; const double L = length(d), want = l.len * px; if (L < 1e-9 || (l.only && L <= want)) continue; const double k = (l.k < 0 ? c.stiff : l.k) * 0.5 * (L - want) / L; const bool fa = l.a < cols, fb = l.b < cols; if (fa && fb) continue;
            if (fa) p[l.b] = p[l.b] - d * (2 * k); else if (fb) p[l.a] = p[l.a] + d * (2 * k); else { p[l.a] = p[l.a] + d * k; p[l.b] = p[l.b] - d * k; }
        }
        if (round_ % 3 == 2 || round_ == rounds - 1) for (int i = cols; i < n; i++) { const double low = (i / cols) * 8.0 / (rows - 1); const V3 q = capeOut(p[i], body, (low < 0.8 ? 0.1 : low < 1.2 ? 0.4 : 0.7) * px, back); if (length(q - p[i]) > 1e-9) { p[i] = q; was[i] = was[i] + (p[i] - was[i]) * 0.12; } if (p[i].y < floor + 0.3 * px) { p[i].y = floor + 0.3 * px; was[i].x += (p[i].x - was[i].x) * 0.3; was[i].z += (p[i].z - was[i].z) * 0.3; } }
    }
}

V3 Cape::backOf(const std::vector<V3>& hang, V3 otherwise) const {
    if (cols < 2 || rows < 2 || hang.size() != rest.size()) return otherwise; const size_t a = (size_t)cols - 1, b = (size_t)(rows - 1) * cols; const double turn = cross(rest[a] - rest[0], rest[b] - rest[0]).z >= 0 ? 1 : -1;
    V3 n = cross(hang[a] - hang[0], hang[b] - hang[0]) * turn; const double l = length(n); n.y = 0; const double f = length(n); return l > 1e-9 && f > 0.4 * l ? n * (1 / f) : otherwise;
}
void Cape::step(double dt, const CapeCloth& c, const std::vector<V3>& hang, V3 back, const std::vector<BodyBox>& body, double floor, V3 wind, double px) {
    if (cols < 2 || hang.size() != rest.size()) return; back.y = 0; { const double l = length(back); back = l > 1e-6 ? back * (1 / l) : V3{ 0, 0, 1 }; }
    double jump = 0; if (hung) for (int i = 0; i < cols; i++) jump = std::max(jump, length(hang[i] - top[i]));
    bool bad = false; for (const V3& q : p) bad |= !std::isfinite(q.x + q.y + q.z);
    if (!hung || jump > 1.6 || bad) { p = was = hang; for (int i = cols; i < cols * rows; i++) p[i] = was[i] = capeOut(hang[i], body, 0.7 * px, back); top.assign(hang.begin(), hang.begin() + cols); hung = true; left = 0; return; }   // (somewhere else at once: it hangs still, not whipping after him)
    const double h = 1 / 144.0; left = std::min(left + dt, h * 8); const int n = (int)(left / h); left -= n * h; const std::vector<V3> from = top;
    for (int k = 1; k <= n; k++) { for (int i = 0; i < cols; i++) { was[i] = p[i]; p[i] = from[i] + (hang[i] - from[i]) * ((double)k / n); } small_(h, c, back, body, floor, wind, px); }
    if (n) top.assign(hang.begin(), hang.begin() + cols);
}
double Cape::stretch(double px) const { double w = 1; for (const Link& l : links) if (l.k == 1 && !l.only && l.len > 1e-6 && p.size() == rest.size()) w = std::max(w, length(p[l.a] - p[l.b]) / (l.len * px)); return w; }

void Cape::mesh(const std::vector<BodyBox>& body, V3 back, double px, V3 origin, std::vector<MeshVert>& v, std::vector<uint32_t>& idx) const {
    v.clear(); if (cols < 2 || p.size() != rest.size()) { idx.clear(); return; } back.y = 0; { const double l = length(back); if (l > 1e-6) back = back * (1 / l); }
    const int s = split, C = (cols - 1) * s + 1, R = (rows - 1) * s + 1; std::vector<V3> g((size_t)(C * R)), nr((size_t)(C * R), V3{ 0, 0, 0 });
    for (int r = 0; r < R; r++) for (int c = 0; c < C; c++) { V3 q = sample(p, cols, rows, (double)c / s, (double)r / s, round); if (r > s / 2) for (int k = 0; k < 3; k++) q = capeOut(q, body, 0.45 * px, back); g[r * C + c] = q; }   // (the cloth between two points cuts corners: out once more)
    const V3 e0 = rest[1] - rest[0], f0 = rest[cols] - rest[0]; const double turn = cross(e0, f0).z >= 0 ? 1 : -1;   // (its outside looks away from his back: +z in the file)
    auto quadN = [&](int c, int r) { V3 n = cross(g[r * C + c + 1] - g[(r + 1) * C + c], g[(r + 1) * C + c + 1] - g[r * C + c]) * turn; const double l = length(n); return l > 1e-12 ? n * (1 / l) : back; };
    for (int r = 0; r + 1 < R; r++) for (int c = 0; c + 1 < C; c++) { const V3 n = quadN(c, r); for (int k = 0; k < 4; k++) { V3& q = nr[(r + (k >> 1)) * C + c + (k & 1)]; q = q + n; } }
    for (V3& n : nr) { const double l = length(n); n = l > 1e-9 ? n * (1 / l) : back; }
    auto put = [&](int c, int r, V3 n, bool in) { const V3 q = g[r * C + c] + nr[r * C + c] * ((in ? -0.25 : 0.25) * px) - origin; MeshVert m{}; m.p[0] = (float)q.x; m.p[1] = (float)q.y; m.p[2] = (float)q.z; if (in) n = n * -1; m.n[0] = (float)n.x; m.n[1] = (float)n.y; m.n[2] = (float)n.z; for (int k = 0; k < 2; k++) m.uv[k] = sampleUv(in ? uvIn : uvOut, cols, rows, (double)c / s, (double)r / s, k); v.push_back(m); };
    const size_t want = (size_t)((C - 1) * (R - 1) * 12); const bool fresh = idx.size() != want; if (fresh) idx.clear();
    for (int in = 0; in < 2; in++) for (int r = 0; r + 1 < R; r++) for (int c = 0; c + 1 < C; c++) {
        const uint32_t a = (uint32_t)v.size(); const V3 n = quadN(c, r); for (int k = 0; k < 4; k++) { const int cc = c + (k & 1), rr = r + (k >> 1); put(cc, rr, round ? nr[rr * C + cc] : n, in != 0); }
        if (fresh) { const bool flip = (turn > 0) == (in != 0); const uint32_t A[6] = { 0, 1, 2, 1, 3, 2 }, B[6] = { 0, 2, 1, 1, 2, 3 }; for (int k = 0; k < 6; k++) idx.push_back(a + (flip ? B[k] : A[k])); }
    }
}

}
