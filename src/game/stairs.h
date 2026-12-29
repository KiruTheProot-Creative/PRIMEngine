#pragma once
// stairs.h : the hero on stairs (Lorey's v48 / v49). Which flight is under him (blocks of 2, 3 or 4 steps, or slab stairs: half a block up for each
// block), the straight line through the middles of its treads that his drawn body glides along (his collision box still climbs step by step), and the
// stair clips, whose place in the clip comes from his place on the stairs, not from time: every foot stands on its step at any speed.
#include "clipsounds.h"
#include "../world/world.h"
#include <map>
#include <string>

namespace mc {

struct StairSpot {
    int kind = 0;                  // 0 none; 2, 3, 4: blocks with that many steps; 5: slab stairs
    V3 up{ 0, 0, 0 };              // the way they go up (level, along x or z)
    double s = 0;                  // his place along that way (blocks): a whole number of treads at the middle of each
    double line = 0;               // how high the line through the treads' middles is there
    int treads() const { return kind == 5 ? 1 : kind; }   // to a block
};
StairSpot stairsAt(const World& w, V3 feet);
int stairWay(const StairSpot& s, V3 vel);   // which way he goes on them: 1 up, -1 down (within 30 degrees), 0 across them or standing

struct StairClips {   // stairs_v2.json
    struct One { float stride = 1, start = 0, speed = 1; int falls = 2; };   // blocks a loop, its start, the speed it was made for (blocks a second), its footfalls
    std::map<std::string, One> clips; std::map<std::string, std::vector<ClipMark>> sounds;
    bool read(const std::string& text, std::string* err = nullptr);
    const One* find(const std::string& n) const { auto i = clips.find(n); return i == clips.end() ? nullptr : &i->second; }
    static std::string name(int kind, int way, bool jog);   // stairs_up_run_3
};
float stairPhase(const StairClips::One& c, double u, int skip = 1);   // 0..1 in the clip; u: how far along, the way he goes; skip: a foot comes down only on every so many of the clip's treads (sprinting)
int stairSkip(int kind, bool sprint);
double stairSpeed(const StairClips& c, int kind, int way, double speed, bool sprint);   // how fast he goes on them (blocks a second), from his speed on level ground: his legs keep a natural pace

} // namespace mc
