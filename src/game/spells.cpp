// spells.cpp : spells and what a journey knows of them (spells.h)
#include "spells.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace mc {

static const char* kIcons[] = { "flame", "frost", "spark", "mend", "ward", "lantern", "grasp" };
static const char* kFx[] = { "bolt", "heal", "ward", "light" };
static const char* kFxLabels[] = { "A bolt at what is ahead", "Heals him", "A ward: half the damage", "A light around him" };
const char* spellIconName(SpellIcon i) { int k = (int)i; return k >= 0 && k < (int)SpellIcon::Count ? kIcons[k] : "flame"; }
const char* spellEffectName(SpellEffect e) { int k = (int)e; return k >= 0 && k < (int)SpellEffect::Count ? kFx[k] : "bolt"; }
const char* spellEffectLabel(SpellEffect e) { int k = (int)e; return k >= 0 && k < (int)SpellEffect::Count ? kFxLabels[k] : ""; }

const SpellDef* SpellBook::find(const std::string& id) const { for (const SpellDef& d : defs) if (d.id == id) return &d; return nullptr; }
std::string SpellBook::uniqueId(const std::string& name) const {
    std::string b; for (char c : name) { if (std::isalnum((unsigned char)c)) b += (char)std::tolower((unsigned char)c); else if (!b.empty() && b.back() != '_') b += '_'; }
    if (b.empty()) b = "spell"; std::string id = b; for (int n = 2; find(id); n++) id = b + "_" + std::to_string(n); return id;
}
std::string SpellBook::text() const {
    std::ostringstream f; f << "# the game's spells (the engine's Spells window writes this)\n";
    for (const SpellDef& d : defs) {
        char t[8]; std::snprintf(t, sizeof t, "%06x", d.tint & 0xFFFFFF);
        f << "spell " << d.id << "\n name " << d.name << "\n school " << (d.school.empty() ? "-" : d.school) << "\n element " << (d.element.empty() ? "-" : d.element) << "\n cost " << d.cost
          << "\n icon " << spellIconName(d.icon) << " " << t << "\n effect " << spellEffectName(d.effect) << " " << d.power << " " << d.time << " " << d.stun << " " << d.range << "\n";
        if (!d.line.empty()) f << " line " << d.line << "\n";
        f << " anim " << castAnimName(d.anim) << "\n";
        f << "end\n";
    }
    return f.str();
}
bool SpellBook::parse(const std::string& text) {
    defs.clear(); std::istringstream f(text); std::string k; SpellDef* d = nullptr;
    auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back(); return v == "-" ? std::string() : v; };
    while (f >> k) {
        if (k[0] == '#') { std::string skip; std::getline(f, skip); }
        else if (k == "spell") { defs.emplace_back(); d = &defs.back(); f >> d->id; d->name = d->id; }
        else if (k == "end") d = nullptr;
        else if (!d) { std::string skip; std::getline(f, skip); }
        else if (k == "name") d->name = rest(); else if (k == "school") d->school = rest(); else if (k == "element") d->element = rest(); else if (k == "line") d->line = rest();
        else if (k == "cost") { f >> d->cost; d->cost = std::max(0, d->cost); }
        else if (k == "icon") { std::string v, c; f >> v >> c; for (int i = 0; i < (int)SpellIcon::Count; i++) if (v == kIcons[i]) d->icon = (SpellIcon)i; d->tint = (uint32_t)std::strtoul(c.c_str(), nullptr, 16); }
        else if (k == "anim") { std::string v; f >> v; for (int i = 0; i < (int)CastAnim::Count; i++) if (v == castAnimName((CastAnim)i)) d->anim = (CastAnim)i; }
        else if (k == "effect") { std::string v; f >> v >> d->power >> d->time >> d->stun >> d->range; for (int i = 0; i < (int)SpellEffect::Count; i++) if (v == kFx[i]) d->effect = (SpellEffect)i; }
        else { std::string skip; std::getline(f, skip); }
        if (!f && !f.eof()) f.clear();
    }
    for (SpellDef& d : defs) if (text.find("spell " + d.id) != std::string::npos && text.find(" anim ") == std::string::npos)   // (an older file: by the effect)
        d.anim = d.effect == SpellEffect::Bolt ? (d.stun >= 60 ? CastAnim::Hold : CastAnim::Bolt) : d.effect == SpellEffect::Light ? CastAnim::None : CastAnim::Summon;
    return true;
}
bool SpellBook::load(const std::string& path) { VIn f(path); if (!f) return false; return parse(f.str()); }
bool SpellBook::save(const std::string& path) const { std::ofstream f(path); if (!f) return false; f << text(); return (bool)f; }

SpellBook SpellBook::examples() {
    SpellBook b;
    auto add = [&](const char* id, const char* name, const char* school, const char* element, int cost, SpellIcon ic, uint32_t tint, SpellEffect fx, float power, float time, const char* line) {
        SpellDef d; d.id = id; d.name = name; d.school = school; d.element = element; d.cost = cost; d.icon = ic; d.tint = tint; d.effect = fx; d.power = power; d.time = time; d.line = line; b.defs.push_back(d);
    };
    add("flame_bolt", "Flame Bolt", "Intelligence", "Fire", 15, SpellIcon::Flame, 0xE39A5A, SpellEffect::Bolt, 22, 0, "A spat coal that bursts on what it touches.");
    add("frost_shard", "Frost Shard", "Intelligence", "Frost", 20, SpellIcon::Frost, 0x9FD0E8, SpellEffect::Bolt, 18, 0, "A needle of ice: it hurts, and it stuns.");
    add("spark", "Spark", "Intelligence", "Storm", 10, SpellIcon::Spark, 0xE3D36E, SpellEffect::Bolt, 12, 0, "Quick and weak, but there is always mana for one more.");
    add("mend", "Mend", "Wisdom", "Life", 30, SpellIcon::Mend, 0x9FD08A, SpellEffect::Heal, 60, 0, "Closes wounds, slowly and not all the way.");
    add("ward", "Ward", "Wisdom", "Light", 20, SpellIcon::Ward, 0x9FBDE3, SpellEffect::Ward, 0, 10, "A thin shell of light: blows land half as hard.");
    add("lantern", "Lantern", "Wisdom", "Light", 25, SpellIcon::Lantern, 0xF6E3B0, SpellEffect::Light, 0, 30, "A small sun in your hand. Pushes back dark zones while it burns.");
    add("grasp", "Grasp", "Charisma", "Shadow", 15, SpellIcon::Grasp, 0xC4A6E0, SpellEffect::Bolt, 6, 0, "A hand of shadow that holds them where they stand.");
    b.defs[1].stun = 45; b.defs[6].stun = 70;
    b.defs[3].anim = CastAnim::Summon; b.defs[4].anim = CastAnim::Summon; b.defs[5].anim = CastAnim::None; b.defs[6].anim = CastAnim::Hold;   // (Mend and Ward: both hands; Lantern just lights in his hand; Grasp: telekinesis)
    return b;
}

bool SpellKnowledge::learn(const std::string& id) {
    if (id.empty() || std::find(learned.begin(), learned.end(), id) != learned.end()) return false;
    learned.push_back(id);
    for (std::string& s : wheel) if (s.empty()) { s = id; break; }
    if (readied.empty()) readied = id;
    return true;
}
std::string SpellKnowledge::text() const {
    std::ostringstream f; for (const std::string& l : learned) f << "learned " << l << "\n";
    for (int i = 0; i < 8; i++) if (!wheel[i].empty()) f << "slot " << i << " " << wheel[i] << "\n";
    if (!readied.empty()) f << "readied " << readied << "\n";
    return f.str();
}
bool SpellKnowledge::parse(const std::string& text) {
    *this = SpellKnowledge{}; std::istringstream f(text); std::string k;
    while (f >> k) {
        if (k == "learned") { std::string id; f >> id; learned.push_back(id); }
        else if (k == "slot") { int i; std::string id; f >> i >> id; if (i >= 0 && i < 8) wheel[i] = id; }
        else if (k == "readied") f >> readied;
        else { std::string skip; std::getline(f, skip); }
    }
    return true;
}

}
