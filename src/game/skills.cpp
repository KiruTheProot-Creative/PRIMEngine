// skills.cpp : the skill trees and what a journey has of them (skills.h)
#include "skills.h"
#include "items.h"
#include "../core/vfs.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace mc {

const char* const kSkillUses[] = { "hit_one_handed", "hit_two_handed", "shield", "bow", "sneak", "cast_intelligence", "cast_wisdom", "cast_charisma", "run", "talk" };
const int kSkillUseCount = (int)(sizeof kSkillUses / sizeof kSkillUses[0]);
const char* const kSkillEffects[] = { "damage_one_handed", "damage_two_handed", "damage_bow", "stagger", "bash_stun", "max_health", "max_stamina", "max_mana", "stamina_regen", "mana_cost", "spell_power", "damage_taken", "unlock" };
const int kSkillEffectCount = (int)(sizeof kSkillEffects / sizeof kSkillEffects[0]);

SkillDef* SkillTrees::find(const std::string& id) { for (SkillDef& d : skills) if (d.id == id) return &d; return nullptr; }
const SkillDef* SkillTrees::find(const std::string& id) const { for (const SkillDef& d : skills) if (d.id == id) return &d; return nullptr; }
const UseSkill* SkillTrees::findUse(const std::string& id) const { for (const UseSkill& u : uses) if (u.id == id) return &u; return nullptr; }
std::string SkillTrees::uniqueId(const std::string& name) const {
    std::string b; for (char c : name) { if (std::isalnum((unsigned char)c)) b += (char)std::tolower((unsigned char)c); else if (!b.empty() && b.back() != '_') b += '_'; }
    while (!b.empty() && b.back() == '_') b.pop_back();
    if (b.empty()) b = "skill"; std::string id = b; for (int n = 2; find(id) || findUse(id); n++) id = b + "_" + std::to_string(n); return id;
}

static std::string dash(const std::string& s) { return s.empty() ? "-" : s; }
std::string SkillTrees::text() const {
    std::ostringstream f; f << "# the skill trees (the engine's Skill trees window writes this)\n";
    f << "levels " << pointsPerLevel << " " << xpPerLevel << " " << levelHealth << " " << levelStamina << " " << levelMana << "\n";
    for (const UseSkill& u : uses) f << "use " << u.id << " " << u.tree << " " << u.x << " " << u.rate << " " << u.raisedBy << "\n name " << u.name << "\n raised " << dash(u.raisedText) << "\nend\n";
    for (const SkillDef& d : skills) {
        f << "skill " << d.id << " " << d.tree << " " << d.x << " " << d.y << " " << d.cost << " " << dash(d.use) << "\n name " << d.name << "\n line " << dash(d.line) << "\n";
        for (const std::string& n : d.needs) f << " needs " << n << "\n";
        for (const SkillRank& r : d.ranks) f << " rank " << r.needUse << " " << dash(r.effect) << " | " << dash(r.text) << "\n";
        f << "end\n";
    }
    return f.str();
}
bool SkillTrees::parse(const std::string& text) {
    *this = SkillTrees{}; std::istringstream f(text); std::string k; SkillDef* d = nullptr; UseSkill* u = nullptr;
    auto rest = [&]() { std::string v; f >> std::ws; std::getline(f, v); while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back(); return v == "-" ? std::string() : v; };
    auto trim = [](std::string v) { while (!v.empty() && v.front() == ' ') v.erase(0, 1); while (!v.empty() && (v.back() == ' ' || v.back() == '\r')) v.pop_back(); return v == "-" ? std::string() : v; };
    while (f >> k) {
        if (k[0] == '#') { std::string skip; std::getline(f, skip); continue; }
        if (k == "levels") { f >> pointsPerLevel >> xpPerLevel >> levelHealth >> levelStamina >> levelMana; xpPerLevel = std::max(1, xpPerLevel); }
        else if (k == "use") { uses.emplace_back(); u = &uses.back(); d = nullptr; f >> u->id >> u->tree >> u->x >> u->rate >> u->raisedBy; u->name = u->id; }
        else if (k == "skill") { skills.emplace_back(); d = &skills.back(); u = nullptr; std::string use; f >> d->id >> d->tree >> d->x >> d->y >> d->cost >> use; d->use = use == "-" ? "" : use; d->name = d->id; }
        else if (k == "end") { d = nullptr; u = nullptr; }
        else if (k == "name") { std::string v = rest(); if (d) d->name = v; else if (u) u->name = v; }
        else if (k == "raised" && u) u->raisedText = rest();
        else if (k == "line" && d) d->line = rest();
        else if (k == "needs" && d) { std::string n; f >> n; d->needs.push_back(n); }
        else if (k == "rank" && d) { SkillRank r; f >> r.needUse; std::string v = rest(); size_t bar = v.find('|'); r.effect = trim(v.substr(0, bar)); if (bar != std::string::npos) r.text = trim(v.substr(bar + 1)); d->ranks.push_back(r); }
        else { std::string skip; std::getline(f, skip); }
        if (!f && !f.eof()) f.clear();
    }
    for (SkillDef& s : skills) { s.tree = std::clamp(s.tree, 0, (int)AttrCount - 1); s.cost = std::max(1, s.cost); }
    return true;
}
bool SkillTrees::load(const std::string& path) { VIn f(path); if (!f) return false; return parse(f.str()); }
bool SkillTrees::save(const std::string& path) const { std::ofstream f(path); if (!f) return false; f << text(); return (bool)f; }

SkillTrees SkillTrees::examples() {   // Lorey's Strength tree (Skills.dc.html): three use skills, 14 skills
    SkillTrees t;
    t.uses.push_back({ "one_handed", "One-handed", STR, 120, "hit_one_handed", "hitting with one-handed weapons", 0.6f });
    t.uses.push_back({ "two_handed", "Two-handed", STR, 420, "hit_two_handed", "hitting with two-handed weapons", 0.6f });
    t.uses.push_back({ "shield", "Shield", STR, 720, "shield", "blocking and bashing with a shield", 0.8f });
    auto add = [&](const char* id, const char* name, const char* use, float col, int lv, const char* line, std::vector<std::vector<const char*>> ranks, std::vector<const char*> needs) {
        SkillDef d; d.id = id; d.name = name; d.tree = STR; d.use = use; d.x = col; d.y = skillUseY((float)lv); d.line = line;
        for (auto& r : ranks) { SkillRank k; k.needUse = std::atoi(r[0]); k.effect = r[1]; k.text = r[2]; d.ranks.push_back(k); }
        for (const char* n : needs) d.needs.push_back(n);
        t.skills.push_back(d);
    };
    add("blade_training", "Blade Training", "one_handed", 190, 0, "The first lessons of the sword: cleaner cuts, less wasted breath.",
        { { "0", "damage_one_handed 4", "+4% one-handed damage" }, { "0", "damage_one_handed 8", "+8% one-handed damage" }, { "10", "damage_one_handed 12", "+12% one-handed damage" }, { "15", "damage_one_handed 16", "+16% one-handed damage" }, { "20", "damage_one_handed 20", "+20% one-handed damage" } }, {});
    add("heavy_cuts", "Heavy Cuts", "one_handed", 190, 20, "Your one-handed swings bite deeper and break guards sooner.",
        { { "20", "damage_one_handed 5", "+5% one-handed damage" }, { "20", "damage_one_handed 10; stagger 5", "+10% damage, +5% stagger" }, { "30", "damage_one_handed 15; stagger 10", "+15% damage, +10% stagger" },
          { "40", "damage_one_handed 20; stagger 15", "+20% damage, +15% stagger" }, { "60", "damage_one_handed 25; stagger 25", "+25%, heavy hits stagger" } }, { "blade_training" });
    add("riposte", "Riposte", "one_handed", 190, 40, "A parried foe is open: your next cut lands harder.", { { "40", "unlock riposte", "A strong cut after a parry" }, { "50", "unlock riposte; stagger 10", "It staggers too" }, { "60", "unlock riposte; stagger 20", "It staggers more" } }, { "heavy_cuts" });
    add("bleeding_edge", "Bleeding Edge", "one_handed", 190, 60, "Deep cuts keep hurting after the blade has moved on.", { { "60", "unlock bleed", "Hits can bleed" }, { "70", "unlock bleed", "Bleeding lasts longer" }, { "80", "unlock bleed", "Bleeding hurts more" } }, { "riposte" });
    add("executioner", "Executioner", "one_handed", 190, 80, "Finishers on stunned foes come quicker and hit harder.", { { "80", "unlock executioner", "Faster, harder finishers" } }, { "bleeding_edge" });
    add("great_weapons", "Great Weapons", "two_handed", 490, 0, "Swing the big blades without throwing yourself off balance.",
        { { "0", "damage_two_handed 4", "+4% two-handed damage" }, { "0", "damage_two_handed 8", "+8% two-handed damage" }, { "10", "damage_two_handed 12", "+12% two-handed damage" }, { "15", "damage_two_handed 16", "+16% two-handed damage" }, { "20", "damage_two_handed 20", "+20% two-handed damage" } }, {});
    add("cleave", "Cleave", "two_handed", 490, 20, "Wide swings carry through to whoever stands beside.", { { "20", "unlock cleave", "Swings hit a second foe" }, { "30", "unlock cleave", "And a third" }, { "40", "unlock cleave", "Full damage to each" } }, { "great_weapons" });
    add("sweeping_blow", "Sweeping Blow", "two_handed", 490, 40, "A heavy swing that knocks the small ones off their feet.", { { "40", "stagger 10", "+10% stagger" }, { "50", "stagger 20", "+20% stagger" }, { "60", "stagger 30", "+30% stagger" } }, { "cleave", "riposte", "deflection" });
    add("shatter_guard", "Shatter Guard", "two_handed", 490, 60, "Hits that break a raised shield.", { { "60", "unlock guard_break", "Heavy hits break guards" }, { "70", "unlock guard_break", "Any hit can" }, { "80", "unlock guard_break", "Broken guards stun" } }, { "sweeping_blow" });
    add("shield_wall", "Shield Wall", "shield", 790, 0, "Hold the shield up longer, for less of your breath.",
        { { "0", "max_stamina 5", "+5 stamina" }, { "0", "max_stamina 10", "+10 stamina" }, { "10", "max_stamina 15", "+15 stamina" }, { "15", "max_stamina 20", "+20 stamina" }, { "20", "max_stamina 25", "+25 stamina" } }, {});
    add("bash_mastery", "Bash Mastery", "shield", 790, 20, "Your shield bash stuns sooner.", { { "20", "bash_stun 15", "+15% bash stun" }, { "30", "bash_stun 30", "+30% bash stun" }, { "40", "bash_stun 50", "+50% bash stun" } }, { "shield_wall" });
    add("deflection", "Deflection", "shield", 790, 40, "Blows glance off the shield's rim.", { { "40", "damage_taken -5", "5% less damage taken" }, { "50", "damage_taken -10", "10% less damage taken" }, { "60", "damage_taken -15", "15% less damage taken" } }, { "bash_mastery" });
    add("bulwark", "Bulwark", "shield", 790, 60, "Stand your ground: health to spare.", { { "60", "max_health 20", "+20 health" }, { "70", "max_health 40", "+40 health" }, { "80", "max_health 60", "+60 health" } }, { "deflection" });
    add("unbroken", "Unbroken", "two_handed", 490, 100, "The last of the old knights' arts: nothing knocks you down.", { { "100", "unlock unbroken", "You cannot be staggered" } }, { "executioner", "bulwark" });
    return t;
}

int SkillProgress::rank(const std::string& id) const { int r = 0; auto a = ranks.find(id); if (a != ranks.end()) r += a->second; auto b = pending.find(id); if (b != pending.end()) r += b->second; return r; }
int SkillProgress::pendingTotal() const { int n = 0; for (auto& p : pending) n += p.second; return n; }
float SkillProgress::use(const std::string& id) const { auto it = useLevel.find(id); return it == useLevel.end() ? 0.f : it->second; }
SkillProgress::State SkillProgress::state(const SkillTrees& t, const SkillDef& d) const {
    int r = rank(d.id);
    if (r >= (int)d.ranks.size() && r > 0) return Owned;
    if (r > 0) return Partial;
    std::string why; SkillProgress rich = *this; rich.points = 1 << 20;   // (can it be bought, points aside)
    return rich.canAdd(t, d, why) ? Buy : Locked;
}
bool SkillProgress::canAdd(const SkillTrees& t, const SkillDef& d, std::string& why) const {
    int r = rank(d.id);
    if (r >= (int)d.ranks.size()) { why = d.ranks.empty() ? "It has no ranks yet" : "All its ranks are bought"; return false; }
    if (r == 0 && !d.needs.empty()) {   // (any one of the skills before it)
        bool one = false; for (const std::string& n : d.needs) if (rank(n) > 0) one = true;
        if (!one) { why = "Needs "; for (size_t i = 0; i < d.needs.size(); i++) { const SkillDef* nd = t.find(d.needs[i]); why += (i ? (i + 1 == d.needs.size() ? " or " : ", ") : "") + (nd ? nd->name : d.needs[i]); } why += " first"; return false; }
    }
    int need = d.ranks[r].needUse; const UseSkill* u = t.findUse(d.use);
    if (need > 0 && use(d.use) + 1e-4f < need) { why = "Needs " + (u ? u->name : std::string("its use level")) + " " + std::to_string(need); return false; }
    if (available(t) < d.cost) { why = "No skill points left"; return false; }
    return true;
}
bool SkillProgress::add(const SkillTrees& t, const std::string& id, std::string& why) {
    const SkillDef* d = t.find(id); if (!d) { why = "No such skill"; return false; }
    if (!canAdd(t, *d, why)) return false;
    pending[id]++; return true;
}
bool SkillProgress::takeBack(const SkillTrees& t, const std::string& id) {
    auto it = pending.find(id); if (it == pending.end() || it->second <= 0) return false;
    // (not if a pending rank elsewhere needs this one's first rank)
    if (it->second == 1 && rank(id) == 1) for (auto& p : pending) if (p.second > 0) if (const SkillDef* d = t.find(p.first)) if (rank(d->id) == p.second && std::find(d->needs.begin(), d->needs.end(), id) != d->needs.end()) return false;
    if (--it->second <= 0) pending.erase(it);
    return true;
}
int SkillProgress::pendingCost(const SkillTrees& t) const { int c = 0; for (auto& p : pending) if (const SkillDef* d = t.find(p.first)) c += p.second * d->cost; return c; }
int SkillProgress::available(const SkillTrees& t) const { return points - pendingCost(t); }
void SkillProgress::confirm(const SkillTrees& t) {   // the pending ranks bought: their points spent
    points -= pendingCost(t);
    for (auto& p : pending) ranks[p.first] += p.second;
    pending.clear();
}
void SkillProgress::cancel(const SkillTrees&) { pending.clear(); }
int SkillProgress::raise(const SkillTrees& t, const std::string& kind, float times) {
    int risen = 0;
    for (const UseSkill& u : t.uses) if (u.raisedBy == kind) {
        float& v = useLevel[u.id]; float before = v;
        v = std::min(100.f, v + u.rate * times * 30.f / (30.f + v));   // (slower as it climbs)
        if ((int)v > (int)before) risen++;
    }
    return risen;
}
float SkillProgress::effect(const SkillTrees& t, const std::string& name) const {
    float sum = 0;
    for (auto& [id, r] : ranks) {
        const SkillDef* d = t.find(id); if (!d || r <= 0 || r > (int)d->ranks.size()) continue;
        std::istringstream f(d->ranks[r - 1].effect); std::string part;
        while (std::getline(f, part, ';')) { std::istringstream p(part); std::string k; float v = 1; p >> k; if (!(p >> v)) v = 1; if (k == name) sum += v; }
    }
    return sum;
}
std::string SkillProgress::text() const {
    std::ostringstream f; f << "points " << points << "\nlevels " << levelsGained << "\n";
    for (auto& [id, r] : ranks) f << "rank " << id << " " << r << "\n";
    for (auto& [id, v] : useLevel) f << "use " << id << " " << v << "\n";
    return f.str();
}
bool SkillProgress::parse(const std::string& text) {
    *this = SkillProgress{}; std::istringstream f(text); std::string k;
    while (f >> k) {
        if (k == "points") f >> points; else if (k == "levels") f >> levelsGained;
        else if (k == "rank") { std::string id; int r; f >> id >> r; ranks[id] = r; }
        else if (k == "use") { std::string id; float v; f >> id >> v; useLevel[id] = v; }
        else { std::string skip; std::getline(f, skip); }
    }
    return true;
}

int levelUps(Bag& bag, const SkillTrees& t, SkillProgress& p) {
    int n = 0;
    while (bag.level < 999 && bag.xp >= t.xpPerLevel * bag.level) { bag.xp -= t.xpPerLevel * bag.level; bag.level++; p.points += t.pointsPerLevel; p.levelsGained++; n++; }
    return n;
}

}
