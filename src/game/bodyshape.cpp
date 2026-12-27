// bodyshape.cpp : the hero's hitbox as his body really is (bodyshape.h).
#include "bodyshape.h"
#include <algorithm>
#include <cmath>

namespace mc {

std::vector<BodyBox> bodyBoxes(const MeshModel& m, const std::vector<double>& pose, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach, const WorldObject& at) {
    std::vector<BodyBox> out; const ModelFrame fr = m.frame();
    auto world = [&](V3 q) { return objectPoint(at, fr, V3{ (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }); };
    for (const PartBox& p : m.partBoxes(pose, ikOn, reach)) {
        BodyBox b; b.part = p.part; b.c = world(p.c); b.x = world(p.c + p.x) - b.c; b.y = world(p.c + p.y) - b.c; b.z = world(p.c + p.z) - b.c; out.push_back(b);
    }
    return out;
}

bool bodyBoxTouches(const BodyBox& b, const Box3& o) {   // (two boxes are apart if some direction keeps them apart: the sides of each, and across their edges)
    const V3 a[3] = { b.x, b.y, b.z }, e[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, h = (o.hi - o.lo) * 0.5, d = b.c - (o.lo + o.hi) * 0.5;
    auto apart = [&](V3 n) {
        if (dot(n, n) < 1e-12) return false;
        return std::fabs(dot(d, n)) > std::fabs(dot(a[0], n)) + std::fabs(dot(a[1], n)) + std::fabs(dot(a[2], n)) + h.x * std::fabs(n.x) + h.y * std::fabs(n.y) + h.z * std::fabs(n.z);
    };
    for (const V3& n : e) if (apart(n)) return false;
    for (int i = 0; i < 3; i++) if (apart(cross(a[i], a[(i + 1) % 3]))) return false;
    for (const V3& n : a) for (const V3& u : e) if (apart(cross(n, u))) return false;
    return true;
}
bool bladeHitsBody(const std::vector<BodyBox>& body, V3 a0, V3 a1, V3 b0, V3 b1, double grow, V3* where) {
    const int N = std::clamp((int)std::ceil(std::max(length(b0 - a0), length(b1 - a1)) / 0.06), 1, 24);
    for (int i = 0; i <= N; i++) {
        const double k = i / (double)N; const V3 p = a0 + (b0 - a0) * k, q = a1 + (b1 - a1) * k;
        for (const BodyBox& b : body) {   // (the blade in the box's own space: a line through a cube)
            double t0 = 0, t1 = 1; bool hit = true;
            for (const V3& s : { b.x, b.y, b.z }) {
                const double L = length(s); if (L < 1e-9) continue; const V3 n = s * (1 / L); const double u = dot(p - b.c, n), v = dot(q - b.c, n), h = L + grow, d = v - u;
                if (std::fabs(d) < 1e-12) { if (std::fabs(u) > h) { hit = false; break; } continue; }
                double x = (-h - u) / d, y = (h - u) / d; if (x > y) std::swap(x, y); t0 = std::max(t0, x); t1 = std::min(t1, y); if (t0 > t1) { hit = false; break; }
            }
            if (hit) { if (where) *where = p + (q - p) * ((t0 + t1) * 0.5); return true; }
        }
    }
    return false;
}
Box3 bodyBoxBounds(const BodyBox& b) {
    V3 h{ std::fabs(b.x.x) + std::fabs(b.y.x) + std::fabs(b.z.x), std::fabs(b.x.y) + std::fabs(b.y.y) + std::fabs(b.z.y), std::fabs(b.x.z) + std::fabs(b.y.z) + std::fabs(b.z.z) };
    return { b.c - h, b.c + h };
}

V3 bodyRoom(const World& w, V3 mid, const std::vector<V3>& ends, double half) {
    const V3 down{ 0, half, 0 }; V3 plus{ 0, 0, 0 }, minus{ 0, 0, 0 };
    if (!w.boxFree(mid - down, half, half * 2)) return { 0, 0, 0 };
    for (const V3& e : ends) {   // from his middle out to there: where it stops, he is that much too close
        V3 v = e - mid; bool ground = false; const V3 want = e - down; V3 got = w.moveBox(mid - down, v, half, half * 2, 1, ground, 0, 0), d = got - want;
        for (auto c : { &V3::x, &V3::y, &V3::z }) { if (d.*c > 0) plus.*c = std::max(plus.*c, d.*c); else minus.*c = std::min(minus.*c, d.*c); }
    }
    V3 r; for (auto c : { &V3::x, &V3::y, &V3::z }) r.*c = plus.*c > 0 && minus.*c < 0 ? (plus.*c + minus.*c) * 0.5 : plus.*c + minus.*c;   // (tight at both ends: in the middle)
    return r;
}

bool bodySlip(const World& w, V3 mid, const std::vector<V3>& ends, double half, V3 dir, double most, double& dy) {
    dy = 0; if (dot(bodyRoom(w, mid, ends, half), dir) > -0.02) return false;
    for (double s = 0.04; s <= most + 1e-9; s += 0.04) for (double g : { -1.0, 1.0 }) {
        const V3 up{ 0, g * s, 0 }, m = mid + up; V3 v = up; bool ground = false; if (std::fabs(w.moveBox(mid - V3{ 0, half, 0 }, v, half, half * 2, 1, ground, 0, 0).y + half - m.y) > 1e-3) continue;   // (the way there is blocked)
        std::vector<V3> e = ends; for (V3& q : e) q = q + up; const V3 r = bodyRoom(w, m, e, half); if (dot(r, dir) > -0.01 && std::fabs(r.y) < 0.02) { dy = g * std::min(most, s + 0.02); return true; }
    }
    return false;
}

} // namespace mc
