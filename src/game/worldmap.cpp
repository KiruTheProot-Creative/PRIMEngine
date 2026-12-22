// worldmap.cpp : what he has seen of the world, and the parchment it is drawn on (worldmap.h)
#include "worldmap.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace mc {

MapKind mapKindOfBlock(const std::string& name, bool liquid) {
    if (liquid) { std::string n = name; for (char& c : n) c = (char)std::tolower((unsigned char)c); return n.find("lava") != std::string::npos ? MapKind::Rock : MapKind::Water; }
    std::string n = name; for (char& c : n) c = (char)std::tolower((unsigned char)c);
    auto has = [&](const char* w) { return n.find(w) != std::string::npos; };
    if (has("leaves") || has("leaf") || has("log") || has("bush") || has("hedge")) return MapKind::Trees;
    if (has("path") || has("road") || has("gravel") || has("cobble") || has("paving") || has("brick")) return MapKind::Road;
    if (has("sand")) return MapKind::Sand;
    if (has("snow") || has("ice")) return MapKind::Snow;
    if (has("stone") || has("rock") || has("granite") || has("slate") || has("basalt") || has("cliff")) return MapKind::Rock;
    return MapKind::Land;
}
bool WorldMapData::needsColour(int cx, int cz) const {
    auto it = chunks.find({ cx, cz }); if (it == chunks.end() || readNow.count({ cx, cz })) return false;
    bool land = false;
    for (const MapColumn& c : it->second) { if (c.kind == MapKind::Water || c.kind == MapKind::Unknown) continue; if (c.rgb) return false; land = true; }
    return land;
}
MapColumn WorldMapData::at(int x, int z) const {
    auto it = chunks.find({ x >> 4, z >> 4 }); if (it == chunks.end()) return {};
    return it->second[(size_t)((z & 15) * 16 + (x & 15))];
}
bool WorldMapData::bounds(int& x0, int& z0, int& x1, int& z1) const {
    if (chunks.empty()) return false;
    x0 = z0 = 1 << 30; x1 = z1 = -(1 << 30);
    for (auto& c : chunks) { x0 = std::min(x0, c.first.first * 16); z0 = std::min(z0, c.first.second * 16); x1 = std::max(x1, c.first.first * 16 + 16); z1 = std::max(z1, c.first.second * 16 + 16); }
    return true;
}
std::vector<uint8_t> WorldMapData::bytes() const {
    std::vector<uint8_t> b = { 'P', 'M', 'A', 'P', 2 };   // (2: with the ground's colour)
    auto i32 = [&](int v) { for (int k = 0; k < 4; k++) b.push_back((uint8_t)((uint32_t)v >> (k * 8))); };
    i32((int)chunks.size());
    for (auto& c : chunks) { i32(c.first.first); i32(c.first.second); for (const MapColumn& m : c.second) { b.push_back((uint8_t)m.kind); b.push_back((uint8_t)(m.h & 255)); b.push_back((uint8_t)((uint16_t)m.h >> 8)); for (int k = 0; k < 3; k++) b.push_back((uint8_t)(m.rgb >> (k * 8))); } }
    return b;
}
bool WorldMapData::fromBytes(const std::vector<uint8_t>& b) {
    chunks.clear(); readNow.clear(); if (b.size() < 9 || std::memcmp(b.data(), "PMAP", 4) != 0 || (b[4] != 1 && b[4] != 2)) return false;
    const int per = b[4] == 2 ? 6 : 3;   // (bytes a column)
    size_t p = 5; auto i32 = [&]() { uint32_t v = 0; for (int k = 0; k < 4; k++) v |= (uint32_t)b[p++] << (k * 8); return (int)v; };
    int n = i32();
    for (int i = 0; i < n; i++) {
        if (p + 8 + 256 * (size_t)per > b.size()) return false;
        int cx = i32(), cz = i32(); std::array<MapColumn, 256> cols;
        for (MapColumn& m : cols) { m.kind = (MapKind)std::min<int>(b[p], (int)MapKind::Snow); m.h = (int16_t)(b[p + 1] | (b[p + 2] << 8)); m.rgb = per == 6 ? (uint32_t)b[p + 3] | ((uint32_t)b[p + 4] << 8) | ((uint32_t)b[p + 5] << 16) : 0; p += per; }
        chunks[{ cx, cz }] = cols;
    }
    return true;
}

// ---------------------------------------------------------------- the parchment
static float hash2(int x, int y, uint32_t s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 0xFFFFFF) / 16777215.f; }
static float vnoise(float x, float y, uint32_t s) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y); float fx = x - ix, fy = y - iy; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = hash2(ix, iy, s), b = hash2(ix + 1, iy, s), c = hash2(ix, iy + 1, s), d = hash2(ix + 1, iy + 1, s);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
static float fbm(float x, float y, uint32_t s) { return vnoise(x, y, s) * 0.55f + vnoise(x * 2.1f, y * 2.1f, s + 1) * 0.3f + vnoise(x * 4.3f, y * 4.3f, s + 2) * 0.15f; }
static void boxBlur(std::vector<float>& f, int W, int H, int r) {
    std::vector<float> t(f.size());
    for (int y = 0; y < H; y++) { float acc = 0; int n = 0; for (int x = -r; x < W + r; x++) { if (x + r < W && x + r >= 0) { acc += f[y * W + x + r]; n++; } if (x - r - 1 >= 0 && x - r - 1 < W) { acc -= f[y * W + x - r - 1]; n--; } if (x >= 0 && x < W) t[y * W + x] = n ? acc / n : 0; } }
    for (int x = 0; x < W; x++) { float acc = 0; int n = 0; for (int y = -r; y < H + r; y++) { if (y + r < H && y + r >= 0) { acc += t[(y + r) * W + x]; n++; } if (y - r - 1 >= 0 && y - r - 1 < H) { acc -= t[(y - r - 1) * W + x]; n--; } if (y >= 0 && y < H) f[y * W + x] = n ? acc / n : 0; } }
}
static float bilin(const std::vector<float>& f, int W, int H, float x, float y) {
    x -= 0.5f; y -= 0.5f; int ix = (int)std::floor(x), iy = (int)std::floor(y); float fx = x - ix, fy = y - iy;
    auto g = [&](int a, int b) { a = std::clamp(a, 0, W - 1); b = std::clamp(b, 0, H - 1); return f[(size_t)b * W + a]; };
    return (g(ix, iy) * (1 - fx) + g(ix + 1, iy) * fx) * (1 - fy) + (g(ix, iy + 1) * (1 - fx) + g(ix + 1, iy + 1) * fx) * fy;
}

void drawParchment(const WorldMapData& map, int x0, int z0, int x1, int z1, int ppb, Parchment& out, uint32_t seed) {
    const int W = std::max(1, x1 - x0), H = std::max(1, z1 - z0); ppb = std::max(1, ppb);
    out.w = W * ppb; out.h = H * ppb; out.x0 = x0; out.z0 = z0; out.ppb = ppb; out.rgba.assign((size_t)out.w * out.h * 4, 0);
    // the fields, a value a block
    std::vector<float> known(W * H), water(W * H), trees(W * H), hill(W * H), road(W * H), sand(W * H), height(W * H);
    for (int z = 0; z < H; z++) for (int x = 0; x < W; x++) {
        MapColumn c = map.at(x0 + x, z0 + z); size_t i = (size_t)z * W + x; bool k = c.kind != MapKind::Unknown;
        known[i] = k; water[i] = c.kind == MapKind::Water; trees[i] = c.kind == MapKind::Trees; road[i] = c.kind == MapKind::Road; sand[i] = c.kind == MapKind::Sand;
        hill[i] = c.kind == MapKind::Rock || c.kind == MapKind::Snow; height[i] = c.h;
    }
    std::vector<float> hk(W * H), kk = known; for (size_t i = 0; i < hk.size(); i++) hk[i] = height[i] * known[i];
    boxBlur(hk, W, H, 7); boxBlur(kk, W, H, 7);   // (the height around, of explored ground only: unexplored isn't low ground)
    for (size_t i = 0; i < hill.size(); i++) if (known[i] && water[i] == 0 && kk[i] > 0.2f && height[i] - hk[i] / kk[i] > 3.5f) hill[i] = 1;
    std::vector<float> knownS = known, waterS = water, treesS = trees, hillS = hill, sandS = sand; boxBlur(knownS, W, H, 5); boxBlur(knownS, W, H, 4); { std::vector<float> kw = known; for (size_t i = 0; i < waterS.size(); i++) waterS[i] *= known[i]; boxBlur(waterS, W, H, 1); boxBlur(kw, W, H, 1);
      for (size_t i = 0; i < waterS.size(); i++) waterS[i] = kw[i] > 0.05f ? waterS[i] / kw[i] : 0; }   // (of explored ground only: no coast along the unexplored edge)
    { std::vector<float> wsp = waterS; for (int pass = 0; pass < 4; pass++) for (int z = 0; z < H; z++) for (int x = 0; x < W; x++) { size_t i = (size_t)z * W + x; if (known[i]) continue; float sum = 0; int n = 0;
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) { int a2 = x + dx, b2 = z + dz; if (a2 < 0 || b2 < 0 || a2 >= W || b2 >= H) continue; size_t j = (size_t)b2 * W + a2; if (known[j] || wsp[j] >= 0) { sum += wsp[j]; n++; } }
        if (n) wsp[i] = sum / n; } waterS = wsp; }   // (and spread a little into the unexplored edge, where the paper is burnt away)
    boxBlur(treesS, W, H, 2); boxBlur(hillS, W, H, 2); boxBlur(sandS, W, H, 1);
    std::vector<float> shore(W * H, 99.f);   // water: blocks to the nearest land (for the hatching), a few steps out
    for (int pass = 0; pass < 6; pass++) for (int z = 0; z < H; z++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)z * W + x; if (!water[i] && known[i]) { shore[i] = 0; continue; }   // (unexplored isn't shore)
        float best = shore[i]; for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) { int a = x + dx, b = z + dz; if (a < 0 || b < 0 || a >= W || b >= H) continue; best = std::min(best, shore[(size_t)b * W + a] + 1); }
        shore[i] = best;
    }
    const float paper[3] = { 214, 194, 150 }, wet[3] = { 160, 140, 104 }, ink[3] = { 52, 36, 22 }, burn[3] = { 72, 48, 28 };
    auto put = [&](int px, int py, const float c[3], float a) {
        if (px < 0 || py < 0 || px >= out.w || py >= out.h || a <= 0) return; uint8_t* o = &out.rgba[((size_t)py * out.w + px) * 4]; if (o[3] == 0) return;
        a = std::min(1.f, a); for (int k = 0; k < 3; k++) o[k] = (uint8_t)(o[k] + (c[k] - o[k]) * a);
    };
    for (int py = 0; py < out.h; py++) for (int px = 0; px < out.w; px++) {
        float bx = (px + 0.5f) / ppb, bz = (py + 0.5f) / ppb;   // (in blocks from the top left)
        float tear = (fbm(bx * 0.09f, bz * 0.09f, seed + 9) - 0.5f) * 0.55f + (fbm(bx * 0.5f, bz * 0.5f, seed + 5) - 0.5f) * 0.22f + (vnoise(bx * 2.4f, bz * 2.4f, seed + 4) - 0.5f) * 0.08f;   // (torn: big bites, small ones, a ragged rim)
        float e = bilin(knownS, W, H, bx, bz) + tear;
        if (e < 0.42f) continue;   // (not explored: see-through)
        float m = 0.84f + 0.2f * fbm(bx * 0.05f, bz * 0.05f, seed) + 0.06f * vnoise(bx * 0.9f, bz * 0.9f, seed + 3);   // the paper's mottling
        float c[3]; for (int k = 0; k < 3; k++) c[k] = paper[k] * m;
        int cx = std::clamp((int)bx, 0, W - 1), cz = std::clamp((int)bz, 0, H - 1); MapColumn col = map.at(x0 + cx, z0 + cz);
        if (col.rgb && col.kind != MapKind::Water) {   // the ground's own colour, painted on the paper: mostly paper, in a few flat tones, lit from the north-west
            float g[3] = { (float)(col.rgb & 255), (float)((col.rgb >> 8) & 255), (float)((col.rgb >> 16) & 255) };
            int nx = std::max(0, cx - 1), nz = std::max(0, cz - 1);
            float shade = std::clamp(1 + (height[(size_t)cz * W + cx] - height[(size_t)nz * W + nx]) * 0.06f, 0.8f, 1.15f);
            float v[3]; for (int k = 0; k < 3; k++) v[k] = g[k] * 0.45f + paper[k] * m * 0.55f;
            float L = 0.3f * v[0] + 0.59f * v[1] + 0.11f * v[2], Lq = std::max(1.f, std::round(L * shade / 28.f) * 28.f);   // (flat washes: the brightness in a few steps, the colour kept)
            for (int k = 0; k < 3; k++) c[k] = v[k] * (Lq / std::max(1.f, L)) * 0.6f + paper[k] * m * 0.4f * shade;
        }
        float sd = bilin(sandS, W, H, bx, bz); if (sd > 0.3f && !col.rgb) for (int k = 0; k < 3; k++) c[k] = c[k] * (1 - 0.08f * sd) + 236 * 0.08f * sd;
        float w = bilin(waterS, W, H, bx, bz);
        if (w > 0.5f) {
            float deep = 1 - 0.3f * std::clamp(bilin(shore, W, H, bx, bz) / 6.f, 0.f, 1.f);   // (farther from the shore: darker, as if deeper)
            for (int k = 0; k < 3; k++) c[k] = wet[k] * m * deep;
            float d = bilin(shore, W, H, bx, bz);
            if (d < 5.5f && ((px + py) % std::max(5, ppb + 3)) < std::max(1, ppb / 3)) for (int k = 0; k < 3; k++) c[k] += (ink[k] - c[k]) * 0.6f * (1 - d / 5.5f);   // (hatched along the shore)
        }
        // the coastline: where the water field crosses a half, inked
        float wl = bilin(waterS, W, H, bx - 0.7f / ppb * 1.6f, bz), wr = bilin(waterS, W, H, bx + 0.7f / ppb * 1.6f, bz), wu = bilin(waterS, W, H, bx, bz - 0.7f / ppb * 1.6f), wd = bilin(waterS, W, H, bx, bz + 0.7f / ppb * 1.6f);
        float lo = std::min(std::min(wl, wr), std::min(wu, wd)), hi = std::max(std::max(wl, wr), std::max(wu, wd));
        if (lo < 0.5f && hi >= 0.5f) for (int k = 0; k < 3; k++) c[k] += (ink[k] - c[k]) * 0.92f;
        // the burnt edge
        float b = std::clamp((e - 0.42f) / 0.3f, 0.f, 1.f);
        for (int k = 0; k < 3; k++) c[k] = burn[k] + (c[k] - burn[k]) * (0.12f + 0.88f * std::sqrt(b));
        uint8_t* o = &out.rgba[((size_t)py * out.w + px) * 4];
        for (int k = 0; k < 3; k++) o[k] = (uint8_t)std::clamp(c[k], 0.f, 255.f);
        o[3] = (uint8_t)(255 * std::clamp((e - 0.42f) / 0.04f, 0.f, 1.f));
    }
    // the marks: trees and peaks on a loose grid, dots along roads (in pixels: a mark is about as big at any scale)
    const float sz = std::max(1.f, ppb / 4.f);
    auto disc = [&](float cx, float cy, float r, float a) { for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) { float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy); put(x, y, ink, a * std::clamp(r + 0.5f - d, 0.f, 1.f)); } };
    auto ring = [&](float cx, float cy, float r, float th, float a) { for (int y = (int)(cy - r - 2); y <= (int)(cy + r + 2); y++) for (int x = (int)(cx - r - 2); x <= (int)(cx + r + 2); x++) { float d = std::fabs(std::hypot(x + 0.5f - cx, y + 0.5f - cy) - r); put(x, y, ink, a * std::clamp(th * 0.5f + 0.5f - d, 0.f, 1.f)); } };
    auto line = [&](float ax, float ay, float bx2, float by2, float th, float a) { float L = std::hypot(bx2 - ax, by2 - ay); int n = std::max(2, (int)(L * 2)); for (int i = 0; i <= n; i++) { float t = (float)i / n; disc(ax + (bx2 - ax) * t, ay + (by2 - ay) * t, th * 0.5f, a); } };
    const int G = 6;   // blocks between marks
    for (int gz = 0; gz < H; gz += G) for (int gx = 0; gx < W; gx += G) {
        float jx = gx + G * (0.2f + 0.6f * hash2(gx, gz, seed + 21)), jz = gz + G * (0.2f + 0.6f * hash2(gx, gz, seed + 22));
        if (jx >= W || jz >= H) continue;
        size_t i = (size_t)(int)jz * W + (int)jx; if (!known[i] || water[i] > 0) continue;
        if (bilin(knownS, W, H, jx, jz) < 0.75f) continue;   // (not on the burnt edge)
        float px = jx * ppb, py = jz * ppb;
        if (bilin(hillS, W, H, jx, jz) > 0.55f && hash2(gx, gz, seed + 23) < 0.55f) { line(px - 6 * sz, py + 4 * sz, px, py - 5 * sz, 1.6f * sz, 0.9f); line(px, py - 5 * sz, px + 6 * sz, py + 4 * sz, 1.6f * sz, 0.9f); }
        else if (bilin(treesS, W, H, jx, jz) > 0.4f) { ring(px, py - 3 * sz, 2.6f * sz, 1.1f * sz, 0.85f); line(px, py, px, py + 4 * sz, 1.1f * sz, 0.85f); }
    }
    for (int z = 0; z < H; z++) for (int x = 0; x < W; x++) if (road[(size_t)z * W + x] > 0 && ((x + z) & 1) == 0) disc((x + 0.5f) * ppb, (z + 0.5f) * ppb, 0.9f * sz, 0.75f);
}

ParchmentJob::~ParchmentJob() { if (th.joinable()) th.join(); }
bool ParchmentJob::start(const WorldMapData& map, int x0, int z0, int x1, int z1, int ppb, uint32_t seed) {
    if (th.joinable()) return false;
    copy = map; done = false;
    th = std::thread([this, x0, z0, x1, z1, ppb, seed]() { drawParchment(copy, x0, z0, x1, z1, ppb, result, seed); done = true; });
    return true;
}
bool ParchmentJob::take(Parchment& out) {
    if (!th.joinable() || !done.load()) return false;
    th.join(); out = std::move(result); result = Parchment{}; done = false;
    return true;
}

}
