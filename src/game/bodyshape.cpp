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

} // namespace mc
