// heroanim.cpp : ZS-Engine's hero animator (heroanim.h).
#include "heroanim.h"
#include "stairs.h"
#include <algorithm>
#include <cmath>

namespace mc {

static float byFrame(const float* px, int n, float t, float total) {   // a distance table by frame (24 fps); past its end: all of it
    float f = std::max(0.f, t) * 24; int i = (int)f; if (i >= n - 1) return 1; float k = f - i;
    return (px[i] + (px[i + 1] - px[i]) * k) / total;
}
float heroRollDone(float t, float length) {   // (Lorey's v27 table, frames 0 to 16; an older, longer roll clip is stretched onto it)
    static const float px[17] = { 0, 0.09f, 0.7f, 2.27f, 5.09f, 9.27f, 14.7f, 21.09f, 28.0f, 34.91f, 41.3f, 46.73f, 50.91f, 53.73f, 55.91f, 56, 56 };
    if (length <= 0) return 1;
    return byFrame(px, 17, t / length * (16 / 24.f), 56);
}
float heroBackstepDone(float t, float length) {   // (v27: frames 0 to 12)
    static const float px[13] = { 0, 0, 0, 0, 3.22f, 7.38f, 12.0f, 16.62f, 20.78f, 24, 24, 24, 24 };
    if (length <= 0) return 1;
    return byFrame(px, 13, t, 24);
}

static float approach(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static void mixPose(const MeshModel& m, std::vector<double>& a, const std::vector<double>& b, double w) {   // a toward b by w; turns the short way round
    if (w <= 0 || b.size() != a.size()) return;
    for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < a.size(); i++) partMix(&a[i * 9], &b[i * 9], w, m.parts[i].order);
}
static float lenOf(const MeshModel& m, int c) { return c >= 0 && c < (int)m.clips.size() ? std::max(0.01f, m.clips[c].length) : 1.f; }
static std::vector<double> at(const MeshModel& m, int c, float t, bool loop) {
    float L = lenOf(m, c), tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::clamp(t, 0.f, L);
    return m.pose(c, tt);
}

bool heroJump(const MeshModel& m, const HeroClips& c, HeroState& s) {
    if (s.shot == HeroShot::Roll || s.shot == HeroShot::JumpStart || s.air > 0.1f) return false;
    s.runJump = !c.guardJumps && s.speedPx > c.runPx * 0.75f && m.findClip(c.runJumpStart) >= 0;   // (taken at a jog or faster: the running jump)
    int cj = m.findClip(s.runJump ? c.runJumpStart : c.jumpStart);
    if (cj < 0 || c.pushOff <= 0) { s.pushOffNow = true; s.pushed = true; if (cj < 0) return true; }   // (no wind-up: up at once)
    else s.pushed = false;
    s.shot = HeroShot::JumpStart; s.shotClip = cj; s.shotT = 0;
    return true;
}
bool heroRoll(const MeshModel& m, const HeroClips& c, HeroState& s, int dir) {
    if (s.shot == HeroShot::Roll || s.air > 0.1f) return false;
    if (dir == 2 && m.findClip(c.dodgeBack) < 0) return false;   // (no backstep clip: the caller rolls instead)
    int cr = m.findClip(dir == 2 ? c.dodgeBack : dir < 0 ? c.rollLeft : dir > 0 ? c.rollRight : c.rollForward);
    if (cr < 0) cr = m.findClip(c.rollForward);
    if (cr < 0) return false;
    s.shot = HeroShot::Roll; s.shotClip = cr; s.shotT = 0; s.rollDir = dir;
    return true;
}

void ledgeClimbPath(const MeshModel& m, const std::string& clip, double k, double& up, double& back) {
    auto sm = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }; k = std::clamp(k, 0.0, 1.0);
    up = sm(k / 0.7); back = sm((k - 0.45) / 0.55);
    int c = m.findClip(clip), r = heroRootPart(m); if (c < 0 || r < 0) return;
    const float L = m.clips[c].length; std::vector<double> a = m.pose(c, 0), b = m.pose(c, L), p = m.pose(c, (float)(k * L)); const size_t y = (size_t)r * 9 + 1, z = y + 1;
    if (std::fabs(b[y] - a[y]) < 5 || std::fabs(b[z] - a[z]) < 2) return;
    const double done = sm((k - 0.64) / 0.2);   // (frames 16 to 21 of 25: his feet are on top)
    up = std::clamp((p[y] - a[y]) / (b[y] - a[y]), 0.0, 1.0); back = std::clamp((p[z] - a[z]) / (b[z] - a[z]), 0.0, 1.0);
    up += (1 - up) * done; back += (1 - back) * done;
}
bool heroCanLedge(const MeshModel& m, const HeroClips& c) { return m.findClip(c.ledgeHang) >= 0 && m.findClip(c.ledgeClimb) >= 0; }

int heroRootPart(const MeshModel& m) { for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].parentPart < 0) return i; return m.parts.empty() ? -1 : 0; }
float heroClipTurn(const MeshModel& m, const std::string& clip) {
    int c = m.findClip(clip), r = heroRootPart(m); if (c < 0 || r < 0) return 0;
    std::vector<double> a = m.pose(c, 0), b = m.pose(c, m.clips[c].length);
    double sum = 0, prev = a[(size_t)r * 9 + 4];   // (the short way round each step: a turn past 180 adds up)
    for (int k = 1; k <= 24; k++) { double v = m.pose(c, m.clips[c].length * k / 24)[(size_t)r * 9 + 4]; sum += std::remainder(v - prev, 360.0); prev = v; }
    (void)b; return (float)sum;
}
static bool startShot(const MeshModel& m, HeroState& s, HeroShot k, const std::string& clip, float speed = 1) {
    int c = m.findClip(clip); if (c < 0) return false;
    s.shot = k; s.shotClip = c; s.shotT = 0; s.shotSpeed = speed; return true;
}
static bool busyShot(const HeroState& s) { return s.shot == HeroShot::Roll || s.shot == HeroShot::Stagger || s.shot == HeroShot::Knockdown || s.shot == HeroShot::Lying || s.shot == HeroShot::GetUp || s.shot == HeroShot::RestEnter || s.shot == HeroShot::Rest || s.shot == HeroShot::RestExit || s.shot == HeroShot::Bonk || s.shot == HeroShot::Use; }
bool heroTurn(const MeshModel& m, const HeroClips& c, HeroState& s, const std::string& clip) {
    if (busyShot(s) || s.shot == HeroShot::Turn || s.air > 0.1f || s.ledgeMode) return false;
    return startShot(m, s, HeroShot::Turn, clip, c.turnSpeed);
}
bool heroRunStop(const MeshModel& m, const HeroClips& c, HeroState& s) {
    if (busyShot(s) || s.shot == HeroShot::Turn || s.shot == HeroShot::RunStop || s.air > 0.1f || s.ledgeMode) return false;
    return startShot(m, s, HeroShot::RunStop, c.runStop);
}
bool heroHit(const MeshModel& m, const HeroClips& c, HeroState& s, int kind) {
    if (s.ledgeMode || s.shot == HeroShot::Knockdown || s.shot == HeroShot::Lying) return false;
    if (kind >= 4) {
        if (kind == 5 && startShot(m, s, HeroShot::Knockdown, c.knockdown)) { s.over = -1; s.overDrink = false; s.restWant = false; return true; }
        if (startShot(m, s, HeroShot::Stagger, c.stagger)) { s.over = -1; s.overDrink = false; s.restWant = false; return true; }
        kind = 0;   // (no such clip: a light hit)
    }
    const std::string& n = kind == 1 ? c.hitBack : kind == 2 ? c.hitLeft : kind == 3 ? c.hitRight : c.hitFront;
    int ci = m.findClip(n); if (ci < 0) return false;
    if (s.overDrink) return false;   // (drinking: the sip isn't spoiled by a scratch)
    s.over = ci; s.overT = 0; s.overDrink = false; return true;
}
bool heroDrink(const MeshModel& m, const HeroClips& c, HeroState& s) {
    if (busyShot(s) || s.ledgeMode || s.over >= 0) return false;
    int ci = m.findClip(c.drink); if (ci < 0) return false;
    s.over = ci; s.overT = 0; s.overDrink = true; return true;
}
bool heroUseClip(const MeshModel& m, HeroState& s, const std::string& clip, float leave) {
    if (busyShot(s) || s.ledgeMode || s.air > 0.1f || s.over >= 0 || !startShot(m, s, HeroShot::Use, clip)) return false;
    s.shotW = 0; s.useLeave = leave; return true;
}
bool heroRest(const MeshModel& m, const HeroClips& c, HeroState& s, bool on) {
    if (on) { if (busyShot(s) || s.air > 0.1f || s.ledgeMode || m.findClip(c.restLoop) < 0) return false; s.restWant = true; if (!startShot(m, s, HeroShot::RestEnter, c.restEnter)) startShot(m, s, HeroShot::Rest, c.restLoop); return true; }
    s.restWant = false; return true;
}
bool heroLedgeDrop(const MeshModel& m, const HeroClips& c, HeroState& s) { return startShot(m, s, HeroShot::LedgeDrop, c.ledgeDrop); }
bool heroBonk(const MeshModel& m, const HeroClips& c, HeroState& s) {
    if (s.shot != HeroShot::Roll || s.rollDir == 2 || s.shotT > c.bonkUntil) return false;   // (later in the roll he is tumbling: it finishes in place)
    int b = m.findClip(c.rollBonk); if (b < 0) return false;
    s.shot = HeroShot::Bonk; s.shotClip = b; s.shotT = 0; s.shotW = 1; s.rolling = false; s.rollMove = 0; s.invulnerable = false;   // (its frame 0 is roll_forward's frame 3: no blend needed)
    return true;
}
bool heroCanSwim(const MeshModel& m, const HeroClips& c) { return m.findClip(c.swimIdle) >= 0 && m.findClip(c.swim) >= 0; }
bool heroDive(const MeshModel& m, const HeroClips& c, HeroState& s, bool fromRun) {
    if (busyShot(s) || s.air > 0.1f || !startShot(m, s, HeroShot::DiveStart, c.diveStart)) return false;
    if (fromRun) s.shotT = c.diveRunFrom;
    s.pushed = false; s.diving = true; return true;
}
bool heroIntoWater(const MeshModel& m, const HeroClips& c, HeroState& s, int how) {
    s.diving = false; s.air = 0; s.runJump = false;
    return startShot(m, s, how == 0 ? HeroShot::DiveEnter : HeroShot::WaterLand, how == 0 ? c.diveEnter : c.waterLand);
}
bool heroSwimDown(const MeshModel& m, const HeroClips& c, HeroState& s) { if (s.shot == HeroShot::SwimDown || s.shot == HeroShot::SwimUp) return false; return startShot(m, s, HeroShot::SwimDown, c.diveDown); }
bool heroSwimUp(const MeshModel& m, const HeroClips& c, HeroState& s) { if (s.shot == HeroShot::SwimDown || s.shot == HeroShot::SwimUp) return false; return startShot(m, s, HeroShot::SwimUp, c.surfaceUp); }

// locked on (v34): the shares of the eight clips for the way he goes (the two nearest), and the speed their feet go together
static float eightWays(const HeroClips& c, HeroState& s, const HeroInput& in, float sp, float dt) {
    float want[8] = {};
    if (sp > 0.3f) { float a = (float)(std::atan2(in.side, in.fwd) / (3.14159265358979 / 4)); if (a < 0) a += 8; int i = (int)a % 8; float k = a - std::floor(a);
        if (i == 2 || i == 5) k = std::clamp((k - 0.35f) / 0.3f, 0.f, 1.f);   // (sideways to backward: the hips turn the other way there, half of each slides - a quicker change-over)
        want[i] = 1 - k; want[(i + 1) % 8] = k; }
    else for (int i = 0; i < 8; i++) want[i] = s.w8[i];   // (stopping: the last way fades out)
    float sum = 0; for (int i = 0; i < 8; i++) { s.w8[i] = s.wMove < 0.1f ? want[i] : approach(s.w8[i], want[i], 8, dt); sum += s.w8[i]; }
    if (sum < 1e-4f) return c.guardPx;
    float px = 0; for (int i = 0; i < 8; i++) px += s.w8[i] / sum * (i >= 3 && i <= 5 ? c.guardBackPx : c.guardPx);
    return px;
}

std::vector<double> heroPose(const MeshModel& m, const HeroClips& c, HeroState& s, const HeroInput& in) {
    const float dt = std::max(0.f, in.dt);
    const int ci = m.findClip(c.idle), cw = m.findClip(c.walk), cr = m.findClip(c.run), cs = m.findClip(c.sprint), cb = m.findClip(c.walkBack), csl = m.findClip(c.strafeLeft), csr = m.findClip(c.strafeRight);
    const int cci = m.findClip(c.crouchIdle), ccw = m.findClip(c.crouchWalk), cjr = m.findClip(c.jumpRise), cjf = m.findClip(c.jumpFall), cjl = m.findClip(c.jumpLand);
    s.rolling = false; s.invulnerable = false; s.rollMove = 0; s.climbDone = 0; s.rootX = s.rootZ = s.rootYaw = 0; s.locked = false; s.drinkNow = false;
    const double px = std::max(1e-6, in.pxBlocks);
    const float sp = (float)(std::hypot(in.fwd, in.side) / px);   // speed in model pixels a second (as the clips count it)
    s.speedPx = sp;

    // in the air: rise while going up, fall after the top; coming down after a real fall plays the landing
    if (in.swim) { s.air = 0; s.runJump = false; }
    else if (!in.onGround) s.air += dt;
    else {
        if (s.air > 0.25f && s.shot != HeroShot::Roll && !busyShot(s)) {   // landing: hard after a long fall; still jogging after a running jump; else jump_land
            if (in.fallBlocks >= c.hardFall && startShot(m, s, HeroShot::LandHard, c.landHard)) {}
            else if (s.runJump && sp > c.walkPx && startShot(m, s, HeroShot::LandRun, c.landRun)) {
                const int crr = m.findClip(c.run); float runLen = crr >= 0 ? lenOf(m, crr) : 0.75f;   // (the jog goes on from land_run's last pose: its frame 15)
                s.phase = std::fmod(c.landRunFrame - lenOf(m, s.shotClip) / runLen + 1.f, 1.f);
            }
            else if (cjl >= 0) { s.shot = HeroShot::Land; s.shotClip = cjl; s.shotT = 0; s.shotSpeed = 1; }
        }
        if (s.air > 0.1f) s.runJump = false;
        s.air = 0;
    }
    bool inAir = s.air > 0.1f || (s.shot == HeroShot::JumpStart && s.pushed && !in.onGround);
    s.wAir = approach(s.wAir, inAir ? 1.f : 0.f, inAir ? 8.f : 10.f, dt);
    s.wFall = approach(s.wFall, in.vy < 0 ? 1.f : 0.f, 6, dt);

    // on the ground: idle, walking, running, sprinting; the stride's phase moves with how far he goes, so the feet never slide
    float walkCyc = c.walkPx * lenOf(m, cw), runCyc = c.runPx * lenOf(m, cr), sprintCyc = c.sprintPx * lenOf(m, cs);

    s.wRun = approach(s.wRun, cr >= 0 ? std::clamp((sp - c.walkPx) / std::max(1.f, c.runPx - c.walkPx), 0.f, 1.f) : 0.f, 6, dt);
    {   // the sprint: only with Sprint held, from about run speed, fully in at its own speed (90 px/s)
        float want = cs >= 0 && in.sprinting && !in.crouch && !in.lockedOn ? std::clamp((sp - c.runPx * 0.8f) / std::max(1.f, c.sprintPx - c.runPx * 0.8f), 0.f, 1.f) : 0.f;
        s.wSprint = approach(s.wSprint, want, 5, dt);
    }
    float cyc = std::max(1.f, walkCyc + (runCyc - walkCyc) * s.wRun);
    if (s.wSprint > 0) cyc += (sprintCyc - cyc) * s.wSprint;
    s.phase = std::fmod(s.phase + sp * dt / cyc, 1.f);
    auto stride = [&](float& ph, int ci, float px) { if (ci >= 0) ph = std::fmod(ph + sp * dt / std::max(1.f, px * lenOf(m, ci)), 1.f); };   // (each loops whole at its own speed)
    stride(s.phaseCrouch, ccw, c.crouchPx); stride(s.phaseBack, cb, c.backPx); stride(s.phaseSide, csl >= 0 ? csl : csr, c.strafePx);
    s.tIdle += dt; if (c.guardJumps && in.lockedOn && s.shot == HeroShot::Land) s.tIdle = 0;   // (the stance goes on from its first frame: that is where the landing ends)
    int stW = -1, stR = -1;   // on stairs: the clip's place comes from his place on them, so every foot stands on its step
    {
        const bool same = s.wStair < 0.05f || (in.stair == s.stairKind && in.stairWay == s.stairWay);   // (another flight, turning round on them: out of the one clip first, then into the other)
        const bool on = same && in.stairs && in.stair && in.stairWay && in.onGround && !in.crouch && !in.lockedOn && !in.swim && !in.ledge && m.findClip(StairClips::name(in.stair, in.stairWay, false)) >= 0 && in.stairs->find(StairClips::name(in.stair, in.stairWay, false));
        const bool fresh = on && (s.wStair <= 0.01f || in.stair != s.stairKind || in.stairWay != s.stairWay);
        if (on) { s.stairKind = in.stair; s.stairWay = in.stairWay; s.stairU = in.stairU; } else s.stairU += sp * px * dt;   // (just off them: the stride goes on while it fades)
        s.wStair = approach(s.wStair, on ? 1.f : 0.f, 1 / 0.15f, dt);
        const std::string nw = StairClips::name(s.stairKind, s.stairWay, false), nr = StairClips::name(s.stairKind, s.stairWay, true);
        const StairClips::One* w = in.stairs && s.wStair > 0 ? in.stairs->find(nw) : nullptr, *r = in.stairs && s.wStair > 0 ? in.stairs->find(nr) : nullptr;
        if (w) stW = m.findClip(nw); if (r) stR = m.findClip(nr);
        if (stW >= 0) {
            if (stR >= 0) { const double mid = std::sqrt((double)w->speed * r->speed), v = sp * px; if (fresh && s.wStair < 0.2f) { s.stairJog = v > mid; s.wStairRun = s.stairJog ? 1.f : 0.f; } else if (v > mid) s.stairJog = true; else if (v < mid * 0.88) s.stairJog = false; } else s.stairJog = false;
            s.wStairRun = approach(s.wStairRun, s.stairJog ? 1.f : 0.f, 6, dt);
            const StairClips::One& g = s.stairJog ? *r : *w; const int treads = s.stairKind == 5 ? 1 : s.stairKind, skip = s.stairJog ? stairSkip(s.stairKind, in.sprinting && sp * px > r->speed * 1.1) : 1;
            auto step = [&](const StairClips::One& q, int off) { const float f = stairPhase(q, s.stairU + (double)off / treads, skip) * q.falls * 0.5f; return f - std::floor(f); };
            if (fresh || skip != s.stairSkip) {   // (the tread his foot is nearest to coming down on; what is still missing eases in)
                float best = 9; for (int o = 0, n = std::max(1, (int)std::lround(g.stride * treads * skip)); o < n; o++) { const float d = std::fabs(std::remainder(step(g, o) - s.phase, 1.f)); if (d < best - 1e-4f) { best = d; s.stairOff = o; } }
                s.stairSlip = fresh ? 0.f : std::remainder(s.stairRunPh - stairPhase(g, s.stairU + (double)s.stairOff / treads, skip), 1.f); s.stairSkip = skip;
            }
            auto wrap = [](float f) { return f - std::floor(f); };
            s.stairWalkPh = stairPhase(*w, s.stairU + (double)s.stairOff / treads); if (stR >= 0) s.stairRunPh = wrap(stairPhase(*r, s.stairU + (double)s.stairOff / treads, skip) + s.stairSlip); s.stairSlip *= std::exp(-dt / 0.1f);
            if (s.wStair > 0.5f) s.phase = step(g, s.stairOff);   // (his arms, and the stride he goes on with after them)
        }
    }
    // locked on: backwards and sideways have their own clips (otherwise he always faces where he goes)
    float wantB = 0, wantL = 0, wantR = 0;
    const bool eight = c.eight && in.lockedOn; const float eightPx = eight ? eightWays(c, s, in, sp, dt) : c.guardPx;
    s.wEight = approach(s.wEight, eight ? 1.f : 0.f, 8, dt); if (eight) s.phase8 = std::fmod(s.phase8 + sp * dt / std::max(1.f, eightPx * 0.75f), 1.f);   // (18 frames a stride, all of them)
    if (in.lockedOn && !eight && sp > 0.3f) {
        double a = std::atan2(in.side, in.fwd), co = std::cos(a), si = std::sin(a);
        if (cb >= 0) wantB = (float)std::max(0.0, -co);
        if (si > 0 && csr >= 0) wantR = (float)si; if (si < 0 && csl >= 0) wantL = (float)-si;
    }
    s.wBack = approach(s.wBack, wantB, 8, dt); s.wSideL = approach(s.wSideL, wantL, 8, dt); s.wSideR = approach(s.wSideR, wantR, 8, dt);
    s.wCrouch = approach(s.wCrouch, in.crouch && cci >= 0 ? 1.f : 0.f, 7, dt);
    float dirW = std::min(1.f, s.wBack + s.wSideL + s.wSideR), slowPx = (s.wBack * c.backPx + (s.wSideL + s.wSideR) * c.strafePx) / std::max(1e-3f, s.wBack + s.wSideL + s.wSideR);
    float refPx = c.walkPx + ((s.wBack + s.wSideL + s.wSideR > 0 ? slowPx : c.walkPx) - c.walkPx) * dirW;   // (backwards and sideways are slower clips: fully moving sooner)
    if (eight) refPx = eightPx;
    if (s.wCrouch > 0.5f) refPx = std::min(refPx, c.crouchPx);
    s.wMove = approach(s.wMove, std::clamp(sp / (refPx * 0.5f), 0.f, 1.f), 8, dt);
    s.tCrouch += dt;

    std::vector<double> p = ci >= 0 ? at(m, ci, s.tIdle, true) : m.pose(-1, 0);
    if (cw >= 0 || cr >= 0) {
        std::vector<double> mv = cw >= 0 ? at(m, cw, s.phase * lenOf(m, cw), true) : at(m, cr, s.phase * lenOf(m, cr), true);
        if (cr >= 0 && cw >= 0) mixPose(m, mv, at(m, cr, s.phase * lenOf(m, cr), true), s.wRun);
        if (s.wSprint > 0) mixPose(m, mv, at(m, cs, s.phase * lenOf(m, cs), true), s.wSprint);
        if (s.wStair > 0 && stW >= 0) {   // stairs: all of him; with a weapon out only his hips and legs, the rest is the weapon's own walk at the same foot
            std::vector<double> q = at(m, stW, s.stairWalkPh * lenOf(m, stW), true); if (stR >= 0) mixPose(m, q, at(m, stR, s.stairRunPh * lenOf(m, stR), true), s.wStairRun);
            int torso = -1; if (c.walk != HeroClips().walk) for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "torso") { torso = i; break; }
            for (size_t i = 0; i < m.parts.size() && i * 9 + 8 < mv.size(); i++) { bool up = false; if (torso >= 0) for (int k = (int)i, g = 0; k >= 0 && g < 64; k = m.parts[k].parentPart, g++) if (k == torso) { up = true; break; } if (!up) partMix(&mv[i * 9], &q[i * 9], s.wStair, m.parts[i].order); }
        }
        // backwards and sideways: their own strides (their own speeds)
        float sideK = 0;
        if (s.wBack > 0) mixPose(m, mv, at(m, cb, s.phaseBack * lenOf(m, cb), true), s.wBack);
        if (s.wSideL > 0) { mixPose(m, mv, at(m, csl, s.phaseSide * lenOf(m, csl), true), s.wSideL); sideK += s.wSideL; }
        if (s.wSideR > 0) { mixPose(m, mv, at(m, csr, s.phaseSide * lenOf(m, csr), true), s.wSideR); sideK += s.wSideR; }
        (void)sideK;
        if (s.wEight > 0 && c.eight) {
            const std::string* n8[8] = { &c.walkGuard, &c.walkFR, &c.strafeRight, &c.walkBR, &c.walkBack, &c.walkBL, &c.strafeLeft, &c.walkFL };
            std::vector<double> e; float sum = 0;
            for (int i = 0; i < 8; i++) if (s.w8[i] > 1e-3f) { int k8 = m.findClip(*n8[i]); if (k8 < 0) continue; sum += s.w8[i]; std::vector<double> q = at(m, k8, s.phase8 * lenOf(m, k8), true); if (e.empty()) e = q; else mixPose(m, e, q, s.w8[i] / sum); }
            if (!e.empty()) mixPose(m, mv, e, s.wEight);
        }
        mixPose(m, p, mv, s.wMove);
    }
    if (s.wCrouch > 0) {
        std::vector<double> cp = at(m, cci, s.tCrouch, true);
        if (ccw >= 0) mixPose(m, cp, at(m, ccw, s.phaseCrouch * lenOf(m, ccw), true), s.wMove);
        mixPose(m, p, cp, s.wCrouch);
    }
    if (s.wAir > 0 && (cjr >= 0 || cjf >= 0)) {
        std::vector<double> ap = cjr >= 0 ? at(m, cjr, s.air, true) : at(m, cjf, s.air, true);
        if (cjf >= 0 && cjr >= 0) mixPose(m, ap, at(m, cjf, s.air, true), s.wFall);
        const int cra = m.findClip(c.runJumpAir);
        if (s.runJump && cra >= 0) ap = at(m, cra, s.air, true);   // (a running jump: its own hang in the air, legs split)
        mixPose(m, p, ap, s.wAir);
    }

    // in deep water: treading / the breaststroke / the crawl on the surface, hovering / the breaststroke / the dolphin kick under it
    s.wSwim = approach(s.wSwim, in.swim ? 1.f : 0.f, 6, dt); s.wUnder = approach(s.wUnder, in.swim == 2 ? 1.f : 0.f, 3, dt);
    {
        float spx = (float)(std::sqrt(in.fwd * in.fwd + in.side * in.side + (in.swim == 2 ? in.vy * in.vy : 0)) / px);
        float slow = in.swim == 2 ? c.underPx : c.swimPx;
        s.wSwimMove = approach(s.wSwimMove, std::clamp(spx / (slow * 0.5f), 0.f, 1.f), 5, dt);
        s.wSwimFast = approach(s.wSwimFast, in.swimFast && spx > slow * 1.1f ? 1.f : 0.f, 4, dt);
        s.tSwim += dt;
    }
    if (s.wSwim > 0) {
        auto blend3 = [&](const std::string& idle, const std::string& slow, const std::string& fast) {
            int a = m.findClip(idle), b = m.findClip(slow), f = m.findClip(fast);
            std::vector<double> q = a >= 0 ? at(m, a, s.tSwim, true) : p;
            if (b >= 0) mixPose(m, q, at(m, b, s.tSwim, true), s.wSwimMove);
            if (f >= 0) mixPose(m, q, at(m, f, s.tSwim, true), s.wSwimFast * s.wSwimMove);
            return q;
        };
        std::vector<double> sw = blend3(c.swimIdle, c.swim, c.swimFast);
        if (s.wUnder > 0) mixPose(m, sw, blend3(c.underIdle, c.under, c.underFast), s.wUnder);
        mixPose(m, p, sw, s.wSwim);
    }
    if (s.diving && !in.swim && s.wAir > 0) { int cf = m.findClip(c.diveFall); if (cf >= 0) mixPose(m, p, at(m, cf, s.air, true), s.wAir); }   // (head-first in the air)

    // crouching down / standing up on the spot: their own clips (walking: just the blend)
    if (in.crouch != s.crouchPrev) {
        int ce = m.findClip(in.crouch ? c.crouchEnter : c.crouchExit);
        if (ce >= 0 && in.onGround && sp < 3 && (s.shot == HeroShot::None || s.shot == HeroShot::Land || s.shot == HeroShot::CrouchEnter || s.shot == HeroShot::CrouchExit)) {
            s.shot = in.crouch ? HeroShot::CrouchEnter : HeroShot::CrouchExit; s.shotClip = ce; s.shotT = 0;
        }
        s.crouchPrev = in.crouch;
    }

    // standing about (v34): out of breath he bends over; with nothing to do for a while he looks around or rolls his shoulders
    const bool still = in.onGround && !in.swim && !in.ledge && !in.crouch && !in.lockedOn && sp < 0.3f && s.over < 0 && s.wMove < 0.05f;
    s.tStill = still && in.relaxed && !in.anyInput && s.shot == HeroShot::None ? s.tStill + dt : 0;
    if (still && in.winded && in.relaxed && !in.anyInput && (s.shot == HeroShot::None || s.shot == HeroShot::IdleAct) && m.findClip(c.windedLoop) >= 0) { s.shotW = 0; if (!startShot(m, s, HeroShot::WindedEnter, c.windedEnter)) startShot(m, s, HeroShot::Winded, c.windedLoop); }
    else if (s.tStill >= c.idleAfter) { s.tStill = 0; startShot(m, s, HeroShot::IdleAct, s.idleActs++ % 3 == 1 ? c.idleShoulder : c.idleLook); }

    // a one-off clip over everything: the jump's wind-up, a landing, a roll, crouching, a turn, stopping, a stagger, lying and getting up, resting
    if (s.shot != HeroShot::None) {
        if (s.shot == HeroShot::Lying) {   // knocked down: he lies in knockdown's last pose until a key (or a moment) gets him up
            s.locked = true; s.shotT += dt;
            if ((in.anyInput && s.shotT > 0.2f) || s.shotT >= c.getUpAfter) { if (!startShot(m, s, HeroShot::GetUp, c.getUp)) { s.shot = HeroShot::None; s.shotClip = -1; } }
        }
        if (s.shot == HeroShot::Rest && !s.restWant) { if (!startShot(m, s, HeroShot::RestExit, c.restExit)) { s.shot = HeroShot::None; s.shotClip = -1; } }
    }
    if (s.shot != HeroShot::None) {
        float L = lenOf(m, s.shotClip), t0 = s.shotT;
        if (s.shot != HeroShot::Lying) s.shotT += dt * s.shotSpeed;
        bool ending = false, rootMotion = false, cutAtEnd = false; float exitAt = 1e9f;
        switch (s.shot) {
        case HeroShot::JumpStart:
            if (!s.pushed && s.shotT >= c.pushOff) { s.pushed = true; s.pushOffNow = true; }
            ending = s.shotT >= L || (s.pushed && s.wAir > 0.5f); break;
        case HeroShot::Land: ending = s.shotT >= L - 0.12f || (in.moveInput && s.shotT >= c.exitLand) || sp > c.walkPx * 0.8f || !in.onGround; break;   // (walking on cuts the landing short)
        case HeroShot::LandRun: ending = s.shotT >= L - 0.04f || !in.onGround || !in.moveInput; break;
        case HeroShot::LandHard: s.locked = s.shotT < c.exitHard; exitAt = c.exitHard; ending = s.shotT >= L - 0.08f || !in.onGround; break;
        case HeroShot::CrouchEnter: case HeroShot::CrouchExit:
            ending = s.shotT >= L - 0.08f || sp > c.crouchPx * 0.6f || (s.shot == HeroShot::CrouchEnter) != in.crouch; break;   // (walking off, or changing his mind: the blend takes over)
        case HeroShot::Roll: {
            bool back = s.rollDir == 2;
            float before = back ? heroBackstepDone(t0, L) : heroRollDone(t0, L), now = back ? heroBackstepDone(s.shotT, L) : heroRollDone(s.shotT, L);
            s.rolling = s.shotT < L; s.rollMove = (now - before) * (back ? c.stepPx : c.rollPx) * px;
            s.invulnerable = back ? s.shotT >= c.stepIFrom && s.shotT <= c.stepITo : s.shotT >= c.iFrom && s.shotT <= c.iTo;
            exitAt = back ? c.exitStep : c.exitRoll * L / (16 / 24.f);
            ending = s.shotT >= L - 0.1f; break; }
        case HeroShot::Turn: {   // turning on the spot: the clip turns his root; the game turns him by it (the root stays put in the pose)
            rootMotion = true; cutAtEnd = true; bool around = s.shotClip == m.findClip(c.turnAround);
            exitAt = around ? c.exitTurn180 : c.exitTurn; s.locked = s.shotT < exitAt; ending = s.shotT >= L; break; }
        case HeroShot::RunStop: rootMotion = true; cutAtEnd = true; ending = s.shotT >= L || in.moveInput; break;   // (braking: the clip carries him on 7 px)
        case HeroShot::Stagger: rootMotion = true; cutAtEnd = true; s.locked = true; ending = s.shotT >= L; break;
        case HeroShot::Knockdown: rootMotion = true; s.locked = true; s.invulnerable = s.shotT > L * 0.4f; break;   // (then lying: below, after its last root motion)
        case HeroShot::Lying: s.locked = true; s.invulnerable = true; break;
        case HeroShot::GetUp: rootMotion = true; cutAtEnd = true; exitAt = c.exitGetUp; s.locked = s.shotT < exitAt; s.invulnerable = s.shotT < exitAt * 0.6f; ending = s.shotT >= L; break;
        case HeroShot::RestEnter: s.locked = true; if (s.shotT >= L) { if (!startShot(m, s, HeroShot::Rest, c.restLoop)) s.shot = HeroShot::None; } break;
        case HeroShot::Rest: s.locked = true; break;
        case HeroShot::RestExit: exitAt = c.exitRest; s.locked = s.shotT < exitAt; ending = s.shotT >= L - 0.05f; break;
        case HeroShot::Use: exitAt = s.useLeave; s.locked = s.shotT < exitAt; ending = s.shotT >= L - 0.08f; break;
        case HeroShot::LedgeDrop: ending = s.shotT >= L; break;
        case HeroShot::Bonk: rootMotion = true; cutAtEnd = true; exitAt = c.exitBonk; s.locked = s.shotT < exitAt; ending = s.shotT >= L; break;   // (dazed: the keys wait until frame 30; it ends 8 px back)
        case HeroShot::DiveStart:
            if (!s.pushed && s.shotT >= c.diveLeaves) { s.pushed = true; s.pushOffNow = true; }
            s.locked = true; ending = s.shotT >= L || in.swim; break;
        case HeroShot::DiveEnter: case HeroShot::WaterLand: case HeroShot::SwimDown: case HeroShot::SwimUp: ending = s.shotT >= L - 0.05f; break;
        case HeroShot::IdleAct: ending = s.shotT >= L - 0.1f || in.anyInput || in.moveInput || !still || !in.relaxed; break;
        case HeroShot::WindedEnter: case HeroShot::Winded:
            if (in.anyInput || in.moveInput || !still || !in.relaxed) ending = true;   // (any key: straight out of it)
            else if (!in.winded && s.shot == HeroShot::Winded) startShot(m, s, HeroShot::WindedExit, c.windedExit);
            else if (s.shot == HeroShot::WindedEnter && s.shotT >= L) startShot(m, s, HeroShot::Winded, c.windedLoop);
            break;
        case HeroShot::WindedExit: ending = s.shotT >= L - 0.1f || in.anyInput || in.moveInput || !still; break;
        default: ending = true; break;
        }
        if (in.moveInput && s.shotT >= exitAt) ending = true;
        if (s.shot != HeroShot::None) {
            L = lenOf(m, s.shotClip);
            bool loop = s.shot == HeroShot::Rest || s.shot == HeroShot::Winded;
            float tt = s.shot == HeroShot::Lying ? L : s.shotT;
            std::vector<double> sp2 = at(m, s.shotClip, tt, loop);
            int r = heroRootPart(m);
            if (rootMotion && r >= 0 && (size_t)r * 9 + 5 < sp2.size()) {   // the root's move and turn this frame go to the game; the pose keeps the root where the clip starts
                std::vector<double> a = at(m, s.shotClip, std::min(t0, L), false), z = at(m, s.shotClip, 0, false); size_t q = (size_t)r * 9;
                std::vector<double> b = at(m, s.shotClip, std::min(s.shotT, L), false);
                s.rootX = b[q] - a[q]; s.rootZ = b[q + 2] - a[q + 2]; s.rootYaw = std::remainder(b[q + 4] - a[q + 4], 360.0);
                sp2[q] = z[q]; sp2[q + 2] = z[q + 2]; sp2[q + 4] = z[q + 4];
            }
            if (s.shot == HeroShot::Knockdown && s.shotT >= L) { s.shot = HeroShot::Lying; s.shotT = 0; mixPose(m, p, sp2, 1); }   // (down: he lies in its last pose)
            else if (cutAtEnd && ending && s.shotT >= L) { s.shot = HeroShot::None; s.shotClip = -1; s.shotW = 0; }   // (ends on idle: no fade, the root's offset is already his)
            else {
                s.shotW = approach(s.shotW, ending ? 0.f : 1.f, ending ? 9.f : 16.f, dt);
                if (s.shot == HeroShot::Knockdown || s.shot == HeroShot::Lying || s.shot == HeroShot::GetUp || s.shot == HeroShot::Stagger) s.shotW = std::max(s.shotW, ending ? s.shotW : 1.f);
                mixPose(m, p, sp2, s.shotW);
                if (ending && s.shotW <= 0) { s.shot = HeroShot::None; s.shotClip = -1; }
            }
        }
    } else s.shotW = 0;

    // a clip over his upper body (all of him standing still): a light hit, drinking
    if (s.over >= 0) {
        float L = lenOf(m, s.over), was = s.overT; s.overT += dt;
        if (s.overDrink && was < c.drinkAt && s.overT >= c.drinkAt) s.drinkNow = true;
        bool ending = s.overT >= L - 0.08f;
        s.overW = approach(s.overW, ending ? 0.f : 1.f, ending ? 10.f : 18.f, dt);
        std::vector<double> op = at(m, s.over, s.overT, false);
        int torso = -1; for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "torso") { torso = i; break; }
        double lower = s.overW * (1 - std::clamp(s.wMove * 1.5f, 0.f, 1.f));
        for (size_t i = 0; i < p.size() && i < op.size(); i += 9) {
            int part = (int)(i / 9); bool up = false;
            for (int q = part, g = 0; q >= 0 && g < 64; q = m.parts[q].parentPart, g++) if (q == torso) { up = true; break; }
            double w = up || torso < 0 ? s.overW : lower; if (w <= 0) continue;
            partMix(&p[i], &op[i], w, m.parts[part].order);
        }
        if (ending && s.overW <= 0) { s.over = -1; s.overDrink = false; }
    }

    // on a ledge: its clips alone (they are posed from the edge, so nothing else mixes in); after a climb, its last pose fades into the normal ones
    if (in.ledge) {
        if (in.ledge != s.ledgeMode) {
            if (!s.ledgeMode && in.ledge != 4 && s.lastPose.size() == p.size()) { s.ledgeEnd = s.lastPose; s.ledgeIn = 1; }
            s.ledgeMode = in.ledge; s.ledgeT = 0;
        }
        std::vector<double> before; if (s.ledgeIn > 0 && in.ledge != 4) before = in.ledge == 1 ? s.ledgeEnd : s.lastPose;
        s.ledgeT += dt; s.shot = HeroShot::None; s.shotClip = -1; s.shotW = 0; s.air = 0; s.wAir = 0;
        const int cg = m.findClip(c.ledgeGrab), ch = m.findClip(c.ledgeHang), cc = m.findClip(c.ledgeClimb);
        std::vector<double> lp;
        if (in.ledge == 4 && in.own && in.own->size() == p.size()) { s.ledgeEnd = *in.own; s.ledgeFade = 1; s.ledgeIn = 0; s.lastPose = *in.own; return *in.own; }
        if (in.ledge == 1) {
            float gl = cg >= 0 ? lenOf(m, cg) : 0.f;
            lp = cg >= 0 && s.ledgeT < gl ? at(m, cg, s.ledgeT, false) : ch >= 0 ? at(m, ch, s.ledgeT - gl, true) : p;
            int cm = in.shimmy < 0 ? m.findClip(c.shimmyLeft) : in.shimmy > 0 ? m.findClip(c.shimmyRight) : -1;   // (moving along the ledge: its own loop)
            if (cm >= 0 && s.ledgeT >= gl) lp = at(m, cm, s.ledgeT, true);
        } else {
            int cx = in.ledge == 3 ? m.findClip(c.waterExit) : cc;   // (3: climbing out of the water onto a bank)
            float L = cx >= 0 ? lenOf(m, cx) : 1.f;
            s.climbDone = std::min(1.f, s.ledgeT / L);
            if (in.ledge == 3 && in.moveInput && s.ledgeT >= c.exitWater) s.climbDone = 1;
            if (in.ledge == 2 && in.moveInput && s.ledgeT >= c.exitClimb) s.climbDone = 1;
            lp = cx >= 0 ? at(m, cx, s.ledgeT, false) : p;
            s.ledgeEnd = lp; s.ledgeFade = 1;
            if (int r = heroRootPart(m), i = m.findClip(c.idle); cx >= 0 && r >= 0 && i >= 0) {   // (posed from the edge: as seen from where he then stands)
                std::vector<double> stand = m.pose(i, 0), end = m.pose(cx, lenOf(m, cx)); for (size_t q = (size_t)r * 9; q < (size_t)r * 9 + 3; q++) s.ledgeEnd[q] += stand[q] - end[q];
            }
        }
        if (!before.empty() && before.size() == lp.size()) {   // (his posture only: where he hangs is the ledge's)
            for (size_t i = 0; i < lp.size(); i++) if (i % 9 < 3) before[i] = lp[i];
            mixPose(m, lp, before, in.ledge == 1 ? s.ledgeIn : std::exp(-dt / 0.04f)); s.ledgeIn = std::max(0.f, s.ledgeIn - dt / 0.12f);
        }
        s.lastPose = lp; return lp;
    }
    if (s.ledgeMode) { s.ledgeMode = 0; s.ledgeT = 0; }
    if (s.ledgeFade > 0 && s.ledgeEnd.size() == p.size()) {   // (only his hips' place counts, the other parts sit where the normal pose has them)
        std::vector<double> e = s.ledgeEnd; const int hips = heroRootPart(m); for (size_t i = 0; i < e.size(); i++) if (i % 9 < 3 && (int)(i / 9) != hips) e[i] = p[i];
        mixPose(m, p, e, s.ledgeFade); s.ledgeFade = std::max(0.f, s.ledgeFade - dt / 0.18f);
    }
    s.ledgeIn = 0; s.lastPose = p;
    return p;
}

HeroClips heroClipSet(const MeshModel& m, const HeroClips& base, const std::string& prefix, bool lockedOn) {
    HeroClips c = base;
    auto pick = [&](const std::string& n) { return !prefix.empty() && m.findClip(prefix + n) >= 0 ? prefix + n : n; };
    c.walkGuard = pick(c.walkGuard); c.walkFL = pick(c.walkFL); c.walkFR = pick(c.walkFR); c.walkBL = pick(c.walkBL); c.walkBR = pick(c.walkBR);
    c.eight = true; for (const std::string* n : { &c.walkGuard, &c.walkFL, &c.walkFR, &c.walkBL, &c.walkBR }) c.eight = c.eight && m.findClip(*n) >= 0;
    if (prefix.empty()) return c;
    std::string* names[] = { &c.idle, &c.walk, &c.run, &c.sprint, &c.walkBack, &c.strafeLeft, &c.strafeRight, &c.crouchIdle, &c.crouchWalk, &c.crouchEnter, &c.crouchExit,
                             &c.jumpStart, &c.jumpRise, &c.jumpFall, &c.jumpLand, &c.rollForward, &c.rollLeft, &c.rollRight, &c.dodgeBack,
                             &c.hitFront, &c.hitBack, &c.hitLeft, &c.hitRight };
    for (std::string* n : names) if (m.findClip(prefix + *n) >= 0) *n = prefix + *n;
    if (lockedOn) {
        std::string* jumps[] = { &c.jumpStart, &c.jumpRise, &c.jumpFall, &c.jumpLand }; const std::string* plain[] = { &base.jumpStart, &base.jumpRise, &base.jumpFall, &base.jumpLand };   // (v49: jumps out of the fighting stance)
        c.guardJumps = true; for (const std::string* n : plain) c.guardJumps = c.guardJumps && m.findClip(prefix + "guard_" + *n) >= 0;
        if (c.guardJumps) for (int i = 0; i < 4; i++) *jumps[i] = prefix + "guard_" + *plain[i];
        if (m.findClip(prefix + "guard") >= 0) c.idle = prefix + "guard"; else if (m.findClip("ss_guard") >= 0) c.idle = "ss_guard";
        if (m.findClip(prefix + "walk_guard") >= 0) c.walk = prefix + "walk_guard";
    }
    return c;
}
bool heroHasWeaponMoves(const MeshModel& m, const std::string& prefix) {
    return !prefix.empty() && ((m.findClip(prefix + "idle") >= 0 && m.findClip(prefix + "walk") >= 0 && m.findClip(prefix + "run") >= 0) || m.findClip(prefix + "guard") >= 0);   // (v27: staff, wand and bow have only their guard and its moves)
}
void heroPoseMix(const MeshModel& m, std::vector<double>& a, const std::vector<double>& b, float k) {
    if (a.size() != b.size()) { if (k >= 0.5f) a = b; return; }
    mixPose(m, a, b, k);
}

} // namespace mc
