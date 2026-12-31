#pragma once
// Where on the screen a lake can show: the mirrored world is only drawn there, and not at all when no water is in view.
// Positions are relative to the camera; m is the view-projection, points as rows (x' = x m0 + y m4 + z m8 + m12 ...).
#include <algorithm>

namespace mc {

struct ScreenRect {
    bool any = false; float x0 = 1, y0 = 1, x1 = -1, y1 = -1;   // -1 .. 1, y up
    bool whole() const { return any && x0 <= -1 && y0 <= -1 && x1 >= 1 && y1 >= 1; }
    // a level square of water (its corner x, z, its size, its height), as far as it lies before the camera
    void addSquare(const float m[16], float x, float z, float size, float height) {
        struct P { float x, y, w; }; P in[4], out[8]; int n = 0;
        const float cx[4] = { x, x + size, x + size, x }, cz[4] = { z, z, z + size, z + size }; const float W = 0.02f;
        for (int i = 0; i < 4; i++) in[i] = { cx[i] * m[0] + height * m[4] + cz[i] * m[8] + m[12], cx[i] * m[1] + height * m[5] + cz[i] * m[9] + m[13], cx[i] * m[3] + height * m[7] + cz[i] * m[11] + m[15] };
        for (int i = 0; i < 4; i++) {
            const P &a = in[i], &b = in[(i + 1) % 4]; if (a.w >= W) out[n++] = a;
            if ((a.w >= W) != (b.w >= W)) { const float t = (W - a.w) / (b.w - a.w); out[n++] = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, W }; }
        }
        if (!n) return; float lx = 1e9f, ly = 1e9f, hx = -1e9f, hy = -1e9f;
        for (int i = 0; i < n; i++) { const float px = out[i].x / out[i].w, py = out[i].y / out[i].w; lx = std::min(lx, px); hx = std::max(hx, px); ly = std::min(ly, py); hy = std::max(hy, py); }
        if (hx < -1 || lx > 1 || hy < -1 || ly > 1) return;
        any = true; x0 = std::min(x0, std::max(lx, -1.f)); y0 = std::min(y0, std::max(ly, -1.f)); x1 = std::max(x1, std::min(hx, 1.f)); y1 = std::max(y1, std::min(hy, 1.f));
    }
    void widen(float by) { if (!any) return; x0 = std::max(-1.f, x0 - by); y0 = std::max(-1.f, y0 - by); x1 = std::min(1.f, x1 + by); y1 = std::min(1.f, y1 + by); }   // (waves bend the picture)
    // the view narrowed to it: after this, "in view" means "in the rectangle"
    void narrow(const float m[16], float out[16]) const {
        const float hx = std::max(1e-4f, (x1 - x0) / 2), hy = std::max(1e-4f, (y1 - y0) / 2), cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        for (int r = 0; r < 4; r++) { const float x = m[r * 4], y = m[r * 4 + 1], w = m[r * 4 + 3]; out[r * 4] = (x - cx * w) / hx; out[r * 4 + 1] = (y - cy * w) / hy; out[r * 4 + 2] = m[r * 4 + 2]; out[r * 4 + 3] = w; }
    }
};

} // namespace mc
