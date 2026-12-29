// skillweb.cpp : see skillweb.h
#include "skillweb.h"
#include "../core/json.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace mc {

const char* const kWebEffects[] = { "damage_one_handed", "damage_two_handed", "damage_bow", "stagger", "bash_stun", "max_health", "max_stamina", "max_mana", "stamina_regen", "mana_cost", "spell_power", "damage_taken",
    "roll_stamina", "swing_stamina", "block_stamina", "draw_hold_stamina", "mana_regen", "mana_cost_after_hit", "mana_on_full_draw", "cast_speed", "spell_speed", "draw_speed", "arrow_speed", "arrow_recover", "damage_dagger", "damage_weak_spot",
    "damage_third_hit", "damage_after_roll", "damage_after_spell", "damage_bow_afflicted", "mark_damage", "poise_casting", "parry_window",
    "parry_stun", "stun_time", "damage_after_parry", "damage_stunned", "damage_behind", "damage_charged", "damage_second_hit", "damage_low_health", "stagger_charged", "poise", "bash_stamina", "sprint_stamina", "swing_stamina_two_handed",
    "block_stamina_two_handed", "stamina_regen_blocking", "stamina_per_hit", "swing_speed_one_handed", "swing_speed_two_handed", "finisher_stamina", "finisher_health", "late_block_window", "late_block_stamina", "armor_roll", "armor_weight",
    "arrow_taken", "magic_taken", "noise",
    "unlock light_4", "unlock light_5", "unlock rise_slam", "unlock light_spin", "unlock sprint_attack", "unlock counter_cut", "unlock shield_charge", "unlock gs_rise_slam", "unlock gs_spin", "unlock gs_finisher", "unlock bash_knockdown",
    "unlock fin_pass", "unlock fin_plunge", "unlock fin_shieldblade", "unlock rooted", "unlock skirmisher", "unlock spellblade", "unlock charged_arrow", "unlock vow_lone_blade", "unlock vow_cold_steel", "unlock vow_stone" };
const int kWebEffectCount = (int)(sizeof kWebEffects / sizeof kWebEffects[0]);

int SkillWeb::start(const std::string& branch) const { for (size_t i = 0; i < nodes.size(); i++) if (nodes[i].kind == WebNode::Start && nodes[i].branch == branch) return (int)i; return -1; }
int SkillWeb::price(int n, int lit) const { return n < 0 || n >= (int)nodes.size() ? 0 : (int)std::lround((base + step * std::max(0, lit)) * times[nodes[n].kind]); }
bool SkillWeb::load(const std::string& text, std::string* error) {
    *this = SkillWeb{}; Json j; if (!parseJson(text, j, error)) return false;
    const Json& t = j.has("skill") ? j["skill"] : j; if (t["nodes"].size() == 0) { if (error) *error = "no skill nodes in it"; return false; }
    base = (int)t["base"].num(60); step = (int)t["step"].num(12); const char* kinds[] = { "small", "big", "vow", "start" }; for (int k = 0; k < 4; k++) times[k] = (float)t["times"][kinds[k]].num(times[k]);
    static const char* attr[] = { "strength", "dexterity", "constitution", "intelligence", "wisdom", "charisma" };
    for (const Json& q : t["nodes"].a) {
        WebNode n; n.id = q["id"].str(); if (n.id.empty() || byId.count(n.id)) continue;
        n.name = q["name"].str(); n.effect = q["effect"].str(); n.note = q["note"].str(); n.price = q["price"].str(); n.branch = q["branch"].str(); n.road = q["road"].str(); n.mark = q["mark"].str(); n.x = (float)q["x"].num(); n.y = (float)q["y"].num(); n.ready = q.has("layer");
        for (int k = 0; k < 4; k++) if (q["kind"].str() == kinds[k]) n.kind = (WebNode::Kind)k;
        for (int a = 0; a < 6; a++) if (q["attributes"].has(attr[a])) n.attrs[a] = (int)q["attributes"][attr[a]].num();
        std::istringstream f(q["engine"].str()); std::string part;
        while (std::getline(f, part, ';')) { std::istringstream p(part); std::string k, what; float v = 1; if (!(p >> k)) continue; if (k == "unlock") { if (p >> what) n.fx.push_back({ "unlock " + what, 1.f }); } else { p >> v; n.fx.push_back({ k, v }); } }
        byId[n.id] = (int)nodes.size(); nodes.push_back(n);
    }
    for (const Json& l : t["links"].a) if (l.size() >= 2) { const int a = find(l[0].str()), b = find(l[1].str()); if (a < 0 || b < 0 || a == b) continue; links.push_back({ a, b }); nodes[a].joined.push_back(b); nodes[b].joined.push_back(a); }
    return true;
}

bool WebProgress::has(const std::string& id) const { return lit.count(id) > 0 || std::find(pending.begin(), pending.end(), id) != pending.end(); }
void WebProgress::begin(const SkillWeb& w, const std::string& branch) { *this = WebProgress{}; const int s = w.start(branch); if (s >= 0) { start = w.nodes[s].id; lit.insert(start); } }
bool WebProgress::reached(const SkillWeb& w, int n) const { if (n < 0) return false; if (count() == 0) return w.nodes[n].kind == WebNode::Start; for (int j : w.nodes[n].joined) if (has(w.nodes[j].id)) return true; return false; }
int WebProgress::cost(const SkillWeb& w) const { int c = 0; for (size_t i = 0; i < pending.size(); i++) c += w.price(w.find(pending[i]), (int)(lit.size() + i)); return c; }
bool WebProgress::canLight(const SkillWeb& w, int n, int lumen, std::string& why) const {
    if (n < 0 || n >= (int)w.nodes.size()) { why = "No such skill"; return false; } const WebNode& d = w.nodes[n];
    if (has(d.id)) { why = "Already lit"; return false; }
    if (!d.ready) { why = "This road is not open yet"; return false; }
    if (!reached(w, n)) { why = "Light one beside it first"; return false; }
    if (lumen - cost(w) < nextPrice(w, n)) { why = "Not enough Lumen"; return false; }
    return true;
}
bool WebProgress::light(const SkillWeb& w, int n, int lumen, std::string& why) { if (!canLight(w, n, lumen, why)) return false; pending.push_back(w.nodes[n].id); return true; }
std::array<int, AttrCount> WebProgress::confirm(const SkillWeb& w, int& lumen) {
    std::array<int, AttrCount> up{}; lumen -= cost(w);
    for (const std::string& id : pending) { const int n = w.find(id); if (n >= 0) for (int a = 0; a < AttrCount; a++) up[a] += w.nodes[n].attrs[a]; lit.insert(id); }
    pending.clear(); return up;
}
float WebProgress::effect(const SkillWeb& w, const std::string& name) const { float s = 0; for (const std::string& id : lit) { const int n = w.find(id); if (n >= 0) for (const auto& f : w.nodes[n].fx) if (f.first == name) s += f.second; } return s; }
std::string WebProgress::text() const { std::ostringstream f; if (!start.empty()) f << "webstart " << start << "\n"; for (const std::string& id : lit) f << "weblit " << id << "\n"; return f.str(); }
bool WebProgress::parse(const std::string& text) { *this = WebProgress{}; std::istringstream f(text); std::string line; while (std::getline(f, line)) { std::istringstream l(line); std::string k, v; if (!(l >> k >> v)) continue; if (k == "webstart") start = v; else if (k == "weblit") lit.insert(v); } return !lit.empty(); }

}
