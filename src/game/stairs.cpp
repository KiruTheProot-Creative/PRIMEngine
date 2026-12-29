// stairs.cpp : see stairs.h
#include "stairs.h"
#include "../core/json.h"
#include "../world/shapes.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace mc {

static bool solidBlock(const World& w, BlockId b) { if (b == AIR) return false; const BlockDef& d = w.reg.get(b); return !d.liquid && !d.smooth && d.solid && d.shape == Shape::Cube; }
static const ShapeVariant& formOf(const World& w, BlockId b) { return Shapes::get().variant(resolveShape(b, w.reg.get(b)), rotOf(b)); }
static bool filled(const ShapeVariant& v, int x, int y, int z) {
    const float p[3] = { (x + 0.5f) / 8, (y + 0.5f) / 8, (z + 0.5f) / 8 };
    for (const SBox& b : v.boxes) if (p[0] > b.lo[0] && p[0] < b.hi[0] && p[1] > b.lo[1] && p[1] < b.hi[1] && p[2] > b.lo[2] && p[2] < b.hi[2]) return true;
    return false;
}
// how many steps a block has going up along (dx, dz), in the strip `lane` (0..7) across it; 0: it isn't stairs that way
static int stepsAlong(const ShapeVariant& v, int dx, int dz, int lane) {
    static const int form[3][8] = { { 4, 4, 4, 4, 8, 8, 8, 8 }, { 3, 3, 6, 6, 6, 8, 8, 8 }, { 2, 2, 4, 4, 6, 6, 8, 8 } };   // (in eighths, as the shapes' boxes have them)
    int h[8];
    for (int i = 0; i < 8; i++) {
        const int a = dx + dz > 0 ? i : 7 - i, x = dx ? a : lane, z = dx ? lane : a; int t = 8; while (t > 0 && !filled(v, x, t - 1, z)) t--;
        h[i] = t;
    }
    for (int k = 0; k < 3; k++) if (std::equal(h, h + 8, form[k])) return k + 2;
    return 0;
}

static bool flatAt(const World& w, int x, int z, double h) {   // a level floor over the whole of the block, just that high, with nothing on it
    auto at = [&](double y, bool want) {
        const int cy = (int)std::floor(y), ey = std::clamp((int)std::floor((y - cy) * 8), 0, 7); const BlockId b = w.get(x, cy, z);
        if (!solidBlock(w, b)) return !want; const ShapeVariant& v = formOf(w, b);
        for (int q = 0; q < 4; q++) if (filled(v, q & 1 ? 6 : 1, ey, q & 2 ? 6 : 1) != want) return false;
        return true;
    };
    return at(h - 0.06, true) && at(h + 0.06, false);
}

StairSpot stairsAt(const World& w, V3 f) {
    StairSpot r; static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (const auto& d : D) for (int n = 2; n <= 4; n++) {   // half a tread ahead: the line begins half a tread before the first step and ends level with the last one
        const V3 p{ f.x + d[0] * 0.5 / n, 0, f.z + d[1] * 0.5 / n }; const int x = (int)std::floor(p.x), z = (int)std::floor(p.z);
        const double a = d[0] ? p.x - x : p.z - z, along = d[0] + d[1] > 0 ? a : 1 - a; const int lane = std::clamp((int)std::floor((d[0] ? p.z - z : p.x - x) * 8), 0, 7);
        for (int y = (int)std::floor(f.y + 0.6), e = (int)std::floor(f.y - 1.1); y >= e; y--) {
            const BlockId b = w.get(x, y, z); if (!solidBlock(w, b)) continue; const double line = y + along;
            if (line < f.y - 0.64 || line > f.y + 0.3) continue;   // (his box stands on the highest tread it touches)
            if (stepsAlong(formOf(w, b), d[0], d[1], lane) != n) continue;
            r.kind = n; r.up = { (double)d[0], 0, (double)d[1] }; r.s = f.x * d[0] + f.z * d[1] - 0.5 / n; r.line = line; return r;
        }
    }
    // slab stairs: no block says so - the floor goes up by half a block, block after block, at least twice in a row
    const int x = (int)std::floor(f.x), z = (int)std::floor(f.z);
    for (int q = 0; q < 2; q++) {
        const double h = std::floor(f.y * 2 + 0.02) / 2 - 0.5 * q; if (std::fabs(f.y - h - 0.5 * q) > 0.03 || !flatAt(w, x, z, h)) continue;
        for (const auto& d : D) {
            auto on = [&](int k) { return flatAt(w, x + d[0] * k, z + d[1] * k, h + 0.5 * k); };
            const double s = (f.x - x - 0.5) * d[0] + (f.z - z - 0.5) * d[1]; const int k = s >= 0 ? 1 : -1;
            if (!on(k) || !(on(-k) || on(2 * k))) continue;
            r.kind = 5; r.up = { (double)d[0], 0, (double)d[1] }; r.s = f.x * d[0] + f.z * d[1] - 0.5; r.line = h + 0.5 * s; return r;
        }
        break;
    }
    return r;
}

int stairWay(const StairSpot& s, V3 v) {
    const double l = std::hypot(v.x, v.z); if (!s.kind || l < 0.3) return 0; const double c = (v.x * s.up.x + v.z * s.up.z) / l;
    return c > 0.866 ? 1 : c < -0.866 ? -1 : 0;
}

bool StairClips::read(const std::string& text, std::string* err) {
    Json j; if (!parseJson(text, j, err)) return false; if (j["clips"].type != Json::Object) { if (err) *err = "no \"clips\" in it"; return false; }
    for (const auto& kv : j["clips"].o) {
        const Json& c = kv.second; One o; o.stride = (float)std::max(0.05, c["stride_blocks"].num(1)); o.start = (float)c["start_blocks"].num(0); o.speed = (float)std::max(0.05, c["blocks_per_s"].num(1)); o.falls = std::max(1, (int)c["footfalls"].num(2));
        clips[kv.first] = o;
    }
    for (const auto& kv : j["sounds"].o) sounds[kv.first] = clipMarksFrom(kv.second);
    return !clips.empty();
}
std::string StairClips::name(int kind, int way, bool jog) { return std::string("stairs_") + (way > 0 ? "up_" : "down_") + (jog ? "run_" : "") + (kind == 5 ? "slab" : std::to_string(kind)); }
float stairPhase(const StairClips::One& c, double u, int skip) { const double p = (u + c.start) / (c.stride * std::max(1, skip)); return (float)(p - std::floor(p)); }
int stairSkip(int kind, bool sprint) { return !sprint || kind == 5 ? 1 : kind == 3 ? 3 : 2; }   // (sprinting: one foot a block)
double stairSpeed(const StairClips& c, int kind, int way, double speed, bool sprint) {
    if (!kind || !way) return speed; const double slower = kind == 5 ? (way > 0 ? 0.9 : 0.95) : way > 0 ? 0.8 : 0.9;   // (Lorey: up 0.8, down 0.9; slab stairs are half as steep)
    const StairClips::One* jog = c.find(StairClips::name(kind, way, true)); if (!jog) return speed * slower;
    // his feet stand on the steps, so his legs go as fast as he does: no faster than the jog's clip was made for (at the full 2.1 a second he pattered up 3 to 6 steps a second, sprinting up to 15)
    const double most = jog->speed * stairSkip(kind, sprint) * 0.85 * (kind == 5 && sprint ? 1.5 : 1); return std::min(speed * slower, most);
}

} // namespace mc
