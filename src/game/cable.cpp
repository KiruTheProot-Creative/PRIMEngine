#include "cable.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace mc {

static double len3(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

Cable* CableSet::byId(uint32_t id) { for (Cable& c : cables) if (c.id == id) return &c; return nullptr; }

bool saveCables(const std::string& path, const CableSet& s) {
    std::ofstream f(path); if (!f) return false;
    f << "# cables: id block sag thick sides wind n  x y z ...\n";
    for (const Cable& c : s.cables) {
        std::string b = c.block; for (char& ch : b) if (ch == ' ') ch = '\x1f';
        f << "cable " << c.id << " " << (b.empty() ? "-" : b) << " " << c.sag << " " << c.thick << " " << c.sides << " " << (c.wind ? 1 : 0) << " " << c.nodes.size();
        for (const V3& n : c.nodes) f << " " << n.x << " " << n.y << " " << n.z;
        if (c.loose()) {
            std::string snd = c.sparkSound; for (char& ch : snd) if (ch == ' ') ch = '\x1f';
            f << " len " << c.length << " spark " << (c.spark ? 1 : 0) << " every " << c.sparkEvery << " snd " << (snd.empty() ? "-" : snd);
        }
        f << "\n";
    }
    return (bool)f;
}
bool loadCables(const std::string& path, CableSet& s) {
    s = CableSet{}; VIn f(path); if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line); std::string k; l >> k; if (k != "cable") continue;
        Cable c; std::string b; int w = 0; size_t n = 0;
        if (!(l >> c.id >> b >> c.sag >> c.thick >> c.sides >> w >> n)) continue;
        for (char& ch : b) if (ch == '\x1f') ch = ' '; c.block = b == "-" ? "" : b; c.wind = w != 0;
        c.sag = std::clamp(c.sag, 0.f, 20.f); c.thick = std::clamp(c.thick, 0.005f, 1.f); c.sides = std::clamp(c.sides, 3, 16);
        for (size_t i = 0; i < n && i < 256; i++) { V3 p; if (l >> p.x >> p.y >> p.z) c.nodes.push_back(p); }
        std::string k2;
        while (l >> k2) {   // (loose cables: what follows its node)
            if (k2 == "len") l >> c.length; else if (k2 == "spark") { int v = 0; l >> v; c.spark = v != 0; } else if (k2 == "every") l >> c.sparkEvery;
            else if (k2 == "snd") { std::string s; l >> s; for (char& ch : s) if (ch == '\x1f') ch = ' '; c.sparkSound = s == "-" ? "" : s; }
        }
        c.length = std::clamp(c.length, 0.1f, 64.f); c.sparkEvery = std::clamp(c.sparkEvery, 0.05f, 60.f);
        if (c.nodes.empty()) continue;
        s.nextId = std::max(s.nextId, c.id + 1); s.cables.push_back(c);
    }
    return true;
}

std::vector<V3> cableRest(const Cable& c, std::vector<char>* pins, double spacing) {
    std::vector<V3> r; if (pins) pins->clear();
    if (c.loose()) {   // straight down from its node, free at the end
        int n = std::clamp((int)std::ceil(c.length / std::max(0.05, spacing)), 2, 128);
        for (int i = 0; i <= n; i++) { r.push_back(c.nodes[0] - V3{ 0, (double)c.length * i / n, 0 }); if (pins) pins->push_back(i == 0 ? 1 : 0); }
        return r;
    }
    for (size_t s = 0; s + 1 < c.nodes.size(); s++) {
        V3 a = c.nodes[s], b = c.nodes[s + 1];
        int n = std::clamp((int)std::ceil(len3(b - a) / std::max(0.05, spacing)), 2, 64);
        for (int i = (s == 0 ? 0 : 1); i <= n; i++) {
            double t = (double)i / n; V3 p = a + (b - a) * t; p.y -= 4 * c.sag * t * (1 - t);   // (hanging: deepest in the middle)
            r.push_back(p); if (pins) pins->push_back(i == 0 || i == n ? 1 : 0);
        }
    }
    return r;
}

void CableSim::init(const Cable& c) {
    p = cableRest(c, &pin); prev = p; len.assign(p.size() > 0 ? p.size() - 1 : 0, 0);
    for (size_t i = 0; i + 1 < p.size(); i++) len[i] = len3(p[i + 1] - p[i]);
    asleep = true; still = 0;
}
void CableSim::step(double dt, V3 gravity, V3 wind) {
    if (asleep || p.size() < 2) return;
    double moved = 0;
    for (size_t i = 0; i < p.size(); i++) {
        if (pin[i]) { prev[i] = p[i]; continue; }
        V3 v = (p[i] - prev[i]) * 0.985; prev[i] = p[i];   // (a little air: it calms down)
        p[i] = p[i] + v + (gravity + wind) * (dt * dt);
    }
    for (int it = 0; it < 14; it++)
        for (size_t i = 0; i + 1 < p.size(); i++) {
            V3 d = p[i + 1] - p[i]; double L = len3(d); if (L < 1e-9) continue;
            double diff = (L - len[i]) / L; double wa = pin[i] ? 0 : 1, wb = pin[i + 1] ? 0 : 1, s = wa + wb; if (s <= 0) continue;
            p[i] = p[i] + d * (diff * wa / s); p[i + 1] = p[i + 1] - d * (diff * wb / s);
        }
    for (size_t i = 0; i < p.size(); i++) moved = std::max(moved, len3(p[i] - prev[i]));
    if (moved < 0.0006 && len3(wind) < 1e-6) still += (float)dt; else still = 0;
    if (still > 0.8f) { asleep = true; prev = p; }
}
bool CableSim::pushCapsule(V3 feet, double height, double radius, V3 vel) {
    bool any = false;
    for (size_t i = 0; i < p.size(); i++) {
        if (pin[i] || p[i].y < feet.y - 0.05 || p[i].y > feet.y + height) continue;
        V3 d{ p[i].x - feet.x, 0, p[i].z - feet.z }; double L = len3(d); if (L >= radius) continue;
        V3 out = L > 1e-6 ? d * (1 / L) : V3{ 1, 0, 0 };
        p[i] = p[i] + out * (radius - L); p[i] = p[i] + V3{ vel.x, 0, vel.z } * 0.012;   // (out of her, and a little along with her)
        any = true;
    }
    if (any) { asleep = false; still = 0; }
    return any;
}
bool CableSim::impulse(V3 a, V3 b, double radius, V3 dv) {
    bool any = false; V3 ab = b - a; double L2 = ab.x * ab.x + ab.y * ab.y + ab.z * ab.z;
    for (size_t i = 0; i < p.size(); i++) {
        if (pin[i]) continue;
        double t = L2 > 1e-12 ? std::clamp(((p[i].x - a.x) * ab.x + (p[i].y - a.y) * ab.y + (p[i].z - a.z) * ab.z) / L2, 0.0, 1.0) : 0.0;
        double d = len3(p[i] - (a + ab * t)); if (d > radius) continue;
        double k = 1 - d / std::max(1e-6, radius); prev[i] = prev[i] - dv * (k * 0.016); any = true;   // (as a speed: Verlet keeps it as the step's change)
    }
    if (any) { asleep = false; still = 0; }
    return any;
}
bool CableSim::blast(V3 at, double reach, double strength) {
    bool any = false;
    for (size_t i = 0; i < p.size(); i++) {
        if (pin[i]) continue; V3 d = p[i] - at; double L = len3(d); if (L > reach) continue;
        V3 dir = d + V3{ 0, 0.5, 0 }; double dl = len3(dir); dir = dl > 1e-6 ? dir * (1 / dl) : V3{ 0, 1, 0 };
        double k = std::clamp(1 - L / std::max(0.1, reach), 0.2, 1.0); prev[i] = prev[i] - dir * (strength * k * 0.016); any = true;
    }
    if (any) { asleep = false; still = 0; }
    return any;
}
Box3 CableSim::bounds() const {
    Box3 b{ { 1e30, 1e30, 1e30 }, { -1e30, -1e30, -1e30 } };
    for (const V3& q : p) { b.lo = { std::min(b.lo.x, q.x), std::min(b.lo.y, q.y), std::min(b.lo.z, q.z) }; b.hi = { std::max(b.hi.x, q.x), std::max(b.hi.y, q.y), std::max(b.hi.z, q.z) }; }
    return b;
}

} // namespace mc
