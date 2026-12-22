// ledge.h : ledges the hero can grab - a wall in front of him whose top edge is near his head, with room to stand on top.
// The hero hangs from the edge (his hands on it, his body below it), then climbs up or lets go. Plain C++, tested on Linux.
#pragma once
#include "../world/world.h"

namespace mc {

struct LedgeReach {
    double above = 0.35;      // the edge may be this far above the top of his head (blocks) - his hands reach up a little
    double below = 0.6;       // ... or this far below it (he is already a little past it)
    double reach = 0.55;      // how far in front of his body the wall may be (blocks, past his half width)
    double standBack = 0.34;  // where he stands after climbing: this far back from the edge (blocks; the climb clip's 6 px)
    bool hang = true;         // there must be room to hang below it, in front of the wall (false: a ladder is there)
};

struct LedgeSpot {
    bool found = false;
    V3 edge{ 0, 0, 0 };       // the ledge's top front edge, in front of him (the ledge clips' origin)
    V3 normal{ 0, 0, 1 };     // out of the wall, toward him (flat)
    double yaw = 0;           // facing the wall (radians, the player's yaw: forward = (sin, 0, cos))
    V3 hangFeet{ 0, 0, 0 };   // where his feet are while he hangs (his body below the edge, in front of the wall)
    V3 topFeet{ 0, 0, 0 };    // where he stands after climbing up
};

// a ledge in direction dir (flat) from a hero standing at feet with this size; none: found = false
LedgeSpot findLedge(const World& w, V3 feet, V3 dir, double halfW, double height, const LedgeReach& r = LedgeReach{});

} // namespace mc
