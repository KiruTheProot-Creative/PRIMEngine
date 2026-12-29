#pragma once
// headlook.h : the hero's head. Locked on, his face stays on the enemy whatever his body does (as far as a neck goes); else it follows the camera a little.
#include "meshmodel.h"

namespace mc {

struct HeadLook {   // (degrees; to his left or right of where his body faces, up positive)
    double camYaw = 0, camPitch = 0;       // the camera's part, on top of what his clip does
    double foeYaw = 0, foePitch = 0, foe = 0;   // where the enemy is, and how much that counts (0..1)
    double on = 0;                         // how much of all this shows (0 while a clip needs his head: a roll, a finisher, resting)
};
struct HeadWant { bool allowed = true, foe = false; double foeYaw = 0, foePitch = 0; double camYaw = 0, camPitch = 0, follow = 0.5; };   // camYaw: the camera's way from his body's; follow: how much of it (0..1)
void headLook(const MeshModel& m, std::vector<double>& pose, HeadLook& s, const HeadWant& w, double bodyTurn, double dt);
bool headFaces(const MeshModel& m, const std::vector<double>& pose, double bodyTurn, double& yaw, double& pitch);   // where his face points now, from where his body does (false: no head)

} // namespace mc
