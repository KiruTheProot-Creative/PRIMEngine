#include "environment.h"
#include <algorithm>
#include <cmath>

namespace mc {

const std::vector<EnvType>& envTypes() {
    auto mk = [](std::initializer_list<float> v) { EnvLook l{}; float* p = &l.dayTop[0]; for (float x : v) *p++ = x; return l; };
    // dayTop dayHorizon lowHorizon | glowDay glowLow | sunHigh sunLow | ambDay ambLow | atmosphere haze clouds shimmer cold | particle kind amount colour
    static const std::vector<EnvType> t = {
        { "temperate", "Temperate", mk({ 0.10f, 0.27f, 0.80f,  0.50f, 0.67f, 0.95f,  1.05f, 0.55f, 0.28f,   0.9f, 0.75f, 0.5f,  1.5f, 0.6f, 0.2f,
                                         3.1f, 2.9f, 2.55f,  2.2f, 1.0f, 0.45f,   0.38f, 0.48f, 0.70f,  0.45f, 0.36f, 0.38f,
                                         1, 0, 1, 0, 0,   0, 0, 1, 1, 1 }) },
        { "desert", "Desert (hot)", mk({ 0.16f, 0.36f, 0.82f,  0.88f, 0.76f, 0.58f,  1.2f, 0.6f, 0.25f,   1.2f, 0.9f, 0.55f,  1.8f, 0.7f, 0.2f,
                                         3.8f, 3.4f, 2.8f,  2.6f, 1.2f, 0.4f,   0.50f, 0.48f, 0.45f,  0.55f, 0.40f, 0.30f,
                                         1, 0.0010f, 0.3f, 1, 0,   2, 0.25f, 0.9f, 0.75f, 0.55f }) },
        { "arctic", "Arctic (icy)", mk({ 0.12f, 0.30f, 0.85f,  0.62f, 0.78f, 0.98f,  0.95f, 0.65f, 0.6f,   0.8f, 0.8f, 0.9f,  1.2f, 0.6f, 0.5f,
                                         2.6f, 2.7f, 2.9f,  1.8f, 1.0f, 0.7f,   0.40f, 0.52f, 0.80f,  0.45f, 0.45f, 0.60f,
                                         1, 0.0012f, 0.8f, 0, 1,   4, 0.35f, 0.9f, 0.95f, 1.0f }) },
        { "space", "Space (no air)", mk({ 0, 0, 0,  0, 0, 0,  0, 0, 0,   0, 0, 0,  0, 0, 0,
                                         4.0f, 3.9f, 3.7f,  4.0f, 3.9f, 3.7f,   0.03f, 0.035f, 0.05f,  0.03f, 0.035f, 0.05f,
                                         0, 0, 0, 0, 0,   0, 0, 1, 1, 1 }) },
        { "volcanic", "Volcanic", mk({ 0.25f, 0.08f, 0.05f,  0.55f, 0.22f, 0.10f,  0.7f, 0.25f, 0.08f,   1.2f, 0.4f, 0.1f,  1.5f, 0.4f, 0.1f,
                                         1.6f, 0.8f, 0.4f,  1.2f, 0.4f, 0.15f,   0.35f, 0.18f, 0.12f,  0.35f, 0.15f, 0.10f,
                                         1, 0.009f, 1.2f, 0.6f, 0,   3, 0.4f, 1.0f, 0.45f, 0.1f }) },
        { "alien", "Alien", mk({ 0.04f, 0.50f, 0.32f,  0.50f, 0.95f, 0.45f,  0.9f, 0.4f, 0.9f,   0.9f, 0.6f, 1.1f,  1.3f, 0.4f, 1.3f,
                                         2.8f, 2.5f, 3.2f,  2.0f, 0.8f, 1.8f,   0.30f, 0.55f, 0.40f,  0.40f, 0.30f, 0.45f,
                                         1, 0.0035f, 0.9f, 0, 0,   3, 0.25f, 0.5f, 1.0f, 0.45f }) },
        { "martian", "Martian (dusty)", mk({ 0.45f, 0.30f, 0.20f,  0.85f, 0.62f, 0.42f,  0.45f, 0.55f, 0.85f,   0.9f, 0.75f, 0.6f,  0.5f, 0.75f, 1.4f,
                                         2.4f, 2.2f, 2.0f,  1.6f, 1.4f, 1.5f,   0.48f, 0.36f, 0.27f,  0.40f, 0.36f, 0.40f,
                                         1, 0.0016f, 0.15f, 0.3f, 0,   2, 0.3f, 0.85f, 0.55f, 0.35f }) },
        // ashen (Dark Souls): a pale grey overcast sky that turns amber low (Firelink's dusk), a dimmer, paler sun, dark cool light from
        // the sky, haze, heavy clouds, ash drifting in the air
        // dark (Lorey's dark zones): no sun, a flat violet-black ceiling, grey-violet light, no clouds, black flakes drifting up
        { "dark", "Dark zone (swallowed)", mk({ 0.06f, 0.035f, 0.09f,  0.12f, 0.08f, 0.16f,  0.12f, 0.08f, 0.16f,   0.30f, 0.27f, 0.34f,  0.30f, 0.27f, 0.34f,
                                         0.35f, 0.32f, 0.40f,  0.30f, 0.26f, 0.36f,   0.17f, 0.15f, 0.21f,  0.15f, 0.13f, 0.19f,
                                         1, 0.0f, 0.0f, 0, 0,   8, 0.5f, 0.035f, 0.02f, 0.05f }) },
        { "ashen", "Ashen (dark fantasy)", mk({ 0.30f, 0.33f, 0.36f,  0.62f, 0.60f, 0.55f,  0.85f, 0.55f, 0.28f,   0.7f, 0.65f, 0.5f,  1.3f, 0.65f, 0.25f,
                                         2.3f, 2.1f, 1.75f,  1.9f, 1.0f, 0.45f,   0.26f, 0.29f, 0.33f,  0.28f, 0.24f, 0.24f,
                                         1, 0.0022f, 1.25f, 0, 0,   2, 0.18f, 0.55f, 0.53f, 0.50f }) },
    };
    return t;
}
int findEnv(const std::string& key) { for (size_t i = 0; i < envTypes().size(); i++) if (envTypes()[i].key == key) return (int)i; return -1; }

EnvLook lerp(const EnvLook& a, const EnvLook& b, float t) {
    EnvLook o; const float* pa = &a.dayTop[0]; const float* pb = &b.dayTop[0]; float* po = &o.dayTop[0];
    for (size_t i = 0; i < sizeof(EnvLook) / sizeof(float); i++) po[i] = pa[i] + (pb[i] - pa[i]) * t;
    o.particleKind = t < 0.5f ? a.particleKind : b.particleKind;   // the kind switches; the amount fades
    if (a.particleKind != b.particleKind) o.particleAmount = t < 0.5f ? a.particleAmount * (1 - 2 * t) : b.particleAmount * (2 * t - 1);
    return o;
}

std::vector<MapPt> EnvZone::outline() const {
    if (drawn()) return pts; const double x0 = lo.x, z0 = lo.z, x1 = hi.x + 1.0, z1 = hi.z + 1.0; return { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } };
}
void EnvZone::fit() {
    if (!drawn()) return; double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (const MapPt& p : pts) { x0 = std::min(x0, p.x); z0 = std::min(z0, p.z); x1 = std::max(x1, p.x); z1 = std::max(z1, p.z); }
    lo.x = (int)std::floor(x0); lo.z = (int)std::floor(z0); hi.x = std::max(lo.x, (int)std::ceil(x1) - 1); hi.z = std::max(lo.z, (int)std::ceil(z1) - 1);
}
void EnvZone::lift(V3 at, double secs) {   // slowly at first, then faster: 4 seconds for a small one, 14 for a very large one
    from = at; double r = 0; for (int i = 0; i < 8; i++) { V3 d{ (i & 1 ? hi.x + 1.0 : lo.x) - at.x, (i & 2 ? hi.y + 1.0 : lo.y) - at.y, (i & 4 ? hi.z + 1.0 : lo.z) - at.z }; r = std::max(r, std::sqrt(dot(d, d))); }
    reach = (float)r + 8; const double T = std::clamp(reach / 12.0, 4.0, 14.0), u = std::clamp(secs / T, 0.0, 1.0); front = u >= 1 ? reach : (float)(reach * std::pow(u, 1.5));
}
static double cross2(const MapPt& a, const MapPt& b, const MapPt& c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); }
bool outlineCrosses(const std::vector<MapPt>& v) {
    const size_t n = v.size();
    for (size_t i = 0; i < n; i++) for (size_t j = i + 2; j < n; j++) {
        if (i == 0 && j == n - 1) continue; const MapPt& a = v[i], & b = v[i + 1], & c = v[j], & d = v[(j + 1) % n];
        if (cross2(a, b, c) * cross2(a, b, d) < 0 && cross2(c, d, a) * cross2(c, d, b) < 0) return true;
    }
    return false;
}
void outlineTidy(std::vector<MapPt>& v) {
    for (size_t i = 0; i < v.size() && v.size() > 1;) { const MapPt& q = v[(i + 1) % v.size()]; if (std::hypot(v[i].x - q.x, v[i].z - q.z) < 0.25) v.erase(v.begin() + i); else i++; }
    while (v.size() > (size_t)kZoneCorners) { size_t best = 0; double least = 1e300; const size_t n = v.size(); for (size_t i = 0; i < n; i++) { double a = std::fabs(cross2(v[(i + n - 1) % n], v[i], v[(i + 1) % n])); if (a < least) { least = a; best = i; } } v.erase(v.begin() + best); }
}
bool EnvZone::contains(V3 p) const {
    if (!(p.x >= lo.x && p.x < hi.x + 1 && p.y >= lo.y && p.y < hi.y + 1 && p.z >= lo.z && p.z < hi.z + 1)) return false;
    if (front >= 0) { V3 d = p - from; if (gone() || dot(d, d) < (double)front * front) return false; }
    return !drawn() || outlineContains(pts, p.x, p.z);
}
float EnvZone::depthAt(V3 p) const {   // how far in from its nearest side (not the ground or the top: a valley floor is no edge)
    if (!contains(p)) return -1;
    double m = std::min({ p.x - lo.x, hi.x + 1 - p.x, p.z - lo.z, hi.z + 1 - p.z });
    if (drawn()) { m = 1e300; for (size_t i = 0; i < pts.size(); i++) { const MapPt& a = pts[i], & b = pts[(i + 1) % pts.size()]; const double ex = b.x - a.x, ez = b.z - a.z, L = ex * ex + ez * ez, t = L > 0 ? std::clamp(((p.x - a.x) * ex + (p.z - a.z) * ez) / L, 0.0, 1.0) : 0; m = std::min(m, std::hypot(p.x - a.x - ex * t, p.z - a.z - ez * t)); } }
    return (float)std::clamp(m / std::max(1.0, (double)deep), 0.0, 1.0);
}

void EnvState::update(double dt, V3 pos, const std::string& worldEnv, const std::vector<EnvZone>& zones, bool instant) {
    // the smallest zone you are in wins (a station inside a bigger area)
    const EnvZone* zone = nullptr; double best = 1e300;
    for (const EnvZone& z : zones) {
        if (!z.contains(pos) || findEnv(z.env) < 0) continue;
        double vol = (double)(z.hi.x - z.lo.x + 1) * (z.hi.y - z.lo.y + 1) * (z.hi.z - z.lo.z + 1);
        if (vol < best) { best = vol; zone = &z; }
    }
    inZone = zone != nullptr; zoneName = zone ? zone->name : "";
    int e = findEnv(zone ? zone->env : worldEnv); if (e < 0) e = 0;
    active = e;
    float k = instant ? 1.f : 1 - (float)std::exp(-dt / 1.6);   // about 5 seconds to fully change
    const EnvLook was = now, &to = envTypes()[e].look; now = lerp(now, to, k);
    if (!instant && was.particleKind != to.particleKind) {   // what floats in the air: the old kind thins out, then the new one comes (blended bit by bit, lerp's switch at the half was never reached: the new kind never came)
        now.particleKind = was.particleKind; now.particleAmount = was.particleAmount * (1 - std::min(1.f, 3 * k));
        if (now.particleAmount < 0.01f) { now.particleKind = to.particleKind; now.particleAmount = 0; }
    }
}

} // namespace mc
