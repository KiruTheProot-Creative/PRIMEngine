#include "hiplantern.h"
#include "cape.h"
#include "physics.h"
#include <algorithm>
#include <cmath>

namespace mc {

void LanternSwing::step(double dt, V3 hip, double len, double px, V3 side, const std::vector<BodyBox>& legs, double wide, double low) {
    const V3 down{ 0, -len, 0 }; const double far_ = length(hip - was); if (!hung || far_ > 1.5 || !(length(v) < 1e3)) { p = hip + down; v = { 0, 0, 0 }; was = hip; hung = true; return; }
    if (dt < 1e-6) return; const int n = std::clamp((int)std::ceil(dt * 240), 1, 24); const double h = std::min(dt, 0.1) / n; const V3 hv = (hip - was) * (1 / std::min(dt, 0.1)), from = was;
    for (int k = 1; k <= n; k++) {
        const V3 top = from + (hip - from) * ((double)k / n), old = p; V3 a = V3{ 0, -175 * px, 0 } - (v - hv) * 4.0; v = v + a * h; p = p + v * h;
        auto hold = [&] { V3 d = p - top; double l = length(d); d = l > 1e-9 ? d * (1 / l) : V3{ 0, -1, 0 }; if (d.y > -0.34) { V3 f{ d.x, 0, d.z }; const double fl = length(f); d = fl > 1e-9 ? f * (0.94 / fl) + V3{ 0, -0.34, 0 } : V3{ 0, -1, 0 }; } p = top + d * len; };   // (never higher than 70 degrees)
        hold(); if (!legs.empty()) { const V3 q = capeOut(p, legs, wide, side); if (length(q - p) > 1e-9) { p = q; hold(); } }
        if (p.y < low) {   // it lies on the floor: out to the side it came from, as far as the handle lets it
            const double dy = std::clamp(low - top.y, -len, len); V3 f{ p.x - top.x, 0, p.z - top.z }; double fl = length(f); if (fl < 1e-9) { f = V3{ side.x, 0, side.z }; fl = length(f); } const double r = std::sqrt(std::max(0.0, len * len - dy * dy)); p = top + V3{ 0, dy, 0 } + (fl > 1e-9 ? f * (r / fl) : V3{ r, 0, 0 });
        }
        v = (p - old) * (1 / h);
    }
    was = hip;
}
V3 LanternSwing::up(V3 hip) const { const V3 d = hip - p; const double l = length(d); return l > 1e-9 ? d * (1 / l) : V3{ 0, 1, 0 }; }

V3 lanternPivot(const MeshModel& m) {
    const double u = std::max(1e-9, (double)m.unitScale); const V3 top{ m.lo.x + m.sx / u * 0.5, m.lo.y + m.sy / u, m.lo.z + m.sz / u * 0.5 };
    for (const MeshPart& p : m.parts) { const V3 q{ p.pivot[0], p.pivot[1], p.pivot[2] }; if (q.y > m.lo.y + m.sy / u * 0.6 && q.y <= top.y + 2 && std::fabs(q.x - top.x) * 2 < m.sx / u && std::fabs(q.z - top.z) * 2 < m.sz / u) return q; }
    return top - V3{ 0, 1.0 / (16 * u), 0 };
}
bool placeLantern(const MeshModel& m, V3 hip, V3 up, double yawDeg, double scale, WorldObject& out) {
    if (m.unitScale <= 0 || scale <= 0) return false; V3 ax, ay, az; turnAxes(yawDeg, 0, 0, ax, ay, az);
    const V3 y{ 0, 1, 0 }; const V3 c = cross(y, up); const double s = length(c), co = dot(y, up); auto turn = [&](V3 q) { if (s < 1e-9) return q; const V3 k = c * (1 / s); return q * co + cross(k, q) * s + k * (dot(k, q) * (1 - co)); }; ax = turn(ax); ay = turn(ay); az = turn(az);
    out = WorldObject{}; out.model = m.name; out.kind = ObjKind::Prop; out.scale = scale; axesToTurn(ax, ay, az, out.yaw, out.pitch, out.roll);
    const V3 q = lanternPivot(m); const V3 b{ (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }; out.pos = out.pos + (hip - objectPoint(out, m.frame(), b)); return true;
}

}
