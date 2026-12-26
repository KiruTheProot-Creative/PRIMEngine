// contraption.h : blocks grouped into one thing that turns around a pivot block - windmills, drawbridges, gears, pendulums (TurnSettings,
// objects.h). Where it is at an angle, its collision while it turns, how it speeds up and stops, how it carries whoever stands on it.
#pragma once
#include "objects.h"
#include <array>
#include <set>
#include <vector>

namespace mc {

using BlockSet = std::set<std::array<int, 3>>;

// how far it has turned. active: running (round and round, sways), or turned to its end (opens and shuts)
// (slides: a is blocks along its way)
struct TurnRun { double a = 0, v = 0, phase = 0; bool set = false, moving = false, arrived = false; };   // degrees, degrees a second; arrived: this step, at an end
void turnStep(const TurnSettings& t, TurnRun& r, bool active, double dt, int place = 0);   // (the first step: at once where it belongs; place: which of its places, turns to places)
int turnPlaces(const TurnSettings& t);                                      // how many places it has (two for all that open, slide, run)
int turnOther(const TurnSettings& t, int place, int to);                   // from a place (0 ...) where to: 0 the next, -1 the one before, 1 ... that one
V3 turnSlide(const WorldObject& o);                                        // slides: how far, in the world
double turnTime(const TurnSettings& t);                                    // opens and shuts: about how long it takes (s)

WorldObject turnedObject(const WorldObject& o, const ModelFrame& m, double deg);   // the same object, turned that far around its pivot
V3 turnPivot(const WorldObject& o, const ModelFrame& m);                   // its pivot in the world
V3 turnAxis(const WorldObject& o);                                         // ... and which way the axle points
V3 turnCarry(const WorldObject& o, const ModelFrame& m, double from, double to, V3 p);   // where a point riding on it gets to
// its boxes at an angle: straight, its own; on the slant, little ones along it (finer near `at`; none farther than `reach` from it)
std::vector<Box3> turnBoxes(const WorldObject& o, const ModelFrame& m, const std::vector<Box3>& mboxes, double deg, V3 at, double reach = 24);

// ---- making one
BlockModel modelFromBlocks(const World& w, const BlockSet& s, const std::string& name, I3* corner);   // only these blocks (corner: where the model's lowest corner is)
BlockSet connectedBlocks(const World& w, I3 from, size_t most = 4000);     // everything of the same block that hangs together
TurnSettings turnGuess(const BlockSet& s, std::array<int, 3> pivot);       // what it looks like: a wheel around its middle, or a flap with its hinge at one end

} // namespace mc
