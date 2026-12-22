// swallowed.cpp : see swallowed.h
#include "swallowed.h"
#include <algorithm>
#include <cmath>

namespace mc {

static int partOf(const MeshModel& m, const char* n) { for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == n) return i; return -1; }

std::vector<double> swallowedPose(const MeshModel& m, const NpcDef& n, const std::vector<double>& own) {
    int c = n.fear == NpcFear::Own ? -1 : m.findClip(n.fearClip); if (c >= 0) return m.pose(c, std::clamp(n.fearAt, 0.f, m.clips[c].length));
    auto still = [&]() { int i = m.findClip("idle"); return own.size() == m.parts.size() * 9 ? own : m.pose(i, 0); };
    if (n.fear == NpcFear::Own) return still();
    c = m.findClip(n.fear == NpcFear::Flinching ? "hit_front" : "run"); if (c < 0) return still();
    std::vector<double> p = m.pose(c, m.clips[c].length * (n.fear == NpcFear::Flinching ? 0.35f : 0.3f));
    if (n.fear == NpcFear::LookingBack) {   // running, and looking over the shoulder at what is coming
        if (int t = partOf(m, "torso"); t >= 0) p[(size_t)t * 9 + 4] += 22;
        if (int h = partOf(m, "head"); h >= 0) p[(size_t)h * 9 + 4] += 58;
    }
    return p;
}

std::vector<double> swallowedStep(Swallowed& s, const MeshModel& m, double dt) {
    static const char* BONES[] = { "head", "head", "l_hand", "r_hand", "l_lower_arm", "r_lower_arm", "l_upper_arm", "r_upper_arm", "torso" };
    s.t += dt; std::vector<double> p = s.pose; if (p.size() != m.parts.size() * 9) return p;
    if (s.t < 0.1 && s.from.size() == p.size()) for (size_t i = 0; i < m.parts.size(); i++) partMix(&p[i * 9], &s.from[i * 9], 1 - s.t / 0.1, m.parts[i].order);   // (caught: in a blink)
    if (int t = partOf(m, "torso"); t >= 0) for (int k = 0; k < 3; k++) p[(size_t)t * 9 + 3 + k] += s.lean[k];
    if (int h = partOf(m, "head"); h >= 0) p[(size_t)h * 9 + 5] += s.tilt;
    s.wait -= dt;
    if (s.wait <= 0) {
        s.wait = s.rand01() < 0.4 ? 0.05 + 0.12 * s.rand01() : 0.35 + 2.6 * s.rand01() * s.rand01();   // (often a second one right after, then nothing for a while)
        for (Swallowed::Jerk& j : s.jerk) if (j.left <= 0) {
            j.part = partOf(m, BONES[(int)(s.rand01() * 9) % 9]); const bool body = j.part >= 0 && m.parts[j.part].name == "torso";
            for (double& a : j.turn) a = (s.rand01() < 0.5 ? -1 : 1) * (4 + 20 * s.rand01()) * (body ? 0.3 : 1);
            j.left = 0.035 + 0.09 * s.rand01(); break;
        }
    }
    for (Swallowed::Jerk& j : s.jerk) if (j.left > 0) { j.left -= dt; if (j.part >= 0) for (int k = 0; k < 3; k++) p[(size_t)j.part * 9 + 3 + k] += j.turn[k]; }   // (there at once, and back at once)
    return p;
}

bool swallowedCreep(Swallowed& s, bool seen, V3 pos, V3 toKeeper, double turnNeeded, double dt, V3& step, double& turn) {
    step = { 0, 0, 0 }; turn = 0; if (seen) { s.unseen = 0; s.again = 0; return false; }
    s.unseen += dt; s.again -= dt; if (s.unseen < 1.1 || s.again > 0) return false;
    s.again = 4 + 6 * s.rand01(); if (s.rand01() < 0.25) return false;   // (not every time: he can't be sure)
    toKeeper.y = 0; const double l = std::sqrt(toKeeper.x * toKeeper.x + toKeeper.z * toKeeper.z), w = s.rand01();
    if (w < 0.45 && l > 2.4) {
        V3 st = toKeeper * ((0.2 + 0.35 * s.rand01()) / l), h = pos + st - s.home; if (h.x * h.x + h.z * h.z < 16) { step = st; turn = std::clamp(turnNeeded, -12.0, 12.0); return true; }
    }
    if (w < 0.75 && std::fabs(turnNeeded) > 6) { turn = std::clamp(turnNeeded, -38.0, 38.0); return true; }
    for (double& a : s.lean) a = -7 + 14 * s.rand01(); s.tilt = -16 + 32 * s.rand01(); return true;
}

} // namespace mc
