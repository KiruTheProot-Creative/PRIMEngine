#pragma once
// packs.h : enemies that turn up by themselves. A rule says where in a world (all of it, an area drawn on the map, a zone), which kinds, how many and
// how often. A pack is heard first, from the side it comes from; a few seconds later it stands out there, out of his sight, and hunts him. It gives up
// when he gets away, and after it there is a long pause. Plain C++, tested on Linux.
#include "enemy.h"
#include "packrule.h"
#include <functional>
#include <string>
#include <vector>

namespace mc {

bool packHour(const PackRule& r, double hour);           // its time of day
int packRuleAt(const std::vector<PackRule>& v, double hour, bool dark, const std::function<bool(const std::string&)>& in);   // the rule that counts here (an area or zone before the whole world); -1: none

struct PackNow {                                         // this moment
    int rule = -1; bool calm = true;                     // calm: he isn't fighting, talking, resting, swimming ...; nobody near who would mind
    int alive = 0, there = 0;                            // of the pack that is out: still up; still in the world
};
enum class PackDo { None, Look, Call, Come };            // look for a place now (then found()); its howl; there they are (then came())
struct PackRun {
    enum St { Waiting, Looking, Called, Out } st = Waiting; double wait = -1, rest = 0, t = 0; int rule = -1; bool heard = false; int beaten = 0; uint32_t rng = 1; V3 at{ 0, 0, 0 };
    float rnd() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
};
PackDo packStep(PackRun& r, const std::vector<PackRule>& rules, const PackNow& n, double dt);
void packFound(PackRun& r, const V3* at);                // (after Look) this place; nullptr: there is none, later again
void packCame(PackRun& r, bool ok);                      // (after Come) they stand there; false: he would have seen it: another place, without a second howl
int packSize(PackRun& r, const PackRule& q);             // how many this time

// a place for them: 26 to 42 blocks from him, on ground they can stand on, not seen now, allowed(p). One try
bool packSpot(const World& w, V3 hero, PackRun& r, const std::function<bool(V3)>& seen, const std::function<bool(V3)>& allowed, V3& out);
std::vector<V3> packPlaces(const World& w, V3 at, V3 hero, int n, const std::function<bool(V3)>& seen);   // where each one stands, round it (fewer: no more room)

// one of them, as it hunts: it follows him wherever he goes for a while, though it lost sight of him; false: it gives up now
struct PackHunt { double awayT = 0, blind = 0; bool off = false; };
bool packHunts(PackHunt& h, double dist, bool sees, bool heroAlive, bool inside, double dt);

} // namespace mc
