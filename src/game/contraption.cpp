// contraption.cpp : see contraption.h
#include "contraption.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double D2R = 3.14159265358979323846 / 180;
static V3 crossV(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static V3 unitAxis(int k) { return { k == 0 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0, k == 2 ? 1.0 : 0.0 }; }
static V3 spin(V3 v, V3 k, double deg) {
    double c = std::cos(deg * D2R), s = std::sin(deg * D2R); if (std::fabs(c) < 1e-12) c = 0; if (std::fabs(s) < 1e-12) s = 0;
    return v * c + crossV(k, v) * s + k * (dot(k, v) * (1 - c));
}

int turnPlaces(const TurnSettings& t) { return t.how == 3 ? std::max(1, (int)t.stops.size()) : 2; }
int turnOther(const TurnSettings& t, int place, int to) { const int n = turnPlaces(t); return to > 0 ? std::min(to, n) - 1 : ((place + (to < 0 ? -1 : 1)) % n + n) % n; }
V3 turnSlide(const WorldObject& o) { V3 a[3]; turnAxes(o.yaw, o.pitch, o.roll, a[0], a[1], a[2]); return a[0] * o.turn.slide.x + a[1] * o.turn.slide.y + a[2] * o.turn.slide.z; }
double turnTime(const TurnSettings& t) {
    if (t.how == 4) return length(t.slide) / std::max(0.05, std::fabs((double)t.slideSpeed)) + std::max(0.05f, t.ease);
    if (t.how == 3) return 90 / std::max(1.0, std::fabs((double)t.speed)) + std::max(0.05f, t.ease);
    return std::fabs(t.angle) / std::max(1.0, std::fabs((double)t.speed)) + std::max(0.05f, t.ease); }
void turnStep(const TurnSettings& t, TurnRun& r, bool active, double dt, int place) {
    const double sp = t.how == 4 ? std::max(0.05, std::fabs((double)t.slideSpeed)) : std::max(0.1, std::fabs((double)t.speed)), acc = sp / std::max(0.05, (double)t.ease); r.arrived = false;
    auto toward = [](double v, double to, double by) { return v < to ? std::min(to, v + by) : std::max(to, v - by); };
    if (t.how == 1 || t.how == 3 || t.how == 4) {
        const double goal = t.how == 3 ? (t.stops.empty() ? 0.0 : (double)t.stops[std::clamp(place, 0, (int)t.stops.size() - 1)]) : !active ? 0 : t.how == 4 ? length(t.slide) : t.angle, near_ = t.how == 4 ? 0.002 : 0.03;
        if (!r.set) { r = TurnRun{}; r.set = true; r.a = goal; return; }
        double d = goal - r.a; if (t.how == 3) { d = std::remainder(d, 360.0); if (std::fabs(d) > 1e-6 && ((t.way == 1 && d < 0) || (t.way == 2 && d > 0))) d += t.way == 1 ? 360 : -360; }   // (its places: the way round it is set to)
        const double sg = d < 0 ? -1 : 1; if (std::fabs(d) < 1e-9 && r.v == 0) { r.a = goal; r.moving = false; return; }
        r.v = toward(r.v, sg * std::min(sp, std::sqrt(2 * acc * std::fabs(d))), acc * 1.5 * dt); r.a += r.v * dt; r.moving = true;
        if ((d - r.v * dt) * sg <= near_ && r.v * sg >= 0) { r.a = goal; r.v = 0; r.moving = false; r.arrived = true; }
        return;
    }
    if (t.how == 2) {   // (v: how much of its swing it has, 0 .. 1)
        if (!r.set) { r = TurnRun{}; r.set = true; r.v = active ? 1 : 0; }
        r.v = toward(r.v, active ? 1 : 0, dt / std::max(0.05, (double)t.ease * 3));
        r.phase = std::fmod(r.phase + dt * sp / std::max(4.0, 4 * std::fabs((double)t.angle)), 1.0); r.a = t.angle * r.v * std::sin(r.phase * 2 * 3.14159265358979); r.moving = r.v > 0;
        return;
    }
    if (!r.set) { r = TurnRun{}; r.set = true; r.v = active ? t.speed : 0; }
    r.v = toward(r.v, active ? t.speed : 0, acc * dt); r.a = std::fmod(r.a + r.v * dt, 360.0); r.moving = r.v != 0;
}

V3 turnPivot(const WorldObject& o, const ModelFrame& m) { return objectPoint(o, m, o.turn.pivot); }
V3 turnAxis(const WorldObject& o) { V3 a[3]; turnAxes(o.yaw, o.pitch, o.roll, a[0], a[1], a[2]); return a[std::clamp(o.turn.axis, 0, 2)]; }
WorldObject turnedObject(const WorldObject& o, const ModelFrame& m, double deg) {
    WorldObject r = o; if (deg == 0) return r;
    if (o.turn.how == 4) { const V3 s = turnSlide(o); const double l = length(s); if (l > 1e-9) r.pos = o.pos + s * (deg / l); return r; }
    const V3 k = turnAxis(o), p = turnPivot(o, m); V3 ax, ay, az; turnAxes(o.yaw, o.pitch, o.roll, ax, ay, az);
    ax = spin(ax, k, deg); ay = spin(ay, k, deg); az = spin(az, k, deg); r.pos = p + spin(o.pos - p, k, deg);
    const double cp = std::sqrt(az.x * az.x + az.z * az.z); r.pitch = std::atan2(az.y, cp) / D2R;   // (back into yaw, pitch, roll: turnAxes the other way round)
    if (cp > 1e-6) { r.yaw = std::atan2(az.x, az.z) / D2R; r.roll = std::atan2(-ax.y, ay.y) / D2R; }
    else { r.roll = 0; r.yaw = std::atan2(-ax.z, ax.x) / D2R; }
    return r;
}
V3 turnCarry(const WorldObject& o, const ModelFrame& m, double from, double to, V3 p) { if (o.turn.how == 4) { const V3 s = turnSlide(o); const double l = length(s); return l > 1e-9 ? p + s * ((to - from) / l) : p; } V3 c = turnPivot(o, m); return c + spin(p - c, turnAxis(o), to - from); }
std::vector<Box3> turnBoxes(const WorldObject& o, const ModelFrame& m, const std::vector<Box3>& mb, double deg, V3 at, double reach) {
    std::vector<Box3> out; if (o.collide == Collide::None) return out;
    const WorldObject t = turnedObject(o, m, deg); V3 a[3]; turnAxes(t.yaw, t.pitch, t.roll, a[0], a[1], a[2]);
    bool straight = true; for (const V3& v : a) for (double c : { v.x, v.y, v.z }) if (std::fabs(c) > 0.004 && std::fabs(c) < 0.99999) straight = false;
    if (straight || o.collide == Collide::OneBox) return objectBoxes(t, m, mb);
    const double k = std::max(1e-3, o.scale);
    for (const Box3& b : mb) {
        const int n[3] = { std::max(1, (int)std::ceil((b.hi.x - b.lo.x) * k - 1e-6)), std::max(1, (int)std::ceil((b.hi.y - b.lo.y) * k - 1e-6)), std::max(1, (int)std::ceil((b.hi.z - b.lo.z) * k - 1e-6)) };
        const V3 s{ (b.hi.x - b.lo.x) / n[0], (b.hi.y - b.lo.y) / n[1], (b.hi.z - b.lo.z) / n[2] };
        for (int x = 0; x < n[0]; x++) for (int y = 0; y < n[1]; y++) for (int z = 0; z < n[2]; z++) {
            const V3 lo{ b.lo.x + s.x * x, b.lo.y + s.y * y, b.lo.z + s.z * z }; const double d = length(objectPoint(t, m, lo + s * 0.5) - at); if (d > reach) continue;
            const int c = d < 3.5 ? 2 : 1;   // (near him in halves: a slope he can walk up, no big steps)
            for (int i = 0; i < c * c * c; i++) { V3 l{ lo.x + s.x * (i % c) / c, lo.y + s.y * (i / c % c) / c, lo.z + s.z * (i / (c * c)) / c }; out.push_back(turnedBoxPublic(t, m, { l, l + s * (1.0 / c) })); }
        }
    }
    return out;
}

BlockModel modelFromBlocks(const World& w, const BlockSet& s, const std::string& name, I3* corner) {
    BlockModel m; m.name = name; I3 a{ 1 << 30, 1 << 30, 1 << 30 }, b{ -(1 << 30), -(1 << 30), -(1 << 30) }; bool any = false;
    for (const auto& c : s) if (w.get(c[0], c[1], c[2]) != AIR) { any = true; a = { std::min(a.x, c[0]), std::min(a.y, c[1]), std::min(a.z, c[2]) }; b = { std::max(b.x, c[0]), std::max(b.y, c[1]), std::max(b.z, c[2]) }; }
    if (!any) return m;
    m.resize(b.x - a.x + 1, b.y - a.y + 1, b.z - a.z + 1); for (const auto& c : s) { BlockId v = w.get(c[0], c[1], c[2]); if (v != AIR) m.put(c[0] - a.x, c[1] - a.y, c[2] - a.z, v); }
    if (corner) *corner = a;
    return m;
}
BlockSet connectedBlocks(const World& w, I3 from, size_t most) {
    BlockSet s; const BlockId v = typeOf(w.get(from.x, from.y, from.z)); if (v == AIR) return s;
    std::vector<I3> open{ from }; s.insert({ from.x, from.y, from.z });
    for (size_t i = 0; i < open.size() && s.size() < most; i++) for (const I3& d : { I3{ 1, 0, 0 }, I3{ -1, 0, 0 }, I3{ 0, 1, 0 }, I3{ 0, -1, 0 }, I3{ 0, 0, 1 }, I3{ 0, 0, -1 } }) {
        I3 q{ open[i].x + d.x, open[i].y + d.y, open[i].z + d.z }; if (s.size() < most && typeOf(w.get(q.x, q.y, q.z)) == v && s.insert({ q.x, q.y, q.z }).second) open.push_back(q); }
    return s;
}
TurnSettings turnGuess(const BlockSet& s, std::array<int, 3> pv) {
    TurnSettings t; if (s.empty()) return t;
    double lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = { -1e9, -1e9, -1e9 }, c[3];
    for (const auto& b : s) for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], (double)b[k]); hi[k] = std::max(hi[k], b[k] + 1.0); }
    int thin = 2; for (int k : { 0, 1 }) if (hi[k] - lo[k] < hi[thin] - lo[thin]) thin = k;   // (a wheel turns around its thin side)
    for (int k = 0; k < 3; k++) c[k] = (lo[k] + hi[k]) * 0.5 - (pv[k] + 0.5);
    int away = 0; for (int k : { 1, 2 }) if (std::fabs(c[k]) > std::fabs(c[away])) away = k;   // which way most of it lies from the pivot
    if (std::fabs(c[away]) < std::max(1.0, (hi[away] - lo[away]) * 0.3)) { t.how = 0; t.on = true; t.axis = thin; t.speed = 30; return t; }
    t.how = 1; t.on = false; t.speed = 30; t.angle = 90;
    if (thin == 1 || away == 1) { t.axis = away == 0 ? 2 : away == 2 ? 0 : thin == 1 ? 2 : thin; }   // a bridge, a hatch: a level hinge across it (a standing one falls over its thin side's way)
    else t.axis = 1;                                                                               // a gate: around its post
    if (away == 1 && thin != 1) t.axis = thin == 0 ? 2 : 0;
    V3 up = crossV(unitAxis(t.axis), { c[0], c[1], c[2] }); if (thin == 1 && up.y < 0) t.angle = -90;   // (a lying one lifts)
    return t;
}

} // namespace mc
