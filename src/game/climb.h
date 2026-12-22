// climb.h : climbing ladders and walls (Lorey's v34 clips): getting on from below, in the air or over the top edge, moving, sliding,
// leaping up a wall, and off again at the bottom or up onto the ledge. His hands and feet stay where they took hold. Plain C++, tested on Linux.
#pragma once
#include "../world/world.h"
#include "ledge.h"
#include "meshmodel.h"
#include "objects.h"
#include <string>
#include <vector>

namespace mc {

struct ClimbSize { double px = 1.8 / 32, halfW = 0.3, height = 1.8; };   // one model pixel in blocks; his body

struct ClimbSpot {
    int kind = 0;             // 0 nothing to climb, 1 a ladder, 2 a wall of climbable blocks
    V3 normal{ 0, 0, 1 };     // out of it, toward him (flat)
    double yaw = 0;           // facing it
    V3 feet{ 0, 0, 0 };       // where he is on it (the climbing clips' origin), at the height asked for
};
// what he can climb in direction dir from feet (as high as he stands there): a ladder first, else a climbable wall
ClimbSpot findClimb(const World& w, V3 feet, V3 dir, const ClimbSize& z, double reach = 0.3);

struct ClimbInput {
    double up = 0, side = 0;  // -1..1: up and down; to his right (facing the wall)
    bool jump = false;        // pressed: a leap up a wall; pointing down (or on a ladder): off, away from it
    bool letGo = false;       // pressed: he lets go
    bool fast = false;        // held: faster; down a ladder: he slides
    bool canLeap = true;      // (enough stamina)
    double dt = 0;
};
enum class ClimbEvent { None, Off, LetGo, JumpOff, Ledge };   // Off: he stands on the ground; Ledge: at the top, hanging from `ledge`

struct Climber {
    enum Stage { None, Enter, On, Leap, ToLedge, Exit, OverEdge, FromLedge };
    Stage stage = None; int kind = 0;
    V3 normal{ 0, 0, 1 }, feet{ 0, 0, 0 }; double yaw = 0;
    V3 drawAt{ 0, 0, 0 }; double drawYaw = 0;     // where the model's origin goes this frame (over an edge: the edge)
    std::vector<double> pose;                      // this frame's
    bool leapt = false;                            // a leap started this frame (its stamina)
    LedgeSpot ledge;
    std::string leap;                              // the leap's clip (up, or to a side)

    std::string clip; float clipT = 0; double t = 0, len = 0;
    double zeroY = 0, cycle = 0, sideCycle = 0; int last = 1;   // where the clips' loops are: by the way he has come, so his hands meet the holds
    V3 from{ 0, 0, 0 }, to{ 0, 0, 0 }; double fromYaw = 0;
    std::vector<double> fadeFrom; float fade = 0; bool fadePostureOnly = false;
    struct Hold { bool on = false; V3 at{ 0, 0, 0 }; double w = 0; } hold[4];   // left hand, right hand, left foot, right foot
    bool on() const { return stage != None; }
};

bool climbHasClips(const MeshModel& m, int kind);                       // the model can climb a ladder (1) / a wall (2)
bool climbPlanted(const std::string& clip, int limb, float t);          // that hand or foot holds on, at this moment of the clip
void climbStart(Climber& c, const World& w, const MeshModel& m, const ClimbSpot& s, V3 feet, bool onGround, const std::vector<double>& posture, const ClimbSize& z);
// standing on top, facing out over the edge with something to climb below it
bool findClimbDown(const World& w, V3 feet, V3 dir, const ClimbSize& z, ClimbSpot& s, LedgeSpot& l);
void climbStartDown(Climber& c, const MeshModel& m, const ClimbSpot& s, const LedgeSpot& l, V3 feet, double yaw, const std::vector<double>& posture);
ClimbEvent climbStep(Climber& c, const World& w, const MeshModel& m, const ClimbInput& in, const ClimbSize& z);
// his hands and feet on their holds: how the limbs reach, for the model drawn as `at`
void climbReach(Climber& c, const World& w, const MeshModel& m, const WorldObject& at, const std::vector<char>* ikOn, double dt, const ClimbSize& z, std::vector<MeshReach>& out);

} // namespace mc
