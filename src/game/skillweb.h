// skillweb.h : the one skill tree (Lorey's skill_trees json, version 5): a web of nodes round a middle, lit one after the other for Lumen. A node
// can be lit when one it is joined to is; the talent's own start is lit from the beginning, and every road is open to everyone. Each node does
// something (its engine line: "damage_one_handed 3; unlock light_4") and raises attributes. Nodes without a layer are only drawn, not designed
// yet: they can't be lit. The project's skill_trees*.json holds it; without one the old trees (skills.h) stay.
#pragma once
#include "items.h"
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mc {

struct WebNode {
    enum Kind { Small, Big, Vow, Start } kind = Small;
    std::string id, name, effect, note, price, branch, road, mark;   // price: what a vow costs him (words); mark: "attack" or "finisher"
    float x = 0, y = 0; bool ready = false;                          // ready: designed (it has a layer), so it can be lit
    std::array<int, AttrCount> attrs{};
    std::vector<std::pair<std::string, float>> fx;                   // "unlock light_4" is kept as ("unlock light_4", 1)
    std::vector<int> joined;                                         // the nodes it touches
};
struct SkillWeb {
    std::vector<WebNode> nodes; std::vector<std::pair<int, int>> links; std::map<std::string, int> byId;
    int base = 60, step = 12; float times[4] = { 1, 2, 4, 2 };       // the price: (base + step x nodes already lit) x its kind's
    bool on() const { return !nodes.empty(); }
    int find(const std::string& id) const { auto it = byId.find(id); return it == byId.end() ? -1 : it->second; }
    int start(const std::string& branch) const;                      // "swordsman": its start (-1: none)
    int price(int node, int lit) const;
    bool load(const std::string& json, std::string* error = nullptr);
};
extern const char* const kWebEffects[]; extern const int kWebEffectCount;   // every effect name the game does something with
struct WebProgress {
    std::set<std::string> lit; std::vector<std::string> pending; std::string start;   // pending: chosen, not confirmed (in order: each costs more)
    void begin(const SkillWeb& w, const std::string& branch);        // a new journey: his talent's start
    bool has(const std::string& id) const; int count() const { return (int)(lit.size() + pending.size()); }
    bool reached(const SkillWeb& w, int node) const;                 // it touches one that is lit
    int cost(const SkillWeb& w) const;                               // of what is pending, altogether
    int nextPrice(const SkillWeb& w, int node) const { return w.price(node, count()); }
    bool canLight(const SkillWeb& w, int node, int lumen, std::string& why) const;
    bool light(const SkillWeb& w, int node, int lumen, std::string& why);
    bool takeBack() { if (pending.empty()) return false; pending.pop_back(); return true; }
    std::array<int, AttrCount> confirm(const SkillWeb& w, int& lumen);   // pays, lights them: the attributes they raise
    float effect(const SkillWeb& w, const std::string& name) const;   // the lit ones' sum
    bool unlocked(const SkillWeb& w, const std::string& what) const { return effect(w, "unlock " + what) > 0; }
    std::string text() const; bool parse(const std::string& text);   // (lines: skills.h's text has none of them, and the other way round)
};

}
