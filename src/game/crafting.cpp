// crafting.cpp : recipes and crafting (crafting.h)
#include "crafting.h"
#include "items.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace mc {

const Recipe* RecipeBook::find(const std::string& id) const { for (const Recipe& r : recipes) if (r.id == id) return &r; return nullptr; }
std::string RecipeBook::uniqueId(const std::string& base) const {
    std::string b; for (char c : base) { if (std::isalnum((unsigned char)c)) b += (char)std::tolower((unsigned char)c); else if (!b.empty() && b.back() != '_') b += '_'; }
    if (b.empty()) b = "recipe"; std::string id = b; for (int n = 2; find(id); n++) id = b + "_" + std::to_string(n); return id;
}
std::string RecipeBook::text() const {
    std::ostringstream f; f << "# the game's recipes (the engine's Crafting window writes this)\n";
    for (const Recipe& r : recipes) {
        f << "recipe " << r.id << "\n makes " << (r.makes.empty() ? "-" : r.makes) << " " << r.count << "\n station " << (r.station.empty() ? "-" : r.station) << "\n skill " << r.skill << "\n";
        if (!r.line.empty()) f << " line " << r.line << "\n";
        for (auto& n : r.needs) f << " needs " << n.first << " " << n.second << "\n";
        f << "end\n";
    }
    return f.str();
}
bool RecipeBook::parse(const std::string& text) {
    recipes.clear(); std::istringstream f(text); std::string k; Recipe* r = nullptr;
    auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back(); return v; };
    while (f >> k) {
        if (k[0] == '#') { std::string skip; std::getline(f, skip); }
        else if (k == "recipe") { recipes.emplace_back(); r = &recipes.back(); f >> r->id; }
        else if (k == "end") r = nullptr;
        else if (!r) { std::string skip; std::getline(f, skip); }
        else if (k == "makes") { f >> r->makes >> r->count; if (r->makes == "-") r->makes.clear(); r->count = std::max(1, r->count); }
        else if (k == "station") { r->station = rest(); if (r->station == "-") r->station.clear(); }
        else if (k == "skill") { f >> r->skill; r->skill = std::clamp(r->skill, 0, 100); }
        else if (k == "line") r->line = rest();
        else if (k == "needs") { std::string id; int n = 1; f >> id >> n; r->needs.push_back({ id, std::max(1, n) }); }
        else { std::string skip; std::getline(f, skip); }
        if (!f && !f.eof()) f.clear();
    }
    return true;
}
bool RecipeBook::load(const std::string& path) { VIn f(path); if (!f) return false; return parse(f.str()); }
bool RecipeBook::save(const std::string& path) const { std::ofstream f(path); if (!f) return false; f << text(); return (bool)f; }

RecipeBook RecipeBook::examples() {
    RecipeBook b;
    auto add = [&](const char* id, const char* makes, int count, const char* station, std::vector<std::pair<std::string, int>> needs, int skill = 0, const char* line = "") {
        Recipe r; r.id = id; r.makes = makes; r.count = count; r.station = station; r.needs = needs; r.skill = skill; r.line = line; b.recipes.push_back(r);
    };
    add("arrows", "arrows", 10, "", { { "wood", 2 }, { "feathers", 1 }, { "iron_ore", 1 } }, 0, "Ten plain hunting arrows. Light enough to carry a quiver of them, sharp enough for wolves.");
    add("bandages", "bandage", 2, "", { { "linen", 1 } });
    add("torch", "torch", 1, "", { { "wood", 1 }, { "resin", 1 } });
    add("whetstone", "whetstone", 1, "", { { "stone", 1 } });
    add("steel_longsword", "steel_longsword", 1, "Forge", { { "iron_ore", 5 }, { "wood", 1 } }, 20);
    add("leather_cap", "leather_cap", 1, "Workbench", { { "leather", 2 } });
    add("health_draught", "health_draught", 1, "Alchemy table", { { "herbs", 2 } });
    add("round_shield", "round_shield", 1, "Workbench", { { "wood", 4 }, { "iron_ore", 1 } });
    return b;
}

int craftMost(const RecipeBook&, const Recipe& r, const ItemLibrary& lib, const Bag& bag) {
    if (r.makes.empty() || !lib.find(r.makes) || bag.craftSkill < r.skill) return 0;
    int most = 999;
    for (auto& n : r.needs) most = std::min(most, bag.pack.countOf(n.first) / std::max(1, n.second));
    return r.needs.empty() ? 99 : most;
}
bool craft(const Recipe& r, int batches, const ItemLibrary& lib, Bag& bag, std::string& why, bool atStation) {
    const ItemDef* d = lib.find(r.makes); if (!d) { why = "It makes nothing"; return false; }
    if (!r.station.empty() && !atStation) { why = "Needs a " + r.station; return false; }
    if (bag.craftSkill < r.skill) { why = "Needs crafting " + std::to_string(r.skill); return false; }
    if (batches <= 0) { why = "Nothing to make"; return false; }
    RecipeBook none; if (craftMost(none, r, lib, bag) < batches) { why = "Not enough to make that many"; return false; }
    Bag trial = bag;   // (tried on a copy first: the results must fit, after the ingredients are out)
    for (auto& n : r.needs) trial.pack.take(n.first, n.second * batches);
    if (trial.pack.add(lib, r.makes, r.count * batches) > 0) { why = "No room in the pack"; return false; }
    trial.craftSkill = std::min(100, trial.craftSkill + batches);
    trial.xp += 5 * batches;
    bag = trial; return true;
}

}
