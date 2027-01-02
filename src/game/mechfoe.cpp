// mechfoe.cpp : a mech as a target and as an opponent (mechfoe.h)
#include "mechfoe.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double DEG = 180 / 3.14159265358979;

void MechBody::make(const Mech& a, const MechDef& d, const MechRig& rig, const MechBook& book, const MeshModel* const gun[2]) {
    boxes.clear(); round = 0; mid = a.feet; if (!rig.m || a.pose.size() != rig.m->parts.size() * 9) return;
    std::vector<char> off(rig.m->parts.size(), 0); for (int s = 0; s < 2 && s < (int)rig.aim.size(); s++) if (a.armOff(d, s) && rig.aim[s] >= 0) for (size_t p = 0; p < off.size(); p++) for (int q = (int)p, k = 0; q >= 0 && k < 64; q = rig.m->parts[q].parentPart, k++) if (q == rig.aim[s]) off[p] = 1;   // (an arm that is gone)
    for (const PartBox& b : rig.m->partBoxes(a.pose, nullptr, &a.reach)) { if (off[b.part]) continue; Box o; o.c = a.toWorld(d, b.c); o.x = a.toWorld(d, b.c + b.x) - o.c; o.y = a.toWorld(d, b.c + b.y) - o.c; o.z = a.toWorld(d, b.c + b.z) - o.c; o.zone = d.zoneOf(rig.m->parts[b.part].name); if (o.zone < 0) o.zone = d.coreZone(); boxes.push_back(o); }
    for (int s = 0; s < 2 && s < (int)rig.socket.size(); s++) {   // and his guns: they belong to their arms
        const MechGun* g = book.gun(d.sockets[s].gun); if (!g || !gun[s] || rig.socket[s] < 0 || a.armOff(d, s)) continue; const MeshModel& m = *gun[s]; const V3 c = (m.lo + m.hi) * 0.5, h = (m.hi - m.lo) * 0.5; std::vector<V3> p;
        for (V3 e : { V3{ 0, 0, 0 }, V3{ h.x, 0, 0 }, V3{ 0, h.y, 0 }, V3{ 0, 0, h.z } }) p.push_back(a.gunRest(d, rig, s, *g, c + e)); p = rig.m->partCarry(a.pose, rig.socket[s], p, nullptr, &a.reach);
        Box o; o.c = a.toWorld(d, p[0]); o.x = a.toWorld(d, p[1]) - o.c; o.y = a.toWorld(d, p[2]) - o.c; o.z = a.toWorld(d, p[3]) - o.c; o.zone = d.armZone(s); if (o.zone < 0) o.zone = d.coreZone(); boxes.push_back(o); }
    if (boxes.empty()) return; mid = { 0, 0, 0 }; for (const Box& b : boxes) mid = mid + b.c * (1.0 / boxes.size()); for (const Box& b : boxes) round = std::max(round, length(b.c - mid) + length(b.x) + length(b.y) + length(b.z));
}
bool MechBody::ray(V3 from, V3 dir, double far1, double& t, int& zone, V3* n) const {
    const V3 to = mid - from; const double along = std::clamp(dot(to, dir), 0.0, far1); if (boxes.empty() || length(from + dir * along - mid) > round) return false; double best = far1; bool any = false;
    for (const Box& b : boxes) {
        double in = 0, out = best; V3 face{ 0, 0, 0 }; bool ok = true; const V3 rel = b.c - from;
        for (const V3* ax : { &b.x, &b.y, &b.z }) { const double L = std::max(1e-4, length(*ax)); const V3 u = length(*ax) > 1e-9 ? *ax * (1 / length(*ax)) : V3{ 0, 1, 0 }; const double e = dot(u, rel), f = dot(u, dir); if (std::fabs(f) < 1e-9) { if (std::fabs(e) > L) { ok = false; break; } continue; }
            double t0 = (e - L) / f, t1 = (e + L) / f; V3 m = u * -1.0; if (t0 > t1) { std::swap(t0, t1); m = u; } if (t0 > in) { in = t0; face = m; } out = std::min(out, t1); if (in > out) { ok = false; break; } }
        if (ok && in < best + 1e-9 && (!any || in < best)) { best = in; zone = b.zone; any = true; if (n) *n = length(face) > 0.5 ? face : dir * -1.0; }
    }
    if (any) t = best; return any;
}
std::vector<double> MechBody::near1(V3 p, size_t zones) const {
    std::vector<double> o(zones, 1e9); for (const Box& b : boxes) { if (b.zone < 0 || b.zone >= (int)zones) continue; V3 off = p - b.c; double q = 0; for (const V3* ax : { &b.x, &b.y, &b.z }) { const double L = length(*ax); if (L < 1e-9) continue; const double over = std::max(0.0, std::fabs(dot(off, *ax) / L) - L); q += over * over; } o[b.zone] = std::min(o[b.zone], std::sqrt(q)); }
    return o;
}
bool mechApart(V3& f, double r, double tall, V3 o, double r2, double tall2) {
    if (f.y > o.y + tall2 || o.y > f.y + tall) return false; double x = f.x - o.x, z = f.z - o.z, l = std::sqrt(x * x + z * z); const double want = r + r2; if (l >= want) return false; if (l < 1e-6) { x = 1; z = 0; l = 1; f.x = o.x + want; return true; } f.x = o.x + x / l * want; f.z = o.z + z / l * want; return true;
}

// ---------------------------------------------------------------- what flies off him
double MechPiece::low() const { return std::fabs(ax.y) * half.x + std::fabs(ay.y) * half.y + std::fabs(az.y) * half.z; }
static V3 turned(V3 v, V3 k, double a) { const double c = std::cos(a), s = std::sin(a); return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c)); }
void MechPiece::step(double dt, const std::function<bool(V3, V3, double, V3&, V3&)>& hit) {
    t += (float)dt; if (lies) return; vel.y -= 24 * dt; const double w = length(spin); auto turn = [&](V3 k, double a) { ax = turned(ax, k, a); ay = turned(ay, k, a); az = turned(az, k, a); }; if (w > 1e-6) turn(spin * (1 / w), w * dt);
    V3 on, n; const V3 flat{ vel.x, 0, vel.z }; const double v = length(flat), r = std::min({ half.x, half.y, half.z }); if (v > 0.1 && hit(pos, flat * (1 / v), v * dt + r, on, n)) { const double k = dot(vel, n); if (k < 0) vel = vel - n * (k * 1.4); }   // (a wall)
    pos = pos + vel * dt; const double h = low(); if (hit(pos + V3{ 0, h * 0.5, 0 }, { 0, -1, 0 }, h * 1.5 + 0.05, on, n) && vel.y <= 0.5) {
        const double deep = on.y - (pos.y - h); if (deep > 0) pos.y += deep; if (vel.y < -2.5) { hits++; vel.y *= -0.32; vel.x *= 0.62; vel.z *= 0.62; spin = spin * 0.55; } else { vel.y = std::max(0.0, vel.y); const double f = std::exp(-dt * 5); vel.x *= f; vel.z *= f; spin = spin * std::exp(-dt * 8);
            const V3* up; const double q[3] = { std::fabs(ax.y) - half.x * 0.02, std::fabs(ay.y) - half.y * 0.02, std::fabs(az.y) - half.z * 0.02 }; up = q[0] > q[1] && q[0] > q[2] ? &ax : q[2] > q[1] ? &az : &ay;   // (down onto the side it is nearest to)
            const V3 u = up->y < 0 ? *up * -1.0 : *up; const double a = std::acos(std::clamp(u.y, -1.0, 1.0)); if (a > 0.01) { const V3 k = normalize(cross(u, { 0, 1, 0 })); turn(k, std::min(a, a * std::min(1.0, dt * 9) + dt * 0.3)); } else if (std::hypot(vel.x, vel.z) < 0.15) lies = true; } }
    if (t > 12) lies = true;
}

// ---------------------------------------------------------------- what steers him
void MechBrain::engage(V3 from) { last = from; unseen = 0; if (engaged) return; engaged = true; resting = false; react = 0.9f; seen = 0; walkT = 2.5f; walking = false; burst = 0; }
MechOrders MechBrain::think(const Mech& a, const MechDef& d, const MechBook& book, double k, const MechSenses& s, double dt) {
    MechOrders o; const float f = (float)dt; t += f; if (!engaged || a.wreck || a.move == Mech::Off || a.move == Mech::Boot) return o; auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
    if (s.sees && s.targetUp) { seen += f; unseen = 0; last = s.target; } else { seen = std::max(0.f, seen - f * 2); unseen += f; if (unseen > (s.targetUp ? 30.f : 3.f)) { engaged = false; return o; } } react = std::max(0.f, react - f);
    // his reach: the shortest of his guns
    double range = 1e9, speed = 0; for (size_t i = 0; i < d.sockets.size() && i < 2; i++) if (const MechGun* g = book.gun(d.sockets[i].gun)) { if (a.gone(d.armZone(i)) || a.left(d, book, (int)i) == 0) continue; range = std::min(range, (double)g->range); if (g->speed > 0) speed = g->speed; } armed = range < 1e8; if (!armed) range = 200; backT = std::max(0.f, backT - f);
    const V3 chest = a.feet + V3{ 0, 6 * k, 0 }, to = last - chest; const double dist = std::sqrt(to.x * to.x + to.z * to.z);
    // aiming: ahead of him when the shells take their time, and always a little beside
    V3 at = last; if (speed > 0 && s.sees) at = at + s.targetVel * (length(to) / speed * 0.85); const double off = length(to) * std::tan(wobble() / DEG); const V3 side = dist > 1e-3 ? V3{ to.z / dist, 0, -to.x / dist } : V3{ 1, 0, 0 };
    o.aim = at + side * (off * (std::sin(t * 1.3 + 0.7) * 0.7 + std::sin(t * 2.9) * 0.3)) + V3{ 0, off * 0.6 * std::sin(t * 1.7 + 2), 0 }; o.hasAim = true;
    // firing: in bursts, and not when he is about to cook himself
    const float hot = d.heatMax > 0 ? a.heat / d.heatMax : 0; if (hot > 0.86f) resting = true; else if (hot < 0.45f) resting = false; burst += f; if (burst > 4.2f) burst = 0; if (s.sees && s.targetUp && react <= 0 && a.aimOk && !resting && burst < 2.9f && length(to) < range * 0.97) o.fire[0] = o.fire[1] = true;
    // walking: near enough, not too near, and now and then to the side; round whatever he walks against
    if (!armed && s.targetUp) {   // nothing left to shoot with: he comes and rams
        const double err = std::remainder(std::atan2(to.x, to.z) - a.heading, 2 * 3.14159265358979) * DEG; if (backT > 0) { o.go = -1; return o; } if (a.press > 0.6f && aside <= 0 && dist > 9 * k) { aside = 1.8f; way = -way; } aside = std::max(0.f, aside - f); const double e2 = aside > 0 ? std::remainder(err + way * 75, 360.0) : err;
        o.turn = std::fabs(e2) > 4 ? (float)std::clamp(e2 / 25, -1.0, 1.0) : 0; if (o.turn != 0 && std::fabs(o.turn) < 0.4f) o.turn = e2 > 0 ? 0.4f : -0.4f; if (std::fabs(e2) < 55) { o.go = 1; o.run = std::fabs(e2) < 25; } return o; }
    const double nearer = std::min(range * 0.55, 130.0), back = 26 * k; walkT -= f; if (walkT <= 0) { walking = !walking; walkT = (float)(walking ? 2.5 + rnd() * 2.5 : 2 + rnd() * 3); if (walking) way = rnd() < 0.5 ? -1 : 1; } if (a.press > 0.6f && aside <= 0) { aside = 2.4f; way = -way; } aside = std::max(0.f, aside - f);
    double goal = std::atan2(to.x, to.z); bool go = false; if (aside > 0) { goal += way * 1.6; go = true; } else if (!s.sees || dist > nearer) go = dist > 12 * k; else if (dist < back) { o.go = -1; } else if (walking) { goal += way * 1.25; go = true; }
    const double err = std::remainder(goal - a.heading, 2 * 3.14159265358979) * DEG; if (std::fabs(err) > 9) o.turn = (float)std::clamp(err / 30, -1.0, 1.0); if (std::fabs(err) > 9 && std::fabs(o.turn) < 0.4f) o.turn = err > 0 ? 0.4f : -0.4f; if (go && std::fabs(err) < 50) o.go = 1;
    return o;
}

} // namespace mc
