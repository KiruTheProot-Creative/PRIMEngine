// interact.h : things the hero uses with his hands: chests, levers, things to pick up, heavy doors (Lorey's v34 clips chest_open, lever_pull,
// pick_up, door_push). Where he stands for each so his hands land on it, when in the clip it happens, what a chest gives.
// Distances in the clips are model pixels; px: one of them in blocks.
#pragma once
#include "items.h"
#include "objects.h"
#include <string>
#include <vector>

namespace mc {

struct UseSpot { V3 feet{ 0, 0, 0 }; double yaw = 0; };   // where he stands (y: not set, he keeps his own) and faces (radians)

V3 useFront(const WorldObject& o);                                  // which way its front looks (flat), its own turn and the setting's added
double useHalf(const WorldObject& o, const ModelFrame& m, V3 dir);  // from its middle to its side that way (blocks)
V3 useMiddle(const WorldObject& o, const ModelFrame& m);            // its middle on the ground
UseSpot chestSpot(const WorldObject& o, const ModelFrame& m, double px);   // both hands on the lid's front edge
UseSpot leverSpot(const WorldObject& o, const ModelFrame& m, double px);   // his right hand on the handle
UseSpot beaconSpot(const WorldObject& o, const ModelFrame& m, V3 feet, double px);   // on the side he is on, a step away
UseSpot pickSpot(V3 thing, V3 feet, double yaw, double px);         // from where he is now: his right hand comes down on it
UseSpot pushSpot(const WorldObject& door, const ModelFrame& m, V3 feet, double px);   // both hands on the door, on the side he is on
bool useInFront(const WorldObject& o, const ModelFrame& m, V3 feet);   // he is on its front side

// a door and this side of it (1 its front, -1 its back): may he open it by hand? unlocked: it was opened from its own side before
bool doorOpensHere(const DoorSettings& d, int side, bool unlocked);

// when things happen in the clips (seconds in, at 24 frames a second)
constexpr float kChestLid = 15 / 24.f, kChestGive = 30 / 24.f, kChestLeave = 34 / 24.f;      // the lid goes up; he has what is inside; he can walk off
constexpr float kLeverMoves = 11 / 24.f, kLeverDone = 20 / 24.f, kLeverLeave = 26 / 24.f;    // the handle starts to move; it is down
constexpr float kBeaconLit = 30 / 24.f, kBeaconLeave = 62 / 24.f;                            // the light goes up; he lowers his arm
constexpr float kPickHand = 9 / 24.f, kPickLeave = 15 / 24.f;                                // his hand closes
constexpr float kPushOpens = 12 / 24.f, kPushDone = 44 / 24.f, kPushLeave = 48 / 24.f;       // the door starts to move
// he opened a door by hand: by himself he lines up with the doorway, waits for it to swing open and runs through, clear of it on the other side
struct DoorWalk {
    bool on = false; uint32_t id = 0;
    void begin(const WorldObject& door, const ModelFrame& m, V3 feet);
    // each frame: which way he goes (flat; its length 0..1: how fast, 0 waits). open: the way is free (it blocks nothing, its halves are out of the way).
    // drop: how deep it goes down just ahead (blocks). On his way through nothing holds him, but he stops by himself: stuck, an edge, the door won't open
    V3 step(double dt, V3 feet, bool open, double drop);
    V3 way() const { return go; }
private:
    V3 mid{ 0, 0, 0 }, go{ 0, 0, 1 }, along{ 1, 0, 0 }, last{ 0, 0, 0 }; double lane = 0, end = 2, t = 0, waited = 0, still = 0;
};
double pushTravel(float t);                                         // how far he has walked with the door by then (pixels, 22 in all)

// what he got, for the plate on the screen
struct Found { std::string item, name; int count = 1; int what = 0; };   // item: the item's id ("" none); what: a ChestItem's
// everything in a chest into his hands (what the pack has no room for is owed and comes later: Bag::give)
std::vector<Found> chestGive(const UseSettings& u, PlayInventory& inv, Bag& bag, const ItemLibrary& lib);

}
