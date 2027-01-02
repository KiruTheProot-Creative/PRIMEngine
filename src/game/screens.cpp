#include "screens.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mc {

static const uint8_t FONT[95][5] = {
    {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0,8,7,3,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x2A,0x1C,0x7F,0x1C,0x2A},{8,8,0x3E,8,8},{0,0x80,0x70,0x30,0},{8,8,8,8,8},{0,0,0x60,0x60,0},{0x20,0x10,8,4,2},
    {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,9,7},{0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0,0,0x14,0,0},{0,0x40,0x34,0,0},{0,8,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x59,9,6},
    {0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x41,0x51,0x73},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0x1C,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},{3,1,0x7F,1,3},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x59,0x49,0x4D,0x43},{0,0x7F,0x41,0x41,0x41},{2,4,8,0x10,0x20},{0,0x41,0x41,0x41,0x7F},{4,2,1,2,4},{0x40,0x40,0x40,0x40,0x40},
    {0,3,7,8,0},{0x20,0x54,0x54,0x78,0x40},{0x7F,0x28,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x28},{0x38,0x44,0x44,0x28,0x7F},{0x38,0x54,0x54,0x54,0x18},{0,8,0x7E,9,2},{0x18,0xA4,0xA4,0x9C,0x78},{0x7F,8,4,4,0x78},{0,0x44,0x7D,0x40,0},{0x20,0x40,0x40,0x3D,0},{0x7F,0x10,0x28,0x44,0},{0,0x41,0x7F,0x40,0},{0x7C,4,0x78,4,0x78},{0x7C,8,4,4,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0xFC,0x18,0x24,0x24,0x18},{0x18,0x24,0x24,0x18,0xFC},{0x7C,8,4,4,8},{0x48,0x54,0x54,0x54,0x24},{4,4,0x3F,0x44,0x24},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x4C,0x90,0x90,0x90,0x7C},{0x44,0x64,0x54,0x4C,0x44},{0,8,0x36,0x41,0},{0,0,0x77,0,0},{0,0x41,0x36,8,0},{2,1,2,4,2} };
static const uint32_t LIT = 0xF1F8F4, TEXT = 0xA9B6AF, QUIET = 0x7F8B85, DARK = 0x3A423E, AMBER = 0xE3A03C, RED = 0xF0402C;

void ScreenPic::dot(int x, int y, uint32_t c, float k) { if (x < 0 || y < 0 || x >= w || y >= h) return; auto q = [&](int s) { return (uint32_t)std::clamp(((c >> s) & 255) * k, 0.f, 255.f); }; px[(size_t)y * w + x] = 0xFF000000u | q(0) << 16 | q(8) << 8 | q(16); }
void ScreenPic::box(int x, int y, int W, int H, uint32_t c, float k) { for (int j = y; j < y + H; j++) for (int i = x; i < x + W; i++) dot(i, j, c, k); }
void ScreenPic::text(int x, int y, const std::string& t, uint32_t c, int big, float k) {
    for (char ch : t) { const int n = (unsigned char)ch - 32; if (n >= 0 && n < 95) for (int i = 0; i < 5; i++) for (int j = 0; j < 8; j++) if (FONT[n][i] >> j & 1) box(x + i * big, y + j * big, big, big, c, k); x += 6 * big; }
}

void MechFace::make(const MechDef& d, const MechBook& book, const MechRig& rig, const MeshModel* const gun[2], int W, int H) {
    w = W; h = H; zone.assign((size_t)W * H, 255); light.assign((size_t)W * H, 0); if (!rig.m) return; const MeshModel& m = *rig.m; std::vector<float> deep((size_t)W * H, 1e9f);
    struct Tri { V3 p[3]; int z; }; std::vector<Tri> T; auto take = [&](const MeshModel& q, const std::function<V3(V3)>& to, const std::function<int(int)>& zn) { for (size_t t = 0; t + 2 < q.idx.size(); t += 3) { Tri r; for (int k = 0; k < 3; k++) { const float* v = q.raw[q.idx[t + k]].p; r.p[k] = to({ v[0], v[1], v[2] }); } r.z = zn((int)q.idx[t]); T.push_back(r); } };
    take(m, [](V3 p) { return p; }, [&](int v) { const int z = m.vpart.size() == m.raw.size() && m.vpart[v] < m.parts.size() ? d.zoneOf(m.parts[m.vpart[v]].name) : 0; return z < 0 ? 0 : z; });
    Mech rest; for (int s = 0; s < 2 && s < (int)d.sockets.size(); s++) { const MechGun* g = book.gun(d.sockets[s].gun); if (!g || !gun[s] || s >= (int)rig.socket.size() || rig.socket[s] < 0) continue; int z = d.zoneOf(d.sockets[s].bone); if (z < 0) z = 0; take(*gun[s], [&](V3 p) { return rest.gunRest(d, rig, s, *g, p); }, [&](int) { return z; }); }
    V3 lo{ 1e9, 1e9, 1e9 }, hi{ -1e9, -1e9, -1e9 }; for (const Tri& t : T) for (const V3& p : t.p) { lo.x = std::min(lo.x, p.x); hi.x = std::max(hi.x, p.x); lo.y = std::min(lo.y, p.y); hi.y = std::max(hi.y, p.y); } if (hi.x <= lo.x) return;
    const double k = std::min((W - 1) / (hi.x - lo.x), (H - 1) / (hi.y - lo.y)), cx = (lo.x + hi.x) / 2;   // (he looks at you: his left is on your right)
    for (const Tri& t : T) {
        double X[3], Y[3]; for (int i = 0; i < 3; i++) { X[i] = W / 2.0 + (t.p[i].x - cx) * k; Y[i] = H - 0.5 - (t.p[i].y - lo.y) * k; } const V3 n = normalize(cross(t.p[1] - t.p[0], t.p[2] - t.p[0])); const double area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (std::fabs(area) < 1e-6) continue;
        for (int y = std::max(0, (int)std::floor(std::min({ Y[0], Y[1], Y[2] }))); y <= std::min(H - 1, (int)std::ceil(std::max({ Y[0], Y[1], Y[2] }))); y++) for (int x = std::max(0, (int)std::floor(std::min({ X[0], X[1], X[2] }))); x <= std::min(W - 1, (int)std::ceil(std::max({ X[0], X[1], X[2] }))); x++) {
            const double px1 = x + 0.5, py1 = y + 0.5, a = ((X[1] - px1) * (Y[2] - py1) - (X[2] - px1) * (Y[1] - py1)) / area, b = ((X[2] - px1) * (Y[0] - py1) - (X[0] - px1) * (Y[2] - py1)) / area, c = 1 - a - b; if (a < 0 || b < 0 || c < 0) continue;
            const size_t i = (size_t)y * W + x; light[i] += 0.07f + 0.10f * (float)(1 - std::fabs(n.z)); const float z = (float)(t.p[0].z * a + t.p[1].z * b + t.p[2].z * c); if (z < deep[i]) { deep[i] = z; zone[i] = (uint8_t)t.z; } } }
    std::vector<float> was = light; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t i = (size_t)y * W + x; if (zone[i] == 255) continue; bool rim = x == 0 || y == 0 || x == W - 1 || y == H - 1; for (int q = 0; q < 4 && !rim; q++) { const size_t n = (size_t)(y + (q == 2) - (q == 3)) * W + x + (q == 0) - (q == 1); rim = zone[n] != zone[i]; } light[i] = std::min(1.f, was[i] * 0.55f + (rim ? 0.45f : 0.f)); }
}

void screenSize(double wide, double high, int& w, int& h) { const double k = std::min(16.4, 72 / std::max(0.1, high)); w = std::clamp((int)std::lround(wide * k), 12, 160); h = std::clamp((int)std::lround(high * k), 12, 72); }

void screenWeapons(ScreenPic& p, const ScreenNow& n) {
    const int cols = n.guns.size() > 3 ? 2 : 1, rows = std::max(2, ((int)n.guns.size() + cols - 1) / cols), W = p.w / cols, H = p.h / rows;   // (six: the left column is his left side)
    for (size_t i = 0; i < n.guns.size(); i++) {
        const ScreenGun& g = n.guns[i]; const int x = (cols > 1 ? (int)(i % 2) * W : 0) + 4, y = (int)(i / cols) * H + 3, in = W - 8; if (g.none) { p.text(x, y + H / 2 - 7, cols > 1 ? "-" : "No weapon", DARK); continue; }
        const float part = g.full > 0 ? (float)g.left / g.full : 1; const uint32_t c = g.left == 0 ? RED : part < 0.2f ? AMBER : g.firing ? LIT : TEXT; const int room = in - (g.barrels > 1 ? 9 : 0); std::string nm = g.name; if (ScreenPic::wide(nm) > room) nm = nm.substr(0, nm.find(' ')); while (ScreenPic::wide(nm) > room && nm.size() > 2) nm.pop_back();
        p.text(x, y, nm, g.firing ? LIT : QUIET); if (g.barrels > 1) { const int mx = x + in - 7; if (g.both) { p.box(mx, y + 1, 2, 5, c); p.box(mx + 4, y + 1, 2, 5, c); } else { p.box(mx, y, 6, 2, c); p.box(mx, y + 4, 6, 2, c); } }   // (burst: one above the other; full: side by side)
        char b[16]; snprintf(b, sizeof b, g.left < 0 ? "--" : "%d", g.left); if (g.laser && g.left < 0) snprintf(b, sizeof b, "%s", g.ready >= 0.999f ? "Ready" : "Charge"); const int big = H >= 30 && !g.laser ? 2 : 1; p.text(x + in - ScreenPic::wide(b, big), y + 9, b, c, big);
        const int by = y + 9 + 8 * (g.laser && H >= 30 ? 2 : big), bw = in, fill = (int)std::lround(bw * std::clamp(g.ready >= 0 ? g.ready : part, 0.f, 1.f)); if (by + 2 < (int)(i / cols + 1) * H) { p.box(x, by, bw, 2, DARK); p.box(x, by, fill, 2, g.ready >= 0 && g.ready < 0.999f ? QUIET : c); }
    }
}
void screenMech(ScreenPic& p, const ScreenNow& n, const MechFace& f) {
    const int ox = (p.w - f.w) / 2, oy = 2; for (int y = 0; y < f.h; y++) for (int x = 0; x < f.w; x++) { const size_t i = (size_t)y * f.w + x; if (f.zone[i] == 255) continue; const float hp = f.zone[i] < n.zones.size() ? n.zones[f.zone[i]] : 1; p.dot(ox + x, oy + y, hp <= 0 ? DARK : hp < 0.3f ? RED : hp < 0.7f ? AMBER : LIT, hp <= 0 ? 0.35f : 0.15f + 0.85f * f.light[i]); }
    // which way his legs point, seen from above: up is where his torso looks
    const double a = n.legs / 57.29578, cx = p.w / 2, cy = p.h - 7; for (int i = 0; i < 24; i++) p.dot((int)std::lround(cx + std::sin(i * 0.2618) * 5), (int)std::lround(cy - std::cos(i * 0.2618) * 5), DARK); for (double r = 0; r <= 5; r += 0.5) p.dot((int)std::lround(cx + std::sin(a) * r), (int)std::lround(cy - std::cos(a) * r), LIT);
}
void screenHeat(ScreenPic& p, const ScreenNow& n) {
    const float q = std::max(0.f, n.heat), warn = 0.75f; const bool over = q >= 1, show = !over || std::fmod(n.time, 0.5) < 0.3; const uint32_t c = over ? RED : q > warn ? AMBER : LIT; const bool up = p.h > p.w;
    if (up) { const int x = 4, w = p.w - 8, y0 = 4, H = p.h - 8; for (int i = 0; i < H; i += 3) { const float at = 1 - (i + 1.f) / H; p.box(x, y0 + i, w, 2, at < q && show ? c : DARK, at < q ? 1.f : 0.6f); } p.box(1, y0 + (int)(H * (1 - warn)), p.w - 2, 1, AMBER); return; }
    const int x0 = 5, W = p.w - 10, H = std::max(6, p.h / 4), y = p.h >= 50 ? p.h - H - 10 : p.h - H - 4; for (int i = 0; i < W; i += 4) { const float at = (i + 1.f) / W; p.box(x0 + i, y, 3, H, at < q && show ? c : DARK, at < q ? 1.f : 0.6f); } p.box(x0 + (int)(W * warn), y - 2, 1, H + 4, AMBER);
    char b[16]; snprintf(b, sizeof b, "%d%%", (int)std::lround(q * 100)); const int big = p.h >= 50 ? 3 : 2; p.text(x0, 5, "Heat", QUIET); p.text(x0 + W - ScreenPic::wide(b, big), 4, b, c, big);
}
int lampOf(const ScreenNow& n, int i, int lamps) {
    auto state = [&](const ScreenGun& g) { return g.none || g.left == 0 ? 1 : (g.full > 0 && g.left < g.full * 0.2f) || (g.ready >= 0 && g.ready < 0.999f) || g.spinning ? 2 : 3; };
    int s = 3; if (lamps > 3) { const size_t arm = i < 3 ? 0 : 1; s = arm < n.guns.size() ? state(n.guns[arm]) : 1; } else { bool any = false; for (const ScreenGun& g : n.guns) { if (g.none) continue; any = true; s = std::min(s, state(g)); } if (!any) s = 1; if (n.heat >= 1) s = 1; else if (n.heat > 0.75f) s = std::min(s, 2); for (float z : n.zones) if (z < 0.3f) s = 1; else if (z < 0.7f) s = std::min(s, 2); }
    return s == i % 3 + 1 ? s : 0;
}

} // namespace mc
