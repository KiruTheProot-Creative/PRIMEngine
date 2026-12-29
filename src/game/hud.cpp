// hud.cpp : see hud.h
#include "hud.h"
#include <algorithm>
#include <cmath>

namespace mc {

void StaminaPool::spend(float cost) {
    if (cost <= 0) return;
    value = std::max(0.f, value - cost); sinceSpent = 0;
}
void StaminaPool::update(float dt, bool sprinting, bool blocking, float drain, float regen, float delay, float blockRegen) {
    dt = std::max(0.f, dt);
    if (sprinting) {
        value = std::max(0.f, value - drain * dt); sinceSpent = 0;
        if (value <= 0) winded = true;
    } else {
        sinceSpent += dt;
        if (sinceSpent >= delay) value = std::min(max, value + regen * (blocking ? blockRegen : 1.f) * dt);
    }
    if (winded && value >= max * 0.2f) winded = false;
}

void minimapRows(MinimapImage& img, int cx, int cz, int row0, int row1, const ColumnFn& top) {
    if (img.size <= 0) return;
    if ((int)img.px.size() != img.size * img.size) img.px.assign((size_t)img.size * img.size, 0);
    img.originX = cx - img.size / 2; img.originZ = cz - img.size / 2;
    row0 = std::max(0, row0); row1 = std::min(img.size, row1);
    std::vector<int> above(img.size, 0); std::vector<uint32_t> aboveCol(img.size, 0);
    for (int x = 0; x < img.size; x++) { int h = 0; aboveCol[x] = top(img.originX + x, img.originZ + row0 - 1, h); above[x] = h; }   // (the row to the north: for the shading)
    for (int y = row0; y < row1; y++) {
        int west = 0; { int h = 0; uint32_t c = top(img.originX - 1, img.originZ + y, h); west = c ? h : 0; }
        for (int x = 0; x < img.size; x++) {
            int h = 0; uint32_t c = top(img.originX + x, img.originZ + y, h);
            uint32_t& o = img.px[(size_t)y * img.size + x];
            if (!c) { o = 0xFF0E0E10; above[x] = h; aboveCol[x] = 0; west = h; continue; }   // (nothing: near black)
            // lit from the north-west: a step up toward it is a shadow, a step down a highlight
            int dn = aboveCol[x] ? h - above[x] : 0, dw = h - west;
            float k = 0.86f + std::clamp((dn + dw) * 0.07f, -0.22f, 0.22f);
            int r = (int)std::clamp((c & 255) * k, 0.f, 255.f), g = (int)std::clamp(((c >> 8) & 255) * k, 0.f, 255.f), b = (int)std::clamp(((c >> 16) & 255) * k, 0.f, 255.f);
            o = 0xFF000000u | (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16);
            above[x] = h; aboveCol[x] = c; west = h;
        }
    }
}

void minimapPoint(double hx, double hz, double x, double z, float blocksAcross, float mapPx, float& ox, float& oy, bool& inside) {
    float k = mapPx / std::max(1.f, blocksAcross);
    ox = (float)(x - hx) * k; oy = (float)(z - hz) * k;   // (north is -z: up on the map)
    float r = mapPx * 0.5f, l = std::sqrt(ox * ox + oy * oy);
    inside = l <= r;
    if (!inside && l > 1e-6f) { ox *= r / l; oy *= r / l; }
}

}
