// items.h : the game's items (Lorey's menus, 2026-12-15): what each item is (the project's items.txt), the pack (a Path of Exile grid:
// each item takes the spaces of its shape), the worn equipment, the quick items, comparing an item with what is worn.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mc {

enum class ItemKind { Weapon, Support, Helmet, Chest, Hands, Legs, Feet, Ring, Potion, Food, Material, Ammo, Tool, Key, Scroll, Misc, Count };
enum class EquipSlot { Helmet, Chest, Hands, Legs, Feet, Ring1, Ring2, Ring3, Weapon, Support, Count };
// the drawn icons (a project picture can stand in for one: ItemDef::picture)
enum class ItemIcon { Sword, Bow, Arrows, Shield, Helmet, Potion, Ring, Key, Ore, Cloth, Food, Torch, Scroll, Bandage, Coat, Trousers, Gloves, Boots, Focus, Knife, Gem, Bag, Wood, Feather, Herb, Leather, Whetstone, Staff, Wand, Count };
enum Attr { STR, DEX, CON, INT, WIS, CHA, AttrCount };

const char* itemKindName(ItemKind k);      // "weapon", "support" ... (also the word in items.txt)
const char* itemKindLabel(ItemKind k);     // "Weapon", "Support (shield or focus)" ...
const char* equipSlotName(EquipSlot s);    // "Helmet", "Ring", "Weapon" ...
uint32_t itemIconColour(ItemIcon i);       // its pixel picture's colour when the item has none
const char* itemIconName(ItemIcon i);      // "sword", "bow" ...
const char* attrName(int a);               // "STR" ...
bool itemKindWorn(ItemKind k);             // worn in a slot (weapons, supports, armor, rings)
const char* scaleGrade(float s);           // a weapon's scaling as a letter: "-" (none), E, D, C, B, A, S

// the gear's rules (the developer's, 2026-12-16)
float armorTakes(float armor);             // armor: the part of a hit that still gets through, softening (50 armor: two thirds, 100: half)
float moveFactor(int move);                // a hit's share of the weapon's damage by the move (combat.h Move: light 1, the third light 1.25, heavy 1.7)
float blockTakes(float blockPct);          // a blocked hit: the part that gets through the shield
bool slotTakes(EquipSlot s, ItemKind k);

struct ItemStats {
    float damage = 0, stagger = 0, swingStamina = 0;  // weapons
    float armor = 0, block = 0;                       // armor (block: supports, %)
    float weight = 0;
    float health = 0, stamina = 0, mana = 0;          // rings: more of each; potions and food: given back when used
    std::array<int, AttrCount> attrs{};               // rings, armor: attribute bonuses
    std::array<float, AttrCount> scale{};             // weapons: how much an attribute raises its damage (0 none .. 1.5; shown as E D C B A S)
};
struct ItemDef {
    std::string id, name;                             // id: lowercase, no spaces (items.txt, pickups, events)
    std::string line;                                 // the line under its name ("One-handed sword"); empty: from the kind
    ItemKind kind = ItemKind::Misc;
    int w = 1, h = 1;                                 // spaces in the pack
    int stack = 1;                                    // how many fit in one stack
    ItemStats st;
    std::array<int, AttrCount> needs{};               // the attributes it needs
    std::string flavour;
    ItemIcon icon = ItemIcon::Bag; uint32_t tint = 0; // the drawn icon and its main colour (0xRRGGBB, 0: the icon's own)
    std::string picture;                              // the project's picture for it instead (a path in the project), if any
    std::string skin;                                 // armor: its set's full-body picture (the project's armor folder); worn, his texture takes this slot's part of it
    std::string weapon;                               // weapons and supports: the weapon (Player > Weapons) drawn in his hand while it is worn
    int value = 0;                                    // gold
};

// a natural talent (the new game's third screen): a starting class only; what it adds to the start, and the attribute it leans to
struct Talent { std::string name, line; std::vector<std::pair<std::string, int>> start; int lean = STR, leanBy = 2; std::vector<std::string> spells; };   // spells: learned at the start
struct ItemLibrary {
    std::vector<ItemDef> defs;
    std::vector<std::pair<std::string, int>> start;   // what every new game starts with (id, count)
    std::array<Talent, 3> talents;                    // Swordsman, Sorcerer, Archer (their own start on top)
    const ItemDef* find(const std::string& id) const;
    ItemDef* find(const std::string& id);
    std::string uniqueId(const std::string& name) const;   // "Iron Sword" -> "iron_sword" (", iron_sword_2" when taken)
    bool load(const std::string& path);
    bool save(const std::string& path) const;
    std::string text() const; bool parse(const std::string& text);
    static ItemLibrary examples();                    // Lorey's example items (the game's own replace them)
};

struct PackItem {
    std::string id; int count = 1;
    int x = 0, y = 0; bool turned = false;            // its top left space; turned: a quarter turn (w and h swapped)
    int w(const ItemDef& d) const { return turned ? d.h : d.w; }
    int h(const ItemDef& d) const { return turned ? d.w : d.h; }
};
struct Pack {
    int cols = 12, rows = 6;
    std::vector<PackItem> items;
    int at(const ItemLibrary& lib, int x, int y) const;                                   // the item covering that space (-1: none)
    bool fits(const ItemLibrary& lib, int x, int y, int w, int h, int ignore = -1) const;  // inside and nothing else there
    bool findSpace(const ItemLibrary& lib, int w, int h, int& x, int& y) const;           // the first free place (rows from the top, then columns)
    int add(const ItemLibrary& lib, const std::string& id, int count);                    // into stacks first, then new places (turned if only that fits); returns what did not fit
    int spacesUsed(const ItemLibrary& lib) const;
    int countOf(const std::string& id) const;
    bool take(const std::string& id, int count);                                          // false (and nothing taken) if there are not enough
};
struct Equipment {
    std::array<std::string, (int)EquipSlot::Count> slot;   // item ids ("" empty)
    const std::string& operator[](EquipSlot s) const { return slot[(int)s]; }
    std::string& operator[](EquipSlot s) { return slot[(int)s]; }
};

// what he wears in a play test from the editor (the Player window's Playtest gear; kept in game.txt): instead of what a new game starts with
struct PlayGear {
    bool on = false, strong = true, arrows = true, skills = false;     // strong: his attributes raised to what it all needs, so he can use and carry it; arrows: with a bow, a full stack
    Equipment eq;
    std::string text() const; bool parse(const std::string& line);
};
// one row of an item's tooltip: its number, and how much better or worse than what is worn (lowerBetter: less is better)
struct ItemLine { std::string label; float value = 0, diff = 0; bool hasDiff = false, lowerBetter = false, percent = false; };
std::vector<ItemLine> itemLines(const ItemDef& d, const ItemDef* worn);

// everything the hero carries and is
struct Bag {
    Pack pack; Equipment eq;
    std::array<std::string, 4> quick;                 // the quick items (keys 1 to 4): item ids
    int gold = 0, level = 1, xp = 0;
    std::array<int, AttrCount> attrs{ 10, 10, 10, 10, 10, 10 };
    // what an item would be compared with: what is in its slot (rings: the first ring, or an empty slot)
    EquipSlot slotFor(const ItemDef& d) const;
    const ItemDef* wornFor(const ItemLibrary& lib, const ItemDef& d) const;
    bool meetsNeeds(const ItemDef& d) const;
    // wears the pack's item i (what was worn there goes into the pack, where the item was if it fits); why: what stopped it
    bool equip(const ItemLibrary& lib, int i, std::string& why);
    bool equipTo(const ItemLibrary& lib, int i, EquipSlot s, std::string& why);
    bool unequip(const ItemLibrary& lib, EquipSlot s, std::string& why);   // into the pack (false if it doesn't fit)
    // uses one of an item (potions, food): what it gives back; false if it can't be used
    bool use(const ItemLibrary& lib, const std::string& id, ItemStats& gives);
    // something he must not lose (a quest's reward): what doesn't fit waits and is handed over once there is room
    std::vector<std::pair<std::string, int>> owed;
    int give(const ItemLibrary& lib, const std::string& id, int count);   // how many wait
    std::vector<std::string> giveOwed(const ItemLibrary& lib);            // tries again: the ids that got (some) room now
    void startWith(const ItemLibrary& lib, int talent = -1);   // a new game: the start items (and the talent's), weapons and armor worn; the talent's lean
    void wear(const ItemLibrary& lib, const PlayGear& g, bool keepOld);   // exactly that in every slot; keepOld: what he had on goes into the pack
    int attrTotal(const ItemLibrary& lib, int a) const;
    float weaponDamage(const ItemLibrary& lib, const ItemDef& w) const;   // its damage with his attributes (scaling), and weaker when he doesn't meet its needs
    float carried(const ItemLibrary& lib) const;      // the weight of everything he carries (the pack and what he wears)
    float carryLimit(const ItemLibrary& lib) const;   // how much he can carry before he slows down (Constitution raises it)
    float total(const ItemLibrary& lib, float ItemStats::* f) const;   // the worn items' sum of one number
    std::string text() const; bool parse(const std::string& text);    // (saves)
};

}
