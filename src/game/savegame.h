// savegame.h : the game's saves (Lorey's title flow, 2026-12-15): a journey in a slot (the project's saves folder): the keeper's name
// and natural talent, where and when, what he carries, the current quest, a picture of the map around him (slot_N.png).
#pragma once
#include "../core/math.h"
#include "game.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mc {

struct SaveGame {
    bool used = false;
    std::string hero, talent; int level = 1;
    std::string look;                                 // KeeperLook::text() ("": a save from before the character creator)
    std::string world, region;                        // the world folder; what to call where he is ("The Lowlands")
    int difficulty = 2; bool fallen = false; std::string fell;   // difficulty.h; one life, lost: it can't be continued (fell: "fell too far")
    double played = 0;                                // seconds
    int64_t savedAt = 0;                              // unix time
    V3 pos{ 0, 0, 0 }; double yaw = 0;
    float health = 0, mana = 0;
    std::string bag;                                  // Bag::text()
    std::set<std::string> keys; std::map<std::string, int> counts;
    bool questOn = false; std::string questName, questObjective, questMarker;   // (the tracked quest, as the HUD showed it)
    std::string questLog;                             // QuestLog::text()
    std::string spells;                               // SpellKnowledge::text()
    std::string skills;                               // SkillProgress::text()
    struct Frozen { int minute = 0; V3 pos{ 0, 0, 0 }; double yaw = 0; };
    std::map<std::string, Frozen> frozen;             // the swallowed, where and when the dark took them ("npc id world")
    struct Shifted { int phase = 1, looks = 0, need = 0; bool beaten = false; int wave = 1; double rest = 0; };
    std::map<std::string, Shifted> shifter;           // how far the Shifter of each dark zone is ("world|zone"; shifter.h)
    std::string habits;                               // what the finished Shifter has learned about how he fights (twin.h, Habits::text())
    std::string codex;                                // CodexKnown::text()
    std::set<std::string> met;                        // the NPCs the keeper has talked to (their ids)
    std::map<std::string, WorldMemory> worlds;        // what happened in each world (events that ran, locks, doors, broken blocks)
    std::map<std::string, std::map<uint32_t, float>> taken;   // the pickups taken in each world (< 0: gone for good, else seconds until it is back)
    std::set<std::string> flags, gone;                // the events' flags; things broken for good ("world#id")
    struct Shrine { uint32_t id = 0; std::string world, region, name; V3 off{ 0, 0, 0 }; double yaw = 0; };   // off: where he knelt, from the shrine
    std::vector<Shrine> shrines;                      // the shrines he has rested at: he can go from one to another
    float hour = -1;                                  // the time of day (< 0: a save from before it was kept)
};
constexpr int kSaveSlots = 3;
std::string saveSlotPath(const std::string& projectDir, int slot);   // <project>/saves/slot_1.txt (slot from 0)
std::string saveSlotPicture(const std::string& projectDir, int slot);  // ... slot_1.png
bool writeSave(const std::string& path, const SaveGame& g);
bool readSave(const std::string& path, SaveGame& g);
bool deleteSave(const std::string& projectDir, int slot);
std::string playedText(double seconds);              // "9 h 41 min played", "12 min played"
std::string savedWhenText(int64_t savedAt, int64_t now, int utcOffsetMinutes);   // "Saved today, 21:14" / "Saved yesterday" / "Saved 3 days ago"
std::string randomKeeperName(uint32_t seed);         // "Aren", "Mira" ...
std::string keeperNameTyped(const std::string& name, unsigned c, size_t maxLetters);   // a letter added (letters, spaces, ' and -), up to maxLetters

// the brightness screen's slider (0..100, 50 the usual) and the picture's brightness (Options): 0.6 .. 1.4, 1 at 50
inline float brightnessFromSlider(int v) { return 0.6f + (v < 0 ? 0 : v > 100 ? 100 : v) / 125.f; }
inline int sliderFromBrightness(float b) { int v = (int)((b - 0.6f) * 125 + 0.5f); return v < 0 ? 0 : v > 100 ? 100 : v; }

}
