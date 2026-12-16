// quests.h : the game's quests (Lorey's Quests tab, 2026-12-15): what each quest is (the project's quests.txt: its story, objectives,
// reward), and the quest log of a journey (started, how far, done, which one is tracked). Events start them and move them on.
#pragma once
#include <string>
#include <vector>

namespace mc {

struct QuestObjective {
    std::string text;                                 // "Reach the ruined chapel"
    std::string marker;                               // an object's name: where the quest marker points while this is the objective
    bool hidden = false;                              // not shown until it is the objective ("Hidden until you get there")
};
struct QuestDef {
    std::string id, name;                             // id: lowercase, no spaces; events find a quest by its name or id
    bool main = false;                                // the main quest (else a side quest)
    std::string chapter;                              // "Chapter I" (main quests)
    std::string story;
    std::vector<QuestObjective> objectives;
    int xp = 0, gold = 0; std::string item; int itemCount = 1; std::string rewardNote;   // the reward ("and something the keeper left behind")
    bool startsNewGame = false;                       // already in the log when a new game starts
};
struct QuestBook {
    std::vector<QuestDef> defs;
    const QuestDef* find(const std::string& nameOrId) const;
    QuestDef* find(const std::string& nameOrId);
    std::string uniqueId(const std::string& name) const;
    std::string text() const; bool parse(const std::string& text);
    bool load(const std::string& path); bool save(const std::string& path) const;
    static QuestBook examples();                      // Lorey's example quests (the game's own replace them)
};

struct QuestState {
    std::string id;                                   // a quest of the book, or a made-up one (an event set a quest the book doesn't have)
    std::string name, objective;                      // (made-up ones: their name and the one objective the event gave)
    int step = 0;                                     // how many objectives are done
    bool done = false, seen = false;                  // seen: looked at in the Quests tab (else it says "new")
    std::string marker;                               // where an event pointed the marker (over the objective's own)
};
struct QuestLog {
    std::vector<QuestState> quests;                   // in the order they were started
    std::string tracked;                              // the id shown under the minimap
    QuestState* find(const std::string& id); const QuestState* find(const std::string& id) const;
    // an event's "set the quest": a quest of the book starts (or, already started, stays as it is); another name: a made-up one
    // with that objective. Returns true if it is new. The new one is tracked when nothing else is (main quests: always).
    bool set(const QuestBook& book, const std::string& nameOrId, const std::string& objective);
    // the current objective done; the last one: the quest done. Returns true when that finished it (then: the reward)
    bool next(const QuestBook& book, const std::string& nameOrId);
    bool finish(const std::string& id);               // done now, whatever its objectives
    void startNewGame(const QuestBook& book);
    // what the HUD shows: the tracked quest's name, objective and marker (false: none)
    bool shown(const QuestBook& book, std::string& name, std::string& objective, std::string& marker) const;
    std::string title(const QuestBook& book, const QuestState& q) const;
    std::string text() const; bool parse(const std::string& text);
};
std::string questIdOf(const QuestBook& book, const std::string& nameOrId);   // the book's id for a name or id, else a made-up id from the name

}
