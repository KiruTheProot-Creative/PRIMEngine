// npcs.h : the project's NPCs (the NPCs window writes npcs.txt): each one's look (body model, hair, an outfit picture), home and bed,
// a day (times, places, what they do there), lines to say, and how the dark freezes them when it swallows their place
#pragma once
#include <cstdint>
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
struct NpcLine { std::string text; int fromMinute = 0, toMinute = 1440; std::string quest; int questStep = -1; bool firstMeeting = false; };

struct NpcDef {
    std::string id, name, bodyModel, hairStyle, outfit;   // hairStyle: "" the file's own, "none"; outfit: a picture in the armor folder
    bool hairHidden = false;                              // (a hood or a helmet)
    int homeArea = 0; uint32_t bedId = 0;
    std::vector<NpcRoutineEntry> routine;                 // (sorted by time)
    std::vector<NpcLine> lines;
    NpcFear fear = NpcFear::Fleeing; std::string fearClip; float fearAt = 0;   // the clip and the moment in it holding the swallowed pose ("": a default)
};

struct NpcBook {
    std::vector<NpcDef> npcs;
    bool save(const std::string& path) const;
    bool load(const std::string& path);   // (no file: empty, true)
    NpcDef* find(const std::string& id);
    std::string newId(const std::string& name) const;   // lower case, spaces to _, made unique (old_tom, old_tom_2)
};

const NpcRoutineEntry* routineAt(const NpcDef& n, int minuteOfDay);

// homes: the Bed objects inside an area's outline (any height; by id), and a bed for everyone living somewhere - a bed kept if it is in
// their home and nobody before them (in the book's order) has it, else the first free one there; none free: no bed, named homeless
std::vector<uint32_t> bedsInArea(const MapArea& a, const std::vector<WorldObject>& objects);
struct BedReport { int beds = 0, residents = 0; std::vector<std::string> homeless; };
BedReport assignBeds(NpcBook& book, const MapNotes& notes, const std::vector<WorldObject>& objects);

// where an NPC is at a minute of the day, by their routine: asleep at home - in their bed (lying); a Spot - on it, facing its way; an area -
// its middle (pos.y NaN: the caller finds the ground); home with no bed - its middle; ok false: nowhere to be
struct NpcSpot { bool ok = false; V3 pos{ 0, 0, 0 }; double yawDeg = 0; NpcActivity act = NpcActivity::Stand; bool lying = false; };
NpcSpot npcPlaceAt(const NpcDef& n, int minute, const MapNotes& notes, const std::vector<WorldObject>& objects);   // the entry in effect (the last one at or before it; before the first: the day's last)

}
