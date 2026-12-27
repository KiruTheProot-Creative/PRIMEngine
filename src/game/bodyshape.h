// bodyshape.h : the hero's hitbox as his body really is this frame - a turned box round each part (head, torso, arms, legs) in the pose he is drawn in.
// What he touches goes by these. (Walking against the world keeps his plain upright box; lying in the water or on the ground, his head and feet need room too.)
#pragma once
#include "meshmodel.h"
#include "objects.h"
#include <vector>

namespace mc {

struct BodyBox { V3 c, x, y, z; int part = -1; };   // the middle, and from it to the middle of three sides (world, blocks)
// the boxes for a posed model drawn as `at`; parts with nothing to see have none
std::vector<BodyBox> bodyBoxes(const MeshModel& m, const std::vector<double>& pose, const std::vector<char>* ikOn, const std::vector<MeshReach>* reach, const WorldObject& at);
bool bodyBoxTouches(const BodyBox& b, const Box3& o);     // against an upright box
// a blade swept from last frame's line (a0-a1) to this one's (b0-b1) through the body: does it touch any of its boxes (grow: this much thicker all round)
bool bladeHitsBody(const std::vector<BodyBox>& body, V3 a0, V3 a1, V3 b0, V3 b1, double grow, V3* where = nullptr);
Box3 bodyBoxBounds(const BodyBox& b);                     // the upright box round it
// lying stretched out: how far he has to move so that his ends (head, feet) fit too, reached from his middle (half: the ends' half size)
V3 bodyRoom(const World& w, V3 mid, const std::vector<V3>& ends, double half);
// swimming into the rim of a gap (dir: flat, where he wants to go): how far up or down (at most `most`) he fits through (half: of his thickest part). false: he isn't held up, or there is no way
bool bodySlip(const World& w, V3 mid, const std::vector<V3>& ends, double half, V3 dir, double most, double& dy);

} // namespace mc
