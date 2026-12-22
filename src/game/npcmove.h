// npcmove.h : how NPCs get about: finding the way over the blocks (they like path blocks, step up and down one block, open doors), walking along it,
// and bodies that push each other aside. Plain C++, tested on Linux.
#pragma once
#include "../core/math.h"
#include <cstdint>
#include <functional>
#include <queue>
#include <unordered_map>
#include <vector>

namespace mc {

struct NpcCell { bool ok = false; double floor = 0; bool path = false, door = false; };   // a body can stand in this block's column at this height; its floor; on a path block; in a door it can open
using NpcCells = std::function<NpcCell(int, int, int)>;

// the way from one place to another, looked for a little each frame
class NpcWay {
public:
    enum State { Idle, Looking, Found, None };
    void start(V3 from, V3 to, double reach);          // reach: near enough to the goal, sideways (a bed or a chair stands in the way of its own middle)
    State step(const NpcCells& cells, int nodes);      // looks at up to this many more places
    State state() const { return st; }
    std::vector<V3> pts;                               // (found) the middles of the blocks to walk over, floor height
    int looked = 0;
    static constexpr int MOST = 24000;                 // (gives up after this many places)
private:
    struct Key { int x, y, z; bool operator==(const Key& o) const { return x == o.x && y == o.y && z == o.z; } };
    struct Hash { size_t operator()(const Key& k) const { return (size_t)((uint32_t)k.x * 73856093u ^ (uint32_t)k.y * 19349663u ^ (uint32_t)k.z * 83492791u); } };
    struct Node { double g = 1e300, floor = 0; Key from{ 0, 0, 0 }; bool closed = false, first = false; };
    struct Open { double f; Key k; bool operator<(const Open& o) const { return f > o.f; } };
    const NpcCell& at(const NpcCells& cells, const Key& k);
    double guess(const Key& k) const;
    std::unordered_map<Key, Node, Hash> nodes; std::unordered_map<Key, NpcCell, Hash> seen; std::priority_queue<Open> open;
    V3 a{ 0, 0, 0 }, b{ 0, 0, 0 }; double near2 = 1; State st = Idle; bool begun = false;
};

// the nearest place to stand around p (within r blocks sideways, 2 up or down), in the middle of its block; false: none
bool npcStandNear(const NpcCells& cells, V3 p, int r, V3& out);
// two round bodies in each other: how far each moves sideways so they only touch. share: a's part of it (0: a stands firm .. 1: a makes all the room).
// Straight on, they slip past each other a little to the side. False: they don't touch (or one is above the other)
bool bodiesApart(V3 a, double ra, V3 b, double rb, double height, double share, V3& da, V3& db);

// a head turned toward someone: yaw (degrees, to where world angles grow) and pitch (up) added to the head part's nine pose numbers; bodyTurn: the way the model is made
void headTurn(double* part, double yawDeg, double pitchDeg, double bodyTurn);

} // namespace mc
