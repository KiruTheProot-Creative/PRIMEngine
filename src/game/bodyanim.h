#pragma once
// The player's own body in first person: an imported model with moving parts (legs, torso, arms, head), animated from how she moves -
// standing, walking, running (blended by speed), falling, landing - plus poses made here for what the model has no animation for:
// the jump (legs tucked) and morphing into / out of the ball (curling up). Plain C++ (tested on Linux).
#include "meshmodel.h"
#include <string>
#include <vector>

namespace mc {

struct BodyClips { std::string idle = "idle", walk = "walk", run = "run", fall = "fall", land = "land", look = "look"; };

struct BodyInput {
    double fwdSpeed = 0, sideSpeed = 0;   // along where she faces / to her right (blocks a second)
    double vy = 0; bool onGround = true;
    double walkSpeed = 4.32, runSpeed = 5.61;
    float morph = 0;                      // 0 standing .. 1 curled up into the ball (morphing in or out)
    float dt = 0;
};
struct BodyState {
    float tIdle = 0, tWalk = 0, tRun = 0, tFall = 0, tLand = -1, tLook = -1;
    float wWalk = 0, wRun = 0, wAir = 0, wJump = 0, wLand = 0;
    float air = 0, still = 0;             // how long in the air, standing still
    bool jumping = false;                 // went up from the ground (not just walked off a ledge)
};

// what the camera leaves out (head, shoulders, arms, hand, cannon): by name - "" or names listed: those; none listed: picked by their names
std::vector<bool> bodyHiddenParts(const MeshModel& m, const std::vector<std::string>& hide);
bool bodyPartAutoHidden(const std::string& name);
// this frame's pose (9 numbers a part, as MeshModel::pose); moves the state on by in.dt
std::vector<double> bodyPose(const MeshModel& m, const BodyClips& c, BodyState& s, const BodyInput& in);
// the poses made here, laid over any pose: the jump's tucked legs (k 0..1), curling into the ball (k 0..1)
void bodyTuck(const MeshModel& m, std::vector<double>& pose, float k);
void bodyCurl(const MeshModel& m, std::vector<double>& pose, float k);
// the corners with the hidden parts folded away to nothing (for the camera's own view)
void bodyHide(const MeshModel& m, std::vector<MeshVert>& v, const std::vector<bool>& hidden);

} // namespace mc
