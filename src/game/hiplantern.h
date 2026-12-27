// hiplantern.h : a lantern hanging from the hero's hip by its handle, swinging as he moves (Lorey's numbers: 175 px/s2, damping 4 a second against the
// hip's own speed - against the world it would trail behind him like a kite). Kept off his legs. Plain C++, tested on Linux.
#pragma once
#include "bodyshape.h"
#include "meshmodel.h"
#include <vector>

namespace mc {

struct LanternSwing {
    bool hung = false; V3 p{ 0, 0, 0 }, v{ 0, 0, 0 }, was{ 0, 0, 0 }, hipV{ 0, 0, 0 };   // the weight's place and speed, the hip's place and speed a frame ago (blocks)
    void step(double dt, V3 hip, double len, double px, V3 side, const std::vector<BodyBox>& legs, double wide, double low = -1e18);   // low: no deeper than this (the floor, when he rolls); len: hip to weight; px: blocks a pixel; side: away from his leg; wide: half the lantern
    V3 up(V3 hip) const;                             // from the weight to the handle
};
V3 lanternPivot(const MeshModel& m);                 // its handle: the turning point in its file, else its middle just under the top (file units)
// the lantern as an object: its handle on the hip, hanging along `up`, turned like him
bool placeLantern(const MeshModel& m, V3 hip, V3 up, double yawDeg, double scale, WorldObject& out);

}
