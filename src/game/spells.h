// spells.h : the game's spells (Lorey's magic wheel, 2026-12-15): what each is (the project's spells.txt: its school and element, mana
// cost, what it does), which ones he has learned and which of the wheel's 8 slots they sit in; the one readied in his hand.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "casting.h"

namespace mc {

enum class SpellIcon { Flame, Frost, Spark, Mend, Ward, Lantern, Grasp, Count };
enum class SpellEffect { Bolt, Heal, Ward, Light, Count };   // Bolt: a hit on what is ahead (power: damage); Heal: power health; Ward: damage taken halved for `time` s; Light: a light for `time` s
const char* spellIconName(SpellIcon i);
const char* spellEffectName(SpellEffect e);
const char* spellEffectLabel(SpellEffect e);

struct SpellDef {
    std::string id, name, school, element;            // "Wisdom", "Light"
    int cost = 10;                                    // mana
    std::string line;
    SpellIcon icon = SpellIcon::Flame; uint32_t tint = 0xE39A5A;
    SpellEffect effect = SpellEffect::Bolt; float power = 20, time = 0, stun = 10, range = 16;
    CastAnim anim = CastAnim::Bolt;                   // how he casts it (Lorey's v27 cast clips)
};
struct SpellBook {
    std::vector<SpellDef> defs;
    const SpellDef* find(const std::string& id) const;
    std::string uniqueId(const std::string& name) const;
    std::string text() const; bool parse(const std::string& text);
    bool load(const std::string& path); bool save(const std::string& path) const;
    static SpellBook examples();                      // Lorey's (MagicWheel.dc.html)
};
// what a journey knows: the learned spells, the wheel's slots (spell ids, "" empty), the one in his hand
struct SpellKnowledge {
    std::vector<std::string> learned;
    std::array<std::string, 8> wheel;
    std::string readied;
    bool learn(const std::string& id);                // into the first empty slot; false if already known
    std::string text() const; bool parse(const std::string& text);
};

}
