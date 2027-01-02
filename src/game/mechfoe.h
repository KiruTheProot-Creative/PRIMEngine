#pragma once
// mechfoe.h : a mech as a target and as an opponent (E1): the boxes a shot meets and which damage zone each belongs to, and what steers an
// enemy mech. He stands calm until he is hit; from then on he turns, aims, walks and fires, and keeps an eye on his own heat. No Windows code here.
#include "mech.h"

namespace mc {

// ---------------------------------------------------------------- where he can be hit
struct MechBody {                                        // his parts' boxes in the world, as he stands now
    struct Box { V3 c, x, y, z; int zone = -1; }; std::vector<Box> boxes; V3 mid{ 0, 0, 0 }; double round = 0;   // x, y, z: from the middle to three sides; round: a ball with all of them in it
    void make(const Mech& a, const MechDef& d, const MechRig& rig, const MechBook& book, const MeshModel* const gun[2]);
    bool ray(V3 from, V3 dir, double far1, double& t, int& zone, V3* n = nullptr) const;   // the nearest thing of him on that way (dir: one long)
    std::vector<double> near1(V3 p, size_t zones) const;  // how far each zone is from a point (0: inside it)
};
bool mechApart(V3& feet, double r, double tall, V3 other, double r2, double tall2);   // two mechs don't stand in each other: moves the first one out. True: they touched

// ---------------------------------------------------------------- what flies off him
struct MechPiece {                                       // a part that was shot off: it tumbles, bounces, comes to lie flat. In the world; verts is the caller's business (points turned about c, then moved)
    V3 c{ 0, 0, 0 }, half{ 1, 1, 1 }, pos{ 0, 0, 0 }, vel{ 0, 0, 0 }, spin{ 0, 0, 0 }; V3 ax{ 1, 0, 0 }, ay{ 0, 1, 0 }, az{ 0, 0, 1 }; bool lies = false; float t = 0; int hits = 0;   // c: its middle when it broke off; pos: where that is now; half: its box then; ax, ay, az: how it is turned since; spin: radians a second
    V3 at(V3 p) const { const V3 q = p - c; return pos + ax * q.x + ay * q.y + az * q.z; } double low() const;   // low: how far its lowest corner is below its middle
    void step(double dt, const std::function<bool(V3 from, V3 dir, double far1, V3& on, V3& n)>& hit);
};

// ---------------------------------------------------------------- what steers him
struct MechSenses { V3 target{ 0, 0, 0 }, targetVel{ 0, 0, 0 }; bool sees = false, targetUp = true; };   // target: the middle of whom he fights
struct MechBrain {
    bool engaged = false, resting = false; bool armed = true; float backT = 0; float react = 0, seen = 0, unseen = 0, walkT = 0, burst = 0, aside = 0, t = 0; int way = 1; bool walking = false; V3 last{ 0, 0, 0 }; uint32_t seed = 1;
    void engage(V3 from);                                // somebody hit him (from: where the shot came from)
    MechOrders think(const Mech& self, const MechDef& d, const MechBook& book, double k, const MechSenses& s, double dt);   // k: how big he is (1: the first one)
    void rammed() { backT = 1.5f; }                      // he ran into somebody: a few steps back, then again
    double wobble() const { return 1.5 + 3.0 / (1 + seen * 0.4); }   // degrees he aims beside it: less the longer he sees him
};

} // namespace mc
