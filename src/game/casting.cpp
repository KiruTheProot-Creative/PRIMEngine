// casting.cpp : see casting.h
#include "casting.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const char* kAnims[] = { "none", "bolt", "summon", "hold" };
static const char* kAnimLabels[] = { "None (it just happens)", "Bolt (sent forward)", "Summon (both hands to the ground)", "Hold (the arm stretched: telekinesis)" };
const char* castAnimName(CastAnim a) { int k = (int)a; return k >= 0 && k < (int)CastAnim::Count ? kAnims[k] : "none"; }
const char* castAnimLabel(CastAnim a) { int k = (int)a; return k >= 0 && k < (int)CastAnim::Count ? kAnimLabels[k] : ""; }

static float approachC(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static float lenC(const MeshModel& m, const std::string& n) { int c = m.findClip(n); return c >= 0 ? std::max(0.01f, m.clips[c].length) : 0.f; }
static std::vector<double> atC(const MeshModel& m, const std::string& n, float t, bool loop) {
    int c = m.findClip(n); if (c < 0) return {};
    float L = std::max(0.01f, m.clips[c].length), tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::clamp(t, 0.f, L);
    return m.pose(c, tt);
}
std::string castClip(const MeshModel& m, const std::string& name, bool left) {
    if (left && m.findClip(name + "_l") >= 0) return name + "_l";
    return m.findClip(name) >= 0 ? name : std::string();
}
void castReady(CastState& s, const CastClips& c) { s.readyT = c.readyFor; s.tReady = 0; }
void castCancel(CastState& s) { s.stage = CastState::Idle; s.t = 0; }

bool castStart(const MeshModel& m, const CastClips& c, CastState& s, CastAnim a, bool left) {
    if (s.busy()) return false;
    std::string first = a == CastAnim::Bolt ? c.boltWindup : a == CastAnim::Summon ? c.sumWindup : a == CastAnim::Hold ? c.tkStart : std::string();
    if (first.empty() || castClip(m, first, left).empty()) return false;
    s.anim = a; s.left = left; s.t = 0; s.stage = a == CastAnim::Hold ? CastState::TkStart : CastState::Windup; s.readyT = 0;
    return true;
}

// the parts the cast moves: his upper body (from the torso down its chain); with a weapon in the other hand only the torso, the head and the casting arm
static std::vector<float> castMask(const MeshModel& m, bool left, bool weaponOther) {
    std::vector<float> w(m.parts.size(), 0.f); int torso = -1;
    for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "torso") { torso = i; break; }
    if (torso < 0) { std::fill(w.begin(), w.end(), 1.f); return w; }
    const std::string side = left ? "l_" : "r_";
    for (int i = 0; i < (int)m.parts.size(); i++) {
        bool under = false; for (int q = i, g = 0; q >= 0 && g < 64; q = m.parts[q].parentPart, g++) if (q == torso) { under = true; break; }
        if (!under) continue;
        if (!weaponOther) { w[i] = 1; continue; }
        const std::string& n = m.parts[i].name;
        bool head = false; for (int q = i, g = 0; q >= 0 && g < 64; q = m.parts[q].parentPart, g++) if (m.parts[q].name == "head") { head = true; break; }
        if (i == torso || head || n.rfind(side, 0) == 0) w[i] = 1;
    }
    return w;
}

void castUpdate(const MeshModel& m, const CastClips& c, CastState& s, const CastInput& in, std::vector<double>& pose) {
    const float dt = std::max(0.f, in.dt); s.fire = false;
    auto clip = [&](const std::string& n) { return castClip(m, n, s.left); };
    // the stages: windup -> release (fires) -> recover; or tk start (fires at its end) -> hold -> end
    s.t += dt;
    for (int guard = 0; guard < 4 && s.stage != CastState::Idle; guard++) {
        if (s.stage == CastState::Windup) {
            float L = lenC(m, clip(s.anim == CastAnim::Bolt ? c.boltWindup : c.sumWindup)); if (s.t < L) break;
            s.t -= L; s.stage = CastState::Release;
        } else if (s.stage == CastState::Release) {
            float at = s.anim == CastAnim::Bolt ? c.boltAt : c.summonAt, L = lenC(m, clip(s.anim == CastAnim::Bolt ? c.boltRelease : c.sumRelease));
            if (s.t - dt < at && s.t >= at) s.fire = true;
            if (s.t < L) break;
            if (L < at && s.t - dt < at) s.fire = true;   // (a release shorter than its spell frame: it still goes)
            s.t -= L; s.stage = CastState::Recover;
        } else if (s.stage == CastState::Recover) {
            float L = lenC(m, clip(s.anim == CastAnim::Bolt ? c.boltRecover : c.sumRecover)); if (s.t < L) break;
            s.stage = CastState::Idle; s.t = 0;
        } else if (s.stage == CastState::TkStart) {
            float L = lenC(m, clip(c.tkStart)); if (s.t < L) break;
            s.t -= L; s.stage = CastState::TkHold; s.fire = true;
        } else if (s.stage == CastState::TkHold) {
            if (s.t < c.holdFor) break;
            s.t -= c.holdFor; s.stage = CastState::TkEnd;
        } else if (s.stage == CastState::TkEnd) {
            float L = lenC(m, clip(c.tkEnd)); if (s.t < L) break;
            s.stage = CastState::Idle; s.t = 0;
        }
    }
    // the poses
    std::vector<double> act;
    switch (s.stage) {
        case CastState::Windup: act = atC(m, clip(s.anim == CastAnim::Bolt ? c.boltWindup : c.sumWindup), s.t, false); break;
        case CastState::Release: act = atC(m, clip(s.anim == CastAnim::Bolt ? c.boltRelease : c.sumRelease), s.t, false); break;
        case CastState::Recover: act = atC(m, clip(s.anim == CastAnim::Bolt ? c.boltRecover : c.sumRecover), s.t, false); break;
        case CastState::TkStart: act = atC(m, clip(c.tkStart), s.t, false); break;
        case CastState::TkHold: {
            act = atC(m, clip(c.tkHold), s.t, true);
            float p = in.pitchDeg; std::string other = clip(p >= 0 ? c.tkUp : c.tkDown); float k = std::clamp(std::fabs(p) / (p >= 0 ? c.upDeg : c.downDeg), 0.f, 1.f);
            if (!other.empty() && k > 0 && !act.empty()) { std::vector<double> o = atC(m, other, s.t, true); for (size_t i = 0; i < act.size() && i < o.size(); i++) { double d = o[i] - act[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); act[i] += d * k; } }
            break; }
        case CastState::TkEnd: act = atC(m, clip(c.tkEnd), s.t, false); break;
        default: break;
    }
    bool acting = !act.empty() && act.size() == pose.size();
    s.wAct = approachC(s.wAct, acting ? 1.f : 0.f, acting ? 16.f : 7.f, dt);
    if (acting) s.last = act;
    // cast_ready: the readied spell in the cupped hand, a while after the wheel
    s.readyT = std::max(0.f, s.readyT - dt); s.tReady += dt;
    std::string rc = clip(c.ready);
    s.wReady = approachC(s.wReady, s.readyT > 0 && !rc.empty() && !s.busy() ? 1.f : 0.f, 5, dt);
    std::vector<float> mask = castMask(m, s.left, in.weaponOther);
    const float mv = std::clamp(in.moving, 0.f, 1.f);
    auto lay = [&](const std::vector<double>& b, float w) {
        if (w <= 0 || b.size() != pose.size()) return;
        for (size_t i = 0; i < pose.size(); i++) {
            float mw = (size_t)(i / 9) < mask.size() ? mask[i / 9] : 0.f;
            double ww = w * (mw > 0 ? 1.0 : (in.weaponOther ? 0.0 : 1.0 - mv)); if (ww <= 0) continue;   // (standing still with free hands: all of him)
            double d = b[i] - pose[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); pose[i] += d * std::min(1.0, ww);
        }
    };
    if (s.wReady > 0 && !rc.empty()) { std::vector<double> rp = atC(m, rc, s.tReady, true); std::vector<float> keep = mask; mask = castMask(m, s.left, true); lay(rp, s.wReady * 0.85f); mask = keep; }   // (only the arm, the head, the torso: a gentle cup)
    if (s.wAct > 0) lay(s.last, s.wAct);
}

}
