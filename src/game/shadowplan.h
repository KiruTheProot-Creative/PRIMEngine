#pragma once
// Lamp shadow maps: which ones get drawn this frame, within the frame's budget (map sides). Plain C++ (tested on Linux).
// First the ones that have never been baked (nearest first), then the ones whose blocks changed, then the ones with something
// moving near them - so lamps near a platform or an enemy can never starve the rest of their first bake.
#include <vector>

namespace mc {

struct LshNeed { int faces = 6; bool baked = true; bool changed = false; bool moving = false; bool lastLook = false; };   // in order, nearest first
struct LshPlan { bool render = false; bool bake = false; };
std::vector<LshPlan> planLampShadows(const std::vector<LshNeed>& needs, int budget, bool loading);   // loading: the world stands still - only bakes

} // namespace mc
