#pragma once
// cockpit.h : what moves in a mech's cockpit (E1, Lorey's E1-cockpit-movement): sticks, throttle, pedals and needles follow what he does,
// and the whole cabin takes the shaking while the pilot's eyes stay calm. No Windows code here.
// The cabin's own space: pixels (20 a metre), 0 0 0 is the pilot's eyes, front is -z, his left is +x (mirrored once when it came in).
#include "meshmodel.h"
#include <string>
#include <vector>

namespace mc {

struct Spring { double x = 0, v = 0; void step(double to, double hz, double damp, double dt); };   // hz: swings a second; damp 1: no overshoot
struct CockpitNow {   // what the mech does
    float go = 0, turn = 0, aimYaw = 0, aimPitch = 0, speed = 0, power = 0; bool braking = false, onSpot = false;   // go, turn: -1..1 (turn: + right); aim: how fast he aims, -1..1 (+ right, + up); speed: -1..1 of his fastest; power 0..1
};
struct Cockpit {
    Spring move[2], aim[2], lever, pedal[2], speed, power, off[3], turn[3];   // off: the cabin's shaking (pixels); turn: degrees about x, y, z
    float shake = 1;                                       // 0: none .. 1.5
    void step(const CockpitNow& n, double dt);
    void kick(V3 way, V3 degrees);                         // one push: the farthest it should get
    void event(const std::string& e, bool run, bool heavyGun);   // "step_l", "land", "gun_l" ...
    V3 shaken() const; V3 tilted() const;                  // the cabin now, never farther than 1.5 pixels
    void pose(const MeshModel& m, std::vector<double>& p) const;   // turns the parts of the cabin's model
};
// a point of the cabin (pixels) -> shaken
V3 cockpitPoint(const Cockpit& c, V3 p);
// the same shaking for a point of the world that is bolted to the cabin (his guns). eye: the pilot's eyes; way: where the cabin points (radians)
V3 cockpitWorld(const Cockpit& c, V3 eye, double way, V3 p);
// the pilot's hands onto the sticks, wherever they are now: reach gets both arms. cabinPose: the cabin's pose as Cockpit::pose left it
void pilotHands(const MeshModel& cabin, const std::vector<double>& cabinPose, const MeshModel& pilot, const std::vector<double>& pilotPose, std::vector<MeshReach>& reach);
// a flat face of the cabin's model that a picture goes on: its corners from the pilot's upper left, clockwise
struct CockpitScreen { bool on = false; V3 c[4]; };
// his window: half as wide as it is, its top and bottom, how far ahead; low: what the pilot sees down to over his dashboard
struct CockpitWindow { double half = 20.5, top = 10, bottom = -16, z = -29.5, low = -9.2; };
CockpitWindow cockpitWindow(const MeshModel& m);
CockpitScreen cockpitScreen(const MeshModel& m, const std::string& part);

} // namespace mc
