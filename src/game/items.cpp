// items.cpp : the game's items, the pack grid, equipment (items.h)
#include "items.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace mc {

static const char* kKinds[] = { "weapon", "support", "helmet", "chest", "hands", "legs", "feet", "ring", "potion", "food", "material", "ammo", "tool", "key", "scroll", "misc" };
static const char* kKindLabels[] = { "Weapon", "Support (shield or focus)", "Helmet", "Chest", "Hands", "Legs", "Feet", "Ring", "Potion", "Food", "Material", "Ammunition", "Tool", "Key", "Scroll", "Other" };
static const char* kSlots[] = { "Helmet", "Chest", "Hands", "Legs", "Feet", "Ring", "Ring", "Ring", "Weapon", "Support" };
static const char* kIcons[] = { "sword", "bow", "arrows", "shield", "helmet", "potion", "ring", "key", "ore", "cloth", "food", "torch", "scroll", "bandage", "coat", "trousers", "gloves", "boots", "focus", "knife", "gem", "bag", "wood", "feather", "herb", "leather", "whetstone", "staff", "wand" };
static const char* kAttrs[] = { "STR", "DEX", "CON", "INT", "WIS", "CHA" };
static_assert(sizeof(kKinds) / sizeof(*kKinds) == (int)ItemKind::Count, "kinds");
static_assert(sizeof(kIcons) / sizeof(*kIcons) == (int)ItemIcon::Count, "icons");

const char* itemKindName(ItemKind k) { int i = (int)k; return i >= 0 && i < (int)ItemKind::Count ? kKinds[i] : "misc"; }
const char* itemKindLabel(ItemKind k) { int i = (int)k; return i >= 0 && i < (int)ItemKind::Count ? kKindLabels[i] : "Other"; }
const char* equipSlotName(EquipSlot s) { int i = (int)s; return i >= 0 && i < (int)EquipSlot::Count ? kSlots[i] : ""; }
uint32_t itemIconColour(ItemIcon c) { static const uint32_t v[] = { 0xCFD3DA, 0x9A6B43, 0xA88A62, 0x6B4730, 0x7C8088, 0x9E2F2B, 0x9E2F2B, 0xBCA86E, 0x5D5F66, 0xCBBF9E, 0xB07A42, 0xD98A3A, 0xD9CCB0, 0xE6E2D6, 0x33496B, 0x4A4D58, 0x6B4A30, 0x4A3526, 0xD98A3A, 0xC8CCD2, 0xC98D3A, 0x8A6A48, 0x8A6440, 0xB4B4B4, 0x6A8A4A, 0x8A5A3A, 0x9A9CA4, 0x7A5638, 0x8A6440 }; int i = (int)c; return i >= 0 && i < (int)(sizeof v / sizeof *v) ? v[i] : 0xB0B0B0; }
const char* itemIconName(ItemIcon c) { int i = (int)c; return i >= 0 && i < (int)ItemIcon::Count ? kIcons[i] : "bag"; }
const char* attrName(int a) { return a >= 0 && a < AttrCount ? kAttrs[a] : ""; }
bool itemKindWorn(ItemKind k) { return k <= ItemKind::Ring; }
bool slotTakes(EquipSlot s, ItemKind k) {
    switch (s) {
    case EquipSlot::Helmet: return k == ItemKind::Helmet; case EquipSlot::Chest: return k == ItemKind::Chest; case EquipSlot::Hands: return k == ItemKind::Hands;
    case EquipSlot::Legs: return k == ItemKind::Legs; case EquipSlot::Feet: return k == ItemKind::Feet;
    case EquipSlot::Ring1: case EquipSlot::Ring2: case EquipSlot::Ring3: return k == ItemKind::Ring;
    case EquipSlot::Weapon: return k == ItemKind::Weapon; case EquipSlot::Support: return k == ItemKind::Support;
    default: return false;
    }
}

// ---------------------------------------------------------------- the library
const ItemDef* ItemLibrary::find(const std::string& id) const { for (const ItemDef& d : defs) if (d.id == id) return &d; return nullptr; }
ItemDef* ItemLibrary::find(const std::string& id) { for (ItemDef& d : defs) if (d.id == id) return &d; return nullptr; }
std::string ItemLibrary::uniqueId(const std::string& name) const {
    std::string b;
    for (char c : name) { if (std::isalnum((unsigned char)c)) b += (char)std::tolower((unsigned char)c); else if (!b.empty() && b.back() != '_') b += '_'; }
    while (!b.empty() && b.back() == '_') b.pop_back();
    if (b.empty()) b = "item";
    std::string id = b; for (int n = 2; find(id); n++) id = b + "_" + std::to_string(n);
    return id;
}

static std::string hex6(uint32_t c) { char t[8]; std::snprintf(t, sizeof t, "%06x", c & 0xFFFFFF); return t; }
std::string ItemLibrary::text() const {
    std::ostringstream f;
    f << "# the game's items (the engine's Items window writes this)\n";
    for (const ItemDef& d : defs) {
        f << "item " << d.id << "\n name " << d.name << "\n kind " << itemKindName(d.kind) << "\n size " << d.w << " " << d.h << "\n stack " << d.stack
          << "\n icon " << itemIconName(d.icon) << " " << hex6(d.tint) << "\n value " << d.value << "\n";
        if (!d.line.empty()) f << " line " << d.line << "\n";
        if (!d.flavour.empty()) f << " flavour " << d.flavour << "\n";
        if (!d.picture.empty()) f << " picture " << d.picture << "\n";
        if (!d.skin.empty()) f << " skin " << d.skin << "\n";
        if (!d.weapon.empty()) f << " weapon " << d.weapon << "\n";
        const ItemStats& s = d.st;
        f << " stats " << s.damage << " " << s.stagger << " " << s.swingStamina << " " << s.armor << " " << s.block << " " << s.weight << " " << s.health << " " << s.stamina << " " << s.mana << "\n";
        f << " attrs"; for (int a : s.attrs) f << " " << a; f << "\n needs"; for (int a : d.needs) f << " " << a;
        bool sc = false; for (float v : s.scale) sc |= v != 0; if (sc) { f << "\n scale"; for (float v : s.scale) f << " " << v; }
        f << "\nend\n";
    }
    for (auto& s : start) f << "start " << s.first << " " << s.second << "\n";
    for (int t = 0; t < 3; t++) {
        const Talent& T = talents[t];
        f << "talent " << t << " " << T.lean << " " << T.leanBy << "\ntalent_name " << t << " " << T.name << "\ntalent_line " << t << " " << T.line << "\n";
        for (auto& s : T.start) f << "talent_start " << t << " " << s.first << " " << s.second << "\n";
        for (auto& s : T.spells) f << "talent_spell " << t << " " << s << "\n";
    }
    return f.str();
}
bool ItemLibrary::parse(const std::string& text) {
    defs.clear(); start.clear(); bool talentsRead = false;
    { ItemLibrary ex = examples(); talents = ex.talents; }   // (an older items.txt without talents: the examples)
    std::istringstream f(text); std::string k; ItemDef* d = nullptr;
    auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back(); return v; };
    while (f >> k) {
        if (k[0] == '#') { std::string skip; std::getline(f, skip); }
        else if (k == "item") { defs.emplace_back(); d = &defs.back(); f >> d->id; d->name = d->id; }
        else if (k == "end") d = nullptr;
        else if (k == "start") { std::string id; int n = 1; f >> id >> n; start.push_back({ id, n }); }
        else if (k.rfind("talent", 0) == 0) {
            int t = -1; f >> t; if (t < 0 || t > 2) { std::string skip; std::getline(f, skip); continue; }
            if (!talentsRead) { for (Talent& T : talents) T = Talent{}; talentsRead = true; }
            Talent& T = talents[t];
            if (k == "talent") f >> T.lean >> T.leanBy; else if (k == "talent_name") T.name = rest(); else if (k == "talent_line") T.line = rest();
            else if (k == "talent_start") { std::string id; int n = 1; f >> id >> n; T.start.push_back({ id, n }); }
            else if (k == "talent_spell") { std::string id; f >> id; T.spells.push_back(id); }
        }
        else if (!d) { std::string skip; std::getline(f, skip); }
        else if (k == "name") d->name = rest(); else if (k == "line") d->line = rest(); else if (k == "flavour") d->flavour = rest(); else if (k == "picture") d->picture = rest();
        else if (k == "skin") d->skin = rest(); else if (k == "weapon") d->weapon = rest();
        else if (k == "kind") { std::string v; f >> v; for (int i = 0; i < (int)ItemKind::Count; i++) if (v == kKinds[i]) d->kind = (ItemKind)i; }
        else if (k == "size") { f >> d->w >> d->h; d->w = std::clamp(d->w, 1, 6); d->h = std::clamp(d->h, 1, 6); }
        else if (k == "stack") { f >> d->stack; d->stack = std::max(1, d->stack); }
        else if (k == "icon") { std::string v, c; f >> v >> c; for (int i = 0; i < (int)ItemIcon::Count; i++) if (v == kIcons[i]) d->icon = (ItemIcon)i; d->tint = (uint32_t)std::strtoul(c.c_str(), nullptr, 16); }
        else if (k == "value") f >> d->value;
        else if (k == "stats") { ItemStats& s = d->st; f >> s.damage >> s.stagger >> s.swingStamina >> s.armor >> s.block >> s.weight >> s.health >> s.stamina >> s.mana; }
        else if (k == "attrs") { for (int& a : d->st.attrs) f >> a; }
        else if (k == "needs") { for (int& a : d->needs) f >> a; }
        else if (k == "scale") { for (float& a : d->st.scale) f >> a; }
        else { std::string skip; std::getline(f, skip); }
        if (!f && !f.eof()) f.clear();
    }
    return true;
}
bool ItemLibrary::load(const std::string& path) { VIn f(path); if (!f) return false; return parse(f.str()); }
bool ItemLibrary::save(const std::string& path) const { SafeOut f(path); if (!f) return false; f << text(); return f.done(); }

ItemLibrary ItemLibrary::examples() {   // Lorey's draft items (Main.dc.html), with numbers to start from
    ItemLibrary L;
    auto add = [&](const char* id, const char* name, ItemKind k, int w, int h, ItemIcon ic, uint32_t tint, int stack = 1) -> ItemDef& {
        ItemDef d; d.id = id; d.name = name; d.kind = k; d.w = w; d.h = h; d.icon = ic; d.tint = tint; d.stack = stack; L.defs.push_back(d); return L.defs.back();
    };
    { ItemDef& d = add("iron_sword", "Iron Sword", ItemKind::Weapon, 1, 3, ItemIcon::Sword, 0xCFD3DA); d.line = "One-handed sword"; d.st.damage = 24; d.st.stagger = 14; d.st.swingStamina = 12; d.st.weight = 6; d.needs[STR] = 10; d.st.scale[STR] = 0.7f; d.st.scale[DEX] = 0.3f; d.value = 40; d.flavour = "Plain, honest iron. It has seen more fog than battles."; }
    { ItemDef& d = add("steel_longsword", "Steel Longsword", ItemKind::Weapon, 1, 3, ItemIcon::Sword, 0xDFE2E8); d.line = "One-handed sword"; d.st.damage = 31; d.st.stagger = 18; d.st.swingStamina = 14; d.st.weight = 7; d.needs[STR] = 14; d.st.scale[STR] = 0.9f; d.st.scale[DEX] = 0.4f; d.value = 120; d.flavour = "Forged in the lowland smithies before the fog came."; }
    { ItemDef& d = add("hunting_bow", "Hunting Bow", ItemKind::Weapon, 1, 4, ItemIcon::Bow, 0x9A6B43); d.line = "Bow"; d.st.damage = 18; d.st.stagger = 6; d.st.swingStamina = 8; d.st.weight = 3; d.needs[DEX] = 10; d.st.scale[DEX] = 0.9f; d.value = 55; d.flavour = "Yew, waxed against the damp."; }
    { ItemDef& d = add("hunting_knife", "Hunting Knife", ItemKind::Weapon, 1, 2, ItemIcon::Knife, 0xC8CCD2); d.line = "Dagger"; d.st.damage = 12; d.st.stagger = 4; d.st.swingStamina = 6; d.st.weight = 1; d.st.scale[DEX] = 1.1f; d.value = 15; }
    { ItemDef& d = add("arrows", "Arrows", ItemKind::Ammo, 1, 3, ItemIcon::Arrows, 0xA88A62, 99); d.st.damage = 4; d.st.weight = 0.05f; d.value = 1; d.flavour = "Fletched with grey goose feathers."; }
    { ItemDef& d = add("round_shield", "Round Shield", ItemKind::Support, 2, 2, ItemIcon::Shield, 0x5A3A26); d.line = "Wooden shield"; d.st.block = 45; d.st.armor = 6; d.st.weight = 5; d.value = 35; d.flavour = "Oak boards behind an iron boss."; }
    { ItemDef& d = add("ember_focus", "Ember Focus", ItemKind::Support, 1, 2, ItemIcon::Focus, 0xD98A3A); d.line = "Sorcerer's focus"; d.st.mana = 30; d.st.weight = 1; d.needs[INT] = 10; d.value = 80; d.flavour = "A coal that never quite goes out."; }
    { ItemDef& d = add("leather_cap", "Leather Cap", ItemKind::Helmet, 2, 2, ItemIcon::Helmet, 0x6B5137); d.st.armor = 5; d.st.weight = 1; d.value = 20; }
    { ItemDef& d = add("travellers_coat", "Traveller's Coat", ItemKind::Chest, 2, 3, ItemIcon::Coat, 0x33496B); d.st.armor = 14; d.st.weight = 4; d.value = 45; d.flavour = "Patched at both elbows."; }
    { ItemDef& d = add("leather_wraps", "Leather Wraps", ItemKind::Hands, 2, 2, ItemIcon::Gloves, 0x6B4A30); d.st.armor = 4; d.st.weight = 1; d.value = 15; }
    { ItemDef& d = add("wool_trousers", "Wool Trousers", ItemKind::Legs, 2, 2, ItemIcon::Trousers, 0x2A2D36); d.st.armor = 8; d.st.weight = 2; d.value = 20; }
    { ItemDef& d = add("worn_boots", "Worn Boots", ItemKind::Feet, 2, 2, ItemIcon::Boots, 0x4A3526); d.st.armor = 5; d.st.weight = 2; d.value = 15; }
    { ItemDef& d = add("silver_ring", "Silver Ring", ItemKind::Ring, 1, 1, ItemIcon::Ring, 0x9E2F2B); d.st.health = 25; d.value = 90; d.flavour = "Warm to the touch, whatever the weather."; }
    { ItemDef& d = add("health_draught", "Health Draught", ItemKind::Potion, 1, 1, ItemIcon::Potion, 0x9E2F2B, 10); d.st.health = 60; d.value = 25; d.flavour = "Bitter, red, and worth it."; }
    { ItemDef& d = add("stamina_tonic", "Stamina Tonic", ItemKind::Potion, 1, 1, ItemIcon::Potion, 0xBCA86E, 10); d.st.stamina = 100; d.value = 20; }
    { ItemDef& d = add("mana_phial", "Mana Phial", ItemKind::Potion, 1, 1, ItemIcon::Potion, 0x4C7BB4, 10); d.st.mana = 50; d.value = 30; }
    { ItemDef& d = add("bandage", "Bandage", ItemKind::Tool, 1, 1, ItemIcon::Bandage, 0xE6E2D6, 20); d.st.health = 15; d.value = 3; }
    { ItemDef& d = add("bread", "Bread", ItemKind::Food, 1, 1, ItemIcon::Food, 0xB07A42, 10); d.st.health = 10; d.value = 2; }
    { ItemDef& d = add("torch", "Torch", ItemKind::Tool, 1, 2, ItemIcon::Torch, 0xD98A3A, 5); d.value = 4; }
    { ItemDef& d = add("iron_ore", "Iron Ore", ItemKind::Material, 1, 1, ItemIcon::Ore, 0x5D5F66, 20); d.value = 5; }
    { ItemDef& d = add("linen", "Linen", ItemKind::Material, 1, 1, ItemIcon::Cloth, 0xCBBF9E, 20); d.value = 3; }
    { ItemDef& d = add("old_key", "Old Key", ItemKind::Key, 1, 1, ItemIcon::Key, 0xBCA86E); d.flavour = "It opens something, somewhere."; }
    { ItemDef& d = add("wood", "Wood", ItemKind::Material, 1, 1, ItemIcon::Wood, 0x8A6440, 20); d.value = 1; }
    { ItemDef& d = add("feathers", "Feathers", ItemKind::Material, 1, 1, ItemIcon::Feather, 0xACACAC, 20); d.value = 1; }
    { ItemDef& d = add("resin", "Resin", ItemKind::Material, 1, 1, ItemIcon::Gem, 0xC98D3A, 20); d.value = 2; }
    { ItemDef& d = add("leather", "Leather", ItemKind::Material, 1, 1, ItemIcon::Leather, 0x8A5A3A, 20); d.value = 4; }
    { ItemDef& d = add("herbs", "Herbs", ItemKind::Material, 1, 1, ItemIcon::Herb, 0x6A8A4A, 20); d.value = 2; }
    { ItemDef& d = add("stone", "Stone", ItemKind::Material, 1, 1, ItemIcon::Ore, 0x8A8C90, 20); d.value = 1; }
    { ItemDef& d = add("whetstone", "Whetstone", ItemKind::Tool, 1, 1, ItemIcon::Whetstone, 0x9A9CA4, 5); d.value = 6; d.flavour = "A few strokes and the edge comes back."; }
    { ItemDef& d = add("map_scroll", "Map Scroll", ItemKind::Scroll, 1, 1, ItemIcon::Scroll, 0xD9CCB0); d.value = 10; }
    L.start = { { "wool_trousers", 1 }, { "worn_boots", 1 }, { "health_draught", 3 }, { "stamina_tonic", 2 }, { "bread", 4 }, { "torch", 2 } };
    L.talents[0] = { "Swordsman", "Steel in one hand, a shield in the other. Stands his ground.", { { "iron_sword", 1 }, { "round_shield", 1 }, { "travellers_coat", 1 }, { "bandage", 3 } }, STR, 2 };
    L.talents[1] = { "Sorcerer", "A small light called up from nothing, and the knowledge to shape it.", { { "ember_focus", 1 }, { "travellers_coat", 1 }, { "mana_phial", 2 } }, INT, 2, { "flame_bolt", "ward" } };
    L.talents[2] = { "Archer", "Sees the danger first, and ends it before it comes close.", { { "hunting_bow", 1 }, { "arrows", 40 }, { "hunting_knife", 1 }, { "leather_wraps", 1 } }, DEX, 2 };
    return L;
}

// ---------------------------------------------------------------- the pack
int Pack::at(const ItemLibrary& lib, int x, int y) const {
    for (int i = 0; i < (int)items.size(); i++) {
        const PackItem& it = items[i]; const ItemDef* d = lib.find(it.id); int w = d ? it.w(*d) : 1, h = d ? it.h(*d) : 1;
        if (x >= it.x && x < it.x + w && y >= it.y && y < it.y + h) return i;
    }
    return -1;
}
bool Pack::fits(const ItemLibrary& lib, int x, int y, int w, int h, int ignore) const {
    if (x < 0 || y < 0 || x + w > cols || y + h > rows) return false;
    for (int i = 0; i < (int)items.size(); i++) {
        if (i == ignore) continue;
        const PackItem& it = items[i]; const ItemDef* d = lib.find(it.id); int iw = d ? it.w(*d) : 1, ih = d ? it.h(*d) : 1;
        if (x < it.x + iw && it.x < x + w && y < it.y + ih && it.y < y + h) return false;
    }
    return true;
}
bool Pack::findSpace(const ItemLibrary& lib, int w, int h, int& x, int& y) const {
    for (int cx = 0; cx + w <= cols; cx++) for (int cy = 0; cy + h <= rows; cy++) if (fits(lib, cx, cy, w, h)) { x = cx; y = cy; return true; }   // (column by column: tall things line up on the left, like the draft)
    return false;
}
int Pack::add(const ItemLibrary& lib, const std::string& id, int count) {
    const ItemDef* d = lib.find(id); if (!d || count <= 0) return count;
    for (PackItem& it : items) if (it.id == id && it.count < d->stack) { int n = std::min(count, d->stack - it.count); it.count += n; count -= n; if (!count) return 0; }
    while (count > 0) {
        PackItem it; it.id = id; it.count = std::min(count, d->stack);
        if (findSpace(lib, d->w, d->h, it.x, it.y)) it.turned = false;
        else if (d->w != d->h && findSpace(lib, d->h, d->w, it.x, it.y)) it.turned = true;
        else return count;
        count -= it.count; items.push_back(it);
    }
    return 0;
}
int Pack::spacesUsed(const ItemLibrary& lib) const { int n = 0; for (const PackItem& it : items) { const ItemDef* d = lib.find(it.id); n += d ? d->w * d->h : 1; } return n; }
int Pack::countOf(const std::string& id) const { int n = 0; for (const PackItem& it : items) if (it.id == id) n += it.count; return n; }
bool Pack::take(const std::string& id, int count) {
    if (countOf(id) < count) return false;
    for (int i = (int)items.size() - 1; i >= 0 && count > 0; i--) if (items[i].id == id) {
        int n = std::min(count, items[i].count); items[i].count -= n; count -= n;
        if (items[i].count <= 0) items.erase(items.begin() + i);
    }
    return true;
}

// ---------------------------------------------------------------- comparing
std::vector<ItemLine> itemLines(const ItemDef& d, const ItemDef* worn) {
    std::vector<ItemLine> out;
    auto line = [&](const char* label, float ItemStats::* f, bool lowerBetter = false, bool percent = false, bool always = false) {
        float v = d.st.*f, w = worn ? worn->st.*f : 0;
        if (v == 0 && w == 0 && !always) return;
        ItemLine l; l.label = label; l.value = v; l.lowerBetter = lowerBetter; l.percent = percent;
        if (worn || itemKindWorn(d.kind)) { l.diff = v - w; l.hasDiff = std::fabs(l.diff) > 1e-4f; }
        out.push_back(l);
    };
    bool use = !itemKindWorn(d.kind);
    if (use) {   // things you use: what they give back
        auto give = [&](const char* label, float ItemStats::* f) { if (d.st.*f > 0) { ItemLine l; l.label = label; l.value = d.st.*f; out.push_back(l); } };
        give("Restores health", &ItemStats::health); give("Restores stamina", &ItemStats::stamina); give("Restores mana", &ItemStats::mana);
        return out;
    }
    line("Damage", &ItemStats::damage); line("Stagger", &ItemStats::stagger); line("Stamina per swing", &ItemStats::swingStamina, true);
    line("Armor", &ItemStats::armor); line("Block", &ItemStats::block, false, true);
    line("Health", &ItemStats::health); line("Stamina", &ItemStats::stamina); line("Mana", &ItemStats::mana);
    line("Weight", &ItemStats::weight, true);
    for (int a = 0; a < AttrCount; a++) {
        int v = d.st.attrs[a], w = worn ? worn->st.attrs[a] : 0; if (!v && !w) continue;
        ItemLine l; l.label = attrName(a); l.value = (float)v; l.diff = (float)(v - w); l.hasDiff = v != w; out.push_back(l);
    }
    return out;
}

const char* scaleGrade(float s) { return s <= 0.001f ? "-" : s < 0.25f ? "E" : s < 0.5f ? "D" : s < 0.75f ? "C" : s < 1.0f ? "B" : s < 1.3f ? "A" : "S"; }
float armorTakes(float armor) { return 100.f / (100.f + std::max(0.f, armor)); }
float moveFactor(int move) { switch (move) { case 1: case 2: return 1.f; case 3: return 1.25f; case 4: return 1.7f; case 6: return 1.1f; case 7: return 1.6f; case 8: case 9: return 1.7f; case 10: return 1.4f; case 11: return 1.3f; default: return 1.f; } }   // (Move::Light1, Light2, Light3, Heavy)
float blockTakes(float blockPct) { return 1.f - std::clamp(blockPct, 0.f, 100.f) / 100.f; }

// ---------------------------------------------------------------- the bag
EquipSlot Bag::slotFor(const ItemDef& d) const {
    if (d.kind == ItemKind::Ring) { for (EquipSlot s : { EquipSlot::Ring1, EquipSlot::Ring2, EquipSlot::Ring3 }) if (eq[s].empty()) return s; return EquipSlot::Ring1; }
    for (int s = 0; s < (int)EquipSlot::Count; s++) if (slotTakes((EquipSlot)s, d.kind)) return (EquipSlot)s;
    return EquipSlot::Count;
}
const ItemDef* Bag::wornFor(const ItemLibrary& lib, const ItemDef& d) const { EquipSlot s = slotFor(d); return s == EquipSlot::Count ? nullptr : lib.find(eq[s]); }
float Bag::weaponDamage(const ItemLibrary& lib, const ItemDef& w) const {   // Souls-style: an attribute over 10 adds its scaling's share (+100% at 50 with scaling 1)
    float k = 1; for (int a = 0; a < AttrCount; a++) k += w.st.scale[a] * std::clamp((attrTotal(lib, a) - 10) / 40.f, 0.f, 1.f);
    for (int a = 0; a < AttrCount; a++) if (attrTotal(lib, a) < w.needs[a]) { k *= 0.6f; break; }   // (too weak for it: it still swings, badly)
    return w.st.damage * k;
}
float Bag::carried(const ItemLibrary& lib) const {
    float kg = 0; for (const PackItem& it : pack.items) if (const ItemDef* d = lib.find(it.id)) kg += d->st.weight * it.count;
    for (const std::string& id : eq.slot) if (const ItemDef* d = lib.find(id)) kg += d->st.weight;
    return kg;
}
float Bag::carryLimit(const ItemLibrary& lib) const { return 60.f + 3.f * (attrTotal(lib, CON) - 10); }
bool Bag::meetsNeeds(const ItemDef& d) const { for (int a = 0; a < AttrCount; a++) if (attrs[a] < d.needs[a]) return false; return true; }
bool Bag::equip(const ItemLibrary& lib, int i, std::string& why) {
    if (i < 0 || i >= (int)pack.items.size()) return false;
    const ItemDef* d = lib.find(pack.items[i].id); if (!d) return false;
    EquipSlot s = slotFor(*d); if (s == EquipSlot::Count) { why = "That can't be worn"; return false; }
    return equipTo(lib, i, s, why);
}
bool Bag::equipTo(const ItemLibrary& lib, int i, EquipSlot s, std::string& why) {
    if (i < 0 || i >= (int)pack.items.size()) return false;
    PackItem it = pack.items[i]; const ItemDef* d = lib.find(it.id); if (!d) return false;
    if (!slotTakes(s, d->kind)) { why = std::string("That doesn't go in the ") + equipSlotName(s) + " slot"; return false; }
    why.clear(); for (int a = 0; a < AttrCount; a++) if (attrs[a] < d->needs[a]) { why = std::string("Too weak for it (needs ") + attrName(a) + " " + std::to_string(d->needs[a]) + "): it works, but badly"; break; }   // (worn anyway: a warning, not a no)
    std::string old = eq[s];
    if (it.count > 1) { pack.items[i].count--; }
    else pack.items.erase(pack.items.begin() + i);
    if (!old.empty()) {   // the worn one back into the pack: where the new one was, if it fits there, else anywhere
        const ItemDef* od = lib.find(old);
        if (od && it.count <= 1 && pack.fits(lib, it.x, it.y, od->w, od->h)) { PackItem b; b.id = old; b.x = it.x; b.y = it.y; pack.items.push_back(b); }
        else if (!od || pack.add(lib, old, 1) > 0) {   // no room: undo
            PackItem back = it; back.count = 1; if (it.count > 1) pack.items[i].count++; else pack.items.insert(pack.items.begin() + std::min(i, (int)pack.items.size()), back);
            why = "No room in the pack for what you wear now"; return false;
        }
    }
    eq[s] = it.id;
    return true;
}
bool Bag::unequip(const ItemLibrary& lib, EquipSlot s, std::string& why) {
    if (eq[s].empty()) return false;
    if (pack.add(lib, eq[s], 1) > 0) { why = "No room in the pack"; return false; }
    eq[s].clear(); return true;
}
bool Bag::use(const ItemLibrary& lib, const std::string& id, ItemStats& gives) {
    const ItemDef* d = lib.find(id); if (!d || itemKindWorn(d->kind)) return false;
    if (d->st.health <= 0 && d->st.stamina <= 0 && d->st.mana <= 0) return false;
    if (!pack.take(id, 1)) return false;
    gives = d->st; return true;
}
int Bag::give(const ItemLibrary& lib, const std::string& id, int count) {
    int left = pack.add(lib, id, count); if (left <= 0) return 0;
    for (auto& o : owed) if (o.first == id) { o.second += left; return left; }
    owed.push_back({ id, left }); return left;
}
std::vector<std::string> Bag::giveOwed(const ItemLibrary& lib) {
    std::vector<std::string> got;
    for (size_t i = 0; i < owed.size();) {
        if (!lib.find(owed[i].first)) { i++; continue; }   // (an item the project no longer has)
        int left = pack.add(lib, owed[i].first, owed[i].second); if (left < owed[i].second) got.push_back(owed[i].first);
        owed[i].second = left; if (left <= 0) owed.erase(owed.begin() + i); else i++;
    }
    return got;
}
void Bag::startWith(const ItemLibrary& lib, int talent) {
    pack.items.clear(); owed.clear(); eq = Equipment{}; quick = {}; attrs = { 10, 10, 10, 10, 10, 10 };
    std::vector<std::pair<std::string, int>> all;
    if (talent >= 0 && talent < 3) { all = lib.talents[talent].start; int a = lib.talents[talent].lean; if (a >= 0 && a < AttrCount) attrs[a] += lib.talents[talent].leanBy; }
    all.insert(all.end(), lib.start.begin(), lib.start.end());
    for (auto& s : all) {
        const ItemDef* d = lib.find(s.first); if (!d) continue;
        int n = s.second;
        if (itemKindWorn(d->kind)) { EquipSlot sl = slotFor(*d); if (sl != EquipSlot::Count && eq[sl].empty()) { eq[sl] = d->id; n--; } }
        if (n > 0) pack.add(lib, d->id, n);
    }
    int q = 0;   // the quick items: the first things you can use
    for (const PackItem& it : pack.items) {
        const ItemDef* d = lib.find(it.id); if (!d || q >= 4) continue;
        if ((d->st.health > 0 || d->st.stamina > 0 || d->st.mana > 0) && !itemKindWorn(d->kind) && std::find(quick.begin(), quick.end(), it.id) == quick.end()) quick[q++] = it.id;
    }
}
void Bag::wear(const ItemLibrary& lib, const PlayGear& g, bool keepOld) {
    for (int s = 0; s < (int)EquipSlot::Count; s++) {
        const ItemDef* d = lib.find(g.eq.slot[s]); const std::string now = d && slotTakes((EquipSlot)s, d->kind) ? d->id : "";
        if (keepOld && !eq.slot[s].empty() && eq.slot[s] != now) pack.add(lib, eq.slot[s], 1); eq.slot[s] = now;
    }
    if (const ItemDef* w = lib.find(eq[EquipSlot::Weapon]); g.arrows && w && w->icon == ItemIcon::Bow) {
        bool has = false; for (const PackItem& it : pack.items) if (const ItemDef* d = lib.find(it.id)) has = has || d->kind == ItemKind::Ammo;
        if (!has) for (const ItemDef& d : lib.defs) if (d.kind == ItemKind::Ammo) { pack.add(lib, d.id, std::max(20, d.stack)); break; }
    }
    if (g.strong) {
        for (const std::string& id : eq.slot) if (const ItemDef* d = lib.find(id)) for (int a = 0; a < AttrCount; a++) attrs[a] = std::max(attrs[a], d->needs[a]);
        while (carried(lib) > carryLimit(lib) && attrs[CON] < 200) attrs[CON]++;
    }
}
std::string PlayGear::text() const { std::ostringstream f; f << (on ? 1 : 0) << " " << (strong ? 1 : 0) << " " << (arrows ? 1 : 0); for (const std::string& id : eq.slot) f << " " << (id.empty() ? "-" : id); f << " " << (skills ? 1 : 0); return f.str(); }
bool PlayGear::parse(const std::string& line) {
    std::istringstream f(line); int a = 0, b = 1, c = 1; if (!(f >> a >> b >> c)) return false; on = a != 0; strong = b != 0; arrows = c != 0;
    for (std::string& id : eq.slot) { id.clear(); if (f >> id && id == "-") id.clear(); } int k = 0; skills = (f >> k) && k != 0; return true;
}
int Bag::attrTotal(const ItemLibrary& lib, int a) const { int v = attrs[a]; for (const std::string& id : eq.slot) if (const ItemDef* d = lib.find(id)) v += d->st.attrs[a]; return v; }
float Bag::total(const ItemLibrary& lib, float ItemStats::* f) const { float v = 0; for (const std::string& id : eq.slot) if (const ItemDef* d = lib.find(id)) v += d->st.*f; return v; }

std::string Bag::text() const {
    std::ostringstream f;
    f << "gold " << gold << "\nlevel " << level << "\nxp " << xp << "\nattrs"; for (int a : attrs) f << " " << a;
    f << "\npack " << pack.cols << " " << pack.rows << "\n";
    for (const PackItem& it : pack.items) f << "it " << it.id << " " << it.count << " " << it.x << " " << it.y << " " << (it.turned ? 1 : 0) << "\n";
    for (int s = 0; s < (int)EquipSlot::Count; s++) if (!eq.slot[s].empty()) f << "worn " << s << " " << eq.slot[s] << "\n";
    for (auto& o : owed) f << "owed " << o.first << " " << o.second << "\n";
    for (int q = 0; q < 4; q++) if (!quick[q].empty()) f << "quick " << q << " " << quick[q] << "\n";
    return f.str();
}
bool Bag::parse(const std::string& text) {
    *this = Bag{};
    std::istringstream f(text); std::string k;
    while (f >> k) {
        if (k == "gold") f >> gold; else if (k == "level") f >> level; else if (k == "xp") f >> xp;
        else if (k == "attrs") { for (int& a : attrs) f >> a; }
        else if (k == "pack") f >> pack.cols >> pack.rows;
        else if (k == "it") { PackItem it; int t = 0; f >> it.id >> it.count >> it.x >> it.y >> t; it.turned = t != 0; pack.items.push_back(it); }
        else if (k == "worn") { int s; std::string id; f >> s >> id; if (s >= 0 && s < (int)EquipSlot::Count) eq.slot[s] = id; }
        else if (k == "owed") { std::pair<std::string, int> o; f >> o.first >> o.second; if (o.second > 0) owed.push_back(o); }
        else if (k == "quick") { int q; std::string id; f >> q >> id; if (q >= 0 && q < 4) quick[q] = id; }
        else { std::string skip; std::getline(f, skip); }
    }
    return true;
}

}
