// climb.cpp : climbing ladders and walls (climb.h). The numbers are Lorey's v34 notes: model pixels, 24 frames a second.
#include "climb.h"
#include "heroanim.h"
#include "../world/shapes.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PI = 3.14159265358979, FPS = 24;
static const double RUNG = 1 / 3.0;                       // blocks between rungs (the ladder shape's three a block); a loop of the clip climbs two
static const double LADDER_OUT = 7.4, WALL_OUT = 6.6;     // his origin in front of the rungs' middle / of the wall (px)
static const double LADDER_TOP = 30.2, WALL_TOP = 30.8;   // the edge above his origin as he takes hold of it (px)
static const double RUNG_AT = 7.6;                        // a rung is this far above his origin where the clips' loops begin (px)
static const double LADDER_PX = 15.8, WALL_PX = 13, SIDE_PX = 11, SLIDE_BLOCKS = 5.5, LEAP_PX = 18;
static const double TURN = 0.35;                          // seconds to turn his back to the edge, before he climbs down over it
static const double MAX_LEAN = 0.42;                      // (a side leaning back further than this is ground, not a wall)

static double smooth01(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }
static V3 mixV(V3 a, V3 b, double k) { return a + (b - a) * k; }
static double frac(double x) { return x - std::floor(x); }
static V3 flat(V3 v) { double l = std::sqrt(v.x * v.x + v.z * v.z); return l > 1e-9 ? V3{ v.x / l, 0, v.z / l } : V3{ 0, 0, 0 }; }

// the ladder in that block, if one stands there: out of it toward `from`, and the middle of its rungs
static bool ladderAt(const World& w, V3 p, V3 from, V3& normal, V3& mid) {
    int x = (int)std::floor(p.x), y = (int)std::floor(p.y), z = (int)std::floor(p.z);
    BlockId b = w.get(x, y, z); if (b == AIR) return false;
    static const int LADDER = Shapes::get().find("ladder");
    if (LADDER <= 0 || resolveShape(b, w.reg.get(b)) != LADDER) return false;
    int out = Shapes::sideAfter(rotOf(b), F_PX), up = Shapes::sideAfter(rotOf(b), F_PY);   // (as designed it stands on its -X side, its rungs along Z)
    if (out / 2 == 1 || up / 2 != 1) return false;                                          // (lying down)
    double s = out % 2 == 0 ? 1 : -1, in = 0.0469; normal = out / 2 == 0 ? V3{ s, 0, 0 } : V3{ 0, 0, s };
    mid = V3{ x + 0.5, (double)y, z + 0.5 } - normal * (0.5 - in);
    V3 d = from - mid; if (d.x * normal.x + d.z * normal.z < 0) normal = normal * -1;         // (one standing free: from behind it too)
    return true;
}
// a climbable wall straight ahead of p
static bool wallAhead(const World& w, V3 p, V3 dir, double maxT, Hit& h) {
    if (!w.raycast(p, dir, maxT, h) || !w.reg.get(w.get(h.x, h.y, h.z)).climbable) return false;
    V3 n = hitNormal(h); return n.y < MAX_LEAN && n.y > -0.6;
}

ClimbSpot findClimb(const World& w, V3 feet, V3 dir, const ClimbSize& z, double reach) {
    ClimbSpot s; V3 d = flat(dir); if (d.x == 0 && d.z == 0) return s;
    for (double h : { 14.0, 26.0 }) for (double k = 0; k <= z.halfW + reach + 0.01; k += 0.05) {
        V3 n, mid; V3 p = feet + d * k + V3{ 0, h * z.px, 0 };
        if (!ladderAt(w, p, feet, n, mid)) continue;
        if (d.x * n.x + d.z * n.z > -0.6) break;
        s.kind = 1; s.normal = n; s.yaw = std::atan2(-n.x, -n.z); s.feet = mid + n * (LADDER_OUT * z.px); s.feet.y = feet.y; return s;
    }
    Hit a, b; double far1 = z.halfW * 1.42 + reach;
    if (!wallAhead(w, feet + V3{ 0, 14 * z.px, 0 }, d, far1, a) || !wallAhead(w, feet + V3{ 0, 26 * z.px, 0 }, d, far1, b)) return s;
    V3 n = flat(hitNormal(b)); if (d.x * n.x + d.z * n.z > -0.6) return s;
    s.kind = 2; s.normal = n; s.yaw = std::atan2(-n.x, -n.z); s.feet = V3{ b.px, feet.y, b.pz } + n * (WALL_OUT * z.px);
    return s;
}

// the ledge over what he climbs (a ladder: over the wall behind it, not its own top rung)
static LedgeSpot ledgeOver(const World& w, V3 feet, V3 n, int kind, LedgeReach r, const ClimbSize& z) {
    r.standBack = 6 * z.px;
    if (kind == 1) { r.hang = false; r.reach = 0.5; feet = feet - n * (LADDER_OUT * z.px + 0.03); }
    return findLedge(w, feet, n * -1, z.halfW, z.height, r);
}

// ---- the clips

struct ContactRow { const char* clip; const char* limb[4]; };   // left hand, right hand, left foot, right foot: 1 = it holds on in that frame
static const ContactRow CONTACTS[] = {
    { "ladder_up",   { "0111111111110000000", "1110000000111111111", "1000000001111111111", "1111111111000000001" } },
    { "ladder_down", { "0000000111111111110", "1111111110000000111", "1111111111000000001", "1000000001111111111" } },
    { "climb_up",    { "1111111111111111000000001", "1111000000001111111111111", "1100000000000111111111111", "0111111111111100000000000" } },
    { "climb_down",  { "1000000001111111111111111", "1111111111111000000001111", "1111111111110000000000011", "0000000000011111111111110" } },
    { "climb_left",  { "1111111111111111000000001", "1111000000001111111111111", "0011111111111111110000000", "1111110000000011111111111" } },
    { "climb_right", { "1111000000001111111111111", "1111111111111111000000001", "1111110000000011111111111", "0011111111111111110000000" } },
    { "climb_leap",  { "111111110000000011111", "111111110000000011111", "111111110000000011111", "111111110000000011111" } },
};
bool climbPlanted(const std::string& clip, int limb, float t) {
    if (limb < 0 || limb > 3) return false;
    if (clip == "ladder_idle" || clip == "ladder_idle_r" || clip == "climb_idle") return true;
    const std::string row = clip == "climb_leap_left" || clip == "climb_leap_right" ? "climb_leap" : clip;   // (off the wall in the same frames)
    for (const ContactRow& r : CONTACTS) if (row == r.clip) {
        const std::string s = r.limb[limb]; int f = std::clamp((int)std::floor(t * FPS + 0.5), 0, (int)s.size() - 1);
        return s[(size_t)f] == '1';
    }
    return false;
}

static float clipLen(const MeshModel& m, const std::string& n, float other) { int c = m.findClip(n); return c >= 0 ? std::max(0.01f, m.clips[c].length) : other; }
bool climbHasClips(const MeshModel& m, int kind) {
    if (kind == 1) return m.findClip("ladder_idle") >= 0 && m.findClip("ladder_up") >= 0 && m.findClip("ladder_down") >= 0;
    if (kind == 2) { for (const char* n : { "climb_idle", "climb_up", "climb_down", "climb_left", "climb_right" }) if (m.findClip(n) < 0) return false; return true; }
    return false;
}

static void play(Climber& c, const MeshModel& m, const std::string& n, float t, bool fade = true) {
    if (n != c.clip) {
        if (fade && !c.pose.empty()) { c.fadeFrom = c.pose; c.fade = 1; c.fadePostureOnly = false; } else if (!fade) c.fade = 0;
        c.clip = n;
    }
    c.clipT = t; int k = m.findClip(n); c.pose = m.pose(k, k >= 0 ? std::clamp(t, 0.f, m.clips[k].length) : 0.f);
}
static void fadeIn(Climber& c, const MeshModel& m, double dt) {
    if (c.fade <= 0 || c.fadeFrom.size() != c.pose.size()) { c.fade = 0; return; }
    double k = smooth01(c.fade);
    for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < c.pose.size(); i++) {
        double keep[3] = { c.pose[i * 9], c.pose[i * 9 + 1], c.pose[i * 9 + 2] }; partMix(&c.pose[i * 9], &c.fadeFrom[i * 9], k, m.parts[i].order);
        if (c.fadePostureOnly) for (int q = 0; q < 3; q++) c.pose[i * 9 + (size_t)q] = keep[q];
    }
    c.fade = std::max(0.f, c.fade - (float)dt / 0.18f);
}

// ---- getting on

// the height at or under y (above: at or over) where his hands and feet meet the rungs
static double onRungs(double y, const ClimbSize& z, bool above) {
    double off = RUNG / 2 - RUNG_AT * z.px, k = (y - off) / RUNG;
    return off + RUNG * (above ? std::ceil(k - 1e-6) : std::floor(k + 1e-6));
}
static void face(Climber& c, const ClimbSpot& s) { c.kind = s.kind; c.normal = s.normal; c.yaw = s.yaw; }

void climbStart(Climber& c, const World& w, const MeshModel& m, const ClimbSpot& s, V3 feet, bool onGround, const std::vector<double>& posture, const ClimbSize& z) {
    c = Climber{}; if (!s.kind) return;
    face(c, s); c.stage = Climber::Enter; c.from = feet; c.to = s.feet; c.pose = posture;
    if (s.kind == 1) {
        c.to.y = onRungs(feet.y, z, true);
        if (!w.boxFree(c.to, std::min(z.halfW, 0.2), z.height)) c.to.y = onGround ? feet.y : onRungs(feet.y, z, false);
        c.zeroY = c.to.y;
    }
    c.feet = c.drawAt = feet; c.drawYaw = s.yaw;
    c.len = clipLen(m, s.kind == 1 ? "ladder_enter" : "climb_enter", 0.3f) * (onGround ? 1.0 : 0.4);   // (out of the air he catches hold at once)
}

bool findClimbDown(const World& w, V3 feet, V3 dir, const ClimbSize& z, ClimbSpot& s, LedgeSpot& l) {
    V3 d = flat(dir); if (d.x == 0 && d.z == 0) return false;
    for (double k = z.halfW + 0.15; k <= z.halfW + 0.76; k += 0.15) {   // out over the edge, looking back at it from below
        V3 p = feet + d * k; p.y = feet.y - LADDER_TOP * z.px;
        if (!w.boxFree(p, 0.05, LADDER_TOP * z.px)) continue;
        s = findClimb(w, p, d * -1, z, 0.75); if (!s.kind) continue;
        LedgeReach r; double top = (s.kind == 1 ? LADDER_TOP : WALL_TOP) * z.px; s.feet.y = feet.y - top;
        r.above = top - z.height + 0.2; r.below = 0.6;
        l = ledgeOver(w, s.feet, s.normal, s.kind, r, z);
        if (!l.found || std::fabs(l.edge.y - feet.y) > 0.3) continue;
        s.feet = l.edge + l.normal * (WALL_OUT * z.px); s.feet.y = l.edge.y - top; s.normal = l.normal; s.yaw = l.yaw;
        if (w.boxFree(s.feet, std::min(z.halfW, 0.2), z.height * 0.9)) return true;
    }
    s.kind = 0; return false;
}

void climbStartDown(Climber& c, const MeshModel& m, const ClimbSpot& s, const LedgeSpot& l, V3 feet, double yaw, const std::vector<double>& posture) {
    c = Climber{}; if (!s.kind || !l.found) return;
    face(c, s); c.ledge = l; c.stage = Climber::OverEdge; c.from = feet; c.to = s.feet; c.fromYaw = yaw;
    c.feet = c.drawAt = feet; c.drawYaw = yaw; c.len = TURN + clipLen(m, "ledge_climb", 1);
    c.fadeFrom = posture; c.fade = 1; c.fadePostureOnly = true; c.pose = posture;
}

// ---- moving

static LedgeSpot topAt(const Climber& c, const World& w, V3 feet, const ClimbSize& z) {
    LedgeReach r; r.above = 36.5 * z.px - z.height; r.below = 0.5; r.reach = 0.4;
    return ledgeOver(w, feet, c.normal, c.kind, r, z);
}
static void toLedge(Climber& c, const MeshModel& m, const LedgeSpot& l, const ClimbSize& z) {
    c.ledge = l; c.stage = Climber::ToLedge; c.t = 0; c.from = c.feet; c.to = l.edge + l.normal * (WALL_OUT * z.px); c.to.y = l.edge.y - (c.kind == 1 ? LADDER_TOP : WALL_TOP) * z.px;
    c.normal = l.normal; c.yaw = l.yaw; c.len = clipLen(m, c.kind == 1 ? "ladder_to_ledge" : "climb_to_ledge", 0.4f);
}
// where he is on the wall after moving to p; false: it doesn't go on there
static bool onWall(const World& w, V3 p, V3 n, double side, double up, const ClimbSize& z, V3& feet, V3& normal) {
    const double back = 0.3, reach = back + WALL_OUT * z.px + 0.35; V3 right{ -n.z, 0, n.x }, in = n * -1; Hit h, q;
    V3 base = p + n * back;
    if (!w.boxFree(base + V3{ 0, 22 * z.px, 0 }, 0.02, 0.04)) base = p;
    if (!wallAhead(w, base + V3{ 0, 22 * z.px, 0 }, in, reach, h)) return false;
    if (std::fabs(side) > 0.1 && !wallAhead(w, base + right * ((side > 0 ? 6 : -6) * z.px) + V3{ 0, 30 * z.px, 0 }, in, reach, q)) return false;
    if (up > 0.1 && !wallAhead(w, base + V3{ 0, 32 * z.px, 0 }, in, reach, q)) return false;
    normal = flat(hitNormal(h)); if (normal.x * n.x + normal.z * n.z < 0.3) return false;
    feet = V3{ h.px, p.y, h.pz } + normal * (WALL_OUT * z.px);
    return w.boxFree(feet, std::min(z.halfW, 0.2), z.height);
}
static bool groundUnder(const World& w, V3 feet, double newY, double& y) {
    Hit h; if (!w.raycast(feet + V3{ 0, 0.4, 0 }, { 0, -1, 0 }, feet.y + 0.4 - newY + 0.02, h) || hitNormal(h).y < MAX_LEAN) return false;
    y = h.py; return true;
}
// off the ladder or the wall his whole body needs room: while he climbs he is closer to it than that (stuck in it, he couldn't move at all)
static V3 clearOf(const World& w, V3 feet, V3 n, const ClimbSize& z) {
    const V3 right{ -n.z, 0, n.x };
    for (double up : { 0.0, 0.1, 0.3, 0.55 }) for (double side : { 0.0, 0.1, -0.1, 0.25, -0.25, 0.45, -0.45 }) for (double out = 0; out <= 0.61; out += 0.02) {
        V3 p = feet + n * out + right * side + V3{ 0, up, 0 }; if (w.boxFree(p, z.halfW + 0.005, z.height)) return p; }
    return feet;
}
static void stepOff(Climber& c, const World& w, const MeshModel& m, double groundY, const ClimbSize& z) {
    c.stage = Climber::Exit; c.t = 0; c.from = c.feet; c.to = clearOf(w, V3{ c.feet.x, groundY, c.feet.z }, c.normal, z); c.len = clipLen(m, c.kind == 1 ? "ladder_exit" : "climb_exit", 0.4f);
}

static ClimbEvent moveOnLadder(Climber& c, const World& w, const MeshModel& m, const ClimbInput& in, double dt, const ClimbSize& z) {
    const bool slide = in.up < -0.3 && in.fast; double v = LADDER_PX * z.px * (in.fast ? 1.6 : 1), was = c.feet.y, y = was;
    int dir = in.up > 0.3 ? 1 : in.up < -0.3 ? -1 : 0;
    if (dir) { c.last = dir; y += dir * (slide ? SLIDE_BLOCKS : v) * dt; }
    else {   // the keys let go: on to the next rung, so both hands and feet are on one
        double r = (was - c.zeroY) / RUNG, goal = c.zeroY + RUNG * (c.last > 0 ? std::ceil(r - 1e-4) : std::floor(r + 1e-4));
        y = c.last > 0 ? std::min(goal, was + v * dt) : std::max(goal, was - v * dt);
        if (std::fabs(goal - was) > 1e-6) dir = c.last;
    }
    V3 n, mid; auto rungs = [&](double at) { return ladderAt(w, V3{ c.feet.x, at, c.feet.z } - c.normal * (LADDER_OUT * z.px), c.feet, n, mid); };
    if (dir > 0) {
        LedgeSpot l = topAt(c, w, V3{ c.feet.x, y, c.feet.z }, z);
        if (l.found && in.up > 0.3) { toLedge(c, m, l, z); return ClimbEvent::None; }
        if (!rungs(y + 31 * z.px) || !w.boxFree({ c.feet.x, y, c.feet.z }, std::min(z.halfW, 0.2), z.height)) { y = was; dir = 0; }
    } else if (dir < 0) {
        double g; if (groundUnder(w, c.feet, y, g)) { stepOff(c, w, m, g, z); return ClimbEvent::None; }
        if (!rungs(y + 8 * z.px)) { y = was; dir = 0; }
    }
    c.feet.y = y; double cyc = (y - c.zeroY) / (2 * RUNG);
    if (dir < 0 && slide && m.findClip("ladder_slide") >= 0) { float L = clipLen(m, "ladder_slide", 0.5f); play(c, m, "ladder_slide", (float)std::fmod(c.clip == "ladder_slide" ? c.clipT + dt : 0.0, (double)L)); }
    else if (dir < 0) play(c, m, "ladder_down", (float)(frac(-cyc) * clipLen(m, "ladder_down", 0.75f)));
    else if (dir > 0) play(c, m, "ladder_up", (float)(frac(cyc) * clipLen(m, "ladder_up", 0.75f)));
    else {   // still: breathing where the loop begins; the other rung is the loop's middle (the same pose, the other hand up: v36's own idle)
        double f = frac(cyc + 0.25) - 0.25; const char* idle = std::fabs(f) < 0.2 ? "ladder_idle" : "ladder_idle_r";
        if (m.findClip(idle) >= 0) { float L = clipLen(m, idle, 3); play(c, m, idle, c.clip == idle ? (float)std::fmod(c.clipT + dt, (double)L) : 0.f); }
        else play(c, m, "ladder_up", (float)(frac(cyc) * clipLen(m, "ladder_up", 0.75f)));
    }
    return ClimbEvent::None;
}

static ClimbEvent moveOnWall(Climber& c, const World& w, const MeshModel& m, const ClimbInput& in, double dt, const ClimbSize& z) {
    double up = std::fabs(in.up) > 0.2 ? in.up : 0, side = std::fabs(in.side) > 0.2 ? in.side : 0, l = std::sqrt(up * up + side * side); if (l > 1) { up /= l; side /= l; }
    const V3 right{ -c.normal.z, 0, c.normal.x }; const double q = in.fast ? 1.6 : 1; bool moved = false;
    if (up > 0) { LedgeSpot t = topAt(c, w, c.feet + V3{ 0, up * WALL_PX * z.px * q * dt, 0 }, z); if (t.found) { toLedge(c, m, t, z); return ClimbEvent::None; } }
    if (up < 0) { double g; if (groundUnder(w, c.feet, c.feet.y + up * WALL_PX * z.px * q * dt, g)) { stepOff(c, w, m, g, z); return ClimbEvent::None; } }
    for (int way = 0; way < 3 && !moved && (up || side); way++) {   // the way the keys point; where the wall ends: the part of it that still goes on
        double u = way == 2 ? 0 : up, s = way == 1 ? 0 : side; if (!u && !s) continue;
        V3 step = right * (s * SIDE_PX * z.px * q * dt) + V3{ 0, u * WALL_PX * z.px * q * dt, 0 }, to, n;
        if (!onWall(w, c.feet + step, c.normal, s, u, z, to, n)) continue;
        c.normal = n; c.feet = to; moved = true;
        double want = std::atan2(-n.x, -n.z); c.yaw += std::remainder(want - c.yaw, 2 * PI) * std::min(1.0, dt * 10);
        c.cycle += u * q * dt * WALL_PX / 13.0; c.sideCycle += std::fabs(s) * q * dt;   // (a loop is a second: 13 px up, 11 to the side)
        if (std::fabs(u) >= std::fabs(s)) { const char* k = u > 0 ? "climb_up" : "climb_down"; play(c, m, k, (float)(frac(u > 0 ? c.cycle : -c.cycle) * clipLen(m, k, 1))); }
        else { const char* k = s > 0 ? "climb_right" : "climb_left"; play(c, m, k, (float)(frac(c.sideCycle) * clipLen(m, k, 1))); }
    }
    if (!moved) { float L = clipLen(m, "climb_idle", 3); play(c, m, "climb_idle", c.clip == "climb_idle" ? (float)std::fmod(c.clipT + dt, (double)L) : 0.f); }
    return ClimbEvent::None;
}

ClimbEvent climbStep(Climber& c, const World& w, const MeshModel& m, const ClimbInput& in, const ClimbSize& z) {
    if (!c.on()) return ClimbEvent::None;
    const double dt = std::clamp(in.dt, 0.0, 0.05); c.leapt = false; ClimbEvent ev = ClimbEvent::None; c.t += dt;
    const std::string pre = c.kind == 1 ? "ladder_" : "climb_"; double k = c.len > 0 ? std::min(1.0, c.t / c.len) : 1;
    auto shot = [&](const std::string& n, double u) { play(c, m, n, (float)(u * clipLen(m, n, 0.4f))); };
    if (c.stage != Climber::OverEdge && in.letGo) { c.feet = clearOf(w, c.feet, c.normal, z); c.stage = Climber::None; return ClimbEvent::LetGo; }
    switch (c.stage) {
        case Climber::Enter:
            c.feet = mixV(c.from, c.to, smooth01(k)); shot(pre + "enter", k);
            if (k >= 1) { c.feet = c.to; c.stage = Climber::On; }
            break;
        case Climber::On:
            if (in.jump && (c.kind == 1 || in.up < -0.3)) { c.feet = clearOf(w, c.feet, c.normal, z); c.stage = Climber::None; return ClimbEvent::JumpOff; }
            if (in.jump && in.canLeap) {   // up the wall in one go (or to the side, the way the keys point), as far as it goes on
                const double sd = std::fabs(in.side) > 0.5 && std::fabs(in.side) > std::fabs(in.up) ? (in.side > 0 ? 1 : -1) : 0;
                c.leap = sd < 0 ? "climb_leap_left" : sd > 0 ? "climb_leap_right" : "climb_leap"; const V3 right{ -c.normal.z, 0, c.normal.x };
                if (m.findClip(c.leap) >= 0) for (double px : { LEAP_PX, 13.0, 8.0 }) {
                    V3 to, n; if (!onWall(w, c.feet + (sd ? right * (sd * px * z.px) : V3{ 0, px * z.px, 0 }), c.normal, sd, 0, z, to, n)) continue;
                    c.stage = Climber::Leap; c.t = 0; c.from = c.feet; c.to = to; c.normal = n; c.yaw = std::atan2(-n.x, -n.z); c.len = clipLen(m, c.leap, 0.83f); c.leapt = true; break;
                }
                if (c.leapt) { shot(c.leap, 0); break; }
            }
            ev = c.kind == 1 ? moveOnLadder(c, w, m, in, dt, z) : moveOnWall(c, w, m, in, dt, z);
            break;
        case Climber::Leap: {   // (off the wall from frame 8 to 15)
            c.feet = mixV(c.from, c.to, smooth01((c.t * FPS - 8) / 7)); shot(c.leap, k);
            if (k >= 1) { c.stage = Climber::On; c.cycle = 0; }
            break;
        }
        case Climber::ToLedge:
            c.feet = mixV(c.from, c.to, smooth01(k)); shot(pre + "to_ledge", k);
            if (k >= 1) { c.stage = Climber::None; c.ledge.hangFeet = c.feet; ev = ClimbEvent::Ledge; }
            break;
        case Climber::Exit:
            c.feet = mixV(c.from, c.to, smooth01(k * 2)); shot(pre + "exit", k);
            if (k >= 1) { c.feet = c.to; c.stage = Climber::None; ev = ClimbEvent::Off; }
            break;
        case Climber::OverEdge: {   // turning his back to the edge, then the climb onto it backwards: over it and down to hanging
            double a = smooth01(c.t / TURN), L = c.len - TURN, b = std::clamp((c.t - TURN) / L, 0.0, 1.0), r = 1 - b;
            double yw = c.fromYaw + std::remainder(c.yaw - c.fromYaw, 2 * PI) * a; V3 stand = mixV(c.from, c.ledge.topFeet, a);
            play(c, m, "ledge_climb", (float)(r * clipLen(m, "ledge_climb", 1)));
            V3 org = stand - V3{ std::sin(yw), 0, std::cos(yw) } * (6 * z.px);   // (the clip ends 6 px past its origin)
            c.drawAt = mixV(org, c.ledge.edge, a); c.drawYaw = yw;
            double up, back; ledgeClimbPath(m, "ledge_climb", r, up, back);
            c.feet = b <= 0 ? stand : V3{ c.to.x + (c.ledge.topFeet.x - c.to.x) * back, c.to.y + (c.ledge.topFeet.y - c.to.y) * up, c.to.z + (c.ledge.topFeet.z - c.to.z) * back };
            fadeIn(c, m, dt);
            if (b >= 1) { c.stage = Climber::FromLedge; c.t = 0; c.feet = c.to; c.len = clipLen(m, "ledge_to_" + std::string(c.kind == 1 ? "ladder" : "climb"), 0.5f); }
            return ev;
        }
        case Climber::FromLedge: {
            shot(c.kind == 1 ? "ledge_to_ladder" : "ledge_to_climb", k); c.fade = 0;   // (posed from the edge, like the ledge clips)
            if (k < 1) { c.drawAt = c.ledge.edge; c.drawYaw = c.yaw; return ev; }
            c.stage = Climber::On; c.last = -1; c.pose.clear(); c.clip.clear(); c.fade = 0;
            if (c.kind == 1) {   // (then down to where the rungs are)
                double y = onRungs(c.feet.y, z, false); c.zeroY = y;
                V3 n, mid; if (ladderAt(w, c.feet + V3{ 0, 20 * z.px, 0 } - c.normal * (6 * z.px), c.feet, n, mid)) { V3 f = mid + c.normal * (LADDER_OUT * z.px); c.feet.x = f.x; c.feet.z = f.z; }
            }
            shot(pre + "idle", 0);
            break;
        }
        default: break;
    }
    c.drawAt = c.feet; double to = c.yaw; c.drawYaw += std::remainder(to - c.drawYaw, 2 * PI) * std::min(1.0, dt * 14);
    fadeIn(c, m, dt);
    return ev;
}

// ---- holding on

void climbReach(Climber& c, const World& w, const MeshModel& m, const WorldObject& at, const std::vector<char>* ikOn, double dt, const ClimbSize& z, std::vector<MeshReach>& out) {
    static const char* LIMB[4] = { "l_hand", "r_hand", "l_foot", "r_foot" };
    const ModelFrame fr = m.frame(); const double a = at.yaw * PI / 180, ca = std::cos(a), sa = std::sin(a);
    const double scale = length(objectPoint(at, fr, fr.pivot + V3{ 0, 1, 0 }) - at.pos), take = dt * FPS / 2;   // (two frames to take hold)
    if (scale < 1e-9 || c.pose.size() != m.parts.size() * 9) return;
    auto toWorld = [&](V3 q) { return objectPoint(at, fr, V3{ (q.x - m.lo.x) * m.unitScale, (q.y - m.lo.y) * m.unitScale, (q.z - m.lo.z) * m.unitScale }); };
    auto toModel = [&](V3 p) { V3 d = p - at.pos; V3 l = V3{ d.x * ca - d.z * sa, d.y, d.x * sa + d.z * ca } * (1 / scale) + fr.pivot; return V3{ l.x / m.unitScale + m.lo.x, l.y / m.unitScale + m.lo.y, l.z / m.unitScale + m.lo.z }; };
    for (int i = 0; i < 4; i++) {
        Climber::Hold& h = c.hold[i]; int end = -1; for (int p = 0; p < (int)m.parts.size(); p++) if (m.parts[p].name == LIMB[i]) { end = p; break; }
        int mid = end >= 0 ? m.parts[end].parentPart : -1, root = mid >= 0 ? m.parts[mid].parentPart : -1; if (root < 0) continue;
        V3 p = toWorld(m.partCarry(c.pose, end, { m.jointRest(end) }, ikOn)[0]);
        bool want = (c.stage == Climber::On || c.stage == Climber::Leap) && climbPlanted(c.clip, i, c.clipT);
        if (h.on && (!want || length(h.at - p) > 3 * z.px)) h.on = false;
        if (want && !h.on && h.w <= 0) {   // it takes hold: on the nearest rung, or on the wall as it really is there
            const bool foot = i > 1; V3 t = p; bool ok = false;
            if (c.kind == 1) {
                double o = (foot ? 1.3 : -0.2) * z.px, y = std::round((p.y - o - RUNG / 2) / RUNG) * RUNG + RUNG / 2 + o; t.y = y; ok = std::fabs(y - p.y) < 3 * z.px;
            } else {
                double gap = (foot ? 2.5 : 2.3) * z.px; Hit q;
                if (w.raycast(p + c.normal * 0.25, c.normal * -1, 0.25 + gap + 0.3, q)) { t = V3{ q.px, q.py, q.pz } + c.normal * gap; ok = length(t - p) < 5 * z.px; }
            }
            if (ok) { h.on = true; h.at = t; }
        }
        h.w = std::clamp(h.w + (h.on ? take : -take), 0.0, 1.0);
        if (h.w > 0) { MeshReach r; r.root = root; r.mid = mid; r.end = end; r.target = toModel(h.at); r.weight = h.w; out.push_back(r); }
    }
}

} // namespace mc
