// loadzone.h : loading zones - a doorway full of black that leads to another map. He runs in, melts into it, the picture goes black, the other
// map loads, and he walks out of the zone there. A zone's front is where the black spills out: he runs in there and comes out there.
#pragma once
#include "objects.h"
#include <string>
#include <vector>

namespace mc {

V3 zoneFront(const WorldObject& o);                 // which way its front looks (flat)
V3 zoneLocal(const WorldObject& o, V3 p);           // a place as the zone sees it: x sideways, y up from its bottom, z toward its front (0: its middle)
bool zoneEntered(const WorldObject& o, V3 feet);    // he has stepped into the black (a little way past its side)
V3 zoneWayIn(const WorldObject& o, V3 feet);        // which way he keeps running: on into it, from the side he came
bool zoneDeep(const WorldObject& o, V3 feet, V3 way);   // far enough in: he can stop (nobody sees him)
V3 zoneDoorstep(const WorldObject& o);              // coming out: just in front of the black ...
V3 zoneOut(const WorldObject& o);                   // ... to here, clear of what spills out (also where he comes back to)
double zoneSight(const WorldObject& o, V3 from, V3 dir, double len);   // how far one gets that way before the black starts (len: it isn't in the way, or one is inside)

// which object he comes out at: the one called `target`; none given: the zone there that leads back to where he came from (fromWorld,
// fromName - the way back may leave its own target open too). self: the zone he went into, if it is the same map (0: another map). -1: none
int zoneArrive(const std::vector<WorldObject>& objs, const std::string& target, const std::string& fromWorld, const std::string& fromName, uint32_t self);

// one trip
struct ZoneRun {
    enum Stage { None = 0, In = 1, Away = 2, Out = 3 };   // running in while it goes black; black (the other map loads); the picture back, walking out
    int stage = None; double t = 0; uint32_t id = 0, shrine = 0; std::string world, target, fromWorld, fromName;
    V3 way{ 0, 0, 0 }, to{ 0, 0, 0 }; bool walk = false, fast = false, arrived = false; float black = 0, blackFrom = 1;
    void step(double dt, bool loading);             // the clock and the black; Away begins once it is all black, Out once he has arrived and nothing loads
    bool leaves() const { return stage == Away && !arrived; }
};
constexpr double kZoneBlackFrom = 0.45, kZoneBlackBy = 1.3, kZoneAway = 1.45, kZoneBack = 1.1, kZoneWalk = 2.2;   // (seconds)

} // namespace mc
