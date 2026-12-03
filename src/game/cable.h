#pragma once
// Cables: drawn off the block grid from node to node (wall to wall), hanging between them; a rope of points that sways when Samus walks through,
// shots and bombs hit it, the wind blows (if it may). Plain C++ (tested on Linux).
#include "game.h"
#include <string>
#include <vector>

namespace mc {

struct Cable {
    uint32_t id = 0;
    std::vector<V3> nodes;                 // where it is fixed (2 or more), anywhere - not on the grid
    std::string block = "stone";           // looks like this block (its side's texture, its shine, its glow)
    float sag = 0.4f;                      // how far it hangs down in the middle of each span (blocks)
    float thick = 0.06f;                   // how thick (blocks)
    int sides = 6;                         // how round (4 .. 12)
    bool wind = false;                     // sways in the wind all the time
    // a loose cable: one node, hanging free from it (a torn live wire)
    float length = 2.f;                    // how long it hangs (blocks)
    bool spark = false;                    // its free end sparks (and twitches)
    float sparkEvery = 1.5f;               // about how often (seconds; each time a little different)
    std::string sparkSound;                // a sound when it sparks ("": none)
    bool loose() const { return nodes.size() == 1; }
};
struct CableSet { std::vector<Cable> cables; uint32_t nextId = 1; Cable* byId(uint32_t id); };
bool saveCables(const std::string& path, const CableSet& s);
bool loadCables(const std::string& path, CableSet& s);

// its resting shape: points every `spacing` along each span, hanging (pins: which points are its nodes); loose: straight down from its node
std::vector<V3> cableRest(const Cable& c, std::vector<char>* pins = nullptr, double spacing = 0.25);

// the rope: points kept apart by their rest lengths, the nodes fixed; asleep when still (until something pushes it)
struct CableSim {
    std::vector<V3> p, prev; std::vector<double> len; std::vector<char> pin;
    bool asleep = true; float still = 0;
    void init(const Cable& c);
    void step(double dt, V3 gravity, V3 wind);                                     // (asleep: nothing)
    bool pushCapsule(V3 feet, double height, double radius, V3 vel);                // Samus walking through: the points inside her pushed out (and along); true if any
    bool impulse(V3 a, V3 b, double radius, V3 dv);                                 // a shot flying from a to b: the points near its path given speed
    bool blast(V3 at, double reach, double strength);                               // a bomb: the points near thrown away from it (and a little up)
    Box3 bounds() const;
};

} // namespace mc
