// archery.cpp : see archery.h
#include "archery.h"
#include <algorithm>
#include <cmath>

namespace mc {

static float approachB(float v, float to, float rate, float dt) { float d = to - v, s = rate * dt; return std::fabs(d) <= s ? to : v + (d > 0 ? s : -s); }
static float lenB(const MeshModel& m, int c) { return c >= 0 && c < (int)m.clips.size() ? std::max(0.01f, m.clips[c].length) : 0.f; }
static std::vector<double> atB(const MeshModel& m, int c, float t, bool loop) {
    float L = std::max(0.01f, lenB(m, c)), tt = loop ? std::fmod(std::fmod(t, L) + L, L) : std::clamp(t, 0.f, L);
    return m.pose(c, tt);
}
static void mixB(std::vector<double>& a, const std::vector<double>& b, double wUpper, double wLower, const std::vector<char>& upper) {
    if (b.size() != a.size()) return;
    for (size_t i = 0; i < a.size(); i++) {
        double w = std::min(1.0, (size_t)(i / 9) < upper.size() && upper[i / 9] ? wUpper : wLower); if (w <= 0) continue;
        double d = b[i] - a[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); a[i] += d * w;
    }
}
int bowTorso(const MeshModel& m) {
    for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "torso") return i;
    for (const char* n : { "torso", "chest", "spine" }) for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name.find(n) != std::string::npos) return i;
    return -1;
}
static std::vector<char> upperB(const MeshModel& m) {
    std::vector<char> up(m.parts.size(), 0); int torso = bowTorso(m); if (torso < 0) return up;
    for (int i = 0; i < (int)m.parts.size(); i++) for (int p = i, g = 0; p >= 0 && g < 64; p = m.parts[p].parentPart, g++) if (p == torso) { up[i] = 1; break; }
    return up;
}

bool bowHasClips(const MeshModel& m, const BowClips& c) { return m.findClip(c.draw) >= 0 && m.findClip(c.aim) >= 0 && m.findClip(c.release) >= 0; }
void bowCancel(BowState& s) { if (s.stage == BowState::Draw || s.stage == BowState::Aim || s.stage == BowState::Nock || s.stage == BowState::LetDown) { s.stage = BowState::Idle; s.t = 0; s.held = 0; } }

void bowUpdate(const MeshModel& m, const BowClips& c, BowState& s, const BowInput& in, std::vector<double>& pose) {
    const float dt = std::max(0.f, in.dt);
    bool press = in.attack && (!s.attackPrev || (in.armed && !s.armedPrev)); s.attackPrev = in.attack; s.armedPrev = in.armed;
    s.loosed = false; s.started = false;
    const int cDraw = m.findClip(c.draw), cQuick = m.findClip(c.quick), cAim = m.findClip(c.aim), cUp = m.findClip(c.up), cDown = m.findClip(c.down),
              cRel = m.findClip(c.release), cRec = m.findClip(c.recover), cIdle = m.findClip(c.idle),
              cNock = m.findClip(c.nock), cDrawG = m.findClip(c.drawGuard), cLet = m.findClip(c.letDown);
    auto drawClip = [&]() { return s.quick ? cQuick : s.fromGuard && cDrawG >= 0 ? cDrawG : cDraw; };
    if (!in.armed || !bowHasClips(m, c)) { s.stage = BowState::Idle; s.t = 0; }
    else {
        if (press && in.canShoot && (s.stage == BowState::Idle || (s.stage == BowState::Recover && s.t > 0.12f))) {   // a draw (again during the recover: the quick one)
            s.quick = s.stage == BowState::Recover && cQuick >= 0; s.stage = BowState::Draw; s.t = 0; s.held = 0; s.letGo = false; s.started = true; s.fromGuard = !s.quick && in.guard;
        }
        if (press && in.canShoot && s.stage == BowState::Release && cNock >= 0 && cDrawG >= 0) s.again = true;
        if (in.letDown && s.stage == BowState::Aim && cLet >= 0) { s.stage = BowState::LetDown; s.t = 0; s.held = 0; }
        s.t += dt;
        for (int guard = 0; guard < 4; guard++) {
            if (s.stage == BowState::Draw) {
                if (!in.attack) s.letGo = true;
                float L = lenB(m, drawClip()); if (s.t < L) break;
                s.t -= L; if (s.letGo) { s.stage = BowState::Release; s.loosed = true; s.power = s.quick ? 0.75f : 0.6f; } else { s.stage = BowState::Aim; s.held = 0; }
            } else if (s.stage == BowState::Aim) {
                s.held += dt; if (in.attack) break;
                s.stage = BowState::Release; s.t = 0; s.loosed = true; s.power = std::clamp(0.6f + 0.4f * s.held / std::max(0.05f, c.fullDraw), 0.6f, 1.f);
            } else if (s.stage == BowState::Release) {
                float L = lenB(m, cRel); if (s.t < L) break; s.t -= L;
                if (s.again) { s.again = false; s.stage = BowState::Nock; s.letGo = false; } else s.stage = cRec >= 0 ? BowState::Recover : BowState::Idle;
            } else if (s.stage == BowState::Recover) {
                float L = lenB(m, cRec); if (s.t < L) break; s.stage = BowState::Idle; s.t = 0;
            } else if (s.stage == BowState::Nock) {   // (the next arrow, then straight to full draw)
                float L = lenB(m, cNock); if (s.t < L) break; s.t -= L; s.stage = BowState::Draw; s.held = 0; s.quick = false; s.fromGuard = true; s.letGo = false; s.started = true;
            } else if (s.stage == BowState::LetDown) {
                float L = lenB(m, cLet); if (s.t < L) break; s.stage = BowState::Idle; s.t = 0;
            } else break;
        }
    }
    // the poses: bow_idle while it is out (his upper body while he walks), the shot over it, the aim's pitch on top
    const std::vector<char> up = upperB(m); const float mv = std::clamp(in.moving, 0.f, 1.f);
    std::vector<double> out = pose;
    s.wIdle = approachB(s.wIdle, in.armed && cIdle >= 0 && !in.idleOff ? 1.f : 0.f, 6, dt);
    if (s.wIdle > 0 && cIdle >= 0) { s.tIdle += dt; mixB(out, atB(m, cIdle, s.tIdle, true), s.wIdle, s.wIdle * (1 - mv), up); }
    std::vector<double> act; float pitchW = 0;
    switch (s.stage) {
        case BowState::Draw: act = atB(m, drawClip(), s.t, false); pitchW = std::clamp(s.t / std::max(0.01f, lenB(m, drawClip())), 0.f, 1.f); break;
        case BowState::Nock: act = atB(m, cNock, s.t, false); pitchW = 1 - std::clamp(s.t / std::max(0.01f, lenB(m, cNock)), 0.f, 1.f); break;
        case BowState::LetDown: act = atB(m, cLet, s.t, false); pitchW = 1 - std::clamp(s.t / std::max(0.01f, lenB(m, cLet)), 0.f, 1.f); break;
        case BowState::Aim: act = atB(m, cAim, s.held, true); pitchW = 1; break;
        case BowState::Release: act = atB(m, cRel, s.t, false); pitchW = 1; break;
        case BowState::Recover: act = atB(m, cRec, s.t, false); pitchW = 1 - std::clamp(s.t / std::max(0.01f, lenB(m, cRec)), 0.f, 1.f); break;
        default: break;
    }
    if (!act.empty() && cAim >= 0 && pitchW > 0) {   // (the aim's pitch: the difference between bow_aim and its up / down copies, on the shot's own pose)
        float p = in.pitchDeg; int other = p >= 0 ? cUp : cDown; float k = std::clamp(std::fabs(p) / (p >= 0 ? c.upDeg : c.downDeg), 0.f, 1.f) * pitchW;
        if (other >= 0 && k > 0) {
            std::vector<double> a0 = atB(m, cAim, 0, true), a1 = atB(m, other, 0, true);
            for (size_t i = 0; i < act.size() && i < a0.size() && i < a1.size(); i++) if ((size_t)(i / 9) < up.size() && up[i / 9]) {
                double d = a1[i] - a0[i]; if (i % 9 >= 3 && i % 9 < 6) d = std::remainder(d, 360.0); act[i] += d * k;
            }
        }
    }
    bool acting = !act.empty();
    s.wAct = approachB(s.wAct, acting ? 1.f : 0.f, acting ? 16.f : 7.f, dt);
    if (acting) s.last = act;
    if (s.wAct > 0 && s.last.size() == out.size()) mixB(out, s.last, s.wAct, s.wAct * (1 - mv), up);
    // the twist: his upper body turned to the aim (only while the bow is up)
    s.wTwist = approachB(s.wTwist, s.stage == BowState::Draw || s.stage == BowState::Aim || s.stage == BowState::Release ? 1.f : 0.f, 8, dt);
    int torso = bowTorso(m);
    if (torso >= 0 && s.wTwist > 0 && (size_t)torso * 9 + 4 < out.size()) out[(size_t)torso * 9 + 4] += std::clamp(in.twistDeg, -60.f, 60.f) * s.wTwist;
    pose = out;
}

bool arrowStep(Arrow& a, float dt, float gravity, const std::function<bool(V3, V3, V3&)>& solid) {
    a.age += dt;
    if (a.stuck) return false;
    a.vel.y -= gravity * dt;
    V3 to = a.pos + a.vel * dt, hit;
    if (solid && solid(a.pos, to, hit)) { a.pos = hit; a.stuck = true; return true; }
    a.pos = to;
    return false;
}

}
