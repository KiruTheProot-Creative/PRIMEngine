#pragma once
// destruct.h : blocks that can be shot to pieces (E1). The kind of block says it (BlockDef::breaks, how much it takes), not the place: a hit
// hurts the block it meets most and the ones around it less the farther they are, so steady fire digs a crater until there is a hole. What no
// longer hangs together with anything that stands goes too. No Windows code here; who calls says what happens to a broken block.
#include "../world/world.h"
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mc {

struct Broke { I3 at; BlockId was = 0; bool fell = false; };   // fell: nothing held it any more
struct Destruct {
    std::unordered_map<I3, float, I3Hash> hurt;            // what each damaged block has taken so far
    std::vector<I3> check;                                 // (broken since the last look: what hung on them?)
    std::deque<Broke> falling;                             // found loose: they go a few at a time, the nearest to the hole first
    int most = 14000;                                      // a piece bigger than this counts as standing
    void clear() { hurt.clear(); check.clear(); falling.clear(); loose.clear(); }
    // one hit: `power` to the block at `b`, less and less out to `splash` blocks around the point `at`. Broken ones are taken out of the world and come back in `out`
    void hit(World& w, V3 at, I3 b, float power, float splash, std::vector<Broke>& out);
    void smash(World& w, V3 lo, V3 hi, std::vector<Broke>& out);   // everything a mech simply walks through (BlockDef::flimsy) in this box
    int look(World& w);                                    // what the last holes cut loose goes into `falling`; how many blocks it had to look at
    void drop(World& w, int count, std::vector<Broke>& out);   // takes the next loose ones out
    float worst(I3 b, const BlockDef& d) const { auto i = hurt.find(b); return i == hurt.end() || d.breaks <= 0 ? 0 : std::min(1.f, i->second / d.breaks); }   // 0 whole .. 1 about to go
private:
    std::unordered_set<I3, I3Hash> loose; void gone(World& w, I3 b, bool fell, std::vector<Broke>& out);
};

} // namespace mc
