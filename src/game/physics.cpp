#include "physics.h"
#include <algorithm>
#include <cmath>

namespace mc {

static V3 cr(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static double dt3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static double len3(V3 a) { return std::sqrt(dt3(a, a)); }

Quat quatNormalize(Quat q) { double l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z); if (l < 1e-12) return Quat{}; return { q.w / l, q.x / l, q.y / l, q.z / l }; }
Quat quatMul(const Quat& a, const Quat& b) {
    return { a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
             a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w };
}
V3 quatRotate(const Quat& q, V3 v) { V3 u{ q.x, q.y, q.z }; V3 t = cr(u, v) * 2.0; return v + t * q.w + cr(u, t); }
V3 quatUnrotate(const Quat& q, V3 v) { Quat c{ q.w, -q.x, -q.y, -q.z }; return quatRotate(c, v); }
Quat quatFromAxes(V3 ax, V3 ay, V3 az) {
    double m00 = ax.x, m01 = ay.x, m02 = az.x, m10 = ax.y, m11 = ay.y, m12 = az.y, m20 = ax.z, m21 = ay.z, m22 = az.z, tr = m00 + m11 + m22; Quat q;
    if (tr > 0) { double s = std::sqrt(tr + 1) * 2; q = { 0.25 * s, (m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s }; }
    else if (m00 > m11 && m00 > m22) { double s = std::sqrt(1 + m00 - m11 - m22) * 2; q = { (m21 - m12) / s, 0.25 * s, (m01 + m10) / s, (m02 + m20) / s }; }
    else if (m11 > m22) { double s = std::sqrt(1 + m11 - m00 - m22) * 2; q = { (m02 - m20) / s, (m01 + m10) / s, 0.25 * s, (m12 + m21) / s }; }
    else { double s = std::sqrt(1 + m22 - m00 - m11) * 2; q = { (m10 - m01) / s, (m02 + m20) / s, (m12 + m21) / s, 0.25 * s }; }
    return quatNormalize(q);
}
void quatAxes(const Quat& q, V3& ax, V3& ay, V3& az) { ax = quatRotate(q, { 1, 0, 0 }); ay = quatRotate(q, { 0, 1, 0 }); az = quatRotate(q, { 0, 0, 1 }); }
void axesToTurn(V3 ax, V3 ay, V3 az, double& yaw, double& pitch, double& roll) {
    (void)ay; const double D = 180 / 3.14159265358979;
    double p = std::asin(std::clamp(az.y, -1.0, 1.0)), y = std::atan2(az.x, az.z);
    if (std::fabs(az.y) > 0.99999) y = std::atan2(-ay.x * (az.y > 0 ? 1 : -1), -ay.z * (az.y > 0 ? 1 : -1));   // (straight up or down: the yaw from its up axis)
    double cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p);
    V3 u{ ax.x * cy - ax.z * sy, ax.y, ax.x * sy + ax.z * cy };        // the yaw taken off
    V3 v{ u.x, u.y * cp - u.z * sp, u.y * sp + u.z * cp };              // the pitch taken off: (cos roll, -sin roll, 0) is left
    yaw = y * D; pitch = p * D; roll = std::atan2(-v.y, v.x) * D;
}

RigidBody makeBody(const std::vector<Box3>& modelBoxes, double scale, double mass, V3& mid) {
    RigidBody b; std::vector<Box3> src = modelBoxes;
    if (src.empty()) src.push_back({ { 0, 0, 0 }, { 1, 1, 1 } });
    Box3 u = src[0]; for (const Box3& x : src) { u.lo = { std::min(u.lo.x, x.lo.x), std::min(u.lo.y, x.lo.y), std::min(u.lo.z, x.lo.z) }; u.hi = { std::max(u.hi.x, x.hi.x), std::max(u.hi.y, x.hi.y), std::max(u.hi.z, x.hi.z) }; }
    mid = (u.lo + u.hi) * 0.5;
    if (src.size() > 24) {   // (many small boxes: the 24 biggest are its shape)
        std::sort(src.begin(), src.end(), [](const Box3& a, const Box3& c) { V3 ea = a.hi - a.lo, ec = c.hi - c.lo; return ea.x * ea.y * ea.z > ec.x * ec.y * ec.z; });
        src.resize(24);
    }
    double k = std::max(1e-3, scale);
    for (const Box3& x : src) b.boxes.push_back({ (x.lo - mid) * k, (x.hi - mid) * k });
    b.half = (u.hi - u.lo) * (0.5 * k);
    // its touching points: each box's corners, edges and faces, closer together on big boxes (at most ~240)
    double step = 0.5;
    for (int tries = 0; tries < 6; tries++) {
        b.pts.clear();
        for (const Box3& x : b.boxes) {
            V3 e = x.hi - x.lo; int nx = std::max(1, (int)std::ceil(e.x / step)), ny = std::max(1, (int)std::ceil(e.y / step)), nz = std::max(1, (int)std::ceil(e.z / step));
            for (int i = 0; i <= nx; i++) for (int j = 0; j <= ny; j++) for (int l = 0; l <= nz; l++) {
                bool onX = i == 0 || i == nx, onY = j == 0 || j == ny, onZ = l == 0 || l == nz; if (!onX && !onY && !onZ) continue;   // (the surface only)
                b.pts.push_back({ x.lo.x + e.x * i / nx, x.lo.y + e.y * j / ny, x.lo.z + e.z * l / nz });
            }
        }
        if (b.pts.size() <= 240) break;
        step *= 1.5;
    }
    double m = std::max(0.01, mass); b.invMass = 1 / m;
    V3 h = b.half; double ix = m / 3 * (h.y * h.y + h.z * h.z), iy = m / 3 * (h.x * h.x + h.z * h.z), iz = m / 3 * (h.x * h.x + h.y * h.y);
    b.invI = { 1 / std::max(ix, 1e-4), 1 / std::max(iy, 1e-4), 1 / std::max(iz, 1e-4) };
    return b;
}

static V3 invIWorld(const RigidBody& b, V3 v) { V3 l = quatUnrotate(b.q, v); return quatRotate(b.q, { l.x * b.invI.x, l.y * b.invI.y, l.z * b.invI.z }); }
static V3 pointVel(const RigidBody& b, V3 r) { return b.vel + cr(b.angVel, r); }
void physImpulse(RigidBody& b, V3 at, V3 J) {
    b.asleep = false; b.still = 0;
    b.vel = b.vel + J * b.invMass; b.angVel = b.angVel + invIWorld(b, cr(at - b.pos, J));
}
static void applyAt(RigidBody& b, V3 r, V3 J) { b.vel = b.vel + J * b.invMass; b.angVel = b.angVel + invIWorld(b, cr(r, J)); }
static bool insideFace(const RigidBody& b, V3 p, V3& n, double& depth) {   // inside one of its boxes: the nearest way out (world), how deep
    V3 l = quatUnrotate(b.q, p - b.pos); bool any = false; depth = 1e30;
    for (const Box3& x : b.boxes) {
        if (l.x <= x.lo.x || l.x >= x.hi.x || l.y <= x.lo.y || l.y >= x.hi.y || l.z <= x.lo.z || l.z >= x.hi.z) continue;
        double d[6] = { l.x - x.lo.x, x.hi.x - l.x, l.y - x.lo.y, x.hi.y - l.y, l.z - x.lo.z, x.hi.z - l.z };
        int k = (int)(std::min_element(d, d + 6) - d); if (d[k] >= depth) continue;
        depth = d[k]; V3 nl{ 0, 0, 0 }; (k / 2 == 0 ? nl.x : k / 2 == 1 ? nl.y : nl.z) = (k & 1) ? 1 : -1; n = quatRotate(b.q, nl); any = true;
    }
    return any;
}
bool physInside(const RigidBody& b, V3 p) { V3 n; double d; return insideFace(b, p, n, d); }

struct Contact { RigidBody* a; RigidBody* b; V3 p, n, ra, rb; double depth, kn, target, jn; float mu; };
static double normalMass(const RigidBody& a, const RigidBody* b, V3 ra, V3 rb, V3 n) {
    double k = a.invMass + dt3(n, cr(invIWorld(a, cr(ra, n)), ra));
    if (b) k += b->invMass + dt3(n, cr(invIWorld(*b, cr(rb, n)), rb));
    return std::max(k, 1e-9);
}

void physStep(std::vector<RigidBody*>& bodies, const PhysWorld& w, double dt) {
    auto solid = [&](V3 p) { return w.solid && w.solid((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)); };
    // sleeping ones: still held up? (else they wake)
    for (RigidBody* b : bodies) {
        if (!b->asleep) continue; b->check -= (float)dt; if (b->check > 0) continue; b->check = 0.35f;
        bool held = false;
        for (const V3& lp : b->pts) {
            V3 p = b->pos + quatRotate(b->q, lp) + V3{ 0, -0.08, 0 };
            if (solid(p)) { held = true; break; }
            for (const Box3& x : w.boxes) if (p.x > x.lo.x && p.x < x.hi.x && p.y > x.lo.y && p.y < x.hi.y && p.z > x.lo.z && p.z < x.hi.z) { held = true; break; }
            if (held) break;
            for (RigidBody* o : bodies) if (o != b && physInside(*o, p)) { held = true; break; }
            if (held) break;
        }
        if (!held) { b->asleep = false; b->still = 0; }
    }
    // forces: gravity, liquids (lifting the floating ones, slowing all)
    for (RigidBody* b : bodies) {
        if (b->asleep) continue;
        int in = 0, n = 0;
        if (w.liquid) for (int i = 0; i < 9; i++) {
            V3 l = i == 8 ? V3{ 0, 0, 0 } : V3{ (i & 1) ? b->half.x : -b->half.x, (i & 2) ? b->half.y : -b->half.y, (i & 4) ? b->half.z : -b->half.z };
            n++; if (w.liquid(b->pos + quatRotate(b->q, l * 0.9)) != 0) in++;
        }
        double f = n ? (double)in / n : 0; b->wet = f > 0;
        b->vel = b->vel + w.gravity * dt;
        if (f > 0) {
            if (b->water == 1) b->vel = b->vel - w.gravity * (dt * f * 1.6);   // (floats: about two thirds under)
            double k = std::max(0.0, 1 - 2.2 * f * dt); b->vel = b->vel * k; b->angVel = b->angVel * std::max(0.0, 1 - 1.8 * f * dt);
        }
        double sp = len3(b->vel); if (sp > 45) b->vel = b->vel * (45 / sp);
        double as = len3(b->angVel); if (as > 25) b->angVel = b->angVel * (25 / as);
    }
    // contacts: with the blocks, and with each other
    std::vector<Contact> cs;
    for (RigidBody* b : bodies) {
        if (b->asleep) continue;
        for (const V3& lp : b->pts) {
            V3 r = quatRotate(b->q, lp), p = b->pos + r;
            int bx = (int)std::floor(p.x), by = (int)std::floor(p.y), bz = (int)std::floor(p.z);
            if (!w.solid || !w.solid(bx, by, bz)) {   // not in a block: in a placed object's box?
                for (const Box3& x : w.boxes) {
                    if (p.x <= x.lo.x || p.x >= x.hi.x || p.y <= x.lo.y || p.y >= x.hi.y || p.z <= x.lo.z || p.z >= x.hi.z) continue;
                    double d[6] = { p.x - x.lo.x, x.hi.x - p.x, p.y - x.lo.y, x.hi.y - p.y, p.z - x.lo.z, x.hi.z - p.z };
                    int k = (int)(std::min_element(d, d + 6) - d); V3 n{ 0, 0, 0 }; (k / 2 == 0 ? n.x : k / 2 == 1 ? n.y : n.z) = (k & 1) ? 1 : -1;
                    cs.push_back(Contact{ b, nullptr, p, n, r, { 0, 0, 0 }, d[k], 0, 0, 0, b->friction }); break;
                }
                continue;
            }
            double best = 1e30; V3 n{ 0, 1, 0 };
            auto face = [&](double d, int dx, int dy, int dz) { if (d < best && !w.solid(bx + dx, by + dy, bz + dz)) { best = d; n = V3{ (double)dx, (double)dy, (double)dz }; } };
            face(by + 1 - p.y, 0, 1, 0); face(p.y - by, 0, -1, 0); face(p.x - bx, -1, 0, 0); face(bx + 1 - p.x, 1, 0, 0); face(p.z - bz, 0, 0, -1); face(bz + 1 - p.z, 0, 0, 1);
            if (best > 1e29) { best = by + 1 - p.y; n = { 0, 1, 0 }; }   // (deep inside: up and out)
            Contact c{ b, nullptr, p, n, r, { 0, 0, 0 }, best, 0, 0, 0, b->friction };
            cs.push_back(c);
        }
    }
    for (size_t i = 0; i < bodies.size(); i++) for (size_t j = i + 1; j < bodies.size(); j++) {
        RigidBody* a = bodies[i]; RigidBody* c = bodies[j]; if (a->asleep && c->asleep) continue;
        double ra = len3(a->half), rc = len3(c->half); V3 d = a->pos - c->pos; if (dt3(d, d) > (ra + rc) * (ra + rc)) continue;
        for (int side = 0; side < 2; side++) {
            RigidBody* p0 = side == 0 ? a : c; RigidBody* p1 = side == 0 ? c : a;   // p0's points in p1
            for (const V3& lp : p0->pts) {
                V3 r = quatRotate(p0->q, lp), p = p0->pos + r; V3 n; double depth;
                if (!insideFace(*p1, p, n, depth)) continue;   // n: out of p1, toward p0
                if (p0->asleep) { p0->asleep = false; p0->still = 0; } if (p1->asleep) { p1->asleep = false; p1->still = 0; }
                cs.push_back(Contact{ p0, p1, p, n, r, p - p1->pos, depth, 0, 0, 0, std::sqrt(p0->friction * p1->friction) });
            }
        }
    }
    for (Contact& c : cs) {
        c.kn = normalMass(*c.a, c.b, c.ra, c.rb, c.n);
        V3 v = pointVel(*c.a, c.ra) - (c.b ? pointVel(*c.b, c.rb) : V3{ 0, 0, 0 }); double vn = dt3(v, c.n);
        float e = c.b ? std::max(c.a->bounce, c.b->bounce) : c.a->bounce;
        c.target = vn < -1.2 ? -e * vn : 0;
        if (-vn > c.a->impact) { c.a->impact = (float)-vn; c.a->impactAt = c.p; }
        if (c.b && -vn > c.b->impact) { c.b->impact = (float)-vn; c.b->impactAt = c.p; }
    }
    // pushes that stop them going into things (and rub along them), a few rounds
    for (int it = 0; it < 8; it++) for (Contact& c : cs) {
        RigidBody& a = *c.a;
        V3 v = pointVel(a, c.ra) - (c.b ? pointVel(*c.b, c.rb) : V3{ 0, 0, 0 }); double vn = dt3(v, c.n);
        double dj = (c.target - vn) / c.kn, nj = std::max(c.jn + dj, 0.0); dj = nj - c.jn; c.jn = nj;
        if (dj != 0) { V3 J = c.n * dj; applyAt(a, c.ra, J); if (c.b) applyAt(*c.b, c.rb, J * -1.0); }
        v = pointVel(a, c.ra) - (c.b ? pointVel(*c.b, c.rb) : V3{ 0, 0, 0 }); V3 vt = v - c.n * dt3(v, c.n); double vtl = len3(vt);
        if (vtl > 1e-6 && c.jn > 0) {
            V3 t = vt * (1 / vtl); double kt = normalMass(a, c.b, c.ra, c.rb, t);
            double jt = std::min(vtl / kt, c.mu * c.jn); V3 J = t * -jt; applyAt(a, c.ra, J); if (c.b) applyAt(*c.b, c.rb, J * -1.0);
        }
    }
    // move and turn; pushed out of what they went into (a part each step); asleep when still for a while
    struct Fix { V3 sum{ 0, 0, 0 }; int n = 0; bool ground = false; };
    std::vector<Fix> fix(bodies.size());
    auto idx = [&](RigidBody* b) { for (size_t i = 0; i < bodies.size(); i++) if (bodies[i] == b) return (int)i; return -1; };
    for (const Contact& c : cs) {
        double corr = std::max(c.depth - 0.008, 0.0) * 0.4;
        int ia = idx(c.a); if (ia < 0) continue;
        if (!c.b) { fix[ia].sum = fix[ia].sum + c.n * corr; fix[ia].n++; if (c.n.y > 0.7) fix[ia].ground = true; continue; }
        int ib = idx(c.b); double wa = c.a->invMass, wb = c.b->invMass, s = wa + wb; if (s <= 0) continue;
        fix[ia].sum = fix[ia].sum + c.n * (corr * wa / s); fix[ia].n++; if (c.n.y > 0.7) fix[ia].ground = true;
        if (ib >= 0) { fix[ib].sum = fix[ib].sum - c.n * (corr * wb / s); fix[ib].n++; }
    }
    for (size_t i = 0; i < bodies.size(); i++) {
        RigidBody* b = bodies[i]; if (b->asleep) continue;
        if (fix[i].n) b->pos = b->pos + fix[i].sum * (1.0 / fix[i].n);
        b->pos = b->pos + b->vel * dt;
        Quat wq{ 0, b->angVel.x, b->angVel.y, b->angVel.z }; Quat dq = quatMul(wq, b->q);
        b->q = quatNormalize({ b->q.w + dq.w * 0.5 * dt, b->q.x + dq.x * 0.5 * dt, b->q.y + dq.y * 0.5 * dt, b->q.z + dq.z * 0.5 * dt });
        b->vel = b->vel * (1 - 0.02 * dt); b->angVel = b->angVel * (1 - (fix[i].ground ? 1.2 : 0.15) * dt);   // (rolling on the ground slows down)
        if (dt3(b->vel, b->vel) < 0.05 && dt3(b->angVel, b->angVel) < 0.06 && fix[i].n > 0) b->still += (float)dt; else b->still = 0;
        if (b->still > 0.5f) { b->asleep = true; b->vel = { 0, 0, 0 }; b->angVel = { 0, 0, 0 }; b->check = 0.35f; }
    }
}

} // namespace mc
