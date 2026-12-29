// headlook.cpp : see headlook.h
#include "headlook.h"
#include "npcmove.h"
#include <algorithm>
#include <cmath>

namespace mc {

static const double PI = 3.14159265358979;
static int headPart(const MeshModel& m) { for (int i = 0; i < (int)m.parts.size(); i++) if (m.parts[i].name == "head") return i; return -1; }

bool headFaces(const MeshModel& m, const std::vector<double>& pose, double turn, double& yaw, double& pitch) {
    const int h = headPart(m); if (h < 0) return false; const double b = -turn * PI / 180; const V3 j = m.jointRest(h);
    const std::vector<V3> c = m.partCarry(pose, h, { j, j + V3{ std::sin(b), 0, std::cos(b) } * 8.0 }); if (c.size() < 2) return false;
    const V3 d = c[1] - c[0]; yaw = std::remainder(std::atan2(d.x, d.z) * 180 / PI + turn, 360.0); pitch = std::atan2(d.y, std::hypot(d.x, d.z)) * 180 / PI; return true;
}

void headLook(const MeshModel& m, std::vector<double>& pose, HeadLook& s, const HeadWant& w, double turn, double dt) {
    const int h = headPart(m); if (h < 0 || (size_t)h * 9 + 8 >= pose.size()) return;
    auto ease = [&](double& v, double to, double tau) { v += (to - v) * (1 - std::exp(-dt / tau)); };
    ease(s.on, w.allowed ? 1 : 0, w.allowed ? 0.15 : 0.06);
    const double cy = std::remainder(w.camYaw, 360.0), behind = std::clamp((150 - std::fabs(cy)) / 50, 0.0, 1.0);   // (the camera looks at his face: he looks ahead, he doesn't wring his neck)
    ease(s.camYaw, std::clamp(cy, -70.0, 70.0) * w.follow * behind, 0.16); ease(s.camPitch, std::clamp(w.camPitch, -40.0, 40.0) * w.follow * behind, 0.16);
    if (w.foe) { const double fy = std::clamp(std::remainder(w.foeYaw, 360.0), -75.0, 75.0), fp = std::clamp(w.foePitch, -40.0, 40.0); if (s.foe < 0.02) { s.foeYaw = fy; s.foePitch = fp; } ease(s.foeYaw, fy, 0.07); ease(s.foePitch, fp, 0.07); }
    ease(s.foe, w.foe ? 1 : 0, 0.1);
    if (s.on < 0.005) return;
    double y = s.camYaw * (1 - s.foe), p = s.camPitch * (1 - s.foe);
    if (s.foe > 0.005) {   // his chest leans and turns with every swing: measured each frame, so that his face stays put
        std::vector<double> q = pose; double ty = 0, tp = 0, far = 1;
        for (int k = 0; k < 4; k++) { double hy, hp; if (!headFaces(m, q, turn, hy, hp)) break; const double dy = std::remainder(s.foeYaw - hy, 360.0), dp = s.foePitch - hp; if (!k) far = std::clamp((150 - std::fabs(dy)) / 50, 0.0, 1.0);   // (a move that spins him right round: his head goes with it while his back is to the enemy)
            ty = std::clamp(ty + dy, -85.0, 85.0); tp = std::clamp(tp + dp, -50.0, 50.0); q = pose; headTurn(&q[(size_t)h * 9], ty, tp, turn); }
        y += ty * s.foe * far; p += tp * s.foe * far;
    }
    headTurn(&pose[(size_t)h * 9], y * s.on, p * s.on, turn);
}

} // namespace mc
