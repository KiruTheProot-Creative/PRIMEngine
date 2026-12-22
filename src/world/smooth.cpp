#include "smooth.h"
#include "shapes.h"
#include <atomic>
#include <cmath>

namespace mc {

SmoothCls smoothClass(const BlockRegistry& reg, BlockId b) {
    if (b == SMOOTH_UNKNOWN) return SC_FIXED;
    if (b == AIR) return SC_OPEN;
    const BlockDef& d = reg.get(b);
    if (d.render == Render::Air || d.liquid) return SC_OPEN;
    int s = resolveShape(b, d);
    if (s == Shapes::CROSS || s == Shapes::PLANE) return SC_OPEN;   // (plants, vines, ladders: the ground goes on under them)
    if (d.smooth && s == Shapes::FULL && d.render == Render::Opaque) return SC_SMOOTH;
    if (d.solid && s == Shapes::FULL && d.render == Render::Opaque) return SC_CUBE;
    return SC_FIXED;
}

// a corner a plain cube shares with smooth ground: it only slides up or down (the ground rising and falling along a wall - never pulling
// a block's edge sideways). The cube itself stays square: the ground runs into it, or where it sinks below the cube's foot the cube's side
// reaches down to it (mesher.cpp). lock: the axes that stay put; noUp: it may only go down
static void cubeLocks(const uint8_t cls[8], bool lock[3], bool& noUp) {
    lock[0] = lock[1] = lock[2] = noUp = false;
    for (int i = 0; i < 8; i++) {
        if (cls[i] != SC_CUBE) continue;
        lock[0] = lock[2] = true;
        uint8_t other = cls[i ^ 2]; const bool lower = !(i & 2);   // (across y from it)
        const bool beside = cls[i ^ 1] == SC_OPEN || cls[i ^ 4] == SC_OPEN, besideOther = cls[i ^ 3] == SC_OPEN || cls[i ^ 6] == SC_OPEN;
        if (other == SC_OPEN) lock[1] = true;                      // (its top or bottom shows there: the ground has to meet it at its edge)
        if (other == SC_SMOOTH && lower && (beside || besideOther)) lock[1] = true;   // (ground lying on it, both showing: the seam between them is its edge)
        if (other == SC_SMOOTH && !lower && besideOther) noUp = true;                 // (standing on ground whose side shows: that side can't climb over its face)
    }
}
bool smoothCornerFrom(const uint8_t cls[8], float off[3], float n[3]) {
    int smooth = 0, open = 0;
    for (int i = 0; i < 8; i++) { if (cls[i] == SC_FIXED) return false; if (cls[i] == SC_SMOOTH) smooth++; else if (cls[i] == SC_OPEN) open++; }
    if (!smooth || !open) return false;
    float sum[3] = { 0, 0, 0 }, g[3] = { 0, 0, 0 }; int k = 0;
    for (int i = 0; i < 8; i++) {
        float p[3] = { (i & 1) - 0.5f, ((i >> 1) & 1) - 0.5f, ((i >> 2) & 1) - 0.5f };
        float s = cls[i] == SC_OPEN ? 1.f : -1.f;   // (towards the open side: outward)
        for (int c = 0; c < 3; c++) g[c] += s * p[c];
        for (int bit : { 1, 2, 4 }) {   // the 3 edges going up from this centre: where they cross the surface (their middle)
            if (i & bit) continue;
            int j = i | bit; if (cls[i] == SC_CUBE || cls[j] == SC_CUBE || (cls[i] == SC_OPEN) == (cls[j] == SC_OPEN)) continue;   // (a wall isn't a hill: the ground doesn't climb it)
            for (int c = 0; c < 3; c++) sum[c] += p[c] + (c == (bit == 1 ? 0 : bit == 2 ? 1 : 2) ? 0.5f : 0.f);
            k++;
        }
    }
    bool lock[3], noUp; cubeLocks(cls, lock, noUp);
    for (int c = 0; c < 3; c++) off[c] = lock[c] || !k ? 0.f : sum[c] / (float)k;
    if (noUp) off[1] = std::min(off[1], 0.f);
    float l = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    if (l > 1e-5f) for (int c = 0; c < 3; c++) n[c] = g[c] / l; else { n[0] = 0; n[1] = 1; n[2] = 0; }
    return true;
}

bool smoothCornerSoft(const uint8_t c64[64], float off[3], float n[3]) {
    auto at = [&](int x, int y, int z) { return c64[x + 4 * y + 16 * z]; };
    uint8_t c8[8];
    for (int i = 0; i < 8; i++) c8[i] = at(1 + (i & 1), 1 + ((i >> 1) & 1), 1 + ((i >> 2) & 1));
    float o8[3], n8[3];
    if (!smoothCornerFrom(c8, o8, n8)) return false;   // (stays put: as before)
    // the softened ground at the 8 block centres: 1 2 1 on each axis over the 3 x 3 x 3 around each (open 0, anything else 1)
    // (a plain cube counts as what is beside it at its height: the ground goes on as if the wall weren't there)
    float fill[4];
    for (int y = 0; y < 4; y++) { int n = 0, f = 0; for (int z = 0; z < 4; z++) for (int x = 0; x < 4; x++) { uint8_t c = at(x, y, z); if (c == SC_CUBE) continue; n++; f += c != SC_OPEN; } fill[y] = n ? (float)f / n : 1.f; }
    float d[8];
    for (int i = 0; i < 8; i++) {
        int bx = 1 + (i & 1), by = 1 + ((i >> 1) & 1), bz = 1 + ((i >> 2) & 1); float s = 0;
        for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int x = bx + dx, y = by + dy, z = bz + dz; if (x < 0 || y < 0 || z < 0 || x > 3 || y > 3 || z > 3) continue;
            float w = (dx ? 1.f : 2.f) * (dy ? 1.f : 2.f) * (dz ? 1.f : 2.f);
            const uint8_t c = at(x, y, z); s += w * (c == SC_OPEN ? 0.f : c == SC_CUBE ? fill[y] : 1.f);
        }
        d[i] = s / 64.f;
    }
    float sum[3] = { 0, 0, 0 }, g[3] = { 0, 0, 0 }; int k = 0;
    for (int i = 0; i < 8; i++) {
        float p[3] = { (i & 1) - 0.5f, ((i >> 1) & 1) - 0.5f, ((i >> 2) & 1) - 0.5f };
        for (int a = 0; a < 3; a++) g[a] += (0.5f - d[i]) * p[a];   // (toward the open side)
        for (int bit : { 1, 2, 4 }) {
            if (i & bit) continue;
            int j = i | bit; if (c8[i] == SC_CUBE || c8[j] == SC_CUBE || (c8[i] == SC_OPEN) == (c8[j] == SC_OPEN)) continue;   // (a wall isn't a hill)
            int ax = bit == 1 ? 0 : bit == 2 ? 1 : 2;
            float t = 0.5f;   // where along i -> j the softened ground is half solid (kept inside the box)
            if (std::fabs(d[j] - d[i]) > 1e-4f) t = std::clamp((0.5f - d[i]) / (d[j] - d[i]), 0.08f, 0.92f);
            for (int a = 0; a < 3; a++) sum[a] += p[a] + (a == ax ? t : 0.f);
            k++;
        }
    }
    bool lock[3], noUp; cubeLocks(c8, lock, noUp);
    for (int a = 0; a < 3; a++) off[a] = lock[a] || !k ? 0.f : sum[a] / (float)k;
    if (noUp) off[1] = std::min(off[1], 0.f);
    float l = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    if (l > 1e-5f) for (int a = 0; a < 3; a++) n[a] = g[a] / l; else for (int a = 0; a < 3; a++) n[a] = n8[a];
    return true;
}

static std::atomic<bool> gFaceted{ true };
void setSmoothFaceted(bool on) { gFaceted = on; }
bool smoothFaceted() { return gFaceted; }

bool triTouchesBox(const V3& a, const V3& b, const V3& c, const double lo[3], const double hi[3]) {
    // quick no: the triangle's own box misses
    if (std::max({ a.x, b.x, c.x }) < lo[0] || std::min({ a.x, b.x, c.x }) > hi[0]) return false;
    if (std::max({ a.y, b.y, c.y }) < lo[1] || std::min({ a.y, b.y, c.y }) > hi[1]) return false;
    if (std::max({ a.z, b.z, c.z }) < lo[2] || std::min({ a.z, b.z, c.z }) > hi[2]) return false;
    // cut it to the box's x and z range: what's left is one flat piece, so its heights run without gaps from lowest to highest
    V3 poly[12], tmp[12]; int n = 3; poly[0] = a; poly[1] = b; poly[2] = c;
    auto clip = [&](int axis, double v, bool keepAbove) {
        auto val = [&](const V3& p) { return axis == 0 ? p.x : p.z; };
        auto in = [&](const V3& p) { return keepAbove ? val(p) >= v : val(p) <= v; };
        int m = 0;
        for (int i = 0; i < n; i++) {
            const V3& P = poly[i]; const V3& Q = poly[(i + 1) % n];
            bool pi = in(P), qi = in(Q);
            if (pi) tmp[m++] = P;
            if (pi != qi) { double t = (v - val(P)) / (val(Q) - val(P)); tmp[m++] = P + (Q - P) * t; }
        }
        n = m; for (int i = 0; i < n; i++) poly[i] = tmp[i];
    };
    clip(0, lo[0], true); if (n == 0) return false;
    clip(0, hi[0], false); if (n == 0) return false;
    clip(2, lo[2], true); if (n == 0) return false;
    clip(2, hi[2], false); if (n == 0) return false;
    double ylo = poly[0].y, yhi = poly[0].y;
    for (int i = 1; i < n; i++) { ylo = std::min(ylo, poly[i].y); yhi = std::max(yhi, poly[i].y); }
    return yhi >= lo[1] && ylo <= hi[1];
}

bool rayTri(const V3& o, const V3& d, const V3& a, const V3& b, const V3& c, double& t) {   // Moller-Trumbore, both sides
    V3 e1 = b - a, e2 = c - a, p = cross(d, e2);
    double det = dot(e1, p); if (std::fabs(det) < 1e-12) return false;
    double inv = 1.0 / det; V3 s = o - a;
    double u = dot(s, p) * inv; if (u < -1e-7 || u > 1 + 1e-7) return false;
    V3 q = cross(s, e1);
    double v = dot(d, q) * inv; if (v < -1e-7 || u + v > 1 + 1e-7) return false;
    t = dot(e2, q) * inv; return t >= 0;
}

} // namespace mc
