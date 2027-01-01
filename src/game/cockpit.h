#pragma once
// cockpit.h : what moves in a mech's cockpit (E1, Lorey's E1-cockpit-movement): sticks, throttle, pedals and needles follow what he does,
// and the whole cabin takes the shaking while the pilot's eyes stay calm. No Windows code here.
// The cabin's own space: pixels (20 a metre), 0 0 0 is the pilot's eyes, front is -z, his left is +x (mirrored once when it came in).
#include "meshmodel.h"
#include <map>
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
    void pose(const MeshModel& m, std::vector<double>& p, bool started = false) const;   // turns the parts of the cabin's model. started: p already has the key turned and the handle pulled (out of its clip)
};
// a point of the cabin (pixels) -> shaken
V3 cockpitPoint(const Cockpit& c, V3 p);
// the same shaking for a point of the world that is bolted to the cabin (his guns). eye: the pilot's eyes; way: where the cabin points (radians)
V3 cockpitWorld(const Cockpit& c, V3 eye, double way, V3 p);
// the pilot's hands onto the sticks, wherever they are now: reach gets both arms. cabinPose: the cabin's pose as Cockpit::pose left it
// weight: how much the left and the right one hold on (nullptr: both)
void pilotHands(const MeshModel& cabin, const std::vector<double>& cabinPose, const MeshModel& pilot, const std::vector<double>& pilotPose, std::vector<MeshReach>& reach, const double* weight = nullptr);
// the cockpit's own clips (Lorey's cockpit_clips .json): when what happens, where he looks, when a hand is off its stick
struct CockpitClip { float seconds = 1, freeL[2] = { -1, -1 }, freeR[2] = { -1, -1 }; std::vector<std::pair<float, std::string>> events; std::vector<V3> look;   // look: second, degrees to the left, up
    V3 lookAt(float t) const; double hold(int hand, float t) const; };   // hand 0 left, 1 right: 1 on the stick .. 0 off it
struct CockpitClips { std::map<std::string, CockpitClip> by; std::map<std::string, std::vector<std::string>> sounds; std::vector<std::string> models; struct Spot { V3 at; double r = 1; }; std::map<std::string, Spot> spots; bool parse(const std::string& text); const CockpitClip* find(const std::string& n) const { auto i = by.find(n); return i == by.end() ? nullptr : &i->second; } };
// spots: where a lamp or a screen sits that is no part of its own ("glow" in the .json: name, x, y, z, how far its corners are from there; as in Blockbench)
std::vector<size_t> spotTriangles(const MeshModel& m, const CockpitClips::Spot& s);   // each one's first index
// what is lit in there: the lamps (0 dark, 1 red, 2 amber, 3 green), the light under the roof, the screens (weapons, mech, heat)
struct CockpitLights { int lamps = 3; float lightTo = 1, light = 1, screenTo[3] = { 1, 1, 1 }, screen[3] = { 1, 1, 1 }; void off(); void event(const std::string& e); void step(double dt); };
// a flat face of the cabin's model that a picture goes on: its corners from the pilot's upper left, clockwise
struct CockpitScreen { bool on = false; V3 c[4]; };
// his window: half as wide as it is, its top and bottom, how far ahead; low: what the pilot sees down to over his dashboard
struct CockpitWindow { double half = 20.5, top = 10, bottom = -16, z = -29.5, low = -9.2; };
CockpitWindow cockpitWindow(const MeshModel& m);
CockpitScreen cockpitScreen(const MeshModel& m, const std::string& part, const CockpitClips::Spot* spot = nullptr);

} // namespace mc
