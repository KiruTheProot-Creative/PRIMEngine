// crafting.h : the game's recipes (Lorey's Crafting tab, 2026-12-15): what each makes and needs; simple ones anywhere ("on the road"),
// weapons, armor and potions only at a station (forge, workbench, alchemy table). Crafting takes the ingredients from the pack and puts
// the results in; each batch raises the crafting skill and gives a little XP.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace mc {

struct ItemLibrary; struct Bag;

struct Recipe {
    std::string id;
    std::string makes; int count = 1;                 // an item id, how many one batch makes
    std::string station;                              // "" anywhere; else "Forge", "Workbench", "Alchemy table" ...
    std::vector<std::pair<std::string, int>> needs;   // item ids, how many one batch takes
    int skill = 0;                                    // the crafting skill it needs (0..100)
    std::string line;                                 // a line about it (else the item's flavour)
};
struct RecipeBook {
    std::vector<Recipe> recipes;
    const Recipe* find(const std::string& id) const;
    std::string uniqueId(const std::string& base) const;
    std::string text() const; bool parse(const std::string& text);
    bool load(const std::string& path); bool save(const std::string& path) const;
    static RecipeBook examples();                     // Lorey's (Crafting.dc.html)
};
const char* const kStations[] = { "Forge", "Workbench", "Alchemy table" };

// how many batches the pack has the ingredients for (and the skill: 0 when too low)
int craftMost(const RecipeBook& book, const Recipe& r, const ItemLibrary& lib, const Bag& bag);
// makes `batches` (not more than craftMost; the results must fit the pack, else nothing is taken). why: what stopped it
bool craft(const Recipe& r, int batches, const ItemLibrary& lib, Bag& bag, std::string& why, bool atStation = false);

}
