#pragma once
// Physics: objects that tumble - they fall, tip over, roll, bounce, slide, stack, float, and are pushed by shots, bombs and Samus.
// Rigid bodies made of boxes (the model's own collision boxes), against the blocks and each other. Plain C++ (tested on Linux).
#include "game.h"
#include <functional>
#include <vector>

namespace mc {

struct Quat { double w = 1, x = 0, y = 0, z = 0; };
Quat quatNormalize(Quat q);
Quat quatMul(const Quat& a, const Quat& b);
V3 quatRotate(const Quat& q, V3 v);
V3 quatUnrotate(const Quat& q, V3 v);                 // the inverse turn
Quat quatFromAxes(V3 ax, V3 ay, V3 az);               // a turn whose own x, y, z are these (unit, at right angles)
void quatAxes(const Quat& q, V3& ax, V3& ay, V3& az);
// the yaw / pitch / roll (degrees) an object is drawn with (turnAxes) for these axes
void axesToTurn(V3 ax, V3 ay, V3 az, double& yaw, double& pitch, double& roll);

struct RigidBody {
    V3 pos{ 0, 0, 0 }, vel{ 0, 0, 0 }, angVel{ 0, 0, 0 };   // its middle (centre of mass), how fast it goes, how fast it turns (radians a second, world axes)
    Quat q;
    double invMass = 1; V3 invI{ 1, 1, 1 };            // 1 / weight; 1 / how hard it is to turn, about its own axes
    float bounce = 0.2f, friction = 0.6f;
    int water = 0;                                     // in water: 0 sinks (slowed), 1 floats
    std::vector<Box3> boxes;                           // its shape: boxes around its middle (its own axes)
    std::vector<V3> pts;                               // points on them that touch things (its own axes)
    V3 half{ 0.5, 0.5, 0.5 };                          // half its size (all the boxes together)
    bool asleep = false; float still = 0, check = 0;   // asleep: still (until something wakes it); how long it has been nearly still
    float impact = 0; V3 impactAt{ 0, 0, 0 };          // the hardest hit since the game last looked (speed into the surface), and where
    bool wet = false;                                  // some of it in a liquid
};
// a body from its boxes (in its own model's space; scale: its size) and its weight: its middle is the boxes' middle (returned: where that is in the model's space)
RigidBody makeBody(const std::vector<Box3>& modelBoxes, double scale, double mass, V3& middleInModel);

struct PhysWorld {
    std::function<bool(int, int, int)> solid;          // a block you can't go through
    std::function<int(V3)> liquid;                     // 0 none, 1 water, 2 lava (may be empty)
    std::vector<Box3> boxes;                           // other solid things that don't move (placed objects): boxes in the world
    V3 gravity{ 0, -20, 0 };
};
void physImpulse(RigidBody& b, V3 at, V3 J);           // a push J (weight x speed) at a world point: it moves and turns, and wakes up
void physStep(std::vector<RigidBody*>& bodies, const PhysWorld& w, double dt);   // one small step for all of them
bool physInside(const RigidBody& b, V3 p);             // a world point inside its boxes

} // namespace mc
