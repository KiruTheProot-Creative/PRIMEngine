#pragma once
// The forest tool: paints trees onto the land (logs and leaves of any blocks), several kinds mixed, with presets. Plain C++ (tested on Linux).
#include "game.h"
#include <cstdint>
#include <string>
#include <vector>

namespace mc {

enum class TreeKind { Round, Pine, Slim, Giant, Bush, Dead, Twisted, COUNT };
struct TreeKindInfo { const char* name; const char* help; };
const TreeKindInfo& treeKindInfo(TreeKind k);

struct ForestSettings {
    std::string name = "Mixed woods";              // (as a preset)
    std::string logBlock = "log", leavesBlock = "leaves";
    uint32_t kinds = (1u << (int)TreeKind::Round) | (1u << (int)TreeKind::Pine);   // which kinds grow (mixed)
    int minHeight = 5, maxHeight = 9;              // trunk height in blocks (each tree picks between)
    float density = 0.45f;                         // 0..1: how many of the spots get a tree (1: as many as the spacing allows)
    int spacing = 3;                               // at least this many blocks between two trunks
    int radius = 8;                                // brush size (blocks)
    std::vector<std::string> ground = { "grass" }; // block names trees grow on (empty: any solid block)
    float maxSlope = 40;                           // steepest ground a tree stands on (degrees)
    float undergrowth = 0;                         // 0..1: bushes between the trees
    float fullness = 0.85f;                        // 0..1: how full the leaves are (less: gaps, ragged)
    bool has(TreeKind k) const { return (kinds >> (int)k) & 1u; }
};

struct TreeBlock { int dx, dy, dz; bool leaf; };   // dy 0: the first block above the ground
// the blocks of one tree (relative to its base); the same kind, height and seed always give the same tree
void growTree(TreeKind k, int height, float fullness, uint32_t seed, std::vector<TreeBlock>& out);
int treeCrown(TreeKind k, int height);             // about how wide its leaves reach (for the preview)

struct TreeSpot { I3 base; TreeKind kind; int height; uint32_t seed; };   // base: the block just above the ground
// where one dab at `c` (a block on the ground) would plant: the same seed always gives the same plan, so holding the
// button still on a spot doesn't keep adding trees, and the preview shows exactly what a click plants
std::vector<TreeSpot> planForest(const World& w, const ForestSettings& s, I3 c, uint32_t seed);
// the blocks to set for those trees: logs only into air (or leaves, plants); leaves only into air - nothing built is overwritten
std::vector<Edit> forestEdits(const World& w, const ForestSettings& s, const std::vector<TreeSpot>& spots);
// remove trees around `c`: this setup's log and leaves blocks inside the brush circle, from a little below to high above
std::vector<Edit> clearTreesEdits(const World& w, const ForestSettings& s, I3 c);

std::vector<ForestSettings> builtinForests();      // ready-made presets
bool saveForests(const std::string& path, const std::vector<ForestSettings>& f);
bool loadForests(const std::string& path, std::vector<ForestSettings>& f);

} // namespace mc
