// swallowed.h : NPCs the dark has taken: a frozen moment of fear, single bones that jerk and snap back, and small moves only while nobody looks.
#pragma once
#include "meshmodel.h"
#include "npcs.h"
#include <cstdint>
#include <vector>

namespace mc {

struct Swallowed {
    bool on = false; double t = 0;                 // for how long
    std::vector<double> pose, from;                // the moment they are held in; the pose they were caught in (it snaps over)
    struct Jerk { int part = -1; double turn[3] = { 0, 0, 0 }, left = 0; } jerk[3];
    double wait = 0.4, unseen = 0, again = 0;      // until the next jerk; nobody has looked for this long; ... and moved this long ago
    double lean[3] = { 0, 0, 0 }; double tilt = 0; // how the body leans, the head tilts (changed only unseen)
    V3 home{ 0, 0, 0 }; uint32_t rng = 1;
    double rand01() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng & 0xFFFFFF) / 16777216.0; }
};

// their frozen pose: the clip and moment picked for them, else a default for how they were caught (own: what they were doing)
std::vector<double> swallowedPose(const MeshModel& m, const NpcDef& n, const std::vector<double>& own);
// a frame: the pose with its lean, tilt and jerks (irregular, never smooth)
std::vector<double> swallowedStep(Swallowed& s, const MeshModel& m, double dt);
// only while nobody looks, now and then: a small step (returned, blocks) or turn (degrees) toward the keeper, or another lean. toKeeper: from them to him;
// turnNeeded: how far they would have to turn to face him. False: nothing this frame
bool swallowedCreep(Swallowed& s, bool seen, V3 pos, V3 toKeeper, double turnNeeded, double dt, V3& step, double& turn);

} // namespace mc
