#pragma once
// Lamp shadow maps: which ones get drawn this frame, within the frame's budget (map sides). Plain C++ (tested on Linux).
// First the ones that have never been baked (nearest first), then the ones whose blocks changed, then the ones with something
// moving near them (the nearest every frame, the others by how long they have waited) - so lamps near a platform or an enemy can never starve the rest of their first bake.
#include <cstdint>
#include <vector>

namespace mc {

struct LshNeed { int faces = 6; bool baked = true; bool changed = false; bool moving = false; bool lastLook = false; int waited = 0; };   // in order, nearest first
struct LshPlan { bool render = false; bool bake = false; };
std::vector<LshPlan> planLampShadows(const std::vector<LshNeed>& needs, int budget, bool loading);   // loading: the world stands still - only bakes

// the maps' slots: a lamp that has one keeps it; a new one takes an empty slot (else the one whose lamp has been gone longest).
// A baked map whose lamp went dark a moment (a flickering lamp) is held a little while (by a clock that runs while loading too);
// one never baked is not held - there is nothing to keep.
struct LshSlot { uint64_t key = 0; bool valid = false, staticOk = false, hadMover = false, live = false; double seen = 0; int waited = 0; };   // live: its lamp is in use this frame
std::vector<int> assignLampSlots(std::vector<LshSlot>& slots, const std::vector<uint64_t>& wanted, double now, double hold = 1.5);   // wanted: the lamps' keys, most important first; returns each one's slot (-1 none)
void lampShadowProgress(const std::vector<LshSlot>& slots, int& done, int& all);   // for the loading screen: the slots in use, and how many are baked

// The sun's maps while the sun (or you) moves: drawn anew a slice a frame into a spare map, then put in place - one map at a time.
struct SunMapState { bool ok = false; double off = 0, moved = 0, reach = 10, texel = 0.01; };   // off: the sun's turn since it was drawn (radians); moved: how far you went since (blocks)
double sunMapNeed(const SunMapState& m);             // 1 and more: worth drawing again (a shadow would shift by half a map pixel, or you left its middle)
int sunMapNext(const std::vector<SunMapState>& maps);   // the one that needs it most (-1: none)
double sunMapReach(double wanted, int renderDistance, int chunk);   // no farther than there are blocks that could throw a shadow

} // namespace mc
