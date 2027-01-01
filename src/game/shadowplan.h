#pragma once
// Lamp shadow maps: which ones get drawn this frame, within the frame's budget (map sides). Plain C++ (tested on Linux).
// First the ones that have never been baked (nearest first), then the ones whose blocks changed, then the ones with something
// moving near them (the nearest every frame, the others by how long they have waited) - so lamps near a platform or an enemy can never starve the rest of their first bake.
#include "../core/math.h"
#include <cstdint>
#include <vector>

namespace mc {

// where a box of lamp blocks' shadow view stands. Set into a ceiling or a wall: 0.1 in front of its open side (true). From its middle the blocks
// round it throw a shadow at a flat angle that isn't there: a dark band along every corner far from it, with a line of light in the corner itself,
// where that shadow ran out. Free on two opposite sides (a post, a lamp in the open): its middle (false). shut: a full, solid block
template <class Shut> bool lampView(I3 lo, I3 hi, Shut shut, V3& eye) {
    const int a[3] = { lo.x, lo.y, lo.z }, b[3] = { hi.x, hi.y, hi.z }; double at[3]; int open[3] = { 0, 0, 0 }; bool both = false;
    for (int side = 0; side < 6; side++) {
        const int ax = side / 2; int p[3] = { a[0], a[1], a[2] }, q[3] = { b[0], b[1], b[2] }; p[ax] = q[ax] = side & 1 ? a[ax] - 1 : b[ax] + 1;
        bool closed = true; for (int y = p[1]; y <= q[1] && closed; y++) for (int z = p[2]; z <= q[2] && closed; z++) for (int x = p[0]; x <= q[0] && closed; x++) closed = shut(x, y, z);
        if (!closed) { both |= open[ax] != 0; open[ax] = side & 1 ? -1 : 1; }
    }
    for (int k = 0; k < 3; k++) at[k] = (a[k] + b[k] + 1) * 0.5; eye = V3{ at[0], at[1], at[2] }; if (both || (!open[0] && !open[1] && !open[2])) return false;
    for (int k = 0; k < 3; k++) if (open[k]) at[k] = open[k] > 0 ? b[k] + 1.1 : a[k] - 0.1; eye = V3{ at[0], at[1], at[2] }; return true;
}
struct LshNeed { int faces = 6; bool baked = true; bool changed = false; bool moving = false; bool lastLook = false; int waited = 0; };   // in order, nearest first
struct LshPlan { bool render = false; bool bake = false; };
// a box of lamp blocks (lo..hi, both in it): which of its six sides (+x -x +y -y +z -z: bits 1 2 4 8 16 32) have no block within `reach` in
// front of them, as wide as the light's first `reach` blocks can go. A spot beyond such a side has a clear way for that long
template <class Solid> int lampClearSides(I3 lo, I3 hi, Solid solid, int reach = 3) {
    int bits = 0; const int a[3] = { lo.x, lo.y, lo.z }, b[3] = { hi.x, hi.y, hi.z };
    for (int side = 0; side < 6; side++) {
        const int ax = side / 2; int p[3] = { a[0] - reach, a[1] - reach, a[2] - reach }, q[3] = { b[0] + reach, b[1] + reach, b[2] + reach }; if (side & 1) { p[ax] = a[ax] - reach; q[ax] = a[ax] - 1; } else { p[ax] = b[ax] + 1; q[ax] = b[ax] + reach; }
        bool open = true; for (int y = p[1]; y <= q[1] && open; y++) for (int z = p[2]; z <= q[2] && open; z++) for (int x = p[0]; x <= q[0] && open; x++) open = !solid(x, y, z);
        if (open) bits |= 1 << side;
    }
    return bits;
}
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
