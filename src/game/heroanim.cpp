// heroanim.cpp : ZS-Engine's hero animator (heroanim.h).
#include "heroanim.h"
#include <algorithm>
#include <cmath>

namespace mc {

float heroRollDone(float t, float length) {
    static const float px[20] = { 0, 0.09f, 0.7f, 2.27f, 5.09f, 9.27f, 14.7f, 21.09f, 28.0f, 34.91f, 41.3f, 46.73f, 50.91f, 53.73f, 55.3f, 55.91f, 56, 56, 56, 56 };
    if (length <= 0) return 1;
    float f = std::clamp(t / length, 0.f, 1.f) * 19; int i = std::min(18, (int)f); float k = f - i;
    return (px[i] + (px[i + 1] - px[i]) * k) / 56.f;
}

float heroBackstepDone(float t, float length) {
    static const float px[15] = { 0, 0, 0, 0, 3.22f, 7.38f, 12.0f, 16.62f, 20.78f, 24, 24, 24, 24, 24, 24 };
    if (length <= 0) return 1;
    float f = std::clamp(t / length, 0.f, 1.f) * 14; int i = std::min(13, (int)f); float k = f - i;
    return (px[i] + (px[i + 1] - px[i]) * k) / 24.f;
}

static float approach(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static void mix(std::vector<double>& a, const std::vector<double>& b, double w) {   // a toward b by w; turns the short way round
    if (w <= 0 || b.size() != a.size()) return;
    w = std::min(1.0, w);
    for (size_t i = 0; i < a.size(); i++) { double d = b[i] - a[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); a[i] += d * w; }
}
static float lenOf(const MeshModel& m, int c) { return c >= 0 && c < (int)m.clips.size() ? std::max(0.01f, m.clips[c].length) : 1.f; }
static std::vector<double> at(const MeshModel& m, int c, float t, bool loop) {
    float L = lenOf(m, c), tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::clamp(t, 0.f, L);
    return m.pose(c, tt);
}

bool heroJump(const MeshModel& m, const HeroClips& c, HeroState& s) {
    if (s.shot == HeroShot::Roll || s.shot == HeroShot::JumpStart || s.air > 0.1f) return false;
    int cj = m.findClip(c.jumpStart);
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

bool heroCanLedge(const MeshModel& m, const HeroClips& c) { return m.findClip(c.ledgeHang) >= 0 && m.findClip(c.ledgeClimb) >= 0; }

std::vector<double> heroPose(const MeshModel& m, const HeroClips& c, HeroState& s, const HeroInput& in) {
    const float dt = std::max(0.f, in.dt);
    const int ci = m.findClip(c.idle), cw = m.findClip(c.walk), cr = m.findClip(c.run), cs = m.findClip(c.sprint), cb = m.findClip(c.walkBack), csl = m.findClip(c.strafeLeft), csr = m.findClip(c.strafeRight);
    const int cci = m.findClip(c.crouchIdle), ccw = m.findClip(c.crouchWalk), cjr = m.findClip(c.jumpRise), cjf = m.findClip(c.jumpFall), cjl = m.findClip(c.jumpLand);
    s.rolling = false; s.invulnerable = false; s.rollMove = 0; s.climbDone = 0;
    const double px = std::max(1e-6, in.pxBlocks);
    const float sp = (float)(std::hypot(in.fwd, in.side) / px);   // speed in model pixels a second (as the clips count it)

    // in the air: rise while going up, fall after the top; coming down after a real fall plays the landing
    if (!in.onGround) s.air += dt;
    else {
        if (s.air > 0.25f && cjl >= 0 && s.shot != HeroShot::Roll) { s.shot = HeroShot::Land; s.shotClip = cjl; s.shotT = 0; }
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
    s.tIdle += dt;
    // locked on: backwards and sideways have their own clips (otherwise he always faces where he goes)
    float wantB = 0, wantL = 0, wantR = 0;
    if (in.lockedOn && sp > 0.3f) {
        double a = std::atan2(in.side, in.fwd), co = std::cos(a), si = std::sin(a);
        if (cb >= 0) wantB = (float)std::max(0.0, -co);
        if (si > 0 && csr >= 0) wantR = (float)si; if (si < 0 && csl >= 0) wantL = (float)-si;
    }
    s.wBack = approach(s.wBack, wantB, 8, dt); s.wSideL = approach(s.wSideL, wantL, 8, dt); s.wSideR = approach(s.wSideR, wantR, 8, dt);
    s.wCrouch = approach(s.wCrouch, in.crouch && cci >= 0 ? 1.f : 0.f, 7, dt);
    float dirW = std::min(1.f, s.wBack + s.wSideL + s.wSideR), slowPx = (s.wBack * c.backPx + (s.wSideL + s.wSideR) * c.strafePx) / std::max(1e-3f, s.wBack + s.wSideL + s.wSideR);
    float refPx = c.walkPx + ((s.wBack + s.wSideL + s.wSideR > 0 ? slowPx : c.walkPx) - c.walkPx) * dirW;   // (backwards and sideways are slower clips: fully moving sooner)
    if (s.wCrouch > 0.5f) refPx = std::min(refPx, c.crouchPx);
    s.wMove = approach(s.wMove, std::clamp(sp / (refPx * 0.5f), 0.f, 1.f), 8, dt);
    s.tCrouch += dt;

    std::vector<double> p = ci >= 0 ? at(m, ci, s.tIdle, true) : m.pose(-1, 0);
    if (cw >= 0 || cr >= 0) {
        std::vector<double> mv = cw >= 0 ? at(m, cw, s.phase * lenOf(m, cw), true) : at(m, cr, s.phase * lenOf(m, cr), true);
        if (cr >= 0 && cw >= 0) mix(mv, at(m, cr, s.phase * lenOf(m, cr), true), s.wRun);
        if (s.wSprint > 0) mix(mv, at(m, cs, s.phase * lenOf(m, cs), true), s.wSprint);
        // backwards and sideways: their own strides (their own speeds)
        float sideK = 0;
        if (s.wBack > 0) mix(mv, at(m, cb, s.phaseBack * lenOf(m, cb), true), s.wBack);
        if (s.wSideL > 0) { mix(mv, at(m, csl, s.phaseSide * lenOf(m, csl), true), s.wSideL); sideK += s.wSideL; }
        if (s.wSideR > 0) { mix(mv, at(m, csr, s.phaseSide * lenOf(m, csr), true), s.wSideR); sideK += s.wSideR; }
        (void)sideK;
        mix(p, mv, s.wMove);
    }
    if (s.wCrouch > 0) {
        std::vector<double> cp = at(m, cci, s.tCrouch, true);
        if (ccw >= 0) mix(cp, at(m, ccw, s.phaseCrouch * lenOf(m, ccw), true), s.wMove);
        mix(p, cp, s.wCrouch);
    }
    if (s.wAir > 0 && (cjr >= 0 || cjf >= 0)) {
        std::vector<double> ap = cjr >= 0 ? at(m, cjr, s.air, true) : at(m, cjf, s.air, true);
        if (cjf >= 0 && cjr >= 0) mix(ap, at(m, cjf, s.air, true), s.wFall);
        mix(p, ap, s.wAir);
    }

    // crouching down / standing up on the spot: their own clips (walking: just the blend)
    if (in.crouch != s.crouchPrev) {
        int ce = m.findClip(in.crouch ? c.crouchEnter : c.crouchExit);
        if (ce >= 0 && in.onGround && sp < 3 && (s.shot == HeroShot::None || s.shot == HeroShot::Land || s.shot == HeroShot::CrouchEnter || s.shot == HeroShot::CrouchExit)) {
            s.shot = in.crouch ? HeroShot::CrouchEnter : HeroShot::CrouchExit; s.shotClip = ce; s.shotT = 0;
        }
        s.crouchPrev = in.crouch;
    }

    // a one-off clip over everything: the jump's wind-up, the landing, a roll, crouching down or standing up
    if (s.shot != HeroShot::None) {
        float L = lenOf(m, s.shotClip);
        s.shotT += dt;
        bool ending = false;
        if (s.shot == HeroShot::JumpStart) {
            if (!s.pushed && s.shotT >= c.pushOff) { s.pushed = true; s.pushOffNow = true; }
            ending = s.shotT >= L || (s.pushed && s.wAir > 0.5f);
        } else if (s.shot == HeroShot::Land) {
            ending = s.shotT >= L - 0.12f || sp > c.walkPx * 0.8f || !in.onGround;   // (walking on cuts the landing short)
        } else if (s.shot == HeroShot::CrouchEnter || s.shot == HeroShot::CrouchExit) {
            ending = s.shotT >= L - 0.08f || sp > c.crouchPx * 0.6f || (s.shot == HeroShot::CrouchEnter) != in.crouch;   // (walking off, or changing his mind: the blend takes over)
        } else if (s.shot == HeroShot::Roll) {
            bool back = s.rollDir == 2;
            float before = back ? heroBackstepDone(s.shotT - dt, L) : heroRollDone(s.shotT - dt, L), now = back ? heroBackstepDone(s.shotT, L) : heroRollDone(s.shotT, L);
            s.rolling = s.shotT < L; s.rollMove = (now - before) * (back ? c.stepPx : c.rollPx) * px;
            s.invulnerable = back ? s.shotT >= c.stepIFrom && s.shotT <= c.stepITo : s.shotT >= c.iFrom && s.shotT <= c.iTo;
            ending = s.shotT >= L - 0.1f;
        }
        s.shotW = approach(s.shotW, ending ? 0.f : 1.f, ending ? 9.f : 16.f, dt);
        mix(p, at(m, s.shotClip, s.shotT, false), s.shotW);
        if (ending && s.shotW <= 0) { s.shot = HeroShot::None; s.shotClip = -1; }
    } else s.shotW = 0;

    // on a ledge: its clips alone (they are posed from the edge, so nothing else mixes in); after a climb, its last pose fades into the normal ones
    if (in.ledge) {
        if (in.ledge != s.ledgeMode) { s.ledgeMode = in.ledge; s.ledgeT = 0; }
        s.ledgeT += dt; s.shot = HeroShot::None; s.shotClip = -1; s.shotW = 0; s.air = 0; s.wAir = 0;
        const int cg = m.findClip(c.ledgeGrab), ch = m.findClip(c.ledgeHang), cc = m.findClip(c.ledgeClimb);
        std::vector<double> lp;
        if (in.ledge == 1) {
            float gl = cg >= 0 ? lenOf(m, cg) : 0.f;
            lp = cg >= 0 && s.ledgeT < gl ? at(m, cg, s.ledgeT, false) : ch >= 0 ? at(m, ch, s.ledgeT - gl, true) : p;
        } else {
            float L = cc >= 0 ? lenOf(m, cc) : 1.f;
            s.climbDone = std::min(1.f, s.ledgeT / L);
            lp = cc >= 0 ? at(m, cc, s.ledgeT, false) : p;
            s.ledgeEnd = lp; s.ledgeFade = 1;
        }
        return lp;
    }
    if (s.ledgeMode) { s.ledgeMode = 0; s.ledgeT = 0; }
    if (s.ledgeFade > 0 && s.ledgeEnd.size() == p.size()) {   // (his posture only: where the parts sit stays the normal pose's - the climb's end is posed 6 px back from the edge)
        std::vector<double> e = s.ledgeEnd; for (size_t i = 0; i < e.size(); i++) if (i % 9 < 3) e[i] = p[i];
        mix(p, e, s.ledgeFade); s.ledgeFade = std::max(0.f, s.ledgeFade - dt / 0.18f);
    }
    return p;
}

HeroClips heroClipSet(const MeshModel& m, const HeroClips& base, const std::string& prefix, bool lockedOn) {
    HeroClips c = base; if (prefix.empty()) return c;
    std::string* names[] = { &c.idle, &c.walk, &c.run, &c.sprint, &c.walkBack, &c.strafeLeft, &c.strafeRight, &c.crouchIdle, &c.crouchWalk, &c.crouchEnter, &c.crouchExit,
                             &c.jumpStart, &c.jumpRise, &c.jumpFall, &c.jumpLand, &c.rollForward, &c.rollLeft, &c.rollRight, &c.dodgeBack };
    for (std::string* n : names) if (m.findClip(prefix + *n) >= 0) *n = prefix + *n;
    if (lockedOn) {
        if (m.findClip(prefix + "guard") >= 0) c.idle = prefix + "guard"; else if (m.findClip("ss_guard") >= 0) c.idle = "ss_guard";
        if (m.findClip(prefix + "walk_guard") >= 0) c.walk = prefix + "walk_guard";
    }
    return c;
}
bool heroHasWeaponMoves(const MeshModel& m, const std::string& prefix) {
    return !prefix.empty() && m.findClip(prefix + "idle") >= 0 && m.findClip(prefix + "walk") >= 0 && m.findClip(prefix + "run") >= 0;
}
void heroPoseMix(std::vector<double>& a, const std::vector<double>& b, float k) {
    if (a.size() != b.size()) { if (k >= 0.5f) a = b; return; }
    for (size_t i = 0; i < a.size(); i++) {
        double d = b[i] - a[i]; int ch = (int)(i % 9);
        if (ch >= 3 && ch <= 5) d = std::remainder(d, 360.0);   // (a turn: the short way round)
        a[i] += d * k;
    }
}

} // namespace mc
