// loadzone.cpp : see loadzone.h
#include "loadzone.h"
#include <algorithm>
#include <cmath>

namespace mc {

V3 zoneFront(const WorldObject& o) { double a = o.yaw * 3.14159265358979 / 180; return { std::sin(a), 0, std::cos(a) }; }
V3 zoneLocal(const WorldObject& o, V3 p) { V3 f = zoneFront(o), d = p - o.pos; return { d.x * f.z - d.z * f.x, d.y, d.x * f.x + d.z * f.z }; }
bool zoneEntered(const WorldObject& o, V3 feet) {
    V3 l = zoneLocal(o, feet); const double in = std::min(0.35, o.size.z * 0.25);
    return std::fabs(l.x) < o.size.x * 0.5 && l.y > -1 && l.y < o.size.y && std::fabs(l.z) < o.size.z * 0.5 - in;
}
V3 zoneWayIn(const WorldObject& o, V3 feet) { return zoneFront(o) * (zoneLocal(o, feet).z >= 0 ? -1.0 : 1.0); }
bool zoneDeep(const WorldObject& o, V3 feet, V3 way) { V3 l = zoneLocal(o, feet), f = zoneFront(o); return l.z * (way.x * f.x + way.z * f.z) > o.size.z * 0.5 - 0.6; }
V3 zoneDoorstep(const WorldObject& o) { return o.pos + zoneFront(o) * (o.size.z * 0.5 + 0.25); }
V3 zoneOut(const WorldObject& o) { return o.pos + zoneFront(o) * (o.size.z * 0.5 + std::max(2.4, (double)o.spill + 0.6)); }
double zoneSight(const WorldObject& o, V3 from, V3 dir, double len) {
    V3 a = zoneLocal(o, from), b = zoneLocal(o, from + dir); const double p[3] = { a.x, a.y, a.z }, d[3] = { b.x - a.x, b.y - a.y, b.z - a.z };
    const double lo[3] = { -o.size.x * 0.5, 0, -o.size.z * 0.5 }, hi[3] = { o.size.x * 0.5, o.size.y, o.size.z * 0.5 };
    double t0 = -1e9, t1 = 1e9;
    for (int k = 0; k < 3; k++) {
        if (std::fabs(d[k]) < 1e-9) { if (p[k] < lo[k] || p[k] > hi[k]) return len; continue; }
        double u = (lo[k] - p[k]) / d[k], v = (hi[k] - p[k]) / d[k]; if (u > v) std::swap(u, v); t0 = std::max(t0, u); t1 = std::min(t1, v);
    }
    return t0 > t1 || t0 < 0 ? len : std::min(len, t0);
}
int zoneArrive(const std::vector<WorldObject>& objs, const std::string& target, const std::string& fromWorld, const std::string& fromName, uint32_t self) {
    if (!target.empty()) {   // (a loading zone of that name before anything else called the same)
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < (int)objs.size(); i++) if (objs[i].name == target && !(self && objs[i].id == self) && (pass || objs[i].kind == ObjKind::LoadZone)) return i;
        return -1;
    }
    int open = -1;
    for (int i = 0; i < (int)objs.size(); i++) {
        const WorldObject& o = objs[i]; if (o.kind != ObjKind::LoadZone || (self && o.id == self)) continue;
        if (!(o.teleport.world == fromWorld || (self && o.teleport.world.empty()))) continue;
        if (!o.teleport.target.empty() && o.teleport.target == fromName) return i;   // (it names the very one he came through)
        if (o.teleport.target.empty() && open < 0) open = i;
    }
    return open;
}

static float ease(double x) { x = std::clamp(x, 0.0, 1.0); return (float)(x * x * (3 - 2 * x)); }
void ZoneRun::step(double dt, bool loading) {
    t += std::clamp(dt, 0.0, 0.1);   // (the frame the other map was read in was a long one)
    if (stage == In) { black = ease((t - kZoneBlackFrom) / (kZoneBlackBy - kZoneBlackFrom)); if (t >= kZoneAway) { stage = Away; t = 0; black = 1; arrived = false; } }
    else if (stage == Away) { black = 1; if (arrived && !loading) { stage = Out; t = 0; blackFrom = 1; } }
    else if (stage == Out) { black = blackFrom * (1 - ease(t / kZoneBack)); if (t >= kZoneBack && (!walk || t >= kZoneWalk)) *this = ZoneRun{}; }
}

} // namespace mc
