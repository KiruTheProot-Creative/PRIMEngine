// npcs.h : the project's NPCs (the NPCs window writes npcs.txt): each one's look (body model, hair, an outfit picture), home and bed,
// a day (times, places, what they do there), lines to say, and how the dark freezes them when it swallows their place
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "mapnotes.h"
#include "objects.h"

namespace mc {

enum class NpcActivity { Sleep, Stand, Work, Wander, Sit, COUNT };
const char* npcActivityName(NpcActivity a);
enum class NpcFear { Fleeing, LookingBack, Flinching, Own, COUNT };   // the swallowed's frozen moment (Own: held in whatever they were doing)
const char* npcFearName(NpcFear f);

struct NpcPlace { int areaId = 0; uint32_t spotId = 0; };   // an area of the map editor's, or a Spot object; both 0: home
struct NpcRoutineEntry { int minute = 0; NpcPlace place; NpcActivity act = NpcActivity::Stand; };   // (minute of the day, 0 - 1439)
constexpr int kQuestAnyStep = -1, kQuestNotStarted = -2, kQuestDone = -3;   // NpcLine::questStep besides a step 0..N
enum class NpcAnswerDo { None, StartQuest, NextStep };                        // what picking an answer does to a quest
struct NpcAnswer { std::string text, reply; NpcAnswerDo act = NpcAnswerDo::None; std::string quest; int step = 0; };   // quest: the quest book's id; step: the one NextStep ticks off
struct NpcLine { std::string text; int fromMinute = 0, toMinute = 1440; std::string quest; int questStep = -1; bool firstMeeting = false;
                 std::vector<NpcAnswer> answers; };   // (up to 4)

struct NpcDef {
    std::string id, name, bodyModel, hairStyle, outfit;   // hairStyle: "" the file's own, "none"; outfit: a picture in the armor folder
    float size = 1;                                       // their height, against the hero's (0.6 - 1.4)
    bool hairHidden = false;                              // (a hood or a helmet)
    int homeArea = 0; uint32_t bedId = 0;
    bool bedPicked = false;                               // (the bed was picked in the window: kept before the first-free ones; else: the first free one)
    std::string world;                                    // the world their home is in (set with the home; "" = any)
    std::vector<NpcRoutineEntry> routine;                 // (sorted by time)
    std::vector<NpcLine> lines;
    NpcFear fear = NpcFear::Fleeing; std::string fearClip; float fearAt = 0; bool swallowed = false;   // the clip and the moment in it holding the swallowed pose ("": a default)
};

struct NpcBook {
    std::vector<NpcDef> npcs;
    bool save(const std::string& path) const;
    bool load(const std::string& path);   // (no file: empty, true)
    NpcDef* find(const std::string& id);
    std::string newId(const std::string& name) const;   // lower case, spaces to _, made unique (old_tom, old_tom_2)
};

const NpcRoutineEntry* routineAt(const NpcDef& n, int minuteOfDay);
NpcDef npcNewVillager(const std::string& name);   // the window's New: standing at home from 7:00, asleep from 22:00 (id and body: the caller's)

// homes: the Bed objects inside an area's outline (any height; by id), and a bed for everyone living somewhere - a bed kept if it is in
// their home and nobody before them (in the book's order) has it, else the first free one there; none free: no bed, named homeless
std::vector<uint32_t> bedsInArea(const MapArea& a, const std::vector<WorldObject>& objects);
struct BedReport { int beds = 0, residents = 0; std::vector<std::string> homeless; };
// world: the world being edited or played (its map notes and objects); NPCs living in another one (NpcDef::world) are left as they are
BedReport assignBeds(NpcBook& book, const MapNotes& notes, const std::vector<WorldObject>& objects, const std::string& world = "");

// a place to stand in an area: its outline's middle when that is inside it (else the inside point nearest it); slot k > 0: the k-th
// point around it, about a block apart, all inside - so NPCs sent to one area don't stand in each other
MapPt areaPointFor(const MapArea& a, int slot);
// the floor in column (x, z) nearest the height refY, within span blocks up or down: solid below, two free blocks to stand in
bool npcFloorNear(int x, int z, double refY, const std::function<bool(int, int, int)>& solid, int span, double& y);
// wandering: a point inside the outline, from the seed; can an NPC stand at (x, z) on the floor at floorY (inside the outline, the block
// under it solid, floorY and floorY + 1 free) - they keep to the floor they are on
MapPt npcWanderTarget(const MapArea& a, uint32_t seed);
bool npcStepOk(const MapArea& a, double x, double z, int floorY, const std::function<bool(int, int, int)>& solid, double radius = 0);   // radius: the body's half width (its edges too)

// where an NPC is at a minute of the day, by their routine: asleep at home - in their bed (lying); a Spot - on it, facing its way; an area -
// its middle (pos.y NaN: the caller finds the ground); home with no bed - its middle; ok false: nowhere to be
struct NpcSpot { bool ok = false; V3 pos{ 0, 0, 0 }; double yawDeg = 0; NpcActivity act = NpcActivity::Stand; bool lying = false; };
NpcSpot npcPlaceAt(const NpcDef& n, int minute, const MapNotes& notes, const std::vector<WorldObject>& objects, int slot = 0);   // slot: areaPointFor   // the entry in effect (the last one at or before it; before the first: the day's last)

}
